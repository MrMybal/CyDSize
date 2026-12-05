#include <cydsize/scanner.hpp>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <fstream>
#include <stdexcept>
namespace cydsize {
using json = nlohmann::json;
namespace {
json entry(const ScanResult& r, NodeId id) {
    const auto& n = r.nodes[id];
    return {{"id", id}, {"parentId", n.parent == no_node ? json(nullptr) : json(n.parent)},
        {"name", n.name}, {"path", utf8(r.path(id))}, {"type", n.directory ? "directory" : "file"},
        {"bytes", n.bytes}, {"files", n.files}, {"folders", n.folders}, {"modified", n.modified},
        {"reparsePoint", n.reparse}, {"inaccessible", n.inaccessible}};
}
std::string csv_field(const std::string& value) {
    std::string text = value;
    // Spreadsheet formula injection protection, including leading whitespace.
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first != std::string::npos && (text[first] == '=' || text[first] == '+' || text[first] == '-' || text[first] == '@')) text.insert(text.begin(), '\'');
    std::string escaped = "\"";
    for (char c : text) { if (c == '\"') escaped += '\"'; escaped += c; }
    return escaped + "\"";
}
json summary(const ScanResult& r, std::size_t limit) {
    json value = {{"schemaVersion", 1}, {"application", "CyDSize"}, {"version", "0.2.12"},
        {"root", utf8(r.root)}, {"state", state_name(r.state)}, {"partial", r.partial()},
        {"sizeKind", "logical"}, {"hardLinks", "counted_per_entry"}, {"reparsePoints", "skipped"},
        {"elapsedSeconds", r.elapsed_seconds}, {"workerThreads",r.worker_threads}, {"nodeCount", r.nodes.size()}, {"maxNodes", r.max_nodes},
        {"skippedLinks", r.skipped_links}, {"errorCount", r.issue_count},
        {"totalBytes", r.nodes.empty() ? 0 : r.nodes[0].bytes},
        {"fileCount", r.nodes.empty() ? 0 : r.nodes[0].files},
        {"folderCount", r.nodes.empty() ? 0 : r.nodes[0].folders},
        {"children", json::array()}, {"largestFiles", json::array()}, {"extensions", json::array()}, {"errors", json::array()}};
    if (!r.nodes.empty()) {
        const auto& children = r.nodes[0].children;
        std::vector<NodeId> ids(std::min(children.size(), limit));
        std::partial_sort_copy(children.begin(), children.end(), ids.begin(), ids.end(), [&](NodeId a, NodeId b) {
            return r.nodes[a].bytes != r.nodes[b].bytes ? r.nodes[a].bytes > r.nodes[b].bytes : a < b;
        });
        for (auto id : ids) value["children"].push_back(entry(r, id));
    }
    for (auto id : largest_files(r, limit)) value["largestFiles"].push_back(entry(r, id));
    std::vector<std::pair<std::string, Extension>> extensions(r.extensions.begin(), r.extensions.end());
    std::sort(extensions.begin(), extensions.end(), [](const auto& a, const auto& b) { return a.second.bytes > b.second.bytes; });
    for (std::size_t i = 0; i < std::min(limit, extensions.size()); ++i)
        value["extensions"].push_back({{"extension", extensions[i].first}, {"bytes", extensions[i].second.bytes}, {"files", extensions[i].second.files}});
    for (const auto& e : r.issues) value["errors"].push_back({{"path", e.path}, {"message", e.message}, {"code", e.code}});
    value["errorsTruncated"] = r.issue_count > r.issues.size();
    return value;
}
}
std::string summary_json(const ScanResult& result, std::size_t limit) { return summary(result, limit).dump(2, ' ', false, json::error_handler_t::replace); }
void write_json(const ScanResult& result, const std::filesystem::path& output, std::size_t limit) {
    save_summary_json(result, output, limit);
}
std::string save_summary_json(const ScanResult& result, const std::filesystem::path& output, std::size_t limit) {
    auto text = summary_json(result, limit);
    std::ofstream file(output, std::ios::binary | std::ios::trunc);
    if (!file) throw std::runtime_error("Cannot open JSON export");
    file << text << '\n';
    file.flush(); if (!file) throw std::runtime_error("Cannot finish JSON export");
    return text;
}
void write_csv(const ScanResult& r, const std::filesystem::path& output) {
    std::ofstream file(output, std::ios::binary | std::ios::trunc);
    if (!file) throw std::runtime_error("Cannot open CSV export");
    write_csv(r, file);
    file.flush(); if (!file) throw std::runtime_error("Cannot finish CSV export");
}
void write_csv(const ScanResult& r, std::ostream& file, const std::function<void()>& check_cancelled) {
    file << "\xef\xbb\xbf" << "Path,Type,LogicalBytes,Files,Folders,ReparsePoint,Inaccessible,ScanState,Partial,Errors,SkippedLinks\r\n";
    for (NodeId id = 0; id < r.nodes.size(); ++id) {
        if (check_cancelled && id % 1024 == 0) check_cancelled();
        const auto& n = r.nodes[id];
        file << csv_field(utf8(r.path(id))) << ',' << (n.directory ? "directory" : "file") << ',' << n.bytes << ','
             << n.files << ',' << n.folders << ',' << n.reparse << ',' << n.inaccessible << ',' << state_name(r.state) << ','
             << r.partial() << ',' << r.issue_count << ',' << r.skipped_links << "\r\n";
    }
    if (!file) throw std::runtime_error("Cannot finish CSV export");
}
}
