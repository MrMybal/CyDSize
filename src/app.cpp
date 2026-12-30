#include "app.hpp"
#include <imgui_internal.h>
#include "platform.hpp"
#include "localization.hpp"
#include "ui_helpers.hpp"
#include <cyui/Core.h>
#include <imgui_impl_win32.h>
#include <shellapi.h>
#include <objbase.h>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <chrono>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <numeric>
#include <sstream>

namespace {
using namespace cydsize;
using cyui::tr;
using cyui::trLabel;
const char* translated(const char* text) {
    thread_local std::array<std::string, 64> values;
    thread_local std::size_t next = 0;
    auto& value = values[next++ % values.size()]; value = app_locale::message(text); return value.c_str();
}
std::string number(std::uint64_t value) {
    auto text = std::to_string(value);
    for (int i = static_cast<int>(text.size()) - 3; i > 0; i -= 3) text.insert(static_cast<std::size_t>(i), " ");
    return text;
}
std::string lowercase(std::string value) { for (auto& c : value) if (c >= 'A' && c <= 'Z') c += 'a' - 'A'; return value; }
std::string duration(double seconds) { std::ostringstream out; out << std::fixed << std::setprecision(1) << seconds << " s"; return out.str(); }
void register_language() {
    cyui::registerTranslations("fr", {
        {"Disk space analyzer", "Analyseur d’espace disque"}, {"Explore your disk", "Explorez votre disque"},
        {"See what takes up space. Find what matters.", "Repérez ce qui occupe de la place sur vos disques."},
        {"Disk explorer", "Explorateur du disque"}, {"Largest files", "Plus gros fichiers"}, {"File types", "Types de fichiers"},
        {"Scan issues", "Erreurs d’analyse"}, {"MCP / SDK", "MCP / SDK"}, {"DEVICES", "LECTEURS"},
        {"WORKSPACE", "ESPACE DE TRAVAIL"}, {"APPLICATION", "APPLICATION"}, {"Scan", "Analyser"}, {"Stop", "Arrêter"},
        {"Choose a folder (Ctrl+O)", "Choisir un dossier (Ctrl+O)"}, {"Rescan (F5)", "Relancer l’analyse (F5)"},
        {"Export CSV (Ctrl+E)", "Exporter en CSV (Ctrl+E)"}, {"Export JSON", "Exporter en JSON"},
        {"Open documentation (F1)", "Ouvrir la documentation (F1)"}, {"Drive or folder path", "Chemin du lecteur ou du dossier"},
        {"Ready", "Prêt"}, {"Scanning", "Analyse en cours"}, {"Completed", "Terminé"}, {"Cancelled", "Annulé"},
        {"Failed", "Échec"}, {"Limit reached", "Limite atteinte"}, {"LOGICAL SIZE", "TAILLE LOGIQUE"},
        {"FILES", "FICHIERS"}, {"FOLDERS", "DOSSIERS"}, {"ELAPSED", "DURÉE"}, {"Metadata only", "Métadonnées uniquement"},
        {"Live results", "Résultats en direct"}, {"Scan duration", "Durée de l’analyse"},
        {"Choose a drive or folder", "Choisissez un lecteur ou un dossier"},
        {"Choose a drive in the top bar, or browse to a folder to start exploring your storage.", "Choisissez un lecteur dans la barre du haut ou un dossier pour explorer votre stockage."},
        {"Browse folders", "Choisir un dossier"}, {"Name", "Nom"}, {"Logical size", "Taille logique"},
        {"Share", "Part"}, {"Files", "Fichiers"}, {"Folders", "Dossiers"}, {"Path", "Chemin"},
        {"Search names...", "Rechercher un nom…"}, {"Folders only", "Dossiers uniquement"},
        {"Parent folder (Alt+Up)", "Dossier parent (Alt+Haut)"}, {"Scan root", "Racine de l’analyse"},
        {"SPACE MAP", "CARTE DE L’ESPACE"}, {"Click to inspect. Double-click a folder to zoom in.", "Cliquez pour inspecter. Double-cliquez sur un dossier pour zoomer."},
        {"No file data yet", "Aucune donnée pour le moment"}, {"Empty folders and skipped links have no area on the map.", "Les dossiers vides et les liens ignorés n’occupent aucune surface sur la carte."},
        {"SELECTION", "SÉLECTION"}, {"Folder", "Dossier"}, {"File", "Fichier"}, {"Link skipped", "Lien ignoré"},
        {"Access issue", "Problème d’accès"}, {"Copy path", "Copier le chemin"}, {"Show in Explorer", "Afficher dans l’Explorateur"},
        {"Explore this folder", "Explorer ce dossier"}, {"of scan total", "du total analysé"},
        {"Sizes are logical bytes. Compression, sparse files and hard links can differ from physical disk usage.", "Les tailles sont logiques. Compression, fichiers creux et liens physiques peuvent faire varier l’espace réellement occupé."},
        {"Partial results: some folders could not be read.", "Résultats partiels : certains dossiers n’ont pas pu être lus."},
        {"Scan stopped. The results are incomplete.", "Analyse arrêtée. Les résultats sont incomplets."},
        {"Node limit reached. Narrow the scan or increase the limit in Options.", "Limite d’éléments atteinte. Réduisez le périmètre ou augmentez la limite dans les options."},
        {"No matching items", "Aucun résultat"}, {"Try another search or turn off the folder filter.", "Essayez une autre recherche ou désactivez le filtre des dossiers."},
        {"The 200 largest files in this scan", "Les 200 plus gros fichiers de cette analyse"},
        {"Extension", "Extension"}, {"No extension", "Sans extension"}, {"Space by file extension", "Espace par extension de fichier"},
        {"No issues found", "Aucune erreur détectée"}, {"All enumerated folders were readable.", "Tous les dossiers parcourus étaient accessibles."},
        {"Some Windows folders remain protected even with administrator rights. Reparse points are skipped to avoid loops.", "Certains dossiers Windows restent protégés même en administrateur. Les points de réanalyse sont ignorés pour éviter les boucles."},
        {"Options", "Options"}, {"Appearance", "Apparence"}, {"Language", "Langue"}, {"Theme", "Thème"},
        {"Text size", "Taille du texte"}, {"Scan settings", "Paramètres de l’analyse"}, {"Scan threads", "Threads d’analyse"},
        {"Automatic scan threads", "Threads d’analyse automatiques"},
        {"Adjusts scan parallelism to your disk automatically. Turn this off to choose the number of threads.", "Adapte automatiquement le parallélisme de l’analyse à votre disque. Désactivez cette option pour choisir le nombre de threads."},
        {"Node limit", "Limite d’éléments"}, {"Applies to the next scan.", "S’applique à la prochaine analyse."},
        {"Preferences are saved automatically beside the application in data/preferences.json.", "Les préférences sont enregistrées automatiquement dans data/preferences.json à côté de l’application."},
        {"Updates", "Mises à jour"},
        {"Check for updates", "Rechercher des mises à jour"},
        {"CyInstaller is unavailable.", "CyInstaller est indisponible."},
        {"CyInstaller could not be started.", "Impossible de lancer CyInstaller."},
        {"CyInstaller could not check startup.", "CyInstaller n’a pas pu vérifier le démarrage."},
        {"CyInstaller could not confirm startup.", "CyInstaller n’a pas pu confirmer le démarrage."},
        {"CyDSize was updated from version", "CyDSize a été mis à jour depuis la version"},
        {"A CyDSize update is available.", "Une mise à jour de CyDSize est disponible."},
        {"The automatic update check failed.", "La recherche automatique de mises à jour a échoué."},
        {"CyDSize is up to date.", "CyDSize est à jour."},
        {"Startup could not be confirmed because application data did not load.", "Le démarrage n’a pas été confirmé car les données de l’application n’ont pas été chargées."},
        {"Scan configuration", "Configuration d’analyse"}, {"Save configuration", "Enregistrer la configuration"},
        {"Load configuration", "Charger une configuration"}, {"Loading a configuration does not start a scan.", "Le chargement d’une configuration ne démarre pas d’analyse."},
        {"Licenses", "Licences"}, {"Open license folder", "Ouvrir le dossier des licences"},
        {"Automate your scans", "Automatisez vos analyses"},
        {"MCP client configuration", "Configuration du client MCP"}, {"Copy configuration", "Copier la configuration"},
        {"Control the open window", "Contrôler la fenêtre ouverte"},
        {"Local MCP profile", "Profil MCP local"},
        {"Local controlled", "Local contrôlé"}, {"Token only", "Jeton seul"}, {"Protected", "Protégé"},
        {"Free lets any process on this computer use the window's permissions while MCP is running.",
         "Free permet à tout processus de cet ordinateur d’utiliser les droits de la fenêtre pendant que le MCP est actif."},
        {"Copy desktop MCP configuration", "Copier la configuration MCP de la fenêtre"},
        {"Copy access token", "Copier le jeton d’accès"},
        {"Start desktop MCP", "Démarrer le MCP de la fenêtre"}, {"Stop desktop MCP", "Arrêter le MCP de la fenêtre"},
        {"Review requested action", "Vérifier l’action demandée"}, {"Decline request", "Refuser la demande"},
        {"Confirm request", "Confirmer la demande"}, {"Resume pending Recycle Bin tasks", "Reprendre les tâches de corbeille en attente"},
        {"Export CSV", "Exporter en CSV"}, {"Retry recycling", "Réessayer la mise à la corbeille"},
        {"Disconnect assistant", "Déconnecter l’assistant"},
        {"The assistant can control this window.", "L’assistant peut contrôler cette fenêtre."},
        {"Integration guide", "Guide d’intégration"}, {"Copied", "Copié"}, {"Export saved", "Export enregistré"},
        {"Configuration saved", "Configuration enregistrée"}, {"Configuration loaded", "Configuration chargée"},
        {"Scan finished", "Analyse terminée"}, {"Scan cancelled", "Analyse annulée"},
        {"Could not open documentation", "Impossible d’ouvrir la documentation"},
        {"Cannot load application logo", "Impossible de charger le logo de l’application"},
        {"Cannot write preview connection", "Impossible d’enregistrer la connexion de test"},
        {"Could not open Explorer", "Impossible d’ouvrir l’Explorateur"}, {"No files yet", "Aucun fichier pour le moment"},
        {"Start a scan to find your largest files.", "Lancez une analyse pour trouver vos plus gros fichiers."},
        {"Start a scan to see the distribution by file type.", "Lancez une analyse pour voir la répartition par type de fichier."},
        {"Free", "Libre"}, {"of", "sur"}, {"Scan failed. See Scan issues for details.", "L’analyse a échoué. Consultez les erreurs d’analyse."},
        {"Double-click to inspect its folder.", "Double-cliquez pour explorer son dossier."},
        {"Scan errors", "Erreurs d’analyse"}, {"Skipped links", "Liens ignorés"}, {"Portable / local", "Portable / local"}, {"Other entries", "Autres éléments"},
        {"Space map", "Carte de l’espace"}, {"Details", "Détails"}, {"Drive", "Lecteur"},
        {"Hide space map", "Masquer la carte"}, {"Hide details", "Masquer les détails"},
        {"Choose a drive", "Choisir un lecteur"}, {"Metadata scan", "Analyse des métadonnées"},
        {"Partial results", "Résultats partiels"},
        {"Percentage base", "Base des pourcentages"},
        {"Filtered contents", "Contenu filtré"}, {"Whole folder", "Dossier complet"}, {"Entire scan", "Analyse complète"},
        {"Matching size", "Taille correspondante"}, {"Percentage denominator", "Dénominateur des pourcentages"},
        {"Windows properties", "Propriétés Windows"}, {"Could not open Windows properties", "Impossible d’ouvrir les propriétés Windows"},
        {"Ask AI", "Demander à l’IA"},
        {"CyMCPSDK detects installed clients and configured providers. Connection validates access.", "CyMCPSDK détecte les clients installés et les fournisseurs configurés. La connexion vérifie l’accès."},
        {"Model ID", "Identifiant du modèle"}, {"Available models", "Modèles disponibles"},
        {"Choose a folder for assistant scans", "Choisir un dossier à analyser par l’assistant"},
        {"Choose a folder for separate scan jobs", "Choisir un dossier pour les analyses indépendantes"},
        {"Clear scan permission", "Retirer l’autorisation d’analyse"},
        {"Assistant scans require a folder selected here.", "Choisissez ici le dossier que l’assistant peut analyser."},
        {"API context limit (KiB, 0 = full)", "Limite du contexte API (Kio, 0 = complet)"},
        {"Connect / New chat", "Se connecter / Nouvelle conversation"},
        {"Restore conversation", "Restaurer la conversation"},
        {"Connecting shares the displayed context with the selected provider.", "La connexion transmet le contexte affiché au fournisseur sélectionné."},
        {"CyDSize exposes the same native scanner through the chat, CLI and MCP server.", "CyDSize utilise le même scanner natif dans le chat, la CLI et le serveur MCP."},
        {"Provider", "Fournisseur"}, {"AI providers", "Fournisseurs IA"}, {"Model", "Modèle"}, {"Connection", "Connexion"}, {"Version", "Version"},
        {"Detect again", "Détecter à nouveau"}, {"Detecting providers", "Détection des fournisseurs…"}, {"Provider default", "Défaut du fournisseur"},
        {"Connected", "Connecté"}, {"Installed", "Installé"}, {"Executable Missing", "Client non installé"}, {"Error", "Erreur"},
        {"Authentication Required", "Connexion au compte requise"}, {"NotConfigured", "Non configuré"}, {"No models available", "Aucun modèle disponible"},
        {"Installed; sign-in checked on send", "Installé ; connexion vérifiée à l’envoi"},
        {"Uses the model already configured in the provider.", "Utilise le modèle déjà configuré chez le fournisseur."},
        {"API key (only for this API provider)", "Clé API (uniquement pour ce fournisseur API)"}, {"Save API key", "Enregistrer la clé API"},
        {"Existing environment keys are reused. New keys stay in Windows Credential Manager.", "Les clés d’environnement existantes sont réutilisées. Les nouvelles clés restent dans le Gestionnaire d’identifiants Windows."},
        {"Uses the account already signed in to the installed client. No API key or server URL is required.", "Utilise le compte déjà connecté dans le client installé. Aucune clé API ni URL de serveur n’est nécessaire."},
        {"Provider help", "Aide du fournisseur"}, {"Cannot load assistant preferences", "Impossible de charger les préférences IA"},
        {"Invalid assistant provider data", "Données de fournisseur IA invalides"}, {"Invalid provider data", "Données du fournisseur invalides"},
        {"Some assistant providers returned invalid data", "Certains fournisseurs IA ont renvoyé des données invalides"},
        {"Cannot save assistant preferences", "Impossible d’enregistrer les préférences IA"}, {"Select an API provider first", "Sélectionnez d’abord un fournisseur API"},
        {"Cannot save provider API key", "Impossible d’enregistrer la clé API du fournisseur"}, {"Choose an available assistant provider", "Choisissez un fournisseur IA disponible"},
        {"Cannot isolate assistant process", "Impossible d’isoler le processus de l’assistant"},
        {"Assistant answer exceeded the display limit", "La réponse de l’assistant dépasse la limite d’affichage"},
        {"Unknown assistant provider", "Fournisseur IA inconnu"}, {"Assistant request failed", "La demande à l’assistant a échoué"},
        {"Assistant workspace cleanup could not be confirmed", "Le nettoyage de l’espace de travail de l’assistant n’a pas pu être confirmé"},
        {"Assistant workspace is outside its owned request directory", "L’espace de travail de l’assistant est hors du répertoire de sa demande"},
        {"Prompt field", "Champ de la demande"}, {"Advanced operation parameters", "Paramètres avancés de l’opération"},
        {"Backend ID (optional)", "Identifiant du backend (facultatif)"}, {"Model ID (optional)", "Identifiant du modèle (facultatif)"},
        {"Save connection", "Enregistrer la connexion"}, {"Connection saved", "Connexion enregistrée"},
        {"Return to question", "Revenir à la question"}, {"Shared context", "Contexte transmis"}, {"Your question", "Votre question"},
        {"The exact path and scan metadata accompany your question. File contents are not read.", "Le chemin exact et les métadonnées de l’analyse accompagnent votre question. Le contenu des fichiers n’est pas lu."},
        {"Cannot create assistant request", "Impossible de créer la demande à l’assistant"}, {"Cannot read assistant context", "Impossible de lire le contexte de l’assistant"},
        {"Cannot open assistant window", "Impossible d’ouvrir la fenêtre de l’assistant"},
        {"Connecting", "Connexion en cours"}, {"Running", "En cours"}, {"Queued", "En attente"}, {"Created", "Créé"},
        {"WaitingForResources", "En attente de ressources"}, {"Preparing", "Préparation"}, {"LoadingModel", "Chargement du modèle"}, {"Cancelling", "Annulation en cours"},
        {"Tree", "Arborescence"}, {"Folder view", "Vue dossier"}, {"Back", "Retour"},
        {"Back to previous folder (Alt+Left)", "Revenir au dossier précédent (Alt+Gauche)"},
        {"of current folder", "du dossier courant"}, {"Search file types...", "Rechercher un type…"},
        {"Reset filters", "Réinitialiser les filtres"}, {"Show files", "Voir les fichiers"},
        {"Selected file types", "Types de fichiers sélectionnés"},
        {"Double-click a type to show its files. Check several types to combine them.", "Double-cliquez sur un type pour voir ses fichiers. Cochez plusieurs types pour les combiner."},
        {"Filtering files...", "Filtrage des fichiers…"},
        {"Filters apply to files. Choose the percentage base below.", "Les filtres portent sur les fichiers. Choisissez la base des pourcentages ci-dessous."},
        {"Select files to recycle while a filter is active.", "Sélectionnez des fichiers à mettre à la corbeille lorsqu’un filtre est actif."},
        {"Windows Explorer", "Explorateur Windows"},
        {"Add Explorer context menu", "Ajouter au menu contextuel de Windows"},
        {"Remove Explorer context menu", "Retirer du menu contextuel de Windows"},
        {"Explorer context menu added", "Entrée ajoutée au menu contextuel de Windows"},
        {"Explorer context menu removed", "Entrée retirée du menu contextuel de Windows"},
        {"Cannot update Explorer context menu", "Impossible de modifier le menu contextuel de Windows"},
        {"Open application license", "Ouvrir la licence de l’application"},
        {"You may redistribute and modify CyDSize under GPLv3. This software comes with no warranty.", "Vous pouvez redistribuer et modifier CyDSize sous GPLv3. Ce logiciel est fourni sans garantie."},
        {"CyDSize get starts a scan from a folder, drive or folder background. On Windows 11, use Show more options.", "CyDSize get lance une analyse depuis un dossier, un lecteur ou le fond d’un dossier. Sous Windows 11, utilisez Afficher plus d’options."},
        {"Documentation", "Documentation"}, {"Delete", "Suppr"}, {"Navy", "Bleu nuit"}, {"Mid grey", "Gris moyen"},
        {"Light grey", "Gris clair"}, {"Amber night", "Nuit ambrée"}, {"Violet", "Violet"},
        {"A scan is already running", "Une analyse est déjà en cours"},
        {"threads must be 1..8 and max_nodes must be positive", "Le nombre de threads doit être compris entre 1 et 8 et la limite doit être positive"},
        {"Choose a directory or a drive", "Choisissez un dossier ou un lecteur"},
        {"The scan root cannot be a symbolic link or junction", "La racine de l’analyse ne peut pas être un lien symbolique ou une jonction"},
        {"Unknown node ID", "Identifiant d’élément inconnu"},
        {"Cannot open JSON export", "Impossible d’ouvrir l’export JSON"},
        {"Cannot finish JSON export", "Impossible de terminer l’export JSON"},
        {"Cannot open CSV export", "Impossible d’ouvrir l’export CSV"},
        {"Cannot finish CSV export", "Impossible de terminer l’export CSV"},
        {"Cannot save preferences", "Impossible d’enregistrer les préférences"},
        {"Cannot replace preferences", "Impossible de remplacer les préférences"},
        {"Cannot save configuration", "Impossible d’enregistrer la configuration"},
        {"Unsupported configuration", "Configuration non prise en charge"},
        {"Invalid configuration values", "Valeurs de configuration invalides"},
        {"Cannot initialize Direct3D 11.", "Impossible d’initialiser Direct3D 11."},
        {"Cannot resize Direct3D surface", "Impossible de redimensionner la surface Direct3D"},
        {"Direct3D device disconnected", "Périphérique Direct3D déconnecté"}
    });
}
const char* state_label(ScanState state) {
    switch (state) {
    case ScanState::running: return "Scanning"; case ScanState::completed: return "Completed";
    case ScanState::cancelled: return "Cancelled"; case ScanState::limited: return "Limit reached";
    case ScanState::failed: return "Failed"; default: return "Ready";
    }
}
cyui::Tone state_tone(ScanState state) {
    return state == ScanState::running ? cyui::Tone::accent : state == ScanState::completed ? cyui::Tone::success : state == ScanState::failed ? cyui::Tone::error : cyui::Tone::warning;
}
void text_readonly(const char* id, const std::string& text, ImVec2 size) {
    std::vector<char> buffer(text.begin(), text.end()); buffer.push_back(0);
    ImGui::InputTextMultiline(id, buffer.data(), buffer.size(), size, ImGuiInputTextFlags_ReadOnly);
}
}
Application::Application(HWND window, AppUpdates& updates, bool capture, const std::filesystem::path& history_directory, bool assistant_window)
    : window_(window), assistant_window_(assistant_window), updates_(updates), capture_(capture),
      drives_(assistant_window ? std::vector<Drive>{} : drives()) {
    register_language();
#ifdef CYDSIZE_UI_PREVIEW
    preview_data_=history_directory;
    load_preferences();
#else
    if (!capture) load_preferences();
#endif
    cyui::Config config; config.themeKey = theme_.c_str(); config.density = cyui::Density::comfortable;
    config.dpiScale = capture ? 1.0f : ImGui_ImplWin32_GetDpiScaleForHwnd(window);
    cyui::apply(config); cyui::setLocale(language_.c_str()); cyui::loadFonts();
    app_ui::readable_palette();
    set_language(language_);
    assistant_=std::make_unique<AssistantCore>(capture_);
    desktop_data_ = history_directory.empty() ? platform::executable_directory() / L"data"
                                               : history_directory;
    assistant_config_=false;
    ImGui::GetStyle().FontScaleMain = text_scale_;
    if (path_[0] == 0 && !drives_.empty()) strcpy_s(path_.data(), path_.size(), drives_[0].path.c_str());
    if(!assistant_window_)trash_=std::make_unique<TrashQueue>(history_directory.empty()?platform::executable_directory()/L"data"/(capture?L"capture-trash":L"trash"):history_directory);
}
Application::~Application() {
    if(access_)access_->stop=true;
    if (desktop_) desktop_->close();
    assistant_.reset();
    if (!capture_ && !assistant_window_ && preferences_ready_) save_preferences();
}
void Application::poll_updates(bool presented) {
    presented_ = presented_ || presented;
    const bool data_ready = preferences_ready_ && trash_view_.ready && trash_view_.storage_error.empty();
    const bool data_failed = !preferences_ready_ || !trash_view_.storage_error.empty();
    updates_.poll(window_, presented_ && data_ready, data_failed);
}
void Application::set_theme(const std::string& theme) { theme_ = theme; cyui::setTheme(theme_.c_str()); app_ui::readable_palette(); ImGui::GetStyle().FontScaleMain = text_scale_; }
void Application::set_language(const std::string& locale) {
    language_ = locale == "fr" ? "fr" : "en"; cyui::setLocale(language_.c_str());
    const auto title = "CyDSize - " + tr(assistant_window_?"Ask AI":"Disk space analyzer");
    SetWindowTextW(window_, from_utf8(title).c_str());
}
void Application::set_page(int page) {
    page=page>=0&&page<=7?page:0;
    if(page_==page)return;
    page_=page;selected_nodes_.clear();selection_anchor_=no_node;
}
void Application::set_explorer_mode(bool folders) {
    if(folder_view_==folders)return;
    folder_view_=folders;rows_dirty_=true;selected_nodes_.clear();selection_anchor_=no_node;
}
void Application::scan(const std::filesystem::path& path) {
    try { start_scan(path, true); }
    catch (const std::exception& error) { cyui::notify(translated(error.what()), cyui::Tone::error); }
}
void Application::start_scan(const std::filesystem::path& path, bool reveal_explorer) {
    auto options = scan_options_;
    options.automatic_threads = automatic_scan_threads_;
    const auto absolute = std::filesystem::absolute(path).lexically_normal();
    const auto display = utf8(absolute);
    if (display.size() >= path_.size()) throw std::runtime_error("Invalid configuration values");
    auto root_key = trash_path_key(absolute);
    auto scan_id = cymcp::random_token(16);
    scanner_.start(absolute, options);
    desktop_scan_id_ = std::move(scan_id);
    was_running_ = true;
    selected_ = 0;
    search_[0] = 0;
    navigation_.reset();
    filter_build_.reset();
    pending_folder_ = context_node_ = no_node;
    matching_.clear();
    matching_bytes_.clear();
    sorted_.clear();
    expanded_ = {0};
    rows_dirty_ = true;
    map_scope_ = row_scope_ = no_node;
    cache_revision_ = UINT64_MAX;
    if (reveal_explorer) set_page(0);
    selected_nodes_.clear();
    selection_anchor_ = no_node;
    flat_rows_.clear();
    largest_order_.clear();
    node_tasks_.clear();
    scan_dirty_ = false;
    scan_started_at_ = trash_now_ms();
    scan_root_key_ = std::move(root_key);
    trash_revision_ = UINT64_MAX;
    strcpy_s(path_.data(), path_.size(), display.c_str());
}
void Application::browse() { auto path = platform::choose_folder(window_); if (!path.empty()) scan(path); }
void Application::help(const char* page) { if (!platform::open_help(language_, page)) cyui::notify(translated("Could not open documentation"), cyui::Tone::error); }
void Application::draw() {
    pump_desktop();
    assistant_->poll();
#ifdef CYDSIZE_UI_PREVIEW
    preview_targets_.clear();
    if(assistant_->detecting()){++preview_detection_frames_;if(scanner_.running())++preview_concurrent_frames_;}
#endif
    if(assistant_window_){assistant_window();return;}
    refresh_tasks();
    if (was_running_ && !scanner_.running()) {
        was_running_ = false;
        scanner_.visit([](const ScanResult& r) {
            cyui::notify(translated(r.state == ScanState::completed ? "Scan finished" : r.state == ScanState::cancelled ? "Scan cancelled" : r.state == ScanState::limited ? "Node limit reached. Narrow the scan or increase the limit in Options." : "Scan failed. See Scan issues for details."), state_tone(r.state));
        });
    }
    if (!ImGui::GetIO().WantTextInput) {
        if (ImGui::IsKeyPressed(ImGuiKey_F1)) help();
        if (ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_O) && !scanner_.running()) pending_browse_ = true;
        if (ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_E)) pending_csv_ = true;
        if (ImGui::IsKeyPressed(ImGuiKey_F5) && !scanner_.running() && path_[0]) pending_scan_ = from_utf8(path_.data());
    }
    auto* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos); ImGui::SetNextWindowSize(vp->WorkSize);
    cyui::ScopedVar padding(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("CyDSize###application", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
    {
        cyui::ScopedVar space(ImGuiStyleVar_ItemSpacing, cyui::dp(0, 0));
        toolbar();
        const float footer_height = ImGui::GetFrameHeight() + cyui::dp(8);
        ImGui::BeginChild("workspace", {0, std::max(1.f, ImGui::GetContentRegionAvail().y - footer_height)}, ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        {
        cyui::ScopedColor background(ImGuiCol_ChildBg, cyui::palette().bg0);
        ImGui::BeginChild("sidebar", cyui::dp(234, 0)); sidebar(); ImGui::EndChild();
        ImGui::SameLine();
        {
            cyui::ScopedVar main_padding(ImGuiStyleVar_WindowPadding, cyui::dp(14, 10));
            cyui::ScopedColor main_background(ImGuiCol_ChildBg, cyui::palette().bg1);
            ImGui::BeginChild("main", ImVec2(0, 0), ImGuiChildFlags_AlwaysUseWindowPadding);
            { cyui::ScopedVar main_space(ImGuiStyleVar_ItemSpacing, cyui::dp(8, 6));
              if (page_ >= 4 && page_ <= 6) cyui::heading(translated(page_ == 4 ? "Options" : page_ == 5 ? "Automate your scans" : "Tasks & Recycle Bin"), 1);
              if(page_==0||page_==1||page_==6)task_alert();
              if (page_ == 4) options();
              else if (page_ == 5) integration();
              else if (page_ == 6) tasks();
              else if (page_ == 7) assistant_content();
              else scanner_.visit([&](const ScanResult& result) {
                  if (result.nodes.empty()) {
                      cyui::space(80);
                      cyui::emptyState(translated("Choose a drive or folder"), translated("Choose a drive in the top bar, or browse to a folder to start exploring your storage."), cyui::icon::folder);
                      cyui::space(12);
                      if (cyui::primaryButton(trLabel("Browse folders").c_str())) pending_browse_ = true;
                      return;
                  }
                  if(scan_dirty_)cyui::callout(cyui::Tone::info,translated("Files changed. Press F5 to refresh the scan sizes."));
                  if (result.state == ScanState::cancelled) cyui::callout(cyui::Tone::warning, translated("Scan stopped. The results are incomplete."));
                  else if (result.state == ScanState::limited) cyui::callout(cyui::Tone::warning, translated("Node limit reached. Narrow the scan or increase the limit in Options."));
                  else if (result.state == ScanState::failed) cyui::callout(cyui::Tone::error, translated("Scan failed. See Scan issues for details."));
                  refresh_cache(result);
#ifdef CYDSIZE_UI_PREVIEW
                  if(!preview_selection_.empty()&&!filter_build_&&!scanner_.running()){
                      selected_nodes_.clear();std::istringstream input(preview_selection_);std::string name;
                      while(std::getline(input,name,','))for(NodeId id=0;id<result.nodes.size();++id)if(result.nodes[id].name==name){selected_nodes_.insert(id);selected_=id;break;}
                      preview_selection_.clear();
                  }
#endif
                  if(!ImGui::GetIO().WantTextInput&&ImGui::GetIO().KeyAlt&&ImGui::IsKeyPressed(ImGuiKey_Enter)&&selected_<result.nodes.size())pending_properties_=result.path(selected_);
                  if (page_ == 0) explorer(result);
                  else if (page_ == 1) largest(result);
                  else if (page_ == 2) extensions(result);
                  else if (page_ == 3) issues(result);
                  // The popup must outlive a clipped, resorted or scrolled row.
                  if(context_node_!=no_node){
                      select_node(context_node_,true);
                      ImGui::OpenPopup("item-actions");
                      context_node_=no_node;
                  }
                  if((page_==0||page_==1)&&ImGui::BeginPopup("item-actions")){
                      if(selected_<result.nodes.size()&&selected_nodes_.count(selected_))item_actions(result,selected_);
                      else ImGui::CloseCurrentPopup();
                      ImGui::EndPopup();
                  }
              });
            }
            ImGui::EndChild();
        }
        }
        ImGui::EndChild();
        { cyui::ScopedVar footer_padding(ImGuiStyleVar_WindowPadding, cyui::dp(10, 4));
          ImGui::BeginChild("status", {0, 0}, ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
          scanner_.visit([&](const ScanResult& result) { statistics(result); });
          ImGui::EndChild(); }
    }
    if(pending_folder_!=no_node){const auto id=pending_folder_;pending_folder_=no_node;scanner_.visit([&](const auto& r){open_folder(r,id);});}
    if(!initial_folder_.empty()&&!scanner_.running()){
        const auto desired=initial_folder_;initial_folder_.clear();
        scanner_.visit([&](const auto& r){
            const auto target=(desired.is_absolute()?desired:r.root/desired).lexically_normal();
            for(NodeId id=0;id<r.nodes.size();++id)if(r.nodes[id].directory&&r.nodes[id].name==utf8(target.filename())&&r.path(id).lexically_normal()==target){open_folder(r,id);break;}
        });
    }
    if(access_)access_dialog();
    else if(deletion_review_.valid()||!resolution_targets_.empty())confirm_resolution();
    else desktop_confirm();
    ImGui::End(); cyui::renderNotifications();
    if(!pending_properties_.empty()){auto path=std::move(pending_properties_);pending_properties_.clear();if(!platform::properties(window_,path))cyui::notify(translated("Could not open Windows properties"),cyui::Tone::warning);}
    if (pending_assistant_ && !assistant_->busy()) {
        assistant_->disconnect();
        assistant_context_ = std::move(*pending_assistant_);
        pending_assistant_.reset();
        enter_assistant();
    }
    // All operations that acquire scanner locks or open native dialogs run after visit().
    if (pending_csv_) { pending_csv_ = false; export_report(false); }
    if (pending_json_) { pending_json_ = false; export_report(true); }
    if (pending_browse_) { pending_browse_ = false; browse(); }
    if (!pending_scan_.empty()) { auto next = std::move(pending_scan_); pending_scan_.clear(); scan(next); }
#ifdef CYDSIZE_UI_PREVIEW
    if(!pending_recycles_.empty()&&!preview_steps_.empty()&&preview_steps_.back().value("inspectClick",false)){
        for(const auto& item:pending_recycles_)preview_clicks_.push_back(utf8(item.path));
        pending_recycles_.clear();
    }
#endif
    if(!pending_recycles_.empty()){
        try{
            const auto ids=trash_->enqueue(pending_recycles_);
            task_feedback(trash_view_.paused?"Queue paused. Resume it in Tasks & Recycle Bin.":"Queued for recycling",ids.size());
        }
        catch(const std::exception&e){cyui::notify(translated(e.what()),cyui::Tone::error);}pending_recycles_.clear();
    }
    if(!pending_cancels_.empty()){cancel_tasks(pending_cancels_);pending_cancels_.clear();}
}
void Application::sidebar() {
    cyui::ScopedVar spacing(ImGuiStyleVar_ItemSpacing, cyui::dp(8, 8));
    ImGui::SetCursorPos(cyui::dp(20, 25));
    auto origin = ImGui::GetCursorScreenPos(); auto* draw = ImGui::GetWindowDrawList();
    draw->AddImage(logo_, origin, {origin.x + cyui::dp(36), origin.y + cyui::dp(36)});
    ImGui::Dummy(cyui::dp(36, 33)); ImGui::SameLine();
    cyui::heading("CyDSize", 1);
    ImGui::SetCursorPosX(cyui::dp(20)); cyui::textFaint("%s", translated("Disk space analyzer"));
    cyui::space(24); ImGui::SetCursorPosX(cyui::dp(20)); cyui::overline(translated("WORKSPACE"));
    struct Nav { const char* icon; const char* title; };
    const Nav nav[] = {{cyui::icon::folder,"Disk explorer"},{cyui::icon::document,"Largest files"},{cyui::icon::tiles,"File types"},{cyui::icon::warning,"Scan issues"}};
    for (int i = 0; i < 4; ++i) if (cyui::sidebarItem(nav[i].icon, trLabel(nav[i].title).c_str(), page_ == i)) set_page(i);
    const auto pending_count=unresolved_.size()+std::count_if(trash_view_.entries.begin(),trash_view_.entries.end(),[](const auto&e){return trash_pending(e);});
    const auto pending_label=pending_count?std::to_string(pending_count):std::string();
    if(cyui::sidebarItem(cyui::icon::trash,trLabel("Tasks & Recycle Bin").c_str(),page_==6,pending_count?pending_label.c_str():nullptr))set_page(6);
    cyui::space(std::max(cyui::dp(20), ImGui::GetContentRegionAvail().y - cyui::dp(245)));
    cyui::space(18); ImGui::SetCursorPosX(cyui::dp(20)); cyui::overline(translated("APPLICATION"));
    if (cyui::sidebarItem(cyui::icon::settings, trLabel("Options").c_str(), page_ == 4)) set_page(4);
    if (cyui::sidebarItem(cyui::icon::code, trLabel("MCP / SDK").c_str(), page_ == 5)) set_page(5);
    if (cyui::sidebarItem(cyui::icon::document, trLabel("Ask AI").c_str(), page_ == 7)) enter_assistant();
    if (cyui::sidebarItem(cyui::icon::help, trLabel("Documentation").c_str(), false)) help();
    cyui::space(8); ImGui::SetCursorPosX(cyui::dp(20)); cyui::textFaint("v0.2.13  /  %s", translated("Portable / local"));
}
void Application::toolbar() {
    cyui::ScopedVar padding(ImGuiStyleVar_WindowPadding, cyui::dp(8, 7));
    cyui::ScopedVar spacing(ImGuiStyleVar_ItemSpacing, cyui::dp(7, 0));
    ImGui::BeginChild("scan_toolbar", {0, ImGui::GetFrameHeight() + cyui::dp(14)}, ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    {
        const bool running = scanner_.running();
        bool enter = false;
        { cyui::ScopedDisabled disabled(running);
          ImGui::SetNextItemWidth(cyui::dp(110));
          if (ImGui::BeginCombo("##drive", translated("Drive"))) {
              for (const auto& drive : drives_) {
                  if (drive.type == DRIVE_NO_ROOT_DIR || drive.type == DRIVE_CDROM) continue;
                  const auto label = drive.label.empty() ? drive.path : drive.path + "  " + drive.label;
                  if (ImGui::Selectable(label.c_str())) strcpy_s(path_.data(), path_.size(), drive.path.c_str());
              }
              ImGui::EndCombo();
          }
          cyui::tooltip(translated("Choose a drive"));
          ImGui::SameLine();
          const float input_width = std::max(cyui::dp(100), ImGui::GetContentRegionAvail().x - cyui::dp(250));
          ImGui::SetNextItemWidth(input_width);
          enter = ImGui::InputTextWithHint("##scanpath", translated("Drive or folder path"), path_.data(), path_.size(), ImGuiInputTextFlags_EnterReturnsTrue);
          ImGui::SameLine(); if (cyui::iconButton(cyui::icon::folder, translated("Choose a folder (Ctrl+O)"))) pending_browse_ = true; }
        ImGui::SameLine();
        // The identity, position and size stay fixed across scan state changes.
        // This control only starts/stops scans; destructive actions live elsewhere.
        const auto scan_label = tr(running ? "Stop" : "Scan") + "###scan_action";
        const bool clicked = cyui::button(scan_label.c_str(), running ? cyui::Variant::secondary : cyui::Variant::primary, cyui::dp(96, 0));
        if (running) { if (clicked) scanner_.cancel(); }
        else if ((clicked || enter) && path_[0]) pending_scan_ = from_utf8(path_.data());
        ImGui::SameLine();
        { cyui::ScopedDisabled disabled(scanner_.running()); if (cyui::iconButton(cyui::icon::refresh, translated("Rescan (F5)")) && path_[0]) pending_scan_ = from_utf8(path_.data()); }
        ImGui::SameLine(); if (cyui::iconButton(cyui::icon::exportFile, translated("Export CSV (Ctrl+E)"))) pending_csv_ = true;
        ImGui::SameLine(); if (cyui::iconButton(cyui::icon::code, translated("Export JSON"))) pending_json_ = true;
    }
    ImGui::EndChild();
}
void Application::statistics(const ScanResult& r) {
    if (r.nodes.empty()) { cyui::textDim("%s", translated("Ready")); return; }
    cyui::ScopedVar spacing(ImGuiStyleVar_ItemSpacing, cyui::dp(12, 0));
    const bool partial = r.issue_count && r.state == ScanState::completed;
    app_ui::badge(translated(partial ? "Partial results" : state_label(r.state)), partial ? cyui::Tone::warning : state_tone(r.state));
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    cyui::textDim("%s %s   |   %s %s   |   %s %s   |   %s", translated("Logical size"), format_bytes(r.nodes[0].bytes).c_str(), number(r.nodes[0].files).c_str(), translated("Files"), number(r.nodes[0].folders).c_str(), translated("Folders"), duration(r.elapsed_seconds).c_str());
    cyui::tooltip(translated("Metadata scan"));
    if (r.issue_count) {
        ImGui::SameLine();
        const auto label = std::to_string(r.issue_count) + " " + tr("Scan errors") + "###status_issues";
        if (cyui::ghostButton(label.c_str())) set_page(3);
        cyui::tooltip(translated("Partial results: some folders could not be read."));
    }
    if (r.state == ScanState::running) {
        const auto min = ImGui::GetWindowPos(); const auto size = ImGui::GetWindowSize();
        auto* draw = ImGui::GetWindowDrawList(); const float segment = size.x * .2f;
        const float offset = static_cast<float>(std::fmod(ImGui::GetTime() * 220, size.x + segment)) - segment;
        draw->AddRectFilled({min.x + std::max(0.f, offset), min.y}, {min.x + std::min(size.x, offset + segment), min.y + cyui::dp(2)}, cyui::palette().accent);
        ImGui::SameLine(); const float width = ImGui::GetContentRegionAvail().x;
        if (width > cyui::dp(80)) {
            cyui::clippedText(draw, ImGui::GetCursorScreenPos(), width, cyui::palette().textFaint, r.current_path.c_str());
            ImGui::Dummy({width, ImGui::GetTextLineHeight()}); cyui::tooltip(r.current_path.c_str());
        }
    }
}
void Application::set_type_filters(const std::string& types) {
    type_filters_.clear(); std::istringstream input(types); std::string type;
    while(std::getline(input,type,',')) {
        const auto first=type.find_first_not_of(" \t"); if(first==std::string::npos)continue;
        type=lowercase(type.substr(first,type.find_last_not_of(" \t")-first+1));
        if(type!="(none)"&&type.front()!='.')type.insert(type.begin(),'.');
        type_filters_.insert(type);
    }
    rows_dirty_=true;
}
void Application::reset_filters() {
    type_filters_.clear();search_[0]=type_search_[0]=0;filter_build_.reset();
    cache_revision_=UINT64_MAX;cache_time_=-1;matching_.clear();matching_bytes_.clear();rows_dirty_=true;
    selected_nodes_.clear();selection_anchor_=no_node;
}
void Application::open_folder(const ScanResult& r,NodeId id,bool back) {
    if(!(back?navigation_.back(r):navigation_.open(r,id)))return;
    selected_=navigation_.current;selected_nodes_.clear();selection_anchor_=no_node;
    rows_dirty_=true;reset_scroll_=true;map_scope_=no_node;
}
void Application::refresh_cache(const ScanResult& r) {
    const bool changed=cached_search_!=search_.data()||cached_types_!=type_filters_;
    if(changed){filter_build_.reset();selected_nodes_.clear();selection_anchor_=no_node;}
    if(!filter_build_) {
        if(cache_revision_==r.revision&&!changed)return;
        if(r.state==ScanState::running&&!changed&&ImGui::GetTime()-cache_time_<.65)return;
        sorted_.clear();rows_dirty_=true;map_scope_=no_node;
        cache_revision_=r.revision;cache_time_=ImGui::GetTime();cached_search_=search_.data();cached_types_=type_filters_;
        if(cached_search_.empty()&&cached_types_.empty()){matching_.clear();matching_bytes_.clear();return;}
        filter_build_.emplace(r.nodes.size(),explorer_model::Filter{cached_search_,cached_types_});
    }
    const auto start=std::chrono::steady_clock::now();
    do {
        if(filter_build_->step(r,2048)){
            matching_=std::move(filter_build_->mask);matching_bytes_=std::move(filter_build_->bytes);filter_build_.reset();rows_dirty_=true;cache_time_=ImGui::GetTime();return;
        }
    } while(std::chrono::steady_clock::now()-start<std::chrono::milliseconds(4));
}
bool Application::filtered_sizes() const {
    return percentage_base_==0&&(!type_filters_.empty()||search_[0])&&!matching_bytes_.empty();
}
std::uint64_t Application::shown_bytes(const ScanResult& r,NodeId id) const {
    return filtered_sizes()?(id<matching_bytes_.size()?matching_bytes_[id]:0):r.nodes[id].bytes;
}
double Application::percentage(const ScanResult& r,NodeId id,NodeId folder) const {
    const auto denominator=shown_bytes(r,percentage_base_==2?0:folder);
    return denominator?double(shown_bytes(r,id))/denominator:0;
}
void Application::percentage_control(const ScanResult& r) {
    ImGui::AlignTextToFramePadding();cyui::textDim("%s",translated("Percentage base"));ImGui::SameLine();
    const char* bases[]={translated("Filtered contents"),translated("Whole folder"),translated("Entire scan")};
    int base=percentage_base_;
    if(cyui::combo("##percentage-base",&base,bases,3,cyui::dp(165)))set_percentage_base(base);
    ImGui::SameLine();cyui::textDim("%s: %s",translated("Percentage denominator"),format_bytes(shown_bytes(r,percentage_base_==2?0:navigation_.current)).c_str());
}
const std::vector<NodeId>& Application::sorted(const ScanResult& r, NodeId id) {
    auto existing = sorted_.find(id); if (existing != sorted_.end()) return existing->second;
    auto ids = r.nodes[id].children;
    std::sort(ids.begin(), ids.end(), [&](NodeId a, NodeId b) {
        const auto& x = r.nodes[a]; const auto& y = r.nodes[b];
        int comparison = 0;
        if (sort_column_ == 0) comparison = x.name.compare(y.name);
        else { auto v1 = sort_column_ == 3 ? x.files : sort_column_ == 4 ? x.folders : shown_bytes(r,a);
               auto v2 = sort_column_ == 3 ? y.files : sort_column_ == 4 ? y.folders : shown_bytes(r,b);
               comparison = v1 > v2 ? 1 : v1 < v2 ? -1 : 0; }
        return comparison ? (sort_descending_ ? comparison > 0 : comparison < 0) : a < b;
    });
    return sorted_.emplace(id, std::move(ids)).first->second;
}
void Application::explorer(const ScanResult& r) {
    if (navigation_.current >= r.nodes.size()) navigation_.current = 0; if (selected_ >= r.nodes.size()) selected_ = navigation_.current;
    { cyui::ScopedDisabled disabled(navigation_.previous.empty());
      if(cyui::button(trLabel("Back").c_str())||(!ImGui::GetIO().WantTextInput&&ImGui::GetIO().KeyAlt&&ImGui::IsKeyPressed(ImGuiKey_LeftArrow)))open_folder(r,0,true);
      cyui::tooltip(translated("Back to previous folder (Alt+Left)")); }
    ImGui::SameLine();
    { cyui::ScopedDisabled disabled(navigation_.current == 0);
      if (cyui::iconButton(cyui::icon::chevronUp, translated("Parent folder (Alt+Up)")) ||
          (navigation_.current != 0 && !ImGui::GetIO().WantTextInput && ImGui::GetIO().KeyAlt && ImGui::IsKeyPressed(ImGuiKey_UpArrow))) open_folder(r,r.nodes[navigation_.current].parent); }
    ImGui::SameLine(); if (cyui::iconButton(cyui::icon::home, translated("Scan root"))) open_folder(r,0);
    ImGui::SameLine();if(cyui::button(trLabel("Tree").c_str(),folder_view_?cyui::Variant::ghost:cyui::Variant::primary))set_explorer_mode(false);
    ImGui::SameLine();if(cyui::button(trLabel("Folder view").c_str(),folder_view_?cyui::Variant::primary:cyui::Variant::ghost))set_explorer_mode(true);
    ImGui::SameLine();
    const auto scope_path = utf8(r.path(navigation_.current));
    const float tabs_width = cyui::buttonWidth(translated("Space map")) + cyui::buttonWidth(translated("Details")) + cyui::dp(24);
    const float path_width = std::max(cyui::dp(60), ImGui::GetContentRegionAvail().x - tabs_width);
    ImGui::AlignTextToFramePadding();
    cyui::clippedText(ImGui::GetWindowDrawList(), ImGui::GetCursorScreenPos(), path_width, cyui::palette().textDim, scope_path.c_str());
    ImGui::Dummy({path_width, ImGui::GetFrameHeight()}); cyui::tooltip(scope_path.c_str());
    ImGui::SameLine(); cyui::toggleButton(trLabel("Space map").c_str(), &show_map_);
    ImGui::SameLine(); cyui::toggleButton(trLabel("Details").c_str(), &show_details_);
    const float selection_width = cyui::buttonWidth(translated("Force deletion…")) + ImGui::GetFrameHeight()+cyui::dp(14) + cyui::buttonWidth(translated("Actions")) + ImGui::CalcTextSize((std::to_string(selected_nodes_.size()) + " " + tr("selected")).c_str()).x + cyui::dp(30);
    const float folders_width = ImGui::GetFrameHeight() + ImGui::CalcTextSize(translated("Folders only")).x + cyui::dp(24);
    const float filter_width = std::max(cyui::dp(100), ImGui::GetContentRegionAvail().x - folders_width - selection_width);
    if (cyui::searchField("##search", search_.data(), static_cast<int>(search_.size()), translated("Search names..."), filter_width)) { cache_time_ = -1; refresh_cache(r); }
    ImGui::SameLine(); if(ImGui::Checkbox(trLabel("Folders only").c_str(), &show_only_folders_)){selected_nodes_.clear();selection_anchor_=no_node;}
    ImGui::SameLine();if(!filter_build_)selection_bar(r);
    if(!type_filters_.empty()){
        std::string types;std::vector<std::string> ordered(type_filters_.begin(),type_filters_.end());std::sort(ordered.begin(),ordered.end());
        for(const auto& type:ordered){if(!types.empty())types+=", ";types+=type=="(none)"?tr("No extension"):type;}
        if(cyui::button(trLabel("Reset filters").c_str())){reset_filters();refresh_cache(r);}
        ImGui::SameLine();const auto label=tr("Selected file types")+": "+types;
        const auto width=ImGui::GetContentRegionAvail().x;
        cyui::clippedText(ImGui::GetWindowDrawList(),ImGui::GetCursorScreenPos(),width,cyui::palette().info,label.c_str());
        ImGui::Dummy({width,ImGui::GetFrameHeight()});cyui::tooltip((label+"\n"+tr("Filters apply to files. Choose the percentage base below.")).c_str());
    }
    if(filter_build_){
        cyui::textDim("%s",translated("Filtering files..."));
        const float fraction=filter_build_->mask.empty()?1.f:1.f-float(double(filter_build_->remaining)/filter_build_->mask.size());
        cyui::progressBar(fraction,{-1,ImGui::GetTextLineHeight()});return;
    }
    percentage_control(r);
    const float details_width = show_details_ ? std::min(cyui::dp(270), ImGui::GetContentRegionAvail().x * .32f) : 0;
    const float main_width = details_width ? ImGui::GetContentRegionAvail().x - details_width - cyui::dp(10) : 0;
    ImGui::BeginChild("exploration", {main_width, 0}, ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    const float content_height = ImGui::GetContentRegionAvail().y;
    const float map_height = show_map_ ? std::min(cyui::dp(210), content_height * .28f) : 0;
    const float table_height = std::max(ImGui::GetFrameHeight() * 3, content_height - (show_map_ ? map_height + ImGui::GetFrameHeightWithSpacing() + cyui::dp(6) : 0));
    {
    cyui::ScopedVar cell_padding(ImGuiStyleVar_CellPadding, cyui::dp(6, 2));
    cyui::ScopedVar row_padding(ImGuiStyleVar_FramePadding, cyui::dp(6, 2));
    if (ImGui::BeginTable("tree", 6, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_Resizable | ImGuiTableFlags_Sortable | ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingStretchProp, {0, table_height})) {
        ImGui::TableSetupColumn(translated("Name"), ImGuiTableColumnFlags_None, 3.6f, 0);
        ImGui::TableSetupColumn(translated(filtered_sizes()?"Matching size":"Logical size"), ImGuiTableColumnFlags_DefaultSort | ImGuiTableColumnFlags_PreferSortDescending, 1.3f, 1);
        ImGui::TableSetupColumn(translated("Share"), ImGuiTableColumnFlags_PreferSortDescending, 1.1f, 2);
        ImGui::TableSetupColumn(translated("Files"), ImGuiTableColumnFlags_PreferSortDescending, .8f, 3);
        ImGui::TableSetupColumn(translated("Folders"), ImGuiTableColumnFlags_PreferSortDescending, .8f, 4);
        ImGui::TableSetupColumn(translated("Task"), ImGuiTableColumnFlags_NoSort, 1.7f, 5);
        ImGui::TableSetupScrollFreeze(0, 1); ImGui::TableHeadersRow();
        if(reset_scroll_){ImGui::SetScrollY(0);reset_scroll_=false;}
        if (desktop_sort_dirty_) {
            ImGui::TableSetColumnSortDirection(sort_column_,
                sort_descending_ ? ImGuiSortDirection_Descending : ImGuiSortDirection_Ascending, false);
            desktop_sort_dirty_ = false;
        }
        if (auto* specs = ImGui::TableGetSortSpecs(); specs && specs->SpecsDirty && specs->SpecsCount) {
            const auto& sort = specs->Specs[0]; sort_column_ = sort.ColumnUserID; sort_descending_ = sort.SortDirection == ImGuiSortDirection_Descending;
            sorted_.clear(); rows_dirty_=true; specs->SpecsDirty = false;
        }
        if(rows_dirty_ || row_scope_!=navigation_.current || row_folder_filter_!=show_only_folders_ || row_folder_view_!=folder_view_){
            flat_rows_.clear();expanded_.insert(navigation_.current);
            if(folder_view_){
                for(auto id:sorted(r,navigation_.current))if((!show_only_folders_||r.nodes[id].directory)&&(matching_.empty()||(id<matching_.size()&&matching_[id])))flat_rows_.emplace_back(id,0);
            }else{
                const bool filtering = !cached_search_.empty() || !cached_types_.empty();
                explorer_model::visit_tree(navigation_.current, [&](NodeId id, unsigned depth) -> const std::vector<NodeId>* {
                    const auto& node = r.nodes[id];
                    if (show_only_folders_ && !node.directory) return nullptr;
                    if (!matching_.empty() && (id >= matching_.size() || !matching_[id])) return nullptr;
                    flat_rows_.emplace_back(id, depth);
                    if (node.directory && !node.reparse && (filtering || expanded_.count(id))) return &sorted(r,id);
                    return nullptr;
                });
            }
            rows_dirty_=false;row_scope_=navigation_.current;row_folder_filter_=show_only_folders_;row_folder_view_=folder_view_;
        }
        ImGuiListClipper clip;clip.Begin(static_cast<int>(flat_rows_.size()));
        while(clip.Step())for(int i=clip.DisplayStart;i<clip.DisplayEnd;++i){
            const auto row=flat_rows_[static_cast<std::size_t>(i)];tree_row(r,row.first,row.second);
        }
        if(flat_rows_.empty()){ImGui::TableNextRow();ImGui::TableNextColumn();cyui::textDim("%s",translated("No matching items"));}
        ImGui::EndTable();
    }
    }
    if (show_map_) {
        ImGui::AlignTextToFramePadding(); cyui::overline(translated("SPACE MAP"));
        cyui::tooltip(translated("Click to inspect. Double-click a folder to zoom in."));
        ImGui::SameLine(); cyui::alignRight(ImGui::GetFrameHeight());
        if (cyui::iconButton(cyui::icon::close, translated("Hide space map"))) show_map_ = false;
        treemap(r, {ImGui::GetContentRegionAvail().x, std::max(cyui::dp(40), ImGui::GetContentRegionAvail().y)});
    }
    ImGui::EndChild();
    if (details_width) { ImGui::SameLine(0, cyui::dp(10)); ImGui::BeginChild("details", {0, 0}); details(r); ImGui::EndChild(); }
}
void Application::tree_row(const ScanResult& r, NodeId id, unsigned depth) {
    if (id >= r.nodes.size()) return;
    const auto& n = r.nodes[id];
    if (show_only_folders_ && !n.directory) return;
    if (!matching_.empty() && (id >= matching_.size() || !matching_[id])) return;
    ImGui::TableNextRow(0, ImGui::GetFrameHeight()); ImGui::TableNextColumn();
    cyui::ScopedID scope(static_cast<int>(id));
    auto flags = ImGuiTreeNodeFlags_SpanAllColumns | ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick | ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_FramePadding;
    if (folder_view_ || !n.directory || n.reparse || n.children.empty()) flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
    if (selected_nodes_.count(id)) flags |= ImGuiTreeNodeFlags_Selected;
    ImGui::SetNextItemOpen(expanded_.count(id)!=0 || !cached_search_.empty() || !cached_types_.empty());
    const float max_indent = std::max(0.f, ImGui::GetContentRegionAvail().x - cyui::dp(110));
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::min(depth * ImGui::GetTreeNodeToLabelSpacing(), max_indent));
    const auto name = !folder_view_ && depth == 0 ? utf8(r.path(id)) : n.name;
    const auto label = std::string("      ")+name+"###row";
    const auto row_origin=ImGui::GetCursorScreenPos();
    const bool open = ImGui::TreeNodeEx(label.c_str(), flags);
    app_ui::item_icon(ImGui::GetWindowDrawList(),{row_origin.x+ImGui::GetTreeNodeToLabelSpacing(),row_origin.y+(ImGui::GetFrameHeight()-cyui::dp(17))*.5f},n.directory,n.reparse);
    if(!folder_view_&&n.directory&&!n.reparse&&!n.children.empty()&&cached_search_.empty()&&cached_types_.empty()){
        const bool expanded=expanded_.count(id)!=0;
        if(open!=expanded){if(open)expanded_.insert(id);else expanded_.erase(id);rows_dirty_=true;}
    }
    if (ImGui::IsItemClicked()&&!ImGui::IsItemToggledOpen()) select_node(id);
    if(n.directory&&!n.reparse&&ImGui::IsItemHovered()&&ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))pending_folder_=id;
#ifdef CYDSIZE_UI_PREVIEW
    preview_target(("tree:"+utf8(r.path(id))).c_str());
#endif
    if(ImGui::IsItemHovered()&&ImGui::IsMouseReleased(ImGuiMouseButton_Right))context_node_=id;
    cyui::tooltip(name.c_str());
    ImGui::TableNextColumn();
    cyui::textColoured(n.inaccessible ? cyui::palette().warning : n.reparse ? cyui::palette().textFaint : cyui::palette().text, "%s", format_bytes(shown_bytes(r,id)).c_str());
    ImGui::TableNextColumn();
    const double fraction = percentage(r,id,row_scope_);
    app_ui::share_bar(fraction,selected_nodes_.count(id)?cyui::palette().accent:cyui::categorical(static_cast<int>(id%12)));
    ImGui::TableNextColumn(); if (n.directory) cyui::textDim("%s", number(n.files).c_str());
    ImGui::TableNextColumn(); if (n.directory) cyui::textDim("%s", number(n.folders).c_str());
    ImGui::TableNextColumn();task_badge(task_for_node(r,id));
}
void Application::treemap(const ScanResult& r, ImVec2 size) {
    if(map_scope_!=navigation_.current){
        map_ids_.clear();long double total=0;
        for(auto id:r.nodes[navigation_.current].children)if(shown_bytes(r,id)&& (matching_.empty()||(id<matching_.size()&&matching_[id]))){map_ids_.push_back(id);total+=shown_bytes(r,id);}
        const auto count=std::min<std::size_t>(128,map_ids_.size());
        std::partial_sort(map_ids_.begin(),map_ids_.begin()+count,map_ids_.end(),[&](auto a,auto b){return shown_bytes(r,a)>shown_bytes(r,b);});
        const bool grouped=map_ids_.size()>count;map_ids_.resize(count);
        map_prefix_.assign(1,0);
        for(auto id:map_ids_)map_prefix_.push_back(map_prefix_.back()+shown_bytes(r,id));
        if(grouped){map_ids_.push_back(no_node);map_prefix_.push_back(total);}
        map_scope_=navigation_.current;
    }
    const auto& ids=map_ids_;const auto& prefix=map_prefix_;
    if (ids.empty()) { cyui::emptyState(translated("No file data yet"), translated("Empty folders and skipped links have no area on the map.")); return; }
    const auto origin = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##treemap", size); const bool hovered = ImGui::IsItemHovered();
    const auto mouse = ImGui::GetIO().MousePos; auto* draw = ImGui::GetWindowDrawList();
    NodeId hovered_node = no_node;
    draw->PushClipRect(origin, {origin.x+size.x, origin.y+size.y}, true);
    std::function<void(std::size_t,std::size_t,ImVec2,ImVec2,unsigned)> layout;
    layout = [&](std::size_t first, std::size_t last, ImVec2 min, ImVec2 max, unsigned depth) {
        if (first >= last || max.x - min.x < cyui::dp(1) || max.y - min.y < cyui::dp(1)) return;
        if (last - first == 1 || depth > 48) {
            const auto id = ids[first];
            const auto name=id==no_node?tr("Other entries"):r.nodes[id].name;
            const auto bytes=static_cast<std::uint64_t>(prefix[first+1]-prefix[first]);
            const ImVec2 a{min.x+cyui::dp(1), min.y+cyui::dp(1)}, b{max.x-cyui::dp(1), max.y-cyui::dp(1)};
#ifdef CYDSIZE_UI_PREVIEW
            if(id!=no_node)preview_targets_["map:"+utf8(r.path(id))]={(min.x+max.x)*.5f,(min.y+max.y)*.5f};
#endif
            const bool hit = hovered && mouse.x >= min.x && mouse.x < max.x && mouse.y >= min.y && mouse.y < max.y;
            if (hit && id!=no_node) hovered_node = id;
            const auto color = cyui::categorical(static_cast<int>(id % 12));
            const auto fill=cyui::mix(cyui::palette().bg1,color,hit?.8f:.58f);
            const auto foreground=app_ui::text_on(fill);
            draw->AddRectFilled(a,b,fill,cyui::dp(3));
            if (selected_nodes_.count(id)) draw->AddRect(a,b,cyui::palette().accent,cyui::dp(3),0,cyui::dp(2));
            if(id!=no_node)if(const auto*task=task_for_node(r,id);task&&trash_pending(*task))
                draw->AddRectFilled(a,{b.x,a.y+cyui::dp(4)},cyui::palette().warning);
            if (b.x - a.x > cyui::dp(65) && b.y - a.y > ImGui::GetTextLineHeight() * 2.6f) {
                cyui::clippedText(draw,{a.x+cyui::dp(10),a.y+cyui::dp(9)},b.x-a.x-cyui::dp(20),foreground,name.c_str());
                cyui::clippedText(draw,{a.x+cyui::dp(10),a.y+cyui::dp(11)+ImGui::GetTextLineHeight()},b.x-a.x-cyui::dp(20),foreground,format_bytes(bytes).c_str());
            }
            return;
        }
        const auto sum = prefix[last] - prefix[first]; const auto half = prefix[first] + sum * .5L;
        auto middle = static_cast<std::size_t>(std::lower_bound(prefix.begin()+first+1,prefix.begin()+last,half)-prefix.begin());
        middle = std::clamp(middle, first+1, last-1);
        const float ratio = static_cast<float>((prefix[middle]-prefix[first])/sum);
        if (max.x-min.x >= max.y-min.y) {
            const float cut = min.x+(max.x-min.x)*ratio;
            layout(first,middle,min,{cut,max.y},depth+1); layout(middle,last,{cut,min.y},max,depth+1);
        } else {
            const float cut = min.y+(max.y-min.y)*ratio;
            layout(first,middle,min,{max.x,cut},depth+1); layout(middle,last,{min.x,cut},max,depth+1);
        }
    };
    layout(0,ids.size(),origin,{origin.x+size.x,origin.y+size.y},0); draw->PopClipRect();
    if (hovered_node != no_node) {
        const auto& node = r.nodes[hovered_node];
        ImGui::BeginTooltip(); ImGui::TextUnformatted(node.name.c_str()); cyui::textDim("%s",format_bytes(node.bytes).c_str()); ImGui::EndTooltip();
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) select_node(hovered_node);
        if (node.directory && !node.reparse && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) pending_folder_=hovered_node;
        if(ImGui::IsMouseReleased(ImGuiMouseButton_Right))context_node_=hovered_node;
    }
}
void Application::details(const ScanResult& r) {
    const auto& node = r.nodes[selected_];
    if (cyui::beginCard("selection", nullptr)) {
        ImGui::AlignTextToFramePadding(); cyui::overline(translated("SELECTION"));
        ImGui::SameLine(); cyui::alignRight(ImGui::GetFrameHeight());
        if (cyui::iconButton(cyui::icon::close, translated("Hide details"))) show_details_ = false;
        cyui::space(4);
        if(selected_nodes_.size()>1)cyui::textDim("%zu %s",selected_nodes_.size(),translated("selected"));
        task_badge(task_for_node(r,selected_));
        app_ui::badge(translated(node.reparse ? "Link skipped" : node.directory ? "Folder" : "File"), node.reparse ? cyui::Tone::warning : cyui::Tone::info);
        cyui::space(8); ImGui::TextWrapped("%s",node.name.c_str()); cyui::heading(format_bytes(node.bytes).c_str(),1);
        const double fraction = percentage(r,selected_,navigation_.current);
        cyui::textDim("%.1f%% %s",fraction*100,translated(percentage_base_==2?"of scan total":"of current folder"));
        if(filtered_sizes())cyui::textDim("%s: %s",translated("Matching size"),format_bytes(shown_bytes(r,selected_)).c_str());
        if(cyui::button(trLabel("Windows properties").c_str(),cyui::Variant::secondary,{-1,0}))pending_properties_=r.path(selected_);
        cyui::divider(); text_readonly("##selectedpath",utf8(r.path(selected_)),{ImGui::GetContentRegionAvail().x,cyui::dp(80)});
        if (cyui::button(trLabel("Copy path").c_str(),cyui::Variant::secondary,{-1,0})) { ImGui::SetClipboardText(utf8(r.path(selected_)).c_str()); cyui::notify(translated("Copied")); }
        if (cyui::button(trLabel("Show in Explorer").c_str(),cyui::Variant::secondary,{-1,0}))
            if (!platform::reveal(r.path(selected_))) cyui::notify(translated("Could not open Explorer"),cyui::Tone::warning);
        if (node.directory && !node.reparse && cyui::button(trLabel("Explore this folder").c_str(),cyui::Variant::outline,{-1,0})) pending_folder_ = selected_;
        if (node.inaccessible) app_ui::badge(translated("Access issue"),cyui::Tone::warning);
        if (node.directory && cyui::beginProperties("counts",90)) {
            cyui::property(translated("Files")); ImGui::TextUnformatted(number(node.files).c_str());
            cyui::property(translated("Folders")); ImGui::TextUnformatted(number(node.folders).c_str()); cyui::endProperties();
        }
    } cyui::endCard();
    cyui::space(12);
    ImGui::PushTextWrapPos(0); cyui::textFaint("%s",translated("Sizes are logical bytes. Compression, sparse files and hard links can differ from physical disk usage.")); ImGui::PopTextWrapPos();
}
void Application::largest(const ScanResult& r) {
    largest_order_=largest_files(r,200);
    const auto& ids=largest_order_;
    cyui::textDim("%s",translated("The 200 largest files in this scan")); ImGui::SameLine(); selection_bar(r);
    if (ids.empty()) { cyui::emptyState(translated("No files yet"),translated("Start a scan to find your largest files.")); return; }
    if (ImGui::BeginTable("largest",4,ImGuiTableFlags_RowBg | ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerH,{0,0})) {
        ImGui::TableSetupColumn(translated("Name"),ImGuiTableColumnFlags_WidthStretch,2);
        ImGui::TableSetupColumn(translated("Logical size"),ImGuiTableColumnFlags_WidthFixed,cyui::dp(120));
        ImGui::TableSetupColumn(translated("Path"),ImGuiTableColumnFlags_WidthStretch,3);
        ImGui::TableSetupColumn(translated("Task"),ImGuiTableColumnFlags_WidthFixed,cyui::dp(165));
        ImGui::TableSetupScrollFreeze(0,1); ImGui::TableHeadersRow();
        ImGuiListClipper clip; clip.Begin(static_cast<int>(ids.size()));
        while (clip.Step()) for (int i=clip.DisplayStart;i<clip.DisplayEnd;++i) {
            const auto id=ids[static_cast<std::size_t>(i)]; const auto& node=r.nodes[id];
            cyui::ScopedID unique(static_cast<int>(id));
            ImGui::TableNextRow(0,ImGui::GetFrameHeight()); ImGui::TableNextColumn();
            if (ImGui::Selectable(node.name.c_str(),selected_nodes_.count(id)!=0,ImGuiSelectableFlags_SpanAllColumns|ImGuiSelectableFlags_AllowDoubleClick)) {
                select_node(id); if (ImGui::IsMouseDoubleClicked(0)) { pending_folder_=node.parent;set_page(0); }
            }
#ifdef CYDSIZE_UI_PREVIEW
            preview_target(("largest:"+utf8(r.path(id))).c_str());
#endif
            if(ImGui::IsItemHovered()&&ImGui::IsMouseReleased(ImGuiMouseButton_Right))context_node_=id;
            ImGui::TableNextColumn(); ImGui::TextUnformatted(format_bytes(node.bytes).c_str());
            ImGui::TableNextColumn(); cyui::textDim("%s",utf8(r.path(id)).c_str());
            ImGui::TableNextColumn();task_badge(task_for_node(r,id));
        } ImGui::EndTable();
    }
}
void Application::extensions(const ScanResult& r) {
    cyui::heading(translated("File types"));
    const float controls=cyui::buttonWidth(translated("Reset filters"))+cyui::buttonWidth(translated("Show files"))+cyui::dp(24);
    cyui::searchField("##type-search",type_search_.data(),static_cast<int>(type_search_.size()),translated("Search file types..."),std::max(cyui::dp(100),ImGui::GetContentRegionAvail().x-controls));
    ImGui::SameLine();if(cyui::button(trLabel("Reset filters").c_str()))reset_filters();
    ImGui::SameLine();if(cyui::button(trLabel("Show files").c_str())){pending_folder_=0;set_page(0);show_only_folders_=false;search_[0]=0;}
    cyui::textFaint("%s",translated("Double-click a type to show its files. Check several types to combine them."));
    if(!type_filters_.empty())cyui::textDim("%s: %zu",translated("Selected file types"),type_filters_.size());
    std::vector<std::pair<std::string,Extension>> rows;
    const auto needle=lowercase(type_search_.data());
    for(const auto& row:r.extensions)if(needle.empty()||lowercase(row.first=="(none)"?tr("No extension"):row.first).find(needle)!=std::string::npos)rows.push_back(row);
    std::sort(rows.begin(),rows.end(),[](const auto&a,const auto&b){return a.second.bytes!=b.second.bytes?a.second.bytes>b.second.bytes:a.first<b.first;});
    if(rows.empty()){cyui::textDim("%s",translated("No matching items"));return;}
    if(ImGui::BeginTable("extensions",5,ImGuiTableFlags_RowBg|ImGuiTableFlags_ScrollY|ImGuiTableFlags_BordersInnerH|ImGuiTableFlags_Resizable,{0,0})){
        ImGui::TableSetupColumn("##select",ImGuiTableColumnFlags_WidthFixed,ImGui::GetFrameHeight());
        ImGui::TableSetupColumn(translated("Extension"));ImGui::TableSetupColumn(translated("Logical size"));ImGui::TableSetupColumn(translated("Files"));ImGui::TableSetupColumn(translated("Share"));
        ImGui::TableSetupScrollFreeze(0,1);ImGui::TableHeadersRow();
        ImGuiListClipper clip;clip.Begin(static_cast<int>(rows.size()));
        while(clip.Step())for(int i=clip.DisplayStart;i<clip.DisplayEnd;++i){
            const auto& row=rows[static_cast<std::size_t>(i)];cyui::ScopedID row_id(row.first.c_str());
            ImGui::TableNextRow(0,ImGui::GetFrameHeight());ImGui::TableNextColumn();
            bool checked=type_filters_.count(row.first)!=0;
            if(ImGui::Checkbox("##selected",&checked)){if(checked)type_filters_.insert(row.first);else type_filters_.erase(row.first);}
            ImGui::TableNextColumn();
            cyui::colourChip("##type",cyui::categorical(i),cyui::dp(8,8));ImGui::SameLine();
            const auto label=row.first=="(none)"?tr("No extension"):row.first;
            if(ImGui::Selectable(label.c_str(),checked,ImGuiSelectableFlags_AllowDoubleClick)){
                if(ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)){
                    type_filters_.insert(row.first);show_only_folders_=false;search_[0]=0;pending_folder_=0;set_page(0);
                }else{if(checked)type_filters_.erase(row.first);else type_filters_.insert(row.first);}
            }
            ImGui::TableNextColumn();ImGui::TextUnformatted(format_bytes(row.second.bytes).c_str());ImGui::TableNextColumn();cyui::textDim("%s",number(row.second.files).c_str());
            ImGui::TableNextColumn();const float fraction=r.nodes[0].bytes?static_cast<float>(double(row.second.bytes)/r.nodes[0].bytes):0;
            app_ui::share_bar(fraction,checked?cyui::palette().accent:cyui::palette().info);
        }ImGui::EndTable();
    }
}
void Application::issues(const ScanResult& r) {
    cyui::heading(translated("Scan issues"));cyui::textDim("%s: %s  /  %s: %s",translated("Scan errors"),number(r.issue_count).c_str(),translated("Skipped links"),number(r.skipped_links).c_str());
    cyui::callout(cyui::Tone::info,translated("Some Windows folders remain protected even with administrator rights. Reparse points are skipped to avoid loops."));
    if(r.issues.empty()){cyui::emptyState(translated("No issues found"),translated("All enumerated folders were readable."),cyui::icon::check);return;}
    std::string text;
    std::vector<const Issue*> denied;
    for(const auto& issue:r.issues)if(issue.code==ERROR_ACCESS_DENIED||issue.code==ERROR_PRIVILEGE_NOT_HELD)denied.push_back(&issue);
    if(!denied.empty()){
        if(std::none_of(denied.begin(),denied.end(),[&](const auto* item){return item->path==access_issue_;}))access_issue_=denied.front()->path;
        ImGui::SetNextItemWidth(std::max(cyui::dp(120),ImGui::GetContentRegionAvail().x-cyui::buttonWidth(translated("Recover my access…"))-cyui::dp(56)));
        if(ImGui::BeginCombo("##access_path",access_issue_.c_str())){
            for(const auto* item:denied)if(ImGui::Selectable(item->path.c_str(),item->path==access_issue_))access_issue_=item->path;
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        if(cyui::iconTextButton(cyui::icon::lock,translated("Recover my access…"),cyui::Variant::primary))
            review_access(from_utf8(access_issue_));
    }
    for(const auto& issue:r.issues)text+=issue.path+"\n["+std::to_string(issue.code)+"] "+issue.message+"\n\n";
    text_readonly("##issue_log",text,{-1,ImGui::GetContentRegionAvail().y});
}
void Application::options() {
    ImGui::BeginChild("options_scroll",{0,0});
    bool changed=false;
    if(cyui::beginSection(translated("Appearance"))){
        if(cyui::beginProperties("appearance",160)){
            cyui::property(translated("Language"));int language=language_=="fr"?1:0;const char* languages[]={"English","Français"};
            if(cyui::combo("##language",&language,languages,2,-1)){set_language(language?"fr":"en");changed=true;}
            cyui::property(translated("Theme"));const char* keys[]={"navy","mid-grey","light-grey","amber-night","violet"};int current=0;
            const char* theme_names[]={translated("Navy"),translated("Mid grey"),translated("Light grey"),translated("Amber night"),translated("Violet")};
            for(int i=0;i<5;++i)if(theme_==keys[i])current=i;
            if(cyui::combo("##theme",&current,theme_names,5,-1)){set_theme(keys[current]);changed=true;}
            cyui::property(translated("Text size"));if(cyui::sliderBar("##font",&text_scale_,.8f,1.4f,"%.2fx",-1)){ImGui::GetStyle().FontScaleMain=text_scale_;changed=true;}
            cyui::endProperties();
        }cyui::endSection();
    }
    if(cyui::beginSection(translated("Scan settings"))){
        if(ImGui::Checkbox(trLabel("Automatic scan threads").c_str(),&automatic_scan_threads_))changed=true;
        ImGui::PushTextWrapPos(0);cyui::textDim("%s",translated("Adjusts scan parallelism to your disk automatically. Turn this off to choose the number of threads."));ImGui::PopTextWrapPos();
        if(cyui::beginProperties("scan_settings",160)){
            if(!automatic_scan_threads_){cyui::property(translated("Scan threads"));int threads=static_cast<int>(scan_options_.threads);
                if(ImGui::SliderInt("##threads",&threads,1,8)){scan_options_.threads=static_cast<unsigned>(threads);changed=true;}}
            cyui::property(translated("Node limit"));int limit=static_cast<int>(scan_options_.max_nodes);
            if(ImGui::InputInt("##nodes",&limit,100000,1000000)){scan_options_.max_nodes=static_cast<std::uint32_t>(std::clamp(limit,1000,100000000));changed=true;}
            cyui::endProperties();
        }cyui::textFaint("%s",translated("Applies to the next scan."));cyui::endSection();
    }
    if(cyui::beginSection(translated("Scan configuration"))){
        if(cyui::button(trLabel("Save configuration").c_str()))save_configuration();ImGui::SameLine();
        if(cyui::button(trLabel("Load configuration").c_str()))load_configuration();
        cyui::textFaint("%s",translated("Loading a configuration does not start a scan."));cyui::endSection();
    }
    if(cyui::beginSection(translated("Windows Explorer"))){
        const bool installed=platform::explorer_menu_installed();
        {cyui::ScopedDisabled disabled(capture_);
        if(cyui::button(trLabel(installed?"Remove Explorer context menu":"Add Explorer context menu").c_str())){
            try{platform::set_explorer_menu(!installed);cyui::notify(translated(installed?"Explorer context menu removed":"Explorer context menu added"),cyui::Tone::success);}
            catch(const std::exception& error){cyui::notify(translated(error.what()),cyui::Tone::error);}
        }}
        ImGui::PushTextWrapPos(0);cyui::textFaint("%s",translated("CyDSize get starts a scan from a folder, drive or folder background. On Windows 11, use Show more options."));ImGui::PopTextWrapPos();cyui::endSection();
    }
    updates_.draw();
    if(cyui::beginSection(translated("Licenses"))){
        ImGui::TextUnformatted("CyDSize 0.2.13 - GPL-3.0-only\nCopyright (C) 2026 CyDSize contributors");
        ImGui::PushTextWrapPos(0);cyui::textDim("%s",translated("You may redistribute and modify CyDSize under GPLv3. This software comes with no warranty."));ImGui::PopTextWrapPos();
        if(cyui::button(trLabel("Open application license").c_str()))ShellExecuteW(window_,L"open",(platform::executable_directory()/L"licenses"/L"CyDSize-GPL-3.0.txt").c_str(),nullptr,nullptr,SW_SHOWNORMAL);
        cyui::space(8);
        if(cyui::button(trLabel("Open license folder").c_str()))platform::reveal(platform::executable_directory()/L"licenses");
        cyui::endSection();
    }
    cyui::space(10);ImGui::PushTextWrapPos(0);cyui::textFaint("%s",translated("Preferences are saved automatically beside the application in data/preferences.json."));ImGui::PopTextWrapPos();
    if(changed&&!capture_)save_preferences();
    ImGui::EndChild();
}
void Application::integration() {
    ImGui::BeginChild("integration-scroll",{0,0});
    desktop_controls();
    assistant_settings();
    ImGui::PushTextWrapPos(0);cyui::textDim("%s",translated("CyDSize exposes the same native scanner through the chat, CLI and MCP server."));ImGui::PopTextWrapPos();
    cyui::space(12);cyui::heading(translated("MCP client configuration"));
    auto base=platform::executable_directory();
    nlohmann::json config={{"mcpServers",{{"cydsize",{{"command",utf8(base/L"cydsize-cli.exe")},{"args",{"mcp"}}}}}}};
    const auto text=config.dump(2);text_readonly("##mcp_config",text,{-1,cyui::dp(270)});
    if(cyui::button(trLabel("Copy configuration").c_str())){ImGui::SetClipboardText(text.c_str());cyui::notify(translated("Copied"));}
    ImGui::SameLine();if(cyui::button(trLabel("Integration guide").c_str()))help("automation");
    cyui::space(16);cyui::sectionTitle("C++ SDK");
    text_readonly("##cpp_example","cydsize::Scanner scanner;\nscanner.start(L\"D:\\\\\");\nscanner.wait();\nauto result = scanner.snapshot();\ncydsize::write_json(result, L\"report.json\");",{-1,cyui::dp(130)});
    ImGui::EndChild();
}
std::optional<std::filesystem::path> Application::export_report(bool json, std::filesystem::path output) {
    const bool direct = !output.empty();
    if(scanner_.running()){
        if(direct)throw cymcp::Error("Busy","Wait for the active scan before exporting");
        cyui::notify(translated("Scanning"),cyui::Tone::info);return std::nullopt;
    }
    bool available=false;scanner_.visit([&](const auto&r){available=!r.nodes.empty();});
    if(!available){
        if(direct)throw cymcp::Error("InvalidState","Start a scan before exporting");
        return std::nullopt;
    }
    if(!direct)output=platform::choose_file(window_,true,json?L"JSON (*.json)\0*.json\0\0":L"CSV (*.csv)\0*.csv\0\0",json?L"json":L"csv");
    if(output.empty())return std::nullopt;
    try{scanner_.visit([&](const auto&r){if(json)write_json(r,output);else write_csv(r,output);});cyui::notify(translated("Export saved"),cyui::Tone::success);return output;}
    catch(const std::exception&e){if(direct)throw cymcp::Error("FileError",e.what());cyui::notify(translated(e.what()),cyui::Tone::error);return std::nullopt;}
}
std::filesystem::path Application::preferences_path() const {
#ifdef CYDSIZE_UI_PREVIEW
    return preview_data_ / L"preferences.json";
#else
    return platform::executable_directory() / L"data" / L"preferences.json";
#endif
}
void Application::save_preferences() {
    try{const auto file=preferences_path();std::filesystem::create_directories(file.parent_path());
        nlohmann::json value={{"schemaVersion",1},{"language",language_},{"theme",theme_},{"textScale",text_scale_},{"path",path_.data()},{"threads",scan_options_.threads},{"automaticScanThreads",automatic_scan_threads_},{"maxNodes",scan_options_.max_nodes},{"defaultMaxNodes",default_max_nodes},{"showMap",show_map_},{"showDetails",show_details_},{"viewMode",folder_view_?"folder":"tree"},{"percentageBase",percentage_base_}};
        value["mcpAccessProfile"] = desktop_profile_key();
        auto temporary=file;temporary+=L"."+std::to_wstring(GetCurrentProcessId())+L".tmp";std::ofstream stream(temporary);stream<<value.dump(2);stream.close();
        if(!stream)throw std::runtime_error("Cannot save preferences");
        if(!MoveFileExW(temporary.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("Cannot replace preferences");
    }catch(const std::exception&e){if(ImGui::GetCurrentContext())cyui::notify(translated(e.what()),cyui::Tone::warning);}
}
void Application::load_preferences() {
    try{const auto settings_file=preferences_path();std::ifstream file(settings_file);
        if(!file){preferences_ready_=!std::filesystem::exists(settings_file);return;}
        auto value=nlohmann::json::parse(file);
        if (const auto profile = value.find("mcpAccessProfile");
            profile != value.end() && !profile->is_null() && *profile != "") {
            desktop_profile_ = cymcp::LocalAccessProfile::protected_access;
            for (const auto& option : desktop_profiles)
                if (*profile == option.key) desktop_profile_ = option.profile;
        }
        language_=value.value("language",std::string("en"));if(language_!="en"&&language_!="fr")language_="en";
        theme_=value.value("theme",std::string("navy"));const std::string themes="|navy|mid-grey|light-grey|amber-night|violet|";
        if(themes.find("|"+theme_+"|")==std::string::npos)theme_="navy";
        text_scale_=std::clamp(value.value("textScale",1.0f),.8f,1.4f);
        show_map_=value.value("showMap",false);show_details_=value.value("showDetails",false);
        folder_view_=value.value("viewMode",std::string("tree"))=="folder";
        percentage_base_=std::clamp(value.value("percentageBase",0),0,2);
        scan_options_.threads=std::clamp(value.value("threads",2u),1u,8u);
        automatic_scan_threads_=value.value("automaticScanThreads",scan_options_.threads==2);
        auto limit=value.value("maxNodes",default_max_nodes);
        const auto previous_default=value.value("defaultMaxNodes",8'000'000u);
        if(limit==previous_default&&previous_default<default_max_nodes)limit=default_max_nodes;
        scan_options_.max_nodes=std::clamp(limit,1000u,100000000u);
        const auto path=value.value("path",std::string());if(path.size()<path_.size())strcpy_s(path_.data(),path_.size(),path.c_str());
    }catch(...){preferences_ready_=false;language_="en";theme_="navy";}
}
std::optional<std::filesystem::path> Application::save_configuration(std::filesystem::path output) {
    const bool direct = !output.empty();
    if(!direct)output=platform::choose_file(window_,true,L"JSON (*.json)\0*.json\0\0",L"json");
    if(output.empty())return std::nullopt;
    try{nlohmann::json value={{"schemaVersion",1},{"application","CyDSize"},{"path",path_.data()},{"threads",scan_options_.threads},{"automaticScanThreads",automatic_scan_threads_},{"maxNodes",scan_options_.max_nodes}};
        std::ofstream file(output);file<<value.dump(2);file.flush();if(!file)throw std::runtime_error("Cannot save configuration");cyui::notify(translated("Configuration saved"),cyui::Tone::success);return output;
    }catch(const std::exception&e){if(direct)throw cymcp::Error("FileError",e.what());cyui::notify(translated(e.what()),cyui::Tone::error);return std::nullopt;}
}
std::optional<std::filesystem::path> Application::load_configuration(std::filesystem::path input) {
    const bool direct = !input.empty();
    if(!direct)input=platform::choose_file(window_,false,L"JSON (*.json)\0*.json\0\0",L"json");
    if(input.empty())return std::nullopt;
    try{std::ifstream file(input);const auto value=nlohmann::json::parse(file);
        if(value.at("schemaVersion")!=1||value.at("application")!="CyDSize")throw std::runtime_error("Unsupported configuration");
        const auto path=value.at("path").get<std::string>();const auto threads=value.at("threads").get<int>();const auto nodes=value.at("maxNodes").get<std::int64_t>();
        const auto automatic=value.value("automaticScanThreads",false);
        if(path.size()>=path_.size()||path.find('\0')!=std::string::npos||threads<1||threads>8||nodes<1000||nodes>100000000)throw std::runtime_error("Invalid configuration values");
        strcpy_s(path_.data(),path_.size(),path.c_str());scan_options_.threads=static_cast<unsigned>(threads);scan_options_.max_nodes=static_cast<std::uint32_t>(nodes);
        automatic_scan_threads_=automatic;
        if(!capture_)save_preferences();cyui::notify(translated("Configuration loaded"),cyui::Tone::success);return input;
    }catch(const std::exception&e){if(direct)throw cymcp::Error("InvalidConfiguration",e.what());cyui::notify(translated(e.what()),cyui::Tone::error);return std::nullopt;}
}

#ifdef CYDSIZE_UI_PREVIEW
void Application::preview_target(const char* key){const auto a=ImGui::GetItemRectMin(),b=ImGui::GetItemRectMax();preview_targets_[key]={(a.x+b.x)*.5f,(a.y+b.y)*.5f};}
void Application::preview_input(){
    if(preview_step_>=preview_steps_.size())return;
    const auto& step=preview_steps_[preview_step_];
    if(step.contains("gate")&&!std::filesystem::exists(preview_data_/from_utf8(step.at("gate"))))return;
    if(step.value("ctrl",false)){
        if(preview_phase_==2)ImGui::GetIO().AddKeyEvent(ImGuiMod_Ctrl,true);
        if(preview_phase_==6)ImGui::GetIO().AddKeyEvent(ImGuiMod_Ctrl,false);
    }
    if(preview_phase_>=6){if(++preview_phase_>=18){preview_phase_=0;++preview_step_;}return;}
    const auto found=preview_targets_.find(step.at("target").get<std::string>());
    if(found==preview_targets_.end())return;
    auto& io=ImGui::GetIO();io.AddMousePosEvent(found->second.x,found->second.y);
    if(preview_phase_==3)io.AddMouseButtonEvent(step.value("button",0),true);
    if(preview_phase_==5)io.AddMouseButtonEvent(step.value("button",0),false);
    if(++preview_phase_>=18){preview_phase_=0;++preview_step_;}
}
nlohmann::json Application::preview_diagnostics() {
    nlohmann::json value={{"theme",theme_},{"percentageBase",percentage_base_},{"assistantWindow",assistant_window_},{"assistantConfigured",assistant_->configured()},
        {"assistantProviders",assistant_->providers.size()},{"assistantProvider",assistant_->provider},{"assistantState",assistant_->state},{"assistantError",assistant_->error},{"assistantAnswer",assistant_->answer},
        {"assistantDetectionFrames",preview_detection_frames_},{"assistantConcurrentScanFrames",preview_concurrent_frames_},
        {"assistantStreamedFrames",preview_streamed_frames_}};
    if(access_){
        value["accessRoot"]=utf8(access_->root);
        if(access_->plan)value["accessCount"]=access_->plan->items.size();
        value["accessError"]=access_->failure;
    }
    value["recycleClicks"]=preview_clicks_;value["unresolvedCount"]=unresolved_.size();value["confirmingResolution"]=!resolution_targets_.empty();value["taskMessage"]=task_message_;value["taskPaused"]=trash_view_.paused;value["inputSteps"]=preview_step_;value["tasks"]=nlohmann::json::array();
    for(const auto& task:trash_view_.entries)value["tasks"].push_back({{"id",task.id},{"state",cydsize::trash_state_name(task.state)},{"inBin",task.in_bin},{"localBin",task.local_bin},{"action",task.action==cydsize::TrashAction::restore?"restore":"recycle"},{"error",task.error}});
    double text_contrast=21,map_contrast=21,semantic_contrast=21;const auto& palette=cyui::palette();
    for(auto text:{palette.text,palette.textDim,palette.textFaint})for(auto bg:{palette.bg0,palette.bg1,palette.bg2,palette.bg3,palette.bg4,palette.bg5})text_contrast=std::min(text_contrast,app_ui::contrast(text,bg));
    for(int id=0;id<128;++id)for(float opacity:{.58f,.8f}){const auto fill=cyui::mix(palette.bg1,cyui::categorical(id%12),opacity);map_contrast=std::min(map_contrast,app_ui::contrast(app_ui::text_on(fill),fill));}
    for(auto color:{palette.accent,palette.success,palette.warning,palette.error,palette.info})for(auto bg:{palette.bg0,palette.bg1,palette.bg2,palette.bg3,palette.bg4,palette.bg5}){
        semantic_contrast=std::min(semantic_contrast,app_ui::contrast(color,bg));
        const auto fill=app_ui::badge_background(color);semantic_contrast=std::min(semantic_contrast,app_ui::contrast(app_ui::text_on(fill),fill));
    }
    value["minTextContrast"]=text_contrast;value["minMapContrast"]=map_contrast;value["minSemanticContrast"]=semantic_contrast;
    scanner_.visit([&](const auto& result){
        if(result.nodes.empty())return;
        if(!preview_steps_.empty()&&preview_steps_.back().value("inspectRecycle",false)){
            value["selectedCount"]=selected_nodes_.size();
            value["recycleTargets"]=nlohmann::json::array();
            // Inspect the real action at capture completion. Never submit the requests.
            recycle_selection(result);
            for(const auto& request:pending_recycles_)value["recycleTargets"].push_back(cydsize::utf8(request.path));
            pending_recycles_.clear();
        }
        value["scanSeconds"]=result.elapsed_seconds;value["scanThreads"]=result.worker_threads;value["scanFiles"]=result.nodes[0].files;value["scanFolders"]=result.nodes[0].folders;value["scanBytes"]=result.nodes[0].bytes;
        value["denominator"]=shown_bytes(result,percentage_base_==2?0:navigation_.current);
        value["folder"]=cydsize::utf8(result.path(navigation_.current));value["filtered"]=filtered_sizes();value["rows"]=nlohmann::json::array();
        for(const auto& row:flat_rows_){if(value["rows"].size()>=100)break;const auto id=row.first;value["rows"].push_back({{"name",result.nodes[id].name},{"directory",result.nodes[id].directory},{"bytes",shown_bytes(result,id)},{"share",percentage(result,id,navigation_.current)},{"selected",selected_nodes_.count(id)!=0}});}
    });return value;
}
#endif
