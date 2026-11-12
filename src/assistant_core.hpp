#pragma once
#include <windows.h>
#include <nlohmann/json.hpp>
#include <filesystem>
#include <array>

// Native UI client of the application's bundled CyToolsCore SDK companion.
class AssistantCore {
public:
    AssistantCore();
    ~AssistantCore();
    bool configured() const;
    void save();
    void start(const std::string& prompt,const nlohmann::json& context,bool diagnose=false);
    void poll();
    void cancel();
    bool busy() const { return process_!=nullptr; }
    std::array<char,2048> url{};
    std::array<char,4096> token{};
    std::array<char,256> operation{},prompt_field{},backend{},model{};
    std::array<char,16384> parameters{};
    std::string state,answer,error;
private:
    void clear_work();
    void read_status();
    std::filesystem::path config_path_,work_;
    std::wstring credential_target_;
    bool has_credential_=false;
    HANDLE process_=nullptr;
    ULONGLONG polled_=0;
    bool cancelling_=false;
};
