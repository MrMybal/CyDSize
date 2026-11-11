#include "app.hpp"
#include "platform.hpp"
#include "localization.hpp"
#include <cyui/Core.h>
#include <imgui_impl_win32.h>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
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
        {"Node limit", "Limite d’éléments"}, {"Applies to the next scan.", "S’applique à la prochaine analyse."},
        {"Preferences are saved automatically beside the application in data/preferences.json.", "Les préférences sont enregistrées automatiquement dans data/preferences.json à côté de l’application."},
        {"Scan configuration", "Configuration d’analyse"}, {"Save configuration", "Enregistrer la configuration"},
        {"Load configuration", "Charger une configuration"}, {"Loading a configuration does not start a scan.", "Le chargement d’une configuration ne démarre pas d’analyse."},
        {"Licenses", "Licences"}, {"Open license folder", "Ouvrir le dossier des licences"},
        {"Automate your scans", "Automatisez vos analyses"},
        {"CyDSize exposes the same native scanner through its C++ SDK, Python SDK, CLI and CyToolsCore MCP server.", "CyDSize expose son moteur natif via un SDK C++, un SDK Python, une CLI et un serveur MCP CyToolsCore."},
        {"MCP client configuration", "Configuration du client MCP"}, {"Copy configuration", "Copier la configuration"},
        {"Integration guide", "Guide d’intégration"}, {"Copied", "Copié"}, {"Export saved", "Export enregistré"},
        {"Configuration saved", "Configuration enregistrée"}, {"Configuration loaded", "Configuration chargée"},
        {"Scan finished", "Analyse terminée"}, {"Scan cancelled", "Analyse annulée"},
        {"Could not open documentation", "Impossible d’ouvrir la documentation"},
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
Application::Application(HWND window, bool capture, const std::filesystem::path& history_directory) : window_(window), capture_(capture), drives_(drives()) {
    register_language();
    if (!capture) load_preferences();
    cyui::Config config; config.themeKey = theme_.c_str(); config.density = cyui::Density::comfortable;
    config.dpiScale = capture ? 1.0f : ImGui_ImplWin32_GetDpiScaleForHwnd(window);
    cyui::apply(config); cyui::setLocale(language_.c_str()); cyui::loadFonts();
    set_language(language_);
    ImGui::GetStyle().FontScaleMain = text_scale_;
    if (path_[0] == 0 && !drives_.empty()) strcpy_s(path_.data(), path_.size(), drives_[0].path.c_str());
    trash_=std::make_unique<TrashQueue>(history_directory.empty()?platform::executable_directory()/L"data"/(capture?L"capture-trash":L"trash"):history_directory);
}
Application::~Application() { if (!capture_) save_preferences(); }
void Application::set_theme(const std::string& theme) { theme_ = theme; cyui::setTheme(theme_.c_str()); ImGui::GetStyle().FontScaleMain = text_scale_; }
void Application::set_language(const std::string& locale) {
    language_ = locale == "fr" ? "fr" : "en"; cyui::setLocale(language_.c_str());
    const auto title = "CyDSize - " + tr("Disk space analyzer");
    SetWindowTextW(window_, from_utf8(title).c_str());
}
void Application::scan(const std::filesystem::path& path) {
    try {
        scanner_.start(path, scan_options_); was_running_ = true; selected_ = scope_ = 0; search_[0] = 0;
        sorted_.clear(); expanded_.clear(); expanded_.insert(0); rows_dirty_=true; map_scope_=row_scope_=no_node; cache_revision_ = UINT64_MAX; page_ = 0;
        selected_nodes_={0};selection_anchor_=no_node;node_tasks_.clear();scan_dirty_=false;scan_started_at_=trash_now_ms();scan_root_key_=trash_path_key(std::filesystem::absolute(path));trash_revision_=UINT64_MAX;
        strcpy_s(path_.data(), path_.size(), utf8(std::filesystem::absolute(path).lexically_normal()).c_str());
    } catch (const std::exception& e) { cyui::notify(translated(e.what()), cyui::Tone::error); }
}
void Application::browse() { auto path = platform::choose_folder(window_); if (!path.empty()) scan(path); }
void Application::help(const char* page) { if (!platform::open_help(language_, page)) cyui::notify(translated("Could not open documentation"), cyui::Tone::error); }
void Application::draw() {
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
              if (page_ >= 4) cyui::heading(translated(page_ == 4 ? "Options" : page_ == 5 ? "Automate your scans" : "Tasks & Recycle Bin"), 1);
              if (page_ == 4) options();
              else if (page_ == 5) integration();
              else if (page_ == 6) tasks();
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
                  if (page_ == 0) explorer(result);
                  else if (page_ == 1) largest(result);
                  else if (page_ == 2) extensions(result);
                  else if (page_ == 3) issues(result);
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
    ImGui::End(); cyui::renderNotifications();
    // All operations that acquire scanner locks or open native dialogs run after visit().
    if (pending_csv_) { pending_csv_ = false; export_report(false); }
    if (pending_json_) { pending_json_ = false; export_report(true); }
    if (pending_browse_) { pending_browse_ = false; browse(); }
    if (!pending_scan_.empty()) { auto next = std::move(pending_scan_); pending_scan_.clear(); scan(next); }
    if(!pending_recycles_.empty()){
        try{const auto ids=trash_->enqueue(pending_recycles_);cyui::notify((tr("Queued for recycling")+": "+std::to_string(ids.size())).c_str(),cyui::Tone::warning);}
        catch(const std::exception&e){cyui::notify(translated(e.what()),cyui::Tone::error);}pending_recycles_.clear();
    }
    for(const auto&id:pending_cancels_)trash_->cancel(id);pending_cancels_.clear();
}
void Application::sidebar() {
    const auto& p = cyui::palette();
    cyui::ScopedVar spacing(ImGuiStyleVar_ItemSpacing, cyui::dp(8, 8));
    ImGui::SetCursorPos(cyui::dp(20, 25));
    auto origin = ImGui::GetCursorScreenPos(); auto* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(origin, {origin.x + cyui::dp(13), origin.y + cyui::dp(31)}, p.accent, cyui::dp(3));
    draw->AddRectFilled({origin.x + cyui::dp(17), origin.y}, {origin.x + cyui::dp(33), origin.y + cyui::dp(14)}, p.info, cyui::dp(3));
    draw->AddRectFilled({origin.x + cyui::dp(17), origin.y + cyui::dp(18)}, {origin.x + cyui::dp(33), origin.y + cyui::dp(31)}, p.success, cyui::dp(3));
    ImGui::Dummy(cyui::dp(36, 33)); ImGui::SameLine();
    cyui::heading("CyDSize", 1);
    ImGui::SetCursorPosX(cyui::dp(20)); cyui::textFaint("%s", translated("Disk space analyzer"));
    cyui::space(24); ImGui::SetCursorPosX(cyui::dp(20)); cyui::overline(translated("WORKSPACE"));
    struct Nav { const char* icon; const char* title; };
    const Nav nav[] = {{cyui::icon::folder,"Disk explorer"},{cyui::icon::document,"Largest files"},{cyui::icon::tiles,"File types"},{cyui::icon::warning,"Scan issues"}};
    for (int i = 0; i < 4; ++i) if (cyui::sidebarItem(nav[i].icon, trLabel(nav[i].title).c_str(), page_ == i)) page_ = i;
    const auto pending_count=std::count_if(trash_view_.entries.begin(),trash_view_.entries.end(),[](const auto&e){return trash_pending(e);});
    const auto pending_label=pending_count?std::to_string(pending_count):std::string();
    if(cyui::sidebarItem(cyui::icon::trash,trLabel("Tasks & Recycle Bin").c_str(),page_==6,pending_count?pending_label.c_str():nullptr))page_=6;
    cyui::space(std::max(cyui::dp(20), ImGui::GetContentRegionAvail().y - cyui::dp(245)));
    cyui::space(18); ImGui::SetCursorPosX(cyui::dp(20)); cyui::overline(translated("APPLICATION"));
    if (cyui::sidebarItem(cyui::icon::settings, trLabel("Options").c_str(), page_ == 4)) page_ = 4;
    if (cyui::sidebarItem(cyui::icon::code, trLabel("MCP / SDK").c_str(), page_ == 5)) page_ = 5;
    if (cyui::sidebarItem(cyui::icon::help, trLabel("Documentation").c_str(), false)) help();
    cyui::space(8); ImGui::SetCursorPosX(cyui::dp(20)); cyui::textFaint("v0.2.4  /  %s", translated("Portable / local"));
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
    cyui::badge(translated(partial ? "Partial results" : state_label(r.state)), partial ? cyui::Tone::warning : state_tone(r.state));
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    cyui::textDim("%s %s   |   %s %s   |   %s %s   |   %s", translated("Logical size"), format_bytes(r.nodes[0].bytes).c_str(), number(r.nodes[0].files).c_str(), translated("Files"), number(r.nodes[0].folders).c_str(), translated("Folders"), duration(r.elapsed_seconds).c_str());
    cyui::tooltip(translated("Metadata scan"));
    if (r.issue_count) {
        ImGui::SameLine();
        const auto label = std::to_string(r.issue_count) + " " + tr("Scan errors") + "###status_issues";
        if (cyui::ghostButton(label.c_str())) page_ = 3;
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
void Application::refresh_cache(const ScanResult& r) {
    if (cache_revision_ == r.revision && cached_search_ == search_.data()) return;
    if (r.state == ScanState::running && cached_search_ == search_.data() && ImGui::GetTime() - cache_time_ < .65) return;
    sorted_.clear(); rows_dirty_=true; map_scope_=no_node; cache_revision_ = r.revision; cache_time_ = ImGui::GetTime(); cached_search_ = search_.data();
    matching_.clear();
    if (!cached_search_.empty()) {
        matching_.resize(r.nodes.size()); const auto needle = lowercase(cached_search_);
        for (std::size_t i = r.nodes.size(); i-- > 0;) {
            if (lowercase(r.nodes[i].name).find(needle) != std::string::npos) matching_[i] = 1;
            if (matching_[i] && r.nodes[i].parent != no_node) matching_[r.nodes[i].parent] = 1;
        }
    }
}
const std::vector<NodeId>& Application::sorted(const ScanResult& r, NodeId id) {
    auto existing = sorted_.find(id); if (existing != sorted_.end()) return existing->second;
    auto ids = r.nodes[id].children;
    std::sort(ids.begin(), ids.end(), [&](NodeId a, NodeId b) {
        const auto& x = r.nodes[a]; const auto& y = r.nodes[b];
        int comparison = 0;
        if (sort_column_ == 0) comparison = x.name.compare(y.name);
        else { auto v1 = sort_column_ == 3 ? x.files : sort_column_ == 4 ? x.folders : x.bytes;
               auto v2 = sort_column_ == 3 ? y.files : sort_column_ == 4 ? y.folders : y.bytes;
               comparison = v1 > v2 ? 1 : v1 < v2 ? -1 : 0; }
        return comparison ? (sort_descending_ ? comparison > 0 : comparison < 0) : a < b;
    });
    return sorted_.emplace(id, std::move(ids)).first->second;
}
void Application::explorer(const ScanResult& r) {
    if (scope_ >= r.nodes.size()) scope_ = 0; if (selected_ >= r.nodes.size()) selected_ = scope_;
    { cyui::ScopedDisabled disabled(scope_ == 0);
      if (cyui::iconButton(cyui::icon::chevronUp, translated("Parent folder (Alt+Up)")) ||
          (scope_ != 0 && ImGui::GetIO().KeyAlt && ImGui::IsKeyPressed(ImGuiKey_UpArrow))) { scope_ = r.nodes[scope_].parent; selected_ = scope_; } }
    ImGui::SameLine(); if (cyui::iconButton(cyui::icon::home, translated("Scan root"))) { scope_ = 0; selected_ = 0; }
    ImGui::SameLine();
    const auto scope_path = utf8(r.path(scope_));
    const float tabs_width = cyui::buttonWidth(translated("Space map")) + cyui::buttonWidth(translated("Details")) + cyui::dp(24);
    const float path_width = std::max(cyui::dp(60), ImGui::GetContentRegionAvail().x - tabs_width);
    ImGui::AlignTextToFramePadding();
    cyui::clippedText(ImGui::GetWindowDrawList(), ImGui::GetCursorScreenPos(), path_width, cyui::palette().textDim, scope_path.c_str());
    ImGui::Dummy({path_width, ImGui::GetFrameHeight()}); cyui::tooltip(scope_path.c_str());
    ImGui::SameLine(); cyui::toggleButton(trLabel("Space map").c_str(), &show_map_);
    ImGui::SameLine(); cyui::toggleButton(trLabel("Details").c_str(), &show_details_);
    const float selection_width = cyui::buttonWidth(translated("Actions")) + ImGui::CalcTextSize((std::to_string(selected_nodes_.size()) + " " + tr("selected")).c_str()).x + cyui::dp(30);
    const float folders_width = ImGui::GetFrameHeight() + ImGui::CalcTextSize(translated("Folders only")).x + cyui::dp(24);
    const float filter_width = std::max(cyui::dp(100), ImGui::GetContentRegionAvail().x - folders_width - selection_width);
    if (cyui::searchField("##search", search_.data(), static_cast<int>(search_.size()), translated("Search names..."), filter_width)) { cache_time_ = -1; refresh_cache(r); }
    ImGui::SameLine(); ImGui::Checkbox(trLabel("Folders only").c_str(), &show_only_folders_);
    ImGui::SameLine(); selection_bar(r);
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
        ImGui::TableSetupColumn(translated("Logical size"), ImGuiTableColumnFlags_DefaultSort | ImGuiTableColumnFlags_PreferSortDescending, 1.3f, 1);
        ImGui::TableSetupColumn(translated("Share"), ImGuiTableColumnFlags_PreferSortDescending, 1.1f, 2);
        ImGui::TableSetupColumn(translated("Files"), ImGuiTableColumnFlags_PreferSortDescending, .8f, 3);
        ImGui::TableSetupColumn(translated("Folders"), ImGuiTableColumnFlags_PreferSortDescending, .8f, 4);
        ImGui::TableSetupColumn(translated("Task"), ImGuiTableColumnFlags_NoSort, 1.7f, 5);
        ImGui::TableSetupScrollFreeze(0, 1); ImGui::TableHeadersRow();
        if (auto* specs = ImGui::TableGetSortSpecs(); specs && specs->SpecsDirty && specs->SpecsCount) {
            const auto& sort = specs->Specs[0]; sort_column_ = sort.ColumnUserID; sort_descending_ = sort.SortDirection == ImGuiSortDirection_Descending;
            sorted_.clear(); rows_dirty_=true; specs->SpecsDirty = false;
        }
        if(rows_dirty_ || row_scope_!=scope_ || row_folder_filter_!=show_only_folders_){
            flat_rows_.clear();expanded_.insert(scope_);
            std::function<void(NodeId,unsigned)> flatten=[&](NodeId id,unsigned depth){
                if(depth>80)return;
                const auto& node=r.nodes[id];
                if(show_only_folders_&&!node.directory)return;
                if(!matching_.empty()&&(id>=matching_.size()||!matching_[id]))return;
                flat_rows_.emplace_back(id,depth);
                if(node.directory&&!node.reparse&&(expanded_.count(id)||!cached_search_.empty()))
                    for(auto child:sorted(r,id))flatten(child,depth+1);
            };
            flatten(scope_,0);rows_dirty_=false;row_scope_=scope_;row_folder_filter_=show_only_folders_;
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
    if (depth > 80 || id >= r.nodes.size()) return;
    const auto& n = r.nodes[id];
    if (show_only_folders_ && !n.directory) return;
    if (!matching_.empty() && (id >= matching_.size() || !matching_[id])) return;
    ImGui::TableNextRow(0, ImGui::GetFrameHeight()); ImGui::TableNextColumn();
    cyui::ScopedID scope(static_cast<int>(id));
    auto flags = ImGuiTreeNodeFlags_SpanFullWidth | ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick | ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_FramePadding;
    if (!n.directory || n.reparse || n.children.empty()) flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
    if (selected_nodes_.count(id)) flags |= ImGuiTreeNodeFlags_Selected;
    ImGui::SetNextItemOpen(expanded_.count(id)!=0 || !cached_search_.empty());
    ImGui::SetCursorPosX(ImGui::GetCursorPosX()+depth*ImGui::GetTreeNodeToLabelSpacing());
    const auto name = depth == 0 ? utf8(r.path(id)) : n.name;
    const auto label = (cyui::iconsAvailable() ? std::string(n.reparse ? cyui::icon::link : n.directory ? cyui::icon::folder : cyui::icon::document) + "  " : "") + name + "###row";
    const bool open = ImGui::TreeNodeEx(label.c_str(), flags);
    if(n.directory&&!n.reparse&&!n.children.empty()&&cached_search_.empty()){
        const bool expanded=expanded_.count(id)!=0;
        if(open!=expanded){if(open)expanded_.insert(id);else expanded_.erase(id);rows_dirty_=true;}
    }
    if (ImGui::IsItemClicked()&&!ImGui::IsItemToggledOpen()) select_node(id);
    cyui::tooltip(name.c_str());
    if (ImGui::BeginPopupContextItem("actions")) {
        select_node(id,true);item_actions(r,id);
        ImGui::EndPopup();
    }
    ImGui::TableNextColumn();
    cyui::textColoured(n.inaccessible ? cyui::palette().warning : n.reparse ? cyui::palette().textFaint : cyui::palette().text, "%s", format_bytes(n.bytes).c_str());
    ImGui::TableNextColumn();
    const double fraction = r.nodes[scope_].bytes ? double(n.bytes) / r.nodes[scope_].bytes : 0;
    char percent[32]; snprintf(percent, sizeof(percent), "%.1f%%", fraction * 100);
    cyui::progressBar(float(fraction), {ImGui::GetContentRegionAvail().x, ImGui::GetTextLineHeight()}, percent, id == selected_ ? cyui::Tone::accent : cyui::Tone::neutral);
    ImGui::TableNextColumn(); if (n.directory) cyui::textDim("%s", number(n.files).c_str());
    ImGui::TableNextColumn(); if (n.directory) cyui::textDim("%s", number(n.folders).c_str());
    ImGui::TableNextColumn();task_badge(task_for_node(r,id));
}
void Application::treemap(const ScanResult& r, ImVec2 size) {
    if(map_scope_!=scope_){
        map_ids_.clear();long double total=0;
        for(auto id:r.nodes[scope_].children)if(r.nodes[id].bytes){map_ids_.push_back(id);total+=r.nodes[id].bytes;}
        const auto count=std::min<std::size_t>(128,map_ids_.size());
        std::partial_sort(map_ids_.begin(),map_ids_.begin()+count,map_ids_.end(),[&](auto a,auto b){return r.nodes[a].bytes>r.nodes[b].bytes;});
        const bool grouped=map_ids_.size()>count;map_ids_.resize(count);
        map_prefix_.assign(1,0);
        for(auto id:map_ids_)map_prefix_.push_back(map_prefix_.back()+r.nodes[id].bytes);
        if(grouped){map_ids_.push_back(no_node);map_prefix_.push_back(total);}
        map_scope_=scope_;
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
            const bool hit = hovered && mouse.x >= min.x && mouse.x < max.x && mouse.y >= min.y && mouse.y < max.y;
            if (hit && id!=no_node) hovered_node = id;
            const auto color = cyui::categorical(static_cast<int>(id % 12));
            draw->AddRectFilled(a, b, cyui::mix(cyui::palette().bg1, color, hit ? .8f : .58f), cyui::dp(3));
            if (selected_nodes_.count(id)) draw->AddRect(a,b,cyui::palette().accent,cyui::dp(3),0,cyui::dp(2));
            if(id!=no_node)if(const auto*task=task_for_node(r,id);task&&trash_pending(*task))
                draw->AddRectFilled(a,{b.x,a.y+cyui::dp(4)},cyui::palette().warning);
            if (b.x - a.x > cyui::dp(65) && b.y - a.y > ImGui::GetTextLineHeight() * 2.6f) {
                cyui::clippedText(draw,{a.x+cyui::dp(10),a.y+cyui::dp(9)},b.x-a.x-cyui::dp(20),cyui::palette().text,name.c_str());
                cyui::clippedText(draw,{a.x+cyui::dp(10),a.y+cyui::dp(11)+ImGui::GetTextLineHeight()},b.x-a.x-cyui::dp(20),cyui::palette().textDim,format_bytes(bytes).c_str());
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
        if (node.directory && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) { selected_=scope_=hovered_node;selected_nodes_={hovered_node}; }
        if(ImGui::IsMouseClicked(ImGuiMouseButton_Right)){select_node(hovered_node,true);ImGui::OpenPopup("map_actions");}
    }
    if(ImGui::BeginPopup("map_actions")){item_actions(r,selected_);ImGui::EndPopup();}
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
        cyui::badge(translated(node.reparse ? "Link skipped" : node.directory ? "Folder" : "File"), node.reparse ? cyui::Tone::warning : cyui::Tone::info);
        cyui::space(8); ImGui::TextWrapped("%s",node.name.c_str()); cyui::heading(format_bytes(node.bytes).c_str(),1);
        const double fraction = r.nodes[0].bytes ? double(node.bytes)/r.nodes[0].bytes : 0;
        cyui::textDim("%.1f%% %s",fraction*100,translated("of scan total"));
        cyui::divider(); text_readonly("##selectedpath",utf8(r.path(selected_)),{ImGui::GetContentRegionAvail().x,cyui::dp(80)});
        if (cyui::button(trLabel("Copy path").c_str(),cyui::Variant::secondary,{-1,0})) { ImGui::SetClipboardText(utf8(r.path(selected_)).c_str()); cyui::notify(translated("Copied")); }
        if (cyui::button(trLabel("Show in Explorer").c_str(),cyui::Variant::secondary,{-1,0}))
            if (!platform::reveal(r.path(selected_))) cyui::notify(translated("Could not open Explorer"),cyui::Tone::warning);
        if (node.directory && !node.reparse && cyui::button(trLabel("Explore this folder").c_str(),cyui::Variant::outline,{-1,0})) scope_ = selected_;
        if (node.inaccessible) cyui::badge(translated("Access issue"),cyui::Tone::warning);
        if (node.directory && cyui::beginProperties("counts",90)) {
            cyui::property(translated("Files")); ImGui::TextUnformatted(number(node.files).c_str());
            cyui::property(translated("Folders")); ImGui::TextUnformatted(number(node.folders).c_str()); cyui::endProperties();
        }
    } cyui::endCard();
    cyui::space(12);
    ImGui::PushTextWrapPos(0); cyui::textFaint("%s",translated("Sizes are logical bytes. Compression, sparse files and hard links can differ from physical disk usage.")); ImGui::PopTextWrapPos();
}
void Application::largest(const ScanResult& r) {
    cyui::textDim("%s",translated("The 200 largest files in this scan")); ImGui::SameLine(); selection_bar(r);
    auto ids = largest_files(r,200);
    largest_order_=ids;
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
                select_node(id); if (ImGui::IsMouseDoubleClicked(0)) { scope_=node.parent;page_=0; }
            }
            if (ImGui::BeginPopupContextItem()) {
                select_node(id,true);item_actions(r,id);ImGui::EndPopup();
            }
            ImGui::TableNextColumn(); ImGui::TextUnformatted(format_bytes(node.bytes).c_str());
            ImGui::TableNextColumn(); cyui::textDim("%s",utf8(r.path(id)).c_str());
            ImGui::TableNextColumn();task_badge(task_for_node(r,id));
        } ImGui::EndTable();
    }
}
void Application::extensions(const ScanResult& r) {
    cyui::heading(translated("File types")); cyui::textDim("%s",translated("Space by file extension"));
    std::vector<std::pair<std::string,Extension>> rows(r.extensions.begin(),r.extensions.end());
    std::sort(rows.begin(),rows.end(),[](const auto&a,const auto&b){return a.second.bytes>b.second.bytes;});
    if(rows.empty()){cyui::emptyState(translated("No files yet"),translated("Start a scan to see the distribution by file type."));return;}
    if(ImGui::BeginTable("extensions",4,ImGuiTableFlags_RowBg|ImGuiTableFlags_ScrollY|ImGuiTableFlags_BordersInnerH,{0,0})){
        ImGui::TableSetupColumn(translated("Extension"));ImGui::TableSetupColumn(translated("Logical size"));ImGui::TableSetupColumn(translated("Files"));ImGui::TableSetupColumn(translated("Share"));
        ImGui::TableSetupScrollFreeze(0,1);ImGui::TableHeadersRow();
        ImGuiListClipper clip;clip.Begin(static_cast<int>(rows.size()));
        while(clip.Step())for(int i=clip.DisplayStart;i<clip.DisplayEnd;++i){
            cyui::ScopedID row_id(i);
            const auto& row=rows[static_cast<std::size_t>(i)];ImGui::TableNextRow(0,ImGui::GetFrameHeight());ImGui::TableNextColumn();
            cyui::colourChip("##type",cyui::categorical(i),cyui::dp(8,8));ImGui::SameLine();ImGui::TextUnformatted(row.first=="(none)"?translated("No extension"):row.first.c_str());
            ImGui::TableNextColumn();ImGui::TextUnformatted(format_bytes(row.second.bytes).c_str());ImGui::TableNextColumn();cyui::textDim("%s",number(row.second.files).c_str());
            ImGui::TableNextColumn();const float fraction=r.nodes[0].bytes?float(double(row.second.bytes)/r.nodes[0].bytes):0;
            char overlay[24];snprintf(overlay,sizeof(overlay),"%.1f%%",fraction*100);cyui::progressBar(fraction,{-1,ImGui::GetTextLineHeight()},overlay,cyui::Tone::info);
        }ImGui::EndTable();
    }
}
void Application::issues(const ScanResult& r) {
    cyui::heading(translated("Scan issues"));cyui::textDim("%s: %s  /  %s: %s",translated("Scan errors"),number(r.issue_count).c_str(),translated("Skipped links"),number(r.skipped_links).c_str());
    cyui::callout(cyui::Tone::info,translated("Some Windows folders remain protected even with administrator rights. Reparse points are skipped to avoid loops."));
    if(r.issues.empty()){cyui::emptyState(translated("No issues found"),translated("All enumerated folders were readable."),cyui::icon::check);return;}
    std::string text;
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
        if(cyui::beginProperties("scan_settings",160)){
            cyui::property(translated("Scan threads"));int threads=static_cast<int>(scan_options_.threads);
            if(ImGui::SliderInt("##threads",&threads,1,8)){scan_options_.threads=static_cast<unsigned>(threads);changed=true;}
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
    if(cyui::beginSection(translated("Licenses"))){
        ImGui::TextUnformatted("CyUI 1.2.0 / Dear ImGui - MIT\nCyDoc 0.1.0 - MIT\nCyToolsCore 0.10.1 - MIT\nnlohmann/json 3.11.3 - MIT\nJetBrains Mono - SIL OFL 1.1");
        if(cyui::button(trLabel("Open license folder").c_str()))platform::reveal(platform::executable_directory()/L"licenses");
        cyui::endSection();
    }
    cyui::space(10);ImGui::PushTextWrapPos(0);cyui::textFaint("%s",translated("Preferences are saved automatically beside the application in data/preferences.json."));ImGui::PopTextWrapPos();
    if(changed&&!capture_)save_preferences();
    ImGui::EndChild();
}
void Application::integration() {
    ImGui::PushTextWrapPos(0);cyui::textDim("%s",translated("CyDSize exposes the same native scanner through its C++ SDK, Python SDK, CLI and CyToolsCore MCP server."));ImGui::PopTextWrapPos();
    cyui::space(12);cyui::heading(translated("MCP client configuration"));
    auto base=platform::executable_directory();
    if(!std::filesystem::exists(base/L"app"/L"tool.py")) {
        auto candidate=base;
        for(int i=0;i<5&&!candidate.empty();++i,candidate=candidate.parent_path())
            if(std::filesystem::exists(candidate/L"app"/L"tool.py")){base=candidate;break;}
    }
    const auto python=std::filesystem::exists(base/L"runtime"/L"python"/L"python.exe")?base/L"runtime"/L"python"/L"python.exe":base/L"runtime"/L"python"/L"Scripts"/L"python.exe";
    nlohmann::json config={{"mcpServers",{{"cydsize",{{"command",utf8(python)},{"args",{utf8(base/L"app"/L"tool.py"),"--data-dir",utf8(base/L"data"/L"mcp"),"mcp"}}}}}}};
    const auto text=config.dump(2);text_readonly("##mcp_config",text,{-1,cyui::dp(270)});
    if(cyui::button(trLabel("Copy configuration").c_str())){ImGui::SetClipboardText(text.c_str());cyui::notify(translated("Copied"));}
    ImGui::SameLine();if(cyui::button(trLabel("Integration guide").c_str()))help("automation");
    cyui::space(16);cyui::sectionTitle("C++ SDK");
    text_readonly("##cpp_example","cydsize::Scanner scanner;\nscanner.start(L\"D:\\\\\");\nscanner.wait();\nauto result = scanner.snapshot();\ncydsize::write_json(result, L\"report.json\");",{-1,cyui::dp(130)});
}
void Application::export_report(bool json) {
    if(scanner_.running()){cyui::notify(translated("Scanning"),cyui::Tone::info);return;}
    bool available=false;scanner_.visit([&](const auto&r){available=!r.nodes.empty();});if(!available)return;
    const auto output=platform::choose_file(window_,true,json?L"JSON (*.json)\0*.json\0\0":L"CSV (*.csv)\0*.csv\0\0",json?L"json":L"csv");
    if(output.empty())return;
    try{scanner_.visit([&](const auto&r){if(json)write_json(r,output);else write_csv(r,output);});cyui::notify(translated("Export saved"),cyui::Tone::success);}
    catch(const std::exception&e){cyui::notify(translated(e.what()),cyui::Tone::error);}
}
std::filesystem::path Application::preferences_path() const{return platform::executable_directory()/L"data"/L"preferences.json";}
void Application::save_preferences() {
    try{const auto file=preferences_path();std::filesystem::create_directories(file.parent_path());
        nlohmann::json value={{"schemaVersion",1},{"language",language_},{"theme",theme_},{"textScale",text_scale_},{"path",path_.data()},{"threads",scan_options_.threads},{"maxNodes",scan_options_.max_nodes},{"defaultMaxNodes",default_max_nodes},{"showMap",show_map_},{"showDetails",show_details_}};
        auto temporary=file;temporary+=L".tmp";std::ofstream stream(temporary);stream<<value.dump(2);stream.close();
        if(!stream)throw std::runtime_error("Cannot save preferences");
        if(!MoveFileExW(temporary.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("Cannot replace preferences");
    }catch(const std::exception&e){if(ImGui::GetCurrentContext())cyui::notify(translated(e.what()),cyui::Tone::warning);}
}
void Application::load_preferences() {
    try{std::ifstream file(preferences_path());if(!file)return;auto value=nlohmann::json::parse(file);
        language_=value.value("language",std::string("en"));if(language_!="en"&&language_!="fr")language_="en";
        theme_=value.value("theme",std::string("navy"));const std::string themes="|navy|mid-grey|light-grey|amber-night|violet|";
        if(themes.find("|"+theme_+"|")==std::string::npos)theme_="navy";
        text_scale_=std::clamp(value.value("textScale",1.0f),.8f,1.4f);
        show_map_=value.value("showMap",false);show_details_=value.value("showDetails",false);
        scan_options_.threads=std::clamp(value.value("threads",2u),1u,8u);
        auto limit=value.value("maxNodes",default_max_nodes);
        const auto previous_default=value.value("defaultMaxNodes",8'000'000u);
        if(limit==previous_default&&previous_default<default_max_nodes)limit=default_max_nodes;
        scan_options_.max_nodes=std::clamp(limit,1000u,100000000u);
        const auto path=value.value("path",std::string());if(path.size()<path_.size())strcpy_s(path_.data(),path_.size(),path.c_str());
    }catch(...){language_="en";theme_="navy";}
}
void Application::save_configuration() {
    const auto output=platform::choose_file(window_,true,L"JSON (*.json)\0*.json\0\0",L"json");if(output.empty())return;
    try{nlohmann::json value={{"schemaVersion",1},{"application","CyDSize"},{"path",path_.data()},{"threads",scan_options_.threads},{"maxNodes",scan_options_.max_nodes}};
        std::ofstream file(output);file<<value.dump(2);file.flush();if(!file)throw std::runtime_error("Cannot save configuration");cyui::notify(translated("Configuration saved"),cyui::Tone::success);
    }catch(const std::exception&e){cyui::notify(translated(e.what()),cyui::Tone::error);}
}
void Application::load_configuration() {
    const auto input=platform::choose_file(window_,false,L"JSON (*.json)\0*.json\0\0",L"json");if(input.empty())return;
    try{std::ifstream file(input);const auto value=nlohmann::json::parse(file);
        if(value.at("schemaVersion")!=1||value.at("application")!="CyDSize")throw std::runtime_error("Unsupported configuration");
        const auto path=value.at("path").get<std::string>();const auto threads=value.at("threads").get<int>();const auto nodes=value.at("maxNodes").get<std::int64_t>();
        if(path.size()>=path_.size()||threads<1||threads>8||nodes<1000||nodes>100000000)throw std::runtime_error("Invalid configuration values");
        strcpy_s(path_.data(),path_.size(),path.c_str());scan_options_.threads=static_cast<unsigned>(threads);scan_options_.max_nodes=static_cast<std::uint32_t>(nodes);
        save_preferences();cyui::notify(translated("Configuration loaded"),cyui::Tone::success);
    }catch(const std::exception&e){cyui::notify(translated(e.what()),cyui::Tone::error);}
}
