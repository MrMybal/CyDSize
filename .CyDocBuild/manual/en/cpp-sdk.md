---
id: cpp-sdk
title: C++ SDK reference
description: Embed the scanner, inspect live results and export reports.
section: Integration
parent: automation
kind: api
order: 8
previous: automation
next:
revision: 4
---

## Link the library {#link}

The `sdk/cpp` directory contains headers, a Release x64 static library and a CMake package. Use a C++17 MSVC x64 project and the static CRT (`CMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded`). Point `CMAKE_PREFIX_PATH` at `sdk/cpp`, then link the exported target:

```cmake
find_package(CyDSize CONFIG REQUIRED)
target_link_libraries(my_application PRIVATE CyDSize::Core)
```

The scanner has no dependency on ImGui or CyUI. The optional graphical application uses CyUI independently.

## Scan lifecycle {#lifecycle}

```cpp
#include <cydsize/scanner.hpp>

cydsize::Scanner scanner;
cydsize::ScanOptions options;
options.threads = 2;
options.max_nodes = 80000000;
scanner.start(L"D:\\Projects", options);
scanner.wait();
scanner.visit([](const cydsize::ScanResult& result) {
    cydsize::write_json(result, L"report.json");
});
```

`start(root, options)` validates the target and starts asynchronous enumeration. It throws for invalid options, a missing target, a file target or a reparse-point root. Call `cancel()` to request cancellation and `wait()` to join the worker. Destruction cancels and waits automatically. `running()` can be polled.

`Scanner` is single-owner: call `start` and `wait` from the owning thread. `cancel`, `running`, `visit` and `snapshot` can be used concurrently with scanning. Starting a second scan while one is running is rejected. A stopped scanner can be reused.

## Read results {#results}

`visit(callback)` holds a shared lock and lends the current coherent `ScanResult`. Do not retain references beyond the callback and do not invoke scanner methods inside it. Keep callbacks short so enumeration can progress.

`snapshot()` copies the complete result and can be expensive for millions of entries. Use it when you need an owned result, particularly after completion.

`ScanResult.nodes[0]` is the scan root. Nodes contain a UTF-8 `name`, a parent ID, child IDs, `bytes`, descendant `files` and `folders`, a Unix modification timestamp, and directory/reparse/access flags. IDs are valid only within that scan. `result.path(id)` reconstructs an absolute native path.

`ScanResult.state` is `idle`, `running`, `completed`, `cancelled`, `failed` or `limited`. `partial()` is true for unfinished/limited/failed scans and for completed scans with access errors. Check `issue_count`, `issues` and `skipped_links` before treating totals as exhaustive.

## Reports and helpers {#reports}

| API | Contract |
| --- | --- |
| `drives()` | Windows volume paths, labels, filesystem, capacity and free bytes |
| `largest_files(result, limit)` | File node IDs ordered by descending logical size |
| `format_bytes(bytes)` | Human-readable binary units |
| `summary_json(result, limit)` | JSON summary with bounded lists |
| `write_json(result, output, limit)` | Write the same summary as UTF-8 JSON |
| `write_csv(result, output)` | Write every retained node as UTF-8 CSV with BOM |

The default report list limit is 100. The in-progress `top_files` member is a min-heap, not an ordered list; use `largest_files` instead. Output functions overwrite their destination and throw if writing fails. See [Understanding sizes](doc:sizes) for counting semantics.

## Recycle Bin queue {#recycle-api}

When scheduling a scanned file, pass `Node::modified_filetime` as `TrashRequest::expected_filetime` together with its exact `bytes`. The queue checks the size and the Windows modification time in 100 ns units before recycling. Leave this field at zero for directories. Recompile C++ consumers with the headers and static library from the same build.

Include `<cydsize/trash.hpp>` and link the same `CyDSize::Core` target. `TrashQueue(state_directory, grace_seconds = 10)` starts its own COM worker and loads its append-only history in the background. `snapshot()` returns states, paths, dates, errors and the queue's `ready`, `paused` and `storage_error` values. `revision()` lets clients avoid copying unchanged snapshots.

`enqueue(vector<TrashRequest>)` queues paths and returns task IDs. Requests can supply a logical byte count and the scan's `expected_modified` Unix timestamp. Parent/child selections are deduplicated. Call `cancel(id)` for pending work, `restore(id)` for an item retained in the bin, and `pause(bool)` to control scheduling. `TrashEntry.in_bin` remains true after a failed or cancelled restoration, allowing another attempt. All methods are thread-safe; destruction stops the worker and retains unfinished queued records.

`restore_many(ids)` queues a group of history entries, ordering parent folders before separately recycled children. The queue processes scheduled tasks in submission order.

The queue must be ready and writable before enqueueing. Native file operations, source validation and durable history writes run on the worker. Reopening a history with queued work pauses scheduling. The queue does not overwrite restore destinations or fall back to permanent deletion. See [the user guide](doc:recycle-bin) for support and recovery limits.
