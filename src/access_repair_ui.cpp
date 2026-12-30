#include "app.hpp"
#include "localization.hpp"
#include <cyui/Core.h>
#include <chrono>
#include <system_error>

namespace {
using namespace cydsize;
std::string t(const char* key){return app_locale::message(key);}
void failure_message(DWORD code,const std::filesystem::path& path={}){
    if(!code)return;
    const auto& p=cyui::palette();
    if(!path.empty())ImGui::TextWrapped("%s",utf8(path).c_str());
    std::string message;
    if(code==ERROR_FILE_INVALID)message=t("The item or its permissions changed during review. Check it again.");
    else if(code==ERROR_INVALID_NAME)message=t("Select a local file or folder outside system directories. Drive roots are excluded.");
    else if(code==ERROR_ACCESS_DENIED||code==ERROR_PRIVILEGE_NOT_HELD)
        message=t("Windows refused the permission change. Check administrator rights and explicit deny rules.");
    else{
        wchar_t text[1024]{};
        if(FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM|FORMAT_MESSAGE_IGNORE_INSERTS,nullptr,code,0,text,1024,nullptr))
            message=utf8(std::filesystem::path(text));
        else message=t("Unable to check Windows permissions.");
    }
    cyui::textColoured(p.error,"%s %lu  ·  %s",t("Windows error").c_str(),code,message.c_str());
}
void report_problems(const access_repair::Report& r){
    if(r.skipped)ImGui::TextWrapped("%s  %zu    %s",t("Items skipped").c_str(),r.skipped,t("Links and files with multiple hard links are skipped.").c_str());
    if(r.failed){
        cyui::textColoured(cyui::palette().warning,"%s  %zu",t("Permission errors").c_str(),r.failed);
        failure_message(r.error,r.first_problem);
    }
}
}
void Application::review_access(const std::filesystem::path& path){
    if(access_||path.empty()||deletion_review_.valid()||!resolution_targets_.empty())return;
    access_=std::make_unique<AccessDialog>();
    access_->root=path;
    try{
        access_->scanning=std::async(std::launch::async,[path,state=access_.get()]{
            return access_repair::inspect(path,&state->stop);
        });
    }catch(const std::system_error& error){access_->failure=error.code().value();}
}
void Application::access_dialog(){
    using namespace std::chrono_literals;
    auto& d=*access_;
    try{
        if(d.scanning.valid()&&d.scanning.wait_for(0s)==std::future_status::ready)d.plan=d.scanning.get();
        if(d.applying.valid()&&d.applying.wait_for(0s)==std::future_status::ready)d.result=d.applying.get();
    }catch(const std::system_error& error){d.failure=error.code().value();}
    catch(const std::exception&){d.failure=ERROR_GEN_FAILURE;}
    const auto heading=t("Recover my access")+"###access_review";
    if(!d.opened){ImGui::OpenPopup(heading.c_str());d.opened=true;}
    const auto width=std::min(cyui::dp(630),ImGui::GetIO().DisplaySize.x-cyui::dp(28));
    ImGui::SetNextWindowSize({width,0});
    ImGui::SetNextWindowSizeConstraints({width,0},{width,ImGui::GetIO().DisplaySize.y-cyui::dp(32)});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{cyui::dp(18),cyui::dp(16)});
    bool close=false,confirm=false;
    if(ImGui::BeginPopupModal(heading.c_str(),nullptr,ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoSavedSettings)){
        ImGui::PushTextWrapPos(0);
        const auto& p=cyui::palette();
        cyui::textColoured(p.accent,"%s",utf8(d.root).c_str());
        ImGui::Spacing();
        if(d.scanning.valid())ImGui::TextUnformatted(t("Checking Windows permissions…").c_str());
        else if(d.applying.valid())ImGui::TextUnformatted(t("Applying Windows permissions…").c_str());
        else if(d.failure)failure_message(d.failure);
        else if(d.plan){
            const auto& plan=*d.plan;
            ImGui::Text("%s  %s",t("Windows account").c_str(),utf8(std::filesystem::path(plan.account)).c_str());
            ImGui::Text("%s  %zu     %s  %zu",t("Items checked").c_str(),plan.report.visited,t("Missing Modify").c_str(),plan.items.size());
            ImGui::Separator();ImGui::Spacing();
            report_problems(plan.report);
            if(d.result){
                cyui::textColoured(p.success,"%s  %zu",t("Access restored").c_str(),d.result->changed);
                report_problems(*d.result);
                if(d.result->changed)ImGui::TextUnformatted(t("Refresh the scan with F5 or retry the failed action.").c_str());
            }else if(!plan.items.empty()){
                if(ImGui::BeginChild("access_items",{0,cyui::dp(146)},ImGuiChildFlags_Borders)){
                    ImGuiListClipper clip;clip.Begin(static_cast<int>(plan.items.size()));
                    while(clip.Step())for(int i=clip.DisplayStart;i<clip.DisplayEnd;++i){
                        const auto path=utf8(plan.items[i].path);
                        ImGui::TextUnformatted(path.c_str());
                        cyui::tooltip(path.c_str());
                    }
                }
                ImGui::EndChild();
                ImGui::TextUnformatted(t("Existing permissions and ownership are preserved. Modify allows reading, writing and deleting only the listed items.").c_str());
            }else if(!plan.report.failed&&!plan.report.skipped){
                cyui::textColoured(p.success,"%s",t("The account already has Modify on all checked items.").c_str());
            }
            ImGui::Spacing();cyui::textDim("%s",t("This action does not delete anything or restart failed tasks.").c_str());
        }
        ImGui::PopTextWrapPos();ImGui::Spacing();
        if(!d.applying.valid()){
            const bool can_grant=!d.failure&&!d.result&&d.plan&&!d.plan->items.empty();
            if(cyui::button(t(d.scanning.valid()?"Cancel check":can_grant?"Cancel":"Close").c_str())||
               ImGui::IsKeyPressed(ImGuiKey_Escape,false))close=true;
            ImGui::SetItemDefaultFocus();
#ifdef CYDSIZE_UI_PREVIEW
            preview_target("access-close");
#endif
            if(can_grant){
                ImGui::SameLine();
                cyui::ScopedDisabled disabled(capture_);
                confirm=cyui::iconTextButton(cyui::icon::lock,t("Grant Modify").c_str(),cyui::Variant::primary);
            }
            if(close)ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }else if(!d.applying.valid())close=true;
    ImGui::PopStyleVar();
    if(close){d.stop=true;access_.reset();return;}
    if(confirm&&!capture_&&d.plan&&!d.result&&!d.applying.valid()){
        try{
            d.applying=std::async(std::launch::async,[plan=&*d.plan]{return access_repair::grant(*plan);});
        }catch(const std::system_error& error){d.failure=error.code().value();}
    }
}
