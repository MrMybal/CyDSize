#include "app.hpp"
#include "localization.hpp"
#include "platform.hpp"
#include <cyui/Core.h>
#include <shellapi.h>
#include <algorithm>
#include <array>
#include <chrono>

using cymcp::Error;
using cymcp::Json;
using cydsize::NodeId;
using cydsize::no_node;
using cydsize::utf8;
using cydsize::from_utf8;

namespace {
constexpr std::array<const char*, 8> pages = {"explorer", "largest", "types", "issues",
    "options", "mcp", "tasks", "chat"};
constexpr std::array<const char*, 5> sorts = {"name", "size", "share", "files", "folders"};
constexpr std::array<const char*, 3> percentage_bases = {"filtered", "folder", "scan"};
using namespace std::chrono_literals;

template<std::size_t N>
int index_of(const std::array<const char*, N>& values, const std::string& value) {
    auto found = std::find_if(values.begin(), values.end(), [&](const char* key) { return value == key; });
    if (found == values.end()) throw Error("InvalidParameters", "Unknown choice");
    return static_cast<int>(std::distance(values.begin(), found));
}

void check_node(const cydsize::ScanResult& scan, NodeId node) {
    if (node >= scan.nodes.size()) throw Error("NotFound", "Node is unavailable in the active scan");
}

Json item(const cydsize::ScanResult& scan, NodeId id) {
    check_node(scan, id);
    const auto& node = scan.nodes[id];
    return {{"id", id}, {"parentId", node.parent == no_node ? Json(nullptr) : Json(node.parent)},
            {"name", node.name}, {"path", utf8(scan.path(id))}, {"directory", node.directory},
            {"reparsePoint", node.reparse}, {"inaccessible", node.inaccessible}, {"logicalBytes", node.bytes},
            {"files", node.files}, {"folders", node.folders}, {"childCount", node.children.size()},
            {"modifiedUnixSeconds", node.modified}};
}

Json scan_status(const cydsize::ScanResult& scan) {
    Json result = {{"state", cydsize::state_name(scan.state)}, {"elapsedSeconds", scan.elapsed_seconds},
        {"errorCount", scan.issue_count}, {"skippedLinks", scan.skipped_links}, {"nodeCount", scan.nodes.size()}};
    if (!scan.nodes.empty()) {
        const auto& root = scan.nodes.front();
        result.update(Json{{"root", utf8(scan.root)}, {"totalBytes", root.bytes}, {"files", root.files},
            {"folders", root.folders}, {"partial", scan.partial()}, {"currentPath", scan.current_path}});
    }
    return result;
}

Json file_result(const std::optional<std::filesystem::path>& path) {
    return path ? Json{{"path", utf8(*path)}} : Json{{"status", "unchanged"}};
}

std::filesystem::path desktop_path(const Json& args, bool required) {
    if (!required && !args.contains("path")) return {};
    const auto value = args.value("path", "");
    if (value.find('\0') != std::string::npos)
        throw Error("InvalidParameters", "The path contains a null character");
    const auto path = from_utf8(value);
    if (!path.is_absolute()) throw Error("InvalidParameters", "Supply an absolute Windows path");
    return path;
}
}

void Application::ensure_desktop() {
    if (assistant_window_ || desktop_) return;
    auto transport = std::make_unique<DesktopTransport>(desktop_data_ / "assistant" / "automation");
    assistant_->use_desktop(transport->automation());
    desktop_ = std::move(transport);
}

void Application::enter_assistant() {
    try {
        ensure_desktop();
        set_page(7);
    } catch (const std::exception& error) {
        cyui::notify(error.what(), cyui::Tone::error);
    }
}

void Application::enable_desktop_mcp(int port) {
    ensure_desktop();
    if (!desktop_) throw Error("Unavailable", "Start desktop MCP in the main CyDSize window");
    desktop_->listen(desktop_profile_, port);
}

void Application::pump_desktop() {
    if (desktop_) desktop_->dispatch([this](const auto& name, const auto& args, bool require_confirmation) {
        return desktop_operation(name, args, require_confirmation);
    });
}

const char* Application::desktop_profile_key() const {
    for (const auto& option : desktop_profiles)
        if (option.profile == desktop_profile_) return option.key;
    return "protected";
}

void Application::desktop_controls() {
    cyui::sectionTitle(cyui::tr("Control the open window").c_str());
    const bool listening = desktop_ && desktop_->listening();
    const auto current = std::find_if(desktop_profiles.begin(), desktop_profiles.end(), [this](const auto& option) {
        return option.profile == desktop_profile_;
    });
    const auto profile_label = [](const auto& option) {
        return option.profile == cymcp::LocalAccessProfile::free ? std::string(option.label) : cyui::tr(option.label);
    };
    {
        cyui::ScopedDisabled locked(listening);
        const auto label = cyui::trLabel("Local MCP profile");
        if (ImGui::BeginCombo(label.c_str(), profile_label(*current).c_str())) {
            for (const auto& option : desktop_profiles) {
                if (ImGui::Selectable(profile_label(option).c_str(), option.profile == desktop_profile_)) {
                    desktop_profile_ = option.profile;
                    if (!capture_) save_preferences();
                }
            }
            ImGui::EndCombo();
        }
    }
    if (desktop_profile_ == cymcp::LocalAccessProfile::free) {
        const auto message = cyui::tr("Free lets any process on this computer use the window's permissions while MCP is running.");
        ImGui::TextWrapped("%s", message.c_str());
    }
    if (listening) {
        cyui::textDim("%s", desktop_->base_url().c_str());
        if (cyui::button(cyui::trLabel("Copy desktop MCP configuration").c_str())) {
            const Json config = {{"mcpServers", {{"cydsize-desktop", desktop_->connection_info()}}}};
            ImGui::SetClipboardText(config.dump(2).c_str());
        }
        if (!desktop_->token().empty()) {
            ImGui::SameLine();
            if (cyui::button(cyui::trLabel("Copy access token").c_str()))
                ImGui::SetClipboardText(desktop_->token().c_str());
        }
        ImGui::SameLine();
        if (cyui::button(cyui::trLabel("Stop desktop MCP").c_str())) desktop_->stop();
    } else if (cyui::button(cyui::trLabel("Start desktop MCP").c_str())) {
        try { enable_desktop_mcp(); }
        catch (const std::exception& error) { cyui::notify(error.what(), cyui::Tone::error); }
    }
    cyui::space(12);
}

void Application::check_scan_id(const Json& args, bool required) const {
    if (desktop_scan_id_.empty()) throw Error("InvalidState", "Start a scan in this window first");
    if ((required || args.contains("scanId")) && args.value("scanId", "") != desktop_scan_id_)
        throw Error("StaleScan", "The scan changed. Read desktop_state and fetch new node IDs.");
}

Json Application::desktop_operation(const std::string& name, const Json& args, bool require_confirmation) {
    if (name == "desktop_state") return desktop_state();
    if (name == "desktop_items") return desktop_items(args);
    if (name == "desktop_navigate") return desktop_navigate(args);
    if (name == "desktop_settings") return desktop_settings(args);
    if (name == "desktop_tasks") return desktop_tasks(args);
    if (name == "desktop_task_action") return desktop_task_action(args, require_confirmation);
    if (name == "desktop_action") return desktop_action(args, require_confirmation);
    if (name == "desktop_assistant") return desktop_assistant(args, require_confirmation);
    if (name == "desktop_scan") {
        if (args.at("action") == "stop") {
            const auto running = scanner_.running();
            if (running) scanner_.cancel();
            return {{"status", running ? "cancellation_requested" : "idle"}, {"scanId", desktop_scan_id_}};
        }
        const auto path = desktop_path(args, true);
        if (scanner_.running()) throw Error("Busy", "Stop the active scan first");
        start_scan(path, args.value("showExplorer", page_ != 7));
        return {{"status", "started"}, {"scanId", desktop_scan_id_}};
    }
    const auto id = args.at("requestId").get<std::string>();
    if (desktop_approval_ && desktop_approval_->id == id) {
        const auto expired = cymcp::Clock::now() >= desktop_approval_->expires;
        return {{"status", expired ? "expired" : "awaiting_confirmation"}, {"requestId", id}};
    }
    for (const auto& outcome : desktop_outcomes_)
        if (outcome.at("requestId") == id) return outcome;
    throw Error("NotFound", "Confirmation is unavailable or expired");
}

Json Application::desktop_state() {
    refresh_tasks();
    Json scan;
    scanner_.visit([&](const auto& result) { scan = scan_status(result); });
    auto selection = Json::array();
    for (auto id : selected_nodes_) {
        if (selection.size() == 32) break;
        selection.push_back(id);
    }
    return {{"scanId", desktop_scan_id_}, {"scan", std::move(scan)}, {"page", pages[page_]},
        {"mcpAccessProfile", desktop_profile_key()},
        {"updates", updates_.state()},
        {"folderId", navigation_.current}, {"selection", std::move(selection)},
        {"selectionCount", selected_nodes_.size()}, {"path", path_.data()},
        {"queue", {{"ready", trash_view_.ready}, {"paused", trash_view_.paused},
                   {"entries", trash_view_.entries.size()}, {"error", trash_view_.storage_error}}},
        {"settings", {{"language", language_}, {"theme", theme_}, {"textScale", text_scale_},
            {"map", show_map_}, {"details", show_details_}, {"view", folder_view_ ? "folder" : "tree"},
            {"percentageBase", percentage_bases[percentage_base_]}, {"sort", sorts[sort_column_]},
            {"descending", sort_descending_}, {"search", search_.data()}, {"types", type_filters_},
            {"foldersOnly", show_only_folders_}, {"automaticThreads", automatic_scan_threads_},
            {"threads", scan_options_.threads}, {"maxNodes", scan_options_.max_nodes}}}};
}

Json Application::desktop_items(const Json& args) {
    check_scan_id(args, false);
    const auto kind = args.at("kind").get<std::string>();
    const auto offset = args.value("offset", std::size_t{0});
    const auto limit = args.value("limit", std::size_t{50});
    auto values = Json::array();
    std::size_t total = 0;
    Json result = {{"scanId", desktop_scan_id_}};
    scanner_.visit([&](const auto& scan) {
        result["revision"] = scan.revision;
        if (kind == "summary") { result["summary"] = scan_status(scan); return; }
        const auto id = args.value("nodeId", kind == "item" ? selected_ : navigation_.current);
        if (kind == "item") { result["item"] = item(scan, id); return; }
        if (kind == "issues") {
            total = scan.issues.size();
            for (auto i = offset; i < std::min(total, offset + limit); ++i) {
                const auto& issue = scan.issues[i];
                values.push_back({{"path", issue.path}, {"message", issue.message}, {"code", issue.code}});
            }
            result["allIssues"] = scan.issue_count;
        } else if (kind == "extensions") {
            std::vector<std::string_view> keys;
            keys.reserve(scan.extensions.size());
            for (const auto& [key, _] : scan.extensions) keys.emplace_back(key);
            std::sort(keys.begin(), keys.end());
            total = keys.size();
            for (auto i = offset; i < std::min(total, offset + limit); ++i) {
                const auto& ext = scan.extensions.at(std::string(keys[i]));
                values.push_back({{"extension", keys[i]}, {"logicalBytes", ext.bytes}, {"files", ext.files}});
            }
        } else {
            check_node(scan, id);
            auto largest = kind == "largest" ? cydsize::largest_files(scan, 200) : std::vector<NodeId>{};
            const auto& nodes = kind == "largest" ? largest : scan.nodes[id].children;
            total = nodes.size();
            for (auto i = offset; i < std::min(total, offset + limit); ++i) values.push_back(item(scan, nodes[i]));
        }
        result["items"] = std::move(values);
        result["total"] = total;
        result["nextOffset"] = offset + limit < total ? Json(offset + limit) : Json(nullptr);
    });
    return result;
}

Json Application::desktop_navigate(const Json& args) {
    const auto action = args.at("action").get<std::string>();
    if (action == "page") {
        const auto page = index_of(pages, args.value("page", ""));
        if (page == 7) enter_assistant();
        else set_page(page);
        return desktop_state();
    }
    if (action == "clear") {
        selected_nodes_.clear();
        selection_anchor_ = no_node;
        return desktop_state();
    }
    check_scan_id(args, true);
    scanner_.visit([&](const auto& result) {
        if (action == "select") {
            if (!args.contains("nodeIds") && !args.contains("nodeId"))
                throw Error("InvalidParameters", "Supply nodeId or nodeIds");
            const auto ids = args.contains("nodeIds") ? args.at("nodeIds").get<std::vector<NodeId>>()
                : std::vector<NodeId>{args.at("nodeId").get<NodeId>()};
            for (auto id : ids) check_node(result, id);
            selected_nodes_ = std::unordered_set<NodeId>(ids.begin(), ids.end());
            selected_ = selection_anchor_ = ids.back();
            return;
        }
        if (action == "back") { open_folder(result, 0, true); return; }
        const auto id = action == "parent" ? result.nodes.at(navigation_.current).parent
                                           : args.value("nodeId", no_node);
        if (id == no_node && action == "parent") return;
        check_node(result, id);
        if (!result.nodes[id].directory || result.nodes[id].reparse)
            throw Error("InvalidParameters", "Select an ordinary directory from the active scan");
        if (action == "open" || action == "parent") open_folder(result, id);
        else {
            if (action == "expand") expanded_.insert(id);
            else expanded_.erase(id);
            rows_dirty_ = true;
        }
    });
    return desktop_state();
}

Json Application::desktop_settings(const Json& args) {
    const auto search = args.value("search", std::string{});
    if (search.size() >= search_.size() || search.find('\0') != std::string::npos)
        throw Error("InvalidParameters", "Search exceeds 255 UTF-8 bytes or contains a null character");
    if (args.contains("language")) set_language(args.at("language"));
    if (args.contains("theme")) set_theme(args.at("theme"));
    if (args.contains("textScale")) {
        text_scale_ = args.at("textScale").get<float>();
        ImGui::GetStyle().FontScaleMain = text_scale_;
    }
    set_panels(args.value("map", show_map_), args.value("details", show_details_));
    if (args.contains("view")) set_explorer_mode(args.at("view") == "folder");
    if (args.contains("percentageBase")) set_percentage_base(index_of(percentage_bases, args.at("percentageBase")));
    if (args.contains("sort") || args.contains("descending")) {
        if (args.contains("sort")) sort_column_ = index_of(sorts, args.at("sort"));
        sort_descending_ = args.value("descending", sort_descending_);
        desktop_sort_dirty_ = true;
        sorted_.clear();
        rows_dirty_ = true;
    }
    if (args.contains("search")) strcpy_s(search_.data(), search_.size(), search.c_str());
    if (args.contains("types")) set_type_filters(args.at("types"));
    if (args.contains("foldersOnly")) {
        show_only_folders_ = args.at("foldersOnly");
        selected_nodes_.clear();
        selection_anchor_ = no_node;
    }
    automatic_scan_threads_ = args.value("automaticThreads", automatic_scan_threads_);
    scan_options_.threads = args.value("threads", scan_options_.threads);
    scan_options_.max_nodes = args.value("maxNodes", scan_options_.max_nodes);
    if (!capture_) save_preferences();
    return desktop_state();
}

Json Application::desktop_tasks(const Json& args) {
    refresh_tasks();
    const auto offset = args.value("offset", std::size_t{0});
    const auto limit = args.value("limit", std::size_t{50});
    const auto search = explorer_model::lowercase(args.value("search", ""));
    const auto state = args.value("state", "");
    auto values = Json::array();
    std::size_t total = 0;
    for (auto position = trash_view_.entries.rbegin(); position != trash_view_.entries.rend(); ++position) {
        const auto& entry = *position;
        const auto name = cydsize::trash_state_name(entry.state);
        if (!state.empty() && state != name) continue;
        if (!search.empty() && explorer_model::lowercase(entry.original_path).find(search) == std::string::npos)
            continue;
        if (total++ < offset || values.size() >= limit) continue;
        values.push_back({{"taskId", entry.id}, {"path", entry.original_path}, {"state", name},
            {"action", entry.action == cydsize::TrashAction::restore ? "restore" :
                entry.resolution == cydsize::TrashResolution::permanent ? "delete" :
                entry.resolution == cydsize::TrashResolution::force_bin ? "force_recycle" : "recycle"},
            {"logicalBytes", entry.bytes}, {"inBin", entry.in_bin}, {"directory", entry.directory},
            {"restoredPath", entry.restored_path}, {"error", entry.error}, {"createdAt", entry.created_at},
            {"localBin", entry.local_bin}, {"deletedAt", entry.deleted_at}, {"removedItems", entry.removed_items},
            {"otherWindow", entry.other_window}, {"windowsError", entry.windows_error}, {"readyAt", entry.ready_at}, {"cancelRequested", entry.cancel_requested}});
    }
    return {{"ready", trash_view_.ready}, {"paused", trash_view_.paused}, {"revision", trash_view_.revision},
        {"error", trash_view_.storage_error}, {"items", std::move(values)}, {"total", total},
        {"nextOffset", offset + limit < total ? Json(offset + limit) : Json(nullptr)}};
}

Json Application::desktop_task_action(const Json& args, bool require_confirmation) {
    const auto action = args.at("action").get<std::string>();
    const auto queue = trash_->snapshot();
    if (!queue.ready || !queue.storage_error.empty())
        throw Error("Unavailable", queue.storage_error.empty() ? "Wait for the Recycle Bin history" : queue.storage_error);
    if (action == "pause") {
        trash_->pause(true);
        return {{"paused", true}};
    }
    if (action == "resume") {
        if (!queue.paused) return {{"paused", false}};
        std::vector<std::string> targets;
        for (const auto& entry : queue.entries)
            if (cydsize::trash_pending(entry) && !entry.other_window) targets.push_back(entry.original_path);
        if (targets.empty()) { trash_->pause(false); return {{"paused", false}}; }
        return confirm_desktop_action(require_confirmation, "Resume pending Recycle Bin tasks", std::move(targets),
            [this, revision = queue.revision]() -> Json {
                if (trash_->revision() != revision) throw Error("StaleTask", "The queue changed. Review the new task list.");
                trash_->pause(false);
                return {{"paused", false}};
            });
    }
    if (action == "recycle") {
        check_scan_id(args, true);
        if (!args.contains("nodeIds")) throw Error("InvalidParameters", "Supply the explicit nodeIds to recycle");
        if (scanner_.running()) throw Error("Busy", "Wait for the active scan before recycling items");
        std::vector<cydsize::TrashRequest> requests;
        std::vector<std::string> targets;
        scanner_.visit([&](const auto& result) {
            const explorer_model::Filter filter{explorer_model::lowercase(search_.data()), type_filters_};
            std::unordered_set<NodeId> seen;
            for (const auto id : args.at("nodeIds").get<std::vector<NodeId>>()) {
                if (!seen.insert(id).second) continue;
                check_node(result, id);
                const auto& node = result.nodes[id];
                if (node.reparse || (id == 0 && result.root == result.root.root_path()))
                    throw Error("AccessDenied", "Volume roots and reparse points cannot be recycled");
                if (filter.active() && (node.directory || !filter.matches(node)))
                    throw Error("AccessDenied", "Active filters restrict recycling to matched files");
                const auto* task = task_for_node(result, id);
                if (task && (cydsize::trash_pending(*task) || task->in_bin))
                    throw Error("InvalidState", "A requested item already has an active Recycle Bin task");
                auto path = result.path(id);
                targets.push_back(utf8(path));
                requests.push_back({std::move(path), node.bytes, node.modified, node.directory ? 0 : node.modified_filetime});
            }
        });
        return confirm_desktop_action(require_confirmation, "Move selection to Recycle Bin", std::move(targets),
            [this, requests = std::move(requests), scan = desktop_scan_id_]() -> Json {
                if (scan != desktop_scan_id_) throw Error("StaleScan", "The scan changed before confirmation");
                return {{"queuedTaskIds", trash_->enqueue(requests)}};
            });
    }
    if (!args.contains("taskIds")) throw Error("InvalidParameters", "Supply taskIds from desktop_tasks");
    const auto ids = args.at("taskIds").get<std::vector<std::string>>();
    std::vector<std::string> targets;
    std::vector<cydsize::TrashRequest> retries;
    for (const auto& id : ids) {
        const auto found = std::find_if(queue.entries.begin(), queue.entries.end(), [&](const auto& entry) {
            return entry.id == id;
        });
        if (found == queue.entries.end()) throw Error("NotFound", "Recycle Bin task was not found");
        if (action == "restore" && !cydsize::trash_restorable(*found))
            throw Error("InvalidState", "The task does not have a restorable item");
        if (action == "retry") {
            if (found->state != cydsize::TrashState::failed || found->in_bin ||
                found->action != cydsize::TrashAction::recycle)
                throw Error("InvalidState", "Only failed recycling tasks can be retried");
            retries.push_back({from_utf8(found->original_path), found->bytes});
        }
        targets.push_back(found->original_path);
    }
    if (action == "cancel") {
        std::size_t count = 0;
        for (const auto& id : ids) if (trash_->cancel(id)) ++count;
        return {{"cancelledTasks", count}};
    }
    if (action == "restore") {
        return confirm_desktop_action(require_confirmation, "Restore selected items", std::move(targets),
            [this, ids]() -> Json { return {{"queuedRestorations", trash_->restore_many(ids)}}; });
    }
    return confirm_desktop_action(require_confirmation, "Retry recycling", std::move(targets),
        [this, retries = std::move(retries)]() -> Json { return {{"queuedTaskIds", trash_->enqueue(retries)}}; });
}

Json Application::desktop_action(const Json& args, bool require_confirmation) {
    const auto action = args.at("action").get<std::string>();
    if (action == "browse") {
        const auto path = desktop_path(args, !require_confirmation);
        return confirm_desktop_action(require_confirmation, "Browse folders", path.empty() ? std::vector<std::string>{} : std::vector{utf8(path)},
            [this, path]() -> Json {
                if (scanner_.running()) throw Error("Busy", "Stop the active scan first");
                const auto folder = path.empty() ? platform::choose_folder(window_) : path;
                if (folder.empty()) return {{"status", "unchanged"}};
                start_scan(folder, true);
                return {{"scanId", desktop_scan_id_}, {"path", utf8(folder)}};
            });
    }
    if (action == "export_json" || action == "export_csv") {
        check_scan_id(args, true);
        const bool json = action == "export_json";
        const auto output = desktop_path(args, !require_confirmation);
        auto targets = std::vector<std::string>{path_.data()};
        if (!output.empty()) targets.push_back(utf8(output));
        return confirm_desktop_action(require_confirmation, json ? "Export JSON" : "Export CSV", std::move(targets),
            [this, json, output, scan = desktop_scan_id_]() -> Json {
                if (scan != desktop_scan_id_) throw Error("StaleScan", "The scan changed before export");
                return file_result(export_report(json, output));
            });
    }
    if (action == "load_configuration" || action == "save_configuration") {
        const bool save = action == "save_configuration";
        const auto path = desktop_path(args, !require_confirmation);
        return confirm_desktop_action(require_confirmation, save ? "Save configuration" : "Load configuration",
            path.empty() ? std::vector<std::string>{} : std::vector{utf8(path)},
            [this, save, path] { return file_result(save ? save_configuration(path) : load_configuration(path)); });
    }
    if (action == "add_explorer_menu" || action == "remove_explorer_menu") {
        const bool add = action == "add_explorer_menu";
        return confirm_desktop_action(require_confirmation, add ? "Add Explorer context menu" : "Remove Explorer context menu", {},
            [this, add]() -> Json {
                if (capture_) throw Error("AccessDenied", "Explorer integration requires an interactive desktop");
                platform::set_explorer_menu(add);
                return {{"installed", platform::explorer_menu_installed()}};
            });
    }
    if (action == "check_updates")
        return confirm_desktop_action(require_confirmation, "Check for updates", {},
            [this]() -> Json { return {{"opened", updates_.request_update()}}; });
    if (action == "help")
        return {{"opened", platform::open_help(language_, args.value("topic", "overview"))}};
    if (action == "licenses")
        return {{"opened", platform::reveal(platform::executable_directory() / L"licenses")}};
    if (action == "license") {
        const auto file = platform::executable_directory() / L"licenses" / L"CyDSize-GPL-3.0.txt";
        return {{"opened", reinterpret_cast<INT_PTR>(ShellExecuteW(window_, L"open", file.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) > 32}};
    }
    check_scan_id(args, true);
    const auto id = args.value("nodeId", no_node);
    std::filesystem::path path;
    scanner_.visit([&](const auto& result) {
        check_node(result, id);
        path = result.path(id);
        if (action == "ask_about") ask_ai(result, id);
    });
    if (action == "copy_path") {
        ImGui::SetClipboardText(utf8(path).c_str());
        return {{"copied", utf8(path)}};
    }
    if (action == "properties") {
        pending_properties_ = std::move(path);
        return {{"status", "scheduled"}};
    }
    if (action == "show_in_explorer") return {{"opened", platform::reveal(path)}};
    return {{"status", "scheduled"}};
}

Json Application::desktop_assistant(const Json& args, bool require_confirmation) {
    const auto action = args.at("action").get<std::string>();
    if (action == "cancel") assistant_->cancel();
    if (action == "discover") assistant_->discover();
    if (action == "connect" || action == "restore") {
        const bool restore = action == "restore";
        if (!assistant_->configured()) throw Error("InvalidState", "Choose an available provider and model first");
        return confirm_desktop_action(require_confirmation, restore ? "Restore conversation" : "Connect / New chat",
            {assistant_->provider, assistant_->model.data()}, [this, restore, context = assistant_context_,
             provider = assistant_->provider, model = std::string(assistant_->model.data()),
             root = assistant_->approved_root]() -> Json {
                if (assistant_->busy()) throw Error("Busy", "Wait for the active conversation");
                if (context != assistant_context_ || provider != assistant_->provider ||
                    model != assistant_->model.data() || root != assistant_->approved_root)
                    throw Error("InvalidState", "The assistant configuration changed. Review a new request.");
                enter_assistant();
                assistant_->open(context, restore);
                return {{"status", "connecting"}};
            });
    }
    if (action == "disconnect") {
        return confirm_desktop_action(require_confirmation, "Disconnect assistant", {}, [this]() -> Json {
            if (assistant_->busy()) throw Error("Busy", "Wait for the active conversation");
            const auto connected = assistant_->connected();
            assistant_->disconnect();
            return {{"status", connected ? "disconnecting" : "idle"}};
        });
    }
    if (action == "settings") {
        if (assistant_->busy()) throw Error("Busy", "Wait for the active conversation");
        const auto provider = args.value("provider", assistant_->provider);
        if (args.contains("provider")) {
            const auto found = std::find_if(assistant_->providers.begin(), assistant_->providers.end(),
                [&](const auto& row) { return row.at("id") == provider; });
            if (found == assistant_->providers.end()) throw Error("NotFound", "Discover providers before choosing one");
        }
        const auto model = args.value("model", std::string{});
        if (model.size() >= assistant_->model.size() || model.find('\0') != std::string::npos)
            throw Error("InvalidParameters", "Invalid model ID");
        if (args.contains("provider")) assistant_->select_provider(provider);
        if (args.contains("model")) strcpy_s(assistant_->model.data(), assistant_->model.size(), model.c_str());
        assistant_->context_kib = args.value("contextKiB", assistant_->context_kib);
        assistant_->save();
    }
    return {{"provider", assistant_->provider}, {"model", assistant_->model.data()}, {"providers", assistant_->providers},
        {"approvedScanFolder", utf8(assistant_->approved_root)},
        {"contextKiB", assistant_->context_kib}, {"state", assistant_->state}, {"connected", assistant_->connected()},
        {"busy", assistant_->busy()}, {"error", assistant_->error}};
}

Json Application::confirm_desktop_action(bool require_confirmation, const char* title, std::vector<std::string> targets,
                                         std::function<Json()> execute) {
    if (!require_confirmation) return execute();
    if (desktop_approval_) throw Error("Busy", "Review the pending desktop confirmation first");
    auto id = cymcp::random_token(16);
    desktop_approval_ = DesktopApproval{id, title, std::move(targets), std::move(execute),
                                        cymcp::Clock::now() + 2min};
    return {{"status", "awaiting_confirmation"}, {"requestId", id}};
}

void Application::desktop_confirm() {
    if (!desktop_approval_) return;
    auto& approval = *desktop_approval_;
    constexpr auto popup = "###cydsize_desktop_confirmation";
    const auto heading = cyui::tr("Review requested action") + std::string(popup);
    if (!approval.opened) {
        ImGui::OpenPopup(heading.c_str());
        approval.opened = true;
    }
    bool accepted = false;
    const bool expired = cymcp::Clock::now() >= approval.expires;
    bool dismissed = expired;
    if (ImGui::BeginPopupModal(heading.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted(cyui::tr(approval.title).c_str());
        if (!approval.targets.empty()) {
            if (ImGui::BeginChild("targets", {cyui::dp(530), cyui::dp(146)}, ImGuiChildFlags_Borders)) {
                ImGui::PushTextWrapPos(0);
                for (const auto& target : approval.targets) ImGui::TextUnformatted(target.c_str());
                ImGui::PopTextWrapPos();
            }
            ImGui::EndChild();
        }
        if (cyui::button(cyui::trLabel("Decline request").c_str())) dismissed = true;
#ifdef CYDSIZE_UI_PREVIEW
        preview_target("desktop-decline");
#endif
        ImGui::SameLine();
        if (!expired && cyui::primaryButton(cyui::trLabel("Confirm request").c_str())) accepted = true;
#ifdef CYDSIZE_UI_PREVIEW
        if (!expired) preview_target("desktop-approve");
#endif
        if (dismissed || accepted) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    if (!accepted && !dismissed) return;
    Json outcome = {{"requestId", approval.id}, {"status", expired ? "expired" : "declined"}};
    auto execute = std::move(approval.execute);
    desktop_approval_.reset();
    if (accepted) {
        try {
            outcome["result"] = execute();
            outcome["status"] = "completed";
        } catch (const Error& error) {
            outcome["status"] = "failed";
            outcome["error"] = {{"code", error.code}, {"message", cymcp::redact_error_message(error.what())}};
        } catch (const std::exception& error) {
            outcome["status"] = "failed";
            outcome["error"] = {{"code", "DesktopError"}, {"message", cymcp::redact_error_message(error.what())}};
        }
    }
    if (desktop_outcomes_.size() == 64) desktop_outcomes_.pop_front();
    desktop_outcomes_.push_back(std::move(outcome));
}
