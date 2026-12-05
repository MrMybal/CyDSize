#include "automation.hpp"
#include "desktop_transport.hpp"
#include <fstream>
#include <iostream>
#include <future>
#include <cymcp/insight.hpp>
#if CYMCP_INSIGHT_ENABLED
#include <CyInsightLib/Trace.hpp>
#include <set>
#endif

using namespace cydsize;
using cymcp::Json;
namespace fs = std::filesystem;
namespace {
void check(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}
template<class F> void denied(F call) {
    try { call(); } catch (const cymcp::Error& e) {
        check(e.code == "AccessDenied", "Expected access denial"); return;
    }
    throw std::runtime_error("Expected denied call");
}
struct Workspace {
    fs::path path = fs::temp_directory_path() / ("cydsize-gateway-test-" + cymcp::random_token(16));
    Workspace() { fs::create_directories(path); }
    ~Workspace() { std::error_code ignored; fs::remove_all(path, ignored); }
};
void exercise(const fs::path& directory, bool code) {
    AutomationOptions options;
    options.directory = directory;
    options.read_only = true;
    options.code_mode = code;
    options.documentation_index = directory / "index.json";
    fs::create_directories(directory);
    const auto body = directory / "guide.md";
    { std::ofstream out(body); out << "private-document-marker\nGuide for agents\n"; }
    Json entries = Json::array();
    for (const auto* format : {"markdown", "cydoc", "html", "pdf", "openapi", "custom"}) {
        Json entry{{"id", format}, {"title", format}, {"uri", std::string("cydsize://docs/") + format},
                   {"kind", std::string(format) == "markdown" ? "ai" : "app"}, {"format", format}};
        if (std::string(format) == "markdown") entry["path"] = "guide.md";
        entries.push_back(entry);
    }
    { std::ofstream out(options.documentation_index); out << Json{{"entries", entries}}; }
    Automation app(options);
    auto tools = app.tools();
    cymcp::CallContext owner;
    owner.principal = "owner";
    auto invoke = [&](const std::string& name, const Json& args) { return tools->invoke(name, args, owner); };
    check(tools->size() == (code ? 6u : 5u), "Bounded bootstrap tools");
    check(tools->describe().dump().find("private-document-marker") == std::string::npos, "No document body at startup");
    check(tools->describe().dump().find("cydsize://docs") == std::string::npos, "No links at startup");
    auto categories = invoke("cy_tools_search", {{"view", "categories"}});
    check(categories.at("total_functions") == app.registry()->size(), "Complete category counts");
    auto reports = invoke("cy_tools_search", {{"category", "reports"}});
    check(reports.at("tools").size() == 3, "Exact category filter");
    for (const auto& entry : reports.at("tools")) check(!entry.contains("inputSchema"), "No eager schemas");
    check(invoke("cy_tools_search", {{"category", "reports"}, {"query", "private"}}).at("tools").size() == 2,
          "Search uses useful descriptions");
    check(invoke("cy_tools_describe", {{"name", "scans.run"}}).at("inputSchema") ==
          app.registry()->describe("scan_directory").at("inputSchema"), "Alias preserves schema");
    auto drives = invoke("cy_tools_call", {{"name", "volumes.list"}});
    check(drives.contains("drives"), "Simple native call");
    const auto legacy_drives = app.registry()->invoke("list_drives", Json::object(), owner);
    // Free disk space can change between calls, especially with concurrent builds/tests.
    check(drives.at("drives").size() == legacy_drives.at("drives").size(), "Legacy compatibility");
    denied([&] { invoke("cy_tools_call", {{"name", "scans.run"}, {"arguments", {{"path", "C:/"}}}}); });
    int calls = 0;
    app.add_operation({"test.once", "Retained mutation result", {{"type", "object"}}, Json::object(), false,
        [&](const Json&, const cymcp::CallContext&) { ++calls; return "before\nMATCH one\nafter\nMATCH two\nend"; }});
    const Json grep{{"text", "match"}, {"ignore_case", true}, {"limit", 1}, {"context_lines", 1}};
    auto page = invoke("cy_tools_call", {{"name", "test.once"}, {"grep", grep}});
    check(calls == 1 && page.at("matches").size() == 1, "Grep invokes once");
    check(page.at("matches")[0].at("before").size() == 1 && page.at("matches")[0].at("after").size() == 1,
          "Grep context");
    auto query = grep;
    query["uri"] = page.at("resource").at("uri");
    query["cursor"] = page.at("nextCursor");
    auto next = invoke("cy_resources_grep", query);
    check(next.at("matches")[0].at("text") == "MATCH two" && calls == 1, "Continue without replay");
    cymcp::CallContext stranger;
    stranger.principal = "stranger";
    try {
        tools->invoke("cy_resources_read", {{"uri", query.at("uri")}}, stranger);
        throw std::runtime_error("Private result leaked to another principal");
    } catch (const cymcp::Error& e) { check(e.code == "ResourceNotFound", "Private result ownership"); }
    try {
        auto invalid = grep; invalid["limit"] = 0;
        invoke("cy_tools_call", {{"name", "test.once"}, {"grep", invalid}});
        throw std::runtime_error("Invalid filter accepted");
    } catch (const cymcp::Error&) { check(calls == 1, "Validate before mutation"); }
    auto docs = invoke("cy_tools_search", {{"view", "documentation"}});
    check(docs.at("total_documents") == 6, "All documentation formats");
    auto guide = invoke("cy_tools_search", {{"view", "documentation"}, {"kind", "ai"}}).at("documentation")[0];
    check(guide.at("readable") == true, "Explicit readable guide");
    check(invoke("cy_resources_read", {{"uri", guide.at("uri")}}).dump().find("private-document-marker") != std::string::npos,
          "Read guide on demand");
    auto first = invoke("cy_tools_call", {{"name", "volumes.list"}});
    auto second = invoke("cy_tools_call", {{"name", "documentation.search_help"}, {"arguments", {{"text", "scan"}}}});
    check(first.contains("drives") && second.contains("matches"), "Multiple API chain without Code Mode");
    if (code) {
        auto result = invoke("cy_tools_execute", {{"code",
            "const a = await tools.call('volumes.list', {});"
            "const b = await tools.call('documentation.search_help', {text:'scan'});"
            "return {volumes:a.drives.length, matches:b.matches.length};"}});
        check(result.at("calls") == 2 && result.at("result").contains("volumes"), "Embedded API chain");
        auto filtered = invoke("cy_tools_execute", {{"code",
            "const p = await tools.call('test.once', {}, {grep:{text:'MATCH',limit:1,context_lines:1}});"
            "return resources.grep({uri:p.resource.uri,text:'MATCH',limit:1,context_lines:1,cursor:p.nextCursor}).matches[0].text;"}});
        check(filtered.at("result") == "MATCH two" && calls == 2, "Native grep in VM, no replay");
        auto denied_script = invoke("cy_tools_execute", {{"code",
            "try { await tools.call('scans.run',{path:'C:/'}); return 'allowed'; } catch(e) { return e.code; }"}});
        check(denied_script.at("result") == "AccessDenied", "Policy rejection preserved in JavaScript");
        auto isolation = invoke("cy_tools_execute", {{"code", "return [typeof process,typeof require,typeof fetch];"}});
        check(isolation.at("result") == Json::array({"undefined", "undefined", "undefined"}), "No external JS facilities");
    }
    auto cancelled = owner; cancelled.cancellation = cymcp::Cancellation{}; cancelled.cancellation.cancel();
    try { tools->invoke("cy_tools_call", {{"name", "volumes.list"}}, cancelled); throw std::runtime_error("Ignored cancellation"); }
    catch (const cymcp::Error& e) { check(e.code == "Cancelled", "Cancellation preserved"); }
    // Metadata-only discovery still works after the backing file becomes unavailable.
    fs::remove(body);
    check(invoke("cy_tools_search", {{"view", "documentation"}}).at("total_documents") == 6, "Metadata-only discovery");
}
}
int main(int argc, char** argv) {
    try {
#if CYMCP_INSIGHT_ENABLED
        if (argc == 3 && std::string(argv[1]) == "--trace") {
            struct Visitor : cyi::TraceVisitor {
                std::set<std::string> sites;
                void Site(const cyi::SiteInfo& site) override { sites.insert(site.name); }
                void Event(const cyi::TraceEvent& event) override {
                    check(event.payload.empty(), "Trace contains application payload");
                    check(event.text.find("private") == std::string::npos, "Trace contains private application text");
                }
            } visitor;
            cyi::TraceSummary summary;
            std::string error;
            check(cyi::ReadTrace(argv[2], visitor, summary, error, false), error.c_str());
            check(summary.complete && !summary.dropped && !summary.scope_errors, "Incomplete trace");
            check(visitor.sites.count("CyDSize/CLI/Run") == 1, "Missing application trace scope");
            check(visitor.sites.count("CyDSize/Automation/Initialize") == 1, "Missing shared SDK/application session");
            std::cout << "trace: " << summary.events << " events, static sites and no private payloads OK\n";
            return 0;
        }
#else
        (void)argc; (void)argv;
#endif
        Workspace workspace;
        exercise(workspace.path / "native", false);
#ifdef CYMCP_HAS_CODE_MODE
        exercise(workspace.path / "code", true);
#else
        AutomationOptions unavailable; unavailable.directory = workspace.path / "unavailable"; unavailable.code_mode = true;
        try { Automation app(unavailable); throw std::runtime_error("Unavailable Code Mode accepted"); }
        catch (const cymcp::Error& e) { check(e.code == "Unsupported", "Explicit unsupported mode"); }
#endif
        AutomationOptions plain; plain.directory = workspace.path / "plain"; plain.compact = false;
        plain.code_mode = false; plain.documentation = false;
        Automation legacy(plain);
        check(legacy.tools()->size() == legacy.registry()->size(), "Direct compatibility mode");
        AutomationOptions defaults; defaults.directory = workspace.path / "defaults";
        defaults.documentation = false;
        Automation no_docs(defaults);
        check(no_docs.tools()->describe("cy_tools_search").at("inputSchema").at("properties").at("view").at("enum") ==
              Json::array({"tools", "categories"}),
              "Documentation optional");
        defaults.documentation = true;
        defaults.directory = workspace.path / "bundled";
        Automation bundled(defaults);
        const auto builtins = bundled.tools()->invoke("cy_tools_search", {{"view", "documentation"}});
        check(builtins.at("total_documents") == 2, "Default documentation index");
        const auto ai = bundled.tools()->invoke("cy_tools_search", {{"view", "documentation"}, {"kind", "ai"}}).at("documentation")[0];
        check(ai.at("readable") == true, "Embedded guide is explicitly readable");
        check(bundled.tools()->invoke("cy_resources_read", {{"uri", ai.at("uri")}}).dump().find("CyDSize agent guide") != std::string::npos,
              "Embedded guide needs no installed documentation file");
        DesktopTransport desktop(workspace.path / "desktop");
        check(desktop.automation()->tools()->invoke("cy_tools_search", {{"category", "desktop"}}).at("tools").size() == 10,
              "All desktop APIs categorized");
        for (const bool unrestricted : {false, true}) {
            auto request = std::async(std::launch::async, [&desktop, unrestricted] {
                return desktop.automation()->tools(unrestricted)->invoke("cy_tools_call", {{"name", "desktop.state"}});
            });
            while (request.wait_for(std::chrono::milliseconds(1)) != std::future_status::ready) {
                desktop.dispatch([&](const std::string& name, const Json&, bool confirmation) {
                    check(name == "desktop_state", "Alias uses existing UI operation");
                    check(confirmation == !unrestricted, "Desktop profile preserved");
                    return Json{{"ok", true}};
                });
            }
            check(request.get().at("ok") == true, "Desktop gateway dispatch");
        }
        // Isolated instances can run simultaneously without shared fixture paths/ports.
        auto parallel = std::async(std::launch::async, [&] { exercise(workspace.path / "parallel", false); });
        exercise(workspace.path / "concurrent", false);
        parallel.get();
        std::cout << "automation: discovery/categories/grep/docs/calls/policies/cancellation OK\n";
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
