<table width="100%">
  <tr>
    <td width="300" align="left" valign="top">
      <a href="Documentation/Documentation.html#/en/overview">Offline manual (HTML)</a><br>
      <a href="https://github.com/MrMybal/CyDSize">Private repository</a><br>
      <a href="VERSION.md">Version notes</a><br><br>
      <sub>README</sub><br>
      <a href="README.md">English</a> · <a href="README.fr.md">Français</a>
    </td>
    <td width="400" align="center" valign="middle">
      <img src="assets/branding/cydsize.png" alt="CyDSize" width="128">
    </td>
    <td width="300" align="right" valign="top">
      <p><sub>Application license</sub><br><a href="LICENSE"><strong>GPLv3</strong></a></p>
      <p><sub>Version</sub><br><a href="VERSION.md"><strong>0.2.10</strong></a><br><strong>IN DEVELOPMENT</strong></p>
      <p><sub>Windows x64 · C++17</sub></p>
    </td>
  </tr>
</table>

<h1 align="center">CyDSize</h1>

A native Windows disk space analyzer for finding the files and folders taking up space. Browse results while a scan runs, then queue unwanted items for the Windows Recycle Bin and restore them from history when needed.

> **IN DEVELOPMENT · 0.2.10**
>
> Development build for testing and feedback. Read the [version notes and documented limitations](VERSION.md) before using it.

[![CyDSize in English, showing a large sortable file list and a compact scan summary](assets/screenshots/explorer-en.png)](assets/screenshots/explorer-en.png)

## About CyDSize

Choose a drive or folder in the top bar and start a background metadata scan. The file list fills the workspace, with sizes, counts and task markers. Search names, sort by logical size, or open the largest-files and file-types views. The space map and selection details are hidden initially; their tabs show or hide each panel.

Switch between **Tree** and **Folder view** above the list. Double-click a folder to enter it, then use **Back**, Parent or Home to navigate. **Percentage base** selects filtered contents (default), the whole folder or the entire scan and displays the denominator. In **File types**, search extensions and check several types; double-click a type or choose **Show files** to filter the explorer. **Reset filters** restores all file types and clears the name search.

The sidebar and item context menus open **Ask AI** inside CyDSize. With a model that supports tool calls, the assistant can start scans, inspect metadata, change filters and options, and manage the Recycle Bin queue. You confirm recycling, restoration and exports in CyDSize. See the [assistant guide](Documentation/Documentation.html#/en/automation/assistant).

For an external assistant or the CLI, use **MCP / SDK → Start desktop MCP**. With the default **Free** profile, any process on the computer can call the exposed operations at the displayed loopback address, with no token or confirmation prompt. **Local controlled**, **Token only**, and **Protected** let you choose which checks apply. For independent scans and saved reports, use `cydsize-cli.exe mcp` or copy the stdio configuration from **MCP / SDK**. See [Control the open window](Documentation/Documentation.html#/en/automation/desktop).

Under **Options → Windows Explorer**, add or remove **CyDSize get** from folder and drive context menus. It launches an elevated scan of the selected location. Windows 11 exposes it through **Show more options**. Re-add it after moving the portable folder.

Select several items with Ctrl/Shift, then use **Actions**, the context menu or Delete to queue recycling. Each task waits ten seconds before processing. Pending items stay marked; right-click to cancel. **Tasks & Recycle Bin** holds the queue and persistent restoration history. Keep the `data/` directory when upgrading. Restoring requires the item to remain in the Windows Recycle Bin and preserves existing destination files.

The interface uses CyUI. English is the first-launch default; French is available in **Options → Language** and through `--lang fr`. The selected language is remembered. Windows system dialogs and native diagnostics follow the operating system's language. The bilingual CyDoc manual opens with F1 and works offline.

## Features

- Background scanning with live results, cancellation and explicit partial results.
- Default capacity of **80 million file/folder entries**, with migration of the old 8 million default.
- Searchable, sortable file tree, largest 200 files, extension statistics and optional space map.
- Tree/folder views, previous-folder history and selectable percentage bases with matching-file totals.
- Searchable file types with multiple extension filters and Windows Explorer context-menu integration.
- Multiple selection, delayed recycling, cancellation, pause/resume and recoverable history.
- UTF-8 reports, 64-bit logical sizes, CSV/JSON export and Explorer navigation.
- English/French interface, five themes and saved preferences.
- Native CLI, C++ static SDK, Python SDK and CyMCPSDK MCP stdio and loopback server.
- Native chat with item context, streamed answers, tool calls and cancellation.

<details>
<summary>Folder navigation and file-type filters</summary>

[![Folder view with shares relative to the opened folder](assets/screenshots/folder-en.png)](assets/screenshots/folder-en.png)

[![Searchable extensions and multiple type selection](assets/screenshots/types-en.png)](assets/screenshots/types-en.png)

[![Explorer filtered to PNG and text files](assets/screenshots/filtered-en.png)](assets/screenshots/filtered-en.png)

</details>

---

## Installation

The implemented application targets **Windows x64** and requires **administrator rights**. Windows requests elevation at startup; declining it prevents the graphical application from starting. The CLI/MCP inherit their host process's permissions.

No packaged download has been published in this repository yet. Build from source using the steps below. If you already have a portable build, keep its complete folder together and open `CyDSize.exe`; `Launch-French.cmd` explicitly selects French. The GUI, CLI and MCP run natively. The portable retains the standard Python runtime for existing scripts.

For help, open [Documentation/Documentation.html](Documentation/Documentation.html#/en/overview) from the local checkout/build, together with its `DocData/` folder, or press F1 in the application. GitHub's source viewer does not execute the HTML manual.

## Source, build and required libraries

<details>
<summary>Build the application and optional automation runtime</summary>

Requirements: Windows x64, Git, Visual Studio 2022 C++ tools with CMake support, and Python 3.11+. Node.js 22+ is needed only to regenerate the manual. Access to the private source repository is required.

```powershell
git clone https://github.com/MrMybal/CyDSize.git
cd CyDSize
python tools/bootstrap.py
python tools/build.py
.\build\native\bin\Release\CyDSize.exe
```

`bootstrap.py` fetches the exact revisions in `dependencies.lock.json`. CyMCPSDK 0.7.1 is pinned to `34d4bca`. To use a separate checkout at that revision, set the `CYDSIZE_MCP_SOURCE_DIR` CMake cache variable to its source directory. The native build uses CyUI/Dear ImGui, nlohmann/json, Direct3D 11 and Windows Shell APIs. The generated manual is included and staged beside the executable. Regenerate it with the following command.

```powershell
.\tools\build-docs.ps1
```

The [automation manual](Documentation/Documentation.html#/en/automation) covers the CLI, Python SDK and MCP. The [C++ SDK manual](Documentation/Documentation.html#/en/cpp-sdk) covers linking and scanner and queue APIs.

After building, use `python tools/package.py` to assemble the portable application in `dist/CyDSize`, then `python tools/archive.py` to produce the Windows x64 ZIP and its SHA-256 checksum. The packaging script specifies the embedded Python archive and checksum it requires.

</details>

---

## License

CyDSize is licensed under the [GNU General Public License version 3](LICENSE) (`GPL-3.0-only`). Third-party components retain their own terms.

### Third-party libraries

| Library · source | License · terms | Use / scope |
| --- | --- | --- |
| [CyUI](https://github.com/MrMybal/CyUI) | [MIT](licenses/CyUI-MIT.txt) | Native graphical interface; only the core module is built. |
| [Dear ImGui](https://github.com/ocornut/imgui) | [MIT](licenses/ImGui-MIT.txt) | Immediate-mode UI and Win32/Direct3D backends, through pinned CyUI. |
| [CyDoc](https://github.com/MrMybal/CyDoc) | [MIT](licenses/CyDoc-MIT.txt) | Manual generation and bundled offline reader. Node tools are build-time dependencies. |
| [CyMCPSDK](https://github.com/MrMybal/CyMCPSDK) | MIT | Native chat, shared registry and MCP transports. |
| [nlohmann/json](https://github.com/nlohmann/json) | [MIT](licenses/nlohmann-json-MIT.txt) | Native JSON reports, preferences and history. |
| [JetBrains Mono](https://github.com/JetBrains/JetBrainsMono) | [SIL OFL 1.1](licenses/JetBrainsMono-OFL.txt) | Monospace font embedded in the native interface through CyUI. |
| [CPython](https://www.python.org/) | [PSF and component notices](https://docs.python.org/3.11/license.html) | Private portable runtime for the Python SDK and compatibility launcher. |

This table is an index. Preserve the [full third-party notices](licenses/THIRD_PARTY.md), reader notices in `Documentation/DocData/` and Python dependency license metadata included with portable builds. Exact source revisions are recorded in [dependencies.lock.json](dependencies.lock.json).

## References and links

- [English manual](Documentation/Documentation.html#/en/overview) · [Manuel français](Documentation/Documentation.html#/fr/overview).
- [Private source repository](https://github.com/MrMybal/CyDSize) · [Issue tracker](https://github.com/MrMybal/CyDSize/issues).
- [Version notes](VERSION.md) · [CyUI](https://github.com/MrMybal/CyUI) · [CyDoc](https://github.com/MrMybal/CyDoc) · [CyMCPSDK](https://github.com/MrMybal/CyMCPSDK).
