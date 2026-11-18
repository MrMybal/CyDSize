#include "app.hpp"
#include "ui_helpers.hpp"
#include "platform.hpp"
#include "localization.hpp"
#include <cyui/Core.h>
#include <algorithm>
#include <ctime>
#include <iterator>
#include <unordered_set>
#ifdef CYDSIZE_UI_PREVIEW
#define TASK_TARGET(key) preview_target(key)
#else
#define TASK_TARGET(key) ((void)0)
#endif

namespace {
using namespace cydsize;
const char* t(const char* key){thread_local std::array<std::string,64> values;thread_local unsigned index=0;auto&v=values[index++%values.size()];v=app_locale::message(key);return v.c_str();}
std::string lower(std::string value){for(auto&c:value)if(c>='A'&&c<='Z')c+='a'-'A';return value;}
std::string date(std::int64_t milliseconds){
    if(!milliseconds)return "-";const auto time=static_cast<time_t>(milliseconds/1000);tm local{};localtime_s(&local,&time);char buffer[64];strftime(buffer,sizeof(buffer),"%Y-%m-%d %H:%M:%S",&local);return buffer;
}
const char* label(const TrashEntry&e){
    if(e.state==TrashState::queued)return e.action==TrashAction::recycle?"Pending recycling":"Restore queued";
    if(e.state==TrashState::running)return e.cancel_requested?"Cancelling":"Recycling / restoring";
    switch(e.state){case TrashState::trashed:return "In Recycle Bin";case TrashState::restored:return "Restored";case TrashState::cancelled:return "Cancelled";
    case TrashState::unavailable:return "Unavailable";case TrashState::interrupted:return "Interrupted";default:return "Failed";}
}
cyui::Tone tone(const TrashEntry&e){
    if(e.state==TrashState::running)return cyui::Tone::accent;
    if(e.state==TrashState::failed)return cyui::Tone::error;
    if(e.state==TrashState::restored||e.state==TrashState::trashed)return cyui::Tone::success;
    return cyui::Tone::warning;
}
const char* explanation(const TrashEntry& e){
    if(e.error.find("changed since the scan")!=std::string::npos)return "This attempt was blocked because the item changed after the scan. Retry recycling to process the item currently at this path.";
    if(e.error.find("Restore conflict:")==0)return "The original location already contains an item. Move or rename it, then retry restoration.";
    if(e.state==TrashState::unavailable)return "Windows can no longer find this item in the Recycle Bin. It cannot be restored here.";
    if(!e.error.empty())return e.action==TrashAction::restore?"Restoration failed. The item has not been restored; inspect the technical details below.":"Recycling failed. Inspect the technical details below before retrying.";
    if(e.state==TrashState::trashed)return "This item is in the Recycle Bin. Choose Restore to return it to its original location.";
    if(e.state==TrashState::restored)return "Restoration completed. The restored location is shown below.";
    if(e.state==TrashState::cancelled)return e.in_bin?"Restoration was cancelled. The item remains in the Recycle Bin.":"Recycling was cancelled before completion. Check the original location.";
    if(e.state==TrashState::queued)return "This task is waiting in the queue. You can cancel it before processing.";
    return "Windows is processing this item in the background.";
}
void translations(){
    cyui::registerTranslations("fr",{
        {"Tasks & Recycle Bin","Tâches et corbeille"},{"Task","Tâche"},{"selected","sélectionné(s)"},
        {"Ctrl+click: add/remove. Shift+click: range. Delete: recycle.","Ctrl+clic : ajouter/retirer. Maj+clic : plage. Suppr : corbeille."},
        {"Move selection to Recycle Bin","Mettre la sélection à la corbeille"},{"Cancel pending tasks","Annuler les tâches en attente"},
        {"Clear selection","Désélectionner"},{"Queued for recycling","Mise à la corbeille programmée"},{"Actions","Actions"},
        {"Pending recycling","En attente de suppression"},{"Restore queued","Restauration en attente"},{"Cancelling","Annulation en cours"},
        {"Recycling / restoring","Traitement en cours"},{"In Recycle Bin","Dans la corbeille"},{"Restored","Restauré"},
        {"Unavailable","Indisponible"},{"Interrupted","Interrompu"},{"Restore selected items","Restaurer la sélection"},
        {"Pause queue","Suspendre la file"},{"Resume queue","Reprendre la file"},{"Pending tasks","Tâches en attente"},
        {"Recycle Bin history","Historique de la corbeille"},{"Search tasks...","Rechercher une tâche…"},
        {"Queued / running","En attente / en cours"},{"Available in history","Dans l’historique"},{"State","État"},
        {"Original path","Chemin d’origine"},{"Date","Date"},{"Details","Détails"},{"No pending tasks","Aucune tâche en attente"},
        {"Item / original path","Élément / chemin d’origine"},
        {"Recycle selected files from the explorer. You have 10 seconds to cancel before processing.","Sélectionnez des éléments dans l’explorateur. Vous disposez de 10 secondes pour annuler avant leur traitement."},
        {"No history yet","L’historique est vide"},{"Items recycled by CyDSize remain listed here, including after restoration.","Les éléments mis à la corbeille par CyDSize restent listés ici, même après leur restauration."},
        {"Queue paused","File suspendue"},{"Processing continues in the background. Closing the app preserves pending tasks; they reopen paused.","Les opérations se déroulent en arrière-plan. À la fermeture, les tâches en attente sont conservées et rouvertes en pause."},
        {"Recycle Bin history is loading","Chargement de l’historique de la corbeille"},{"Reading your local history in the background.","Lecture de votre historique local en arrière-plan."},
        {"Files changed. Press F5 to refresh the scan sizes.","Les fichiers ont changé. Appuyez sur F5 pour actualiser les tailles de l’analyse."},
        {"Restore","Restaurer"},{"Cancel task","Annuler la tâche"},{"Restoration requires the item to still exist in the Windows Recycle Bin.","La restauration nécessite que l’élément soit encore présent dans la corbeille Windows."},
        {"No recyclable selected items","Aucun élément sélectionné ne peut être mis à la corbeille"},
        {"An overlapping item already has a pending task","Un élément parent ou enfant a déjà une tâche en attente"},
        {"The application history directory and its parents cannot be recycled","Le dossier de l’historique et ses parents ne peuvent pas être mis à la corbeille"},
        {"Only local fixed drives are supported for recoverable recycling","La mise à la corbeille récupérable est prise en charge sur les disques locaux fixes"},
        {"The item changed since the scan; rescan before recycling it","L’élément a changé depuis l’analyse ; relancez-la avant de le mettre à la corbeille"},
        {"The queued file was replaced; rescan before recycling it","Le fichier en attente a été remplacé ; relancez l’analyse avant de le mettre à la corbeille"},
        {"Restore conflict: the original path already exists. Move or rename that item first.","Conflit de restauration : le chemin d’origine existe déjà. Déplacez ou renommez d’abord cet élément."},
        {"The recycled item identity changed or is unavailable","L’identité de l’élément recyclé a changé ou n’est plus disponible"},
        {"Application stopped during this operation. Check the Windows Recycle Bin before retrying.","L’application s’est arrêtée pendant cette opération. Vérifiez la corbeille Windows avant de réessayer."},
        {"Recycle Bin history is already owned by another application instance, or cannot be opened","L’historique est utilisé par une autre instance ou ne peut pas être ouvert"},
        {"History write failed; further Recycle Bin operations have stopped","Échec d’écriture de l’historique ; les opérations de corbeille sont arrêtées"},
        {"Empty path","Chemin vide"},
        {"A local file or folder is required; volume roots, UNC and device paths cannot be recycled","Un fichier ou dossier local est requis ; les racines de volumes, chemins UNC et chemins de périphériques ne peuvent pas être mis à la corbeille"},
        {"Cannot access","Accès impossible à"},
        {"Reparse points and paths through junctions cannot be recycled/restored","Les points de réanalyse et les chemins passant par une jonction ne peuvent pas être mis à la corbeille ou restaurés"},
        {"Reparse point refused","Point de réanalyse refusé"},
        {"Unsupported Recycle Bin history version","Version de l’historique de corbeille non prise en charge"},
        {"Invalid task state in Recycle Bin history","État de tâche invalide dans l’historique de corbeille"},
        {"Invalid recycled item identity","Identité de l’élément recyclé invalide"},
        {"Cannot write Recycle Bin history","Impossible d’écrire l’historique de corbeille"},
        {"Cannot recover interrupted history append","Impossible de récupérer l’écriture interrompue de l’historique"},
        {"Cannot seek history","Impossible de se positionner dans l’historique"},
        {"Cannot check the original destination","Impossible de vérifier la destination d’origine"},
        {"The recycled item identity changed","L’identité de l’élément recyclé a changé"},
        {"Windows operation failed","Échec de l’opération Windows"},
        {"Windows cancelled the operation; no permanent-delete fallback was allowed","Windows a annulé l’opération ; la suppression définitive n’a pas été autorisée"},
        {"Recycle Bin worker failed","Échec du traitement de la corbeille"},
        {"Cannot record recycled item","Impossible d’enregistrer l’élément recyclé"},
        {"Recycled item is unavailable","L’élément recyclé est indisponible"},
        {"Cannot create task ID","Impossible de créer l’identifiant de tâche"},
        {"Cannot initialize Windows Recycle Bin worker","Impossible d’initialiser le traitement de la corbeille Windows"},
        {"Cannot create Shell operation","Impossible de créer l’opération Windows"},
        {"Cannot configure recycling","Impossible de configurer la mise à la corbeille"},
        {"Cannot find source","Impossible de trouver l’élément source"},
        {"Cannot queue recycling","Impossible de programmer la mise à la corbeille"},
        {"Cannot find restore destination","Impossible de trouver la destination de restauration"},
        {"Cannot configure restoration","Impossible de configurer la restauration"},
        {"Cannot queue restoration","Impossible de programmer la restauration"},
        {"This file changed after the scan. Run a new scan, select it again and retry.","Ce fichier a changé depuis l’analyse. Relancez l’analyse, sélectionnez-le à nouveau puis réessayez."},
        {"This attempt was blocked because the item changed after the scan. Retry recycling to process the item currently at this path.","Cette tentative a été bloquée car l’élément avait changé depuis l’analyse. Réessayez la mise à la corbeille pour traiter l’élément actuellement présent à ce chemin."},
        {"Retry recycling","Réessayer la mise à la corbeille"},
        {"The original location already contains an item. Move or rename it, then retry restoration.","Un élément existe déjà à l’emplacement d’origine. Déplacez-le ou renommez-le, puis relancez la restauration."},
        {"Windows can no longer find this item in the Recycle Bin. It cannot be restored here.","Windows ne retrouve plus cet élément dans la corbeille. Il ne peut plus être restauré ici."},
        {"Restoration failed. The item has not been restored; inspect the technical details below.","La restauration a échoué. L’élément n’a pas été restauré ; consultez les détails techniques ci-dessous."},
        {"Recycling failed. Inspect the technical details below before retrying.","La mise à la corbeille a échoué. Consultez les détails techniques ci-dessous avant de réessayer."},
        {"This item is in the Recycle Bin. Choose Restore to return it to its original location.","Cet élément est dans la corbeille. Choisissez Restaurer pour le remettre à son emplacement d’origine."},
        {"Restoration completed. The restored location is shown below.","La restauration est terminée. L’emplacement restauré figure ci-dessous."},
        {"Restoration was cancelled. The item remains in the Recycle Bin.","La restauration a été annulée. L’élément reste dans la corbeille."},
        {"Recycling was cancelled before completion. Check the original location.","La mise à la corbeille a été annulée avant la fin. Vérifiez l’emplacement d’origine."},
        {"This task is waiting in the queue. You can cancel it before processing.","Cette tâche attend dans la file. Vous pouvez l’annuler avant son traitement."},
        {"Windows is processing this item in the background.","Windows traite cet élément en arrière-plan."},
        {"Restoration queued","Restauration programmée"},
        {"Restoration queued. The queue is paused; choose Resume queue.","Restauration programmée. La file est suspendue ; cliquez sur Reprendre la file."},
        {"No selected item can be restored. Select an item that is still in the Recycle Bin.","Aucun élément sélectionné ne peut être restauré. Sélectionnez un élément encore dans la corbeille."},
        {"Cancellation requested","Annulation demandée"},{"No selected task can be cancelled. Completed recycling requires Restore.","Aucune tâche sélectionnée ne peut être annulée. Pour un élément déjà mis à la corbeille, utilisez Restaurer."},
        {"Queue resumed","File reprise"},{"Queue paused. Waiting tasks will not start.","File suspendue. Les tâches en attente ne démarreront pas."},
        {"Cancel all pending tasks","Annuler toutes les tâches en attente"},{"Restorable selection","Éléments sélectionnés restaurables"},
        {"Technical details","Détails techniques"},{"Task details","Détails de la tâche"},
        {"Restoration completed","Restauration terminée"},{"Recycling completed","Mise à la corbeille terminée"},{"Task failed. Select its row for details.","Échec de la tâche. Sélectionnez sa ligne pour voir les détails."}
    });
}
}
void Application::refresh_tasks(){
    static const bool registered=[] {translations();return true;}();(void)registered;
    if(!trash_||trash_->revision()==trash_revision_)return;
    auto next=trash_->snapshot();
    std::unordered_set<std::string> previous_pending;for(const auto& e:trash_view_.entries)if(trash_pending(e))previous_pending.insert(e.id);
    for(const auto& e:next.entries)if(previous_pending.count(e.id)&&!trash_pending(e)){
        if(e.state==TrashState::restored)task_feedback("Restoration completed");
        else if(e.state==TrashState::trashed)task_feedback("Recycling completed");
        else if(e.state==TrashState::failed||e.state==TrashState::unavailable)task_feedback("Task failed. Select its row for details.");
    }
    trash_view_=std::move(next);trash_revision_=trash_view_.revision;tasks_by_path_.clear();node_tasks_.clear();
    for(std::size_t i=0;i<trash_view_.entries.size();++i){const auto&e=trash_view_.entries[i];const auto key=trash_path_key(from_utf8(e.original_path));
        if(trash_pending(e)||(e.in_bin&&e.recycled_at>=scan_started_at_))tasks_by_path_[key]=i;
        if(scan_started_at_&&trash_path_within(key,scan_root_key_)&&(e.recycled_at>=scan_started_at_||e.restored_at>=scan_started_at_))scan_dirty_=true;
    }
}
const TrashEntry* Application::task_for_node(const ScanResult&r,NodeId id){
    if(id>=r.nodes.size())return nullptr;
    std::vector<NodeId> chain;std::size_t result=SIZE_MAX;
    for(auto node=id;node!=no_node;node=r.nodes[node].parent){
        if(auto found=node_tasks_.find(node);found!=node_tasks_.end()){result=found->second;break;}
        chain.push_back(node);
        if(auto found=tasks_by_path_.find(trash_path_key(r.path(node)));found!=tasks_by_path_.end()){result=found->second;break;}
    }
    for(auto node:chain)node_tasks_[node]=result;
    return result==SIZE_MAX?nullptr:&trash_view_.entries[result];
}
void Application::task_badge(const TrashEntry*task){if(!task)return;app_ui::badge(t(label(*task)),tone(*task));if(!task->error.empty())cyui::tooltip(t(task->error.c_str()));}
void Application::select_node(NodeId id,bool context){
    selected_=id;
    if(context){if(!selected_nodes_.count(id)){selected_nodes_={id};selection_anchor_=id;}return;}
    const auto&io=ImGui::GetIO();
    if(io.KeyShift&&selection_anchor_!=no_node){
        std::vector<NodeId> order;
        if(page_==1)order=largest_order_;else for(const auto&row:flat_rows_)order.push_back(row.first);
        auto first=std::find(order.begin(),order.end(),selection_anchor_),last=std::find(order.begin(),order.end(),id);
        if(first!=order.end()&&last!=order.end()){if(!io.KeyCtrl)selected_nodes_.clear();if(first>last)std::swap(first,last);for(auto it=first;it<=last;++it)selected_nodes_.insert(*it);return;}
    }
    if(io.KeyCtrl){if(selected_nodes_.count(id))selected_nodes_.erase(id);else selected_nodes_.insert(id);}
    else selected_nodes_={id};selection_anchor_=id;
}
bool Application::selection_visible(const ScanResult& r,NodeId id) const {
    if(id>=r.nodes.size())return false;
    if(page_==1)return std::find(r.top_files.begin(),r.top_files.end(),id)!=r.top_files.end();
    if(page_!=0||filter_build_)return false;
    if(!matching_.empty()&&(id>=matching_.size()||!matching_[id]))return false;
    if(show_only_folders_&&!r.nodes[id].directory){
        return show_map_&&map_scope_==navigation_.current&&std::find(map_ids_.begin(),map_ids_.end(),id)!=map_ids_.end();
    }
    if(folder_view_)return r.nodes[id].parent==navigation_.current;
    const bool filtering=search_[0]||!type_filters_.empty();
    for(auto node=id;node!=navigation_.current;){
        node=r.nodes[node].parent;
        if(node==no_node)return false;
        if(node!=navigation_.current&&!filtering&&!expanded_.count(node))return false;
    }
    return true;
}
void Application::recycle_selection(const ScanResult&r){
    std::unordered_set<NodeId> eligible;
    const bool root_allowed=r.root!=r.root.root_path();
    const explorer_model::Filter filter{page_==0?explorer_model::lowercase(search_.data()):std::string(),page_==0?type_filters_:std::unordered_set<std::string>()};
    for(auto id:selected_nodes_){
        if(!selection_visible(r,id)||(!id&&!root_allowed)||r.nodes[id].reparse)continue;
        if(filter.active()&&r.nodes[id].directory)continue;
        if(filter.active()&&!filter.matches(r.nodes[id]))continue;
        const auto* task=task_for_node(r,id);if(task&&(trash_pending(*task)||task->in_bin))continue;
        eligible.insert(id);
    }
    if(eligible.empty()){cyui::notify(t(filter.active()?"Select files to recycle while a filter is active.":"No recyclable selected items"),cyui::Tone::info);return;}
    std::vector<TrashRequest> requests;
    for(auto id:eligible){
        bool covered=false;
        for(auto parent=r.nodes[id].parent;parent!=no_node;parent=r.nodes[parent].parent)
            if(eligible.count(parent)){covered=true;break;}
        if(!covered){const auto& node=r.nodes[id];requests.push_back({r.path(id),node.bytes,node.modified,node.directory?0:node.modified_filetime});}
    }
    pending_recycles_.insert(pending_recycles_.end(),std::make_move_iterator(requests.begin()),std::make_move_iterator(requests.end()));
}
void Application::cancel_selection(const ScanResult&r){
    std::unordered_set<std::string> ids;
    for(auto id:selected_nodes_)if(selection_visible(r,id))if(const auto*task=task_for_node(r,id);task&&trash_pending(*task))ids.insert(task->id);
    pending_cancels_.insert(pending_cancels_.end(),ids.begin(),ids.end());
}
void Application::selection_bar(const ScanResult&r){
    if(!ImGui::GetIO().WantTextInput){
        if(ImGui::GetIO().KeyCtrl&&ImGui::IsKeyPressed(ImGuiKey_A)){
            selected_nodes_.clear();if(page_==1)for(auto id:largest_order_)selected_nodes_.insert(id);
            else for(const auto&row:flat_rows_)if(row.first&&((type_filters_.empty()&&!search_[0])||!r.nodes[row.first].directory))selected_nodes_.insert(row.first);
        }
        if(ImGui::IsKeyPressed(ImGuiKey_Delete)&&trash_view_.ready&&trash_view_.storage_error.empty())recycle_selection(r);
    }
    if(cyui::ghostButton(cyui::trLabel("Actions").c_str()))ImGui::OpenPopup("selection_actions");
    if(ImGui::BeginPopup("selection_actions")){
        if(ImGui::MenuItem(t("Move selection to Recycle Bin"),t("Delete"),false,!selected_nodes_.empty()&&trash_view_.ready&&trash_view_.storage_error.empty()))recycle_selection(r);
        if(ImGui::MenuItem(t("Cancel pending tasks"),nullptr,false,!selected_nodes_.empty()))cancel_selection(r);
        ImGui::Separator();
        if(ImGui::MenuItem(t("Clear selection"),nullptr,false,!selected_nodes_.empty()))selected_nodes_.clear();
        ImGui::EndPopup();
    }
    ImGui::SameLine();cyui::textDim("%zu %s",selected_nodes_.size(),t("selected"));
    cyui::tooltip(t("Ctrl+click: add/remove. Shift+click: range. Delete: recycle."));
}
void Application::item_actions(const ScanResult&r,NodeId id){
    if(ImGui::MenuItem(t("Ask AI")))ask_ai(r,id);
    if(ImGui::MenuItem(t("Copy path")))ImGui::SetClipboardText(utf8(r.path(id)).c_str());
    if(ImGui::MenuItem(t("Show in Explorer")))platform::reveal(r.path(id));
    if(ImGui::MenuItem(t("Windows properties"),"Alt+Enter"))pending_properties_=r.path(id);
    if(r.nodes[id].directory&&!r.nodes[id].reparse&&ImGui::MenuItem(t("Explore this folder")))pending_folder_=id;
    ImGui::Separator();
    if(ImGui::MenuItem(t("Move selection to Recycle Bin"),t("Delete"),false,trash_view_.ready&&trash_view_.storage_error.empty()))recycle_selection(r);
    std::unordered_set<std::string> cancellable,restorable;
    for(auto selected:selected_nodes_)if(selection_visible(r,selected))if(const auto*task=task_for_node(r,selected)){
        if(trash_pending(*task))cancellable.insert(task->id);else if(task->in_bin)restorable.insert(task->id);
    }
    if(ImGui::MenuItem(t("Cancel pending tasks"),nullptr,false,!cancellable.empty()))pending_cancels_.insert(pending_cancels_.end(),cancellable.begin(),cancellable.end());
    if(!restorable.empty()&&ImGui::MenuItem(t("Restore selected items")))restore_tasks(std::vector<std::string>(restorable.begin(),restorable.end()));
}
void Application::task_feedback(const char* message,std::size_t count){
    task_message_=message;task_message_count_=count;
    auto rendered=app_locale::message(task_message_);if(count)rendered+=" ("+std::to_string(count)+")";
    cyui::notify(rendered.c_str(),cyui::Tone::info);
}
void Application::restore_tasks(const std::vector<std::string>& ids){
    const auto count=trash_->restore_many(ids);
    task_feedback(count?(trash_->snapshot().paused?"Restoration queued. The queue is paused; choose Resume queue.":"Restoration queued"):
        "No selected item can be restored. Select an item that is still in the Recycle Bin.",count);
}
void Application::cancel_tasks(const std::vector<std::string>& ids){
    std::size_t count=0;for(const auto& id:ids)if(trash_->cancel(id))++count;
    task_feedback(count?"Cancellation requested":"No selected task can be cancelled. Completed recycling requires Restore.",count);
}
void Application::retry_recycling(const TrashEntry& entry){
    try{const auto ids=trash_->enqueue({{from_utf8(entry.original_path),entry.bytes,0}});task_feedback("Queued for recycling",ids.size());}
    catch(const std::exception& error){task_feedback(error.what());}
}
void Application::tasks(){
    if(!trash_view_.ready){cyui::emptyState(t("Recycle Bin history is loading"),t("Reading your local history in the background."));return;}
    if(!trash_view_.storage_error.empty())cyui::callout(cyui::Tone::error,t(trash_view_.storage_error.c_str()));
    const auto pending=std::count_if(trash_view_.entries.begin(),trash_view_.entries.end(),[](const auto&e){return trash_pending(e);});
    const auto in_bin=std::count_if(trash_view_.entries.begin(),trash_view_.entries.end(),[](const auto&e){return e.in_bin;});
    cyui::textDim("%s: %lld    |    %s: %lld    |    %s: %zu",t("Queued / running"),static_cast<long long>(pending),t("In Recycle Bin"),static_cast<long long>(in_bin),t("Available in history"),trash_view_.entries.size());
    {cyui::ScopedDisabled disabled(!trash_view_.storage_error.empty());
        if(cyui::button(cyui::trLabel(trash_view_.paused?"Resume queue":"Pause queue").c_str())){trash_->pause(!trash_view_.paused);task_feedback(trash_view_.paused?"Queue resumed":"Queue paused. Waiting tasks will not start.");}
        TASK_TARGET("queue-toggle");
        ImGui::SameLine();if(cyui::ghostButton(cyui::trLabel("Cancel all pending tasks").c_str())){std::vector<std::string> ids;for(const auto&e:trash_view_.entries)if(e.state==TrashState::queued)ids.push_back(e.id);cancel_tasks(ids);}
        ImGui::SameLine();if(cyui::button(cyui::trLabel("Restore selected items").c_str()))restore_tasks(std::vector<std::string>(selected_tasks_.begin(),selected_tasks_.end()));
        TASK_TARGET("restore-selection");
    }
    const auto restorable=std::count_if(trash_view_.entries.begin(),trash_view_.entries.end(),[&](const auto& e){return selected_tasks_.count(e.id)&&e.in_bin&&!trash_pending(e)&&!e.recycled_pidl.empty();});
    cyui::textDim("%s: %zu   |   %s: %lld",t("selected"),selected_tasks_.size(),t("Restorable selection"),static_cast<long long>(restorable));
    if(!task_message_.empty()){auto rendered=app_locale::message(task_message_);if(task_message_count_)rendered+=" ("+std::to_string(task_message_count_)+")";cyui::callout(cyui::Tone::info,rendered.c_str());}
    if(trash_view_.paused)app_ui::badge(t("Queue paused"),cyui::Tone::warning);
    ImGui::PushTextWrapPos(0);cyui::textFaint("%s",t("Processing continues in the background. Closing the app preserves pending tasks; they reopen paused."));ImGui::PopTextWrapPos();
    cyui::searchField("##task_search",task_search_.data(),static_cast<int>(task_search_.size()),t("Search tasks..."),-1);
    if(ImGui::BeginTabBar("task_tabs")){
        for(int tab=0;tab<2;++tab){const bool active=ImGui::BeginTabItem(cyui::trLabel(tab?"Recycle Bin history":"Pending tasks").c_str(),nullptr,
            !tasks_opened_&&tab==(!pending&&!trash_view_.entries.empty()?1:0)?ImGuiTabItemFlags_SetSelected:ImGuiTabItemFlags_None);
            TASK_TARGET(tab?"history-tab":"pending-tab");if(active){
            std::vector<std::size_t> rows;const auto needle=lower(task_search_.data());
            for(std::size_t i=0;i<trash_view_.entries.size();++i){const auto&e=trash_view_.entries[i];
                if((tab?!trash_pending(e):trash_pending(e))&&(needle.empty()||lower(e.original_path).find(needle)!=std::string::npos))rows.push_back(i);
            }
            if(tab)std::reverse(rows.begin(),rows.end());
            else std::sort(rows.begin(),rows.end(),[&](auto a,auto b){return trash_view_.entries[a].queued_order<trash_view_.entries[b].queued_order;});
            if(rows.empty())cyui::emptyState(t(tab?"No history yet":"No pending tasks"),t(tab?"Items recycled by CyDSize remain listed here, including after restoration.":"Recycle selected files from the explorer. You have 10 seconds to cancel before processing."),tab?cyui::icon::trash:cyui::icon::check);
            else if(ImGui::BeginTable("task_list",5,ImGuiTableFlags_RowBg|ImGuiTableFlags_BordersInnerH|ImGuiTableFlags_Resizable|ImGuiTableFlags_ScrollY,{0,std::max(cyui::dp(120),ImGui::GetContentRegionAvail().y-(selected_tasks_.size()==1?cyui::dp(190):0))})){
                ImGui::TableSetupColumn("##checkbox",ImGuiTableColumnFlags_WidthFixed,cyui::dp(30));
                ImGui::TableSetupColumn(t("Item / original path"),ImGuiTableColumnFlags_WidthStretch,3);
                ImGui::TableSetupColumn(t("State"),ImGuiTableColumnFlags_WidthStretch,1.5f);
                ImGui::TableSetupColumn(t("Date"),ImGuiTableColumnFlags_WidthStretch,1.4f);
                ImGui::TableSetupColumn(t("Details"),ImGuiTableColumnFlags_WidthStretch,2);
                ImGui::TableSetupScrollFreeze(0,1);ImGui::TableHeadersRow();
                ImGuiListClipper clip;clip.Begin(static_cast<int>(rows.size()));
                while(clip.Step())for(int i=clip.DisplayStart;i<clip.DisplayEnd;++i){
                    const auto&e=trash_view_.entries[rows[static_cast<std::size_t>(i)]];cyui::ScopedID id(e.id.c_str());
                    ImGui::TableNextRow(0,ImGui::GetFrameHeight());ImGui::TableNextColumn();bool selected=selected_tasks_.count(e.id)!=0;
                    if(ImGui::Checkbox("##selected",&selected)){if(selected)selected_tasks_.insert(e.id);else selected_tasks_.erase(e.id);}
                    TASK_TARGET(("check:"+e.id).c_str());
                    ImGui::TableNextColumn();const auto item_label=utf8(from_utf8(e.original_path).filename())+"  |  "+e.original_path;
                    ImGui::Selectable(item_label.c_str(),selected,ImGuiSelectableFlags_AllowDoubleClick);
                    if(ImGui::IsItemClicked()){if(selected)selected_tasks_.erase(e.id);else selected_tasks_.insert(e.id);}
                    TASK_TARGET(("row:"+e.id).c_str());
                    if(ImGui::BeginPopupContextItem("task_actions")){
                        if(ImGui::IsWindowAppearing()&&!selected_tasks_.count(e.id))selected_tasks_={e.id};
                        if(ImGui::MenuItem(t("Copy path")))ImGui::SetClipboardText(e.original_path.c_str());
                        if(trash_pending(e)){if(ImGui::MenuItem(t("Cancel task")))cancel_tasks({e.id});TASK_TARGET("cancel-context");}
                        if(e.in_bin&&!trash_pending(e)){if(ImGui::MenuItem(t("Restore")))restore_tasks({e.id});TASK_TARGET("restore-context");}
                        if(!e.in_bin&&e.action==TrashAction::recycle&&e.state==TrashState::failed){if(ImGui::MenuItem(t("Retry recycling")))retry_recycling(e);TASK_TARGET("retry-context");}
                        ImGui::EndPopup();
                    }
                    else cyui::tooltip(e.original_path.c_str());
                    ImGui::TableNextColumn();task_badge(&e);
                    ImGui::TableNextColumn();cyui::textDim("%s",date(e.restored_at?e.restored_at:e.recycled_at?e.recycled_at:e.created_at).c_str());
                    ImGui::TableNextColumn();
                    if(!e.error.empty()){cyui::textColoured(cyui::palette().warning,"%s",t(explanation(e)));cyui::tooltip(t(e.error.c_str()));}
                    else if(e.state==TrashState::queued){
                        if(trash_view_.paused)cyui::textDim("%s",t("Queue paused"));
                        else cyui::textDim("%lld s",static_cast<long long>(std::max<std::int64_t>(0,(e.ready_at-trash_now_ms()+999)/1000)));
                    }else if(!e.restored_path.empty())cyui::textDim("%s",e.restored_path.c_str());
                    else cyui::textFaint("%s",format_bytes(e.bytes).c_str());
                }ImGui::EndTable();
            }
            ImGui::EndTabItem();
        }}ImGui::EndTabBar();tasks_opened_=true;
    }
    if(selected_tasks_.size()==1)for(const auto& e:trash_view_.entries)if(selected_tasks_.count(e.id)){
        ImGui::BeginChild("task_details",{0,0},ImGuiChildFlags_AlwaysUseWindowPadding);
        cyui::heading(t("Task details"),3);ImGui::TextWrapped("%s",t(explanation(e)));
        ImGui::TextWrapped("%s: %s",t("Original path"),e.original_path.c_str());
        if(!e.restored_path.empty())ImGui::TextWrapped("%s",e.restored_path.c_str());
        if(e.in_bin&&!trash_pending(e)&&cyui::button(cyui::trLabel("Restore").c_str()))restore_tasks({e.id});
        if(trash_pending(e)&&cyui::button(cyui::trLabel("Cancel task").c_str()))cancel_tasks({e.id});
        if(!e.in_bin&&e.action==TrashAction::recycle&&e.state==TrashState::failed&&cyui::button(cyui::trLabel("Retry recycling").c_str()))retry_recycling(e);
        if(!e.error.empty()&&ImGui::CollapsingHeader(t("Technical details")))ImGui::TextWrapped("%s",t(e.error.c_str()));
        ImGui::EndChild();break;
    }
}
