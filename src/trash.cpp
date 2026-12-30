#include <cydsize/trash.hpp>
#include <cydsize/scanner.hpp>
#include <nlohmann/json.hpp>
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#include <wrl/client.h>
#include <algorithm>
#include <chrono>
#include "trash_journal.hpp"
#include "trash_errors.hpp"
#include <charconv>
#include <cstdio>
#include <exception>
#include <memory>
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
    char hex[16]{};
    std::snprintf(hex,sizeof(hex),"0x%08X",static_cast<unsigned>(error));
    auto text = value ? utf8(value) : "";
    if (value) LocalFree(value);
    while (!text.empty() && (text.back() == '\r' || text.back() == '\n')) text.pop_back();
    if(text.empty())if(auto advice=detail::trash_advice(error))text=advice;
    return text.empty()?hex:text+" ["+hex+"]";
}
struct WindowsError : std::runtime_error {
    HRESULT result;
    WindowsError(HRESULT hr,const std::string& context)
        : std::runtime_error(context+": "+error_text(hr)),result(hr){}
};
void check(HRESULT value, const char* message) {
    if (FAILED(value)) throw WindowsError(value,message);
}
void record_error(TrashEntry& task,const std::exception& e) {
    if(task.state!=TrashState::unavailable)task.state=TrashState::failed;
    task.windows_error=0;
    if(const auto* failure=dynamic_cast<const WindowsError*>(&e))
        task.windows_error=static_cast<std::uint32_t>(failure->result);
    task.error=e.what();
}
std::filesystem::path normal_local_path(const std::filesystem::path& path) {
    const auto& s=path.native();
    if(s.size()>=7&&s.compare(0,4,L"\\\\?\\")==0&&s[5]==L':'&&s[6]==L'\\'&&
       ((s[4]>=L'a'&&s[4]<=L'z')||(s[4]>=L'A'&&s[4]<=L'Z')))return s.substr(4);
    return path;
}
std::filesystem::path file_path(const std::filesystem::path& path) {
    if(path.is_absolute()&&path.root_name().native().size()==2)
        return L"\\\\?\\"+path.native();
    return path;
}
ComPtr<IShellItem> shell_item(const std::filesystem::path& path,const char* context) {
    ComPtr<IShellItem> item;
    auto hr=SHCreateItemFromParsingName(path.c_str(),nullptr,IID_PPV_ARGS(&item));
    if(FAILED(hr)&&path.native().size()>=MAX_PATH){
        const auto retry=SHCreateItemFromParsingName(file_path(path).c_str(),nullptr,IID_PPV_ARGS(&item));
        if(SUCCEEDED(retry))return item;
        if(hr==E_INVALIDARG||hr==HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND)||hr==HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND))
            hr=HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
    }
    check(hr,context);
    return item;
}
std::filesystem::path absolute_path(const std::filesystem::path& path) {
    if (path.empty()) throw std::invalid_argument("Empty path");
    auto local = normal_local_path(path);
    auto result = (local.is_absolute()?local:std::filesystem::absolute(local)).lexically_normal();
    while (result != result.root_path() && result.filename().empty()) result = result.parent_path();
    if (result == result.root_path() || result.root_name().native().size() != 2 || result.native().find(L':', 2) != std::wstring::npos)
        throw std::invalid_argument("A local file or folder is required; volume roots, UNC and device paths cannot be recycled");
    return result;
}
void reject_links(const std::filesystem::path& path, bool allow_missing_leaf = false) {
    auto part = path.root_path();
    for (const auto& component : path.relative_path()) {
        part /= component;
        const auto attributes = GetFileAttributesW(file_path(part).c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES) {
            const auto error = GetLastError();
            if (allow_missing_leaf && (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND)) continue;
            throw WindowsError(HRESULT_FROM_WIN32(error),"Cannot access "+utf8(part));
        }
        if (attributes & FILE_ATTRIBUTE_REPARSE_POINT) throw std::runtime_error("Reparse points and paths through junctions cannot be recycled/restored");
    }
}
struct IdentityReadError : WindowsError {
    DWORD code;
    explicit IdentityReadError(DWORD value) : WindowsError(HRESULT_FROM_WIN32(value),"Cannot read item information"), code(value) {}
    bool confirms_absence(const std::filesystem::path& path,std::uint64_t volume_id) const {
        if(code!=ERROR_FILE_NOT_FOUND&&code!=ERROR_PATH_NOT_FOUND)return false;
        DWORD mounted_serial=0;
        return GetVolumeInformationW(path.root_path().c_str(),nullptr,0,&mounted_serial,nullptr,nullptr,nullptr,0)&&mounted_serial==volume_id;
    }
};
BY_HANDLE_FILE_INFORMATION identity(const std::filesystem::path& path) {
    Handle handle(CreateFileW(file_path(path).c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    if (handle.value == INVALID_HANDLE_VALUE) throw IdentityReadError(GetLastError());
    BY_HANDLE_FILE_INFORMATION info{};
    if (!GetFileInformationByHandle(handle.value, &info)) throw IdentityReadError(GetLastError());
    if (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) throw std::runtime_error("Reparse point refused");
    return info;
}
std::uint64_t file_id(const BY_HANDLE_FILE_INFORMATION& info) { return (std::uint64_t(info.nFileIndexHigh) << 32) | info.nFileIndexLow; }
// Some volumes expose short names for existing folders. Keep the leaf name
// intact and verify that the alias addresses the same parent before using it.
std::filesystem::path shell_parent(const std::filesystem::path& path) {
    if(path.native().size()<MAX_PATH)return path.parent_path();
    const auto parent=path.parent_path();
    const auto full=file_path(parent);
    const auto size=GetShortPathNameW(full.c_str(),nullptr,0);
    if(!size)return parent;
    std::wstring buffer(size,L'\0');
    const auto length=GetShortPathNameW(full.c_str(),buffer.data(),size);
    if(!length||length>=size)return parent;
    buffer.resize(length);
    const auto alias=normal_local_path(buffer);
    if(alias.native().size()>=parent.native().size())return parent;
    reject_links(alias);
    const auto actual=identity(parent),candidate=identity(alias);
    if(actual.dwVolumeSerialNumber!=candidate.dwVolumeSerialNumber||file_id(actual)!=file_id(candidate))
        throw std::runtime_error("Windows resolved a different path. Refresh the scan before retrying.");
    return alias;
}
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
// An application-managed bin is used only after an explicit force-bin request
// and a Windows refusal. The item stays on the same volume; no copy or unlink.
std::filesystem::path recovery_path(const TrashEntry& task,const std::filesystem::path& history){
    const auto original=absolute_path(from_utf8(task.original_path));
    const auto base=trash_path_key(history.root_path())==trash_path_key(original.root_path())
        ? history/L"recovery" : original.root_path()/L".CyDSize-Recovery";
    GUID guid{};
    if(task.id.size()!=38||FAILED(CLSIDFromString(from_utf8(task.id).c_str(),&guid)))
        throw std::runtime_error("Invalid recycled item identity");
    wchar_t name[40]{};StringFromGUID2(guid,name,40);
    return base/name;
}
void verify_target(const TrashEntry& task,const std::filesystem::path& path,const std::filesystem::path& history){
    const auto key=trash_path_key(path),storage=trash_path_key(history);
    if(trash_path_within(key,storage)||trash_path_within(storage,key)||
       trash_path_within(key,trash_path_key(path.root_path()/L".CyDSize-Recovery"))||
       trash_path_within(key,trash_path_key(path.root_path()/L"$Recycle.Bin")))
        throw std::runtime_error("The application history directory and its parents cannot be recycled");
    if(GetDriveTypeW(path.root_path().c_str())!=DRIVE_FIXED)
        throw std::runtime_error("Only local fixed drives are supported for recoverable recycling");
    if(!task.identity_recorded||!task.file_id)throw std::runtime_error("Cannot verify item identity. Scan again.");
}
void require_same(const TrashEntry& task,const BY_HANDLE_FILE_INFORMATION& info){
    if(task.file_id!=file_id(info)||task.volume_id!=info.dwVolumeSerialNumber||
       task.directory!=bool(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY))
        throw std::runtime_error("The queued file was replaced; rescan before recycling it");
    verify_file_metadata(task,info);
}
bool matches_item(const TrashEntry& task,const std::filesystem::path& path) {
    try{reject_links(path);require_same(task,identity(path));return true;}catch(...){return false;}
}
void checked_rename(const TrashEntry& task,const std::filesystem::path& source,const std::filesystem::path& destination){
    reject_links(source);
    reject_links(destination.parent_path());
    Handle handle(CreateFileW(file_path(source).c_str(),DELETE|FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,
        nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    if(handle.value==INVALID_HANDLE_VALUE)throw WindowsError(HRESULT_FROM_WIN32(GetLastError()),"Cannot move item");
    BY_HANDLE_FILE_INFORMATION info{};
    if(!GetFileInformationByHandle(handle.value,&info))throw IdentityReadError(GetLastError());
    if(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)throw std::runtime_error("Reparse point refused");
    require_same(task,info);
    const auto name=file_path(destination).native();
    const auto size=static_cast<DWORD>(name.size()*sizeof(wchar_t));
    std::vector<unsigned char> bytes(sizeof(FILE_RENAME_INFO)+size,0);
    auto* rename=reinterpret_cast<FILE_RENAME_INFO*>(bytes.data());
    rename->ReplaceIfExists=FALSE;
    rename->FileNameLength=size;
    std::memcpy(rename->FileName,name.data(),size);
    if(!SetFileInformationByHandle(handle.value,FileRenameInfo,rename,static_cast<DWORD>(bytes.size()))){
        const auto error=GetLastError();
        if(error==ERROR_ALREADY_EXISTS||error==ERROR_FILE_EXISTS)
            throw std::runtime_error("Restore conflict: the original path already exists. Move or rename that item first.");
        throw WindowsError(HRESULT_FROM_WIN32(error),"Cannot move item");
    }
}
void local_move(TrashEntry& task,const std::filesystem::path& history,bool restoring){
    const auto original=absolute_path(from_utf8(task.original_path)),stored=recovery_path(task,history);
    verify_target(task,original,history);
    const auto& source=restoring?stored:original;
    const auto& destination=restoring?original:stored;
    if(restoring&&trash_path_key(from_utf8(task.recycled_path))!=trash_path_key(stored))
        throw std::runtime_error("The recycled item identity changed or is unavailable");
    reject_links(destination,true);
    if(GetFileAttributesW(file_path(destination).c_str())!=INVALID_FILE_ATTRIBUTES)
        throw std::runtime_error("Restore conflict: the original path already exists. Move or rename that item first.");
    std::filesystem::create_directories(file_path(destination.parent_path()));
    checked_rename(task,source,destination);
    task.error.clear();task.windows_error=0;
    task.in_bin=!restoring;task.local_bin=!restoring;
    if(restoring){
        task.state=TrashState::restored;task.restored_path=task.original_path;task.restored_at=trash_now_ms();
    }else{
        task.state=TrashState::trashed;task.recycled_path=utf8(stored);task.recycled_at=trash_now_ms();
        task.recycled_pidl.clear();
    }
}

// A permanent action has its own handle-based implementation. It cannot be
// reached by a Shell fallback. Pin directories until their children are done,
// open links themselves and never recurse into a junction or symbolic link.
void remove_confirmed(TrashEntry& task,const std::filesystem::path& history,const std::function<bool()>& cancelled){
    const auto original=absolute_path(from_utf8(task.original_path));
    verify_target(task,original,history);
    const auto target=task.local_bin?recovery_path(task,history):original;
    if(task.local_bin&&trash_path_key(from_utf8(task.recycled_path))!=trash_path_key(target))
        throw std::runtime_error("The recycled item identity changed or is unavailable");
    reject_links(target);
    struct Frame {
        Handle handle;
        std::filesystem::path path;
        HANDLE search=INVALID_HANDLE_VALUE;
        bool started=false,directory=false;
        ~Frame(){if(search!=INVALID_HANDLE_VALUE)FindClose(search);}
    };
    std::vector<std::unique_ptr<Frame>> stack;
    auto push=[&](const std::filesystem::path& path){
        auto frame=std::make_unique<Frame>();frame->path=path;
        frame->handle.value=CreateFileW(file_path(path).c_str(),DELETE|FILE_READ_ATTRIBUTES,
            FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        if(frame->handle.value==INVALID_HANDLE_VALUE){
            const auto code=GetLastError();
            throw WindowsError(HRESULT_FROM_WIN32(code),"Cannot access "+utf8(path));
        }
        BY_HANDLE_FILE_INFORMATION info{};
        if(!GetFileInformationByHandle(frame->handle.value,&info))throw IdentityReadError(GetLastError());
        const bool link=(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)!=0;
        if(stack.empty()){
            if(link)throw std::runtime_error("Reparse point refused");
            require_same(task,info);
        }
        frame->directory=!link&&(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY);
        stack.push_back(std::move(frame));
    };
    push(target);
    while(!stack.empty()){
        if(cancelled())throw std::runtime_error("Deletion stopped. Check the remaining items before retrying.");
        auto& current=*stack.back();
        if(current.directory){
            WIN32_FIND_DATAW data{};
            bool found;
            if(!current.started){
                current.started=true;
                current.search=FindFirstFileW((file_path(current.path)/L"*").c_str(),&data);
                found=current.search!=INVALID_HANDLE_VALUE;
            }else found=FindNextFileW(current.search,&data)!=FALSE;
            if(found){
                if(wcscmp(data.cFileName,L".")&&wcscmp(data.cFileName,L".."))push(current.path/data.cFileName);
                continue;
            }
            const auto code=GetLastError();
            if(code!=ERROR_NO_MORE_FILES&&code!=ERROR_FILE_NOT_FOUND)
                throw WindowsError(HRESULT_FROM_WIN32(code),"Cannot access "+utf8(current.path));
            if(current.search!=INVALID_HANDLE_VALUE){FindClose(current.search);current.search=INVALID_HANDLE_VALUE;}
        }
        // FILE_DISPOSITION_DELETE | FILE_DISPOSITION_IGNORE_READONLY_ATTRIBUTE.
        // Fall back to the standard disposition on older file systems, never
        // change permissions or terminate a process that holds a file open.
        DWORD disposition=0x1|0x10;
        if(!SetFileInformationByHandle(current.handle.value,FileDispositionInfoEx,&disposition,sizeof(disposition))){
            FILE_DISPOSITION_INFO ordinary{TRUE};
            if(!SetFileInformationByHandle(current.handle.value,FileDispositionInfo,&ordinary,sizeof(ordinary))){
                const auto code=GetLastError();
                throw WindowsError(HRESULT_FROM_WIN32(code),"Cannot access "+utf8(current.path));
            }
        }
        stack.pop_back();++task.removed_items;
    }
    task.deleted_at=trash_now_ms();task.state=TrashState::deleted;
    task.in_bin=false;task.local_bin=false;
}
json encode(const TrashEntry& e) {
    return {{"schemaVersion",1},{"id",e.id},{"originalPath",e.original_path},{"recycledPath",e.recycled_path},
        {"recycledPidl",e.recycled_pidl},{"restoredPath",e.restored_path},{"error",e.error},{"bytes",e.bytes},
        {"fileId",e.file_id},{"volumeId",e.volume_id},{"queuedOrder",e.queued_order},{"createdAt",e.created_at},{"readyAt",e.ready_at},
        {"recycledAt",e.recycled_at},{"restoredAt",e.restored_at},{"expectedModified",e.expected_modified},{"expectedFiletime",e.expected_filetime},
        {"state",trash_state_name(e.state==TrashState::deleted?TrashState::unavailable:e.state)},
        {"resolution",e.resolution==TrashResolution::permanent?"permanent":e.resolution==TrashResolution::force_bin?"force_bin":"normal"},
        {"localBin",e.local_bin},{"deletedAt",e.deleted_at},{"removedItems",e.removed_items},
        {"windowsError",e.windows_error},{"action",e.action==TrashAction::recycle?"recycle":"restore"},
        {"inBin",e.in_bin},{"directory",e.directory},{"identityRecorded",e.identity_recorded},{"cancelRequested",e.cancel_requested}};
}
TrashEntry decode(const json& v) {
    if(v.at("schemaVersion")!=1)throw std::runtime_error("Unsupported Recycle Bin history version");
    TrashEntry e; e.id=v.at("id"); e.original_path=v.at("originalPath");e.recycled_path=v.value("recycledPath",std::string());
    e.recycled_pidl=v.value("recycledPidl",std::string());e.restored_path=v.value("restoredPath",std::string());e.error=v.value("error",std::string());
    const auto resolution=v.value("resolution",std::string());
    e.resolution=resolution=="permanent"?TrashResolution::permanent:resolution=="force_bin"?TrashResolution::force_bin:TrashResolution::normal;
    e.local_bin=v.value("localBin",false);e.deleted_at=v.value("deletedAt",0LL);e.removed_items=v.value("removedItems",0ULL);
    e.windows_error=v.value("windowsError",0u);
    const auto legacy=e.error.find("Windows error ");
    if(!e.windows_error&&legacy!=std::string::npos)
        std::from_chars(e.error.data()+legacy+14,e.error.data()+e.error.size(),e.windows_error);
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
    if(found&&e.state==TrashState::unavailable&&e.deleted_at)e.state=TrashState::deleted;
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
    bool restoring=false, refused=false;
    HRESULT outcome=S_OK, finish=S_OK;
    std::exception_ptr callback_failure;
    std::string source_key,alias_key;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** output) override {
        if(!output)return E_POINTER;*output=nullptr;
        if(id==IID_IUnknown||id==IID_IFileOperationProgressSink){*output=static_cast<IFileOperationProgressSink*>(this);AddRef();return S_OK;}return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override{return ++references;}
    ULONG STDMETHODCALLTYPE Release() override{const auto count=--references;if(!count)delete this;return count;}
    HRESULT stop() {return cancelled&&cancelled()?E_ABORT:S_OK;}
    HRESULT STDMETHODCALLTYPE StartOperations() override{return stop();}
    HRESULT STDMETHODCALLTYPE FinishOperations(HRESULT result) override{finish=result;return S_OK;}
    HRESULT STDMETHODCALLTYPE PreRenameItem(DWORD,IShellItem*,LPCWSTR) override{return E_ABORT;}
    HRESULT STDMETHODCALLTYPE PostRenameItem(DWORD,IShellItem*,LPCWSTR,HRESULT,IShellItem*) override{return S_OK;}
    HRESULT STDMETHODCALLTYPE PreMoveItem(DWORD flags,IShellItem*,IShellItem*,LPCWSTR) override{
        return restoring&&!(flags&TSF_OVERWRITE_EXIST)?stop():E_ABORT;
    }
    HRESULT STDMETHODCALLTYPE PostMoveItem(DWORD,IShellItem*,IShellItem*,LPCWSTR,HRESULT result,IShellItem* created) override{
        outcome=result;
        if(SUCCEEDED(result)&&created){
            try{on_restored(created);}catch(...){callback_failure=std::current_exception();return E_FAIL;}
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE PreCopyItem(DWORD,IShellItem*,IShellItem*,LPCWSTR) override{return E_ABORT;}
    HRESULT STDMETHODCALLTYPE PostCopyItem(DWORD,IShellItem*,IShellItem*,LPCWSTR,HRESULT,IShellItem*) override{return S_OK;}
    HRESULT STDMETHODCALLTYPE PreDeleteItem(DWORD flags,IShellItem*) override{
        // Veto permanent deletion in every mode, even when the Shell offers a fallback.
        if(restoring||FAILED(stop()))return E_ABORT;
        if(!(flags&TSF_DELETE_RECYCLE_IF_POSSIBLE)){refused=true;return E_ABORT;}
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE PostDeleteItem(DWORD,IShellItem* source,HRESULT result,IShellItem* recycled) override{
        try{
            if(FAILED(result)&&(!FAILED(outcome)||detail::generic_failure(outcome)))outcome=result;
            const auto path=item_path(source,SIGDN_FILESYSPATH);
            const auto key=trash_path_key(from_utf8(path));
            if(key.empty()||(key!=source_key&&key!=alias_key))return S_OK;
            if(SUCCEEDED(result)&&recycled)on_recycled(recycled);
        }catch(...){callback_failure=std::current_exception();return E_FAIL;}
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
    case TrashState::interrupted:return "interrupted";case TrashState::deleted:return "deleted";default:return "failed";}
}
bool trash_pending(const TrashEntry&e){return e.state==TrashState::queued||e.state==TrashState::running;}
bool trash_path_within(const std::string& child, const std::string& parent) {
    if (parent.empty() || child.compare(0, parent.size(), parent) != 0) return false;
    return child.size() == parent.size() || parent.back() == '\\' || child[parent.size()] == '\\';
}
std::string trash_path_key(const std::filesystem::path& path){
    auto value=normal_local_path(path).lexically_normal().native();while(value.size()>3&&value.back()==L'\\')value.pop_back();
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
    if(!trash_pending(entry))confirmed_.erase(index);
    events_.push_back(entry);++model_.revision;condition_.notify_all();
}
TrashSnapshot TrashQueue::snapshot()const{std::lock_guard lock(mutex_);return model_;}
std::uint64_t TrashQueue::revision()const{std::lock_guard lock(mutex_);return model_.revision;}
std::vector<TrashEntry> TrashQueue::prepare_items(const std::vector<TrashRequest>& requests) const{
    std::vector<std::pair<std::string,TrashRequest>> items;
    const auto state_key=trash_path_key(directory_);
    for(auto request:requests){request.path=absolute_path(request.path);const auto key=trash_path_key(request.path);
        if(trash_path_within(key,trash_path_key(request.path.root_path()/L".CyDSize-Recovery"))||
           trash_path_within(key,trash_path_key(request.path.root_path()/L"$Recycle.Bin")))
            throw std::invalid_argument("Manage items in the Recycle Bin from their history.");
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
    std::vector<TrashEntry> entries;
    for(const auto& item:normalized){
        TrashEntry e;e.original_path=utf8(item.second.path);e.bytes=item.second.bytes;
        e.expected_modified=item.second.expected_modified;e.expected_filetime=item.second.expected_filetime;
        entries.push_back(std::move(e));
    }
    return entries;
}
namespace {
void identify_source(TrashEntry& task){
    const auto path=absolute_path(from_utf8(task.original_path));
    if(GetDriveTypeW(path.root_path().c_str())!=DRIVE_FIXED)throw std::runtime_error("Only local fixed drives are supported for recoverable recycling");
    reject_links(path);const auto info=identity(path);
    verify_file_metadata(task,info);
    task.file_id=file_id(info);task.volume_id=info.dwVolumeSerialNumber;
    task.directory=(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)!=0;task.identity_recorded=true;
    if(!task.directory){task.expected_filetime=modified_filetime(info);task.bytes=file_bytes(info);}
}
}
std::vector<std::string> TrashQueue::enqueue(const std::vector<TrashRequest>& requests){
    return submit(prepare_items(requests),false);
}
std::vector<TrashEntry> TrashQueue::review_deletion(const std::vector<TrashRequest>& requests) const{
    auto entries=prepare_items(requests);
    for(auto& e:entries)identify_source(e);
    return entries;
}
void TrashQueue::delete_confirmed(const std::vector<TrashEntry>& displayed){
    for(const auto& e:displayed)
        if(!e.id.empty()||!e.identity_recorded||!e.file_id||e.in_bin||e.local_bin||e.state!=TrashState::queued)
            throw std::invalid_argument("Task changed. Review the current item before confirming.");
    submit(displayed,true);
}
std::vector<std::string> TrashQueue::submit(std::vector<TrashEntry> entries,bool permanent){
    std::lock_guard lock(mutex_);
    if(!model_.ready||!model_.storage_error.empty())throw std::runtime_error(model_.storage_error.empty()?"Recycle Bin history is loading":model_.storage_error);
    std::vector<std::string> pending_keys;std::unordered_set<std::string> pending_set;
    for(const auto&e:model_.entries)if(trash_pending(e)){auto key=trash_path_key(from_utf8(e.original_path));pending_set.insert(key);pending_keys.push_back(std::move(key));}
    std::sort(pending_keys.begin(),pending_keys.end());
    for(const auto& e:entries){
        const auto key=trash_path_key(from_utf8(e.original_path));
        const auto prefix=key+'\\';
        const auto next=std::lower_bound(pending_keys.begin(),pending_keys.end(),prefix);
        bool overlaps=pending_set.count(key)||(next!=pending_keys.end()&&next->compare(0,prefix.size(),prefix)==0);
        for(auto separator=key.find_last_of('\\');!overlaps&&separator!=std::string::npos&&separator>2;separator=key.find_last_of('\\',separator-1))
            overlaps=pending_set.count(key.substr(0,separator))!=0;
        if(overlaps)throw std::invalid_argument("An overlapping item already has a pending task");
    }
    std::vector<std::string> ids;
    for(auto& e:entries){
        GUID guid{};check(CoCreateGuid(&guid),"Cannot create task ID");wchar_t id[40]{};StringFromGUID2(guid,id,40);
        e.id=utf8(id);e.created_at=trash_now_ms();e.queued_order=++next_order_;
        e.ready_at=e.created_at+(permanent?0:static_cast<std::int64_t>(grace_seconds_)*1000);
        if(permanent)e.resolution=TrashResolution::permanent;
        ids.push_back(e.id);
    }
    for(auto& e:entries){
        const auto i=model_.entries.size();model_.entries.push_back(std::move(e));
        if(permanent)confirmed_.insert(i);
        changed(i);
    }
    return ids;
}
bool trash_restorable(const TrashEntry& e){
    return !trash_pending(e)&&e.in_bin&&(e.local_bin||!e.recycled_pidl.empty());
}
bool trash_can_resolve(const TrashEntry& e){
    if(trash_pending(e)||e.other_window||!e.identity_recorded||!e.file_id||e.deleted_at||e.restored_at)return false;
    if(e.in_bin)return e.local_bin;
    if(e.action!=TrashAction::recycle||e.state!=TrashState::failed)return false;
    if(e.error.find("changed since the scan")!=std::string::npos||e.error.find("was replaced")!=std::string::npos||
       e.error.find("Reparse")!=std::string::npos||e.error.find("different path")!=std::string::npos)return false;
    const auto hr=static_cast<HRESULT>(e.windows_error);
    return hr!=HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)&&hr!=HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND)&&
           hr!=COPYENGINE_E_PATH_NOT_FOUND_SRC;
}
void TrashQueue::resolve_confirmed(const TrashEntry& displayed,TrashResolution resolution){
    std::lock_guard lock(mutex_);
    if(!model_.ready||!model_.storage_error.empty())throw std::runtime_error("Recycle Bin history is loading");
    if(resolution!=TrashResolution::force_bin&&resolution!=TrashResolution::permanent)
        throw std::invalid_argument("Invalid task resolution");
    const auto it=std::find_if(model_.entries.begin(),model_.entries.end(),[&](const auto& e){return e.id==displayed.id;});
    if(it==model_.entries.end()||!trash_can_resolve(*it)||it->queued_order!=displayed.queued_order||
       it->file_id!=displayed.file_id||it->volume_id!=displayed.volume_id||it->original_path!=displayed.original_path||
       it->local_bin!=displayed.local_bin||it->recycled_path!=displayed.recycled_path||
       (it->in_bin&&resolution!=TrashResolution::permanent))
        throw std::runtime_error("Task changed. Review the current item before confirming.");
    auto& e=*it;
    const auto key=trash_path_key(absolute_path(from_utf8(e.original_path)));
    for(const auto& pending:model_.entries)if(trash_pending(pending)){
        const auto other=trash_path_key(from_utf8(pending.original_path));
        if(trash_path_within(key,other)||trash_path_within(other,key))
            throw std::invalid_argument("An overlapping item already has a pending task");
    }
    const auto index=static_cast<std::size_t>(it-model_.entries.begin());
    e.state=TrashState::queued;e.action=TrashAction::recycle;e.resolution=resolution;
    e.ready_at=trash_now_ms();e.queued_order=++next_order_;e.cancel_requested=false;
    e.error.clear();e.windows_error=0;e.removed_items=0;
    confirmed_.insert(index);
    changed(index);
}
bool TrashQueue::cancel(const std::string&id){
    std::lock_guard lock(mutex_);if(!model_.ready||!model_.storage_error.empty())return false;
    for(std::size_t i=0;i<model_.entries.size();++i){auto& e=model_.entries[i];if(e.id!=id||!trash_pending(e)||e.other_window)continue;
        if(e.state==TrashState::running){e.cancel_requested=true;active_cancel_=true;}
        else if(e.resolution!=TrashResolution::normal){e.state=TrashState::failed;e.error="Action cancelled. The item was kept.";}
        else{e.state=TrashState::cancelled;e.error.clear();}changed(i);return true;
    }return false;
}
bool TrashQueue::restore(const std::string&id){
    return restore_many({id})!=0;
}
std::size_t TrashQueue::restore_many(const std::vector<std::string>&ids){
    std::lock_guard lock(mutex_);if(!model_.ready||!model_.storage_error.empty())return 0;
    std::unordered_set<std::string> selected(ids.begin(),ids.end());std::vector<std::size_t> entries;
    for(std::size_t i=0;i<model_.entries.size();++i){const auto& e=model_.entries[i];if(selected.count(e.id)&&trash_restorable(e))entries.push_back(i);}
    // Parent folders must be restored before separately recycled descendants.
    std::sort(entries.begin(),entries.end(),[&](auto i,auto j){
        const auto& a=model_.entries[i].original_path;const auto& b=model_.entries[j].original_path;
        return a.size()!=b.size()?a.size()<b.size():a<b;
    });
    for(auto i:entries){auto& e=model_.entries[i];e.action=TrashAction::restore;e.resolution=TrashResolution::normal;e.state=TrashState::queued;e.ready_at=trash_now_ms();e.queued_order=++next_order_;e.cancel_requested=false;e.error.clear();e.windows_error=0;changed(i);}
    return entries.size();
}
void TrashQueue::pause(bool paused){std::lock_guard lock(mutex_);model_.paused=paused;++model_.revision;condition_.notify_all();}
void TrashQueue::run() noexcept {
    const auto com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    try{
        check(com,"Cannot initialize Windows Recycle Bin worker");std::filesystem::create_directories(directory_);
        detail::TrashJournal journal(directory_);
        std::unordered_map<std::string,std::size_t> indices;
        std::unordered_map<std::size_t,std::uint64_t> remote;
        std::size_t indexed=0;
        bool storage_broken=false;
        auto flush_events=[&]{
            if(storage_broken)throw std::runtime_error("History write failed; further Recycle Bin operations have stopped");
            storage_broken=true;
            detail::TrashJournal::Transaction transaction(journal);
            // Coalesce updates before publishing. No UI lock during journal I/O.
            struct Update { TrashEntry entry; std::uint64_t owner; bool legacy; };
            std::vector<Update> updates;
            std::unordered_map<std::string,std::size_t> positions;
            journal.read([&](const std::string& line){
                const auto record=json::parse(line);
                auto entry=decode(record);
                const auto [it,inserted]=positions.emplace(entry.id,updates.size());
                if(inserted)updates.emplace_back();
                updates[it->second]={std::move(entry),record.value("owner",0ULL),!record.contains("expectedFiletime")};
            });
            for(auto& update:updates){
                auto& e=update.entry;
                if(update.legacy&&e.state==TrashState::unavailable&&e.action==TrashAction::restore&&
                   e.identity_recorded&&e.recycled_at&&!e.restored_at&&!e.in_bin&&!e.recycled_path.empty()&&!e.recycled_pidl.empty())
                    reconcile_legacy_restore(e);
            }
            std::deque<TrashEntry> batch;
            {
                std::lock_guard lock(mutex_);
                for(;indexed<model_.entries.size();++indexed)indices.emplace(model_.entries[indexed].id,indexed);
                for(auto& update:updates){
                    auto& e=update.entry;
                    const auto [it,inserted]=indices.emplace(e.id,model_.entries.size());
                    const auto i=it->second;
                    if(inserted){model_.entries.emplace_back();++indexed;}
                    else {
                        // A different window claimed this restoration first.
                        // Its durable state wins over uncommitted local requests.
                        queued_.erase(i);confirmed_.erase(i);
                        events_.erase(std::remove_if(events_.begin(),events_.end(),[&](const auto& event){return event.id==e.id;}),events_.end());
                    }
                    if(trash_pending(e)){e.other_window=true;remote[i]=update.owner;}
                    else remote.erase(i);
                    next_order_=std::max(next_order_,e.queued_order);
                    model_.entries[i]=std::move(e);
                    if(update.legacy&&model_.entries[i].in_bin&&model_.entries[i].state==TrashState::failed)changed(i);
                    ++model_.revision;
                }
                // Do not pause this window's unrelated jobs just because
                // another window closed. Recover its queue once ours is idle.
                const bool busy=!model_.paused&&!queued_.empty();
                std::unordered_map<std::uint64_t,bool> live;
                for(auto it=remote.begin();it!=remote.end();){
                    const auto [owner,first]=live.emplace(it->second,false);
                    if(first)owner->second=journal.active(it->second);
                    if(owner->second||(busy&&model_.entries[it->first].state==TrashState::queued)){++it;continue;}
                    // Only one worker can reclaim an abandoned task, under
                    // the same lock as its new ownership record.
                    const auto i=it->first;
                    auto& e=model_.entries[i];e.other_window=false;
                    if(e.resolution!=TrashResolution::normal){
                        // No destructive or forced operation is ever replayed.
                        // A rename may have completed just before the owner exited.
                        if(e.resolution==TrashResolution::force_bin&&!e.in_bin&&e.state==TrashState::running&&
                           matches_item(e,recovery_path(e,directory_))){
                            e.local_bin=e.in_bin=true;e.recycled_path=utf8(recovery_path(e,directory_));
                            e.recycled_at=trash_now_ms();
                        }
                        e.state=e.in_bin&&e.resolution==TrashResolution::force_bin?TrashState::trashed:TrashState::failed;
                        e.error=e.state==TrashState::failed?"Interrupted. Check the item and confirm again to continue.":"";
                    }else if(e.state==TrashState::running){
                        e.state=e.in_bin?TrashState::trashed:(e.action==TrashAction::restore&&e.restored_at)?TrashState::restored:TrashState::interrupted;
                        e.error="Application stopped during this operation. Check the Windows Recycle Bin before retrying.";
                    }else model_.paused=true;
                    changed(i);it=remote.erase(it);
                }
                // A concurrent submission may have overlapped the local one
                // between refreshes. Reject it before starting a Shell operation.
                if(!remote.empty()&&!events_.empty()){
                    std::set<std::string> claims;
                    for(const auto& claim:remote)claims.insert(trash_path_key(from_utf8(model_.entries[claim.first].original_path)));
                    std::unordered_set<std::size_t> rejected;
                    for(const auto& event:events_)if(event.state==TrashState::queued&&event.action==TrashAction::recycle&&(!event.identity_recorded||event.resolution!=TrashResolution::normal)){
                        const auto key=trash_path_key(from_utf8(event.original_path));
                        const auto child=claims.lower_bound(key+'\\');
                        bool conflict=claims.count(key)||(child!=claims.end()&&trash_path_within(*child,key));
                        for(auto pos=key.find_last_of('\\');!conflict&&pos!=std::string::npos&&pos>2;pos=key.find_last_of('\\',pos-1))
                            conflict=claims.count(key.substr(0,pos))!=0;
                        if(conflict)rejected.insert(indices.at(event.id));
                    }
                    for(const auto i:rejected){
                        auto& e=model_.entries[i];
                        if(e.state!=TrashState::queued)continue;
                        e.state=TrashState::failed;e.error="An overlapping item already has a pending task";changed(i);
                    }
                }
                batch.swap(events_);
            }
            for(const auto& event:batch){
                auto record=encode(event);
                if(trash_pending(event))record["owner"]=journal.owner();
                journal.append(record.dump(-1,' ',false,json::error_handler_t::replace)+"\n");
            }
            if(!batch.empty())journal.commit();
            storage_broken=false;
        };
        flush_events();
        {std::lock_guard lock(mutex_);model_.ready=true;++model_.revision;}
        for(;;){
            flush_events();TrashEntry task;bool prepare=false;
            std::size_t task_index=0;
            {
                std::unique_lock lock(mutex_);if(stopping_)break;
                if(!events_.empty())continue;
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
                    condition_.wait_for(lock,std::chrono::milliseconds(deadline?std::min<std::int64_t>(500,deadline-now):500),wake);
                    continue;
                }
                auto& entry=model_.entries[task_index];
                if(entry.resolution!=TrashResolution::normal&&!confirmed_.erase(task_index)){
                    entry.state=TrashState::failed;entry.error="Interrupted. Check the item and confirm again to continue.";changed(task_index);continue;
                }
                if(!prepare){entry.state=TrashState::running;entry.cancel_requested=false;active_cancel_=false;changed(task_index);}
                task=entry;
            }
            if(prepare){
                try{identify_source(task);}catch(const std::exception&e){record_error(task,e);}
                {std::lock_guard lock(mutex_);auto& entry=model_.entries[task_index];if(entry.state==TrashState::queued){entry=task;changed(task_index);}}
                continue;
            }
            flush_events();
            auto publish=[&]{std::lock_guard lock(mutex_);model_.entries[task_index]=task;changed(task_index);};
            bool attempted_shell=false;
            try{
                const auto original=absolute_path(from_utf8(task.original_path));
                if(task.resolution==TrashResolution::permanent){
                    remove_confirmed(task,directory_,[&]{return stopping_.load()||active_cancel_.load();});
                    task.cancel_requested=false;publish();flush_events();continue;
                }
                if(task.action==TrashAction::restore&&task.local_bin){
                    if(stopping_||active_cancel_)task.state=TrashState::cancelled;
                    else local_move(task,directory_,true);
                    task.cancel_requested=false;publish();flush_events();continue;
                }
                if(task.action==TrashAction::recycle){
                    if(GetDriveTypeW(original.root_path().c_str())!=DRIVE_FIXED)throw std::runtime_error("Only local fixed drives are supported for recoverable recycling");
                    reject_links(original);const auto info=identity(original);
                    if(task.resolution==TrashResolution::force_bin)verify_target(task,original,directory_);
                    require_same(task,info);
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
                    const auto shell_source=shell_parent(original)/original.filename();
                    sink->alias_key=trash_path_key(shell_source);
                    attempted_shell=true;
                    auto item=shell_item(shell_source,"Cannot find source");
                    const auto resolved=item_path(item.Get(),SIGDN_FILESYSPATH);
                    const auto resolved_key=trash_path_key(from_utf8(resolved));
                    if(resolved.empty()||(resolved_key!=sink->source_key&&resolved_key!=sink->alias_key)){
                        attempted_shell=false;
                        throw std::runtime_error("Windows resolved a different path. Refresh the scan before retrying.");
                    }
                    check(operation->DeleteItem(item.Get(),sink.Get()),"Cannot queue recycling");
                }else{
                    sink->on_restored=[&](IShellItem* restored){task.in_bin=false;task.restored_at=trash_now_ms();task.restored_path=item_path(restored,SIGDN_FILESYSPATH);task.error.clear();publish();flush_events();};
                    reject_links(original,true);
                    if(GetFileAttributesW(file_path(original).c_str())!=INVALID_FILE_ATTRIBUTES)throw std::runtime_error("Restore conflict: the original path already exists. Move or rename that item first.");
                    const auto error=GetLastError();
                    if(error!=ERROR_FILE_NOT_FOUND&&error!=ERROR_PATH_NOT_FOUND)throw WindowsError(HRESULT_FROM_WIN32(error),"Cannot check the original destination");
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
                    std::filesystem::create_directories(file_path(original.parent_path()));reject_links(original.parent_path());
                    auto parent=shell_item(shell_parent(original),"Cannot find restore destination");
                    check(operation->SetOperationFlags(flags|FOF_RENAMEONCOLLISION),"Cannot configure restoration");
                    check(operation->MoveItem(item.Get(),parent.Get(),original.filename().c_str(),sink.Get()),"Cannot queue restoration");
                }
                const auto result=operation->PerformOperations();
                BOOL aborted=FALSE;
                const auto abort_status=operation->GetAnyOperationsAborted(&aborted);
                const auto failure=detail::operation_error(sink->outcome,sink->finish,result);
                if(sink->callback_failure)std::rethrow_exception(sink->callback_failure);
                if(task.action==TrashAction::recycle&&task.in_bin)task.state=TrashState::trashed;
                else if(task.action==TrashAction::restore&&task.restored_at&&!task.in_bin)task.state=TrashState::restored;
                else if(active_cancel_||stopping_){task.state=TrashState::cancelled;task.error.clear();}
                else if(sink->refused&&original.native().size()>=MAX_PATH&&(!FAILED(failure)||detail::generic_failure(failure)))
                    throw std::runtime_error("Windows refused to recycle this long path. Shorten a parent folder name and scan again. The original was kept.");
                else if(sink->refused&&(!FAILED(failure)||detail::generic_failure(failure)))
                    throw std::runtime_error("Windows refused recycling without giving a reason. Open the task to force recycling or delete permanently.");
                else if(detail::cancelled(failure))
                    task.state=TrashState::cancelled;
                else {
                    check(failure,"Windows operation failed");
                    check(abort_status,"Cannot confirm the Windows operation");
                    throw std::runtime_error("Windows did not confirm the result. Check the original path and the Recycle Bin before retrying.");
                }
            }catch(const detail::JournalError&){throw;}
            catch(const std::exception&e){
                record_error(task,e);
                // Only a separately confirmed action can use the local bin.
                // Recheck the exact original after a Shell refusal or cancellation.
                if(task.resolution==TrashResolution::force_bin&&attempted_shell&&!task.in_bin&&
                   !storage_broken&&!stopping_&&!active_cancel_&&matches_item(task,from_utf8(task.original_path))){
                    try{local_move(task,directory_,false);}
                    catch(const std::exception& move_error){record_error(task,move_error);}
                }
            }
            task.cancel_requested=false;publish();flush_events();
        }
        flush_events();
    }catch(const detail::JournalError& e){
        std::lock_guard lock(mutex_);model_.storage_error=std::string(e.what())+": "+error_text(HRESULT_FROM_WIN32(e.code));
        model_.paused=true;model_.ready=true;++model_.revision;
    }catch(const std::exception&e){std::lock_guard lock(mutex_);model_.storage_error=e.what();model_.paused=true;model_.ready=true;++model_.revision;}
    catch(...){std::lock_guard lock(mutex_);model_.storage_error="Recycle Bin worker failed";model_.paused=true;model_.ready=true;++model_.revision;}
    if(SUCCEEDED(com))CoUninitialize();
}
}
