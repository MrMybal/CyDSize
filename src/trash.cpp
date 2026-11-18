#include <cydsize/trash.hpp>
#include <cydsize/scanner.hpp>
#include <nlohmann/json.hpp>
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#include <wrl/client.h>
#include <algorithm>
#include <chrono>
#include <fstream>
#include <map>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>

namespace cydsize {
namespace {
using Microsoft::WRL::ComPtr;
using json = nlohmann::json;
struct Handle {
    HANDLE value = INVALID_HANDLE_VALUE;
    explicit Handle(HANDLE v = INVALID_HANDLE_VALUE) : value(v) {}
    ~Handle() { if (value != INVALID_HANDLE_VALUE) CloseHandle(value); }
};
std::string error_text(HRESULT error) {
    wchar_t* value = nullptr;
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, static_cast<DWORD>(error), 0, reinterpret_cast<LPWSTR>(&value), 0, nullptr);
    auto text = value ? utf8(value) : "Windows error " + std::to_string(static_cast<std::uint32_t>(error));
    if (value) LocalFree(value);
    while (!text.empty() && (text.back() == '\r' || text.back() == '\n')) text.pop_back();
    return text;
}
void check(HRESULT value, const char* message) {
    if (FAILED(value)) throw std::runtime_error(std::string(message) + ": " + error_text(value));
}
std::filesystem::path absolute_path(const std::filesystem::path& path) {
    if (path.empty()) throw std::invalid_argument("Empty path");
    auto result = std::filesystem::absolute(path).lexically_normal();
    while (result != result.root_path() && result.filename().empty()) result = result.parent_path();
    if (result == result.root_path() || result.root_name().native().size() != 2 || result.native().find(L':', 2) != std::wstring::npos)
        throw std::invalid_argument("A local file or folder is required; volume roots, UNC and device paths cannot be recycled");
    return result;
}
void reject_links(const std::filesystem::path& path, bool allow_missing_leaf = false) {
    auto part = path.root_path();
    for (const auto& component : path.relative_path()) {
        part /= component;
        const auto attributes = GetFileAttributesW(part.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES) {
            const auto error = GetLastError();
            if (allow_missing_leaf && (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND)) continue;
            throw std::runtime_error("Cannot access " + utf8(part) + ": " + error_text(HRESULT_FROM_WIN32(error)));
        }
        if (attributes & FILE_ATTRIBUTE_REPARSE_POINT) throw std::runtime_error("Reparse points and paths through junctions cannot be recycled/restored");
    }
}
struct IdentityReadError : std::runtime_error {
    DWORD code;
    explicit IdentityReadError(DWORD value) : std::runtime_error(error_text(HRESULT_FROM_WIN32(value))), code(value) {}
    bool confirms_absence(const std::filesystem::path& path,std::uint64_t volume_id) const {
        if(code!=ERROR_FILE_NOT_FOUND&&code!=ERROR_PATH_NOT_FOUND)return false;
        DWORD mounted_serial=0;
        return GetVolumeInformationW(path.root_path().c_str(),nullptr,0,&mounted_serial,nullptr,nullptr,nullptr,0)&&mounted_serial==volume_id;
    }
};
BY_HANDLE_FILE_INFORMATION identity(const std::filesystem::path& path) {
    Handle handle(CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    if (handle.value == INVALID_HANDLE_VALUE) throw IdentityReadError(GetLastError());
    BY_HANDLE_FILE_INFORMATION info{};
    if (!GetFileInformationByHandle(handle.value, &info)) throw IdentityReadError(GetLastError());
    if (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) throw std::runtime_error("Reparse point refused");
    return info;
}
std::uint64_t file_id(const BY_HANDLE_FILE_INFORMATION& info) { return (std::uint64_t(info.nFileIndexHigh) << 32) | info.nFileIndexLow; }
void reconcile_legacy_restore(TrashEntry& entry) {
    // Older journals marked even temporary identity errors as unavailable.
    // Only the recorded recycled identity may become retryable, never queued.
    const auto bin_path=from_utf8(entry.recycled_path);
    try {
        const auto info=identity(bin_path);
        if(file_id(info)!=entry.file_id||info.dwVolumeSerialNumber!=entry.volume_id)return;
    }catch(const IdentityReadError& error){
        if(error.confirms_absence(bin_path,entry.volume_id))return;
    }catch(const std::exception&){return;}
    entry.in_bin=true;
    entry.state=TrashState::failed;
}
std::uint64_t modified_filetime(const BY_HANDLE_FILE_INFORMATION& info) {
    return (std::uint64_t(info.ftLastWriteTime.dwHighDateTime) << 32) | info.ftLastWriteTime.dwLowDateTime;
}
std::uint64_t file_bytes(const BY_HANDLE_FILE_INFORMATION& info) {
    return (std::uint64_t(info.nFileSizeHigh) << 32) | info.nFileSizeLow;
}
void verify_file_metadata(const TrashEntry& task, const BY_HANDLE_FILE_INFORMATION& info) {
    if (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
        if(task.expected_filetime)throw std::runtime_error("The item changed since the scan; rescan before recycling it");
        return;
    }
    const auto ticks = modified_filetime(info);
    const auto seconds = static_cast<std::int64_t>(ticks / 10000000ULL) - 11644473600LL;
    const bool changed = task.expected_filetime
        ? ticks != task.expected_filetime || file_bytes(info) != task.bytes
        : task.expected_modified && (seconds != task.expected_modified || (task.bytes && file_bytes(info) != task.bytes));
    if (changed) throw std::runtime_error("The item changed since the scan; rescan before recycling it");
}
json encode(const TrashEntry& e) {
    return {{"schemaVersion",1},{"id",e.id},{"originalPath",e.original_path},{"recycledPath",e.recycled_path},
        {"recycledPidl",e.recycled_pidl},{"restoredPath",e.restored_path},{"error",e.error},{"bytes",e.bytes},
        {"fileId",e.file_id},{"volumeId",e.volume_id},{"queuedOrder",e.queued_order},{"createdAt",e.created_at},{"readyAt",e.ready_at},
        {"recycledAt",e.recycled_at},{"restoredAt",e.restored_at},{"expectedModified",e.expected_modified},{"expectedFiletime",e.expected_filetime},
        {"state",trash_state_name(e.state)},{"action",e.action==TrashAction::recycle?"recycle":"restore"},
        {"inBin",e.in_bin},{"directory",e.directory},{"identityRecorded",e.identity_recorded},{"cancelRequested",e.cancel_requested}};
}
TrashEntry decode(const json& v) {
    if(v.at("schemaVersion")!=1)throw std::runtime_error("Unsupported Recycle Bin history version");
    TrashEntry e; e.id=v.at("id"); e.original_path=v.at("originalPath");e.recycled_path=v.value("recycledPath",std::string());
    e.recycled_pidl=v.value("recycledPidl",std::string());e.restored_path=v.value("restoredPath",std::string());e.error=v.value("error",std::string());
    e.bytes=v.value("bytes",0ULL);e.file_id=v.value("fileId",0ULL);e.volume_id=v.value("volumeId",0ULL);
    e.created_at=v.at("createdAt");e.ready_at=v.at("readyAt");e.recycled_at=v.value("recycledAt",0LL);e.restored_at=v.value("restoredAt",0LL);
    e.queued_order=v.value("queuedOrder",static_cast<std::uint64_t>(e.created_at));
    e.expected_modified=v.value("expectedModified",0LL);e.in_bin=v.value("inBin",false);e.directory=v.value("directory",false);
    e.expected_filetime=v.value("expectedFiletime",0ULL);
    e.identity_recorded=v.value("identityRecorded",e.file_id!=0);
    e.action=v.at("action")=="restore"?TrashAction::restore:TrashAction::recycle;
    const std::string state=v.at("state");bool found=false;
    for(auto s:{TrashState::queued,TrashState::running,TrashState::trashed,TrashState::restored,TrashState::cancelled,TrashState::failed,TrashState::unavailable,TrashState::interrupted})
        if(state==trash_state_name(s)){e.state=s;found=true;break;}
    if(!found)throw std::runtime_error("Invalid task state in Recycle Bin history");
    return e;
}
std::string item_path(IShellItem* item, SIGDN kind) {
    PWSTR text=nullptr; if(!item||FAILED(item->GetDisplayName(kind,&text)))return {};
    const auto value=utf8(text);CoTaskMemFree(text);return value;
}
std::string item_pidl(IShellItem* item) {
    PIDLIST_ABSOLUTE pidl=nullptr;check(SHGetIDListFromObject(item,&pidl),"Cannot record recycled item");
    const auto length=ILGetSize(pidl);const auto* data=reinterpret_cast<const unsigned char*>(pidl);
    constexpr char hex[]="0123456789abcdef";std::string value;value.reserve(length*2);
    for(UINT i=0;i<length;++i){value+=hex[data[i]>>4];value+=hex[data[i]&15];}CoTaskMemFree(pidl);return value;
}
ComPtr<IShellItem> bind_pidl(const std::string& hex) {
    if(hex.size()<4||hex.size()>131072||hex.size()%2)throw std::runtime_error("Invalid recycled item identity");
    std::vector<unsigned char> bytes(hex.size()/2);
    auto digit=[](char c)->unsigned {if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;throw std::runtime_error("Invalid recycled item identity");};
    for(std::size_t i=0;i<bytes.size();++i)bytes[i]=static_cast<unsigned char>((digit(hex[i*2])<<4)|digit(hex[i*2+1]));
    std::size_t offset=0;bool valid=false;
    while(offset+2<=bytes.size()){
        const auto length=unsigned(bytes[offset])|(unsigned(bytes[offset+1])<<8);
        if(length==0){valid=offset+2==bytes.size();break;}
        if(length<2||offset+length>bytes.size())break;offset+=length;
    }
    if(!valid)throw std::runtime_error("Invalid recycled item identity");
    ComPtr<IShellItem> item;check(SHCreateItemFromIDList(reinterpret_cast<PCIDLIST_ABSOLUTE>(bytes.data()),IID_PPV_ARGS(&item)),"Recycled item is unavailable");return item;
}
struct Sink final : IFileOperationProgressSink {
    std::atomic<ULONG> references{1};
    std::function<bool()> cancelled;
    std::function<void(IShellItem*)> on_recycled;
    std::function<void(IShellItem*)> on_restored;
    bool restoring=false, observed=false;
    HRESULT outcome=E_PENDING;
    std::string restored_path;
    std::string source_key;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** output) override {
        if(!output)return E_POINTER;*output=nullptr;
        if(id==IID_IUnknown||id==IID_IFileOperationProgressSink){*output=static_cast<IFileOperationProgressSink*>(this);AddRef();return S_OK;}return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override{return ++references;}
    ULONG STDMETHODCALLTYPE Release() override{const auto count=--references;if(!count)delete this;return count;}
    HRESULT stop() {return cancelled&&cancelled()?E_ABORT:S_OK;}
    HRESULT STDMETHODCALLTYPE StartOperations() override{return stop();}
    HRESULT STDMETHODCALLTYPE FinishOperations(HRESULT) override{return S_OK;}
    HRESULT STDMETHODCALLTYPE PreRenameItem(DWORD,IShellItem*,LPCWSTR) override{return E_ABORT;}
    HRESULT STDMETHODCALLTYPE PostRenameItem(DWORD,IShellItem*,LPCWSTR,HRESULT,IShellItem*) override{return S_OK;}
    HRESULT STDMETHODCALLTYPE PreMoveItem(DWORD flags,IShellItem*,IShellItem*,LPCWSTR) override{
        return restoring&&!(flags&TSF_OVERWRITE_EXIST)?stop():E_ABORT;
    }
    HRESULT STDMETHODCALLTYPE PostMoveItem(DWORD,IShellItem*,IShellItem*,LPCWSTR,HRESULT result,IShellItem* created) override{
        observed=true;outcome=result;
        if(SUCCEEDED(result)&&created){restored_path=item_path(created,SIGDN_FILESYSPATH);try{on_restored(created);}catch(...){outcome=E_FAIL;return E_FAIL;}}return S_OK;
    }
    HRESULT STDMETHODCALLTYPE PreCopyItem(DWORD,IShellItem*,IShellItem*,LPCWSTR) override{return E_ABORT;}
    HRESULT STDMETHODCALLTYPE PostCopyItem(DWORD,IShellItem*,IShellItem*,LPCWSTR,HRESULT,IShellItem*) override{return S_OK;}
    HRESULT STDMETHODCALLTYPE PreDeleteItem(DWORD flags,IShellItem*) override{
        // The Shell removes this flag for a permanent-delete fallback. Abort it.
        return !restoring&&(flags&TSF_DELETE_RECYCLE_IF_POSSIBLE)?stop():E_ABORT;
    }
    HRESULT STDMETHODCALLTYPE PostDeleteItem(DWORD,IShellItem* source,HRESULT result,IShellItem* recycled) override{
        if(trash_path_key(from_utf8(item_path(source,SIGDN_FILESYSPATH)))!=source_key)return S_OK;
        observed=true;outcome=result;
        if(SUCCEEDED(result)&&recycled){try{on_recycled(recycled);}catch(...){outcome=E_FAIL;return E_FAIL;}}
        else if(SUCCEEDED(result))outcome=E_FAIL;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE PreNewItem(DWORD,IShellItem*,LPCWSTR) override{return E_ABORT;}
    HRESULT STDMETHODCALLTYPE PostNewItem(DWORD,IShellItem*,LPCWSTR,LPCWSTR,DWORD,HRESULT,IShellItem*) override{return S_OK;}
    HRESULT STDMETHODCALLTYPE UpdateProgress(UINT,UINT) override{return stop();}
    HRESULT STDMETHODCALLTYPE ResetTimer() override{return S_OK;}
    HRESULT STDMETHODCALLTYPE PauseTimer() override{return S_OK;}
    HRESULT STDMETHODCALLTYPE ResumeTimer() override{return S_OK;}
};
}
std::int64_t trash_now_ms(){return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();}
const char* trash_state_name(TrashState state){
    switch(state){case TrashState::queued:return "queued";case TrashState::running:return "running";case TrashState::trashed:return "trashed";
    case TrashState::restored:return "restored";case TrashState::cancelled:return "cancelled";case TrashState::unavailable:return "unavailable";
    case TrashState::interrupted:return "interrupted";default:return "failed";}
}
bool trash_pending(const TrashEntry&e){return e.state==TrashState::queued||e.state==TrashState::running;}
bool trash_path_within(const std::string& child, const std::string& parent) {
    if (parent.empty() || child.compare(0, parent.size(), parent) != 0) return false;
    return child.size() == parent.size() || parent.back() == '\\' || child[parent.size()] == '\\';
}
std::string trash_path_key(const std::filesystem::path& path){
    auto value=path.lexically_normal().native();while(value.size()>3&&value.back()==L'\\')value.pop_back();
    std::wstring lower(value.size(),L'\0');
    LCMapStringEx(LOCALE_NAME_INVARIANT,LCMAP_LOWERCASE,value.data(),static_cast<int>(value.size()),lower.data(),static_cast<int>(lower.size()),nullptr,nullptr,0);
    return utf8(lower);
}
TrashQueue::TrashQueue(std::filesystem::path directory,unsigned grace_seconds):directory_(std::filesystem::absolute(directory).lexically_normal()),grace_seconds_(grace_seconds){
    worker_=std::thread([this]{run();});
}
TrashQueue::~TrashQueue(){
    {std::lock_guard lock(mutex_);stopping_=true;active_cancel_=true;}
    condition_.notify_all();if(worker_.joinable())worker_.join();
}
void TrashQueue::changed(std::size_t index){
    const auto& entry=model_.entries[index];
    if(entry.state==TrashState::queued)queued_.insert(index);else queued_.erase(index);
    events_.push_back(entry);++model_.revision;condition_.notify_all();
}
TrashSnapshot TrashQueue::snapshot()const{std::lock_guard lock(mutex_);return model_;}
std::uint64_t TrashQueue::revision()const{std::lock_guard lock(mutex_);return model_.revision;}
std::vector<std::string> TrashQueue::enqueue(const std::vector<TrashRequest>& requests){
    std::vector<std::pair<std::string,TrashRequest>> items;
    const auto state_key=trash_path_key(directory_);
    for(auto request:requests){request.path=absolute_path(request.path);const auto key=trash_path_key(request.path);
        if(trash_path_within(state_key,key)||trash_path_within(key,state_key))throw std::invalid_argument("The application history directory and its parents cannot be recycled");
        items.emplace_back(key,std::move(request));}
    std::sort(items.begin(),items.end(),[](const auto&a,const auto&b){return a.first<b.first;});
    std::vector<std::pair<std::string,TrashRequest>> normalized;
    std::unordered_set<std::string> accepted;
    for(auto& item:items){bool covered=accepted.count(item.first)!=0;
        for(auto separator=item.first.find_last_of('\\');!covered&&separator!=std::string::npos&&separator>2;separator=item.first.find_last_of('\\',separator-1))
            covered=accepted.count(item.first.substr(0,separator))!=0;
        if(!covered){accepted.insert(item.first);normalized.push_back(std::move(item));}
    }
    std::lock_guard lock(mutex_);
    if(!model_.ready||!model_.storage_error.empty())throw std::runtime_error(model_.storage_error.empty()?"Recycle Bin history is loading":model_.storage_error);
    std::vector<std::string> pending_keys;std::unordered_set<std::string> pending_set;
    for(const auto&e:model_.entries)if(trash_pending(e)){auto key=trash_path_key(from_utf8(e.original_path));pending_set.insert(key);pending_keys.push_back(std::move(key));}
    std::sort(pending_keys.begin(),pending_keys.end());
    for(const auto&item:normalized){
        const auto prefix=item.first+'\\';
        const auto next=std::lower_bound(pending_keys.begin(),pending_keys.end(),prefix);
        bool overlaps=pending_set.count(item.first)||(next!=pending_keys.end()&&next->compare(0,prefix.size(),prefix)==0);
        for(auto separator=item.first.find_last_of('\\');!overlaps&&separator!=std::string::npos&&separator>2;separator=item.first.find_last_of('\\',separator-1))
            overlaps=pending_set.count(item.first.substr(0,separator))!=0;
        if(overlaps)throw std::invalid_argument("An overlapping item already has a pending task");
    }
    std::vector<std::string> ids;
    for(const auto&item:normalized){
        GUID guid{};check(CoCreateGuid(&guid),"Cannot create task ID");wchar_t id[40]{};StringFromGUID2(guid,id,40);
        TrashEntry e;e.id=utf8(id);e.original_path=utf8(item.second.path);e.bytes=item.second.bytes;e.expected_modified=item.second.expected_modified;e.expected_filetime=item.second.expected_filetime;
        e.created_at=trash_now_ms();e.ready_at=e.created_at+static_cast<std::int64_t>(grace_seconds_)*1000;e.queued_order=++next_order_;
        ids.push_back(e.id);model_.entries.push_back(std::move(e));changed(model_.entries.size()-1);
    }return ids;
}
bool TrashQueue::cancel(const std::string&id){
    std::lock_guard lock(mutex_);if(!model_.ready||!model_.storage_error.empty())return false;
    for(std::size_t i=0;i<model_.entries.size();++i){auto& e=model_.entries[i];if(e.id!=id||!trash_pending(e))continue;
        if(e.state==TrashState::running){e.cancel_requested=true;active_cancel_=true;}
        else{e.state=TrashState::cancelled;e.error.clear();}changed(i);return true;
    }return false;
}
bool TrashQueue::restore(const std::string&id){
    return restore_many({id})!=0;
}
std::size_t TrashQueue::restore_many(const std::vector<std::string>&ids){
    std::lock_guard lock(mutex_);if(!model_.ready||!model_.storage_error.empty())return 0;
    std::unordered_set<std::string> selected(ids.begin(),ids.end());std::vector<std::size_t> entries;
    for(std::size_t i=0;i<model_.entries.size();++i){const auto& e=model_.entries[i];if(selected.count(e.id)&&e.in_bin&&!trash_pending(e)&&!e.recycled_pidl.empty())entries.push_back(i);}
    // Parent folders must be restored before separately recycled descendants.
    std::sort(entries.begin(),entries.end(),[&](auto i,auto j){
        const auto& a=model_.entries[i].original_path;const auto& b=model_.entries[j].original_path;
        return a.size()!=b.size()?a.size()<b.size():a<b;
    });
    for(auto i:entries){auto& e=model_.entries[i];e.action=TrashAction::restore;e.state=TrashState::queued;e.ready_at=trash_now_ms();e.queued_order=++next_order_;e.cancel_requested=false;e.error.clear();changed(i);}
    return entries.size();
}
void TrashQueue::pause(bool paused){std::lock_guard lock(mutex_);model_.paused=paused;++model_.revision;condition_.notify_all();}
void TrashQueue::run() noexcept {
    const auto com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    try{
        check(com,"Cannot initialize Windows Recycle Bin worker");std::filesystem::create_directories(directory_);
        Handle ownership(CreateFileW((directory_/L"owner.lock").c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr));
        if(ownership.value==INVALID_HANDLE_VALUE)throw std::runtime_error("Recycle Bin history is already owned by another application instance, or cannot be opened");
        const auto journal_path=directory_/L"history.jsonl";
        std::vector<TrashEntry> loaded;std::unordered_map<std::string,std::size_t> indices;
        std::unordered_set<std::size_t> legacy_unavailable;
        std::uint64_t good_bytes=0;bool incomplete_tail=false;
        {
            std::ifstream file(journal_path,std::ios::binary);std::string line;
            while(std::getline(file,line)){
                if(file.eof()){incomplete_tail=true;break;}
                const auto record=json::parse(line);
                const auto entry=decode(record);
                auto [it,inserted]=indices.emplace(entry.id,loaded.size());if(inserted)loaded.push_back(entry);else loaded[it->second]=entry;
                if(!record.contains("expectedFiletime")&&entry.state==TrashState::unavailable&&entry.action==TrashAction::restore&&
                   entry.identity_recorded&&entry.recycled_at&&!entry.restored_at&&!entry.in_bin&&!entry.recycled_path.empty()&&!entry.recycled_pidl.empty()){
                    legacy_unavailable.insert(it->second);
                }else legacy_unavailable.erase(it->second);
                good_bytes+=line.size()+1;
            }
        }
        Handle journal(CreateFileW(journal_path.c_str(),GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_WRITE_THROUGH,nullptr));
        if(journal.value==INVALID_HANDLE_VALUE)throw std::runtime_error("Cannot write Recycle Bin history");
        if(incomplete_tail){LARGE_INTEGER end{};end.QuadPart=static_cast<LONGLONG>(good_bytes);
            if(!SetFilePointerEx(journal.value,end,nullptr,FILE_BEGIN)||!SetEndOfFile(journal.value))throw std::runtime_error("Cannot recover interrupted history append");}
        LARGE_INTEGER end{};if(!SetFilePointerEx(journal.value,end,nullptr,FILE_END))throw std::runtime_error("Cannot seek history");
        bool storage_broken=false;
        auto flush_events=[&]{
            if(storage_broken)throw std::runtime_error("History write failed; further Recycle Bin operations have stopped");
            for(;;){TrashEntry event;
                {std::lock_guard lock(mutex_);if(events_.empty())break;event=events_.front();}
                const auto text=encode(event).dump(-1,' ',false,json::error_handler_t::replace)+"\n";DWORD written=0;
                if(!WriteFile(journal.value,text.data(),static_cast<DWORD>(text.size()),&written,nullptr)||written!=text.size()||!FlushFileBuffers(journal.value)){
                    storage_broken=true;
                    throw std::runtime_error("History write failed; further Recycle Bin operations have stopped");
                }
                {std::lock_guard lock(mutex_);events_.pop_front();}
            }
        };
        for(auto index:legacy_unavailable)reconcile_legacy_restore(loaded[index]);
        {std::lock_guard lock(mutex_);model_.entries=std::move(loaded);
            for(auto index:legacy_unavailable)changed(index);
            for(std::size_t i=0;i<model_.entries.size();++i){
                auto& e=model_.entries[i];
                next_order_=std::max(next_order_,e.queued_order);
                if(e.state==TrashState::running){e.state=e.in_bin?TrashState::trashed:(e.action==TrashAction::restore&&e.restored_at)?TrashState::restored:TrashState::interrupted;e.error="Application stopped during this operation. Check the Windows Recycle Bin before retrying.";changed(i);}
                if(e.state==TrashState::queued){model_.paused=true;queued_.insert(i);}
            }
            model_.ready=true;++model_.revision;
        }
        for(;;){
            flush_events();TrashEntry task;bool prepare=false;
            std::size_t task_index=0;
            {
                std::unique_lock lock(mutex_);if(stopping_)break;
                const auto now=trash_now_ms();
                std::int64_t deadline=0;
                bool found=false;
                for(auto index:queued_){
                    const auto& entry=model_.entries[index];
                    if(entry.action==TrashAction::recycle&&!entry.identity_recorded){
                        task_index=index;prepare=true;found=true;break;
                    }
                    if(model_.paused)continue;
                    if(entry.ready_at>now){
                        if(!deadline||entry.ready_at<deadline)deadline=entry.ready_at;
                    }else if(!found||entry.queued_order<model_.entries[task_index].queued_order){
                        task_index=index;found=true;
                    }
                }
                if(!found){
                    const auto revision=model_.revision;
                    auto wake=[&]{return stopping_||!events_.empty()||model_.revision!=revision;};
                    if(deadline)condition_.wait_until(lock,std::chrono::system_clock::time_point(std::chrono::milliseconds(deadline)),wake);
                    else condition_.wait(lock,wake);
                    continue;
                }
                auto& entry=model_.entries[task_index];
                if(!prepare){entry.state=TrashState::running;entry.cancel_requested=false;active_cancel_=false;changed(task_index);}
                task=entry;
            }
            if(prepare){
                try{const auto path=absolute_path(from_utf8(task.original_path));
                    if(GetDriveTypeW(path.root_path().c_str())!=DRIVE_FIXED)throw std::runtime_error("Only local fixed drives are supported for recoverable recycling");
                    reject_links(path);const auto info=identity(path);
                    verify_file_metadata(task,info);
                    task.file_id=file_id(info);task.volume_id=info.dwVolumeSerialNumber;task.directory=(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)!=0;task.identity_recorded=true;
                    if(!task.directory){task.expected_filetime=modified_filetime(info);task.bytes=file_bytes(info);}
                }catch(const std::exception&e){task.state=TrashState::failed;task.error=e.what();}
                {std::lock_guard lock(mutex_);auto& entry=model_.entries[task_index];if(entry.state==TrashState::queued){entry=task;changed(task_index);}}
                continue;
            }
            flush_events();
            auto publish=[&]{std::lock_guard lock(mutex_);model_.entries[task_index]=task;changed(task_index);};
            try{
                const auto original=absolute_path(from_utf8(task.original_path));
                if(task.action==TrashAction::recycle){
                    if(GetDriveTypeW(original.root_path().c_str())!=DRIVE_FIXED)throw std::runtime_error("Only local fixed drives are supported for recoverable recycling");
                    reject_links(original);const auto info=identity(original);
                    verify_file_metadata(task,info);
                    if(task.file_id!=file_id(info)||task.volume_id!=info.dwVolumeSerialNumber)throw std::runtime_error("The queued file was replaced; rescan before recycling it");
                }
                ComPtr<IFileOperation> operation;check(CoCreateInstance(CLSID_FileOperation,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&operation)),"Cannot create Shell operation");
                ComPtr<Sink> sink;sink.Attach(new Sink);sink->restoring=task.action==TrashAction::restore;sink->source_key=trash_path_key(original);
                sink->cancelled=[&]{return stopping_.load()||active_cancel_.load();};
                DWORD flags=FOF_SILENT|FOF_NOERRORUI|FOF_NOCONFIRMATION|FOFX_EARLYFAILURE|FOF_NO_CONNECTED_ELEMENTS;
                if(task.action==TrashAction::recycle){
                    flags|=FOFX_RECYCLEONDELETE|FOFX_ADDUNDORECORD|FOF_ALLOWUNDO;
                    sink->on_recycled=[&](IShellItem* recycled){
                        task.recycled_pidl=item_pidl(recycled);task.recycled_path=item_path(recycled,SIGDN_FILESYSPATH);
                        task.in_bin=true;task.recycled_at=trash_now_ms();task.error.clear();publish();flush_events();
                    };
                    check(operation->SetOperationFlags(flags),"Cannot configure recycling");
                    ComPtr<IShellItem> item;check(SHCreateItemFromParsingName(original.c_str(),nullptr,IID_PPV_ARGS(&item)),"Cannot find source");
                    sink->source_key=trash_path_key(from_utf8(item_path(item.Get(),SIGDN_FILESYSPATH)));
                    check(operation->DeleteItem(item.Get(),sink.Get()),"Cannot queue recycling");
                }else{
                    sink->on_restored=[&](IShellItem* restored){task.in_bin=false;task.restored_at=trash_now_ms();task.restored_path=item_path(restored,SIGDN_FILESYSPATH);task.error.clear();publish();flush_events();};
                    reject_links(original,true);
                    if(GetFileAttributesW(original.c_str())!=INVALID_FILE_ATTRIBUTES)throw std::runtime_error("Restore conflict: the original path already exists. Move or rename that item first.");
                    if(GetLastError()!=ERROR_FILE_NOT_FOUND&&GetLastError()!=ERROR_PATH_NOT_FOUND)throw std::runtime_error("Cannot check the original destination");
                    // Check the recorded filesystem identity before binding a possibly stale Shell PIDL.
                    if(task.recycled_path.empty())throw std::runtime_error("The recycled item identity changed or is unavailable");
                    const auto bin_path=from_utf8(task.recycled_path);
                    BY_HANDLE_FILE_INFORMATION info{};
                    try{info=identity(bin_path);}
                    catch(const IdentityReadError& error){
                        if(error.confirms_absence(bin_path,task.volume_id)){
                            task.in_bin=false;task.state=TrashState::unavailable;
                        }
                        throw;
                    }
                    if(task.file_id!=file_id(info)||task.volume_id!=info.dwVolumeSerialNumber){
                        task.in_bin=false;task.state=TrashState::unavailable;
                        throw std::runtime_error("The recycled item identity changed");
                    }
                    auto item=bind_pidl(task.recycled_pidl);
                    const auto actual_bin_path=item_path(item.Get(),SIGDN_FILESYSPATH);
                    if(actual_bin_path.empty()||trash_path_key(from_utf8(actual_bin_path))!=trash_path_key(from_utf8(task.recycled_path)))
                        throw std::runtime_error("The recycled item identity changed or is unavailable");
                    std::filesystem::create_directories(original.parent_path());reject_links(original.parent_path());
                    ComPtr<IShellItem> parent;check(SHCreateItemFromParsingName(original.parent_path().c_str(),nullptr,IID_PPV_ARGS(&parent)),"Cannot find restore destination");
                    check(operation->SetOperationFlags(flags|FOF_RENAMEONCOLLISION),"Cannot configure restoration");
                    check(operation->MoveItem(item.Get(),parent.Get(),original.filename().c_str(),sink.Get()),"Cannot queue restoration");
                }
                const auto result=operation->PerformOperations();BOOL aborted=FALSE;operation->GetAnyOperationsAborted(&aborted);
                if(task.action==TrashAction::recycle&&task.in_bin){task.state=TrashState::trashed;}
                else if(task.action==TrashAction::restore&&sink->observed&&SUCCEEDED(sink->outcome)){
                    task.in_bin=false;task.state=TrashState::restored;task.restored_at=trash_now_ms();task.restored_path=sink->restored_path;task.error.clear();
                }else if(active_cancel_||stopping_){task.state=TrashState::cancelled;task.error.clear();}
                else{check(result,"Windows operation failed");if(aborted||!sink->observed)throw std::runtime_error("Windows cancelled the operation; no permanent-delete fallback was allowed");check(sink->outcome,"Windows operation failed");}
            }catch(const std::exception&e){if(task.state!=TrashState::unavailable&&task.state!=TrashState::trashed)task.state=TrashState::failed;task.error=e.what();}
            task.cancel_requested=false;publish();flush_events();
        }
        flush_events();
    }catch(const std::exception&e){std::lock_guard lock(mutex_);model_.storage_error=e.what();model_.paused=true;model_.ready=true;++model_.revision;}
    catch(...){std::lock_guard lock(mutex_);model_.storage_error="Recycle Bin worker failed";model_.paused=true;model_.ready=true;++model_.revision;}
    if(SUCCEEDED(com))CoUninitialize();
}
}
