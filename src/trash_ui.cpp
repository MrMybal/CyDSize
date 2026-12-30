#include "app.hpp"
#include "trash_errors.hpp"
#include "ui_helpers.hpp"
#include "platform.hpp"
#include "localization.hpp"
#include <cyui/Core.h>
#include <algorithm>
#include <ctime>
#include <iterator>
#include <string_view>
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
using detail::Problem;
constexpr const char* filters[]={"All causes","Too large","Path too long","Windows refusal","In use","Access denied",
                                 "Read-only","Not found","Drive issue","Item changed","Other error"};
Problem problem(const TrashEntry& e){
    if(e.error.rfind("Windows cannot recycle",0)==0||e.error.rfind("Windows refused recycling",0)==0)return Problem::unavailable;
    if(e.error.rfind("Windows refused to recycle this long path",0)==0)return Problem::path;
    if(e.error.find("changed since the scan")!=std::string::npos||e.error.find("was replaced")!=std::string::npos)return Problem::changed;
    Problem result=Problem::other;
    detail::trash_advice(static_cast<HRESULT>(e.windows_error),&result);
    return result;
}
// A failed recursive operation may point to a protected child. Old journals
// include the exact path in the Win32 diagnostic, before the system message.
std::filesystem::path access_path(const TrashEntry& e){
    auto original=from_utf8(e.original_path).lexically_normal();
    constexpr std::string_view prefix="Cannot access ";
    if(e.error.compare(0,prefix.size(),prefix)==0){
        const auto end=e.error.find(": ",prefix.size()+2);
        if(end!=std::string::npos){
            auto blocked=from_utf8(e.error.substr(prefix.size(),end-prefix.size())).lexically_normal();
            if(trash_path_within(trash_path_key(blocked),trash_path_key(original)))return blocked;
        }
    }
    return original;
}
const char* cause(const TrashEntry& e){return filters[static_cast<int>(problem(e))];}
const char* label(const TrashEntry&e){
    if(e.other_window)return "Another window";
    if(e.state==TrashState::deleted)return "Deleted permanently";
    if(e.state==TrashState::trashed&&e.local_bin)return "In CyDSize bin";
    if(trash_pending(e)&&!e.cancel_requested){
        if(e.resolution==TrashResolution::permanent)return "Deleting permanently";
        if(e.resolution==TrashResolution::force_bin)return "Forcing recycling";
    }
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
    if(e.other_window)return "Another window is processing this item.";
    if(e.state==TrashState::deleted)return "Deleted permanently. This item cannot be restored.";
    if(e.local_bin&&e.state==TrashState::trashed)return "This item is in the CyDSize bin. Restore it here or delete it permanently to free up space.";
    if(e.error.find("Windows cannot recycle")==0||e.error.find("Windows refused recycling")==0)return "Windows refused recycling without giving a reason.";
    if(e.error=="Windows operation failed: Opération abandonnée"||e.error=="Windows operation failed: Operation aborted")
        return detail::trash_advice(E_ABORT);
    if(e.error.find("changed since the scan")!=std::string::npos)return "This attempt was blocked because the item changed after the scan. Retry recycling to process the item currently at this path.";
    if(e.error.find("Restore conflict:")==0)return "The original location already contains an item. Move or rename it, then retry restoration.";
    if(e.state==TrashState::unavailable)return "Windows can no longer find this item in the Recycle Bin. It cannot be restored here.";
    if(!e.error.empty()){
        if(auto advice=detail::trash_advice(static_cast<HRESULT>(e.windows_error)))return advice;
        return e.error.c_str();
    }
    if(e.state==TrashState::trashed)return "This item is in the Recycle Bin. Choose Restore to return it to its original location.";
    if(e.state==TrashState::restored)return "Restoration completed. The restored location is shown below.";
    if(e.state==TrashState::cancelled)return e.in_bin?"Restoration was cancelled. The item remains in the Recycle Bin.":"Recycling was cancelled before completion. Check the original location.";
    if(e.state==TrashState::queued)return "This task is waiting in the queue. You can cancel it before processing.";
    return "Windows is processing this item in the background.";
}
// A single selectable owns the icon, label, whitespace and keyboard hint.
bool action(const char* key,const char* icon,ImU32 color,const char* shortcut=nullptr,bool enabled=true){
    const auto& p=cyui::palette();
    const bool trash=icon==cyui::icon::trash;
    const auto label=t(key);
    const float h=ImGui::GetTextLineHeight(),pad=cyui::dp(10);
    const auto hint=shortcut?ImGui::CalcTextSize(shortcut).x:0.f;
    const float width=3*pad+h+ImGui::CalcTextSize(label).x+(hint?hint+2*pad:0);
    const auto fill=cyui::mix(p.bg2,color,.12f);
    cyui::ScopedColor hover(ImGuiCol_HeaderHovered,cyui::mix(p.bg3,color,.19f));
    cyui::ScopedColor active(ImGuiCol_HeaderActive,cyui::mix(p.bg3,color,.26f));
    cyui::ScopedColor base(ImGuiCol_Header,fill);
    cyui::ScopedID id(key);
    const bool pressed=ImGui::Selectable("##action",trash&&enabled,enabled?0:ImGuiSelectableFlags_Disabled,
                                         {std::max(width,ImGui::GetContentRegionAvail().x),h+cyui::dp(8)});
    const auto min=ImGui::GetItemRectMin(),max=ImGui::GetItemRectMax();
    const float y=std::floor((min.y+max.y-h)*.5f);
    auto* draw=ImGui::GetWindowDrawList();
    const auto ink=enabled?color:p.textFaint;
    draw->AddText({min.x+pad,y},ink,icon);
    draw->AddText({min.x+pad*2+h,y},trash?ink:enabled?p.text:p.textFaint,label);
    if(shortcut)draw->AddText({max.x-hint-pad,y},trash?ink:p.textDim,shortcut);
    return pressed;
}
void reason(const std::string& message){
    if(message.empty())return;
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX()+cyui::dp(286));
    cyui::textColoured(cyui::palette().warning,"%s",t(message.c_str()));
    ImGui::PopTextWrapPos();
}
void translations(){
    cyui::registerTranslations("fr",{
        {"Recover my access…","Récupérer mes droits…"},
        {"Recover my access","Récupérer mes droits"},
        {"Grant Modify","Accorder le droit Modifier"},
        {"Checking Windows permissions…","Vérification des droits Windows…"},
        {"Applying Windows permissions…","Modification des droits Windows…"},
        {"Windows account","Compte Windows"},
        {"Items checked","Éléments vérifiés"},
        {"Missing Modify","Sans droit de modification"},
        {"Access restored","Droits rétablis"},
        {"Items skipped","Éléments ignorés"},
        {"Permission errors","Erreurs de permissions"},
        {"Existing permissions and ownership are preserved. Modify allows reading, writing and deleting only the listed items.","Le droit Modifier permet de lire, écrire et supprimer les éléments listés. Les autres autorisations et le propriétaire sont conservés."},
        {"This action does not delete anything or restart failed tasks.","Cette action ne supprime rien et ne relance aucune tâche."},
        {"The account already has Modify on all checked items.","Ce compte possède déjà le droit Modifier sur tous les éléments vérifiés."},
        {"Refresh the scan with F5 or retry the failed action.","Actualisez l’analyse avec F5 ou réessayez l’action en échec."},
        {"Links and files with multiple hard links are skipped.","Les jonctions, les liens symboliques et les fichiers ayant plusieurs liens physiques sont ignorés."},
        {"The item or its permissions changed during review. Check it again.","L’élément ou ses permissions ont changé depuis la vérification. Vérifiez-le à nouveau."},
        {"Select a local file or folder outside system directories. Drive roots are excluded.","Sélectionnez un fichier ou un dossier local hors des répertoires système. Les racines de disque sont exclues."},
        {"Windows refused the permission change. Check administrator rights and explicit deny rules.","Windows a refusé la modification. Vérifiez les droits d’administration et les règles de refus explicites."},
        {"Windows error","Erreur Windows"},
        {"Cancel check","Annuler la vérification"},
        {"Unable to check Windows permissions.","Impossible de vérifier les droits Windows."},
        {"All causes","Toutes les causes"},
        {"Too large","Trop volumineux"},
        {"Path too long","Chemin trop long"},
        {"Windows refusal","Refus de Windows"},
        {"In use","En cours d’utilisation"},
        {"Access denied","Accès refusé"},
        {"Read-only","Lecture seule"},
        {"Not found","Introuvable"},
        {"Drive issue","Problème de disque"},
        {"Item changed","Élément modifié"},
        {"Other error","Autre erreur"},
        {"Force recycling…","Forcer la corbeille…"},
        {"Force deletion…","Forcer la suppression…"},
        {"Checking the selected items…","Vérification de la sélection…"},
        {"The selected items and all their contents will be permanently deleted, including read-only files.","Les éléments sélectionnés et tout leur contenu seront supprimés définitivement, y compris les fichiers en lecture seule."},
        {"Force recycling?","Forcer la mise à la corbeille ?"},
        {"Delete permanently?","Supprimer définitivement ?"},
        {"Force recycling","Forcer la corbeille"},
        {"Delete permanently","Supprimer définitivement"},
        {"Stored in CyDSize","Dans la corbeille CyDSize"},
        {"In CyDSize bin","Corbeille CyDSize"},
        {"Deleted permanently","Supprimé définitivement"},
        {"Deleting permanently","Suppression définitive"},
        {"Forcing recycling","Corbeille forcée"},
        {"Action queued","Action ajoutée à la file"},
        {"Action cancelled. The item was kept.","Action annulée. L’élément a été conservé."},
        {"Needs attention","À traiter"},
        {"Actions…","Agir…"},
        {"Failed tasks","Échecs"},
        {"No matching tasks","Aucune tâche correspondante"},
        {"The folder and all its current contents will be deleted permanently, including read-only files.","Ce dossier et tout son contenu actuel seront supprimés définitivement, y compris les fichiers en lecture seule."},
        {"This file will be deleted permanently, even if it is read-only.","Ce fichier sera supprimé définitivement, même s’il est en lecture seule."},
        {"This action cannot be undone.","Cette suppression est irréversible."},
        {"CyDSize will retry the Windows Recycle Bin. If Windows refuses again, CyDSize will try moving the item to its own bin on this drive.","CyDSize va réessayer la corbeille Windows. En cas de nouveau refus, CyDSize tentera de déplacer l’élément dans sa propre corbeille sur le même disque."},
        {"You can restore it from the task history. This does not free up disk space.","Vous pourrez le restaurer depuis l’historique des tâches. Cette opération ne libère pas d’espace disque."},
        {"Windows refused recycling without giving a reason. Open the task to force recycling or delete permanently.","Windows a refusé la corbeille sans préciser la raison. Ouvrez la tâche pour forcer la corbeille ou supprimer définitivement."},
        {"Windows refused recycling without giving a reason.","Windows a refusé la mise à la corbeille sans préciser la raison."},
        {"Deleted permanently. This item cannot be restored.","Élément supprimé définitivement. Aucune restauration possible."},
        {"This item is in the CyDSize bin. Restore it here or delete it permanently to free up space.","Cet élément est dans la corbeille CyDSize. Restaurez-le ici ou supprimez-le définitivement pour libérer de l’espace."},
        {"Cannot verify item identity. Scan again.","Impossible de vérifier l’identité de l’élément. Relancez l’analyse."},
        {"Deletion stopped. Check the remaining items before retrying.","Suppression interrompue. Vérifiez ce qui reste avant de réessayer."},
        {"Already deleted permanently","Éléments déjà supprimés définitivement"},
        {"Manage items in the Recycle Bin from their history.","Gérez les éléments de la corbeille depuis leur historique."},
        {"Invalid task resolution","Action de résolution invalide"},
        {"Task changed. Review the current item before confirming.","La tâche a changé. Vérifiez à nouveau l’élément avant de confirmer."},
        {"Interrupted. Check the item and confirm again to continue.","Opération interrompue. Vérifiez l’élément et confirmez à nouveau pour continuer."},
        {"Cannot move item","Déplacement impossible"},
        {"Force options require a verified item. Refresh the scan and retry.","L’élément doit être identifié pour forcer une action. Actualisez l’analyse et réessayez."},
        {"Failed operations stay here until resolved. Select a row to see its actions.","Les échecs restent ici jusqu’à leur résolution. Sélectionnez une ligne pour voir les actions disponibles."},
        {"Cancel","Annuler"},
        {"Another window","Autre fenêtre"},
        {"Another window is processing this item.","Une autre fenêtre traite cet élément. Vous pouvez l’annuler dans cette fenêtre."},
        {"This item is already in the Recycle Bin.","Cet élément est déjà dans la corbeille."},
        {"Queue paused. Resume it in Tasks & Recycle Bin.","File en pause. Reprenez-la dans Tâches et corbeille."},
        {"Select a visible item before recycling.","Sélectionnez un élément visible à mettre à la corbeille."},
        {"You cannot recycle an entire drive.","Un disque entier ne peut pas être mis à la corbeille."},
        {"Clear the filters to recycle a whole folder, including its hidden contents.","Retirez les filtres pour mettre tout le dossier à la corbeille, y compris les éléments masqués."},
        {"Cannot read item information","Impossible de lire les informations de l’élément"},
        {"Windows refused to recycle this long path. Shorten a parent folder name and scan again. The original was kept.","Windows refuse la mise à la corbeille de ce chemin long. Raccourcissez le nom d’un dossier parent et relancez l’analyse. L’original a été conservé."},
        {"Cannot confirm the Windows operation","Impossible de vérifier le résultat de l’opération Windows"},
        {"Windows resolved a different path. Refresh the scan before retrying.","Windows a renvoyé un autre chemin. Actualisez l’analyse avant de réessayer."},
        {"Windows cannot recycle this item. Check the drive’s Recycle Bin settings and size limit. Permanent deletion was blocked.","Windows a refusé la mise à la corbeille sans préciser la raison."},
        {"Windows did not confirm the result. Check the original path and the Recycle Bin before retrying.","Windows n’a pas confirmé le résultat. Vérifiez le chemin d’origine et la corbeille avant de réessayer."},
        {"Cannot open Recycle Bin lock","Impossible d’ouvrir le verrou de la corbeille. Vérifiez si une ancienne version de CyDSize est encore ouverte."},
        {"Cannot lock Recycle Bin history","Impossible de verrouiller l’historique de la corbeille"},
        {"Cannot read Recycle Bin history","Impossible de lire l’historique de la corbeille"},
        {"Too large for the Recycle Bin. Increase the maximum size for this drive in Recycle Bin Properties, or recycle smaller groups.","Élément trop volumineux pour la corbeille. Augmentez la taille maximale pour ce lecteur dans les propriétés de la corbeille ou procédez par petits groupes."},
        {"The Recycle Bin is unavailable on this drive. Check its settings in Recycle Bin Properties.","Corbeille indisponible sur ce lecteur. Vérifiez ses paramètres dans les propriétés de la corbeille."},
        {"The path is too long for Windows. Shorten the name or move a parent folder closer to the drive root, then scan again.","Chemin trop long pour Windows. Raccourcissez le nom ou rapprochez un dossier parent de la racine du lecteur, puis relancez l’analyse."},
        {"Access denied. Check your permissions on the item and its parent folder.","Accès refusé. Vérifiez vos droits sur l’élément et son dossier parent."},
        {"The item or drive is read-only. Check write protection before retrying.","Élément ou lecteur en lecture seule. Vérifiez la protection en écriture avant de réessayer."},
        {"An application is using the file or folder. Close it and retry.","Une application utilise ce fichier ou dossier. Fermez-la puis réessayez."},
        {"Windows cannot find the item. Check the drive and refresh the scan with F5.","Élément introuvable. Vérifiez le lecteur et actualisez l’analyse avec F5."},
        {"The drive is full. Free up space and retry.","Lecteur plein. Libérez de l’espace et réessayez."},
        {"The file exceeds the size limit of the destination file system.","Le fichier dépasse la limite de taille du système de fichiers de destination."},
        {"The drive is unavailable. Reconnect it and retry.","Lecteur indisponible. Reconnectez-le et réessayez."},
        {"Close","Fermer"},
        {"Windows stopped the operation. Check the original path and the Recycle Bin before retrying.","Windows a interrompu l’opération. Vérifiez le chemin d’origine et la corbeille avant de réessayer."},
        {"Show task","Voir la tâche"},
        {"Copy details","Copier les détails"},
        {"Recycle Bin Properties","Propriétés de la corbeille"},
        {"Could not open Recycle Bin Properties","Impossible d’ouvrir les propriétés de la corbeille"},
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
    // A preparation error can already be terminal on the first frame after
    // enqueue. Newly appended rows also need a notification in that case.
    for(std::size_t i=0;trash_view_.ready&&i<next.entries.size();++i){
        const auto& e=next.entries[i];
        if(trash_pending(e))continue;
        if(i<trash_view_.entries.size()){
            const auto& before=trash_view_.entries[i];
            if(before.other_window||(!trash_pending(before)&&before.queued_order==e.queued_order))continue;
        }
        if(e.removed_items&&scan_started_at_&&trash_path_within(trash_path_key(from_utf8(e.original_path)),scan_root_key_))scan_dirty_=true;
        if(e.state==TrashState::restored)task_feedback("Restoration completed");
        else if(e.state==TrashState::trashed)task_feedback(e.local_bin?"Stored in CyDSize":"Recycling completed");
        else if(e.state==TrashState::deleted)task_feedback("Deleted permanently");
        else if(e.state==TrashState::failed||e.state==TrashState::unavailable){
            alert_id_=e.id;task_message_.clear();
            cyui::notify(t(explanation(e)),cyui::Tone::error);
        }
    }
    trash_view_=std::move(next);trash_revision_=trash_view_.revision;tasks_by_path_.clear();node_tasks_.clear();
    unresolved_.clear();
    std::unordered_map<std::string,std::size_t> latest;
    for(std::size_t i=0;i<trash_view_.entries.size();++i){
        const auto& e=trash_view_.entries[i];
        const auto key=trash_path_key(from_utf8(e.original_path));
        if(e.state!=TrashState::cancelled){
            auto [it,inserted]=latest.emplace(key,i);
            if(!inserted&&trash_view_.entries[it->second].queued_order<=e.queued_order)it->second=i;
        }
        if(scan_started_at_&&trash_path_within(key,scan_root_key_)&&
            (e.recycled_at>=scan_started_at_||e.restored_at>=scan_started_at_||e.deleted_at>=scan_started_at_))scan_dirty_=true;
    }
    for(const auto& [key,i]:latest){
        const auto& e=trash_view_.entries[i];
        if(e.state==TrashState::failed)unresolved_.insert(e.id);
        if(trash_pending(e)||(e.state==TrashState::failed&&!e.in_bin)||(e.in_bin&&e.recycled_at>=scan_started_at_))
            tasks_by_path_[key]=i;
    }
}
void Application::task_alert(){
    if(!trash_view_.storage_error.empty()&&page_!=6)
        cyui::callout(cyui::Tone::error,t(trash_view_.storage_error.c_str()));
    if(alert_id_.empty())return;
    const auto it=std::find_if(trash_view_.entries.begin(),trash_view_.entries.end(),[&](const auto& entry){return entry.id==alert_id_;});
    if(it==trash_view_.entries.end()||it->error.empty()||(it->state==TrashState::failed&&!unresolved_.count(it->id))){alert_id_.clear();return;}
    cyui::ScopedID id("task-alert");
    if(cyui::iconTextButton(cyui::icon::info,t("Show task"))){
        show_task(*it);
    }
    ImGui::SameLine();
    if(cyui::iconButton(cyui::icon::close,t("Close")))alert_id_.clear();
    ImGui::SameLine();
    const auto message=utf8(from_utf8(it->original_path).filename())+" ("+format_bytes(it->bytes)+") — "+t(explanation(*it));
    ImGui::PushTextWrapPos(0);cyui::textColoured(cyui::palette().error,"%s",message.c_str());ImGui::PopTextWrapPos();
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
    if(result==SIZE_MAX)return nullptr;
    const auto& task=trash_view_.entries[result];
    if(task.state==TrashState::failed&&!task.in_bin&&trash_path_key(r.path(id))!=trash_path_key(from_utf8(task.original_path)))return nullptr;
    return &task;
}
void Application::task_badge(const TrashEntry*task){if(!task)return;app_ui::badge(t(label(*task)),tone(*task));if(!task->error.empty()||task->other_window)cyui::tooltip(t(explanation(*task)));}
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
    if((search_[0]||!type_filters_.empty())&&!r.nodes[id].directory&&
        (id>=matching_.size()||!(matching_[id]&2)))return false;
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
std::string Application::recycle_block(const ScanResult& r,NodeId id){
    if(!trash_view_.ready)return "Recycle Bin history is loading";
    if(!trash_view_.storage_error.empty())return trash_view_.storage_error;
    if(!selection_visible(r,id))return "Select a visible item before recycling.";
    if(!id&&r.root==r.root.root_path())return "You cannot recycle an entire drive.";
    if(r.nodes[id].reparse)return "Reparse points and paths through junctions cannot be recycled/restored";
    if(page_==0&&(search_[0]||!type_filters_.empty())&&r.nodes[id].directory)
        return "Clear the filters to recycle a whole folder, including its hidden contents.";
    if(const auto* task=task_for_node(r,id)){
        if(trash_pending(*task))return task->other_window?"Another window is processing this item.":"An overlapping item already has a pending task";
        if(task->in_bin)return "This item is already in the Recycle Bin.";
    }
    return {};
}
void Application::recycle_selection(const ScanResult&r){
    std::unordered_set<NodeId> eligible;
    std::string blocked;
    for(auto id:selected_nodes_){
        auto why=recycle_block(r,id);
        if(why.empty())eligible.insert(id);
        else if(blocked.empty())blocked=std::move(why);
    }
    if(!blocked.empty()){
        const auto count=selected_nodes_.size()-eligible.size();
        cyui::notify((std::string(t(blocked.c_str()))+" ("+std::to_string(count)+")").c_str(),cyui::Tone::warning);
    }
    if(eligible.empty()){if(blocked.empty())cyui::notify(t("No recyclable selected items"),cyui::Tone::info);return;}
    std::vector<TrashRequest> requests;
    for(auto id:eligible){
        bool covered=false;
        for(auto parent=r.nodes[id].parent;parent!=no_node;parent=r.nodes[parent].parent)
            if(eligible.count(parent)){covered=true;break;}
        if(!covered){const auto& node=r.nodes[id];requests.push_back({r.path(id),node.bytes,node.modified,node.directory?0:node.modified_filetime});}
    }
    pending_recycles_.insert(pending_recycles_.end(),std::make_move_iterator(requests.begin()),std::make_move_iterator(requests.end()));
}
void Application::force_delete_selection(const ScanResult& r){
    if(selected_nodes_.empty()||deletion_review_.valid()||!resolution_targets_.empty())return;
    std::vector<TrashRequest> requests;
    for(const auto id:selected_nodes_){
        const auto why=recycle_block(r,id);
        if(!why.empty()){cyui::notify(t(why.c_str()),cyui::Tone::warning);return;}
        if(selected_nodes_.size()==1)if(const auto* task=task_for_node(r,id);task&&trash_can_resolve(*task)){
            resolution_targets_={*task};resolution_=TrashResolution::permanent;resolution_opened_=false;
            return;
        }
        const auto& node=r.nodes[id];
        requests.push_back({r.path(id),node.bytes,node.modified,node.directory?0:node.modified_filetime});
    }
    // Read file identities off the UI thread, before displaying the exact list.
    // No queue entry is created until the user confirms in the dialog.
    deletion_review_=std::async(std::launch::async,[queue=trash_.get(),requests=std::move(requests)]{
        return queue->review_deletion(requests);
    });
}
void Application::selection_bar(const ScanResult&r){
    if(!ImGui::GetIO().WantTextInput&&!ImGui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopupId|ImGuiPopupFlags_AnyPopupLevel)){
        if(ImGui::GetIO().KeyCtrl&&ImGui::IsKeyPressed(ImGuiKey_A)){
            selected_nodes_.clear();if(page_==1)for(auto id:largest_order_)selected_nodes_.insert(id);
            else for(const auto&row:flat_rows_)if(row.first&&((type_filters_.empty()&&!search_[0])||!r.nodes[row.first].directory))selected_nodes_.insert(row.first);
        }
        if(ImGui::IsKeyPressed(ImGuiKey_Delete,false))recycle_selection(r);
    }
    if(cyui::ghostButton(cyui::trLabel("Actions").c_str()))ImGui::OpenPopup("selection_actions");
    TASK_TARGET("actions-button");
    if(ImGui::BeginPopup("selection_actions")){
        selection_actions(r);
        ImGui::Separator();
        if(action("Clear selection",cyui::icon::close,cyui::palette().textDim,nullptr,!selected_nodes_.empty()))selected_nodes_.clear();
        ImGui::EndPopup();
    }
    ImGui::SameLine();
    {
        cyui::ScopedDisabled disabled(selected_nodes_.empty()||deletion_review_.valid());
        if(cyui::iconTextButton(cyui::icon::trash,t("Force deletion…"),cyui::Variant::danger))force_delete_selection(r);
        TASK_TARGET("delete-direct");
    }
    ImGui::SameLine();cyui::textDim("%zu %s",selected_nodes_.size(),t("selected"));
    cyui::tooltip(t("Ctrl+click: add/remove. Shift+click: range. Delete: recycle."));
}
void Application::selection_actions(const ScanResult& r){
    const auto& p=cyui::palette();
    std::unordered_set<std::string> cancellable,restorable;
    std::string blocked;
    std::size_t eligible=0;
    for(auto selected:selected_nodes_){
        auto why=recycle_block(r,selected);
        if(why.empty())++eligible;
        else if(blocked.empty())blocked=std::move(why);
        if(selection_visible(r,selected))if(const auto*task=task_for_node(r,selected)){
            if(trash_pending(*task)){if(!task->other_window)cancellable.insert(task->id);}
            else if(trash_restorable(*task))restorable.insert(task->id);
        }
    }
    if(action("Move selection to Recycle Bin",cyui::icon::trash,p.warning,t("Delete"),eligible!=0))recycle_selection(r);
    TASK_TARGET("recycle-action");
    if(action("Force deletion…",cyui::icon::trash,p.error,nullptr,eligible!=0&&blocked.empty()))force_delete_selection(r);
    TASK_TARGET("delete-context");
    if(selected_nodes_.empty())reason("Select a visible item before recycling.");
    else if(!blocked.empty())reason(blocked);
    else if(trash_view_.paused)reason("Queue paused. Resume it in Tasks & Recycle Bin.");
    if(selected_nodes_.size()==1){
        const auto id=*selected_nodes_.begin();
        if(selection_visible(r,id))if(const auto* task=task_for_node(r,id);task&&(task->state==TrashState::failed||task->local_bin)){
            ImGui::Separator();
            if(trash_path_key(r.path(id))==trash_path_key(from_utf8(task->original_path))&&trash_can_resolve(*task)&&!task->in_bin&&blocked.empty()){
                if(action("Force recycling…",cyui::icon::trash,p.warning)){
                    resolution_targets_={*task};resolution_=TrashResolution::force_bin;resolution_opened_=false;
                }
                TASK_TARGET("force-context");
            }
            if(action("Show task",cyui::icon::info,p.info))show_task(*task);
        }
    }
    if(!cancellable.empty()&&action("Cancel pending tasks",cyui::icon::stop,p.warning))
        pending_cancels_.insert(pending_cancels_.end(),cancellable.begin(),cancellable.end());
    if(!restorable.empty()&&action("Restore selected items",cyui::icon::undo,p.success))
        restore_tasks(std::vector<std::string>(restorable.begin(),restorable.end()));
}
void Application::item_actions(const ScanResult&r,NodeId id){
    const auto& p=cyui::palette();
    if(action("Ask AI",cyui::icon::lightbulb,p.accent))ask_ai(r,id);
    if(action("Copy path",cyui::icon::copy,p.info))ImGui::SetClipboardText(utf8(r.path(id)).c_str());
    if(action("Show in Explorer",cyui::icon::folder,p.warning)&&!platform::reveal(r.path(id)))
        cyui::notify(t("Could not open Explorer"),cyui::Tone::warning);
    if(action("Windows properties",cyui::icon::info,p.info,"Alt+Enter"))pending_properties_=r.path(id);
    if(!r.nodes[id].reparse&&r.path(id)!=r.path(id).root_path()){
        if(action("Recover my access…",cyui::icon::lock,p.success))review_access(r.path(id));
        TASK_TARGET("access-context");
    }
    if(r.nodes[id].directory&&!r.nodes[id].reparse&&action("Explore this folder",cyui::icon::openFile,p.success))pending_folder_=id;
    ImGui::Separator();
    selection_actions(r);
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
    try{const auto ids=trash_->enqueue({{from_utf8(entry.original_path),entry.bytes,0}});task_feedback(trash_view_.paused?"Queue paused. Resume it in Tasks & Recycle Bin.":"Queued for recycling",ids.size());}
    catch(const std::exception& error){task_feedback(error.what());}
}
void Application::show_task(const TrashEntry& e){
    selected_tasks_={e.id};task_search_[0]=0;problem_filter_=0;
    open_history_=true;alert_id_.clear();set_page(6);
}
void Application::resolution_actions(const TrashEntry& e,bool menu){
    if(problem(e)==Problem::access&&!e.in_bin&&unresolved_.count(e.id)){
        if(menu?action("Recover my access…",cyui::icon::lock,cyui::palette().success):
            cyui::iconTextButton(cyui::icon::lock,t("Recover my access…"),cyui::Variant::success))
            review_access(access_path(e));
        TASK_TARGET(menu?"access-task-context":"access-task-button");
        if(!menu&&trash_can_resolve(e)&&ImGui::GetContentRegionAvail().x>cyui::dp(630))ImGui::SameLine();
    }
    if(!trash_can_resolve(e)||(!e.local_bin&&!unresolved_.count(e.id)))return;
    const auto& p=cyui::palette();
    auto request=[&](TrashResolution resolution){
        resolution_targets_={e};resolution_=resolution;
        resolution_opened_=false;
    };
    if(!e.in_bin){
        if(menu?action("Force recycling…",cyui::icon::trash,p.warning):
            cyui::iconTextButton(cyui::icon::trash,t("Force recycling…"),cyui::Variant::primary))
            request(TrashResolution::force_bin);
        TASK_TARGET(menu?"force-context":"force-button");
        if(!menu&&ImGui::GetContentRegionAvail().x>cyui::dp(420))ImGui::SameLine();
    }
    if(menu?action("Force deletion…",cyui::icon::trash,p.error):
        cyui::iconTextButton(cyui::icon::trash,t("Force deletion…"),cyui::Variant::danger))
        request(TrashResolution::permanent);
    TASK_TARGET(menu?"permanent-context":"permanent-button");
}
void Application::confirm_resolution(){
    if(deletion_review_.valid()){
        if(deletion_review_.wait_for(std::chrono::seconds(0))!=std::future_status::ready){
            ImGui::SetTooltip("%s",t("Checking the selected items…"));return;
        }
        try{resolution_targets_=deletion_review_.get();}
        catch(const std::exception& error){cyui::notify(t(error.what()),cyui::Tone::error);return;}
        resolution_=TrashResolution::permanent;resolution_opened_=false;
    }
    if(resolution_targets_.empty())return;
    const auto& e=resolution_targets_.front();
    const bool multiple=resolution_targets_.size()>1;
    const bool permanent=resolution_==TrashResolution::permanent;
    const auto title=std::string(t(permanent?"Delete permanently?":"Force recycling?"))+"###resolution";
    if(!resolution_opened_){ImGui::OpenPopup(title.c_str());resolution_opened_=true;}
    const float width=std::min(cyui::dp(566),ImGui::GetIO().DisplaySize.x-cyui::dp(30));
    ImGui::SetNextWindowSize({width,0});
    ImGui::SetNextWindowSizeConstraints({width,0},{width,ImGui::GetIO().DisplaySize.y-cyui::dp(32)});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{cyui::dp(18),cyui::dp(16)});
    bool accepted=false,dismissed=false;
    if(ImGui::BeginPopupModal(title.c_str(),nullptr,ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoSavedSettings)){
        ImGui::PushTextWrapPos(0);
        const auto& p=cyui::palette();
        if(multiple){
            cyui::textColoured(p.error,"%zu %s",resolution_targets_.size(),t("selected"));
            if(ImGui::BeginChild("confirmed_paths",{0,cyui::dp(164)},ImGuiChildFlags_Borders)){
                ImGui::PushTextWrapPos(0);
                for(const auto& item:resolution_targets_)ImGui::TextUnformatted(item.original_path.c_str());
                ImGui::PopTextWrapPos();
            }
            ImGui::EndChild();
        }else{
            cyui::textColoured(permanent?p.error:p.accent,"%s  (%s)",utf8(from_utf8(e.original_path).filename()).c_str(),format_bytes(e.bytes).c_str());
            ImGui::TextUnformatted(e.original_path.c_str());
            if(e.local_bin){cyui::textDim("%s",t("Stored in CyDSize"));ImGui::TextUnformatted(e.recycled_path.c_str());}
        }
        ImGui::Spacing();ImGui::Separator();ImGui::Spacing();
        if(permanent){
            ImGui::TextUnformatted(t(multiple?"The selected items and all their contents will be permanently deleted, including read-only files.":e.directory?"The folder and all its current contents will be deleted permanently, including read-only files.":"This file will be deleted permanently, even if it is read-only."));
            ImGui::Spacing();
            cyui::textColoured(p.error,"%s",t("This action cannot be undone."));
        }else{
            ImGui::TextUnformatted(t("CyDSize will retry the Windows Recycle Bin. If Windows refuses again, CyDSize will try moving the item to its own bin on this drive."));
            ImGui::Spacing();
            ImGui::TextUnformatted(t("You can restore it from the task history. This does not free up disk space."));
        }
        ImGui::PopTextWrapPos();ImGui::Spacing();
        if(cyui::button(t("Cancel"))||ImGui::IsKeyPressed(ImGuiKey_Escape,false))dismissed=true;
        ImGui::SetItemDefaultFocus();TASK_TARGET("resolution-cancel");
        ImGui::SameLine();
        if(cyui::iconTextButton(cyui::icon::trash,t(permanent?"Delete permanently":"Force recycling"),
            permanent?cyui::Variant::danger:cyui::Variant::primary))accepted=true;
        TASK_TARGET("resolution-accept");
        if(accepted||dismissed)ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }else dismissed=true;
    ImGui::PopStyleVar();
    if(accepted&&!dismissed&&!capture_){
        try{
            if(permanent&&e.id.empty())trash_->delete_confirmed(resolution_targets_);
            else trash_->resolve_confirmed(e,resolution_);
            if(alert_id_==e.id)alert_id_.clear();
            task_feedback(trash_view_.paused?"Queue paused. Resume it in Tasks & Recycle Bin.":"Action queued");
        }catch(const std::exception& error){task_feedback(error.what());}
    }
    if(accepted||dismissed)resolution_targets_.clear();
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
        ImGui::SameLine();if(cyui::ghostButton(cyui::trLabel("Cancel all pending tasks").c_str())){std::vector<std::string> ids;for(const auto&e:trash_view_.entries)if(e.state==TrashState::queued&&!e.other_window)ids.push_back(e.id);cancel_tasks(ids);}
        ImGui::SameLine();if(cyui::button(cyui::trLabel("Restore selected items").c_str()))restore_tasks(std::vector<std::string>(selected_tasks_.begin(),selected_tasks_.end()));
        TASK_TARGET("restore-selection");
    }
    const auto restorable=std::count_if(trash_view_.entries.begin(),trash_view_.entries.end(),[&](const auto& e){return selected_tasks_.count(e.id)&&trash_restorable(e);});
    cyui::textDim("%s: %zu   |   %s: %lld",t("selected"),selected_tasks_.size(),t("Restorable selection"),static_cast<long long>(restorable));
    if(!task_message_.empty()){auto rendered=app_locale::message(task_message_);if(task_message_count_)rendered+=" ("+std::to_string(task_message_count_)+")";cyui::callout(cyui::Tone::info,rendered.c_str());}
    if(trash_view_.paused)app_ui::badge(t("Queue paused"),cyui::Tone::warning);
    ImGui::PushTextWrapPos(0);cyui::textFaint("%s",t("Failed operations stay here until resolved. Select a row to see its actions."));ImGui::PopTextWrapPos();
    ImGui::SetNextItemWidth(cyui::dp(210));
    if(ImGui::BeginCombo("##problem",t(filters[problem_filter_]))){
        for(int i=0;i<static_cast<int>(std::size(filters));++i){
            if(ImGui::Selectable(t(filters[i]),problem_filter_==i)){
                problem_filter_=i;selected_tasks_.clear();
            }
            TASK_TARGET(("filter:"+std::to_string(i)).c_str());
        }
        ImGui::EndCombo();
    }
    TASK_TARGET("problem-filter");
    ImGui::SameLine();
    cyui::searchField("##task_search",task_search_.data(),static_cast<int>(task_search_.size()),t("Search tasks..."),-1);
    if(ImGui::BeginTabBar("task_tabs")){
        const auto first=std::string(t("Needs attention"))+" ("+std::to_string(pending+unresolved_.size())+")###pending";
        for(int tab=0;tab<2;++tab){const bool active=ImGui::BeginTabItem(tab?t("Recycle Bin history"):first.c_str(),nullptr,
            (open_history_?tab==1:!tasks_opened_&&tab==(!pending&&unresolved_.empty()&&!trash_view_.entries.empty()?1:0))?ImGuiTabItemFlags_SetSelected:ImGuiTabItemFlags_None);
            TASK_TARGET(tab?"history-tab":"pending-tab");if(active){
            std::vector<std::size_t> rows;const auto needle=lower(task_search_.data());
            for(std::size_t i=0;i<trash_view_.entries.size();++i){const auto&e=trash_view_.entries[i];
                if(problem_filter_&&(e.error.empty()||static_cast<int>(problem(e))!=problem_filter_))continue;
                if((tab?!trash_pending(e):trash_pending(e)||unresolved_.count(e.id))&&(needle.empty()||lower(e.original_path).find(needle)!=std::string::npos))rows.push_back(i);
            }
            std::stable_sort(rows.begin(),rows.end(),[&](auto a,auto b){
                const auto& left=trash_view_.entries[a];const auto& right=trash_view_.entries[b];
                if(!tab&&trash_pending(left)!=trash_pending(right))return !trash_pending(left);
                return tab||!trash_pending(left)?left.queued_order>right.queued_order:left.queued_order<right.queued_order;
            });
            if(rows.empty()&&(problem_filter_||!needle.empty()))cyui::emptyState(t("No matching tasks"),t("All causes"));
            else if(rows.empty())cyui::emptyState(t(tab?"No history yet":"No pending tasks"),t(tab?"Items recycled by CyDSize remain listed here, including after restoration.":"Recycle selected files from the explorer. You have 10 seconds to cancel before processing."),tab?cyui::icon::trash:cyui::icon::check);
            else if(ImGui::BeginTable("task_list",6,ImGuiTableFlags_RowBg|ImGuiTableFlags_BordersInnerH|ImGuiTableFlags_Resizable|ImGuiTableFlags_ScrollY,{0,std::max(cyui::dp(120),ImGui::GetContentRegionAvail().y-(selected_tasks_.size()==1?cyui::dp(224):0))})){
                ImGui::TableSetupColumn("##checkbox",ImGuiTableColumnFlags_WidthFixed,cyui::dp(30));
                ImGui::TableSetupColumn(t("Item / original path"),ImGuiTableColumnFlags_WidthStretch,3);
                ImGui::TableSetupColumn(t("State"),ImGuiTableColumnFlags_WidthStretch,1.5f);
                ImGui::TableSetupColumn(t("Date"),ImGuiTableColumnFlags_WidthStretch,1.4f);
                ImGui::TableSetupColumn(t("Details"),ImGuiTableColumnFlags_WidthStretch,2);
                ImGui::TableSetupColumn(t("Actions"),ImGuiTableColumnFlags_WidthFixed,cyui::buttonWidth(t("Force deletion…"))+cyui::dp(44));
                ImGui::TableSetupScrollFreeze(0,1);ImGui::TableHeadersRow();
                ImGuiListClipper clip;clip.Begin(static_cast<int>(rows.size()));
                while(clip.Step())for(int i=clip.DisplayStart;i<clip.DisplayEnd;++i){
                    const auto&e=trash_view_.entries[rows[static_cast<std::size_t>(i)]];cyui::ScopedID id(e.id.c_str());
                    ImGui::TableNextRow(0,ImGui::GetFrameHeight());ImGui::TableNextColumn();bool selected=selected_tasks_.count(e.id)!=0;
                    if(ImGui::Checkbox("##selected",&selected)){if(selected)selected_tasks_.insert(e.id);else selected_tasks_.erase(e.id);}
                    TASK_TARGET(("check:"+e.id).c_str());
                    ImGui::TableNextColumn();const auto item_label=utf8(from_utf8(e.original_path).filename())+"  |  "+e.original_path;
                    ImGui::Selectable(item_label.c_str(),selected,ImGuiSelectableFlags_AllowDoubleClick);
                    if(ImGui::IsItemClicked()){
                        if(!ImGui::GetIO().KeyCtrl)selected_tasks_={e.id};
                        else if(selected)selected_tasks_.erase(e.id);else selected_tasks_.insert(e.id);
                    }
                    TASK_TARGET(("row:"+e.id).c_str());
                    if(ImGui::BeginPopupContextItem("task_actions")){
                        if(ImGui::IsWindowAppearing()&&!selected_tasks_.count(e.id))selected_tasks_={e.id};
                        if(action("Copy path",cyui::icon::copy,cyui::palette().info))ImGui::SetClipboardText(e.original_path.c_str());
                        if(e.other_window)reason("Another window is processing this item.");
                        else if(trash_pending(e)){if(action("Cancel task",cyui::icon::stop,cyui::palette().warning))cancel_tasks({e.id});TASK_TARGET("cancel-context");}
                        if(trash_restorable(e)){if(action("Restore",cyui::icon::undo,cyui::palette().success))restore_tasks({e.id});TASK_TARGET("restore-context");}
                        if(!e.in_bin&&e.action==TrashAction::recycle&&e.state==TrashState::failed){if(action("Retry recycling",cyui::icon::trash,cyui::palette().warning))retry_recycling(e);TASK_TARGET("retry-context");}
                        resolution_actions(e,true);
                        ImGui::EndPopup();
                    }
                    else cyui::tooltip(e.original_path.c_str());
                    ImGui::TableNextColumn();task_badge(&e);
                    ImGui::TableNextColumn();cyui::textDim("%s",date(e.deleted_at?e.deleted_at:e.restored_at?e.restored_at:e.recycled_at?e.recycled_at:e.created_at).c_str());
                    ImGui::TableNextColumn();
                    if(!e.error.empty()){cyui::textColoured(cyui::palette().warning,"%s",t(cause(e)));cyui::tooltip(t(explanation(e)));}
                    else if(e.other_window)cyui::textDim("%s",t("Another window"));
                    else if(e.state==TrashState::queued){
                        if(trash_view_.paused)cyui::textDim("%s",t("Queue paused"));
                        else cyui::textDim("%lld s",static_cast<long long>(std::max<std::int64_t>(0,(e.ready_at-trash_now_ms()+999)/1000)));
                    }else if(!e.restored_path.empty())cyui::textDim("%s",e.restored_path.c_str());
                    else cyui::textFaint("%s",format_bytes(e.bytes).c_str());
                    ImGui::TableNextColumn();
                    if(problem(e)==Problem::access&&!e.in_bin&&unresolved_.count(e.id)){
                        if(cyui::iconButton(cyui::icon::lock,t("Recover my access…")))review_access(access_path(e));
                        TASK_TARGET(("access-row:"+e.id).c_str());
                        ImGui::SameLine();
                    }
                    if(trash_can_resolve(e)&&(e.local_bin||unresolved_.count(e.id))){
                        if(cyui::button(t("Force deletion…"),cyui::Variant::danger)){
                            resolution_targets_={e};resolution_=TrashResolution::permanent;resolution_opened_=false;
                        }
                        TASK_TARGET(("delete-row:"+e.id).c_str());
                    }else if(e.state==TrashState::failed||e.local_bin){
                        if(cyui::button(t("Actions…"),cyui::Variant::primary))selected_tasks_={e.id};
                        TASK_TARGET(("act:"+e.id).c_str());
                    }
                }ImGui::EndTable();
            }
            ImGui::EndTabItem();
        }}ImGui::EndTabBar();tasks_opened_=true;open_history_=false;
    }
    if(selected_tasks_.size()==1)for(const auto& e:trash_view_.entries)if(selected_tasks_.count(e.id)){
        ImGui::BeginChild("task_details",{0,0},ImGuiChildFlags_AlwaysUseWindowPadding);
        resolution_actions(e,false);
        if(!e.error.empty()){
            cyui::textColoured(cyui::palette().warning,"%s",t(cause(e)));
            if(e.removed_items)cyui::textColoured(cyui::palette().error,"%s  %llu",t("Already deleted permanently"),static_cast<unsigned long long>(e.removed_items));
            if(!trash_can_resolve(e)&&!e.in_bin&&unresolved_.count(e.id))
                ImGui::TextWrapped("%s",t("Force options require a verified item. Refresh the scan and retry."));
        }else cyui::heading(t("Task details"),3);
        ImGui::TextWrapped("%s",t(explanation(e)));
        ImGui::TextWrapped("%s (%s)  %s",t("Original path"),format_bytes(e.bytes).c_str(),e.original_path.c_str());
        if(!e.restored_path.empty())ImGui::TextWrapped("%s",e.restored_path.c_str());
        if(e.in_bin&&e.local_bin)ImGui::TextWrapped("%s  %s",t("Stored in CyDSize"),e.recycled_path.c_str());
        if(trash_restorable(e)&&cyui::button(cyui::trLabel("Restore").c_str()))restore_tasks({e.id});
        if(trash_pending(e)&&!e.other_window&&cyui::button(cyui::trLabel("Cancel task").c_str()))cancel_tasks({e.id});
        if(!e.in_bin&&e.action==TrashAction::recycle&&e.state==TrashState::failed&&cyui::button(cyui::trLabel("Retry recycling").c_str()))retry_recycling(e);
        if(!e.error.empty()){
            if(e.action==TrashAction::recycle){
                if(problem(e)==Problem::size||problem(e)==Problem::unavailable){
                    if(cyui::iconTextButton(cyui::icon::trash,t("Recycle Bin Properties"))&&!platform::bin_properties(window_))
                        cyui::notify(t("Could not open Recycle Bin Properties"),cyui::Tone::error);
                    ImGui::SameLine();
                }
                if(cyui::iconTextButton(cyui::icon::folder,t("Show in Explorer"))&&!platform::reveal(from_utf8(e.original_path)))
                    cyui::notify(t("Could not open Explorer"),cyui::Tone::warning);
                ImGui::SameLine();
            }
            if(cyui::iconTextButton(cyui::icon::copy,t("Copy details")))
                ImGui::SetClipboardText((e.original_path+"\n"+t(explanation(e))+"\n"+t(e.error.c_str())).c_str());
            if(e.windows_error&&detail::trash_advice(static_cast<HRESULT>(e.windows_error)))
                ImGui::TextWrapped("%s    HRESULT 0x%08X",t("Technical details"),static_cast<unsigned>(e.windows_error));
            if(e.windows_error&&e.error.find("Cannot access ")==0)ImGui::TextWrapped("%s",t(e.error.c_str()));
        }
        ImGui::EndChild();break;
    }
}
