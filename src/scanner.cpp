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
std::int64_t unix_time(FILETIME time) {
    ULARGE_INTEGER v{}; v.HighPart = time.dwHighDateTime; v.LowPart = time.dwLowDateTime;
    return static_cast<std::int64_t>(v.QuadPart / 10'000'000ULL) - 11'644'473'600LL;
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
    wait();
    { std::unique_lock lock(mutex_);
      result_ = {}; result_.root = absolute; result_.state = ScanState::running;
      Node node; node.name = utf8(absolute); node.directory = true; result_.nodes.push_back(std::move(node)); }
    cancel_ = false; running_ = true;
    try { worker_ = std::thread([this, options] { run(options); }); }
    catch (...) { running_ = false; std::unique_lock lock(mutex_); result_.state = ScanState::failed; throw; }
}
void Scanner::run(ScanOptions options) noexcept {
    const auto began = std::chrono::steady_clock::now();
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
                std::uint64_t bytes = 0, files = 0, folders = 0;
                for (auto& node : batch) {
                    if (result_.nodes.size() >= options.max_nodes) { limited = true; cancel_ = true; break; }
                    const auto id = static_cast<NodeId>(result_.nodes.size());
                    node.parent = task.id;
                    if (node.reparse) ++result_.skipped_links;
                    else if (node.directory) { ++folders; discovered.push_back({id, task.path / from_utf8(node.name)}); }
                    else { ++files; bytes += node.bytes;
                           auto& ext = result_.extensions[extension(node.name)]; ext.bytes += node.bytes; ++ext.files; }
                    result_.nodes[task.id].children.push_back(id);
                    result_.nodes.push_back(std::move(node));
                    if (!result_.nodes[id].directory && !result_.nodes[id].reparse) {
                        auto compare = [&](NodeId a, NodeId b) { return result_.nodes[a].bytes > result_.nodes[b].bytes; };
                        auto& heap = result_.top_files;
                        if (heap.size() < 200) { heap.push_back(id); std::push_heap(heap.begin(), heap.end(), compare); }
                        else if (result_.nodes[id].bytes > result_.nodes[heap.front()].bytes) {
                            std::pop_heap(heap.begin(), heap.end(), compare); heap.back() = id;
                            std::push_heap(heap.begin(), heap.end(), compare);
                        }
                    }
                }
                for (auto id = task.id; id != no_node; id = result_.nodes[id].parent) {
                    result_.nodes[id].bytes += bytes; result_.nodes[id].files += files; result_.nodes[id].folders += folders;
                }
                result_.elapsed_seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
                ++result_.revision;
            }
            if (!discovered.empty()) {
                std::lock_guard lock(queue_mutex);
                for (auto& next : discovered) queue.push_back(std::move(next));
                condition.notify_all();
            }
            batch.clear();
        };
        auto accept=[&](std::wstring_view name,DWORD attributes,std::int64_t timestamp,std::uint64_t size){
            if(name==L"."||name==L"..")return;
            Node node;
            if (!encode_name(name, node.name)) {
                const DWORD error = GetLastError();
                issue(task.id, task.path / std::wstring(name), error, false);return;
            }
            node.directory = (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            node.reparse = (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
            node.modified = timestamp;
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
                        accept({item->FileName,item->FileNameLength/sizeof(wchar_t)},item->FileAttributes,item->LastWriteTime.QuadPart/10000000LL-11644473600LL,static_cast<std::uint64_t>(item->EndOfFile.QuadPart));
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
            accept(data.cFileName,data.dwFileAttributes,unix_time(data.ftLastWriteTime),(std::uint64_t(data.nFileSizeHigh)<<32)|data.nFileSizeLow);
        } while (FindNextFileW(handle, &data));
        const DWORD last_error = GetLastError();
        flush();
        if (!cancel_ && last_error != ERROR_NO_MORE_FILES) issue(task.id, task.path, last_error);
    };
    auto work = [&] {
        alignas(8) std::array<unsigned char,64*1024> buffer;
        std::vector<Node> batch;batch.reserve(1024);std::vector<Task> discovered;
        std::chrono::steady_clock::time_point progress_at{};
        for (;;) {
            Task task;
            {
                std::unique_lock lock(queue_mutex);
                condition.wait(lock, [&] { return cancel_ || !queue.empty() || active == 0; });
                if (cancel_ || queue.empty()) return;
                task = std::move(queue.back()); queue.pop_back(); ++active;
            }
            try { scan_directory(task,batch,discovered,buffer.data(),progress_at); }
            catch (const std::exception& e) {
                failed = true; cancel_ = true;
                std::unique_lock lock(mutex_); ++result_.issue_count;
                if (result_.issues.size() < 2000) result_.issues.push_back({utf8(task.path), e.what(), 0});
            }
            catch (...) { failed = true; cancel_ = true; }
            { std::lock_guard lock(queue_mutex); --active; }
            condition.notify_all();
        }
    };
    try {
        if(options.automatic_threads)options.threads=automatic_workers(result_.root);
        {std::unique_lock lock(mutex_);result_.worker_threads=options.threads;}
        queue.push_back({0, result_.root});
        std::vector<std::thread> workers;
        // Guarantee joining even if a later thread cannot be created.
        struct JoinGuard { std::vector<std::thread>& workers; ~JoinGuard() { for (auto& t : workers) if (t.joinable()) t.join(); } } guard{workers};
        for (unsigned i = 0; i < options.threads; ++i) workers.emplace_back(work);
    } catch (...) { failed = true; }
    {
        std::unique_lock lock(mutex_);
        result_.elapsed_seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
        result_.state = failed ? ScanState::failed : limited ? ScanState::limited : cancel_ ? ScanState::cancelled : ScanState::completed;
        if (result_.nodes[0].inaccessible && result_.nodes.size() == 1) result_.state = ScanState::failed;
        result_.current_path.clear(); ++result_.revision;
    }
    running_ = false;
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
    if (limit <= 200) ids = result.top_files;
    else for (NodeId id = 1; id < result.nodes.size(); ++id)
        if (!result.nodes[id].directory && !result.nodes[id].reparse) ids.push_back(id);
    auto compare = [&](NodeId a, NodeId b) { return result.nodes[a].bytes != result.nodes[b].bytes ? result.nodes[a].bytes > result.nodes[b].bytes : a < b; };
    if (ids.size() > limit) { std::partial_sort(ids.begin(), ids.begin() + limit, ids.end(), compare); ids.resize(limit); }
    else std::sort(ids.begin(), ids.end(), compare);
    return ids;
}
}
