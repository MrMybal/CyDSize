#pragma once

#include <cymcp/core.hpp>
#include <windows.h>
#include <filesystem>
#include <future>
#include <string>
#include <vector>

class AppUpdates {
public:
    ~AppUpdates();
    void start(const std::filesystem::path& directory, std::string previous_version);
    void poll(HWND window, bool ready, bool storage_failed);
    void draw();
    bool request_update();
    cymcp::Json state() const;

private:
    enum class Stage { idle, startup, waiting_for_data, confirm, check };
    struct Result {
        int code = -1;
        std::string status;
        std::string version;
        std::string message;
    };

    void run(Stage stage, std::vector<std::string> arguments);
    void check();
    bool open_window(bool rollback);

    std::filesystem::path engine_;
    std::filesystem::path ui_;
    std::future<Result> job_;
    cymcp::Cancellation cancellation_;
    HANDLE updater_job_ = nullptr;
    Stage stage_ = Stage::idle;
    bool needs_confirmation_ = false;
    std::string previous_version_;
    std::string available_version_;
    const char* status_ = nullptr;
    int last_code_ = 0;
    std::string last_message_;
};
