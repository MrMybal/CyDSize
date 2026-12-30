#include "access_repair.hpp"
#include <windows.h>
#include <aclapi.h>
#include <sddl.h>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace fs=std::filesystem;
static void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
static void restrict_fixture(const fs::path& path,const std::wstring& sid){
    // A non-inheriting, read-only DACL on just the newly created fixture.
    PSECURITY_DESCRIPTOR descriptor=nullptr;
    auto sddl=L"D:P(A;;0x1200a9;;;"+sid+L")";
    require(ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl.c_str(),SDDL_REVISION_1,&descriptor,nullptr)!=FALSE,"test descriptor");
    BOOL present=FALSE,defaulted=FALSE;PACL acl=nullptr;
    require(GetSecurityDescriptorDacl(descriptor,&present,&acl,&defaulted)&&present,"test DACL");
    auto result=SetNamedSecurityInfoW(const_cast<LPWSTR>(path.c_str()),SE_FILE_OBJECT,
        DACL_SECURITY_INFORMATION|PROTECTED_DACL_SECURITY_INFORMATION,nullptr,nullptr,acl,nullptr);
    LocalFree(descriptor);
    require(!result,"protect test fixture");
}
static std::wstring owner(const fs::path& path){
    PSID sid=nullptr;PSECURITY_DESCRIPTOR descriptor=nullptr;
    require(!GetNamedSecurityInfoW(path.c_str(),SE_FILE_OBJECT,OWNER_SECURITY_INFORMATION,&sid,nullptr,nullptr,nullptr,&descriptor),"read owner");
    LPWSTR text=nullptr;require(ConvertSidToStringSidW(sid,&text)!=FALSE,"owner string");
    std::wstring result(text);LocalFree(text);LocalFree(descriptor);return result;
}
int main(){
    try{
        const auto root=fs::current_path()/(L"access-fixture-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
        require(fs::create_directory(root),"require fresh fixture directory");
        const auto native=root/L"Native",sub=native/L"logs",child=sub/L"chat.txt",sibling=root/L"untouched";
        fs::create_directories(sub);
        std::ofstream(child)<<"original contents";
        std::ofstream(sibling)<<"unchanged";
        const auto sid=owner(root);
        for(const auto& path:{native,sub,child,sibling})restrict_fixture(path,sid);
        auto plan=access_repair::inspect(native);
        require(plan.sid==sid&&plan.items.size()==3&&!plan.report.failed,"review must find three restricted items");
        require(access_repair::inspect(native).items.size()==3,"inspection must be read-only");
        auto stale=plan;stale.items[0].id++;stale.items[1].dacl.clear();stale.items[2].path=sibling;
        auto rejected=access_repair::grant(stale);
        require(rejected.failed==3&&!rejected.changed,"stale identity, changed ACL and out-of-scope paths must be refused");
        auto changed=access_repair::grant(plan);
        require(changed.changed==3&&!changed.failed,"repair must grant Modify to each item");
        require(access_repair::inspect(native).items.empty(),"second review should need no edits");
        require(access_repair::inspect(sibling).items.size()==1,"sibling ACL must be unchanged");
        require(access_repair::grant(access_repair::inspect(sibling)).changed==1,"restore Modify on the separate test fixture");
        for(const auto& path:{native,sub,child}){
            require(owner(path)==sid,"owner must not change");
            auto h=CreateFileW(path.c_str(),FILE_GENERIC_WRITE|DELETE,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                               nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS,nullptr);
            require(h!=INVALID_HANDLE_VALUE,"account must have Modify");CloseHandle(h);
        }
        std::ifstream input(child);std::string value;std::getline(input,value);require(value=="original contents","file must be preserved");
        const auto linked=root/L"ordinary";std::ofstream(linked)<<"outside";
        require(CreateHardLinkW((native/L"alias").c_str(),linked.c_str(),nullptr)!=FALSE,"hard link fixture");
        auto links=access_repair::inspect(native);
        require(links.report.skipped==1&&links.items.empty(),"hard link must be skipped");
        bool blocked=false;
        try{access_repair::inspect(root.root_path());}catch(const std::system_error&){blocked=true;}
        require(blocked,"drive root must be refused");
        std::atomic_bool stop{true};blocked=false;
        try{access_repair::inspect(native,&stop);}catch(const std::system_error& e){blocked=e.code().value()==ERROR_CANCELLED;}
        require(blocked,"can cancel the read-only review");
        std::cout<<"PASS: access review, nested protected ACLs, Modify, unchanged owner, scope, stale snapshot, hard links and cancellation.\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
