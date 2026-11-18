---
id: automation
title: MCP, CLI and Python
description: Run native scans from scripts or an assistant using CyToolsCore.
section: Integration
order: 3
revision: 5
---

## Ask about a file or folder {#assistant}

Choose **Ask AI** from a row or map tile's context menu. A separate native window keeps the selected item's exact path, type, logical size, counts, timestamps and scan status. For a folder it includes a sample of up to 12 child names and sizes. It can include up to 32 additional selected items within a metadata size budget; the shared selection count is visible in **Shared context**. File contents are not read by CyDSize.

CyDSize reuses the provider adapters from **CyTools AIChat**. At opening, it detects Codex, Claude Code, Antigravity and OpenCode clients, their existing sign-ins, local Ollama/LM Studio services and API keys already exported in the environment. Detection runs in the background and never sends a question. A ready provider is selected visibly on first use; your later provider/model choice is remembered. If no provider is ready, **MCP / SDK** shows the provider list while keeping the item context. **Detect again** refreshes its states and actual model lists.

Choose **Provider** and **Model**, write your question and press **Send through CyToolsCore**. Codex uses its advertised default model rather than assuming a model name. A native client can use its existing account without an API key. API providers require their own key; their standard endpoints are built in. You can add a key in the selected API provider's masked field. **Provider help** opens the official installation/sign-in guide. Only installed or configured providers can answer; an installed client does not by itself prove model access. A failed request remains an error and is not retried through another provider.

CyToolsCore runs locally inside the owned companion and manages the session, job, cancellation and cleanup. No Core server, URL, client token, operation ID or prompt-field setup is required. The companion is included in the portable folder and uses its private Python runtime. Questions run independently of the disk explorer; **Cancel request** cancels the Core job, and closing the window closes its owned process tree. The question and metadata reach the chosen provider under that provider's account and terms. CyDSize itself reads no file contents for this feature.

Non-secret choices are saved in `data/assistant-providers.json`. API keys are read from the existing environment or Windows Credential Manager; new keys never enter Core job parameters, command lines or exported preferences. CLI accounts remain managed by their own client. Provider support here covers the four agent clients, Ollama, a local OpenAI-compatible server such as LM Studio, OpenAI API, Claude API and OpenRouter. Full AIChat features such as its managed GGUF and speech engines are outside this integration.

## Native command line {#cli}

Run these commands from the portable application directory. Replace the example directory with your actual target. Paths containing spaces must be quoted.

```powershell
.\cydsize-cli.exe drives
.\cydsize-cli.exe scan "D:\Projects" --threads 2 --limit 100 --json report.json --csv report.csv
```

The CLI prints the JSON summary to stdout. `--progress` writes JSON progress messages to stderr. `--max-nodes` controls the retained-entry limit. Exit codes are 0 for completion, 1 for failure, 3 for a node-limited partial scan and 130 for cancellation. Access errors in subfolders are reported through `partial` and `errorCount`, even when the exit code is 0.

## Python SDK {#python}

The portable distribution includes a private Python runtime, the SDK and CyToolsCore. Set the native executable explicitly when using another Python installation. The SDK itself has no third-party dependencies.

```python
from cydsize import Client

client = Client(executable=r"D:\Apps\CyDSize\cydsize-cli.exe")
print(client.drives())
result = client.scan(r"D:\Projects", threads=2, limit=20,
                     json_output="report.json", csv_output="report.csv")
print(result["totalBytes"], result["partial"])
```

`Client.scan` also accepts `max_nodes` and a `check_cancelled` callback. Raising from that callback stops and reaps the owned native process before propagating the exception. Errors launching a scan raise `ScanError`, `ValueError` or `OSError`.

## MCP configuration {#mcp}

Open **MCP / SDK** in the application and copy the generated configuration into your MCP client. It points to the private Python runtime, `app/tool.py` and a dedicated data directory. The portable package also includes `mcp-config.json` with paths for its current location. Regenerate the configuration after moving the folder.

CyToolsCore exposes `op_list_drives` and `op_scan_directory`. Operations start asynchronous jobs. Poll `cy_get_job` with the returned `jobId`, or cancel with `cy_cancel_job`. For the scan operation, use this parameter envelope:

```json
{"parameters":{"path":"D:\\Projects","threads":2,"limit":100}}
```

When you omit `maxNodes`, MCP fits the limit to the runtime's memory budget, up to 80 million entries. The summary's `maxNodes` field reports the effective limit. The runtime rejects an explicit limit that exceeds the budget before starting the scan.

The target is inspected in place: it is not copied into task storage. The runtime account must already have permission to read the target directories. Reports are created inside the job's private output directory.

The result contains the same JSON summary as the native CLI, plus paths to JSON and full-tree CSV reports. MCP tasks are temporary. Preserve wanted results using `cy_export_job` before calling `cy_finish_task` or closing the MCP session. The SDK's schema and job lifecycle come from the actual CyToolsCore runtime used by CyDoc Studio.

See the [C++ API](doc:cpp-sdk) to embed scanning directly in another native application.
