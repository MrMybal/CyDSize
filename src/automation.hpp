#pragma once
#include <cydsize/scanner.hpp>
#include <cymcp/mcp.hpp>
#include <optional>

namespace cydsize {

struct AutomationOptions {
    std::filesystem::path directory;
    bool read_only = false;
    bool allow_export = false;
    bool restrict_scan = false;
    bool desktop_profiles = false;
    std::optional<std::filesystem::path> approved_root;
    bool disk_spool = false;
    bool compact = false;
    std::chrono::milliseconds discovery_ttl{30000};
    std::chrono::milliseconds report_ttl{1800000};
    std::filesystem::path performance_log;
};

class Automation {
public:
    explicit Automation(AutomationOptions);
    ~Automation();
    std::shared_ptr<const cymcp::Registry> registry(bool unrestricted = false) const;
    void add_operation(cymcp::Operation, bool unrestricted = false);
    std::shared_ptr<const cymcp::Registry> tools() const;
    cymcp::McpServerOptions server_options() const;
    cymcp::Json wait_for_job(const std::string&, const cymcp::CallContext&) const;
    cymcp::Json estimate(const cymcp::Json&) const;
    void approve_scan_root(std::optional<std::filesystem::path>);
    static cymcp::Json list_drives();
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

std::filesystem::path executable_directory();
}
