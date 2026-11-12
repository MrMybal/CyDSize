#include "app.hpp"
#include "platform.hpp"
#include "localization.hpp"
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
void Application::assistant_settings(){
    assistant_->poll();
    if(cyui::beginSection(label("CyToolsCore assistant connection"))){
        if(cyui::beginProperties("core-connection",180)){
            cyui::property(label("CyToolsCore URL"));ImGui::SetNextItemWidth(-1);ImGui::InputText("##core-url",assistant_->url.data(),assistant_->url.size());
            cyui::property(label("Client token"));ImGui::SetNextItemWidth(-1);ImGui::InputText("##core-token",assistant_->token.data(),assistant_->token.size(),ImGuiInputTextFlags_Password);
            cyui::property(label("Operation ID"));ImGui::SetNextItemWidth(-1);ImGui::InputText("##core-operation",assistant_->operation.data(),assistant_->operation.size());
            cyui::property(label("Prompt field"));ImGui::SetNextItemWidth(-1);ImGui::InputText("##core-field",assistant_->prompt_field.data(),assistant_->prompt_field.size());
            cyui::endProperties();
        }
        ImGui::PushTextWrapPos(0);cyui::textDim("%s",label("Use the existing CyToolsCore connection and its configured operation. The client token stays in Windows Credential Manager."));ImGui::PopTextWrapPos();
        if(ImGui::CollapsingHeader(label("Advanced operation parameters"))){
            ImGui::SetNextItemWidth(-1);ImGui::InputTextWithHint("##core-backend",label("Backend ID (optional)"),assistant_->backend.data(),assistant_->backend.size());
            ImGui::SetNextItemWidth(-1);ImGui::InputTextWithHint("##core-model",label("Model ID (optional)"),assistant_->model.data(),assistant_->model.size());
            ImGui::InputTextMultiline("##core-parameters",assistant_->parameters.data(),assistant_->parameters.size(),{-1,cyui::dp(110)});
        }
        {cyui::ScopedDisabled disabled(assistant_->busy()||capture_);
            if(cyui::primaryButton(cyui::trLabel("Save connection").c_str())){
                try{assistant_->save();assistant_config_=!assistant_->configured();cyui::notify(label("Connection saved"),cyui::Tone::success);}
                catch(const std::exception& error){assistant_->error=app_locale::message(error.what());}
            }
            ImGui::SameLine();if(cyui::button(cyui::trLabel("Check CyToolsCore connection").c_str())){
                try{assistant_->save();assistant_->start("",nlohmann::json::object(),true);}
                catch(const std::exception& error){assistant_->error=app_locale::message(error.what());}
            }
        }
        if(!assistant_->error.empty())cyui::callout(cyui::Tone::error,label(assistant_->error.c_str()));
        if(assistant_->busy())cyui::textDim("%s",label(assistant_->state.c_str()));
        if(!assistant_->answer.empty()&&ImGui::CollapsingHeader(label("CyToolsCore response"))){
            std::vector<char> answer(assistant_->answer.begin(),assistant_->answer.end());answer.push_back(0);
            ImGui::InputTextMultiline("##core-diagnostic",answer.data(),answer.size(),{-1,cyui::dp(180)},ImGuiInputTextFlags_ReadOnly);
        }
        cyui::endSection();
    }
}
void Application::assistant_window(){
    assistant_->poll();auto* viewport=ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::Begin("CyDSize###assistant",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings);
    if(assistant_config_||!assistant_->configured()){
        cyui::heading(label("MCP / SDK"),1);
        cyui::callout(cyui::Tone::info,label("Configure CyToolsCore to ask about this item. Its context is preserved in this window."));
        assistant_settings();
        if(assistant_->configured()&&cyui::button(cyui::trLabel("Return to question").c_str()))assistant_config_=false;
    }else{
        cyui::heading(label("Ask AI"),1);ImGui::SameLine();
        if(cyui::button(cyui::trLabel("MCP / SDK").c_str()))assistant_config_=true;
        const auto item=assistant_context_.value("item",nlohmann::json::object());
        ImGui::TextWrapped("%s",item.value("path",std::string()).c_str());
        cyui::textDim("%s",label("The exact path and scan metadata accompany your question. File contents are not read."));
        if(ImGui::CollapsingHeader(label("Shared context"))){
            auto text=assistant_context_.dump(2);std::vector<char> buffer(text.begin(),text.end());buffer.push_back(0);
            ImGui::InputTextMultiline("##assistant-context",buffer.data(),buffer.size(),{-1,cyui::dp(150)},ImGuiInputTextFlags_ReadOnly);
        }
        cyui::textDim("%s",label("Your question"));
        ImGui::InputTextMultiline("##question",assistant_prompt_.data(),assistant_prompt_.size(),{-1,cyui::dp(120)});
        {cyui::ScopedDisabled disabled(assistant_->busy()||!assistant_prompt_[0]||capture_);
            if(cyui::primaryButton(cyui::trLabel("Send through CyToolsCore").c_str())){
                try{assistant_->start(assistant_prompt_.data(),assistant_context_);}catch(const std::exception& error){assistant_->error=app_locale::message(error.what());}
            }
        }
        ImGui::SameLine();{cyui::ScopedDisabled disabled(!assistant_->busy());if(cyui::button(cyui::trLabel("Cancel request").c_str()))assistant_->cancel();}
        if(!assistant_->state.empty()){ImGui::SameLine();cyui::textDim("%s",label(assistant_->state.c_str()));}
        if(!assistant_->error.empty())cyui::callout(cyui::Tone::error,label(assistant_->error.c_str()));
        cyui::space(8);cyui::textDim("%s",label("Answer"));
        std::vector<char> answer(assistant_->answer.begin(),assistant_->answer.end());answer.push_back(0);
        ImGui::InputTextMultiline("##assistant-answer",answer.data(),answer.size(),{-1,std::max(cyui::dp(90),ImGui::GetContentRegionAvail().y-cyui::dp(34))},ImGuiInputTextFlags_ReadOnly);
        if(cyui::button(cyui::trLabel("Copy answer").c_str()))ImGui::SetClipboardText(assistant_->answer.c_str());
    }
    ImGui::End();cyui::renderNotifications();
}
