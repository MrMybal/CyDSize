---
id: overview
title: Welcome to CyDSize
description: Find the folders and files taking up space on your Windows drives.
section: Start here
order: 0
previous:
next: quickstart
revision: 10
---

## Your disk at a glance {#getting-started}

CyDSize helps you find files and folders taking up space on Windows. It scans file metadata, lets you browse the results as they arrive, and can queue unwanted items for the Windows Recycle Bin. It measures logical file lengths; a large item is not automatically safe to remove.

| You want to… | Start with |
| --- | --- |
| Find large files for the first time | [Guided first scan](doc:quickstart) |
| Install, update or move a portable | [Distribution and update guide](doc:updates) |
| Understand progress, filters or exports | [Scanning](doc:scanning) |
| Explain a size or percentage | [Understanding sizes](doc:sizes) |
| Recycle, cancel or restore | [Recycle Bin guide](doc:recycle-bin) |
| Resolve an unexpected result | [Troubleshooting](doc:troubleshooting) |
| Use an assistant, script or SDK | [Choose an integration](doc:automation#choose) |

For a quick scan:

1. Open **CyDSize.exe** and accept the Windows UAC prompt. Administrator rights are mandatory; declining elevation prevents the application from starting.
2. Select a drive from **Drive** in the top bar and click **Scan**, or use the folder button. You can also enter a folder path and press Enter.
3. Explore the file/folder list, which fills the workspace. The largest entries are easiest to spot after sorting by **Logical size**.
4. Open **Largest files** to inspect the 200 biggest files, or **File types** to compare extensions.

You can select several files or folders and send them to the Windows Recycle Bin through a cancellable background queue. A persistent history lets you restore them later. See [Recycling and restoration](doc:recycle-bin). **Show in Explorer** reveals an item in Windows.

## How to explore {#explore}

```image
{"id":"explorer-overview","src":"assets/explorer-en.png","alt":"CyDSize explorer in English with file sizes, shares and the scan status bar.","title":"Read the results in the explorer","controls":"minimal"}
```

The explorer is the main workspace. Start with its file list; open the map or details only when they help with your current task.

Choose **Tree** to expand folders with their arrows, or **Folder view** to see only the contents of the current folder. Double-click a folder to enter it. **Back** (Alt+Left) returns to the previously visited folder; the up arrow (Alt+Up) opens its parent and Home returns to the scan root. The view choice is remembered.

In **File types**, search extensions and check several types to combine them. Double-click a type, or click **Show files**, to open the explorer with the selected types. **Reset filters** clears the type selection and name search. Matching files retain their ancestor folders in the tree. Right-click a row for path copying, Windows Explorer navigation, folder exploration and recycling actions. **Scan / Stop** stays in the same place in the top bar and always controls scanning.

Folders have a filled yellow folder icon; files have a blue page icon with a folded corner. All selected rows use the accent color in their share bars and an outline on their map tiles. Percentages appear beside the bars on a solid background. Map text adapts to the tile background across the five themes.

Use **Percentage base** above the list to choose **Filtered contents** (the default), **Whole folder** or **Entire scan**. The denominator is displayed beside the choice and is remembered. See [Understanding sizes](doc:sizes#map) for the counting rules.

The **Ask AI** entry opens the CyDSize chat with the item's scan metadata. The sidebar opens the same panel. See [Assistant configuration](doc:automation#assistant).

The one-line status bar at the bottom shows the scan state, logical total, file/folder counts and duration. An error count opens **Scan issues**. The folder currently being scanned appears in the remaining space or its tooltip.

**Space map** and **Details** are toggle tabs above the list. Both panels start hidden to give the list all available space. Click either tab to show/hide its panel, or use the panel's close button. The choice is saved in your preferences. **Details** shows the selected item's size, path and descendant counts.

The map shows the immediate children of the current folder; each rectangle's area represents logical bytes. Click a rectangle to select it. Double-click a folder rectangle to zoom in. The up arrow returns to the parent; the home button returns to the scan root.

Read [Scanning](doc:scanning) for progress and access errors, and [Understanding sizes](doc:sizes) for the difference between logical bytes and occupied disk space.

## Keyboard shortcuts {#shortcuts}

| Shortcut | Action |
| --- | --- |
| Ctrl+O | Choose and scan a folder |
| F5 | Scan the current path again |
| Ctrl+E | Export the completed or stopped scan as CSV |
| Alt+Up | Return to the parent folder in the explorer |
| Alt+Left | Return to the previously visited folder |
| Alt+Enter | Open Windows properties for the selected item |
| F1 | Open this manual |
| Ctrl+click / Shift+click | Toggle selection / select a visible range |
| Ctrl+A | Select current tree rows or the largest-files list |
| Delete | Queue the selection for the Recycle Bin |

Shortcuts are suspended while a text field is active.

## Personalize the application {#options}

In **Options**, choose English or French, one of the five CyUI themes, and the text size. English is the default; language can also be selected at launch with `--lang fr`. Preferences are stored in `data/preferences.json` beside the executable.

You can save the current path, thread count and node limit as a JSON configuration. Loading a configuration fills the settings and never starts a scan automatically.

In **Options → Windows Explorer**, add or remove **CyDSize get** from the current Windows user's context menu. It starts an elevated scan of the chosen folder, drive or current folder background. On Windows 11 it appears under **Show more options**. Add it from the portable folder you intend to keep; if you move the application, add it again from its new location.

For scripting and assistant integration, see [MCP, CLI and Python](doc:automation) and the [C++ SDK](doc:cpp-sdk).

## Read this manual {#manual}

Press **F1** or open **Documentation/Documentation.html** with its complete **DocData/** folder. Reading works offline. Use the topic tree or **Ctrl+K** to search; results can lead directly to a matching section. The breadcrumb shows where a topic belongs, while the previous/next links follow the suggested learning path. Switch English/French to keep the same topic and section. **My space** holds your browser's bookmarks and notes.

CyDSize and its SDKs are licensed under GNU GPLv3 (`GPL-3.0-only`). Copyright (C) 2026 CyDSize contributors. Redistribution and modification are permitted under that license; the software comes without warranty. **Options → Licenses** opens the full application license. Dependencies keep their own license notices.
