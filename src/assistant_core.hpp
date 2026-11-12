#pragma once
#include <windows.h>
#include <nlohmann/json.hpp>
#include <filesystem>
#include <array>

// Owned SDK companion; provider discovery never blocks the native UI.
class AssistantCore {
public:
    explicit AssistantCore(bool transient=false);
    ~AssistantCore();
    bool configured() const;
    void save();
    void save_key();
    void select_provider(const std::string& id);
    const nlohmann::json* selected_provider() const;
    void start(const std::string& prompt,const nlohmann::json& context,bool detect=false);
    void poll();
    void cancel();
    bool busy() const { return process_!=nullptr; }
    bool detecting() const { return busy()&&action_=="detect"; }
    bool detection_started=false,detected=false;
    std::string provider,state,answer,error;
    std::array<char,256> model{};
    std::array<char,4096> api_key{};
    nlohmann::json providers=nlohmann::json::array();
#ifdef CYDSIZE_UI_PREVIEW
    void preview_providers(const nlohmann::json& values);
#endif
private:
    void clear_work();
    void read_status();
    void adopt_inventory(const nlohmann::json& values);
    std::filesystem::path config_path_,work_;
    nlohmann::json models_=nlohmann::json::object();
    std::string action_;
    bool transient_=false,inventory_loaded_=false,cancelling_=false;
    HANDLE process_=nullptr,job_=nullptr;
    ULONGLONG polled_=0;
};
