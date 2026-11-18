#include <cydsize/scanner.hpp>
#include <windows.h>
#include <winioctl.h>
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <array>

namespace cydsize {
namespace {
std::wstring extended(const std::filesystem::path& path) {
    auto value = path.native();
    if (value.rfind(L"\\\\?\\", 0) == 0) return value;
    if (value.rfind(L"\\\\", 0) == 0) return L"\\\\?\\UNC\\" + value.substr(2);
    return L"\\\\?\\" + value;
}
bool encode_name(std::wstring_view name, std::string& result) {
    result.resize(name.size());bool ascii=true;
    for(std::size_t i=0;i<name.size();++i){if(name[i]>127){ascii=false;break;}result[i]=static_cast<char>(name[i]);}
    if(ascii)return true;
    result.resize(name.size()*3);
    const auto written=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,name.data(),static_cast<int>(name.size()),result.data(),static_cast<int>(result.size()),nullptr,nullptr);
    if(!written)return false;result.resize(written);
    return true;
}
unsigned automatic_workers(const std::filesystem::path& root){
    const auto cores=std::max(1u,std::thread::hardware_concurrency());
    unsigned preferred=root.native().rfind(L"\\\\",0)==0?2u:4u;
    wchar_t mount[32768]{},volume[64]{};
    if(GetVolumePathNameW(root.c_str(),mount,32768)&&GetVolumeNameForVolumeMountPointW(mount,volume,64)){
        std::wstring path=volume;if(!path.empty()&&path.back()==L'\\')path.pop_back();
        HANDLE handle=CreateFileW(path.c_str(),0,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);
        if(handle!=INVALID_HANDLE_VALUE){
            STORAGE_PROPERTY_QUERY query{};query.PropertyId=StorageDeviceSeekPenaltyProperty;query.QueryType=PropertyStandardQuery;
            DEVICE_SEEK_PENALTY_DESCRIPTOR descriptor{};DWORD returned=0;
            if(DeviceIoControl(handle,IOCTL_STORAGE_QUERY_PROPERTY,&query,sizeof(query),&descriptor,sizeof(descriptor),&returned,nullptr)&&returned>=sizeof(descriptor))preferred=descriptor.IncursSeekPenalty?1u:8u;
            CloseHandle(handle);
        }
    }
    return std::min(cores,preferred);
}
// Replacement characters are only for diagnostics. Never use this result to
// reconstruct a filesystem path or queue a destructive operation.
std::string display_path(const std::filesystem::path& path) {
    const auto& native = path.native();
    if (native.empty()) return {};
    const int size = WideCharToMultiByte(CP_UTF8, 0, native.data(), static_cast<int>(native.size()), nullptr, 0, nullptr, nullptr);
    if (!size) return "(unrepresentable path)";
    std::string result(size, '\0');
    if (!WideCharToMultiByte(CP_UTF8, 0, native.data(), static_cast<int>(native.size()), result.data(), size, nullptr, nullptr))
        return "(unrepresentable path)";
    return result;
}
std::string win_error(DWORD code) {
    wchar_t* buffer = nullptr;
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                   nullptr, code, 0, reinterpret_cast<LPWSTR>(&buffer), 0, nullptr);
    std::string message = buffer ? utf8(buffer) : "Windows error " + std::to_string(code);
    if (buffer) LocalFree(buffer);
    while (!message.empty() && (message.back() == '\r' || message.back() == '\n')) message.pop_back();
    return message;
}
std::string extension(const std::string& name) {
    const auto dot = name.find_last_of('.');
    if (dot == std::string::npos || dot == 0 || dot == name.size() - 1) return "(none)";
    auto ext = name.substr(dot);
    for (char& c : ext) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return ext;
}
std::uint64_t filetime_ticks(FILETIME time) {
    ULARGE_INTEGER v{}; v.HighPart = time.dwHighDateTime; v.LowPart = time.dwLowDateTime;
    return v.QuadPart;
}
bool larger_file(const ScanResult& result, NodeId a, NodeId b) {
    const auto left = result.nodes[a].bytes, right = result.nodes[b].bytes;
    return left != right ? left > right : a < b;
}
void retain_largest(const ScanResult& result, std::vector<NodeId>& heap, std::size_t limit, NodeId id) {
    auto better = [&](NodeId a, NodeId b) { return larger_file(result, a, b); };
    if (heap.size() < limit) {
        heap.push_back(id);
        std::push_heap(heap.begin(), heap.end(), better);
    } else if (better(id, heap.front())) {
        std::pop_heap(heap.begin(), heap.end(), better);
        heap.back() = id;
        std::push_heap(heap.begin(), heap.end(), better);
    }
}
template<class T>
void reserve_batch(std::vector<T>& values, std::size_t count, std::size_t limit) {
    const auto needed = values.size() + count;
    if (needed > values.capacity()) {
        const auto growth = values.capacity() + values.capacity() / 2;
        values.reserve(std::min(limit, std::max(needed, growth)));
    }
}
}
std::string utf8(const std::filesystem::path& path) { return path.u8string(); }
std::filesystem::path from_utf8(const std::string& path) { return std::filesystem::u8path(path); }
std::filesystem::path ScanResult::path(NodeId id) const {
    if (id >= nodes.size()) throw std::out_of_range("Unknown node ID");
    std::vector<NodeId> parts;
    for (auto p = id; p != 0 && p != no_node; p = nodes[p].parent) parts.push_back(p);
    auto value = root;
    for (auto i = parts.rbegin(); i != parts.rend(); ++i) value /= from_utf8(nodes[*i].name);
    return value;
}
Scanner::~Scanner() { cancel(); wait(); }
void Scanner::wait() { if (worker_.joinable()) worker_.join(); }
bool Scanner::wait_for(std::chrono::milliseconds timeout) const {
    std::shared_lock lock(mutex_);
    return finished_.wait_for(lock, timeout, [&] { return !running(); });
}
void Scanner::visit(const std::function<void(const ScanResult&)>& callback) const {
    std::shared_lock lock(mutex_); callback(result_);
}
ScanResult Scanner::snapshot() const { std::shared_lock lock(mutex_); return result_; }
void Scanner::start(const std::filesystem::path& root, ScanOptions options) {
    if (running()) throw std::logic_error("A scan is already running");
    if (options.threads < 1 || options.threads > 8 || options.max_nodes < 1)
        throw std::invalid_argument("threads must be 1..8 and max_nodes must be positive");
    auto absolute = std::filesystem::absolute(root).lexically_normal();
    auto attr = GetFileAttributesW(extended(absolute).c_str());
    if (attr == INVALID_FILE_ATTRIBUTES) throw std::runtime_error(win_error(GetLastError()));
    if (!(attr & FILE_ATTRIBUTE_DIRECTORY)) throw std::invalid_argument("Choose a directory or a drive");
    if (attr & FILE_ATTRIBUTE_REPARSE_POINT) throw std::invalid_argument("The scan root cannot be a symbolic link or junction");
    ScanResult initial;
    Node node;
    if (!encode_name(absolute.native(), node.name)) throw std::runtime_error(win_error(GetLastError()));
    node.directory = true;
    initial.root = std::move(absolute);
    initial.nodes.push_back(std::move(node));
    initial.top_files.reserve(std::min<std::size_t>(200, options.max_nodes - 1));
    initial.state = ScanState::running;
    initial.max_nodes = options.max_nodes;
    wait();
    {
        std::unique_lock lock(mutex_);
        result_ = std::move(initial);
        cancel_ = false;
        running_ = true;
    }
    try { worker_ = std::thread([this, options] { run(options); }); }
    catch (...) {
        std::unique_lock lock(mutex_);
        running_ = false;
        result_.state = ScanState::failed;
        finished_.notify_all();
        throw;
    }
}
void Scanner::run(ScanOptions options) noexcept {
    const auto began = std::chrono::steady_clock::now();
    auto state = ScanState::failed;
    try { state = enumerate(options, began); }
    catch (...) {
        std::unique_lock lock(mutex_);
        ++result_.issue_count;
    }
    {
        std::unique_lock lock(mutex_);
        result_.elapsed_seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
        result_.state = result_.nodes[0].inaccessible && result_.nodes.size() == 1 ? ScanState::failed : state;
        result_.current_path.clear();
        ++result_.revision;
        running_ = false;
    }
    finished_.notify_all();
}
ScanState Scanner::enumerate(ScanOptions options, std::chrono::steady_clock::time_point began) {
    struct Task { NodeId id; std::filesystem::path path; };
    std::deque<Task> queue;
    std::mutex queue_mutex;
    std::condition_variable condition;
    unsigned active = 0;
    std::atomic_bool limited{false}, failed{false};
    auto issue = [&](NodeId id, const std::filesystem::path& path, DWORD code, bool inaccessible = true) {
        std::unique_lock lock(mutex_);
        ++result_.issue_count; ++result_.revision;
        if (inaccessible) result_.nodes[id].inaccessible = true;
        if (result_.issues.size() < 2000) result_.issues.push_back({display_path(path), win_error(code), code});
    };
    auto scan_directory = [&](const Task& task,std::vector<Node>& batch,std::vector<Task>& discovered,void* buffer,std::chrono::steady_clock::time_point& progress_at) {
        const auto now=std::chrono::steady_clock::now();
        if(now>=progress_at){std::unique_lock lock(mutex_);result_.current_path=utf8(task.path);progress_at=now+std::chrono::milliseconds(100);}
        auto flush = [&] {
            if (batch.empty()) return;
            discovered.clear();
            {
                std::unique_lock lock(mutex_);
                const auto count = std::min(batch.size(), options.max_nodes - result_.nodes.size());
                if (count < batch.size()) { limited = true; cancel_ = true; }
                // Node and child publication cannot allocate after these reservations.
                reserve_batch(result_.nodes, count, options.max_nodes);
                auto& children = result_.nodes[task.id].children;
                reserve_batch(children, count, options.max_nodes);
                // A later extension insertion or task path allocation can fail. Publish
                // ancestor totals for every node already committed while still locked.
                struct BatchTotals {
                    ScanResult& result;
                    NodeId parent;
                    std::uint64_t bytes = 0, files = 0, folders = 0;
                    ~BatchTotals() {
                        for (auto id = parent; id != no_node; id = result.nodes[id].parent) {
                            auto& node = result.nodes[id];
                            node.bytes += bytes;
                            node.files += files;
                            node.folders += folders;
                        }
                        ++result.revision;
                    }
                } totals{result_, task.id};
                for (std::size_t index = 0; index < count; ++index) {
                    auto& node = batch[index];
                    const auto id = static_cast<NodeId>(result_.nodes.size());
                    node.parent = task.id;
                    if (node.reparse) ++result_.skipped_links;
                    else if (node.directory) {
                        discovered.push_back({id, task.path / from_utf8(node.name)});
                        ++totals.folders;
                    } else {
                        auto& ext = result_.extensions[extension(node.name)];
                        ext.bytes += node.bytes;
                        ++ext.files;
                        ++totals.files;
                        totals.bytes += node.bytes;
                    }
                    result_.nodes.push_back(std::move(node));
                    children.push_back(id);
                    if (!result_.nodes[id].directory && !result_.nodes[id].reparse) {
                        retain_largest(result_, result_.top_files, 200, id);
                    }
                }
                result_.elapsed_seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
            }
            if (!discovered.empty()) {
                std::lock_guard lock(queue_mutex);
                for (auto& next : discovered) queue.push_back(std::move(next));
                condition.notify_all();
            }
            batch.clear();
        };
        auto accept=[&](std::wstring_view name,DWORD attributes,std::uint64_t timestamp,std::uint64_t size){
            if(name==L"."||name==L"..")return;
            Node node;
            if (!encode_name(name, node.name)) {
                const DWORD error = GetLastError();
                issue(task.id, task.path / std::wstring(name), error, false);return;
            }
            node.directory = (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            node.reparse = (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
            node.modified_filetime = timestamp;
            node.modified = static_cast<std::int64_t>(timestamp / 10'000'000ULL) - 11'644'473'600LL;
            if (!node.directory && !node.reparse) node.bytes = size;
            batch.push_back(std::move(node));
            if (batch.size() == 1024) flush();
        };
        if(options.bulk_directory_reads){
            HANDLE directory=CreateFileW(extended(task.path).c_str(),FILE_LIST_DIRECTORY,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
            if(directory!=INVALID_HANDLE_VALUE){
                struct Guard{HANDLE h;~Guard(){CloseHandle(h);}}guard{directory};
                bool first=true,unsupported=false;
                while(!cancel_){
                    if(!GetFileInformationByHandleEx(directory,first?FileFullDirectoryRestartInfo:FileFullDirectoryInfo,buffer,64*1024)){
                        const auto error=GetLastError();
                        unsupported=first&&(error==ERROR_INVALID_PARAMETER||error==ERROR_NOT_SUPPORTED||error==ERROR_INVALID_FUNCTION||error==ERROR_ACCESS_DENIED);
                        if(!unsupported&&error!=ERROR_NO_MORE_FILES&&error!=ERROR_FILE_NOT_FOUND)issue(task.id,task.path,error);
                        break;
                    }
                    first=false;std::size_t offset=0;
                    for(;;){
                        constexpr auto header=offsetof(FILE_FULL_DIR_INFO,FileName);
                        if(offset>64*1024-header){issue(task.id,task.path,ERROR_INVALID_DATA);break;}
                        const auto* item=reinterpret_cast<const FILE_FULL_DIR_INFO*>(static_cast<const unsigned char*>(buffer)+offset);
                        if(!item->FileNameLength||item->FileNameLength%sizeof(wchar_t)||item->FileNameLength>64*1024-offset-header){issue(task.id,task.path,ERROR_INVALID_DATA);break;}
                        accept({item->FileName,item->FileNameLength/sizeof(wchar_t)},item->FileAttributes,static_cast<std::uint64_t>(item->LastWriteTime.QuadPart),static_cast<std::uint64_t>(item->EndOfFile.QuadPart));
                        if(cancel_||!item->NextEntryOffset)break;
                        if(item->NextEntryOffset<header+item->FileNameLength||item->NextEntryOffset%8||item->NextEntryOffset>64*1024-offset){issue(task.id,task.path,ERROR_INVALID_DATA);break;}
                        offset+=item->NextEntryOffset;
                    }
                }
                if(!unsupported){flush();return;}
            }
            // A directory replaced by a junction must not make the fallback follow it.
            const auto attributes=GetFileAttributesW(extended(task.path).c_str());
            if(attributes!=INVALID_FILE_ATTRIBUTES&&(attributes&FILE_ATTRIBUTE_REPARSE_POINT)){issue(task.id,task.path,ERROR_CANT_ACCESS_FILE);return;}
        }
        WIN32_FIND_DATAW data{};auto pattern=extended(task.path);if(pattern.back()!=L'\\')pattern+=L'\\';pattern+=L'*';
        HANDLE handle=FindFirstFileExW(pattern.c_str(),FindExInfoBasic,&data,FindExSearchNameMatch,nullptr,FIND_FIRST_EX_LARGE_FETCH);
        if(handle==INVALID_HANDLE_VALUE&&GetLastError()==ERROR_INVALID_PARAMETER)handle=FindFirstFileExW(pattern.c_str(),FindExInfoBasic,&data,FindExSearchNameMatch,nullptr,0);
        if(handle==INVALID_HANDLE_VALUE){const auto error=GetLastError();if(error!=ERROR_FILE_NOT_FOUND&&error!=ERROR_NO_MORE_FILES)issue(task.id,task.path,error);return;}
        struct FindGuard{HANDLE h;~FindGuard(){FindClose(h);}}guard{handle};
        do {
            if(cancel_)break;
            accept(data.cFileName,data.dwFileAttributes,filetime_ticks(data.ftLastWriteTime),(std::uint64_t(data.nFileSizeHigh)<<32)|data.nFileSizeLow);
        } while (FindNextFileW(handle, &data));
        const DWORD last_error = GetLastError();
        flush();
        if (!cancel_ && last_error != ERROR_NO_MORE_FILES) issue(task.id, task.path, last_error);
    };
    auto stop_workers = [&] {
        {
            std::lock_guard lock(queue_mutex);
            failed = true;
            cancel_ = true;
        }
        condition.notify_all();
    };
    auto work = [&](Task& task) {
        alignas(8) std::array<unsigned char,64*1024> buffer;
        std::vector<Node> batch;batch.reserve(1024);std::vector<Task> discovered;
        std::chrono::steady_clock::time_point progress_at{};
        for (;;) {
            {
                std::unique_lock lock(queue_mutex);
                condition.wait(lock, [&] { return cancel_ || !queue.empty() || active == 0; });
                if (cancel_ || queue.empty()) return;
                task = std::move(queue.back()); queue.pop_back(); ++active;
            }
            scan_directory(task,batch,discovered,buffer.data(),progress_at);
            { std::lock_guard lock(queue_mutex); --active; }
            condition.notify_all();
        }
    };
    if(options.automatic_threads)options.threads=automatic_workers(result_.root);
    {std::unique_lock lock(mutex_);result_.worker_threads=options.threads;}
    queue.push_back({0, result_.root});
    std::vector<std::thread> workers;
    workers.reserve(options.threads);
    try {
        for (unsigned i = 0; i < options.threads; ++i) workers.emplace_back([&] {
            Task task{};
            try { work(task); }
            catch (const std::exception& error) {
                stop_workers();
                std::unique_lock lock(mutex_);
                ++result_.issue_count;
                try {
                    if (result_.issues.size() < 2000)
                        result_.issues.push_back({display_path(task.path), error.what(), 0});
                } catch (const std::bad_alloc&) {
                    // The failed state and issue count remain available without a diagnostic allocation.
                }
            }
            catch (...) {
                stop_workers();
                std::unique_lock lock(mutex_);
                ++result_.issue_count;
            }
        });
    } catch (...) {
        stop_workers();
        std::unique_lock lock(mutex_);
        ++result_.issue_count;
    }
    for (auto& worker : workers) worker.join();
    return failed ? ScanState::failed : limited ? ScanState::limited : cancel_ ? ScanState::cancelled : ScanState::completed;
}
std::vector<Drive> drives() {
    wchar_t names[1024]{}; GetLogicalDriveStringsW(1024, names);
    std::vector<Drive> result;
    for (const wchar_t* p = names; *p; p += wcslen(p) + 1) {
        Drive drive; drive.path = utf8(p); drive.type = GetDriveTypeW(p);
        ULARGE_INTEGER total{}, free{};
        GetDiskFreeSpaceExW(p, nullptr, &total, &free); drive.total = total.QuadPart; drive.free = free.QuadPart;
        wchar_t label[MAX_PATH]{}, fs[MAX_PATH]{};
        GetVolumeInformationW(p, label, MAX_PATH, nullptr, nullptr, nullptr, fs, MAX_PATH);
        drive.label = utf8(label); drive.filesystem = utf8(fs); result.push_back(std::move(drive));
    }
    return result;
}
std::string format_bytes(std::uint64_t bytes) {
    static const char* units[] = {"B", "KiB", "MiB", "GiB", "TiB", "PiB"};
    double value = static_cast<double>(bytes); unsigned unit = 0;
    while (value >= 1024 && unit < 5) { value /= 1024; ++unit; }
    std::ostringstream text; text << std::fixed << std::setprecision(unit ? (value < 10 ? 2 : 1) : 0) << value << ' ' << units[unit]; return text.str();
}
const char* state_name(ScanState state) {
    switch (state) {
    case ScanState::idle: return "idle"; case ScanState::running: return "running";
    case ScanState::completed: return "completed"; case ScanState::cancelled: return "cancelled";
    case ScanState::limited: return "limited"; default: return "failed";
    }
}
std::vector<NodeId> largest_files(const ScanResult& result, std::size_t limit) {
    std::vector<NodeId> ids;
    if (!limit) return ids;
    if (limit <= 200) {
        ids = result.top_files;
    } else {
        for (NodeId id = 1; id < result.nodes.size(); ++id)
            if (!result.nodes[id].directory && !result.nodes[id].reparse) retain_largest(result, ids, limit, id);
    }
    std::sort(ids.begin(), ids.end(), [&](NodeId a, NodeId b) { return larger_file(result, a, b); });
    if (ids.size() > limit) ids.resize(limit);
    return ids;
}
}
