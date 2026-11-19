#pragma once
#include <windows.h>
#include <nlohmann/json.hpp>
#include <filesystem>
#include <array>
#include <future>
#include <cymcp/chat_ui.hpp>
#include "automation.hpp"

// SDK controller and local provider preferences, owned by the UI thread.
class AssistantCore {
public:
    explicit AssistantCore(bool transient=false);
    ~AssistantCore();
    bool configured() const;
    void save();
    void save_key();
    void select_provider(const std::string& id);
    const nlohmann::json* selected_provider() const;
    void discover();
    void open(const nlohmann::json& context, bool restore);
    void send(std::string prompt);
    void draw_chat();
    void approve_folder(std::filesystem::path root);
    void use_desktop(std::shared_ptr<cydsize::Automation> automation) { automation_ = std::move(automation); desktop_ = true; }
    void poll();
    void cancel();
    void disconnect() { if (connected() && !busy()) chat_.disconnect(); }
    bool busy() const { return detecting() || chat_.state().busy; }
    bool detecting() const { return discovery_.valid(); }
    bool connected() const { return chat_.state().connected; }
    const cymcp::ChatViewState& chat_state() const { return chat_.state(); }
    bool detection_started=false,detected=false;
    std::string provider,state,answer,error;
    std::array<char,256> model{};
    std::array<char,4096> api_key{};
    std::filesystem::path approved_root;
    int context_kib=0;
    nlohmann::json providers=nlohmann::json::array();
#ifdef CYDSIZE_UI_PREVIEW
    void preview_providers(const nlohmann::json& values);
    void preview_fixture(const std::filesystem::path& base, const std::string& ollama_endpoint);
#endif
private:
    void adopt_inventory(const nlohmann::json& values);
    std::filesystem::path config_path_,data_path_;
    nlohmann::json models_=nlohmann::json::object();
    bool transient_=false;
    bool has_chat_=false;
    std::uint64_t chat_revision_=0;
    cymcp::Cancellation discovery_cancel_;
    std::future<std::vector<cymcp::DiscoveredConnection>> discovery_;
    std::vector<cymcp::DiscoveredConnection> connections_;
    std::shared_ptr<cydsize::Automation> automation_;
    bool desktop_ = false;
    std::shared_ptr<cymcp::ProviderRegistry> registry_=std::make_shared<cymcp::ProviderRegistry>();
    cymcp::ChatController chat_{registry_};
    cymcp::ChatPanel panel_{chat_};
};
