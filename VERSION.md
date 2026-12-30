# CyDSize 0.2.13

[Français](VERSION.fr.md) · **IN DEVELOPMENT**

## Current build

Windows x64 native application, C++/Python SDKs, CLI and local MCP integration.
[Release 0.2.13](https://github.com/MrMybal/CyDSize/releases/tag/v0.2.13) provides a Windows x64 offline setup and complete managed portable. Release assets and update metadata are available from the public distribution repository.

## Changes in 0.2.13

- Scan multiple disks in separate windows. Each window has its own queue and shares the task history.
- Review failed tasks after restarting, filter by cause and retry from the list or context menu. Windows errors show the affected path when available.
- Retry recycling with a recoverable fallback on the same drive, or confirm permanent deletion directly from the selection. Permanent deletion supports long paths and read-only files.
- Recover Modify access for the current Windows account after reviewing the affected paths. The owner is preserved and failed tasks stay paused until you retry them.

## Earlier changes

- CyMCPSDK 0.8.0, embedded Code Mode enabled by default, API categories and native paginated result grep.
- Built-in on-demand documentation index with an explicitly readable embedded AI guide and a manual link resolved for each application copy.
- Configurable opt-outs, optional shared CyInsight traces, preserved policies/schemas/cancellation and locally built release artifacts.

- First published setup and autonomous portable with CyInstaller 0.1.0, explicit GitHub verification (HTTPS/SHA-256, no publisher signature), per-copy engines, preserved data, startup confirmation and rollback.
- Earlier local signed installations require a separate fresh-copy migration; their trust policy cannot downgrade through an ordinary update.
- CyUI 1.3.0 and CyDoc 0.2.0; complete English/French learning paths, troubleshooting, diagrams and update guidance.

- Faster directory metadata enumeration with reusable 64 KiB buffers, larger publication batches and fewer progress locks. Automatic desktop/CLI concurrency adapts to storage; manual counts and the compatible reader remain available.
- Task actions now confirm restore/cancel requests, explain paused queues and show readable per-item errors. Folder timestamp changes no longer block recycling; identity and file-change checks remain active.
- Fixed the MCP/SDK page closing after provider detection: capability flags retain their boolean types, and malformed provider data is isolated from the scan UI.
- Distinct folder/file icons, contrasting bar/map labels and share colors for every selected item.
- Remembered percentage basis: filtered contents (default), whole folder or entire scan, with an explicit denominator.
- Windows Properties in item context menus and on Alt+Enter.
- CyDSize integrates native provider discovery, streaming chat and shared automation through CyMCPSDK.
- CyMCPSDK 0.8.0 (`721df76`) announces the open window for local discovery. Compatible CyMCPHub builds can also identify token-protected instances.
- Local controlled is the default MCP profile when preferences have no saved choice. It accepts address-only connections and uses CyDSize permissions and confirmation prompts. Existing profile choices are kept.
- CyInstaller provides an offline Windows x64 setup and manages GitHub-verified updates for installed and portable copies while preserving the application data directory.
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
- Recycling is available on local fixed drives. The CyDSize bin keeps data on the original drive until restored or permanently deleted. Restoration requires the recycled data and never overwrites an existing destination.
- Windows system dialogs and native diagnostics follow the operating system language; CLI/API identifiers remain English.
- Ask AI requires an installed/authenticated agent client or configured API/local service. Availability and model rights depend on the selected provider; the app never retries a failed question through another provider.
- Live end-to-end generation was checked with Codex; other provider adapters are included but their paid/model-specific generation paths were not all exercised.

## Issues

No bug-by-bug ticket list has been published for this development build. Report reproducible problems through the [issue tracker](https://github.com/MrMybal/CyDSize/issues). The [manual](Documentation/Documentation.html#/en/overview) describes counting rules, recovery and API behavior.
