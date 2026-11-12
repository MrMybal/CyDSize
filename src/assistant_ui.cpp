#include "app.hpp"
#include "platform.hpp"
#include "localization.hpp"
#include "ui_helpers.hpp"
#include <shellapi.h>
#include <cyui/Core.h>
#include <fstream>

namespace {
const char* label(const char* text){thread_local std::array<std::string,32> values;thread_local std::size_t next=0;auto& value=values[next++%values.size()];value=app_locale::message(text);return value.c_str();}
}
void Application::ask_ai(const cydsize::ScanResult& result,cydsize::NodeId id){
    using namespace cydsize;
    auto item=[&](NodeId node){const auto& value=result.nodes[node];return nlohmann::json{{"path",utf8(result.path(node))},{"name",value.name},{"directory",value.directory},
        {"logicalBytes",value.bytes},{"files",value.files},{"folders",value.folders},{"modifiedUnixSeconds",value.modified},{"reparsePoint",value.reparse},{"inaccessible",value.inaccessible}};};
    nlohmann::json context={{"application","CyDSize"},{"metadataOnly",true},{"item",item(id)},
        {"scan",{{"root",utf8(result.root)},{"state",state_name(result.state)},{"partial",result.partial()}}}};
    nlohmann::json selection=nlohmann::json::array();std::size_t bytes=0;
    for(auto selected:selected_nodes_){if(selected==id||selected>=result.nodes.size())continue;auto value=item(selected);bytes+=value.dump().size();if(selection.size()>=32||bytes>48*1024)break;selection.push_back(std::move(value));}
    context["additionalSelectedItems"]=selection;context["selectionCount"]=selected_nodes_.size();
    context["sharedSelectionCount"]=selection.size()+1;
    if(result.nodes[id].directory){
        auto children=nlohmann::json::array();
        for(auto child:result.nodes[id].children){if(children.size()>=12)break;const auto& value=result.nodes[child];children.push_back({{"name",value.name},{"directory",value.directory},{"logicalBytes",value.bytes}});}
        context["childrenSample"]=children;context["childCount"]=result.nodes[id].children.size();
    }
    pending_assistant_=std::move(context);
}
void Application::load_assistant_context(const std::filesystem::path& path){
    std::ifstream stream(path);if(!stream)throw std::runtime_error("Cannot read assistant context");
    assistant_context_=nlohmann::json::parse(stream);
    stream.close();
    const auto requests=platform::executable_directory()/L"data"/L"assistant"/L"requests";
    if(path.parent_path().lexically_normal()==requests.lexically_normal()){std::error_code ignored;std::filesystem::remove(path,ignored);}
}
void Application::assistant_selector(){
    auto persist=[&](){try{assistant_->save();}catch(const std::exception& error){assistant_->error=error.what();}};
    const auto* selected=assistant_->selected_provider();
    ImGui::AlignTextToFramePadding();cyui::textDim("%s",label("Provider"));ImGui::SameLine();
    ImGui::SetNextItemWidth(cyui::dp(240));
    if(ImGui::BeginCombo("##provider",selected?selected->value("name",std::string()).c_str():label("Detecting providers"))){
        for(const auto& item:assistant_->providers){const auto id=item.value("id",std::string());
            if(ImGui::Selectable(item.value("name",id).c_str(),id==assistant_->provider)){
                try{assistant_->select_provider(id);}catch(const std::exception& error){assistant_->error=error.what();}
            }
        }ImGui::EndCombo();
    }
    selected=assistant_->selected_provider();
    if(selected){
        ImGui::SameLine();app_ui::badge(label(selected->value("status",std::string("Unavailable")).c_str()),selected->value("available",false)?cyui::Tone::success:cyui::Tone::warning);
        const auto models=selected->value("models",nlohmann::json::array());
        cyui::textDim("%s",label("Model"));ImGui::SameLine();ImGui::SetNextItemWidth(cyui::dp(330));
        if(ImGui::BeginCombo("##assistant-model",assistant_->model[0]?assistant_->model.data():label("Provider default"))){
            if(!selected->value("requiresModel",false)&&ImGui::Selectable(label("Provider default"),!assistant_->model[0])){assistant_->model[0]=0;persist();}
            for(const auto& item:models){const auto id=item.value("id",std::string());if(ImGui::Selectable(id.c_str(),id==assistant_->model.data())){strncpy_s(assistant_->model.data(),assistant_->model.size(),id.c_str(),_TRUNCATE);persist();}}
            ImGui::EndCombo();
        }
        if(models.empty())cyui::textDim("%s",label("Uses the model already configured in the provider."));
    }
}
void Application::assistant_settings(){
    assistant_->poll();
    if(!assistant_->detection_started&&!capture_){
        try{assistant_->start("",nlohmann::json::object(),true);}catch(const std::exception& error){assistant_->detection_started=true;assistant_->error=error.what();}
    }
    cyui::heading(label("AI providers"),2);
    ImGui::PushTextWrapPos(0);cyui::textDim("%s",label("Installed clients and existing sign-ins are detected automatically, as in CyAIChat. CyToolsCore runs the tasks internally."));ImGui::PopTextWrapPos();
    {cyui::ScopedDisabled disabled(assistant_->busy()||capture_);
        if(cyui::button(cyui::trLabel("Detect again").c_str())){try{assistant_->start("",nlohmann::json::object(),true);}catch(const std::exception& error){assistant_->error=error.what();}}
    }
    if(assistant_->detecting()){ImGui::SameLine();cyui::textDim("%s",label("Detecting providers"));}
    if(!assistant_->providers.empty()&&ImGui::BeginTable("providers",3,ImGuiTableFlags_RowBg|ImGuiTableFlags_BordersInnerH|ImGuiTableFlags_SizingStretchProp)){
        ImGui::TableSetupColumn(label("Provider"));ImGui::TableSetupColumn(label("Connection"));ImGui::TableSetupColumn(label("Version"));ImGui::TableHeadersRow();
        for(const auto& item:assistant_->providers){const auto id=item.value("id",std::string());ImGui::PushID(id.c_str());
            ImGui::TableNextRow();ImGui::TableNextColumn();if(ImGui::Selectable(item.value("name",id).c_str(),assistant_->provider==id,ImGuiSelectableFlags_SpanAllColumns)){try{assistant_->select_provider(id);}catch(const std::exception& error){assistant_->error=error.what();}}
            ImGui::TableNextColumn();app_ui::badge(label(item.value("status",std::string("Unavailable")).c_str()),item.value("available",false)?cyui::Tone::success:cyui::Tone::warning);
            ImGui::TableNextColumn();ImGui::TextUnformatted(item.value("version",std::string()).c_str());ImGui::PopID();
        }ImGui::EndTable();
    }
    cyui::space(8);assistant_selector();
    if(const auto* item=assistant_->selected_provider()){
        if(item->value("requiresApiKey",false)){
            cyui::textDim("%s",label("API key (only for this API provider)"));ImGui::SetNextItemWidth(-1);
            ImGui::InputText("##provider-api-key",assistant_->api_key.data(),assistant_->api_key.size(),ImGuiInputTextFlags_Password);
            cyui::textDim("%s",label("Existing environment keys are reused. New keys stay in Windows Credential Manager."));
            cyui::ScopedDisabled disabled(capture_||assistant_->busy()||!assistant_->api_key[0]);
            if(cyui::button(cyui::trLabel("Save API key").c_str())){try{assistant_->save_key();assistant_->start("",nlohmann::json::object(),true);}catch(const std::exception& error){assistant_->error=error.what();}}
        }else if(item->value("kind",std::string())=="session"){
            cyui::textDim("%s",label("Uses the account already signed in to the installed client. No API key or server URL is required."));
        }
        const auto url=item->value("documentation",std::string());
        if(url.rfind("https://",0)==0&&cyui::button(cyui::trLabel("Provider help").c_str()))ShellExecuteW(window_,L"open",cydsize::from_utf8(url).c_str(),nullptr,nullptr,SW_SHOWNORMAL);
    }
    if(!assistant_->error.empty())cyui::callout(cyui::Tone::error,label(assistant_->error.c_str()));
}
void Application::assistant_window(){
    assistant_->poll();
#ifdef CYDSIZE_UI_PREVIEW
    if(!preview_question_.empty()&&!assistant_->busy()&&assistant_->configured()){
        auto prompt=std::move(preview_question_);preview_question_.clear();
        strncpy_s(assistant_prompt_.data(),assistant_prompt_.size(),prompt.c_str(),_TRUNCATE);assistant_->start(prompt,assistant_context_);
    }
#endif
    if(!assistant_->detection_started&&!capture_){try{assistant_->start("",nlohmann::json::object(),true);}catch(const std::exception& error){assistant_->detection_started=true;assistant_->error=error.what();}}
    auto* viewport=ImGui::GetMainViewport();ImGui::SetNextWindowPos(viewport->WorkPos);ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::Begin("CyDSize###assistant",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings);
    const auto item=assistant_context_.value("item",nlohmann::json::object());
    const bool settings=assistant_config_||(assistant_->detected&&!assistant_->configured());
    if(settings){
        cyui::heading(label("MCP / SDK"),1);ImGui::TextWrapped("%s",item.value("path",std::string()).c_str());
        assistant_settings();
        if(assistant_->configured()&&cyui::primaryButton(cyui::trLabel("Return to question").c_str()))assistant_config_=false;
    }else{
        cyui::heading(label("Ask AI"),1);ImGui::SameLine();if(cyui::button(cyui::trLabel("AI providers").c_str()))assistant_config_=true;
        ImGui::TextWrapped("%s",item.value("path",std::string()).c_str());
        {cyui::ScopedDisabled disabled(assistant_->busy());assistant_selector();}
        ImGui::PushTextWrapPos(0);cyui::textDim("%s",label("The exact path and scan metadata accompany your question. File contents are not read."));ImGui::PopTextWrapPos();
        if(ImGui::CollapsingHeader(label("Shared context"))){auto text=assistant_context_.dump(2);std::vector<char> buffer(text.begin(),text.end());buffer.push_back(0);ImGui::InputTextMultiline("##assistant-context",buffer.data(),buffer.size(),{-1,cyui::dp(150)},ImGuiInputTextFlags_ReadOnly);}
        cyui::textDim("%s",label("Your question"));ImGui::InputTextMultiline("##question",assistant_prompt_.data(),assistant_prompt_.size(),{-1,cyui::dp(120)});
        {cyui::ScopedDisabled disabled(assistant_->busy()||!assistant_->configured()||!assistant_prompt_[0]||capture_);
            if(cyui::primaryButton(cyui::trLabel("Send through CyToolsCore").c_str())){try{assistant_->start(assistant_prompt_.data(),assistant_context_);}catch(const std::exception& error){assistant_->error=error.what();}}
        }
        ImGui::SameLine();{cyui::ScopedDisabled disabled(!assistant_->busy());if(cyui::button(cyui::trLabel("Cancel request").c_str()))assistant_->cancel();}
        if(!assistant_->state.empty()){ImGui::SameLine();cyui::textDim("%s",label(assistant_->detecting()?"Detecting providers":assistant_->state.c_str()));}
        if(!assistant_->error.empty())cyui::callout(cyui::Tone::error,label(assistant_->error.c_str()));
        cyui::space(8);cyui::textDim("%s",label("Answer"));std::vector<char> answer(assistant_->answer.begin(),assistant_->answer.end());answer.push_back(0);
        ImGui::InputTextMultiline("##assistant-answer",answer.data(),answer.size(),{-1,std::max(cyui::dp(90),ImGui::GetContentRegionAvail().y-cyui::dp(34))},ImGuiInputTextFlags_ReadOnly);
        if(cyui::button(cyui::trLabel("Copy answer").c_str()))ImGui::SetClipboardText(assistant_->answer.c_str());
    }
    ImGui::End();cyui::renderNotifications();
}
