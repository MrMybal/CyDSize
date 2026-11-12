#include "assistant_core.hpp"
#include "platform.hpp"
#include <cydsize/scanner.hpp>
#include <wincred.h>
#include <objbase.h>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace {
template<std::size_t N> void copy(std::array<char,N>& target,const std::string& value){strncpy_s(target.data(),N,value.c_str(),_TRUNCATE);}
std::filesystem::path find_root(){auto base=platform::executable_directory();for(auto at=base;!at.empty();at=at.parent_path()){if(std::filesystem::exists(at/L"app"/L"assistant_bridge.py"))return at;if(at==at.parent_path())break;}return base;}
std::wstring quoted(const std::filesystem::path& path){return L"\""+path.wstring()+L"\"";}
}
AssistantCore::AssistantCore(){
    config_path_=platform::executable_directory()/L"data"/L"core-connection.json";
    std::uint64_t identity=14695981039346656037ULL;
    for(auto c:cydsize::utf8(platform::executable_directory())){identity^=static_cast<unsigned char>(c);identity*=1099511628211ULL;}
    credential_target_=L"CyDSize/CyToolsCore/"+std::to_wstring(identity);
    copy(prompt_field,"prompt");copy(parameters,"{}");
    try{
        std::ifstream stream(config_path_);if(stream){auto config=nlohmann::json::parse(stream);
            copy(url,config.value("url",std::string()));copy(operation,config.value("operationId",std::string()));
            copy(prompt_field,config.value("promptField",std::string("prompt")));copy(backend,config.value("backendId",std::string()));
            copy(model,config.value("modelId",std::string()));copy(parameters,config.value("parameters",nlohmann::json::object()).dump(2));}
    }catch(...){error="Cannot load CyToolsCore connection";}
    PCREDENTIALW credential=nullptr;
    if(CredReadW(credential_target_.c_str(),CRED_TYPE_GENERIC,0,&credential)){has_credential_=credential->CredentialBlobSize>0;CredFree(credential);}
}
AssistantCore::~AssistantCore(){
    cancel();
    if(process_){if(WaitForSingleObject(process_,12000)==WAIT_TIMEOUT)TerminateProcess(process_,1);CloseHandle(process_);}
    SecureZeroMemory(token.data(),token.size());
    clear_work();
}
void AssistantCore::clear_work(){
    if(work_.empty())return;
    std::error_code ignored;for(auto name:{L"request.json",L"status.json",L"status.tmp",L"cancel"})std::filesystem::remove(work_/name,ignored);
    std::filesystem::remove(work_,ignored);work_.clear();
}
bool AssistantCore::configured() const {return url[0]&&operation[0]&&prompt_field[0]&&has_credential_;}
void AssistantCore::save(){
    if(!url[0]||!prompt_field[0])throw std::runtime_error("Complete the CyToolsCore connection fields");
    auto params=nlohmann::json::parse(parameters.data());if(!params.is_object())throw std::runtime_error("Parameters must be a JSON object");
    if(token[0]){
        CREDENTIALW credential{};credential.Type=CRED_TYPE_GENERIC;credential.TargetName=credential_target_.data();credential.Persist=CRED_PERSIST_LOCAL_MACHINE;
        credential.CredentialBlob=reinterpret_cast<BYTE*>(token.data());credential.CredentialBlobSize=static_cast<DWORD>(strlen(token.data()));
        if(!CredWriteW(&credential,0))throw std::runtime_error("Cannot save CyToolsCore credential");
        has_credential_=true;SecureZeroMemory(token.data(),token.size());
    }
    if(!has_credential_)throw std::runtime_error("Enter the CyToolsCore client token");
    nlohmann::json config={{"schemaVersion",1},{"url",url.data()},{"operationId",operation.data()},{"promptField",prompt_field.data()},
        {"backendId",backend.data()},{"modelId",model.data()},{"parameters",params}};
    std::filesystem::create_directories(config_path_.parent_path());auto temporary=config_path_;temporary+=L".tmp";
    {std::ofstream stream(temporary);stream<<config.dump(2);if(!stream)throw std::runtime_error("Cannot save CyToolsCore connection");}
    if(!MoveFileExW(temporary.c_str(),config_path_.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("Cannot save CyToolsCore connection");
    error.clear();
}
void AssistantCore::start(const std::string& prompt,const nlohmann::json& context,bool diagnose){
    if(busy())return;
    if(!configured()&&!(diagnose&&url[0]&&has_credential_))throw std::runtime_error("Configure the CyToolsCore connection first");
    const auto root=find_root();auto python=root/L"runtime"/L"python"/L"python.exe";
    if(!std::filesystem::exists(python))python=root/L"runtime"/L"python"/L"Scripts"/L"python.exe";
    const auto script=root/L"app"/L"assistant_bridge.py";
    if(!std::filesystem::exists(python)||!std::filesystem::exists(script))throw std::runtime_error("CyToolsCore Python runtime is unavailable");
    GUID id{};if(FAILED(CoCreateGuid(&id)))throw std::runtime_error("Cannot create assistant request");wchar_t name[40];StringFromGUID2(id,name,40);
    clear_work();work_=config_path_.parent_path()/L"assistant"/L"jobs"/name;std::filesystem::create_directories(work_);
    nlohmann::json request={{"action",diagnose?"describe":"send"},{"connection",{{"url",url.data()},{"operationId",operation.data()},
        {"promptField",prompt_field.data()},{"backendId",backend.data()},{"modelId",model.data()},{"parameters",nlohmann::json::parse(parameters.data())}}},
        {"credentialTarget",cydsize::utf8(credential_target_)},{"prompt",prompt},{"context",context},{"parentPid",GetCurrentProcessId()}};
    const auto input=work_/L"request.json";{std::ofstream stream(input);stream<<request.dump();if(!stream)throw std::runtime_error("Cannot create assistant request");}
    std::wstring command=quoted(python)+L" -X utf8 -u "+quoted(script)+L" "+quoted(input);
    STARTUPINFOW startup{sizeof(startup)};startup.dwFlags=STARTF_USESHOWWINDOW;startup.wShowWindow=SW_HIDE;PROCESS_INFORMATION process{};
    if(!CreateProcessW(python.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,root.c_str(),&startup,&process))throw std::runtime_error("Cannot start CyToolsCore companion");
    CloseHandle(process.hThread);process_=process.hProcess;cancelling_=false;state="Connecting";answer.clear();error.clear();polled_=0;
}
void AssistantCore::cancel(){if(process_&&!cancelling_){std::ofstream signal(work_/L"cancel");cancelling_=true;state="Cancelling";}}
void AssistantCore::read_status(){
    try{const auto path=work_/L"status.json";std::error_code ignored;
        if(std::filesystem::file_size(path,ignored)<=1024*1024){std::ifstream stream(path);if(stream){auto result=nlohmann::json::parse(stream);state=result.value("state",std::string());answer=result.value("answer",std::string());error=result.value("error",std::string());}}
    }catch(...){/* A replace can race a polling read; keep the last complete result. */}
}
void AssistantCore::poll(){
    if(!process_||GetTickCount64()-polled_<100)return;polled_=GetTickCount64();
    read_status();
    if(WaitForSingleObject(process_,0)==WAIT_OBJECT_0){DWORD code=1;GetExitCodeProcess(process_,&code);CloseHandle(process_);process_=nullptr;
        read_status();
        if(code&&error.empty())error="CyToolsCore companion failed";
        if(state!="Completed"&&state!="Cancelled"&&error.empty())error="CyToolsCore request ended without a final result";
        if(!error.empty())state="Failed";
        clear_work();
    }
}
