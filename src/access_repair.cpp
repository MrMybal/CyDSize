#include "access_repair.hpp"
#include <windows.h>
#include <aclapi.h>
#include <sddl.h>
#include <algorithm>
#include <cstring>
#include <memory>
#include <system_error>

namespace access_repair {
namespace {
namespace fs=std::filesystem;
constexpr DWORD modify=FILE_GENERIC_READ|FILE_GENERIC_WRITE|FILE_GENERIC_EXECUTE|DELETE;
[[noreturn]] void fail(DWORD code){throw std::system_error(static_cast<int>(code),std::system_category());}
void check(BOOL ok){if(!ok)fail(GetLastError());}
struct Handle {
    HANDLE value=nullptr;
    Handle()=default;
    Handle(const Handle&)=delete;
    ~Handle(){if(value&&value!=INVALID_HANDLE_VALUE)CloseHandle(value);}
};
struct Impersonation {
    Impersonation(){check(ImpersonateSelf(SecurityImpersonation));}
    ~Impersonation(){RevertToSelf();}
};
std::wstring sid_text(PSID sid){
    LPWSTR text=nullptr;check(ConvertSidToStringSidW(sid,&text));
    std::unique_ptr<void,decltype(&LocalFree)> memory(text,LocalFree);
    return text;
}
struct User {
    // Limit backup/restore privileges to this worker thread and this operation.
    Impersonation scope;
    Handle token,normal;
    std::vector<unsigned char> data;
    PSID sid=nullptr;
    std::wstring name;
    void enable(const wchar_t* privilege){
        TOKEN_PRIVILEGES privileges{};privileges.PrivilegeCount=1;
        check(LookupPrivilegeValueW(nullptr,privilege,&privileges.Privileges[0].Luid));
        privileges.Privileges[0].Attributes=SE_PRIVILEGE_ENABLED;
        check(AdjustTokenPrivileges(token.value,FALSE,&privileges,0,nullptr,nullptr));
        // A non-elevated account can still fix a DACL it owns.
    }
    explicit User(bool writing){
        check(OpenThreadToken(GetCurrentThread(),TOKEN_QUERY|TOKEN_DUPLICATE|TOKEN_ADJUST_PRIVILEGES,TRUE,&token.value));
        DWORD length=0;GetTokenInformation(token.value,TokenUser,nullptr,0,&length);
        data.resize(length);check(GetTokenInformation(token.value,TokenUser,data.data(),length,&length));
        sid=reinterpret_cast<TOKEN_USER*>(data.data())->User.Sid;
        wchar_t user[512]{},domain[512]{};DWORD u=512,d=512;SID_NAME_USE type{};
        name=LookupAccountSidW(nullptr,sid,user,&u,domain,&d,&type)
            ? std::wstring(domain)+L"\\"+user : sid_text(sid);
        // Test the rights Explorer has, even when the application is elevated.
        TOKEN_ELEVATION_TYPE elevation{};
        check(GetTokenInformation(token.value,TokenElevationType,&elevation,sizeof(elevation),&length));
        if(elevation==TokenElevationTypeFull){
            TOKEN_LINKED_TOKEN linked{};
            check(GetTokenInformation(token.value,TokenLinkedToken,&linked,sizeof(linked),&length));
            Handle filtered;filtered.value=linked.LinkedToken;
            // The linked standard token may only allow identification. It
            // is used solely for AccessCheck, never for impersonation.
            check(DuplicateToken(filtered.value,SecurityIdentification,&normal.value));
        }else check(DuplicateToken(token.value,SecurityImpersonation,&normal.value));
        enable(L"SeBackupPrivilege");
        if(writing)enable(L"SeRestorePrivilege");
    }
    bool can_modify(PSECURITY_DESCRIPTOR descriptor) const {
        GENERIC_MAPPING mapping={FILE_GENERIC_READ,FILE_GENERIC_WRITE,FILE_GENERIC_EXECUTE,FILE_ALL_ACCESS};
        PRIVILEGE_SET privileges{};DWORD length=sizeof(privileges),granted=0;BOOL allowed=FALSE;
        check(AccessCheck(descriptor,normal.value,modify,&mapping,&privileges,&length,&granted,&allowed));
        return allowed!=FALSE;
    }
};
fs::path local_path(fs::path p){
    auto s=p.native();
    if(s.compare(0,4,L"\\\\?\\")==0)s.erase(0,4);
    p=fs::path(s).lexically_normal();
    while(!p.empty()&&p!=p.root_path()&&p.filename().empty())p=p.parent_path();
    if(!p.is_absolute()||p==p.root_path()||p.root_name().native().size()!=2||
       p.native().find(L':',2)!=std::wstring::npos||GetDriveTypeW(p.root_path().c_str())!=DRIVE_FIXED)
        fail(ERROR_INVALID_NAME);
    const auto relative=p.relative_path();
    const auto top=relative.begin()->native();
    for(auto reserved:{L"Windows",L"Program Files",L"Program Files (x86)",L"ProgramData",L"System Volume Information",L"$Recycle.Bin",L".CyDSize-Recovery"})
        if(!_wcsicmp(top.c_str(),reserved))fail(ERROR_ACCESS_DENIED);
    if(!_wcsicmp(top.c_str(),L"Users")&&std::distance(p.begin(),p.end())<=4)fail(ERROR_ACCESS_DENIED);
    return p;
}
bool same(const fs::path& a,const fs::path& b){
    return CompareStringOrdinal(a.c_str(),-1,b.c_str(),-1,TRUE)==CSTR_EQUAL;
}
bool below(const fs::path& path,const fs::path& root){
    const auto n=root.native().size();
    return same(path,root)||(path.native().size()>n&&path.native()[n]==L'\\'&&
        CompareStringOrdinal(path.c_str(),static_cast<int>(n),root.c_str(),static_cast<int>(n),TRUE)==CSTR_EQUAL);
}
struct Opened {
    Handle h;
    BY_HANDLE_FILE_INFORMATION info{};
    Opened(const fs::path& path,DWORD permissions){
        const auto full=L"\\\\?\\"+path.native();
        h.value=CreateFileW(full.c_str(),permissions|FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,
            nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        if(h.value==INVALID_HANDLE_VALUE)fail(GetLastError());
        check(GetFileInformationByHandle(h.value,&info));
        if((info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)||(!directory()&&info.nNumberOfLinks!=1))
            fail(ERROR_NOT_SUPPORTED);
        // Refuse redirections through an intermediate junction, including
        // directories swapped between the read-only review and confirmation.
        std::wstring finalName(full.size()+1,0);
        auto n=GetFinalPathNameByHandleW(h.value,finalName.data(),static_cast<DWORD>(finalName.size()),FILE_NAME_NORMALIZED);
        if(!n)fail(GetLastError());
        if(n>=finalName.size())fail(ERROR_NOT_SUPPORTED);
        finalName.resize(n);
        if(!same(full,finalName))fail(ERROR_NOT_SUPPORTED);
    }
    bool directory()const{return (info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)!=0;}
    std::uint64_t id()const{return (std::uint64_t(info.nFileIndexHigh)<<32)|info.nFileIndexLow;}
};
struct Security {
    std::unique_ptr<void,decltype(&LocalFree)> descriptor{nullptr,LocalFree};
    PSID owner=nullptr;
    PACL acl=nullptr;
    explicit Security(HANDLE handle){
        PSECURITY_DESCRIPTOR raw=nullptr;
        auto code=GetSecurityInfo(handle,SE_FILE_OBJECT,OWNER_SECURITY_INFORMATION|GROUP_SECURITY_INFORMATION|DACL_SECURITY_INFORMATION,
                                  &owner,nullptr,&acl,nullptr,&raw);
        if(code!=ERROR_SUCCESS)fail(code);
        descriptor.reset(raw);
        if(!owner||!IsValidSid(owner)||(acl&&!IsValidAcl(acl)))fail(ERROR_INVALID_SECURITY_DESCR);
    }
    std::vector<unsigned char> snapshot()const{
        if(!acl)return {};
        ACL_SIZE_INFORMATION info{};check(GetAclInformation(acl,&info,sizeof(info),AclSizeInformation));
        const auto* start=reinterpret_cast<unsigned char*>(acl);
        return {start,start+info.AclBytesInUse};
    }
};
void add_modify(HANDLE handle,const Security& before,const User& user){
    if(!before.acl)fail(ERROR_INVALID_ACL);
    // Keep every existing ACE, including all denies. This one is specific to
    // this object and this account, with no inheritance to future children.
    const DWORD size=before.acl->AclSize+sizeof(ACCESS_ALLOWED_ACE)+GetLengthSid(user.sid);
    if(size>MAXWORD)fail(ERROR_ALLOTTED_SPACE_EXCEEDED);
    std::vector<unsigned char> data(size);
    const auto acl=reinterpret_cast<PACL>(data.data());
    check(InitializeAcl(acl,size,ACL_REVISION_DS));
    bool added=false;
    auto insert=[&]{
        check(AddAccessAllowedAceEx(acl,ACL_REVISION_DS,0,modify,user.sid));added=true;
    };
    for(DWORD i=0;i<before.acl->AceCount;++i){
        void* raw=nullptr;check(GetAce(before.acl,i,&raw));
        const auto ace=static_cast<ACE_HEADER*>(raw);
        if(!added&&(ace->AceFlags&INHERITED_ACE))insert();
        check(AddAce(acl,ACL_REVISION_DS,MAXDWORD,raw,ace->AceSize));
    }
    if(!added)insert();
    SECURITY_DESCRIPTOR proposed{};check(InitializeSecurityDescriptor(&proposed,SECURITY_DESCRIPTOR_REVISION));
    PSID group=nullptr;BOOL defaulted=FALSE;
    check(GetSecurityDescriptorGroup(before.descriptor.get(),&group,&defaulted));
    check(SetSecurityDescriptorOwner(&proposed,before.owner,FALSE));
    check(SetSecurityDescriptorGroup(&proposed,group,FALSE));
    check(SetSecurityDescriptorDacl(&proposed,TRUE,acl,FALSE));
    if(!user.can_modify(&proposed))fail(ERROR_ACCESS_DENIED);
    const auto code=SetSecurityInfo(handle,SE_FILE_OBJECT,DACL_SECURITY_INFORMATION,nullptr,nullptr,acl,nullptr);
    if(code!=ERROR_SUCCESS)fail(code);
    Security after(handle);
    if(!EqualSid(before.owner,after.owner)||!user.can_modify(after.descriptor.get()))fail(ERROR_ACCESS_DENIED);
}
void note(Report& report,const fs::path& path,DWORD code){
    if(code==ERROR_NOT_SUPPORTED){++report.skipped;return;}
    if(report.failed++==0){report.first_problem=path;report.error=code;}
}
void children(const fs::path& parent,const Opened& source,std::vector<fs::path>& pending){
    // Use the directory handle so a protected directory can be examined before
    // editing anything. Do not rely on ordinary path-based enumeration.
    Opened dir(parent,FILE_LIST_DIRECTORY);
    if(dir.id()!=source.id()||dir.info.dwVolumeSerialNumber!=source.info.dwVolumeSerialNumber)fail(ERROR_FILE_INVALID);
    std::vector<unsigned char> buffer(64*1024);
    while(GetFileInformationByHandleEx(dir.h.value,FileIdBothDirectoryInfo,buffer.data(),static_cast<DWORD>(buffer.size()))){
        auto* record=reinterpret_cast<FILE_ID_BOTH_DIR_INFO*>(buffer.data());
        for(;;){
            const std::wstring name(record->FileName,record->FileNameLength/sizeof(wchar_t));
            if(name!=L"."&&name!=L"..")pending.push_back(parent/name);
            if(!record->NextEntryOffset)break;
            record=reinterpret_cast<FILE_ID_BOTH_DIR_INFO*>(reinterpret_cast<unsigned char*>(record)+record->NextEntryOffset);
        }
    }
    const auto error=GetLastError();
    if(error!=ERROR_NO_MORE_FILES)fail(error);
}
}
Plan inspect(const fs::path& root,const std::atomic_bool* stop){
    Plan plan;plan.root=local_path(root);
    User user(false);plan.account=user.name;plan.sid=sid_text(user.sid);
    std::vector<fs::path> pending{plan.root};
    while(!pending.empty()){
        if(stop&&stop->load())fail(ERROR_CANCELLED);
        auto path=std::move(pending.back());pending.pop_back();++plan.report.visited;
        try{
            Opened file(path,READ_CONTROL);
            Security security(file.h.value);
            if(!user.can_modify(security.descriptor.get())){
                if(!file.id())fail(ERROR_FILE_INVALID);
                plan.items.push_back({path,file.id(),file.info.dwVolumeSerialNumber,sid_text(security.owner),security.snapshot()});
            }
            if(file.directory())children(path,file,pending);
        }catch(const std::system_error& error){note(plan.report,path,error.code().value());}
    }
    return plan;
}
Report grant(const Plan& confirmed){
    const auto root=local_path(confirmed.root);
    User user(true);
    if(confirmed.sid!=sid_text(user.sid))fail(ERROR_ACCESS_DENIED);
    Report result;
    // Process children first so refreshing inherited ACEs on a parent
    // cannot invalidate an outstanding child snapshot.
    for(auto it=confirmed.items.rbegin();it!=confirmed.items.rend();++it){
        const auto& item=*it;
        ++result.visited;
        try{
            auto path=local_path(item.path);
            if(!below(path,root))fail(ERROR_INVALID_NAME);
            Opened file(path,READ_CONTROL|WRITE_DAC);
            if(!item.id||file.id()!=item.id||file.info.dwVolumeSerialNumber!=item.volume)fail(ERROR_FILE_INVALID);
            Security security(file.h.value);
            if(sid_text(security.owner)!=item.owner||security.snapshot()!=item.dacl)fail(ERROR_FILE_INVALID);
            if(user.can_modify(security.descriptor.get()))continue;
            add_modify(file.h.value,security,user);
            ++result.changed;
        }catch(const std::system_error& error){note(result,item.path,error.code().value());}
    }
    return result;
}
}
