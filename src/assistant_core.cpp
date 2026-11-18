#include "assistant_core.hpp"
#include "platform.hpp"
#include <cydsize/scanner.hpp>
#include <wincred.h>
#include <objbase.h>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <set>

namespace {
template<std::size_t N> void copy(std::array<char,N>& target,const std::string& value){strncpy_s(target.data(),N,value.c_str(),_TRUNCATE);}
std::filesystem::path find_root(){auto base=platform::executable_directory();for(auto at=base;!at.empty();at=at.parent_path()){if(std::filesystem::exists(at/L"app"/L"assistant_bridge.py"))return at;if(at==at.parent_path())break;}return base;}
std::wstring quoted(const std::filesystem::path& path){return L"\""+path.wstring()+L"\"";}
std::string text_field(const nlohmann::json& value,const char* key,const std::string& fallback={},std::size_t limit=4096){
    const auto at=value.find(key);return at!=value.end()&&at->is_string()&&at->get_ref<const std::string&>().size()<=limit?at->get<std::string>():fallback;
}
// Provider responses cross a process boundary. Publish only a complete, typed UI inventory.
nlohmann::json inventory(const nlohmann::json& values,bool& invalid){
    if(!values.is_array()||values.size()>64)throw std::runtime_error("Invalid assistant provider data");
    auto result=nlohmann::json::array();std::set<std::string> ids;
    for(const auto& raw:values){
        if(!raw.is_object()){invalid=true;continue;}
        const auto id=text_field(raw,"id",{},128);
        if(id.empty()||!ids.insert(id).second){invalid=true;continue;}
        bool valid=true;
        nlohmann::json item={{"id",id},{"name",text_field(raw,"name",id,256)},
            {"kind",text_field(raw,"kind")},{"status",text_field(raw,"status","Unavailable",256)},
            {"version",text_field(raw,"version",{},256)},{"documentation",text_field(raw,"documentation")},
            {"preferredModel",text_field(raw,"preferredModel",{},255)},{"models",nlohmann::json::array()}};
        for(auto key:{"available","requiresApiKey","requiresModel"}){
            const auto at=raw.find(key);const bool typed=at!=raw.end()&&at->is_boolean();
            item[key]=typed?at->get<bool>():false;if(!typed)valid=false;
        }
        const auto models=raw.find("models");
        if(models!=raw.end()&&models->is_array()&&models->size()<=256){
            for(const auto& model:*models){
                const auto model_id=model.is_object()?text_field(model,"id",{},255):std::string();
                if(model_id.empty()){valid=false;continue;}
                item["models"].push_back({{"id",model_id},{"name",text_field(model,"name",model_id)}});
            }
        }else valid=false;
        if(!valid){invalid=true;item["available"]=false;item["status"]="Invalid provider data";item["preferredModel"]="";}
        result.push_back(std::move(item));
    }
    return result;
}
}
AssistantCore::AssistantCore(bool transient):transient_(transient){
    config_path_=platform::executable_directory()/L"data"/L"assistant-providers.json";
    if(transient_)return;
    try{std::ifstream stream(config_path_);if(stream){auto value=nlohmann::json::parse(stream);provider=text_field(value,"provider",{},128);
        const auto models=value.find("models");if(models!=value.end()&&models->is_object())for(auto at=models->begin();at!=models->end();++at)if(at.value().is_string())models_[at.key()]=at.value();
        copy(model,text_field(models_,provider.c_str(),{},255));}}
    catch(...){error="Cannot load assistant preferences";}
}
AssistantCore::~AssistantCore(){
    cancel();
    if(process_){if(WaitForSingleObject(process_,12000)==WAIT_TIMEOUT&&job_)TerminateJobObject(job_,1);CloseHandle(process_);}
    if(job_)CloseHandle(job_);
    SecureZeroMemory(api_key.data(),api_key.size());clear_work();
}
void AssistantCore::clear_work(){
    if(work_.empty())return;
    std::error_code ignored;for(auto name:{L"request.json",L"status.json",L"status.tmp",L"cancel"})std::filesystem::remove(work_/name,ignored);
    std::filesystem::remove(work_,ignored);work_.clear();
}
const nlohmann::json* AssistantCore::selected_provider() const {
    for(const auto& item:providers)if(item.value("id",std::string())==provider)return &item;
    return nullptr;
}
bool AssistantCore::configured() const {const auto* item=selected_provider();return detected&&item&&item->value("available",false)&&(!item->value("requiresModel",false)||model[0]);}
void AssistantCore::save(){
    if(transient_)return;
    if(!provider.empty())models_[provider]=model.data();
    std::filesystem::create_directories(config_path_.parent_path());auto temporary=config_path_;temporary+=L"."+std::to_wstring(GetCurrentProcessId())+L".tmp";
    {std::ofstream stream(temporary);stream<<nlohmann::json{{"schemaVersion",1},{"provider",provider},{"models",models_}}.dump(2);if(!stream)throw std::runtime_error("Cannot save assistant preferences");}
    if(!MoveFileExW(temporary.c_str(),config_path_.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("Cannot save assistant preferences");
}
void AssistantCore::select_provider(const std::string& id){
    if(provider!=id)SecureZeroMemory(api_key.data(),api_key.size());
    if(!provider.empty())models_[provider]=model.data();
    provider=id;copy(model,models_.value(provider,std::string()));
    if(const auto* item=selected_provider();item&&!model[0]){
        copy(model,item->value("preferredModel",std::string()));
        if(item->value("requiresModel",false)&&!model[0]){const auto& values=item->value("models",nlohmann::json::array());if(!values.empty())copy(model,values[0].value("id",std::string()));}
    }
    save();
}
void AssistantCore::save_key(){
    if(provider!="openai"&&provider!="openrouter"&&provider!="anthropic"&&provider!="openai-compatible")throw std::runtime_error("Select an API provider first");
    if(!api_key[0])return;
    auto name=L"CyDSize/AI/"+cydsize::from_utf8(provider).wstring();CREDENTIALW credential{};credential.Type=CRED_TYPE_GENERIC;credential.TargetName=name.data();credential.Persist=CRED_PERSIST_LOCAL_MACHINE;
    credential.CredentialBlob=reinterpret_cast<BYTE*>(api_key.data());credential.CredentialBlobSize=static_cast<DWORD>(strlen(api_key.data()));
    const bool saved=CredWriteW(&credential,0)!=FALSE;SecureZeroMemory(api_key.data(),api_key.size());
    if(!saved)throw std::runtime_error("Cannot save provider API key");
}
void AssistantCore::adopt_inventory(const nlohmann::json& values){
    bool invalid=false;auto checked=inventory(values,invalid);
    providers=std::move(checked);detected=true;inventory_loaded_=true;
    if(!selected_provider()){
        provider.clear();for(const auto& item:providers)if(item.value("available",false)){provider=item.value("id",std::string());break;}
        if(provider.empty()&&!providers.empty())provider=providers[0].value("id",std::string());
    }
    try{select_provider(provider);}catch(const std::exception& failure){error=failure.what();}
    if(invalid)error="Some assistant providers returned invalid data";
}
#ifdef CYDSIZE_UI_PREVIEW
void AssistantCore::preview_providers(const nlohmann::json& values){detection_started=true;adopt_inventory(values);}
#endif
void AssistantCore::start(const std::string& prompt,const nlohmann::json& context,bool detect){
    if(busy())return;
    if(!detect&&!configured())throw std::runtime_error("Choose an available assistant provider");
    const auto root=find_root();auto python=root/L"runtime"/L"python"/L"python.exe";
    if(!std::filesystem::exists(python))python=root/L"runtime"/L"python"/L"Scripts"/L"python.exe";
    const auto script=root/L"app"/L"assistant_bridge.py";
    if(!std::filesystem::exists(python)||!std::filesystem::exists(script))throw std::runtime_error("CyToolsCore Python runtime is unavailable");
    GUID id{};if(FAILED(CoCreateGuid(&id)))throw std::runtime_error("Cannot create assistant request");wchar_t name[40];StringFromGUID2(id,name,40);
    clear_work();work_=config_path_.parent_path()/L"assistant"/L"jobs"/name;std::filesystem::create_directories(work_);
    action_=detect?"detect":"send";nlohmann::json request={{"action",action_},{"parentPid",GetCurrentProcessId()}};
    if(!detect){save();request["provider"]=provider;request["model"]=model.data();request["prompt"]=prompt;request["context"]=context;}
    const auto input=work_/L"request.json";{std::ofstream stream(input);stream<<request.dump();if(!stream)throw std::runtime_error("Cannot create assistant request");}
    std::wstring command=quoted(python)+L" -X utf8 -u "+quoted(script)+L" "+quoted(input);
    HANDLE owned=CreateJobObjectW(nullptr,nullptr);JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if(!owned||!SetInformationJobObject(owned,JobObjectExtendedLimitInformation,&limits,sizeof(limits))){if(owned)CloseHandle(owned);throw std::runtime_error("Cannot isolate assistant process");}
    STARTUPINFOW startup{sizeof(startup)};startup.dwFlags=STARTF_USESHOWWINDOW;startup.wShowWindow=SW_HIDE;PROCESS_INFORMATION process{};
    if(!CreateProcessW(python.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW|CREATE_SUSPENDED,nullptr,root.c_str(),&startup,&process)){CloseHandle(owned);throw std::runtime_error("Cannot start CyToolsCore companion");}
    if(!AssignProcessToJobObject(owned,process.hProcess)){TerminateProcess(process.hProcess,1);CloseHandle(process.hThread);CloseHandle(process.hProcess);CloseHandle(owned);throw std::runtime_error("Cannot isolate assistant process");}
    ResumeThread(process.hThread);CloseHandle(process.hThread);job_=owned;process_=process.hProcess;
    cancelling_=false;inventory_loaded_=false;state=detect?"Detecting providers":"Connecting";answer.clear();error.clear();polled_=0;if(detect)detection_started=true;
}
void AssistantCore::cancel(){if(process_&&!cancelling_){std::ofstream signal(work_/L"cancel");cancelling_=true;state="Cancelling";}}
void AssistantCore::read_status(){
    try {
        // Allow delete sharing and release the snapshot before parsing it.
        const auto handle=CreateFileW((work_/L"status.json").c_str(),GENERIC_READ,
            FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(handle==INVALID_HANDLE_VALUE)return;
        std::unique_ptr<void,decltype(&CloseHandle)> file(handle,CloseHandle);
        LARGE_INTEGER size{};
        if(!GetFileSizeEx(file.get(),&size)||size.QuadPart<=0||size.QuadPart>4*1024*1024)return;
        std::string data(static_cast<std::size_t>(size.QuadPart),'\0');
        DWORD read=0;
        if(!ReadFile(file.get(),data.data(),static_cast<DWORD>(data.size()),&read,nullptr)||read!=data.size())return;
        file.reset();
        const auto result=nlohmann::json::parse(data);
        if(!result.is_object())throw std::runtime_error("Invalid assistant provider data");
        state=text_field(result,"state",state,256);answer=text_field(result,"answer",{},2*1024*1024);
        // Keep inventory diagnostics on subsequent polls of the same final status.
        if(!inventory_loaded_)error=text_field(result,"error");
        if(result.contains("providers")&&!inventory_loaded_)adopt_inventory(result["providers"]);
    }catch(const nlohmann::json::parse_error&){/* Keep the last complete response. */}
    catch(const std::exception& failure){error=failure.what();}
}
void AssistantCore::poll(){
    if(!process_||GetTickCount64()-polled_<100)return;polled_=GetTickCount64();read_status();
    if(WaitForSingleObject(process_,0)==WAIT_OBJECT_0){DWORD code=1;GetExitCodeProcess(process_,&code);CloseHandle(process_);process_=nullptr;read_status();
        if(job_){CloseHandle(job_);job_=nullptr;}
        if(code&&error.empty())error="CyToolsCore companion failed";
        if(state!="Completed"&&state!="Cancelled"&&error.empty())error="CyToolsCore request ended without a final result";
        if(!error.empty())state="Failed";clear_work();
    }
}
