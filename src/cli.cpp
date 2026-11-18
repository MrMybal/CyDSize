#include <cydsize/scanner.hpp>
#include <nlohmann/json.hpp>
#include <windows.h>
#include <iostream>
#include <fstream>
#include <stdexcept>

namespace {
std::atomic_bool interrupted{false};
BOOL WINAPI control(DWORD) { interrupted = true; return TRUE; }

bool same_export(const std::filesystem::path& first, const std::filesystem::path& second) {
    namespace fs = std::filesystem;
    if (fs::exists(first) && fs::exists(second)) return fs::equivalent(first, second);
    auto filename = [](const fs::path& path) {
        auto name = path.filename().wstring();
        // Ordinary Win32 paths ignore trailing dots and spaces in the file name.
        if (path.native().rfind(L"\\\\?\\", 0) != 0) name.erase(name.find_last_not_of(L" .") + 1);
        return name;
    };
    const auto a = fs::absolute(first).lexically_normal().make_preferred();
    const auto b = fs::absolute(second).lexically_normal().make_preferred();
    const auto name_a = filename(a), name_b = filename(b);
    if (CompareStringOrdinal(name_a.c_str(), -1, name_b.c_str(), -1, TRUE) != CSTR_EQUAL) return false;
    const auto parent_a = a.parent_path(), parent_b = b.parent_path();
    if (parent_a != parent_b && !fs::equivalent(parent_a, parent_b)) return false;
    if (name_a == name_b) return true;
    HANDLE parent = CreateFileW(parent_a.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (parent == INVALID_HANDLE_VALUE) return true;
    FILE_CASE_SENSITIVE_INFO info{};
    const bool sensitive = GetFileInformationByHandleEx(parent, FileCaseSensitiveInfo, &info, sizeof(info))
                        && (info.Flags & FILE_CS_FLAG_CASE_SENSITIVE_DIR);
    CloseHandle(parent);
    return !sensitive;
}
}
int wmain(int argc, wchar_t** argv) {
    using namespace cydsize;
    try {
        SetConsoleCtrlHandler(control, TRUE);
        if (argc < 2 || std::wstring(argv[1]) == L"--help") {
            std::cout << "CyDSize 0.2.10\n  cydsize-cli drives\n  cydsize-cli scan PATH [--json FILE] [--csv FILE] [--threads auto|1..8] [--limit 100] [--max-nodes 80000000] [--progress] [--compatible-reader]\n";
            return 0;
        }
        if (std::wstring(argv[1]) == L"drives") {
            nlohmann::json value = nlohmann::json::array();
            for (const auto& d : drives()) value.push_back({{"path", d.path}, {"label", d.label}, {"filesystem", d.filesystem}, {"totalBytes", d.total}, {"freeBytes", d.free}, {"type", d.type}});
            std::cout << value.dump(2) << '\n'; return 0;
        }
        if (std::wstring(argv[1]) != L"scan" || argc < 3) throw std::invalid_argument("Expected scan PATH or drives");
        ScanOptions options;options.automatic_threads=true; std::filesystem::path json_path, csv_path;
        std::size_t limit = 100; bool progress = false;
        auto integer = [](const wchar_t* text, std::uint64_t maximum) {
            std::wstring value(text); std::size_t consumed = 0;
            if (value.empty() || value[0] == L'-') throw std::invalid_argument("Expected a positive integer");
            const auto number = std::stoull(value, &consumed);
            if (consumed != value.size() || number == 0 || number > maximum) throw std::invalid_argument("Integer outside allowed range");
            return number;
        };
        for (int i = 3; i < argc; ++i) {
            const std::wstring option(argv[i]);
            if (option == L"--progress") { progress = true; continue; }
            if (option == L"--compatible-reader") { options.bulk_directory_reads=false;continue; }
            if (i + 1 >= argc) throw std::invalid_argument("Missing option value");
            if (option == L"--json") json_path = argv[++i];
            else if (option == L"--csv") csv_path = argv[++i];
            else if (option == L"--threads") {const std::wstring value(argv[++i]);options.automatic_threads=value==L"auto";if(!options.automatic_threads)options.threads=static_cast<unsigned>(integer(value.c_str(),8));}
            else if (option == L"--max-nodes") options.max_nodes = static_cast<std::uint32_t>(integer(argv[++i], 100'000'000));
            else if (option == L"--limit") limit = static_cast<std::size_t>(integer(argv[++i], 100'000));
            else throw std::invalid_argument("Unknown option");
        }
        if (!json_path.empty() && !csv_path.empty() && same_export(json_path, csv_path))
            throw std::invalid_argument("JSON and CSV exports require different files");
        Scanner scanner; scanner.start(argv[2], options);
        while (scanner.running()) {
            if (interrupted) scanner.cancel();
            if (progress) scanner.visit([](const ScanResult& r) {
                std::cerr << nlohmann::json({{"files", r.nodes[0].files}, {"bytes", r.nodes[0].bytes}, {"elapsedSeconds", r.elapsed_seconds}}).dump() << '\n';
            });
            scanner.wait_for(std::chrono::milliseconds(100));
        }
        scanner.wait();
        ScanState state = ScanState::failed;
        scanner.visit([&](const ScanResult& result) {
            const auto summary = json_path.empty() ? summary_json(result, limit) : save_summary_json(result, json_path, limit);
            if (!csv_path.empty()) write_csv(result, csv_path);
            std::cout << summary << '\n';
            state = result.state;
        });
        return state == ScanState::failed ? 1 : state == ScanState::cancelled ? 130 : state == ScanState::limited ? 3 : 0;
    } catch (const std::exception& e) {
        try {
            std::cerr << nlohmann::json({{"error", e.what()}}).dump(-1, ' ', false, nlohmann::json::error_handler_t::replace) << '\n';
        } catch (const std::bad_alloc&) {
            std::cerr << "{\"error\":\"Out of memory\"}\n";
        }
        return 1;
    }
}
