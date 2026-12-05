#include "automation.hpp"
#include "agent_guide.hpp"
#include <cymcp/performance.hpp>
#include <cymcp/insight.hpp>
#ifdef CYMCP_HAS_CODE_MODE
#include <cymcp/code_mode.hpp>
#endif
#include <windows.h>
#include <algorithm>
#include <array>
#include <fstream>
#include <limits>
#include <set>
#include <map>

namespace cydsize {
using cymcp::CallContext;
using cymcp::Error;
using cymcp::Json;
namespace fs = std::filesystem;
using namespace std::chrono_literals;
namespace {
constexpr std::uint64_t scan_base = 64 * 1024 * 1024;
constexpr std::uint64_t bytes_per_node = 300;
constexpr std::size_t report_chunk = 32 * 1024;
constexpr std::size_t max_report_bytes = 4ULL * 1024 * 1024 * 1024;
constexpr std::size_t spool_bytes = 1024ULL * 1024 * 1024;

std::string categorized_name(const std::string& name) {
    static const std::map<std::string, std::string> names{
        {"list_drives", "volumes.list"}, {"op_list_drives", "volumes.list_job"},
        {"scan_directory", "scans.run"}, {"op_scan_directory", "scans.start"},
        {"cy_get_job", "jobs.get"}, {"cy_cancel_job", "jobs.cancel"},
        {"cy_export_job", "jobs.export"}, {"cy_finish_task", "jobs.finish"},
        {"read_report", "reports.read"}, {"open_report_resource", "reports.open"},
        {"read_report_resource", "reports.read_resource"}, {"search_help", "documentation.search_help"}};
    if (const auto it = names.find(name); it != names.end()) return it->second;
    if (name.rfind("desktop_", 0) == 0) return "desktop." + name.substr(8);
    return {};
}

void add_alias(cymcp::Registry& registry, cymcp::Operation operation) {
    const auto alias = categorized_name(operation.name);
    if (alias.empty()) return;
    const auto original = operation.name;
    operation.name = alias;
    // Re-enter the original registry: aliases cannot bypass its policy or validation.
    operation.handler = [&registry, original](const Json& args, const CallContext& ctx) {
        return registry.invoke(original, args, ctx);
    };
    registry.add(std::move(operation));
}

void configure_documentation(const fs::path& index, cymcp::ToolGatewayOptions& gateway,
                             cymcp::ResourceRegistry& resources) {
    CYMCP_INSIGHT_SCOPE("CyDSize/Documentation/Configure");
    if (index.empty()) return;
    std::ifstream input(index, std::ios::binary);
    if (!input) throw Error("FileError", "Cannot open documentation index");
    std::string text(1024 * 1024 + 1, '\0');
    input.read(text.data(), static_cast<std::streamsize>(text.size()));
    text.resize(static_cast<std::size_t>(input.gcount()));
    const auto config = cymcp::parse_json(text, 1024 * 1024);
    const auto& entries = config.at("entries");
    if (!entries.is_array() || entries.size() > 1024)
        throw Error("InvalidParameters", "Documentation entries must be an array of at most 1024 links");
    for (const auto& entry : entries) {
        cymcp::DocumentationLink link;
        link.id = entry.at("id").get<std::string>();
        link.title = entry.at("title").get<std::string>();
        link.uri = entry.at("uri").get<std::string>();
        link.kind = entry.value("kind", "app");
        link.format = entry.value("format", "link");
        link.mime_type = entry.value("mime_type", "text/plain");
        link.description = entry.value("description", "");
        link.language = entry.value("language", "");
        link.version = entry.value("version", "");
        if (entry.contains("path")) {
            // Only explicit host configuration grants file access. Inspect metadata here,
            // defer all content reads until resources/read or grep requests them.
            const auto path = fs::absolute(index.parent_path() / from_utf8(entry.at("path").get<std::string>()));
            const auto size = fs::file_size(path);
            const auto modified = fs::last_write_time(path);
            if (size > 32 * 1024 * 1024) throw Error("QuotaExceeded", "Documentation resource exceeds 32 MiB");
            resources.add({link.uri, link.title, link.description, link.mime_type,
                static_cast<std::size_t>(size), false, {},
                [path, size, modified](std::size_t offset, std::size_t length, const CallContext& ctx) {
                    CYMCP_INSIGHT_SCOPE("CyDSize/Documentation/Read");
                    ctx.cancellation.check();
                    if (fs::file_size(path) != size || fs::last_write_time(path) != modified)
                        throw Error("ResourceChanged", "Documentation changed; restart the host to register a new snapshot");
                    std::ifstream file(path, std::ios::binary);
                    if (!file) throw Error("FileError", "Cannot read documentation resource");
                    file.seekg(static_cast<std::streamoff>(offset));
                    std::string bytes(length, '\0');
                    file.read(bytes.data(), static_cast<std::streamsize>(length));
                    bytes.resize(static_cast<std::size_t>(file.gcount()));
                    ctx.cancellation.check();
                    return bytes;
                }});
        }
        gateway.documentation.push_back(std::move(link));
    }
}

std::string file_uri(const fs::path& path) {
    auto text = utf8(fs::absolute(path));
    std::replace(text.begin(), text.end(), '\\', '/');
    std::string uri = "file:///";
    constexpr char hex[] = "0123456789ABCDEF";
    for (const unsigned char c : text) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '/' || c == ':' || c == '.' || c == '-' || c == '_' || c == '~')
            uri += static_cast<char>(c);
        else { uri += '%'; uri += hex[c >> 4]; uri += hex[c & 15]; }
    }
    return uri;
}

void bundled_documentation(cymcp::ToolGatewayOptions& gateway, cymcp::ResourceRegistry& resources) {
    // The small guide is compiled into the binary. The full manual is a lazy link:
    // no document or filesystem access is needed to construct or search this index.
    resources.add({"cydsize://documentation/ai", "CyDSize agent guide",
        "On-demand APIs, result grep, embedded JavaScript and host permissions", "text/markdown",
        agent_guide.size(), false, {}, [](std::size_t offset, std::size_t length, const CallContext& context) {
            context.cancellation.check();
            return std::string(agent_guide.substr(offset, length));
        }});
    cymcp::DocumentationLink ai;
    ai.id = "ai-guide"; ai.title = "CyDSize agent guide";
    ai.uri = "cydsize://documentation/ai"; ai.kind = "ai"; ai.format = "markdown";
    ai.mime_type = "text/markdown"; ai.language = "en"; ai.version = CYDSIZE_VERSION;
    cymcp::DocumentationLink manual;
    manual.id = "app-manual"; manual.title = "CyDSize complete manual / Manuel complet";
    manual.uri = file_uri(executable_directory() / "Documentation" / "Documentation.html") + "#/en/automation";
    manual.format = "cydoc"; manual.mime_type = "text/html"; manual.version = CYDSIZE_VERSION;
    manual.description = "Offline manual in this application copy. French route: #/fr/automation.";
    gateway.documentation = {std::move(ai), std::move(manual)};
}

struct Handle {
    HANDLE value = INVALID_HANDLE_VALUE;
    ~Handle() { if (value != INVALID_HANDLE_VALUE) CloseHandle(value); }
};

std::string job_key(const std::string& id) {
    std::string key;
    if (id.size() == 36 && id[8] == '-' && id[13] == '-' && id[18] == '-' && id[23] == '-') {
        for (auto c : id) if (c != '-') key += c;
    } else {
        key = id;
    }
    if (key.size() != 32 || !std::all_of(key.begin(), key.end(), [](char c) {
            return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
        }))
        throw Error("InvalidParameters", "Invalid scan job ID");
    return key;
}

bool terminal(const Json& job) {
    const auto state = job.at("state").get<std::string>();
    return state != "Queued" && state != "Running";
}

void ensure_plain(const fs::path& path) {
    const auto attributes = GetFileAttributesW(path.c_str());
    if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_REPARSE_POINT))
        throw Error("UnsafePath", "Automation storage cannot use reparse points");
}

void write_state(const fs::path& path, const Json& value) {
    const auto temporary = path.parent_path() / ("record-" + cymcp::random_token(16) + ".tmp");
    const auto data = value.dump(-1, ' ', false, Json::error_handler_t::replace);
    try {
        {
            std::ofstream out(temporary, std::ios::binary);
            out << data;
            out.close();
            if (!out) throw Error("FileError", "Cannot persist scan state");
        }
        for (unsigned retry = 0; retry != 10; ++retry) {
            if (MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                return;
            const auto error = GetLastError();
            if (error != ERROR_SHARING_VIOLATION && error != ERROR_ACCESS_DENIED) break;
            std::this_thread::sleep_for(10ms);
        }
        throw Error("FileError", "Cannot replace scan state");
    } catch (...) {
        std::error_code ignored;
        fs::remove(temporary, ignored);
        throw;
    }
}

Json read_job_state(const fs::path& path) {
    Handle input;
    // Progress and cancellation publish state by replacing the file. Share delete so a
    // reader can finish its snapshot while the next version is installed.
    for (unsigned attempt = 0; attempt != 10; ++attempt) {
        input.value = CreateFileW(path.c_str(), GENERIC_READ,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
            FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
        if (input.value != INVALID_HANDLE_VALUE) break;
        const auto error = GetLastError();
        if (error != ERROR_ACCESS_DENIED && error != ERROR_SHARING_VIOLATION &&
            error != ERROR_FILE_NOT_FOUND && error != ERROR_DELETE_PENDING) break;
        std::this_thread::sleep_for(10ms);
    }
    if (input.value == INVALID_HANDLE_VALUE) throw Error("JobNotFound", "Scan job is unavailable");
    std::array<char, 8192> buffer;
    std::string data;
    DWORD count = 0;
    do {
        if (!ReadFile(input.value, buffer.data(), static_cast<DWORD>(buffer.size()), &count, nullptr))
            throw Error("FileError", "Cannot read scan state");
        data.append(buffer.data(), count);
    } while (count != 0);
    return Json::parse(data);
}

Json object_schema(Json fields = Json::object(), Json required = Json::array(), bool additional = false) {
    if (fields.is_null()) fields = Json::object();
    if (required.is_null()) required = Json::array();
    return {{"type", "object"}, {"properties", std::move(fields)}, {"required", std::move(required)},
            {"additionalProperties", additional}};
}

Json integer(std::uint64_t minimum, std::uint64_t maximum) {
    return {{"type", "integer"}, {"minimum", minimum}, {"maximum", maximum}};
}

Json string(std::size_t maximum = 32768) {
    return {{"type", "string"}, {"minLength", 1}, {"maxLength", maximum}};
}

const Json& scan_schema() {
    static const auto schema = object_schema({{"path", string()}, {"threads", integer(1, 8)},
        {"maxNodes", integer(1, 100'000'000)}, {"limit", integer(1, 100'000)},
        {"compatibleReader", {{"type", "boolean"}}}}, {"path"});
    return schema;
}

Json job_schema() {
    return object_schema({{"jobId", string(36)}, {"state", string(16)},
        {"progress", {{"type", "object"}}}}, {"jobId", "state", "progress"}, true);
}

// Prevent an unlimited retained tree from exhausting the machine when an external
// caller leaves the limit blank. The admission check runs again at execution time.
std::uint64_t ram_available() {
    MEMORYSTATUSEX memory{sizeof(memory)};
    if (!GlobalMemoryStatusEx(&memory))
        throw Error("SystemError", "Cannot read the available memory");
    return memory.ullAvailPhys;
}

class ReportBuffer : public std::streambuf {
public:
    explicit ReportBuffer(std::ofstream& file) : destination_(file.rdbuf()) {}
    std::streamsize xsputn(const char* data, std::streamsize size) override {
        if (size < 0 || static_cast<std::uint64_t>(size) > max_report_bytes - bytes_)
            throw Error("QuotaExceeded", "CSV exceeds the durable 4 GiB per-report limit");
        const auto written = destination_->sputn(data, size);
        bytes_ += static_cast<std::size_t>(written);
        return written;
    }
    int_type overflow(int_type c) override {
        if (traits_type::eq_int_type(c, traits_type::eof())) return traits_type::not_eof(c);
        const char byte = traits_type::to_char_type(c);
        return xsputn(&byte, 1) == 1 ? c : traits_type::eof();
    }
private:
    std::streambuf* destination_;
    std::size_t bytes_ = 0;
};

void stream_report(const fs::path& path, std::ostream& out, const CallContext& context) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw Error("FileError", "Cannot open report");
    std::array<char, report_chunk> buffer;
    while (in.read(buffer.data(), buffer.size()) || in.gcount()) {
        context.cancellation.check();
        out.write(buffer.data(), in.gcount());
    }
    if (!in.eof() || !out) throw Error("FileError", "Cannot stream report");
}
}

fs::path executable_directory() {
    std::wstring path(32768, L'\0');
    const auto size = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (!size || size == path.size()) throw Error("FileError", "Cannot resolve CyDSize executable");
    path.resize(size);
    return fs::path(path).parent_path();
}

AutomationOptions automation_environment_options() {
    AutomationOptions options;
    // Compiled capability selects the default; explicit 0/1 overrides it.
    wchar_t enabled[8]{};
    if (GetEnvironmentVariableW(L"CYDSIZE_CODE_MODE", enabled, 8))
        options.code_mode = std::wstring_view(enabled) == L"1";
    if (GetEnvironmentVariableW(L"CYDSIZE_DOCUMENTATION", enabled, 8))
        options.documentation = std::wstring_view(enabled) != L"0";
    std::wstring path(32768, L'\0');
    const auto size = GetEnvironmentVariableW(L"CYDSIZE_DOCUMENTATION_INDEX", path.data(), static_cast<DWORD>(path.size()));
    if (size >= path.size()) throw Error("InvalidParameters", "Documentation index path is too long");
    if (size) { path.resize(size); options.documentation_index = path; }
    return options;
}

struct Automation::Impl {
    AutomationOptions options;
    fs::path jobs;
    std::shared_ptr<cymcp::Registry> registry;
    std::shared_ptr<cymcp::Registry> unrestricted_registry;
    std::shared_ptr<const cymcp::Registry> tools;
    std::shared_ptr<const cymcp::Registry> unrestricted_tools;
    std::shared_ptr<cymcp::ResourceRegistry> resources;
    std::shared_ptr<cymcp::PerformanceMonitor> performance;
    std::unique_ptr<cymcp::ToolGateway> gateway;
    std::unique_ptr<cymcp::ToolGateway> unrestricted_gateway;
#ifdef CYMCP_HAS_CODE_MODE
    std::unique_ptr<cymcp::CodeModeGateway> code_gateway, unrestricted_code_gateway;
#endif
    mutable std::mutex permissions;
    std::mutex owned_jobs_mutex;
    std::set<std::string> owned_jobs;
    cymcp::Cancellation lifetime;
    cymcp::Executor executor{1, 16};

    explicit Impl(AutomationOptions input) : options(std::move(input)) {
        CYMCP_INSIGHT_SCOPE("CyDSize/Automation/Initialize");
#ifndef CYMCP_HAS_CODE_MODE
        if (options.code_mode) throw Error("Unsupported", "Rebuild with CYMCP_BUILD_CODE_MODE=ON to enable Code Mode");
#endif
        if (options.directory.empty()) options.directory = executable_directory() / "data" / "automation";
        options.directory = fs::absolute(options.directory).lexically_normal();
        ensure_plain(options.directory);
        jobs = options.directory / "jobs";
        ensure_plain(jobs);
        cymcp::private_directory(jobs);
        if (!options.performance_log.empty()) {
            cymcp::PerformanceOptions settings;
            settings.jsonl_file = options.performance_log;
            performance = std::make_shared<cymcp::PerformanceMonitor>(settings);
        }
        registry = std::make_shared<cymcp::Registry>(cymcp::Policy(
            [this](const CallContext&, const std::string& name, const Json&) {
                std::lock_guard lock(permissions);
                const bool scan = name == "scan_directory" || name == "op_scan_directory";
                if ((scan && (options.read_only || (options.restrict_scan && !options.approved_root))) ||
                    (name == "cy_cancel_job" && options.read_only) ||
                    (name == "cy_finish_task" && (options.read_only || options.restrict_scan)) ||
                    (name == "cy_export_job" && (!options.allow_export || options.read_only)))
                    return cymcp::Decision::deny;
                return cymcp::Decision::allow;
            }));
        registry->set_performance_monitor(performance);
        cymcp::ResourceOptions storage;
        storage.chunk_bytes = report_chunk;
        storage.result_ttl = options.report_ttl;
        storage.max_stored_bytes = 32 * 1024 * 1024;
        storage.max_stored_results = 32;
        if (options.disk_spool) {
            storage.disk_directory = options.directory / "spool";
            storage.max_disk_bytes = spool_bytes;
        }
        resources = std::make_shared<cymcp::ResourceRegistry>(cymcp::Policy::allow_all(), storage);
        static constexpr std::string_view help =
            "list_drives reads volume sizes.\n"
            "scan_directory runs a native metadata scan and retains reports.\n"
            "op_scan_directory starts a background job. Poll cy_get_job or call cy_cancel_job.\n"
            "read_report follows nextOffset. open_report_resource opens a temporary MCP resource.\n"
            "cy_export_job copies retained reports to a new directory when enabled by the host. cy_finish_task removes retained reports.\n"
            "Recycling and restoration use desktop_task_action in the CyDSize desktop interface.\n";
        resources->add({"cydsize://help/automation", "CyDSize automation",
            "Native operations, report access and desktop-only actions", "text/plain", help.size(),
            false, options.discovery_ttl, [](std::size_t offset, std::size_t size, const CallContext&) {
                return std::string(help.substr(offset, size));
            }});
        register_operations(*registry, false);
        if (options.desktop_profiles) {
            unrestricted_registry = std::make_shared<cymcp::Registry>(cymcp::Policy::allow_all());
            unrestricted_registry->set_performance_monitor(performance);
            register_operations(*unrestricted_registry, true);
        }
        cymcp::ToolGatewayOptions discovery;
        if (options.documentation) {
            if (options.documentation_index.empty()) bundled_documentation(discovery, *resources);
            else configure_documentation(options.documentation_index, discovery, *resources);
        }
        auto expose = [&](auto target, auto& native_gateway,
#ifdef CYMCP_HAS_CODE_MODE
                          auto& code,
#endif
                          auto& exposed) {
#ifdef CYMCP_HAS_CODE_MODE
            if (options.code_mode) {
                cymcp::CodeModeOptions settings;
                settings.gateway = discovery;
                code = std::make_unique<cymcp::CodeModeGateway>(target, settings, resources);
                exposed = code->tools();
                return;
            }
#endif
            if (options.compact || !discovery.documentation.empty()) {
                native_gateway = std::make_unique<cymcp::ToolGateway>(target, discovery, resources);
                exposed = native_gateway->tools();
            } else exposed = target;
        };
        expose(registry, gateway,
#ifdef CYMCP_HAS_CODE_MODE
               code_gateway,
#endif
               tools);
        if (unrestricted_registry) expose(unrestricted_registry, unrestricted_gateway,
#ifdef CYMCP_HAS_CODE_MODE
                                         unrestricted_code_gateway,
#endif
                                         unrestricted_tools);
    }

    ~Impl() { lifetime.cancel(); }

    Json estimate(const Json& args) const {
        cymcp::validate(args, scan_schema());
        const auto ram = ram_available();
        const auto fit = ram > scan_base ? (ram - scan_base) / bytes_per_node : 0;
        const auto defaults = std::max<std::uint64_t>(1, std::min<std::uint64_t>(default_max_nodes, fit));
        const auto limit = args.value("maxNodes", defaults);
        const auto bytes = scan_base + limit * bytes_per_node;
        return {{"maxNodes", limit}, {"ramBytes", bytes}, {"availableRamBytes", ram},
                {"cpuThreads", args.value("threads", 2)}, {"canRun", bytes <= ram}};
    }

    fs::path job_directory(const std::string& id) const {
        const auto directory = jobs / job_key(id);
        ensure_plain(directory);
        return directory;
    }

    Json get_job(const std::string& id) const {
        const auto directory = job_directory(id);
        const auto state_path = directory / "job.json";
        auto job = read_job_state(state_path);
        if (!terminal(job)) {
            const auto lock = CreateFileW((directory / "running.lock").c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING,
                                          FILE_ATTRIBUTE_NORMAL, nullptr);
            if (lock != INVALID_HANDLE_VALUE) {
                CloseHandle(lock);
                // Re-read after testing the lease. The worker may have just committed.
                job = read_job_state(state_path);
                if (!terminal(job)) {
                    job["state"] = "Interrupted";
                    job["error"] = {{"code", "Interrupted"}, {"message", "The scan owner stopped before publishing results"}};
                }
            }
        }
        return job;
    }

    void check_scan(const fs::path& root, bool unrestricted) const {
        if (!root.is_absolute()) throw Error("InvalidParameters", "Use an absolute Windows directory path");
        if (unrestricted) return;
        std::lock_guard lock(permissions);
        std::error_code failure;
        if (options.restrict_scan && (!options.approved_root ||
              !fs::equivalent(root, *options.approved_root, failure)))
            throw Error("AccessDenied", "The scan must target the folder selected by the user");
    }

    Json submit(const Json& args, bool asynchronous, const CallContext& context, bool unrestricted) {
        const auto path = args.at("path").get<std::string>();
        if (path.find('\0') != std::string::npos)
            throw Error("InvalidParameters", "The folder path contains a null character");
        const auto root = from_utf8(path);
        check_scan(root, unrestricted);
        auto budget = estimate(args);
        if (!budget.at("canRun").get<bool>())
            throw Error("InsufficientRAM", "Scan node limit exceeds available RAM");
        const auto id = cymcp::random_token(16);
        const auto directory = job_directory(id);
        if (!fs::create_directory(directory)) throw Error("FileError", "Cannot create scan job");
        auto lease = std::make_shared<Handle>();
        lease->value = CreateFileW((directory / "running.lock").c_str(), GENERIC_WRITE, 0, nullptr,
                                   CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (lease->value == INVALID_HANDLE_VALUE) throw Error("FileError", "Cannot lock scan job");
        Json job = {{"jobId", id}, {"state", "Queued"}, {"progress", {{"files", 0}, {"bytes", 0}}},
                    {"resourceEstimate", budget}};
        write_state(directory / "job.json", job);
        {
            std::lock_guard lock(owned_jobs_mutex);
            owned_jobs.insert(id);
        }
        if (!asynchronous) return run(job, root, directory, args, context, unrestricted);
        try {
            executor.post([this, job, root, directory, args, lease, unrestricted] {
                CallContext owned;
                owned.cancellation = lifetime.child();
                try { run(job, root, directory, args, owned, unrestricted); }
                catch (...) { /* Without a valid terminal commit, readers see Interrupted. */ }
            });
        } catch (const Error& failure) {
            job["state"] = "Failed";
            job["error"] = {{"code", failure.code}, {"message", failure.what()}};
            write_state(directory / "job.json", job);
            throw;
        }
        return job;
    }

    Json run(Json job, const fs::path& root, const fs::path& directory, const Json& args,
             const CallContext& context, bool unrestricted) {
        auto check = [&] {
            context.cancellation.check();
            lifetime.check();
            if (fs::exists(directory / "cancel"))
                throw Error("Cancelled", "Scan cancellation requested");
        };
        try {
            Handle slot;
            while (slot.value == INVALID_HANDLE_VALUE) {
                check();
                slot.value = CreateFileW((options.directory / "scan.lock").c_str(), GENERIC_WRITE,
                                        0, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
                if (slot.value != INVALID_HANDLE_VALUE) break;
                if (GetLastError() != ERROR_SHARING_VIOLATION)
                    throw Error("FileError", "Cannot acquire the scan slot");
                std::this_thread::sleep_for(50ms);
            }
            job["resourceEstimate"] = estimate(args);
            const auto limit = job.at("resourceEstimate").at("maxNodes").get<std::uint32_t>();
            if (!job.at("resourceEstimate").at("canRun").get<bool>())
                throw Error("InsufficientRAM", "Available RAM changed before scan start");
            check_scan(root, unrestricted);
            ScanOptions scan_options;
            scan_options.threads = args.value("threads", 2u);
            scan_options.max_nodes = limit;
            scan_options.bulk_directory_reads = !args.value("compatibleReader", false);
            Scanner scanner;
            scanner.start(root, scan_options);
            job["state"] = "Running";
            while (scanner.running()) {
                check();
                scanner.visit([&](const auto& result) {
                    job["progress"] = {{"files", result.nodes.front().files},
                                       {"bytes", result.nodes.front().bytes},
                                       {"elapsedSeconds", result.elapsed_seconds}};
                });
                context.emit("ScanProgress", job.at("progress"));
                write_state(directory / "job.json", job);
                scanner.wait_for(250ms);
            }
            scanner.wait();
            check();
            scanner.visit([&](const auto& result) {
                if (result.state == ScanState::failed)
                    throw Error("ScanFailed", "Native scanner could not finish reading the directory");
                if (result.state == ScanState::cancelled)
                    throw Error("Cancelled", "Native scan cancelled");
                const auto summary = summary_json(result, args.value("limit", 100u));
                const auto report = directory / "report.json";
                {
                    std::ofstream out(report, std::ios::binary);
                    out << summary << '\n';
                    out.close();
                    if (!out) throw Error("FileError", "Cannot finish JSON export");
                }
                {
                    std::ofstream out(directory / "report.csv", std::ios::binary);
                    ReportBuffer bounded(out);
                    std::ostream stream(&bounded);
                    stream.exceptions(std::ios::badbit | std::ios::failbit);
                    write_csv(result, stream, check);
                    out.close();
                    if (!out) throw Error("FileError", "Cannot finish CSV export");
                }
                check();
                job["progress"] = {{"files", result.nodes.front().files}, {"bytes", result.nodes.front().bytes},
                                   {"elapsedSeconds", result.elapsed_seconds}};
                const auto inlined = summary.size() <= 256 * 1024;
                auto inline_summary = inlined ? Json::parse(summary) : Json::parse(summary_json(result, 0));
                job["outputs"] = {{"summary", std::move(inline_summary)}, {"summaryComplete", inlined}, {"mimeType", "application/json"},
                                   {"file", utf8(report)}, {"csv", utf8(directory / "report.csv")}};
            });
            job["state"] = "Completed";
        } catch (const Error& failure) {
            job["state"] = failure.code == "Cancelled" ? "Cancelled" : "Failed";
            job["error"] = {{"code", failure.code}, {"message", failure.what()}};
        } catch (const std::exception& failure) {
            job["state"] = "Failed";
            job["error"] = {{"code", "ScanFailed"}, {"message", cymcp::redact_error_message(failure.what())}};
        }
        if (job["state"] != "Completed") {
            for (const auto* name : {"report.json", "report.csv"}) {
                std::error_code ignored;
                fs::remove(directory / name, ignored);
            }
            job.erase("outputs");
        }
        write_state(directory / "job.json", job);
        return job;
    }

    fs::path report_path(const Json& args) const {
        const auto id = args.at("jobId").get<std::string>();
        const auto job = get_job(id);
        if (job.at("state") != "Completed" || job.value("artifactsDeleted", false))
            throw Error("InvalidState", "Scan job has no completed report");
        const auto path = job_directory(id) / (args.value("format", "json") == "csv" ? "report.csv" : "report.json");
        ensure_plain(path);
        return path;
    }

    Json finish_task(const Json& args) {
        std::vector<std::string> ids;
        if (args.contains("jobId")) ids.push_back(args.at("jobId"));
        else {
            std::lock_guard lock(owned_jobs_mutex);
            ids.assign(owned_jobs.begin(), owned_jobs.end());
        }
        // Refuse to remove any artifacts while a job can still publish.
        for (const auto& id : ids)
            if (!terminal(get_job(id))) throw Error("InvalidState", "Wait for the scan before removing its outputs");
        for (const auto& id : ids) {
            auto job = get_job(id);
            job["artifactsDeleted"] = true;
            const auto path = job_directory(id);
            write_state(path / "job.json", job);
            fs::remove(path / "report.json");
            fs::remove(path / "report.csv");
            std::lock_guard lock(owned_jobs_mutex);
            owned_jobs.erase(id);
        }
        return {{"finished", true}, {"jobs", ids.size()}};
    }

    Json read_report(const Json& args, const CallContext& context) const {
        const auto path = report_path(args);
        const auto size = fs::file_size(path);
        const auto offset = args.value("offset", std::uint64_t{0});
        if (offset > size) throw Error("InvalidParameters", "Report offset exceeds file size");
        const auto desired = static_cast<std::size_t>(std::min<std::uint64_t>(size - offset, report_chunk));
        const auto count = static_cast<std::size_t>(std::min<std::uint64_t>(size - offset, desired + 4));
        auto continuation = [](char c) { return (static_cast<unsigned char>(c) & 0xc0) == 0x80; };
        std::ifstream in(path, std::ios::binary);
        in.seekg(static_cast<std::streamoff>(offset));
        std::string data(count, '\0');
        in.read(data.data(), static_cast<std::streamsize>(count));
        if (!in) throw Error("FileError", "Cannot read report chunk");
        if (!data.empty() && continuation(data.front()))
            throw Error("InvalidParameters", "Use the previous nextOffset to preserve UTF-8 boundaries");
        auto actual = desired;
        while (actual && actual < data.size() && continuation(data[actual])) --actual;
        data.resize(actual);
        context.cancellation.check();
        return {{"text", std::move(data)}, {"offset", offset}, {"nextOffset", offset + actual},
                {"totalBytes", size}, {"eof", offset + actual == size}};
    }

    void register_operations(cymcp::Registry& target, bool unrestricted) {
        auto add = [&](cymcp::Operation operation) {
            target.add(operation);
            add_alias(target, std::move(operation));
        };
        const auto id_input = object_schema({{"jobId", string(36)}}, {"jobId"});
        const auto format = Json{{"type", "string"}, {"enum", {"json", "csv"}}};
        const auto report_fields = Json{{"jobId", string(36)}, {"format", format}};
        auto chunk_fields = report_fields;
        chunk_fields["offset"] = integer(0, max_report_bytes);
        const auto drive_schema = object_schema({{"drives", {{"type", "array"}, {"items", {{"type", "object"}}}}}}, {"drives"});
        add({"list_drives", "List Windows volumes, filesystem and free and total bytes.",
            object_schema(), drive_schema, true, [](const Json&, const CallContext&) {
                return Json{{"drives", Automation::list_drives()}};
            }});
        add({"op_list_drives", "Compatibility name for listing Windows volumes.",
            object_schema({{"parameters", object_schema()}}), job_schema(), true,
            [this](const Json&, const CallContext&) {
                const Json output = {{"drives", Automation::list_drives()}};
                // The historical MCP entry returns a job envelope, even on immediate completion.
                const auto id = cymcp::random_token(16);
                const auto directory = job_directory(id);
                if (!fs::create_directory(directory)) throw Error("FileError", "Cannot create drive listing record");
                const Json job{{"jobId", id}, {"state", "Completed"},
                               {"progress", {{"percent", 100}}}, {"outputs", output}};
                write_state(directory / "job.json", job);
                return job;
            }});
        add({"scan_directory", "Scan one directory's metadata and retain JSON/CSV reports. Waits for completion and returns a job ID.",
            scan_schema(), job_schema(), false, [this, unrestricted](const Json& args, const CallContext& ctx) { return submit(args, false, ctx, unrestricted); }});
        add({"op_scan_directory", "Start a native metadata scan in the background. Poll cy_get_job; cancel with cy_cancel_job.",
            object_schema({{"parameters", scan_schema()}}, {"parameters"}), job_schema(), false,
            [this, unrestricted](const Json& args, const CallContext& ctx) { return submit(args.at("parameters"), true, ctx, unrestricted); }});
        add({"cy_get_job", "Get live progress or the persisted result of a scan by ID. Completed reports survive restarts.",
            id_input, job_schema(), true, [this](const Json& args, const CallContext&) {
                return get_job(args.at("jobId").get<std::string>());
            }});
        add({"cy_cancel_job", "Request cancellation of a queued or running scan job by ID.",
            id_input, object_schema({{"jobId", string(36)}, {"cancelRequested", {{"type", "boolean"}}}},
                                     {"jobId", "cancelRequested"}), false,
            [this](const Json& args, const CallContext&) {
                auto id = args.at("jobId").get<std::string>();
                if (terminal(get_job(id))) return Json{{"jobId", id}, {"cancelRequested", false}};
                std::ofstream signal(job_directory(id) / "cancel", std::ios::binary | std::ios::app);
                if (!signal) throw Error("FileError", "Cannot signal cancellation");
                return Json{{"jobId", id}, {"cancelRequested", true}};
            }});
        add({"read_report", "Read a bounded UTF-8 chunk of a retained scan report. Follow nextOffset until eof.",
            object_schema(chunk_fields, {"jobId"}), object_schema({{"text", {{"type", "string"}}},
                {"offset", integer(0, max_report_bytes)}, {"nextOffset", integer(0, max_report_bytes)},
                {"totalBytes", integer(0, max_report_bytes)}, {"eof", {{"type", "boolean"}}}},
                {"text", "offset", "nextOffset", "totalBytes", "eof"}), true,
            [this](const Json& args, const CallContext& ctx) { return read_report(args, ctx); }});
        add({"open_report_resource", "Open a private, expiring MCP resource backed by an existing report. Does not rescan.",
            object_schema(report_fields, {"jobId"}), object_schema({{"resource", {{"type", "object"}}}}, {"resource"}), true,
            [this](const Json& args, const CallContext& ctx) {
                const auto path = report_path(args);
                const auto mime = path.extension() == ".csv" ? "text/csv" : "application/json";
                return Json{{"resource", resources->store_stream([&](std::ostream& out, const CallContext& read) {
                    stream_report(path, out, read);
                }, mime, ctx)}};
            }});
        add({"read_report_resource", "Read an existing private MCP report resource or chunk URI returned by the server.",
            object_schema({{"uri", string(2048)}}, {"uri"}), object_schema({}, {}, true), true,
            [this](const Json& args, const CallContext& ctx) { return resources->read(args.at("uri"), ctx); }});
        add({"search_help", "Find literal text in registered CyDSize automation help.",
            object_schema({{"text", string(4096)}}, {"text"}), object_schema({}, {}, true), true,
            [this](const Json& args, const CallContext& ctx) { return resources->grep(args.at("text"), true, {}, ctx); }});
        add({"cy_export_job", "Copy both completed reports to a new absolute destination directory. Availability depends on the host profile.",
            object_schema({{"jobId", string(36)}, {"destination", string()}}, {"jobId", "destination"}),
            object_schema({{"file", string()}, {"csv", string()}}, {"file", "csv"}), false,
            [this](const Json& args, const CallContext& ctx) {
                const auto report = report_path(args);
                const auto value = args.at("destination").get<std::string>();
                if (value.find('\0') != std::string::npos)
                    throw Error("InvalidParameters", "The destination contains a null character");
                const auto destination = from_utf8(value);
                if (!destination.is_absolute() || fs::exists(destination))
                    throw Error("InvalidParameters", "Choose a new absolute destination directory");
                ctx.cancellation.check();
                const auto stage = destination.parent_path() / ("cydsize-export-" + cymcp::random_token(16));
                if (!fs::create_directory(stage)) throw Error("FileError", "Cannot stage export");
                try {
                    for (const auto* name : {"report.json", "report.csv"}) {
                        std::ofstream out(stage / name, std::ios::binary);
                        stream_report(report.parent_path() / name, out, ctx);
                        out.close();
                        if (!out) throw Error("FileError", "Cannot finish report export");
                    }
                    ctx.cancellation.check();
                    if (!MoveFileExW(stage.c_str(), destination.c_str(), MOVEFILE_WRITE_THROUGH))
                        throw Error("FileError", "Cannot publish report export to the new directory");
                } catch (...) {
                    std::error_code ignored;
                    fs::remove(stage / "report.json", ignored);
                    fs::remove(stage / "report.csv", ignored);
                    fs::remove(stage, ignored);
                    throw;
                }
                return Json{{"file", utf8(destination / "report.json")}, {"csv", utf8(destination / "report.csv")}};
            }});
        add({"cy_finish_task", "Remove reports of completed jobs. Without an ID, use jobs submitted by this server process.",
            object_schema({{"jobId", string(36)}}), object_schema({{"finished", {{"type", "boolean"}}},
                {"jobs", integer(0, 100'000'000)}}, {"finished", "jobs"}), false,
            [this](const Json& args, const CallContext&) { return finish_task(args); }});
    }
};

Automation::Automation(AutomationOptions options) : impl_(std::make_unique<Impl>(std::move(options))) {}
Automation::~Automation() = default;
std::shared_ptr<const cymcp::Registry> Automation::registry(bool unrestricted) const {
    return unrestricted ? impl_->unrestricted_registry : impl_->registry;
}
void Automation::add_operation(cymcp::Operation operation, bool unrestricted) {
    auto& target = *(unrestricted ? impl_->unrestricted_registry : impl_->registry);
    target.add(operation);
    add_alias(target, std::move(operation));
}
std::shared_ptr<const cymcp::Registry> Automation::tools(bool unrestricted) const {
    return unrestricted ? impl_->unrestricted_tools : impl_->tools;
}
cymcp::McpServerOptions Automation::server_options() const {
    cymcp::McpServerOptions options;
    options.cache_ttl = impl_->options.discovery_ttl;
    options.resources = impl_->resources;
    options.performance = impl_->performance;
    return options;
}
Json Automation::wait_for_job(const std::string& id, const CallContext& context) const {
    for (;;) {
        context.cancellation.check();
        auto job = impl_->get_job(id);
        if (terminal(job)) return job;
        std::this_thread::sleep_for(50ms);
    }
}
Json Automation::estimate(const Json& args) const { return impl_->estimate(args); }
void Automation::approve_scan_root(std::optional<fs::path> root) {
    std::lock_guard lock(impl_->permissions);
    impl_->options.approved_root = std::move(root);
}
Json Automation::list_drives() {
    auto values = Json::array();
    for (const auto& drive : drives())
        values.push_back({{"path", drive.path}, {"label", drive.label}, {"filesystem", drive.filesystem},
            {"totalBytes", drive.total}, {"freeBytes", drive.free}, {"type", drive.type}});
    return values;
}
}
