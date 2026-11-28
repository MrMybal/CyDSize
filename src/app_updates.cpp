#include "app_updates.hpp"
#include <cyui/Core.h>
#include <cymcp/process.hpp>
#include <chrono>

AppUpdates::~AppUpdates() {
    cancellation_.cancel();
    if (job_.valid()) job_.wait();
    if (updater_job_) CloseHandle(updater_job_);
}

void AppUpdates::start(const std::filesystem::path& directory, std::string previous_version) {
    const auto installed = directory / L"_cyinstall";
    std::error_code error;
    if (!std::filesystem::is_regular_file(installed / L"app-install.json", error)) return;
    engine_ = installed / L"cyinstall.exe";
    ui_ = installed / L"cyinstall-ui.exe";
    if (!std::filesystem::is_regular_file(engine_, error) || !std::filesystem::is_regular_file(ui_, error)) {
        status_ = "CyInstaller is unavailable.";
        ui_.clear();
        return;
    }
    previous_version_ = std::move(previous_version);
    run(Stage::startup, {"startup"});
}

void AppUpdates::run(Stage stage, std::vector<std::string> arguments) {
    stage_ = stage;
    arguments.insert(arguments.begin(), "--json");
    auto cancellation = cancellation_;
    cancellation.deadline = cymcp::Clock::now() + std::chrono::seconds(90);
    try {
        job_ = std::async(std::launch::async, [engine = engine_, args = std::move(arguments), cancellation] {
            const cymcp::ProcessOptions options{.executable = engine, .arguments = args,
                .cwd = engine.parent_path(), .max_line_bytes = 1024 * 1024, .max_queue_bytes = 2 * 1024 * 1024};
            cymcp::Process process(options);
            process.close_input();
            cymcp::ProcessLine line;
            Result result;
            while (process.next(line, cancellation)) {
                if (line.stderr_stream) continue;
                const auto event = cymcp::Json::parse(line.text, nullptr, false);
                if (!event.is_object() || event.value("type", "") != std::string_view("result")) continue;
                result.status = event.value("status", "");
                result.version = event.value("latest_version", "");
                result.message = event.value("message", "");
            }
            result.code = process.wait(cancellation);
            return result;
        });
    } catch (const std::exception&) {
        stage_ = Stage::idle;
        status_ = "CyInstaller could not be started.";
    }
}

bool AppUpdates::open_window(bool rollback) {
    // Only a Windows path (which cannot contain a quote), fixed flags and a numeric PID.
    const std::wstring action = rollback ? L"startup" : L"update ui";
    auto command = L"\"" + ui_.wstring() + L"\" " + action + L" --wait-pid " +
                   std::to_wstring(GetCurrentProcessId()) + L" --relaunch";
    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION process{};
    const HANDLE updater_job = CreateJobObjectW(nullptr, nullptr);
    if (!updater_job || !CreateProcessW(ui_.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED,
                                      nullptr, ui_.parent_path().c_str(), &startup, &process)) {
        if (updater_job) CloseHandle(updater_job);
        status_ = "CyInstaller could not be started.";
        return false;
    }
    // CyInstaller relocates the UI to a separate process so it can replace the installed engine.
    const bool started = AssignProcessToJobObject(updater_job, process.hProcess) &&
                         ResumeThread(process.hThread) != static_cast<DWORD>(-1);
    if (!started) TerminateProcess(process.hProcess, 1);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    if (!started) {
        CloseHandle(updater_job);
        status_ = "CyInstaller could not be started.";
        return false;
    }
    updater_job_ = updater_job;
    status_ = nullptr;
    return true;
}

void AppUpdates::check() {
    if (!previous_version_.empty()) {
        const auto message = std::string(cyui::tr("CyDSize was updated from version")) + " " + previous_version_;
        cyui::notify(message.c_str(), cyui::Tone::success);
        previous_version_.clear();
    }
    run(Stage::check, {"check", "--auto"});
}

void AppUpdates::poll(HWND window, bool ready, bool storage_failed) {
    JOBOBJECT_BASIC_ACCOUNTING_INFORMATION processes{};
    if (updater_job_ && QueryInformationJobObject(updater_job_, JobObjectBasicAccountingInformation,
                                                  &processes, sizeof(processes), nullptr) &&
        processes.ActiveProcesses == 0) {
        CloseHandle(updater_job_);
        updater_job_ = nullptr;
    }
    if (job_.valid() && job_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        const auto finished = stage_;
        stage_ = Stage::idle;
        Result result;
        try { result = job_.get(); } catch (const std::exception& error) { result.message = error.what(); }
        last_code_ = result.code;
        last_message_ = std::move(result.message);
        if (finished == Stage::startup) {
            if (result.code == 103) {
                if (open_window(true)) PostMessageW(window, WM_CLOSE, 0, 0);
                return;
            }
            if (result.code == 0 && (result.status == "ok" || result.status == "pending")) {
                needs_confirmation_ = result.status == "pending";
                stage_ = Stage::waiting_for_data;
            } else {
                status_ = "CyInstaller could not check startup.";
            }
        } else if (finished == Stage::confirm) {
            if (result.code == 0) check();
            else status_ = "CyInstaller could not confirm startup.";
        } else if (result.code == 100 || result.code == 102) {
            available_version_ = std::move(result.version);
            status_ = "A CyDSize update is available.";
            cyui::notify(cyui::tr(status_).c_str(), cyui::Tone::info);
        } else if (result.code != 0) {
            status_ = "The automatic update check failed.";
        } else if (result.status == "up_to_date") {
            status_ = "CyDSize is up to date.";
        }
    }
    if (stage_ == Stage::waiting_for_data) {
        if (storage_failed && needs_confirmation_) {
            status_ = "Startup could not be confirmed because application data did not load.";
            stage_ = Stage::idle;
        } else if (ready || (storage_failed && !needs_confirmation_)) {
            if (needs_confirmation_) run(Stage::confirm, {"confirm"});
            else check();
        }
    }
}

cymcp::Json AppUpdates::state() const {
    return {{"managed", !engine_.empty()}, {"busy", stage_ != Stage::idle || updater_job_ != nullptr},
            {"status", status_ ? status_ : ""}, {"code", last_code_}, {"message", last_message_},
            {"availableVersion", available_version_}};
}

bool AppUpdates::request_update() {
    if (stage_ != Stage::idle || updater_job_ || ui_.empty()) return false;
    if (!open_window(false)) return false;
    available_version_.clear();
    return true;
}

void AppUpdates::draw() {
    if (engine_.empty() || !cyui::beginSection(cyui::tr("Updates").c_str())) return;
    if (status_) {
        cyui::textDim("%s", cyui::tr(status_).c_str());
        if (!available_version_.empty()) cyui::textDim("%s", available_version_.c_str());
    }
    {
        cyui::ScopedDisabled disabled(stage_ != Stage::idle || updater_job_ || ui_.empty());
        const auto label = cyui::tr("Check for updates") + "##check_updates";
        if (cyui::button(label.c_str())) {
            request_update();
        }
    }
    cyui::endSection();
}
