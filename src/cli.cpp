#include <cydsize/scanner.hpp>
#include <nlohmann/json.hpp>
#include <windows.h>
#include <iostream>
#include <fstream>
#include <stdexcept>

namespace { std::atomic_bool interrupted{false}; BOOL WINAPI control(DWORD) { interrupted = true; return TRUE; } }
int wmain(int argc, wchar_t** argv) {
    using namespace cydsize;
    try {
        SetConsoleCtrlHandler(control, TRUE);
        if (argc < 2 || std::wstring(argv[1]) == L"--help") {
            std::cout << "CyDSize 0.2.5\n  cydsize-cli drives\n  cydsize-cli scan PATH [--json FILE] [--csv FILE] [--threads 1..8] [--limit 100] [--max-nodes 80000000] [--progress]\n";
            return 0;
        }
        if (std::wstring(argv[1]) == L"drives") {
            nlohmann::json value = nlohmann::json::array();
            for (const auto& d : drives()) value.push_back({{"path", d.path}, {"label", d.label}, {"filesystem", d.filesystem}, {"totalBytes", d.total}, {"freeBytes", d.free}, {"type", d.type}});
            std::cout << value.dump(2) << '\n'; return 0;
        }
        if (std::wstring(argv[1]) != L"scan" || argc < 3) throw std::invalid_argument("Expected scan PATH or drives");
        ScanOptions options; std::filesystem::path json_path, csv_path;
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
            if (i + 1 >= argc) throw std::invalid_argument("Missing option value");
            if (option == L"--json") json_path = argv[++i];
            else if (option == L"--csv") csv_path = argv[++i];
            else if (option == L"--threads") options.threads = static_cast<unsigned>(integer(argv[++i], 8));
            else if (option == L"--max-nodes") options.max_nodes = static_cast<std::uint32_t>(integer(argv[++i], 100'000'000));
            else if (option == L"--limit") limit = static_cast<std::size_t>(integer(argv[++i], 100'000));
            else throw std::invalid_argument("Unknown option");
        }
        Scanner scanner; scanner.start(argv[2], options);
        while (scanner.running()) {
            if (interrupted) scanner.cancel();
            if (progress) scanner.visit([](const ScanResult& r) {
                std::cerr << nlohmann::json({{"files", r.nodes[0].files}, {"bytes", r.nodes[0].bytes}, {"elapsedSeconds", r.elapsed_seconds}}).dump() << '\n';
            });
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        scanner.wait(); auto result = scanner.snapshot();
        if (!json_path.empty()) write_json(result, json_path, limit);
        if (!csv_path.empty()) write_csv(result, csv_path);
        std::cout << summary_json(result, limit) << '\n';
        return result.state == ScanState::failed ? 1 : result.state == ScanState::cancelled ? 130 : result.state == ScanState::limited ? 3 : 0;
    } catch (const std::exception& e) {
        std::cerr << nlohmann::json({{"error", e.what()}}).dump() << '\n'; return 1;
    }
}
