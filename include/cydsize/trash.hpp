#pragma once
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace cydsize {
enum class TrashState { queued, running, trashed, restored, cancelled, failed, unavailable, interrupted };
enum class TrashAction { recycle, restore };
struct TrashRequest {
    std::filesystem::path path;
    std::uint64_t bytes = 0;
    // Optional scan timestamp: reject files replaced/modified since the scan.
    std::int64_t expected_modified = 0;
    // For files only. The exact Windows last-write time also requires a file of the supplied size.
    std::uint64_t expected_filetime = 0;
};
struct TrashEntry {
    std::string id, original_path, recycled_path, recycled_pidl, restored_path, error;
    std::uint64_t bytes = 0, file_id = 0, volume_id = 0, queued_order = 0;
    std::int64_t created_at = 0, ready_at = 0, recycled_at = 0, restored_at = 0, expected_modified = 0;
    TrashState state = TrashState::queued;
    TrashAction action = TrashAction::recycle;
    bool in_bin = false, cancel_requested = false, directory = false, identity_recorded = false;
    std::uint64_t expected_filetime = 0;
};
struct TrashSnapshot {
    std::vector<TrashEntry> entries;
    std::uint64_t revision = 0;
    bool ready = false, paused = false;
    std::string storage_error;
};

// Serial Windows Recycle Bin queue. All filesystem/COM/journal I/O is performed
// by its worker, including startup. Public commands only mutate memory. The
// state directory must remain available; a second owner is refused. Pending
// tasks reopen paused. Destruction stops the active task and preserves the queue.
class TrashQueue {
public:
    explicit TrashQueue(std::filesystem::path state_directory, unsigned grace_seconds = 10);
    ~TrashQueue();
    TrashQueue(const TrashQueue&) = delete;
    TrashQueue& operator=(const TrashQueue&) = delete;
    std::vector<std::string> enqueue(const std::vector<TrashRequest>& requests);
    bool cancel(const std::string& id);
    bool restore(const std::string& id);
    std::size_t restore_many(const std::vector<std::string>& ids);
    void pause(bool paused);
    TrashSnapshot snapshot() const;
    std::uint64_t revision() const;
private:
    void run() noexcept;
    void changed(std::size_t index);
    mutable std::mutex mutex_;
    std::condition_variable condition_;
    std::filesystem::path directory_;
    unsigned grace_seconds_;
    TrashSnapshot model_;
    std::deque<TrashEntry> events_;
    std::set<std::size_t> queued_;
    std::uint64_t next_order_ = 0;
    std::atomic_bool stopping_{false}, active_cancel_{false};
    std::thread worker_;
};
std::int64_t trash_now_ms();
std::string trash_path_key(const std::filesystem::path& path);
// Both arguments are normalized keys returned by trash_path_key.
bool trash_path_within(const std::string& child, const std::string& parent);
const char* trash_state_name(TrashState state);
bool trash_pending(const TrashEntry& entry);
}
