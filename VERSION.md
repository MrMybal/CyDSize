# CyDSize 0.2.10

[Français](VERSION.fr.md) · **IN DEVELOPMENT**

## Current build

Windows x64 native application, C++/Python SDKs, CLI and local MCP integration.
No packaged release is published on GitHub yet; the repository contains the source and generated offline manual.

## Changes

- Faster directory metadata enumeration with reusable 64 KiB buffers, larger publication batches and fewer progress locks. Automatic desktop/CLI concurrency adapts to storage; manual counts and the compatible reader remain available.
- Task actions now confirm restore/cancel requests, explain paused queues and show readable per-item errors. Folder timestamp changes no longer block recycling; identity and file-change checks remain active.
- Fixed the MCP/SDK page closing after provider detection: capability flags retain their boolean types, and malformed provider data is isolated from the scan UI.
- Distinct folder/file icons, contrasting bar/map labels and share colors for every selected item.
- Remembered percentage basis: filtered contents (default), whole folder or entire scan, with an explicit denominator.
- Windows Properties in item context menus and on Alt+Enter.
- CyDSize integrates native provider discovery, streaming chat and shared automation through CyMCPSDK.
- CyMCPSDK 0.7.1 (`34d4bca`) adds four local MCP access profiles. Free is the default when preferences have no saved profile. It accepts address-only connections and runs exposed operations without confirmation. Existing profile choices are kept.
- The chat and connected MCP or CLI clients can control the active scan, navigation, settings and Recycle Bin. The integrated chat and controlled MCP profiles use CyDSize confirmation prompts.
- Fixed an intermittent error when the CLI read a job's status during cancellation.
- Tree/folder views with double-click navigation, previous-folder history and folder-relative percentages.
- Searchable file types with checkboxes, combined extension filters, explorer navigation and filter reset.
- Per-user CyDSize get context-menu entry for Windows folders and drives, with install/remove controls.
- Application and SDK licensing changed to GNU GPLv3 (GPL-3.0-only); dependency notices are retained.
- White Cy monogram over the blue/green blocks in the interface, Windows application icon and documentation.
- English first-launch default and complete French application strings, including task errors, themes and the window title.
- A large compact file list, fixed scan/stop control, hideable map/details and a one-line bottom summary.
- Background metadata scans with progress/cancellation and a default ceiling of 80 million retained entries. Existing 8 million default preferences migrate automatically.
- Multiple selection and a delayed, cancellable Windows Recycle Bin queue with persistent history and background restoration.
- Unicode scan recovery: malformed names are reported and skipped while the remaining scan continues.
- CSV/JSON reports, largest-file/type views and bilingual offline help through CyDoc.

## Documented limitations

- Windows x64 is the only implemented platform. Administrator rights do not bypass every Windows access rule.
- Sizes are logical bytes. Hard links are counted per entry; reparse points and cloud placeholders are skipped. The engine enumerates directories rather than an NTFS MFT index.
- Unrepresentable UTF-16 filenames are excluded from selectable results and totals and reported as issues. Access errors and reached limits produce explicit partial results.
- Results are a live scan snapshot; press F5 after file operations to refresh sizes.
- Recoverable recycling supports local fixed drives. History covers items handled by this installation. Restoration requires the data to remain in the Windows Recycle Bin and never overwrites an existing destination.
- Windows system dialogs and native diagnostics follow the operating system language; CLI/API identifiers remain English.
- Ask AI requires an installed/authenticated agent client or configured API/local service, plus the bundled Python runtime. Availability and model rights depend on the selected provider; the app never retries a failed question through another provider.
- Live end-to-end generation was checked with Codex; other provider adapters are included but their paid/model-specific generation paths were not all exercised.

## Issues

No bug-by-bug ticket list has been published for this development build. Report reproducible problems through the [issue tracker](https://github.com/MrMybal/CyDSize/issues). The [manual](Documentation/Documentation.html#/en/overview) describes counting rules, recovery and API behavior.
