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
    if(!assistant_context_.is_object())throw std::runtime_error("Cannot read assistant context");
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
        const auto discovered = selected->value("models", nlohmann::json::array());
        const auto& current = assistant_->chat_state();
        const auto& models = current.provider_id == assistant_->provider && !current.models.empty()
            ? current.models : discovered;
        ImGui::AlignTextToFramePadding();
        cyui::textDim("%s", label("Model ID"));
        ImGui::SameLine();
        ImGui::SetNextItemWidth(cyui::dp(245));
        if (ImGui::InputTextWithHint("##assistant-model", label("Provider default"), assistant_->model.data(),
                assistant_->model.size(), ImGuiInputTextFlags_EnterReturnsTrue)) persist();
        if (!models.empty()) {
            ImGui::SameLine();
            ImGui::SetNextItemWidth(cyui::dp(180));
            if (ImGui::BeginCombo("##model-catalogue", label("Available models"))) {
                if (ImGui::Selectable(label("Provider default"), !assistant_->model[0])) {
                    assistant_->model[0] = 0;
                    persist();
                }
                for (const auto& model : models) {
                    const auto id = model.value("id", std::string{});
                    if (!id.empty() && ImGui::Selectable(id.c_str(), id == assistant_->model.data())) {
                        strncpy_s(assistant_->model.data(), assistant_->model.size(), id.c_str(), _TRUNCATE);
                        persist();
                    }
                }
                ImGui::EndCombo();
            }
        }
    }
}
void Application::assistant_settings(){
    assistant_->poll();
    if(!assistant_->detection_started&&!capture_){
        try{assistant_->discover();}catch(const std::exception& error){assistant_->detection_started=true;assistant_->error=error.what();}
    }
    cyui::heading(label("AI providers"),2);
    ImGui::PushTextWrapPos(0);cyui::textDim("%s",label("CyMCPSDK detects installed clients and configured providers. Connection validates access."));ImGui::PopTextWrapPos();
    {cyui::ScopedDisabled disabled(assistant_->busy()||capture_);
        if(cyui::button(cyui::trLabel("Detect again").c_str())){try{assistant_->discover();}catch(const std::exception& error){assistant_->error=error.what();}}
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
            if(cyui::button(cyui::trLabel("Save API key").c_str())){try{assistant_->save_key();assistant_->discover();}catch(const std::exception& error){assistant_->error=error.what();}}
        }else if(item->value("kind",std::string())=="session"){
            cyui::textDim("%s",label("Uses the account already signed in to the installed client. No API key or server URL is required."));
        }
        const auto url=item->value("documentation",std::string());
        if(url.rfind("https://",0)==0&&cyui::button(cyui::trLabel("Provider help").c_str()))ShellExecuteW(window_,L"open",cydsize::from_utf8(url).c_str(),nullptr,nullptr,SW_SHOWNORMAL);
    }
    if(!assistant_->error.empty())cyui::callout(cyui::Tone::error,label(assistant_->error.c_str()));
}

#ifdef CYDSIZE_UI_PREVIEW
void Application::preview_run_assistant(const std::string& prompt) {
    if (prompt.empty()) {
        assistant_->discover();
        return;
    }
    ensure_desktop();
    const auto fixture = nlohmann::json::parse(prompt);
    preview_cancel_question_ = fixture.value("cancel", false);
    preview_question_ = nlohmann::json{{"path", fixture.at("path")}}.dump();
    assistant_->preview_fixture(preview_data_, fixture.value("ollamaEndpoint", ""));
    assistant_->approved_root = cydsize::from_utf8(fixture.at("path"));
    assistant_->open(assistant_context_, false);
}
#endif

void Application::assistant_content() {
    if (!assistant_window_ && !desktop_) {
        try { ensure_desktop(); }
        catch (const std::exception& error) { cyui::callout(cyui::Tone::error, error.what()); return; }
    }
    if (!assistant_->detection_started && !capture_) assistant_->discover();
#ifdef CYDSIZE_UI_PREVIEW
    if (!preview_question_.empty() && assistant_->connected() && !assistant_->busy()) {
        assistant_->send(std::move(preview_question_));
        preview_question_.clear();
    }
    if (assistant_->busy() && assistant_->answer == "Scanning fixture...") {
        ++preview_streamed_frames_;
        if (preview_cancel_question_) {
            assistant_->cancel();
            preview_cancel_question_ = false;
        }
    }
#endif
    cyui::heading(label("Ask AI"), 1);
    ImGui::SameLine();
    if (cyui::button(cyui::trLabel("AI providers").c_str())) assistant_config_ = !assistant_config_;
    const auto item = assistant_context_.value("item", nlohmann::json::object());
    const auto path = item.value("path", std::string{});
    if (!path.empty()) ImGui::TextWrapped("%s", path.c_str());
    if (assistant_config_) {
        assistant_settings();
        return;
    }
    {
        cyui::ScopedDisabled disabled(assistant_->busy() || capture_);
        assistant_selector();
        if (cyui::button(cyui::trLabel(assistant_window_ ? "Choose a folder for assistant scans" : "Choose a folder for separate scan jobs").c_str())) {
            auto directory = platform::choose_folder(window_);
            if (!directory.empty()) assistant_->approve_folder(std::move(directory));
        }
        if (!assistant_->approved_root.empty()) {
            ImGui::SameLine();
            if (cyui::button(cyui::trLabel("Clear scan permission").c_str())) assistant_->approve_folder({});
        }
        const auto root = cydsize::utf8(assistant_->approved_root);
        if (!root.empty()) ImGui::TextWrapped("%s", root.c_str());
        else if (assistant_window_) ImGui::TextWrapped("%s", label("Assistant scans require a folder selected here."));
        else cyui::textDim("%s", label("The assistant can control this window."));
        ImGui::SetNextItemWidth(cyui::dp(110));
        if (ImGui::InputInt(cyui::trLabel("API context limit (KiB, 0 = full)").c_str(),
                          &assistant_->context_kib, 64, 256))
            assistant_->context_kib = std::clamp(assistant_->context_kib, 0, 8192);
        cyui::ScopedDisabled unavailable(!assistant_->configured());
        if (cyui::primaryButton(cyui::trLabel("Connect / New chat").c_str())) {
            try { assistant_->open(assistant_context_, false); }
            catch (const std::exception& err) { assistant_->error = cymcp::redact_error_message(err.what()); }
        }
        ImGui::SameLine();
        if (cyui::button(cyui::trLabel("Restore conversation").c_str())) {
            try { assistant_->open(assistant_context_, true); }
            catch (const std::exception& err) { assistant_->error = cymcp::redact_error_message(err.what()); }
        }
    }
    if (!assistant_context_.empty() && ImGui::CollapsingHeader(label("Shared context")))
        ImGui::TextWrapped("%s", assistant_context_.dump(2).c_str());
    if (!assistant_context_.empty())
        cyui::textDim("%s", label("Connecting shares the displayed context with the selected provider."));
    if (!assistant_->connected() && !assistant_->error.empty())
        cyui::callout(cyui::Tone::error, assistant_->error.c_str());
    assistant_->draw_chat();
}

void Application::assistant_window() {
    auto* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::Begin("CyDSize###assistant", nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
    assistant_content();
    ImGui::End();
    cyui::renderNotifications();
}
