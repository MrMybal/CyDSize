---
id: troubleshooting
title: Solve a problem
description: Diagnose startup, partial scans, unexpected sizes, recycling and offline help.
section: Help
order: 6
previous: recycle-bin
next:
revision: 4
---

Choose the symptom you see, follow the check, then confirm the expected result. For a first scan, use the [guided tutorial](doc:quickstart).

## The application does not start or access is denied {#startup}

Start **CyDSize.exe** from its complete extracted or installed folder and accept Windows elevation. Declining the UAC prompt prevents the graphical application from starting. CLI and MCP processes inherit their host's permissions.

If only some folders fail, open **Scan issues** from the error count in the status bar. Administrator rights do not make every system folder readable. Choose a folder you can access; do not change system permissions just to complete a scan.

**Expected result:** the window opens and the accessible folder is scanned. Remaining access errors identify omitted data; see [Protected folders and links](doc:scanning#access).

## A scan is partial, slow or reaches its limit {#partial}

| What you see | Check and action | Expected result |
| --- | --- | --- |
| Progress without a percentage | Directory count is unknown until enumeration ends. Watch the counts and current path. Try a smaller folder to compare. | Counts advance; a final state appears when traversal ends. |
| Cancelled / stopped | **Stop** retains the discovered entries. Use **F5** for a new full traversal. | The new scan replaces the partial result. |
| Limit reached | The entry limit bounds memory use. Scan a narrower folder first; adjust the limit in Options only if enough memory is available. | The narrower scan completes without hitting the limit. |
| Completed with errors | Read **Scan issues**; some entries were inaccessible, disappeared or had an invalid name. | You can identify why the total is partial, even when scanning has finished. |

Export is available after completion or stopping and preserves partial status. See [Scan settings](doc:scanning#stop) before changing concurrency.

Use **Recover my access…** from an item's right-click menu, from **Scan errors** for a denied path, or in the failed task details. When Windows identifies a specific blocked child, CyDSize opens the review for that child directly.

Review the Windows account and the listed paths. **Grant Modify** gives that account read, write and delete access to the displayed items only. Ownership and existing permissions are preserved. Links, volume roots and protected system folders are excluded. Explicit denies may prevent a repair. Refresh the scan with **F5**. No deletion starts and no failed task resumes until you request it.

## Totals or percentages look wrong {#sizes}

1. Choose **Reset filters** and check the current folder and **Percentage base** above the list.
2. Use **Folder view** to compare immediate children. Tree parents already include their descendants; adding every row double-counts them.
3. After recycling, restoring or changing files outside CyDSize, press **F5** to refresh the scan. Restart CyDSize to refresh the sidebar's Windows capacity indicators.

**Expected result:** sizes and shares use the intended folder and denominator. A remaining difference from Windows used space can come from allocation, compression, hard links, skipped links or access errors. See the [worked example](doc:sizes#map) and [drive capacity](doc:sizes#capacity).

## A recycling or restoration task does not finish {#recycling}

Open **Tasks & Recycle Bin**, select the task and read its result before retrying.

| Symptom | Check and remedy | Expected result |
| --- | --- | --- |
| Waiting / paused | Recycling waits ten seconds; reopened pending tasks start paused. Review them and choose **Resume queue** when ready. | Each window runs its tasks one at a time. |
| Cannot recycle a folder under a filter | Clear name/type filters before selecting a folder. Filtered recycling targets files. | The folder action becomes available for a supported local target. |
| Item changed or was replaced | Rescan and inspect the current item before making a new request. | The request uses the current identity rather than stale scan metadata. |
| Restore destination exists | Move or rename the conflicting destination, then retry restoration. | The item is restored without overwriting existing data. |
| Recycled item unavailable | Check the Windows Recycle Bin. Data removed from it cannot be restored by CyDSize. | You know whether recovery remains possible. |
| Another window | Pause or cancel the task in its original window. | Other windows can continue processing their own tasks. |
| Windows refusal without a code | Under **Needs attention**, try **Force recycling…** to keep a recovery option. | The CyDSize bin still uses disk space. |
| Permanent deletion requested | Select the item and choose **Force deletion…**. Check the paths and confirm. | Check for partial failures if any items remain on disk. |
| Item too large | Open **Recycle Bin Properties** to check the drive’s limit. Raise the limit or select smaller groups. | Look for **In Recycle Bin** in history to confirm success. |
| Path too long | Shorten a parent folder name, then press **F5** to scan again. | You can select the item at the new path. |
| History cannot be written | An older version of CyDSize may lock the directory. Check that `data/` is writable and storage has free space. Keep the history files, then restart CyDSize after resolving the cause. | The task view no longer reports a storage error before new operations are submitted. |

After an interrupted operation with an uncertain result, inspect both the original path and Windows Recycle Bin before retrying. Read [Recovery and supported targets](doc:recycle-bin#storage).

## The assistant or MCP client cannot connect {#connection}

For the built-in assistant, check the selected provider and model, then use **Connect / New chat**. Detection alone does not prove that access works; tool calls require a compatible model.

For the open window, confirm that **Start desktop MCP** is active, recopy its current address and configuration, and use a Streamable HTTP client. Token profiles generate a new token on each service start. For independent scans, use the separate stdio configuration or token-protected standalone service.

**Expected result:** the client can read the intended service's state. A controlled request waiting for local confirmation is connected but not yet approved. Use [Choose an integration](doc:automation#choose) to distinguish the services.

## F1, a page or an illustration does not open {#manual}

Open **Documentation/Documentation.html** directly from the application folder. Keep its entire **DocData/** folder beside it. Extract the full archive first; GitHub's source viewer cannot run the manual. Copying the HTML alone is insufficient.

**Expected result:** navigation and text appear without a server or Internet access. If the manual opens but one topic does not, return to the overview or search with **Ctrl+K**. The language selector keeps the same topic and section in English or French. Use **Escape** to close an enlarged illustration; a graph scrolls with the page until you choose **Explore graph**.

If F1 still fails, include the help entry used, the page title, CyDSize version and exact error in your report to the [issue tracker](https://github.com/MrMybal/CyDSize/issues). Review paths, filenames and screenshots for private information before sharing them.
