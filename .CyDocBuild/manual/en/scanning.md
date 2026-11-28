---
id: scanning
title: Scanning drives and folders
description: Follow progress, stop scans and understand incomplete results.
section: Guides
order: 2
previous: quickstart
next: sizes
revision: 6
---

## Start and follow a scan {#start}

Choose a drive or folder. CyDSize enumerates directory metadata in background threads; it does not read file contents. The size, file count and folder count update as batches arrive. The progress bar is indeterminate because the number of folders is not known before enumeration finishes.

You can browse results during scanning. Their order is refreshed periodically, so newly discovered entries may appear after a short delay. File size zero is valid for an empty file, an empty folder or a skipped link.

Search matches file and folder names, with ASCII case ignored. Matching descendants keep their ancestor folders visible. **Folders only** hides file rows. Click a column title to sort; click again to reverse the direction.

The **File types** page has its own extension search and a checkbox per type. Selected extensions are combined with OR, then combined with the explorer name search with AND. **No extension** includes extensionless files. The filter covers descendants throughout the scan: Tree keeps their paths visible, while Folder view shows matching immediate files and folders containing matches. Filtering runs in short batches with progress so controls remain responsive. **Reset filters** clears both names and selected types.

With **Percentage base → Filtered contents**, folder sizes sum matching descendants and the column becomes **Matching size**. **Whole folder** and **Entire scan** keep full scanned sizes. See [the worked example](doc:sizes#map). While a filter is active, recycling and Ctrl+A target file rows; folder recycling is disabled to avoid including hidden nonmatching files. Clear the filters to recycle folders.

## Stop or restart {#stop}

**Stop** requests cancellation. The current batches finish, worker threads exit, and the retained results are explicitly marked incomplete. You can export these partial results once the scan has stopped. **F5** runs a fresh scan of the path in the toolbar.

Under **Options → Scan settings**, **Automatic scan threads** is enabled by default. It selects one worker for seek-sensitive storage, up to eight for SSD-like storage, or up to four if Windows cannot identify its seek behavior, capped by the CPU thread count. Network shares use up to two workers. Disable it to select 1–8 workers manually. Old default two-worker preferences upgrade to automatic mode; custom counts and explicitly loaded old configurations stay manual. Changes apply to the next scan.

Directory metadata is read in 64 KiB batches with reusable worker buffers and fewer progress locks. Drivers that do not support this method use the compatible Windows enumeration path. CLI scans use automatic concurrency unless **--threads 1..8** is supplied; **--threads auto** selects it explicitly. **--compatible-reader** forces the fallback for diagnostics. The C++ SDK exposes `automatic_threads` and `bulk_directory_reads` in `ScanOptions`; explicit Python/MCP thread counts are preserved.

The node limit bounds how many file/folder entries are retained in memory. The default is 80,000,000 entries. Reaching it stops the scan with **Limit reached**, rather than claiming it completed. Large scans can use substantial memory; scan a narrower folder when appropriate.

When upgrading from the old default of 8,000,000, the saved default setting automatically becomes 80,000,000 on launch. Other custom limits and explicitly loaded scan configurations are preserved. The application records the current default when saving preferences, so a later deliberate choice of 8,000,000 is preserved too.

## Protected folders and links {#access}

Access-denied errors, missing entries and other enumeration failures appear under **Scan issues**. An otherwise finished scan with errors is marked partial. Only the first 2,000 issue details are retained; the error count includes every reported failure.

The graphical application requires administrator rights through the Windows UAC prompt at launch. Some system folders still deny access under Windows security rules; those errors are reported without stopping the rest of the scan. The CLI and MCP inherit their launching process's permissions, so use an elevated terminal or host when needed.

An entry whose name contains invalid UTF-16 is skipped and reported with error 1113, rather than stopping the entire scan. Its diagnostic path uses a replacement character for display only. It is excluded from totals and selectable results, so recycling cannot act on an approximated path. Valid Unicode names, including supplementary characters, are preserved.

Directory junctions, symbolic links and other reparse points are listed but skipped, including reparse-point files. They contribute zero bytes and do not add file/folder counts. This prevents cycles and avoids traversing another volume or a cloud placeholder. A reparse point cannot be used as the scan root.

## Export {#export}

The CSV export contains every retained entry, with its path, logical bytes, file/folder counts, link/access flags and scan status. The JSON export contains the summary, root children, largest files, extension distribution and issue details. The child, largest-file and extension lists default to 100 entries each; up to 2,000 issue details are included.

CSV paths are quoted, Unicode is preserved with a UTF-8 BOM, and formula-like cells are protected for spreadsheet readers. Exports explicitly retain partial-scan information. The export controls become usable once the scan finishes or stops.

Explorer name and type filters do not restrict exported entries. For a guided example, see [Keep a report](doc:quickstart#report). If progress or totals look unexpected, use [Troubleshooting](doc:troubleshooting#partial).
