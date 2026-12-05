#include <cydsize/scanner.hpp>
#include "automation.hpp"
#include "insight_session.hpp"
#include <windows.h>
#include <iostream>
#include <fstream>
#include <stdexcept>
#include <filesystem>

namespace {
std::atomic_bool interrupted{false};
BOOL WINAPI control(DWORD) { interrupted = true; return TRUE; }

using cymcp::Json;

void help() {
    std::cout <<
        "CyDSize 0.2.12 / CyMCPSDK " << cymcp::version << "\n"
        "  cydsize-cli drives\n"
        "  cydsize-cli scan PATH [--json FILE] [--csv FILE] [--threads auto|1..8]\n"
        "                       [--limit 100] [--max-nodes 80000000] [--progress] [--compatible-reader]\n"
        "  cydsize-cli [OPTIONS] list-operations | describe [NAME] | describe-operation NAME\n"
        "  cydsize-cli [OPTIONS] invoke NAME [--params JSON | --params-file FILE] [--timeout SECONDS]\n"
        "  cydsize-cli [OPTIONS] mcp | stdio | serve [--port PORT]\n"
        "  OPTIONS: --data-dir DIR --read-only --allow-export --spool --compact\n"
        "           --direct-tools --code-mode --no-code-mode --documentation-index FILE\n"
        "           --no-documentation (defaults: embedded Code Mode and lazy documentation index)\n"
        "           --metrics FILE --cache-ttl SECONDS --report-ttl SECONDS\n"
        "  MCP uses stdio. Serve binds only to loopback and requires CYMCP_TOKEN (32+ characters).\n";
}

Json parse_parameters(std::string text) {
    if (text.starts_with("\xef\xbb\xbf")) text.erase(0, 3);
    return cymcp::parse_json(text);
}

std::string environment(const wchar_t* name) {
    const auto size = GetEnvironmentVariableW(name, nullptr, 0);
    if (!size) return {};
    std::wstring value(size, L'\0');
    const auto copied = GetEnvironmentVariableW(name, value.data(), size);
    if (!copied || copied >= size) return {};
    value.resize(copied);
    return cydsize::utf8(value);
}

int run_automation(int argc, wchar_t** argv) {
    using namespace cydsize;
    using cymcp::Error;
    auto options = automation_environment_options();
    std::string connect;
    int index = 1;
    auto next = [&]() -> std::wstring {
        if (index >= argc) throw Error("InvalidArguments", "Option requires a value");
        return argv[index++];
    };
    while (index < argc && std::wstring_view(argv[index]).starts_with(L"--")) {
        const auto flag = next();
        if (flag == L"--read-only") options.read_only = true;
        else if (flag == L"--allow-export") options.allow_export = true;
        else if (flag == L"--spool") options.disk_spool = true;
        else if (flag == L"--compact") options.compact = true;
        else if (flag == L"--direct-tools") options.compact = false;
        else if (flag == L"--code-mode") options.code_mode = true;
        else if (flag == L"--no-code-mode") options.code_mode = false;
        else if (flag == L"--no-documentation") options.documentation = false;
        else if (flag == L"--documentation-index") options.documentation_index = next();
        else if (flag == L"--data-dir") options.directory = next();
        else if (flag == L"--metrics") options.performance_log = next();
        else if (flag == L"--cache-ttl") {
            const auto seconds = std::stoll(next());
            if (seconds < 0 || seconds > 3600) throw Error("InvalidArguments", "Invalid cache TTL");
            options.discovery_ttl = std::chrono::seconds(seconds);
        } else if (flag == L"--report-ttl") {
            const auto seconds = std::stoll(next());
            if (seconds < 1 || seconds > 86400) throw Error("InvalidArguments", "Invalid report TTL");
            options.report_ttl = std::chrono::seconds(seconds);
        } else if (flag == L"--connect") connect = utf8(next());
        else if (flag == L"--help") { help(); return 0; }
        else throw Error("InvalidArguments", "Unknown automation option");
    }
    const auto command = utf8(next());
    if (index < argc && std::wstring_view(argv[index]) == L"--help") { help(); return 0; }
    const auto token = environment(L"CYMCP_TOKEN");
    if (!connect.empty() && (options.read_only || options.allow_export || !options.compact || !options.documentation ||
            !options.documentation_index.empty() ||
            !options.directory.empty() || options.disk_spool || !options.performance_log.empty()))
        throw Error("InvalidArguments", "Configure permissions and storage on the server when using --connect");
    std::unique_ptr<Automation> local;
    if (connect.empty()) local = std::make_unique<Automation>(options);
    cymcp::CallContext context;
    std::jthread watch([&](std::stop_token stop) {
        while (!stop.stop_requested()) {
            if (interrupted) { context.cancellation.cancel(); return; }
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
    });
    auto call = [&](Json request) -> Json {
        if (local) {
            // /v1 and CLI retain their historical catalogue; gateway operations are
            // also invocable for discovery, grep and Code Mode in a JSONL session.
            if (request.value("method", "") == "invoke" && request.value("name", "").rfind("cy_", 0) == 0) {
                const auto name = request.at("name").get<std::string>();
                if (name == "cy_tools_search" || name == "cy_tools_describe" || name == "cy_tools_call" ||
                    name == "cy_resources_read" || name == "cy_resources_grep" || name == "cy_tools_execute")
                    return local->tools()->invoke(name, request.value("arguments", Json::object()), context);
            }
            return cymcp::dispatch_app(*local->registry(), request, context);
        }
        const auto url = cymcp::parse_url(connect);
        if (url.scheme != "http" || !url.loopback)
            throw Error("AccessDenied", "Use a loopback HTTP URL");
        cymcp::HttpRequest http;
        http.url = connect;
        if (url.target == "/") http.url += http.url.back() == '/' ? "v1" : "/v1";
        http.method = "POST";
        http.headers = {{"Content-Type", "application/json"}};
        if (!token.empty()) http.headers["Authorization"] = "Bearer " + token;
        http.body = request.dump();
        auto reply = cymcp::HttpClient().perform(http, context.cancellation);
        if (reply.status == 401 || reply.status == 403)
            throw Error("AccessDenied", "HTTP authentication failed");
        auto result = cymcp::parse_json(reply.body, 16 * 1024 * 1024);
        if (reply.status == 200) return result;
        if (result.contains("error") && result.at("error").is_object()) {
            const auto& error = result.at("error");
            throw Error(error.value("code", "NetworkError"), error.value("message", "HTTP call failed"));
        }
        throw Error("NetworkError", "HTTP call failed");
    };
    auto print = [](const Json& result) {
        std::cout << result.dump(-1, ' ', false, Json::error_handler_t::replace) << '\n' << std::flush;
    };
    if (command == "mcp" || command == "serve") {
        if (!local) throw Error("InvalidArguments", "This server requires a local data directory");
        cymcp::McpServer server(*local->tools(), "CyDSize", local->server_options());
        if (command == "mcp") {
            if (index != argc) throw Error("InvalidArguments", "Unexpected MCP arguments");
            server.serve_stdio(std::cin, std::cout);
        } else {
            if (token.size() < 32) throw Error("AuthenticationRequired", "Set CYMCP_TOKEN to a strong token (32+ characters)");
            int port = 8766;
            if (index < argc && std::wstring_view(argv[index]) == L"--port") ++index;
            if (index < argc) port = std::stoi(next());
            if (port < 0 || port > 65535 || index != argc) throw Error("InvalidArguments", "Invalid port");
            cymcp::LocalHttpServer http(token, [&](const Json& request, const cymcp::CallContext& ctx) {
                if (request.contains("jsonrpc")) return server.handle(request, ctx);
                return cymcp::dispatch_app(*local->registry(), request, ctx);
            });
            std::cerr << "CyDSize listening on http://127.0.0.1:" << http.start(port) << " (/mcp, /v1)\n";
            while (!interrupted) std::this_thread::sleep_for(std::chrono::milliseconds(50));
            http.stop();
        }
        return 0;
    }
    if (command == "stdio" || command == "jsonl") {
        std::string line;
        while (std::getline(std::cin, line)) {
            try { print(call(parse_parameters(std::move(line)))); }
            catch (const Error& error) { print({{"error", {{"code", error.code}, {"message", error.what()}}}}); }
            catch (const std::exception&) { print({{"error", {{"code", "InvalidRequest"}}}}); }
        }
        return 0;
    }
    if (command == "describe" || command == "list-operations" || command == "describe-operation") {
        const auto name = index < argc ? utf8(next()) : std::string{};
        if (index != argc || (command == "describe-operation" && name.empty()))
            throw Error("InvalidArguments", "Expected one operation name");
        auto description = call({{"method", "describe"}});
        auto& operations = description.at("operations");
        if (name.empty()) print(command == "describe" ? description : operations);
        else {
            for (const auto& operation : operations) {
                if (operation.value("name", "") == name) { print(operation); return 0; }
            }
            throw Error("UnknownOperation", "Operation is not in the catalogue");
        }
        return 0;
    }
    if (command == "list-models" || command == "list-backends") { print(Json::array()); return 0; }
    if (command == "diagnose") {
        print({{"sdkVersion", cymcp::version}, {"sdkRevision", CYDSIZE_MCP_REVISION},
            {"platform", cymcp::platform_id()}, {"transports", {"stdio", "http-loopback"}}});
        return 0;
    }
    if (command != "invoke" && command != "estimate" && command != "can-run")
        throw Error("InvalidArguments", "Unknown command. Use --help.");
    const auto name = utf8(next());
    auto args = Json::object();
    while (index < argc) {
        const auto option = next();
        if (option == L"--params-file" || (index == argc && !option.starts_with(L"--"))) {
            std::ifstream input(option == L"--params-file" ? next() : option, std::ios::binary);
            if (!input) throw Error("FileError", "Cannot read arguments file");
            std::string text(1024 * 1024 + 1, '\0');
            input.read(text.data(), text.size());
            text.resize(static_cast<std::size_t>(input.gcount()));
            args = parse_parameters(std::move(text));
        } else if (option == L"--params") {
            args = parse_parameters(utf8(next()));
        } else if (option == L"--timeout") {
            const auto seconds = std::stoll(next());
            if (seconds < 1 || seconds > 86400) throw Error("InvalidArguments", "Invalid timeout");
            context.cancellation.deadline = cymcp::Clock::now() + std::chrono::seconds(seconds);
        } else if (option == L"--backend" || option == L"--model") {
            if (!next().empty()) throw Error("InvalidArguments", "Native disk analysis has no backend or model selector");
        } else {
            throw Error("InvalidArguments", "Unknown invocation option");
        }
    }
    if (command != "invoke") {
        if (!local || (name != "scan_directory" && name != "op_scan_directory"))
            throw Error("InvalidArguments", "Estimate is available for local disk scans");
        const auto estimate = local->estimate(args);
        if (command == "can-run") {
            const bool allowed = !options.read_only && estimate.at("canRun").get<bool>();
            print({{"canRun", allowed}, {"status", allowed ? "CanRun" :
                options.read_only ? "AccessDenied" : "InsufficientRAM"}, {"estimate", estimate}});
        } else {
            print(estimate);
        }
        return 0;
    }
    auto result = call({{"method", "invoke"}, {"name", name}, {"arguments", args}});
    if (local && name == "op_scan_directory")
        result = local->wait_for_job(result.at("jobId"), context);
    print(result);
    if (result.is_object()) {
        const auto state = result.value("state", "");
        if (state == "Cancelled") return 130;
        if (state == "Failed" || state == "Interrupted") {
            if (result.contains("error")) std::cerr << result.at("error").dump() << '\n';
            return 1;
        }
    }
    return 0;
}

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
    cydsize::InsightSession insight;
    CYMCP_INSIGHT_THREAD_NAME("CyDSize/CLI");
    CYMCP_INSIGHT_SCOPE("CyDSize/CLI/Run");
    using namespace cydsize;
    try {
        SetConsoleCtrlHandler(control, TRUE);
        if (argc < 2 || std::wstring(argv[1]) == L"--help") {
            help();
            return 0;
        }
        if (std::wstring(argv[1]) == L"drives") {
            std::cout << Automation::list_drives().dump(2) << '\n'; return 0;
        }
        if (std::wstring(argv[1]) != L"scan") return run_automation(argc, argv);
        if (argc < 3) throw std::invalid_argument("Expected scan PATH");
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
    } catch (const cymcp::Error& error) {
        std::cerr << Json({{"error", {{"code", error.code}, {"message", error.what()}}}})
            .dump(-1, ' ', false, Json::error_handler_t::replace) << '\n';
        return error.code == "Cancelled" ? 130 : 1;
    } catch (const std::exception& e) {
        try {
            std::cerr << nlohmann::json({{"error", e.what()}}).dump(-1, ' ', false, nlohmann::json::error_handler_t::replace) << '\n';
        } catch (const std::bad_alloc&) {
            std::cerr << "{\"error\":\"Out of memory\"}\n";
        }
        return 1;
    }
}
