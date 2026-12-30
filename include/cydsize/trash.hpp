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
enum class TrashState { queued, running, trashed, restored, cancelled, failed, unavailable, interrupted, deleted };
enum class TrashAction { recycle, restore };
// Forced actions require an explicit, per-request decision.
enum class TrashResolution { normal, force_bin, permanent };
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
    std::uint32_t windows_error = 0;
    bool other_window = false, local_bin = false;
    TrashResolution resolution = TrashResolution::normal;
    std::int64_t deleted_at = 0;
    std::uint64_t removed_items = 0;
};
struct TrashSnapshot {
    std::vector<TrashEntry> entries;
    std::uint64_t revision = 0;
    bool ready = false, paused = false;
    std::string storage_error;
};

// Serial Windows Recycle Bin queue. Its worker owns COM, journal and file mutations.
// Direct deletion also needs a read-only identity check before showing the dialog. The
// state directory must remain available. Concurrent workers share the journal
// and own separate queues. Abandoned pending tasks reopen paused.
class TrashQueue {
public:
    explicit TrashQueue(std::filesystem::path state_directory, unsigned grace_seconds = 10);
    ~TrashQueue();
    TrashQueue(const TrashQueue&) = delete;
    TrashQueue& operator=(const TrashQueue&) = delete;
    std::vector<std::string> enqueue(const std::vector<TrashRequest>& requests);
    // The caller must display the exact task and obtain explicit confirmation.
    // Recovered tasks never inherit confirmation from a previous process.
    std::vector<TrashEntry> review_deletion(const std::vector<TrashRequest>& requests) const;
    void delete_confirmed(const std::vector<TrashEntry>& displayed);
    void resolve_confirmed(const TrashEntry& displayed, TrashResolution resolution);
    bool cancel(const std::string& id);
    bool restore(const std::string& id);
    std::size_t restore_many(const std::vector<std::string>& ids);
    void pause(bool paused);
    TrashSnapshot snapshot() const;
    std::uint64_t revision() const;
private:
    std::vector<TrashEntry> prepare_items(const std::vector<TrashRequest>& requests) const;
    std::vector<std::string> submit(std::vector<TrashEntry> items,bool permanent);
    void run() noexcept;
    void changed(std::size_t index);
    mutable std::mutex mutex_;
    std::condition_variable condition_;
    std::filesystem::path directory_;
    unsigned grace_seconds_;
    TrashSnapshot model_;
    std::deque<TrashEntry> events_;
    std::set<std::size_t> queued_, confirmed_;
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
bool trash_can_resolve(const TrashEntry& entry);
bool trash_restorable(const TrashEntry& entry);
}
