---
id: automation
title: MCP, CLI and Python
description: Run native scans from scripts or an assistant using CyToolsCore.
section: Integration
order: 3
revision: 3
---

## Ask about a file or folder {#assistant}

Choose **Ask AI** from a row or map tile's context menu. A separate native window keeps the selected item's exact path, type, logical size, counts, timestamps and scan status. For a folder it includes a sample of up to 12 child names and sizes. It can include up to 32 additional selected items within a metadata size budget; the shared selection count is visible in **Shared context**. File contents are not read by CyDSize.

The window reuses the CyToolsCore assistant connection saved in **MCP / SDK**. When no complete connection exists, it opens that configuration with the item context preserved. Enter the existing Core HTTP endpoint (normally ending in `/v1`), its client token, the configured AI operation ID and its string prompt field. Optional backend/model IDs and base parameters belong to that Core operation. CyDSize does not select a provider on your behalf. **Check CyToolsCore connection** lists the real tool and operations without sending the question or context.

The non-secret configuration is stored beside the application in `data/core-connection.json`; the client token is stored in Windows Credential Manager for this Windows account and installation location. Moving the portable folder requires saving the connection token again. Remote endpoints require HTTPS; loopback HTTP is supported by the Core SDK. The native GUI alone needs no Python, but this feature requires the bundled Python runtime and `app/assistant_bridge.py`.

Write the question and choose **Send through CyToolsCore**. The companion uses the actual Core HTTP SDK to create a temporary session, submit the configured operation, poll its job and display its answer or error. **Cancel request** asks Core to cancel the job. Closing the window also requests cancellation and cleanup of its owned task; the disk explorer remains independent. The bridge sends the question and metadata to the configured Core service, which routes them through its existing AI configuration. Its operation and permissions determine what the remote assistant can do.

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
{"parameters":{"path":"D:\\Projects","threads":2,"maxNodes":80000000,"limit":100}}
```

The target is inspected in place: it is not copied into task storage. The runtime account must already have permission to read the target directories. Reports are created inside the job's private output directory.

The result contains the same JSON summary as the native CLI, plus paths to JSON and full-tree CSV reports. MCP tasks are temporary. Preserve wanted results using `cy_export_job` before calling `cy_finish_task` or closing the MCP session. The SDK's schema and job lifecycle come from the actual CyToolsCore runtime used by CyDoc Studio.

See the [C++ API](doc:cpp-sdk) to embed scanning directly in another native application.
