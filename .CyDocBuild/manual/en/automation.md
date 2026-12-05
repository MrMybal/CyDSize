---
id: automation
title: Chat, MCP, CLI and Python
description: Control the live CyDSize window or run independent scans from scripts and assistants.
section: Integration
order: 7
previous:
next: cpp-sdk
revision: 15
---

## Choose an integration {#choose}

Use the built-in assistant to work in CyDSize without configuring an external client. Use desktop MCP to control the open window from another client. Use the standalone CLI, MCP or Python SDK for independent scans with retained reports. These independent jobs do not change the scan displayed in the window.

| Goal | Entry point | Continue with |
| --- | --- | --- |
| Chat about the current scan | **Ask AI** | [Assistant](doc:automation#assistant) |
| Control the open window | **MCP / SDK → Start desktop MCP** | [Desktop connection](doc:automation#desktop) |
| Run an independent scan | `cydsize-cli.exe scan` or stdio `mcp` | [CLI](doc:automation#cli) / [MCP](doc:automation#mcp) |
| Reuse Python scripts | `Client.scan` / `Client.drives` | [Python SDK](doc:automation#python) |
| Embed the native scanner | `CyDSize::Core` | [C++ SDK](doc:cpp-sdk) |

```graph
{"id":"integration-map","title":"Window control and independent reports","controls":"minimal","nodes":[{"id":"client","title":"External client","description":"Choose the desktop service for the current window or the standalone CLI/MCP for independent reports.","x":0,"y":0,"outputs":[{"id":"desktop","label":"Desktop MCP","type":"exec"},{"id":"jobs","label":"Standalone CLI / MCP","type":"exec"}],"href":"doc:automation#choose"},{"id":"window","title":"Open CyDSize window","description":"Uses the displayed scan, current selection and the window’s permissions and profile.","x":340,"y":0,"inputs":[{"id":"in","label":"Window operations","type":"exec"}],"href":"doc:automation#desktop"},{"id":"worker","title":"Independent scan","description":"Creates a retained job, separate from the scan displayed in the window.","x":340,"y":210,"inputs":[{"id":"in","label":"Scan request","type":"exec"}],"outputs":[{"id":"report","label":"Result","type":"data"}],"href":"doc:automation#mcp"},{"id":"reports","title":"Retained reports","description":"Read JSON/CSV reports by job ID and follow resource chunks for large results.","x":680,"y":210,"inputs":[{"id":"in","label":"JSON / CSV","type":"data"}],"href":"doc:automation#mcp"}],"links":[{"from":["client","desktop"],"to":["window","in"]},{"from":["client","jobs"],"to":["worker","in"]},{"from":["worker","report"],"to":["reports","in"]}]}
```

The graph's text view lists each role and its connections, with direct documentation links. Choose **Explore graph** to pan or zoom; **Escape** returns to reading. For connection failures, see [Troubleshooting](doc:troubleshooting#connection).

## Use the assistant {#assistant}

Open **Ask AI** in the sidebar. From a file, folder or map tile, **Ask AI** opens the same panel with the item's scan metadata. Review **Shared context** before connecting. The selected provider receives that context and any metadata returned by the tools it calls. Choose a provider and model, then use **Connect / New chat** or **Restore conversation**. The panel streams replies and offers Stop while a turn is running.

The assistant can run a scan in the open window with its Windows permissions, read scan metadata, navigate pages and folders, select items, change options, and manage Recycle Bin tasks. **Choose a folder for separate scan jobs** applies to scans with retained reports. Codex App Server and the API profiles OpenAI, Anthropic, OpenRouter, Ollama, OpenAI-compatible, LM Studio and llama.cpp receive the shared tool registry with a model that supports tool calls. Other detected clients can answer questions using their supported transport.

Detection runs in the background and reports installation or configuration. Actual connection validates access. API keys are reused from the environment or Windows Credential Manager. Keep existing preferences in data/assistant-providers.json. The SDK stores new conversations privately in data/assistant/conversations. **API context limit** reduces the input window for host-managed histories. The saved transcript is retained and native clients manage their own context.

## Control the open window {#desktop}

For an external assistant or script, choose a profile under **MCP / SDK → Control the open window** and click **Start desktop MCP**. Copy the desktop configuration into a client that supports Streamable HTTP. The service listens on `127.0.0.1`. **Local controlled** is the default for new installations and preferences without a saved profile. CyDSize keeps an existing profile selection. Stop the service before changing its profile.

| Profile | Connection | Operations |
| --- | --- | --- |
| Free | Address only | All registered operations, without a confirmation prompt |
| Local controlled | Address only | CyDSize permissions and confirmation prompts |
| Token only | Address and token | All registered operations, without a confirmation prompt |
| Protected | Address and token | CyDSize permissions and confirmation prompts |

While **Free** is running, any process on the computer can call the exposed tools with the window's permissions. The service starts only when enabled. Token profiles generate a fresh token at each start and include the Authorization header in the copied configuration. The integrated chat uses its own existing permissions and works with the service stopped.

CyMCPHub can discover the running service by probing local listeners. Hub builds that support `/.well-known/cymcp` can identify the window even when the profile requires a token. The public loopback response contains only the name `CyDSize`, the MCP server version, the `mcp` protocol, the path `/mcp` and `requiresToken` for the active profile. Connections and tool calls follow the profile shown in the app.

In a terminal, replace PORT with the number displayed in CyDSize. This example uses **Local controlled** to read the current state and open the Largest files page.

    .\cydsize-cli.exe --connect http://127.0.0.1:PORT list-operations
    .\cydsize-cli.exe --connect http://127.0.0.1:PORT invoke desktop_state
    '{"action":"page","page":"largest"}' | Set-Content -Encoding utf8 desktop-args.json
    .\cydsize-cli.exe --connect http://127.0.0.1:PORT invoke desktop_navigate --params-file desktop-args.json

For **Token only** or **Protected**, click **Copy access token**, set `$env:CYMCP_TOKEN = (Get-Clipboard -Raw).Trim()` before the command and clear it with `Remove-Item Env:\CYMCP_TOKEN` afterwards.

| Operation | Purpose |
| --- | --- |
| desktop_state, desktop_scan | Read the active window state or start and stop its displayed scan. |
| desktop_items | Read metadata for items, folders, largest files, file types, and scan issues. |
| desktop_navigate, desktop_settings | Navigate, select items, and change filters, sorting, layout, appearance and scan options. |
| desktop_tasks, desktop_task_action | Read Recycle Bin history, pause and cancel tasks, or request recycling, restoration, retry and resume. |
| desktop_action | Request exports, configuration file dialogs and Explorer menu changes, or open item properties, Explorer, and help. |
| desktop_assistant | Inspect and discover providers, change provider or model settings, cancel a turn, and request connecting, restoring a conversation or disconnecting. |
| desktop_confirmation | Read the result of a request waiting for local approval. |

Use current `scanId` and node IDs from `desktop_state` and `desktop_items` when acting on scanned items. With **Free** and **Token only**, provide an absolute `path` for `desktop_action` browse, export and configuration calls. With a controlled profile, some calls return `awaiting_confirmation` and a `requestId` you can pass to `desktop_confirmation`. When approved, Recycle Bin requests enter the queue. Check their progress with `desktop_tasks`. Use **Stop desktop MCP** to close external access to the open window.

## Native command line {#cli}

Launch from the portable directory. Use absolute paths for registry scan arguments. The existing scan command retains its original flags and JSON output.

    .\cydsize-cli.exe --help
    .\cydsize-cli.exe drives
    .\cydsize-cli.exe scan "D:\Projects" --threads 2 --json report.json --csv report.csv
    .\cydsize-cli.exe list-operations
    .\cydsize-cli.exe describe scan_directory
    '{"path":"D:\\Projects","maxNodes":10000}' | Set-Content -Encoding utf8 args.json
    .\cydsize-cli.exe invoke scan_directory --params-file args.json

Commands emit JSON on stdout, errors on stderr. The legacy scan has exit codes 0 (done), 1 (failure), 3 (entry limit) and 130 (cancelled). Invoke returns 0 for completed jobs including partial reports, 1 for a failed call or job and 130 for cancellation. Check summary.partial and summary.state. Use --params for inline JSON, or --params-file for reliable shell quoting. --data-dir selects a local job store and allows another CLI process to read results by ID. The standalone scanner and its automation store are independent of which folder is open in the graphical explorer.

## MCP configuration {#mcp}

Copy the stdio configuration from **MCP / SDK**. It includes the current path to `cydsize-cli.exe` and the arguments `["mcp"]`. If you use the portable `mcp-config.json` template, set `command` to the full path to the executable on your machine. Standard input/output is a private connection launched by the MCP client under its Windows account.

For a separately running instance, set CYMCP_TOKEN (a random token of at least 32 characters), run cydsize-cli.exe serve --port 8766 and connect to http://127.0.0.1:8766/mcp with a Bearer header. A terminal can use --connect http://127.0.0.1:8766/v1 to address that instance. Use the same token. The HTTP service binds only to IPv4 loopback.

| Operation | Purpose |
| --- | --- |
| list_drives, op_list_drives | Read Windows volume metadata. |
| scan_directory | Run a native scan and return a retained job. |
| op_scan_directory | Start a job immediately. Pass {"parameters":{"path":"D:\\Projects"}}. |
| cy_get_job, cy_cancel_job | Poll progress or cancel by jobId. A stopped server leaves interrupted work recorded and the SDK does not replay it. |
| read_report | Retrieve the complete existing JSON or CSV with offset and nextOffset. |
| open_report_resource, read_report_resource | Open a private SDK result URI and follow its chunks. MCP clients can also use resources/read. |
| cy_export_job, cy_finish_task | Export completed reports to a new directory with --allow-export, or explicitly remove the server's retained outputs. Provide jobId to clean a prior run. |

Use --read-only on CLI or MCP to deny scans, cancellation, cleanup and export. The live jobs use Windows account permissions. Job metadata and reports are stored in data/automation/jobs by default, privately for the Windows user. They survive reconnects and restart. When a full JSON summary exceeds 256 KiB, the inline summary contains totals and the complete file stays accessible. A generated CSV is bounded to 4 GiB. The automatic maxNodes uses available memory up to 80 million nodes. Reports use the same native scanners and counting rules as the graphical explorer.

Optional global flags go before the command. MCP and the integrated assistant use on-demand search/describe/call tools by default. --compact retains this default; --direct-tools exposes full MCP schemas when neither Code Mode nor the documentation index is enabled. The standard catalogue and CLI discovery remain available. --cache-ttl sets the discovery TTL in seconds for clients that support it. Live jobs are checked through cy_get_job and only immutable report snapshots are exposed as SDK resources. --spool allows report snapshots larger than 1 MiB to use a private disk cache of up to 1 GiB, with a default 30-minute TTL and at most 32 entries. Use --report-ttl SECONDS to tune resource retention independently. search_help uses the SDK’s literal grep over cydsize://help/automation. Expired references can be reopened from the retained report. --metrics FILE writes only operation names, sizes, timings and statuses to private JSONL. This application does not connect external application tools to the chat.

## Discover and filter APIs {#discovery}

Start with `cy_tools_search({view:"categories"})` to list function counts. Use
`category:"desktop"`, `"volumes"`, `"scans"`, `"jobs"`, `"reports"` or
`"documentation"` and an optional `query`, then load the needed schema through
`cy_tools_describe({name})`. Invoke through `cy_tools_call({name,arguments})`.
Names such as `desktop.state`, `volumes.list`, `scans.start`, `jobs.get` and
`reports.read` group the APIs. Historical names remain available in `general`.

Add `grep:{text:"error",ignore_case:true,limit:20,context_lines:1}` to
`cy_tools_call` to filter its result inside the SDK. Continue with
`cy_resources_grep` using `resource.uri`, `nextCursor` and the same options.
The command runs once; no external grep executable is needed. Matching is literal,
with ASCII case folding. Retained results are private and expire with their TTL.

The distributed build enables Code Mode by default and provides `cy_tools_execute({code,input})`.
The async JavaScript body can call several APIs with `await tools.call(name,args)`
and return only the useful fields. Without Code Mode, make successive
`cy_tools_call` requests. The application executes JavaScript internally, with
no Node.js or helper process. Completed actions are never automatically replayed.

Codex app-server and API connections use attached tools. CLI adapters such as
codex-exec, Claude Code and ACP require their supported native MCP configuration;
point it to the desktop endpoint or standalone stdio server. Unsupported direct
attachment does not silently select another route.

Code Mode can be disabled with `--no-code-mode` or `CYDSIZE_CODE_MODE=0`.
The documentation index is enabled by default, with an embedded AI guide and a
manual link resolved relative to the executable. No document is read at startup.
Override it with `--documentation-index FILE` or `CYDSIZE_DOCUMENTATION_INDEX`;
disable it with `--no-documentation` or `CYDSIZE_DOCUMENTATION=0`.
`sdk/examples/documentation-index.json` illustrates custom links and resources.
`cy_tools_search({view:"documentation"})` lists the AI guide and manual links
without downloading them. Read `readable:true` entries with `cy_resources_read`.
The embedded guide and files explicitly selected by the host configuration are readable resources.
CyDoc, Markdown, HTML, PDF, OpenAPI and custom format labels are supported as links.

## Python SDK and upgrades {#python}

Client.scan and Client.drives continue to execute the native CLI. The portable includes CPython's standard library for existing Python scripts and the old app/tool.py entry point. MCP and chat themselves use native code.

To recover reports still present in a previous SQLite job store, run the command below from the upgraded portable. It reads the database and reports without changing the source. It imports completed jobs by their original ID, marks unfinished jobs interrupted, and lists prior report files already cleaned by the old runtime as unavailable.

    .\runtime\python\python.exe app/tool.py migrate-reports data/mcp

Then use `invoke cy_get_job` with the original job ID. The compatibility launcher forwards common automation commands to the native CLI. The standalone HTTP server started with `serve` requires `CYMCP_TOKEN`. Local HTTP access to the graphical app follows the window's selected profile. Legacy client issuance, shared sessions, import-file and resource reservation APIs are specific to the previous runtime and have no corresponding operation in CyDSize.

See the [C++ API](doc:cpp-sdk) to embed scanning directly.
