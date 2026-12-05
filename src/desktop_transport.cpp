#include "desktop_transport.hpp"
#include <algorithm>
#include <chrono>
#include <deque>
#include <future>
#include <mutex>

namespace {
using cymcp::Json;
using cymcp::Error;
using namespace std::chrono_literals;

Json object(Json properties = Json::object(), std::initializer_list<const char*> required = {}) {
    return {{"type", "object"}, {"properties", std::move(properties)}, {"required", Json(required)},
            {"additionalProperties", false}};
}
Json text(unsigned size = 32768) { return {{"type", "string"}, {"maxLength", size}}; }
Json count(unsigned minimum, unsigned maximum) {
    return {{"type", "integer"}, {"minimum", minimum}, {"maximum", maximum}};
}
Json choice(std::initializer_list<const char*> values) {
    return {{"type", "string"}, {"enum", values}};
}
Json ids(const Json& type) {
    return {{"type", "array"}, {"items", type}, {"minItems", 1}, {"maxItems", 32}};
}

struct Inbox {
    struct Request {
        std::string operation;
        Json arguments;
        bool require_confirmation;
        cymcp::Cancellation cancellation;
        std::promise<Json> reply;
    };
    std::mutex mutex;
    std::deque<std::shared_ptr<Request>> pending;
    bool closed = false;

    Json invoke(const std::string& name, const Json& args, const cymcp::CallContext& context,
                bool require_confirmation) {
        context.cancellation.check();
        auto cancel = context.cancellation.child();
        cancel.deadline = std::min(cancel.deadline, cymcp::Clock::now() + 10s);
        auto request = std::make_shared<Request>(Request{name, args, require_confirmation, cancel, {}});
        auto reply = request->reply.get_future();
        {
            std::lock_guard lock(mutex);
            if (closed) throw Error("Unavailable", "The desktop window closed");
            if (pending.size() >= 64) throw Error("Busy", "The desktop command queue is full");
            pending.push_back(request);
        }
        while (reply.wait_for(25ms) != std::future_status::ready) cancel.check();
        return reply.get();
    }

    void dispatch(const DesktopTransport::Handler& handler) {
        for (int index = 0; index < 4; ++index) {
            std::shared_ptr<Request> request;
            {
                std::lock_guard lock(mutex);
                if (pending.empty()) return;
                request = std::move(pending.front());
                pending.pop_front();
            }
            try {
                request->cancellation.check();
                request->reply.set_value(handler(request->operation, request->arguments,
                                                 request->require_confirmation));
            } catch (...) {
                request->reply.set_exception(std::current_exception());
            }
        }
    }

    void close() {
        std::lock_guard lock(mutex);
        closed = true;
        for (const auto& request : pending)
            request->reply.set_exception(std::make_exception_ptr(Error("Unavailable", "The desktop window closed")));
        pending.clear();
    }
};
}

struct DesktopTransport::Impl {
    std::shared_ptr<cydsize::Automation> automation;
    std::shared_ptr<Inbox> inbox = std::make_shared<Inbox>();
    std::unique_ptr<cymcp::McpServer> server;
    std::unique_ptr<cymcp::LocalHttpServer> listener;
    int port = 0;
    std::string token;

    explicit Impl(std::filesystem::path directory) {
        auto options = cydsize::automation_environment_options();
        options.directory = std::move(directory);
        options.restrict_scan = true;
        options.desktop_profiles = true;
        automation = std::make_shared<cydsize::Automation>(std::move(options));
        auto add = [&](const std::string& name, const char* description, Json schema, bool read_only) {
            for (const bool unrestricted : {false, true}) {
                automation->add_operation({name, description, schema, {{"type", "object"}}, read_only,
                    [inbox = inbox, name, unrestricted](const Json& args, const cymcp::CallContext& context) {
                        return inbox->invoke(name, args, context, !unrestricted);
                    }}, unrestricted);
            }
        };
        const auto node = count(0, UINT32_MAX - 1);
        const auto scan = text(64);
        const Json boolean = {{"type", "boolean"}};
        const auto cursor = count(0, 100'000'000);
        const auto page_size = count(1, 100);
        add("desktop_state", "Read the active CyDSize window, scan ID, selection, settings and task queue state.", object(), true);
        add("desktop_scan", "Start or stop the scan displayed in the open window. Start takes an absolute folder path. A chat can stay visible while it runs.",
            object({{"action", choice({"start", "stop"})}, {"path", text()}, {"showExplorer", boolean}}, {"action"}), false);
        add("desktop_items", "Read the active scan. Paginate children, biggest files, extensions or issues, or inspect one node. Use scanId from desktop_state to tie results to a specific scan.",
            object({{"kind", choice({"children", "item", "largest", "extensions", "issues", "summary"})},
                    {"scanId", scan}, {"nodeId", node}, {"offset", cursor}, {"limit", page_size}}, {"kind"}), true);
        add("desktop_navigate", "Change page, open a scanned folder, go back/up, change expanded rows or explicitly select scan items. Use fresh node IDs and scanId.",
            object({{"action", choice({"page", "open", "parent", "back", "select", "clear", "expand", "collapse"})},
                    {"page", choice({"explorer", "largest", "types", "issues", "options", "mcp", "tasks", "chat"})},
                    {"scanId", scan}, {"nodeId", node}, {"nodeIds", ids(node)}}, {"action"}), false);
        add("desktop_settings", "Apply CyDSize display, filters, sorting and next-scan settings in the active window. Unspecified fields keep their current value.",
            object({{"language", choice({"en", "fr"})}, {"theme", choice({"navy", "mid-grey", "light-grey", "amber-night", "violet"})},
                {"textScale", {{"type", "number"}, {"minimum", .8}, {"maximum", 1.4}}},
                {"map", boolean}, {"details", boolean}, {"view", choice({"tree", "folder"})},
                {"percentageBase", choice({"filtered", "folder", "scan"})},
                {"sort", choice({"name", "size", "share", "files", "folders"})}, {"descending", boolean},
                {"search", text(255)}, {"types", text(1024)}, {"foldersOnly", boolean},
                {"automaticThreads", boolean}, {"threads", count(1, 8)}, {"maxNodes", count(1000, 100'000'000)}}), false);
        add("desktop_tasks", "List the active app's Recycle Bin tasks and history with pagination, optionally filtering by state or path text.",
            object({{"offset", cursor}, {"limit", page_size}, {"state", text(32)}, {"search", text(255)}}), true);
        add("desktop_task_action", "Manage the actual Recycle Bin queue. Recycle requires explicit node IDs and scanId. Restore, cancel and retry use taskIds. Controlled profiles require local confirmation for file changes and resuming.",
            object({{"action", choice({"recycle", "restore", "retry", "cancel", "pause", "resume"})},
                    {"scanId", scan}, {"nodeIds", ids(node)}, {"taskIds", ids(text(64))}}, {"action"}), false);
        add("desktop_action", "Use native actions in the active CyDSize window. For unattended browse, export and configuration actions, provide an absolute path. Item actions require a nodeId and scanId.",
            object({{"action", choice({"browse", "export_json", "export_csv", "load_configuration", "save_configuration",
                    "copy_path", "properties", "show_in_explorer", "ask_about", "help", "license", "licenses",
                    "add_explorer_menu", "remove_explorer_menu", "check_updates"})},
                {"scanId", scan}, {"nodeId", node}, {"path", text()},
                {"topic", choice({"overview", "scanning", "sizes", "automation", "cpp-sdk", "recycle-bin", "quickstart", "troubleshooting", "updates"})}},
                {"action"}), false);
        add("desktop_assistant", "Inspect or change assistant settings, discover providers, stop a turn, or request a connection, conversation restore or disconnect. Controlled profiles require local approval for connection changes.",
            object({{"action", choice({"status", "discover", "settings", "cancel", "connect", "restore", "disconnect"})}, {"provider", text(128)},
                {"model", text(255)}, {"contextKiB", count(0, 8192)}}, {"action"}), false);
        add("desktop_confirmation", "Check whether an action awaiting confirmation was approved, declined, expired or failed. Only the user can approve in the window.",
            object({{"requestId", text(64)}}, {"requestId"}), true);
    }
};

DesktopTransport::DesktopTransport(std::filesystem::path directory)
    : impl_(std::make_unique<Impl>(std::move(directory))) {}
DesktopTransport::~DesktopTransport() { close(); }
std::shared_ptr<cydsize::Automation> DesktopTransport::automation() const { return impl_->automation; }
void DesktopTransport::dispatch(const Handler& handler) { impl_->inbox->dispatch(handler); }
bool DesktopTransport::listening() const { return impl_->port != 0; }
std::string DesktopTransport::base_url() const {
    return "http://127.0.0.1:" + std::to_string(impl_->port);
}
std::string DesktopTransport::token() const { return impl_->token; }
cymcp::Json DesktopTransport::connection_info() const {
    if (!listening()) throw Error("Unavailable", "Enable desktop MCP in the app first");
    Json info = {{"url", base_url() + "/mcp"}};
    if (!impl_->token.empty()) info["headers"] = {{"Authorization", "Bearer " + impl_->token}};
    return info;
}
void DesktopTransport::listen(cymcp::LocalAccessProfile profile, int port) {
    if (listening()) return;
    auto& state = *impl_;
    const auto access = cymcp::local_access_settings(profile);
    const auto registry = state.automation->registry(!access.control_operations);
    const auto tools = state.automation->tools(!access.control_operations);
    try {
        cymcp::LocalMcpEndpoint mcp;
        mcp.name = "CyDSize";
        mcp.version = cymcp::version;
        mcp.requires_token = [required = access.require_token] { return required; };
        state.server = std::make_unique<cymcp::McpServer>(*tools, mcp.name,
                                                          state.automation->server_options());
        mcp.handler = [server = state.server.get()](const Json& request, const cymcp::CallContext& context) {
            return server->handle(request, context);
        };
        cymcp::JsonEndpoint endpoint = [registry, handler = mcp.handler](const Json& request,
                                                                       const cymcp::CallContext& context) {
            if (request.contains("jsonrpc")) return handler(request, context);
            return cymcp::dispatch_app(*registry, request, context);
        };
        if (access.require_token) {
            state.token = cymcp::random_token(32);
            state.listener = std::make_unique<cymcp::LocalHttpServer>(
                state.token, std::move(endpoint), 4, cymcp::provider_message_limit, std::move(mcp));
        } else {
            state.listener = std::make_unique<cymcp::LocalHttpServer>(
                cymcp::LocalHttpServer::UnauthenticatedLoopback{}, std::move(endpoint), 4,
                cymcp::provider_message_limit, std::move(mcp));
        }
        state.port = state.listener->start(port);
    } catch (...) { stop(); throw; }
}
void DesktopTransport::stop() {
    auto& state = *impl_;
    if (state.listener) state.listener->stop();
    state.listener.reset();
    state.server.reset();
    state.token.clear();
    state.port = 0;
}
void DesktopTransport::close() {
    impl_->inbox->close();
    stop();
}
