#pragma once
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <mutex>
#include <iosfwd>
#include <shared_mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace cydsize {
using NodeId = std::uint32_t;
constexpr NodeId no_node = UINT32_MAX;
inline constexpr std::uint32_t default_max_nodes = 80'000'000;
enum class ScanState { idle, running, completed, cancelled, failed, limited };

struct ScanOptions {
    unsigned threads = 2;
    std::uint32_t max_nodes = default_max_nodes;
    bool automatic_threads = false; // Storage-aware concurrency; false honors threads.
    bool bulk_directory_reads = true; // Unsupported drivers fall back to Win32 enumeration.
};
struct Node {
    NodeId parent = no_node;
    std::string name;
    std::uint64_t bytes = 0, files = 0, folders = 0;
    std::int64_t modified = 0;
    bool directory = false, reparse = false, inaccessible = false;
    std::vector<NodeId> children;
    std::uint64_t modified_filetime = 0; // Last write time in Windows FILETIME ticks.
};
struct Issue { std::string path, message; std::uint32_t code = 0; };
struct Extension { std::uint64_t bytes = 0, files = 0; };
struct Drive {
    std::string path, label, filesystem;
    std::uint64_t total = 0, free = 0;
    unsigned type = 0;
};
struct ScanResult {
    std::filesystem::path root;
    std::vector<Node> nodes;
    std::unordered_map<std::string, Extension> extensions;
    std::vector<NodeId> top_files; // A bounded min-heap while scanning.
    std::vector<Issue> issues; // First 2000 errors; issue_count is unbounded.
    std::uint64_t issue_count = 0, skipped_links = 0, revision = 0;
    double elapsed_seconds = 0;
    unsigned worker_threads = 0;
    ScanState state = ScanState::idle;
    std::string current_path;
    std::uint32_t max_nodes = 0; // Effective retention limit for this scan.
    bool partial() const { return state != ScanState::completed || issue_count != 0; }
    std::filesystem::path path(NodeId id) const;
};

// Owns its worker threads. Destruction cancels and joins them. No file contents
// are read and reparse points are never traversed. visit() borrows a coherent
// read-only view; do not retain references or call Scanner methods inside it.
class Scanner {
public:
    Scanner() = default;
    ~Scanner();
    Scanner(const Scanner&) = delete;
    Scanner& operator=(const Scanner&) = delete;
    void start(const std::filesystem::path& root, ScanOptions options = {});
    void cancel() noexcept { cancel_.store(true); }
    void wait();
    // Returns true when idle or finished, false when the timeout expires during a scan.
    bool wait_for(std::chrono::milliseconds timeout) const;
    bool running() const noexcept { return running_.load(); }
    void visit(const std::function<void(const ScanResult&)>& callback) const;
    ScanResult snapshot() const;
private:
    void run(ScanOptions options) noexcept;
    ScanState enumerate(ScanOptions options, std::chrono::steady_clock::time_point began);
    mutable std::shared_mutex mutex_;
    mutable std::condition_variable_any finished_;
    ScanResult result_;
    std::atomic_bool cancel_{false}, running_{false};
    std::thread worker_;
};

std::vector<Drive> drives();
std::string utf8(const std::filesystem::path& path);
std::filesystem::path from_utf8(const std::string& path);
std::string format_bytes(std::uint64_t bytes);
const char* state_name(ScanState state);
std::vector<NodeId> largest_files(const ScanResult& result, std::size_t limit = 100);
// Reports always explicitly describe logical sizes, partial scans and skipped links.
void write_json(const ScanResult& result, const std::filesystem::path& output, std::size_t limit = 100);
// Saves and returns the same serialized summary for callers with two destinations.
std::string save_summary_json(const ScanResult& result, const std::filesystem::path& output, std::size_t limit = 100);
void write_csv(const ScanResult& result, const std::filesystem::path& output);
void write_csv(const ScanResult& result, std::ostream& output,
               const std::function<void()>& check_cancelled = {});
std::string summary_json(const ScanResult& result, std::size_t limit = 100);
}
