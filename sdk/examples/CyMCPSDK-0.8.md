# CyMCPSDK 0.8.0 integration

CyDSize pins `721df76c33e49d7d7b05bb55dc388e2b2207184b` (0.8.0 plus the
parallel HTTP idle-timeout fix). `python tools/bootstrap.py` prepares a clean,
isolated pinned checkout, leaving modified dependencies untouched.

CyDSize currently targets Windows: its scanner, storage, desktop and UI use Win32.
This update does not claim Linux or Android application support. The SDK's native
discovery, grep and embedded interpreter retain their own portable implementation.

Configure the usual CMake build with:

```powershell
cmake -S . -B build/native -DCYMCP_BUILD_CODE_MODE=ON -DCYMCP_ENABLE_INSIGHT=ON
cmake --build build/native --config Release --parallel 4
ctest --test-dir build/native -C Release --output-on-failure --parallel 4
```

`CYMCP_BUILD_CODE_MODE` defaults to `ON`; `CYMCP_ENABLE_INSIGHT` defaults to `OFF`. Reconfigure with both `OFF` and build/test again
to verify the dependency-free variant. Code Mode needs a C11/C++20 toolchain and
the SDK-pinned QuickJS-NG 0.18.0 sources. Offline builds can set
`CYMCP_QUICKJS_SOURCE_DIR`. The interpreter is compiled into the application;
its license is staged in `licenses/QuickJS-NG-MIT.txt`.

| Runtime option | Effect |
| --- | --- |
| Default | Six gateway tools with embedded Code Mode and the lazy documentation index |
| `--compact` | Explicitly retain the default discovery gateway |
| `--direct-tools` | Full native MCP catalogue, unless Code Mode or documentation requires a gateway |
| `--code-mode` / `--no-code-mode` | Select six-tool CodeModeGateway / ordinary ToolGateway |
| `CYDSIZE_CODE_MODE=1` | Enable Code Mode for desktop, assistant and CLI; 0 disables it; absent uses the compiled default |
| `--documentation-index FILE` | Override the built-in lazy index with host-selected JSON links |
| `CYDSIZE_DOCUMENTATION_INDEX` | Index path for desktop, assistant and CLI |
| `--report-ttl SECONDS`, `--spool` | Shared private result retention, including filtered results |

A binary built without Code Mode rejects activation with `Unsupported`.
The original registry, CLI `describe`/`list-operations` and `/v1` remain available.
Gateway calls can be invoked locally through `invoke` or a persistent `jsonl`
session. MCP uses the gateway selected above. Example JSONL input:

```json
{"method":"invoke","name":"cy_tools_search","arguments":{"view":"categories"}}
{"method":"invoke","name":"cy_tools_search","arguments":{"category":"volumes"}}
{"method":"invoke","name":"cy_tools_describe","arguments":{"name":"volumes.list"}}
{"method":"invoke","name":"cy_tools_call","arguments":{"name":"volumes.list"}}
{"method":"invoke","name":"cy_tools_execute","arguments":{"code":"const v = await tools.call('volumes.list',{}); const h = await tools.call('documentation.search_help',{text:'scan'}); return {volumes:v.drives.length,matches:h.matches.length};"}}
```

See [AgentGuide.md](AgentGuide.md) for grep pagination and native API chains.
Aliases forward through the original registry with the original context, enforcing
the same permissions, schemas, cancellation and ownership. Controlled and
unrestricted desktop profiles each have their own gateway over the right registry.

For documentation, copy [documentation-index.json](documentation-index.json) and
fix the full manual URI for the installation. Paths are relative to the index.
`path` explicitly registers a bounded local text resource; without it the entry
is only a link. Only metadata and file size/mtime are inspected at startup. Bodies
are read on request, and changed files require a host restart for a new snapshot.
The SDK validates metadata, formats and URIs. It does not interpret PDFs, fetch
websites or give scripts filesystem access. An empty `entries` array disables the
documentation view. `--no-documentation` or `CYDSIZE_DOCUMENTATION=0` disables
the index explicitly. The default embedded guide is readable without a disk file;
the CyDoc link is resolved for the current executable location. All configured documents are host-authorized and readable
by connected principals; private command results remain owner-scoped.

Codex app-server and API adapters receive dynamic tools. External CLI adapters
that reject `ProviderConfig.tools` must use their native MCP configuration. Add
the desktop `/mcp` endpoint (including its selected profile's authorization) or
`cydsize-cli.exe [options] mcp`. No connection fallback is automatic. This project
does not claim live authentication/inference validation for every provider CLI.

CyInsight is optional and uses SDK-pinned CyInsightLib 0.1.1 at
`bc844721f2c1be0d037cc506be4f7d0d921329a4`, as a single shared runtime.
`CYMCP_INSIGHT_FETCH=OFF` with `CMAKE_PREFIX_PATH` selects an installed package;
`FETCHCONTENT_SOURCE_DIR_CYINSIGHTLIB` selects an offline checkout. The application
owns one session before constructing its producers. Set `CYMCP_TRACE_FILE` to an
explicit UTF-8 capture path to start recording; otherwise no capture is opened.
Workers finish before the session stops. Trace names are static; arguments,
scripts, document links, credentials and result contents are never trace payloads.
Windows builds and packaging deploy `CyInsightLib.dll` and its MIT notice together.
