#include <cymcp/mcp.hpp>
#include <iostream>

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    const auto result = cymcp::probe_local_mcp(argv[1], {}, std::chrono::milliseconds(2500));
    const auto status = result.status == cymcp::LocalMcpStatus::active ? "active"
        : result.status == cymcp::LocalMcpStatus::authentication_required ? "authentication_required"
        : "unverified";
    std::cout << cymcp::Json{{"status", status}, {"advertised", result.advertised},
        {"name", result.name}, {"version", result.version}, {"protocol", result.protocol}}.dump() << '\n';
}
