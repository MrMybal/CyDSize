---
id: quickstart
title: Find your first large files
description: Scan a folder, compare its files and save a report in a few steps.
section: Start here
parent: overview
order: 1
previous: overview#getting-started
next: scanning
revision: 2
---

Find which files take up space in a folder you know, then save the results. This tutorial only scans metadata and exports a report. For recycling, continue with [Recycle files and restore them](doc:recycle-bin).

## Before you start {#prepare}

Use Windows x64 and an extracted or installed copy of CyDSize. Keep its files together. Choose a small local folder for your first scan and a writable location for the report. The graphical application asks for administrator rights at launch.

## Install or update {#installation}

Download the [offline setup or complete managed portable](doc:updates#download). Start `CyDSize.exe`; `Launch-French.cmd` selects French. Keep the complete folder and its `data/`. Both editions use their own CyInstaller engine. The [update guide](doc:updates) explains private downloads, verification, moving a portable and migrating an older copy.

## Scan and inspect {#first-scan}

```steps
{"items":[{"title":"Open and choose a folder","body":"Start **CyDSize.exe**, accept the Windows UAC prompt and press **Ctrl+O**. Choose your folder.","result":"The selected path appears in the top bar and scanning starts. File and folder counts begin to update.","troubleshooting":"If the window does not open or access fails, see [Startup and access](doc:troubleshooting#startup)."},{"title":"Read the completed result","body":"Browse while scanning, then wait for the final state in the bottom status bar. Click its error count if one appears.","result":"You see a completed result, or an explicit partial state with a reason. The totals describe files actually retained by this scan.","troubleshooting":"For a stopped scan, access errors or **Limit reached**, use [Partial results](doc:troubleshooting#partial)."},{"title":"Find a large file","body":"Open **Largest files** to see up to 200 files sorted by size. Select one and use **Show in Explorer** to inspect its location.","result":"Windows Explorer reveals the selected file. Its logical size describes its length, which can differ from occupied disk space.","troubleshooting":"For a difference from Windows drive usage, read [Understanding sizes](doc:sizes#capacity)."}]}
```

## Narrow the result {#filter}

Open **File types**, search for an extension present in your scan, select it and click **Show files**. In the explorer, choose **Folder view** and double-click a folder containing matches. Use **Back** to return.

**Expected result:** the list shows the selected types and folders leading to matches. With **Percentage base → Filtered contents**, sizes and shares refer to matching files inside the opened folder. A folder can stay visible because it contains matching descendants.

Choose **Reset filters** to show all types and clear the name search. See [Percentages and the map](doc:sizes#map) for a numerical example.

## Keep a report {#report}

After the scan finishes or stops, press **Ctrl+E**, choose a CSV destination and save. Open it in a spreadsheet program that supports UTF-8.

**Expected result:** the CSV contains every retained entry, with exact byte counts and scan status. Explorer filters do not restrict this export. A stopped or incomplete scan remains identified as partial. See [Export](doc:scanning#export) for CSV and JSON differences.

For your next scan, use **F5** to refresh the current path, or **Ctrl+O** to choose another folder.
