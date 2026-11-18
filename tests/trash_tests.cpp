#include <cydsize/trash.hpp>
#include <cydsize/scanner.hpp>
#include <nlohmann/json.hpp>
#include <windows.h>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <chrono>

using namespace cydsize;
void require(bool value,const char* message){if(!value)throw std::runtime_error(message);}
TrashSnapshot wait_for(TrashQueue&q,const std::function<bool(const TrashSnapshot&)>& condition){
    const auto until=std::chrono::steady_clock::now()+std::chrono::seconds(15);
    while(std::chrono::steady_clock::now()<until){auto view=q.snapshot();if(condition(view))return view;std::this_thread::sleep_for(std::chrono::milliseconds(10));}
    const auto view=q.snapshot();std::cerr<<"Storage: "<<view.storage_error<<'\n';for(const auto&e:view.entries)std::cerr<<e.original_path<<" "<<trash_state_name(e.state)<<" "<<e.error<<'\n';
    throw std::runtime_error("Recycle Bin task timeout");
}
TrashEntry entry(TrashQueue&q,const std::string&id){for(const auto&e:q.snapshot().entries)if(e.id==id)return e;throw std::runtime_error("Task not found");}
void settled(TrashQueue&q,const std::string&id){wait_for(q,[&](const auto&v){for(const auto&e:v.entries)if(e.id==id)return !trash_pending(e);return false;});}
void write(const std::filesystem::path&p,const std::string&data){std::ofstream file(p,std::ios::binary);file<<data;require(bool(file),"Cannot write fixture");}
std::string read(const std::filesystem::path&p){std::ifstream file(p,std::ios::binary);return std::string(std::istreambuf_iterator<char>(file),{});}
void temporary_restore_failure(TrashQueue& queue,const std::string& id) {
    // Only this test's recycled fixture is touched. Keep a handle with WRITE_DAC
    // so the original permissions can be restored even while attributes are denied.
    const auto bin_path=from_utf8(entry(queue,id).recycled_path);
    const auto handle=CreateFileW(bin_path.c_str(),READ_CONTROL|WRITE_DAC,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    require(handle!=INVALID_HANDLE_VALUE,"Cannot open fixture permissions");
    struct Close {HANDLE handle;~Close(){CloseHandle(handle);}} close{handle};
    DWORD length=0;
    GetKernelObjectSecurity(handle,DACL_SECURITY_INFORMATION,nullptr,0,&length);
    std::vector<BYTE> original(length);
    require(length&&GetKernelObjectSecurity(handle,DACL_SECURITY_INFORMATION,original.data(),length,&length),"Cannot save fixture permissions");
    SECURITY_DESCRIPTOR restricted{};ACL empty{};
    require(InitializeSecurityDescriptor(&restricted,SECURITY_DESCRIPTOR_REVISION)&&InitializeAcl(&empty,sizeof(empty),ACL_REVISION)&&
            SetSecurityDescriptorDacl(&restricted,TRUE,&empty,FALSE),"Cannot prepare fixture permissions");
    require(SetKernelObjectSecurity(handle,DACL_SECURITY_INFORMATION,&restricted),"Cannot deny reads of fixture attributes");
    struct Restore {HANDLE handle;PSECURITY_DESCRIPTOR original;~Restore(){SetKernelObjectSecurity(handle,DACL_SECURITY_INFORMATION,original);}} restore{handle,original.data()};
    require(queue.restore(id),"Temporary read failure should enter the queue");settled(queue,id);
    const auto failed=entry(queue,id);
    require(failed.state==TrashState::failed&&failed.in_bin,"Temporary identity read failure must leave a retryable task");
}
void set_modified_ticks(const std::filesystem::path& path,std::uint64_t ticks) {
    const auto handle=CreateFileW(path.c_str(),FILE_WRITE_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                                  nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    require(handle!=INVALID_HANDLE_VALUE,"Cannot set fixture timestamp");
    const FILETIME stamp{static_cast<DWORD>(ticks),static_cast<DWORD>(ticks>>32)};
    const auto written=SetFileTime(handle,nullptr,nullptr,&stamp);
    CloseHandle(handle);require(written,"Cannot set fixture timestamp");
}
void write_legacy_fixture(const std::filesystem::path& journal,const std::string& folder_id,const std::string& file_id){
    nlohmann::json folder,file;
    {
        std::ifstream input(journal);
        for(std::string line;std::getline(input,line);){
            const auto record=nlohmann::json::parse(line);
            if(record.at("id")==folder_id)folder=record;
            if(record.at("id")==file_id)file=record;
        }
    }
    require(folder.at("state")=="trashed"&&file.at("state")=="restored","Expected recycled and restored migration fixtures");
    folder.erase("expectedFiletime");folder["inBin"]=false;folder["state"]="unavailable";folder["action"]="restore";
    file.erase("expectedFiletime");
    auto missing=folder;missing["id"]="legacy-missing";missing["recycledPath"]=utf8(journal.parent_path()/L"missing-recycled-fixture");
    auto replaced=folder;replaced["id"]="legacy-replaced";replaced["fileId"]=folder.at("fileId").get<std::uint64_t>()^1ULL;
    std::ofstream append(journal,std::ios::binary|std::ios::app);
    for(const auto* record:{&folder,&file,&missing,&replaced})append<<record->dump()<<'\n';
    append.flush();require(bool(append),"Cannot write legacy fixture journal");
}
int main(int argc,char** argv){
    try{
        if(argc==3&&std::string(argv[1])=="--ui-fixture"){
            const auto base=std::filesystem::absolute(from_utf8(argv[2]));
            require(base.filename().wstring().find(L"task-ui-")==0&&base.parent_path().filename()==L"artifacts","UI fixture must be in the task-ui artifacts directory");
            require(!std::filesystem::exists(base),"UI fixture directory must be new");
            std::filesystem::create_directories(base/L"input"/L"Sample folder");
            const auto file=base/L"input"/L"Sample file.txt",folder=base/L"input"/L"Sample folder";
            write(file,"sample file contents");write(folder/L"Nested.txt","sample nested contents");
            TrashQueue queue(base/L"history",0);wait_for(queue,[](const auto& v){return v.ready;});
            queue.pause(true);
            // A directory timestamp change must not reject the selected directory.
            const auto ids=queue.enqueue({{file,20,0},{folder,22,1}});
            wait_for(queue,[](const auto& v){return v.entries.size()==2&&v.entries[0].identity_recorded&&v.entries[1].identity_recorded;});
            write(folder/L"Added after scan.txt","new contents after scheduling");queue.pause(false);
            for(const auto& id:ids)settled(queue,id);
            for(const auto& id:ids)require(entry(queue,id).state==TrashState::trashed,"UI fixtures must enter the Recycle Bin");
            std::cout<<"PASS: disposable UI fixtures recycled, including a directory with a changed scan timestamp.\n";return 0;
        }
        if(argc==3&&std::string(argv[1])=="--restore-ui-fixture"){
            const auto base=std::filesystem::absolute(from_utf8(argv[2]));
            require(base.filename().wstring().find(L"task-ui-")==0&&base.parent_path().filename()==L"artifacts","UI fixture must be in the task-ui artifacts directory");
            TrashQueue queue(base/L"history",0);wait_for(queue,[](const auto& v){return v.ready;});
            std::vector<std::string> ids;for(const auto& e:queue.snapshot().entries)if(e.in_bin&&!trash_pending(e))ids.push_back(e.id);
            queue.restore_many(ids);queue.pause(false);for(const auto& id:ids)settled(queue,id);
            require(read(base/L"input"/L"Sample file.txt")=="sample file contents","UI fixture file contents must be restored");
            require(read(base/L"input"/L"Sample folder"/L"Nested.txt")=="sample nested contents","UI fixture folder contents must be restored");
            require(read(base/L"input"/L"Sample folder"/L"Added after scan.txt")=="new contents after scheduling","New folder contents must be included and restored");return 0;
        }
        const auto base=std::filesystem::current_path()/(L"recycle-fixture-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
        require(trash_path_within(trash_path_key(base),trash_path_key(base.root_path())),"A drive scan includes files under its root");
        require(!trash_path_within("c:\\foo-old","c:\\foo"),"Path comparison needs a component boundary");
        std::filesystem::create_directories(base/L"input"/L"dossier été 日本語");
        const auto folder=base/L"input"/L"dossier été 日本語",nested=folder/L"original.txt",file=base/L"input"/L"file.txt";
        write(nested,"nested original contents");write(file,"top-level original contents");
        std::string folder_id,file_id,waiting_id;
        {
            TrashQueue queue(base/L"history",0);wait_for(queue,[](const auto&v){return v.ready;});require(queue.snapshot().storage_error.empty(),"History must be writable");
            queue.pause(true);
            const auto prefix=base/L"input"/L"foo",sibling=base/L"input"/L"foo-old";
            std::filesystem::create_directory(prefix);write(prefix/L"a","child");write(sibling,"sibling");
            const auto pending=queue.enqueue({{sibling},{prefix/L"a"}});
            bool overlap=false;try{queue.enqueue({{prefix}});}catch(const std::invalid_argument&){overlap=true;}
            require(overlap&&pending.size()==2,"A lexical sibling must not mask a pending descendant");
            for(const auto& id:pending)require(queue.cancel(id),"Cancel overlap fixtures before resuming");
            auto cancel_ids=queue.enqueue({{file,27,0}});require(cancel_ids.size()==1,"One task expected");
            require(queue.cancel(cancel_ids[0]),"Queued task must be cancellable");std::this_thread::sleep_for(std::chrono::milliseconds(50));
            require(std::filesystem::exists(file)&&entry(queue,cancel_ids[0]).state==TrashState::cancelled,"Cancelled file must remain untouched");
            auto ids=queue.enqueue({{nested,24,0},{folder,24,0},{file,27,0}});require(ids.size()==2,"Parent/child selections must be deduplicated");
            for(auto&id:ids){if(entry(queue,id).original_path==utf8(folder))folder_id=id;else file_id=id;}
            queue.pause(false);settled(queue,folder_id);settled(queue,file_id);
            require(entry(queue,folder_id).state==TrashState::trashed,"Folder must enter Windows Recycle Bin");
            require(entry(queue,file_id).state==TrashState::trashed,"File must enter Windows Recycle Bin");
            require(!std::filesystem::exists(folder)&&!std::filesystem::exists(file),"Recycled originals must be absent");
            require(!entry(queue,file_id).recycled_pidl.empty(),"Recoverable Shell identity must be recorded");
            queue.pause(true);require(queue.restore(file_id),"Restore should enter the queue");require(queue.cancel(file_id),"Queued restoration must be cancellable");
            require(entry(queue,file_id).in_bin&&!std::filesystem::exists(file),"Cancelling restoration must preserve the recycled item");queue.pause(false);
            write(file,"conflicting content must survive");require(queue.restore(file_id),"Restore should be queued");settled(queue,file_id);
            require(entry(queue,file_id).state==TrashState::failed&&entry(queue,file_id).in_bin,"Destination conflict must retain the recycled original");
            require(read(file)=="conflicting content must survive","Restore cannot overwrite an existing destination");
            std::filesystem::rename(file,base/L"input"/L"conflict-backup.txt");
            temporary_restore_failure(queue,file_id);
            require(queue.restore(file_id),"Temporary identity errors must be retryable after access returns");settled(queue,file_id);
            require(entry(queue,file_id).state==TrashState::restored&&read(file)=="top-level original contents","File restore contents mismatch");
            queue.pause(true);waiting_id=queue.enqueue({{file,27,0}})[0];
            TrashQueue second(base/L"history",0);wait_for(second,[](const auto&v){return v.ready;});require(!second.snapshot().storage_error.empty(),"Concurrent owners must be refused");
        }
        write_legacy_fixture(base/L"history"/L"history.jsonl",folder_id,file_id);
        {
            TrashQueue queue(base/L"history",0);wait_for(queue,[](const auto&v){return v.ready;});
            require(queue.snapshot().paused,"Pending tasks must reopen paused");require(std::filesystem::exists(file),"Restart cannot silently recycle queued files");
            require(entry(queue,folder_id).in_bin&&entry(queue,folder_id).state==TrashState::failed,"An old temporarily unavailable item becomes retryable without being queued");
            require(entry(queue,file_id).state==TrashState::restored&&!queue.restore(file_id),"Already restored legacy items must remain settled");
            require(!queue.restore("legacy-missing")&&!queue.restore("legacy-replaced"),"Missing or replaced legacy items cannot be restored");
            require(queue.cancel(waiting_id),"Restored pending queue must remain cancellable");require(queue.restore(folder_id),"History must support restore after restart");
            queue.pause(false);settled(queue,folder_id);
            require(entry(queue,folder_id).state==TrashState::restored&&read(nested)=="nested original contents","Unicode folder restore after restart failed");
            bool rejected=false;try{queue.enqueue({{base.root_path(),0,0}});}catch(...){rejected=true;}require(rejected,"Volume roots must be refused");
            rejected=false;try{queue.enqueue({{base,0,0}});}catch(...){rejected=true;}require(rejected,"History ancestors must be protected");
            queue.pause(true);auto id=queue.enqueue({{file,27,1}})[0];queue.pause(false);settled(queue,id);
            require(entry(queue,id).state==TrashState::failed&&std::filesystem::exists(file),"Changed scan entries must be refused");
            const auto edited=base/L"input"/L"edited.txt";write(edited,"a");
            constexpr std::uint64_t ticks=133700000000000010ULL;
            set_modified_ticks(edited,ticks);
            queue.pause(true);const auto edited_id=queue.enqueue({{edited,1,0,ticks}}).front();
            wait_for(queue,[&](const auto& view){for(const auto& e:view.entries)if(e.id==edited_id)return e.identity_recorded;return false;});
            set_modified_ticks(edited,ticks+1);queue.pause(false);settled(queue,edited_id);
            require(entry(queue,edited_id).state==TrashState::failed&&read(edited)=="a","A one-tick same-size edit must be refused");
            write(edited,"longer");set_modified_ticks(edited,ticks);
            const auto size_id=queue.enqueue({{edited,1,0,ticks}}).front();settled(queue,size_id);
            require(entry(queue,size_id).state==TrashState::failed&&read(edited)=="longer","A changed size must be refused even at the same timestamp");
            std::filesystem::rename(edited,base/L"input"/L"saved-edited.txt");std::filesystem::create_directory(edited);
            const auto type_id=queue.enqueue({{edited,6,0,ticks}}).front();settled(queue,type_id);
            require(entry(queue,type_id).state==TrashState::failed&&std::filesystem::is_directory(edited),"A directory replacing a scanned file must be refused");
            queue.pause(true);auto replaced=queue.enqueue({{file,27,0}})[0];
            wait_for(queue,[&](const auto&v){for(const auto&e:v.entries)if(e.id==replaced)return e.identity_recorded;return false;});
            std::filesystem::rename(file,base/L"input"/L"replacement-backup.txt");write(file,"replacement must survive");queue.pause(false);settled(queue,replaced);
            require(entry(queue,replaced).state==TrashState::failed&&read(file)=="replacement must survive","A replacement at a queued path must be protected");
            const auto child=base/L"input"/L"separate-parent"/L"child.txt";std::filesystem::create_directory(child.parent_path());write(child,"separate child");
            auto child_task=queue.enqueue({{child,14,0}})[0];settled(queue,child_task);
            auto parent_task=queue.enqueue({{child.parent_path(),0,0}})[0];settled(queue,parent_task);
            queue.pause(true);require(queue.restore_many({child_task,parent_task})==2,"Batch restore must accept both history entries");queue.pause(false);
            settled(queue,parent_task);settled(queue,child_task);require(read(child)=="separate child","Batch restore must restore the parent before the separately recycled child");
        }
        {
            const auto delayed=base/L"input"/L"delayed.txt";write(delayed,"delayed");TrashQueue queue(base/L"delay-history",1);wait_for(queue,[](const auto&v){return v.ready;});
            const auto id=queue.enqueue({{delayed,7,0}})[0];std::this_thread::sleep_for(std::chrono::milliseconds(200));
            require(std::filesystem::exists(delayed)&&entry(queue,id).state==TrashState::queued,"Grace interval must leave the original untouched");
            settled(queue,id);require(entry(queue,id).state==TrashState::trashed,"Delayed task must run after its grace interval");require(queue.restore(id),"Delayed fixture must be restorable");settled(queue,id);
        }
        // Keep the tiny restored fixture and its journal for review; no test uses
        // a user-owned input or empties the Recycle Bin.
        std::cout<<"PASS: actual Windows recycling, file/folder restore, Unicode, conflict protection, parent deduplication, cancellation, restart persistence, paused restart, owner lock, changed-file rejection.\n";
        std::cout<<utf8(base)<<'\n';return 0;
    }catch(const std::exception&e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
}
