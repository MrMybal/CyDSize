#pragma once
#include <cydsize/scanner.hpp>
#include <cydsize/trash.hpp>
#include <windows.h>
#include <imgui.h>
#include <array>
#include <deque>
#include <future>
#include <unordered_map>
#include <unordered_set>
#include <memory>
#include <optional>
#include "access_repair.hpp"
#include "explorer_model.hpp"
#include "assistant_core.hpp"
#include "app_updates.hpp"
#include "desktop_transport.hpp"

class Application {
public:
    Application(HWND window, AppUpdates& updates, bool capture, const std::filesystem::path& history_directory, bool assistant_window);
    ~Application();
    void draw();
    void pump_desktop();
    void poll_updates(bool presented);
    void enable_desktop_mcp(int port = 0);
    void scan(const std::filesystem::path& path);
    bool scanning() const {
#ifdef CYDSIZE_UI_PREVIEW
        if(preview_step_<preview_steps_.size()||(access_&&access_->scanning.valid()))return true;
        if(page_==6&&(!trash_view_.ready||(!trash_view_.paused&&std::any_of(trash_view_.entries.begin(),trash_view_.entries.end(),cydsize::trash_pending))))return true;
#endif
        return scanner_.running() || filter_build_.has_value() || !initial_folder_.empty() || (assistant_&&assistant_->busy());
    }
    void set_theme(const std::string& theme);
    void set_language(const std::string& locale);
    void set_logo(ImTextureID texture) { logo_ = texture; }
    void set_explorer_mode(bool folders);
    void set_type_filters(const std::string& types);
    void set_percentage_base(int value) { percentage_base_=std::clamp(value,0,2);sorted_.clear();rows_dirty_=true;map_scope_=cydsize::no_node; }
    void load_assistant_context(const std::filesystem::path& path);
#ifdef CYDSIZE_UI_PREVIEW
    nlohmann::json preview_desktop_connection() const { return desktop_->connection_info(); }
    void preview_select(const std::string& names) { preview_selection_=names; }
    void preview_providers(const nlohmann::json& values) { assistant_->preview_providers(values); }
    void preview_run_assistant(const std::string& prompt);
    nlohmann::json preview_diagnostics();
    void preview_script(const nlohmann::json& values){preview_steps_=values;}
    void preview_input();
    void preview_target(const char* key);
#endif
    void set_initial_folder(const std::filesystem::path& path) { initial_folder_ = path; }
    void set_panels(bool map, bool details) { show_map_ = map; show_details_ = details; }
    void set_page(int page);
private:
    void sidebar();
    void toolbar();
    void statistics(const cydsize::ScanResult& result);
    void explorer(const cydsize::ScanResult& result);
    void tree_row(const cydsize::ScanResult& result, cydsize::NodeId id, unsigned depth);
    void treemap(const cydsize::ScanResult& result, ImVec2 size);
    void details(const cydsize::ScanResult& result);
    void largest(const cydsize::ScanResult& result);
    void extensions(const cydsize::ScanResult& result);
    void issues(const cydsize::ScanResult& result);
    void options();
    void integration();
    void refresh_tasks();
    void tasks();
    void selection_bar(const cydsize::ScanResult& result);
    void select_node(cydsize::NodeId id, bool context_menu = false);
    bool selection_visible(const cydsize::ScanResult& result, cydsize::NodeId id) const;
    void recycle_selection(const cydsize::ScanResult& result);
    std::string recycle_block(const cydsize::ScanResult& result,cydsize::NodeId id);
    void selection_actions(const cydsize::ScanResult& result);
    void task_alert();
    void show_task(const cydsize::TrashEntry& entry);
    void resolution_actions(const cydsize::TrashEntry& entry, bool menu);
    void force_delete_selection(const cydsize::ScanResult& r);
    void confirm_resolution();
    void review_access(const std::filesystem::path& path);
    void access_dialog();
    void item_actions(const cydsize::ScanResult& result, cydsize::NodeId id);
    const cydsize::TrashEntry* task_for_node(const cydsize::ScanResult& result, cydsize::NodeId id);
    void task_badge(const cydsize::TrashEntry* task);
    void restore_tasks(const std::vector<std::string>& ids);
    void cancel_tasks(const std::vector<std::string>& ids);
    void retry_recycling(const cydsize::TrashEntry& entry);
    void task_feedback(const char* message,std::size_t count=0);
    std::optional<std::filesystem::path> export_report(bool json, std::filesystem::path output = {});
    void browse();
    void help(const char* page = "overview");
    void refresh_cache(const cydsize::ScanResult& result);
    void open_folder(const cydsize::ScanResult& result, cydsize::NodeId id, bool back = false);
    void reset_filters();
    bool filtered_sizes() const;
    std::uint64_t shown_bytes(const cydsize::ScanResult& result,cydsize::NodeId id) const;
    double percentage(const cydsize::ScanResult& result,cydsize::NodeId id,cydsize::NodeId folder) const;
    void percentage_control(const cydsize::ScanResult& result);
    void ask_ai(const cydsize::ScanResult& result,cydsize::NodeId id);
    void assistant_settings();
    void assistant_selector();
    void assistant_window();
    void assistant_content();
    void enter_assistant();
    void desktop_controls();
    void desktop_confirm();
    void start_scan(const std::filesystem::path& path, bool reveal_explorer);
    void ensure_desktop();
    nlohmann::json desktop_operation(const std::string& name, const nlohmann::json& args, bool require_confirmation);
    nlohmann::json desktop_state();
    nlohmann::json desktop_items(const nlohmann::json& args);
    nlohmann::json desktop_navigate(const nlohmann::json& args);
    nlohmann::json desktop_tasks(const nlohmann::json& args);
    nlohmann::json desktop_task_action(const nlohmann::json& args, bool require_confirmation);
    nlohmann::json desktop_action(const nlohmann::json& args, bool require_confirmation);
    nlohmann::json desktop_assistant(const nlohmann::json& args, bool require_confirmation);
    nlohmann::json desktop_settings(const nlohmann::json& args);
    nlohmann::json confirm_desktop_action(bool require_confirmation, const char* title, std::vector<std::string> targets,
                                         std::function<nlohmann::json()> execute);
    const char* desktop_profile_key() const;
    void check_scan_id(const nlohmann::json& args, bool required) const;
    const std::vector<cydsize::NodeId>& sorted(const cydsize::ScanResult& result, cydsize::NodeId id);
    void save_preferences();
    void load_preferences();
    std::optional<std::filesystem::path> save_configuration(std::filesystem::path output = {});
    std::optional<std::filesystem::path> load_configuration(std::filesystem::path input = {});
    std::filesystem::path preferences_path() const;
    HWND window_;
    ImTextureID logo_ = 0;
    bool assistant_window_ = false,assistant_config_ = false;
    std::unique_ptr<AssistantCore> assistant_;
    nlohmann::json assistant_context_ = nlohmann::json::object();
    std::optional<nlohmann::json> pending_assistant_;
    struct DesktopApproval {
        std::string id;
        const char* title;
        std::vector<std::string> targets;
        std::function<nlohmann::json()> execute;
        cymcp::Clock::time_point expires;
        bool opened = false;
    };
    std::unique_ptr<DesktopTransport> desktop_;
    cymcp::LocalAccessProfile desktop_profile_ = cymcp::LocalAccessProfile::local_controlled;
    AppUpdates& updates_;
    bool presented_ = false;
    bool preferences_ready_ = true;
    std::filesystem::path desktop_data_;
    std::string desktop_scan_id_;
    std::optional<DesktopApproval> desktop_approval_;
    std::deque<nlohmann::json> desktop_outcomes_;
#ifdef CYDSIZE_UI_PREVIEW
    std::vector<std::string> preview_clicks_;
    std::string preview_selection_;
    std::string preview_question_;
    std::filesystem::path preview_data_;
    bool preview_cancel_question_=false;
    unsigned preview_streamed_frames_=0;
    unsigned preview_detection_frames_=0,preview_concurrent_frames_=0;
    nlohmann::json preview_steps_=nlohmann::json::array();
    std::unordered_map<std::string,ImVec2> preview_targets_;
    std::size_t preview_step_=0;
    unsigned preview_phase_=0;
#endif
    bool capture_ = false;
    cydsize::Scanner scanner_;
    cydsize::ScanOptions scan_options_;
    bool automatic_scan_threads_=true;
    std::vector<cydsize::Drive> drives_;
    std::array<char, 32768> path_{};
    std::array<char, 256> search_{};
    std::string language_ = "en", theme_ = "navy";
    float text_scale_ = 1.0f;
    int page_ = 0, sort_column_ = 1;
    int percentage_base_ = 0;
    bool sort_descending_ = true, was_running_ = false, show_only_folders_ = false;
    bool desktop_sort_dirty_ = false;
    bool show_map_ = false, show_details_ = false;
    bool folder_view_ = false, row_folder_view_ = false, reset_scroll_ = false;
    explorer_model::Navigation navigation_;
    cydsize::NodeId selected_ = 0, pending_folder_ = cydsize::no_node;
    std::filesystem::path initial_folder_;
    std::unordered_set<std::string> type_filters_, cached_types_;
    std::array<char, 256> type_search_{};
    std::optional<explorer_model::FilterIndex> filter_build_;
    std::filesystem::path pending_scan_;
    bool pending_browse_ = false, pending_csv_ = false, pending_json_ = false;
    std::uint64_t cache_revision_ = UINT64_MAX;
    double cache_time_ = -1;
    std::string cached_search_;
    std::unordered_map<cydsize::NodeId, std::vector<cydsize::NodeId>> sorted_;
    std::vector<unsigned char> matching_;
    std::vector<std::uint64_t> matching_bytes_;
    std::filesystem::path pending_properties_;
    std::unordered_set<cydsize::NodeId> expanded_{0};
    std::vector<std::pair<cydsize::NodeId, unsigned>> flat_rows_;
    bool rows_dirty_ = true;
    cydsize::NodeId row_scope_ = cydsize::no_node, map_scope_ = cydsize::no_node;
    std::vector<cydsize::NodeId> map_ids_;
    std::vector<long double> map_prefix_;
    bool row_folder_filter_ = false;
    std::unique_ptr<cydsize::TrashQueue> trash_;
    cydsize::TrashSnapshot trash_view_;
    std::uint64_t trash_revision_ = UINT64_MAX;
    std::unordered_map<std::string, std::size_t> tasks_by_path_;
    std::unordered_map<cydsize::NodeId, std::size_t> node_tasks_;
    std::unordered_set<cydsize::NodeId> selected_nodes_;
    cydsize::NodeId selection_anchor_ = cydsize::no_node;
    std::vector<cydsize::NodeId> largest_order_;
    std::vector<cydsize::TrashRequest> pending_recycles_;
    std::vector<std::string> pending_cancels_;
    std::unordered_set<std::string> selected_tasks_;
    std::array<char,256> task_search_{};
    std::int64_t scan_started_at_ = 0;
    std::string scan_root_key_;
    bool scan_dirty_ = false;
    bool tasks_opened_ = false;
    cydsize::NodeId context_node_=cydsize::no_node;
    std::string alert_id_;
    bool open_history_=false;
    std::vector<cydsize::TrashEntry> resolution_targets_;
    std::future<std::vector<cydsize::TrashEntry>> deletion_review_;
    struct AccessDialog {
        std::filesystem::path root;
        std::atomic_bool stop{false};
        std::optional<access_repair::Plan> plan;
        std::optional<access_repair::Report> result;
        // Futures finish before the plan and the cancellation flag are destroyed.
        std::future<access_repair::Plan> scanning;
        std::future<access_repair::Report> applying;
        unsigned long failure=0;
        bool opened=false;
    };
    std::unique_ptr<AccessDialog> access_;
    std::string access_issue_;
    cydsize::TrashResolution resolution_=cydsize::TrashResolution::normal;
    bool resolution_opened_=false;
    std::unordered_set<std::string> unresolved_;
    int problem_filter_=0;
    std::string task_message_;
    std::size_t task_message_count_=0;
};
