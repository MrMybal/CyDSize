#pragma once
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

// The UI reviews this snapshot before granting Modify to its own Windows account.
// No command line, automation or recycle operation starts a repair.
namespace access_repair {
struct Item {
    std::filesystem::path path;
    std::uint64_t id=0;
    unsigned long volume=0;
    std::wstring owner;
    std::vector<unsigned char> dacl;
};
struct Report {
    std::size_t visited=0, changed=0, skipped=0, failed=0;
    std::filesystem::path first_problem;
    unsigned long error=0;
};
struct Plan {
    std::filesystem::path root;
    std::wstring account, sid;
    std::vector<Item> items;
    Report report;
};
Plan inspect(const std::filesystem::path& root,const std::atomic_bool* stop=nullptr);
Report grant(const Plan& confirmed);
}
