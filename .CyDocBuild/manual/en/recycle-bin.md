---
id: recycle-bin
title: Recycle files and restore them
description: Multiple selection, background tasks, cancellation and persistent recovery history.
section: Guides
order: 4
previous: sizes
next: troubleshooting
revision: 6
---

## Select several items {#selection}

In the folder tree or the largest-files list, **Ctrl+click** adds or removes an item from the selection. **Shift+click** selects a range of visible rows. **Ctrl+A** selects the current visible tree rows or the largest-files list. The selection count appears above the results; **Clear selection** resets it.

Choose **Actions → Move selection to Recycle Bin**, use the right-click menu, or press **Delete**. **Clear selection** is also in **Actions**. Recycling never replaces the scan command in the top bar. If a folder and its children are selected together, the folder is queued once. Its contents are included in that operation.

The native scanner remains available during file operations. The displayed sizes are a scan snapshot. After a recycling or restoration operation affects the current root, CyDSize displays a message asking you to press **F5** to refresh the totals.

To bypass the Recycle Bin, select your items and use the red **Force deletion…** button or the same command in the right-click menu. Review the paths and choose **Delete permanently**. Processing can begin immediately. This includes all current folder contents and read-only files. Deleted items cannot be restored. An interruption may leave some of the folder contents on disk.

## Wait, pause or cancel {#queue}

```diagram
{"type":"flow","title":"From selection to restoration","description":"A pending request can be cancelled. After successful recycling, use history to request restoration while Windows still retains the item.","nodes":[{"id":"select","label":"Review selection","x":20,"y":20,"href":"doc:recycle-bin#selection"},{"id":"wait","label":"Wait at least 10 seconds","x":320,"y":20},{"id":"cancel","label":"Cancel: leave item intact","x":320,"y":180},{"id":"bin","label":"Windows Recycle Bin","x":700,"y":20},{"id":"restore","label":"Restore from history","x":700,"y":180,"href":"doc:recycle-bin#restore"}],"edges":[{"from":"select","to":"wait"},{"from":"wait","to":"bin","label":"Success"},{"from":"wait","to":"cancel","label":"Before execution"},{"from":"bin","to":"restore","label":"Item retained"}]}
```

A normal recycling task waits **10 seconds** before it can start. Tasks then run one at a time on a dedicated worker thread. The UI never waits for the Windows file operation or history disk writes.

Entries in the tree and the largest-files list display **Pending recycling** or their current task state. Descendants of a queued folder inherit its marker. A warning strip also marks pending entries on the space map.

Right-click a marked entry and select **Cancel pending tasks**, or use the **Actions** menu above the list. This also works from **Tasks & Recycle Bin → Needs attention**. Cancelling a queued task leaves its item untouched. Cancellation of an already running task is a request: if Windows has already recycled the item, use restoration instead.

**Pause queue** prevents the next task from starting; it does not interrupt the current one. Closing the application preserves queued work. At the next launch, pending tasks reopen **paused**, so you can review them before choosing **Resume queue**.

## Restore from history {#restore}

Open **Tasks & Recycle Bin → Recycle Bin history**. Each item retains its original path, dates, status and any error. Select several rows using their checkboxes and choose **Restore selected items**, or right-click one row and choose **Restore**.

Restoration runs in the same background queue. Missing original parent folders are recreated. If the original destination already exists, restoration fails with a conflict and keeps the recycled item available; move or rename the conflicting item before retrying. A last-moment collision is handled with a separate name rather than overwriting data; the actual restored path is recorded.

The history remains after restoration and after application restarts. It records items handled by this CyDSize installation, rather than every item in the Windows Recycle Bin. Windows can remove recycled data when its bin is emptied or managed by another application. Such an item cannot be restored by CyDSize; the failed attempt marks it unavailable when its stored identity can no longer be found.

The task page shows only applicable context actions, confirms accepted requests and explains paused restoration. Select a row for a readable result and expandable technical details. Changes to a folder timestamp do not block recycling; the queued folder identity is still checked. Changed files and replaced items remain protected.

Failed tasks remain under **Needs attention** across restarts. Filter by cause and select or right-click a row. A **Windows refusal** without a specific error does not establish a size limit.

**Force recycling…** retries the Windows Recycle Bin. If Windows refuses again, CyDSize tries to move the item to its own recoverable bin on the same drive. Items marked **In CyDSize bin** still occupy disk space under **data/trash/recovery** or **.CyDSize-Recovery** at the root of another drive. Use the history to restore them or delete them permanently. Interrupted forced actions require a new confirmation.

Failed recycling attempts offer **Retry recycling**, which queues a new attempt for the item currently at the recorded path. The previous failed attempt remains in history.

## Recovery and supported targets {#storage}

History is stored in **data/trash/history.jsonl** beside the executable. Keep that data directory when upgrading or moving the application. Open several windows to work on different drives. Each window has its own queue. Tasks marked **Another window** can be paused or cancelled in their original window. After recycling finishes, you can restore the item from any window. Pending work from a closed window is recovered on pause. A history write failure stops further file operations and appears in the task view.

Only local fixed-drive files and folders are supported. Volume roots, reparse points, paths through junctions and the history directory or its parents are refused. CyDSize requests the Windows Recycle Bin and aborts permanent-deletion fallback. A file changed or replaced after its scan/queue identity was captured is rejected rather than silently recycling the replacement.

If a task fails, choose **Show task** to see its path, cause and Windows diagnostic. For oversized folders, open **Recycle Bin Properties**, check the size limit for the relevant drive and retry, or recycle smaller groups. CyDSize uses extended paths and available short names. If Windows still refuses a long path, shorten a parent folder name and scan again.

An operation interrupted by an unexpected process or system crash is retained for review. If the last Shell result could not be recorded before the interruption, inspect the Windows Recycle Bin and original path manually. Do not restart an uncertain operation blindly.

The [C++ SDK](doc:cpp-sdk#recycle-api) exposes the same queue for native application integrations.

For paused work, conflicts or unavailable items, see [Task troubleshooting](doc:troubleshooting#recycling).
