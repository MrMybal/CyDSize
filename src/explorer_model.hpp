#pragma once
#include <cydsize/scanner.hpp>
#include <algorithm>
#include <unordered_set>

namespace explorer_model {
inline std::string lowercase(std::string value) {
    for (auto& c : value) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return value;
}
inline std::string extension(const std::string& name) {
    const auto dot = name.find_last_of('.');
    return dot == std::string::npos || dot == 0 || dot + 1 == name.size() ? "(none)" : lowercase(name.substr(dot));
}
struct Filter {
    std::string name;
    std::unordered_set<std::string> types;
    bool active() const { return !name.empty() || !types.empty(); }
    bool matches(const cydsize::Node& node) const {
        if (!types.empty() && (node.directory || node.reparse || !types.count(extension(node.name)))) return false;
        return name.empty() || lowercase(node.name).find(name) != std::string::npos;
    }
};
// Parent IDs precede children. Work in bounded reverse batches so even a whole
// drive filter does not monopolize the UI thread or the scanner's read lock.
struct FilterIndex {
    Filter filter;
    std::vector<unsigned char> mask;
    std::vector<std::uint64_t> bytes;
    std::size_t remaining;
    FilterIndex(std::size_t size, Filter value) : filter(std::move(value)), mask(size), bytes(size), remaining(size) { filter.name = lowercase(filter.name); }
    bool step(const cydsize::ScanResult& result, std::size_t budget) {
        while (remaining && budget--) {
            const auto id = --remaining;
            if (filter.matches(result.nodes[id])) mask[id] |= 2;
            if(!result.nodes[id].directory&&!result.nodes[id].reparse&&(mask[id]&2))bytes[id]=result.nodes[id].bytes;
            const auto parent = result.nodes[id].parent;
            if (mask[id] && parent != cydsize::no_node) mask[parent] |= 1;
            if(parent!=cydsize::no_node)bytes[parent]+=bytes[id];
        }
        return remaining == 0;
    }
};
struct Navigation {
    cydsize::NodeId current = 0;
    std::vector<cydsize::NodeId> previous;
    void reset() { current = 0; previous.clear(); }
    bool open(const cydsize::ScanResult& result, cydsize::NodeId id, bool remember = true) {
        if (id >= result.nodes.size() || !result.nodes[id].directory || result.nodes[id].reparse || id == current) return false;
        if (remember) previous.push_back(current);
        current = id;
        return true;
    }
    bool back(const cydsize::ScanResult& result) {
        if (previous.empty()) return false;
        const auto id = previous.back(); previous.pop_back();
        return open(result, id, false);
    }
};

// Visit in display order. The visitor returns the stable child list to expand,
// or nullptr to skip a branch. Only the ancestors of the current row are kept.
template<class Visitor>
void visit_tree(cydsize::NodeId root, Visitor visit) {
    using Iterator = std::vector<cydsize::NodeId>::const_iterator;
    struct Branch { Iterator next, end; };
    std::vector<Branch> ancestors;
    auto id = root;
    for (;;) {
        const auto* children = visit(id, static_cast<unsigned>(ancestors.size()));
        if (children && !children->empty())
            ancestors.push_back({children->cbegin(), children->cend()});
        while (!ancestors.empty() && ancestors.back().next == ancestors.back().end)
            ancestors.pop_back();
        if (ancestors.empty()) return;
        id = *ancestors.back().next++;
    }
}

inline double share(const cydsize::ScanResult& result, cydsize::NodeId id, cydsize::NodeId folder) {
    return id < result.nodes.size() && folder < result.nodes.size() && result.nodes[folder].bytes ? double(result.nodes[id].bytes) / result.nodes[folder].bytes : 0;
}
}
