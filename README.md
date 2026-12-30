CyMCPSDK 0.8.0: on-demand API categories, native paginated result grep, optional embedded Code Mode and documentation index. See the [configuration and examples](sdk/examples/CyMCPSDK-0.8.md).

<table width="100%">
  <tr>
    <td width="300" align="left" valign="top">
      <a href="Documentation/Documentation.html#/en/overview">Offline manual (HTML)</a><br>
      <a href="https://github.com/MrMybal/CyDSize">Source repository</a><br>
      <a href="VERSION.md">Version notes</a><br><br>
      <sub>README</sub><br>
      <a href="README.md">English</a> · <a href="README.fr.md">Français</a>
    </td>
    <td width="400" align="center" valign="middle">
      <img src="assets/branding/cydsize.png" alt="CyDSize" width="128">
    </td>
    <td width="300" align="right" valign="top">
      <p><sub>Application license</sub><br><a href="LICENSE"><strong>GPLv3</strong></a></p>
      <p><sub>Version</sub><br><a href="VERSION.md"><strong>0.2.13</strong></a><br><strong>IN DEVELOPMENT</strong></p>
      <p><sub>Windows x64 · C++17</sub></p>
      <p><a href="https://github.com/MrMybal/CyDSize/releases/download/v0.2.13/CyDSize-0.2.13-win-x64-setup.exe">Offline setup</a><br><a href="https://github.com/MrMybal/CyDSize/releases/download/v0.2.13/CyDSize-0.2.13-win-x64-portable.zip">Complete portable</a></p>
    </td>
  </tr>
</table>

<h1 align="center">CyDSize</h1>

A native Windows disk space analyzer for finding the files and folders taking up space. Browse results while a scan runs, then queue unwanted items for the Windows Recycle Bin and restore them from history when needed.

> **IN DEVELOPMENT · 0.2.13**
>
> Development build for testing and feedback. Read the [version notes and documented limitations](VERSION.md) before using it.

[![CyDSize in English, showing a large sortable file list and a compact scan summary](assets/screenshots/explorer-en.png)](assets/screenshots/explorer-en.png)

## Start here

Open `CyDSize.exe`, accept the Windows elevation prompt, then press **Ctrl+O** to scan a folder. Browse the live results and open **Largest files** to find the biggest entries. The [first-scan tutorial](Documentation/Documentation.html#/en/quickstart) walks through filtering and saving a report, with expected results at each step.

- [Understand sizes and percentages](Documentation/Documentation.html#/en/sizes/map).
- [Recycle, cancel and restore](Documentation/Documentation.html#/en/recycle-bin).
- [Solve startup, scan or connection problems](Documentation/Documentation.html#/en/troubleshooting).
- [Choose an assistant, CLI, MCP or SDK integration](Documentation/Documentation.html#/en/automation/choose).

## About CyDSize

Choose a drive or folder in the top bar and start a background metadata scan. The file list fills the workspace, with sizes, counts and task markers. Search names, sort by logical size, or open the largest-files and file-types views. The space map and selection details are hidden initially; their tabs show or hide each panel.

Switch between **Tree** and **Folder view** above the list. Double-click a folder to enter it, then use **Back**, Parent or Home to navigate. **Percentage base** selects filtered contents (default), the whole folder or the entire scan and displays the denominator. In **File types**, search extensions and check several types; double-click a type or choose **Show files** to filter the explorer. **Reset filters** restores all file types and clears the name search.

The sidebar and item context menus open **Ask AI** inside CyDSize. With a model that supports tool calls, the assistant can start scans, inspect metadata, change filters and options, and manage the Recycle Bin queue. You confirm recycling, restoration and exports in CyDSize. See the [assistant guide](Documentation/Documentation.html#/en/automation/assistant).

For an external assistant or the CLI, use **MCP / SDK → Start desktop MCP**. The default **Local controlled** profile accepts connections at the displayed loopback address and applies CyDSize permissions and confirmation prompts. **Free**, **Token only**, and **Protected** are also available. For independent scans and saved reports, use `cydsize-cli.exe mcp` or copy the stdio configuration from **MCP / SDK**. See [Control the open window](Documentation/Documentation.html#/en/automation/desktop).

CyMCPHub can discover the running MCP service. Hub builds that support `/.well-known/cymcp` can also identify it in profiles that require a token.

Under **Options → Windows Explorer**, add or remove **CyDSize get** from folder and drive context menus. It launches an elevated scan of the selected location. Windows 11 exposes it through **Show more options**. Re-add it after moving the portable folder.

Use separate windows to scan several disks. Select items with Ctrl/Shift, then use **Actions**, the context menu or Delete to queue recycling with a ten-second cancellation period. **Tasks & Recycle Bin** keeps failures visible and lets you filter by cause. **Recover my access** lets you review permission changes before applying them.

**Force recycling** tries the Windows Recycle Bin again and can use the CyDSize bin on the same disk. This keeps the data recoverable and still uses disk space. **Force deletion** requires confirmation and is irreversible. Keep the `data/` folder when upgrading.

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

Download the [Windows x64 offline setup](https://github.com/MrMybal/CyDSize/releases/download/v0.2.13/CyDSize-0.2.13-win-x64-setup.exe) or [complete autonomous portable](https://github.com/MrMybal/CyDSize/releases/download/v0.2.13/CyDSize-0.2.13-win-x64-portable.zip). The setup installs for the current user, proposes `%LOCALAPPDATA%\Programs\CyDSize`, lets you choose another writable folder, and adds a **CyDSize** Start menu shortcut. Version 0.2.13 preserves existing installation paths. Follow the documented uninstall and reinstall procedure to relocate an installed copy. Extract the complete portable into its own folder; keep `_cyinstall/` and `CyInstallerUpdate.exe` with it. Both editions use **Options → Updates → Check for updates**, their own CyInstaller engine, normal shutdown and relaunch.

Open `CyDSize.exe` or `Launch-French.cmd`. Preferences, recycling history and assistant data remain in `data/`; managed updates and rollback preserve it. Close CyDSize before moving the entire portable folder. To migrate an older unmanaged portable, extract the new complete archive separately and transfer only `data/`. Both editions retain Python for existing scripts. See [installation, updates and migration](Documentation/Documentation.html#/en/updates).

This release explicitly uses **GitHub verification mode**: the configured repository, HTTPS and SHA-256, without a cryptographic publisher signature or signing key. The public distribution repository provides downloads and update metadata without GitHub authentication. No GitHub token is embedded. Earlier local Ed25519 installations cannot downgrade through an ordinary update; use the [documented migration](Documentation/Documentation.html#/en/updates/migration).

For help, open [Documentation/Documentation.html](Documentation/Documentation.html#/en/overview) from the local checkout/build, together with its complete `DocData/` folder, or press F1 in the application. The CyDoc 0.2.0 reader provides a topic tree, section search (**Ctrl+K**), a guided reading path and English/French switching on the same topic. Screenshots, diagrams and the integration graph open within the reader and work offline. GitHub's source viewer does not execute the HTML manual.

## Source, build and required libraries

<details>
<summary>Build the application and optional automation runtime</summary>

Build requirements include Windows x64, Git, Visual Studio 2022 C++ tools with CMake support, Python 3.11+, and libcurl development files with TLS support. For the portable build, use static x64 libcurl with Schannel and `CURL_STATIC_CRT=ON`. Set `CURL_ROOT` to its installation directory if CMake cannot find it. Node.js 22+ is needed only to regenerate the manual. Source code is available in the linked repository.

```powershell
git clone https://github.com/MrMybal/CyDSize.git
cd CyDSize
python tools/bootstrap.py
python tools/build.py
.\build\native\bin\Release\CyDSize.exe
```

`bootstrap.py` fetches the exact revisions in `dependencies.lock.json`. CyUI 1.3.0 is pinned to `1e9ed1f` and built from `external/CyUI-Chat` with its bundled Dear ImGui sources. If your CMake cache points to an older CyUI checkout, reconfigure with `-DCYDSIZE_CYUI_SOURCE_DIR=external/CyUI-Chat` from the repository root. CyMCPSDK 0.8.0 is pinned to `721df76`. To use a separate checkout at that revision, set the `CYDSIZE_MCP_SOURCE_DIR` CMake cache variable to its source directory. The native build also uses nlohmann/json, Direct3D 11 and Windows Shell APIs. The generated manual is included and staged beside the executable. Regenerate it with the following command.

```powershell
.\tools\build-docs.ps1
```

The documentation toolchain is pinned to **CyDoc 0.2.0**, commit `9837f81`. The command rebuilds the reader, checks the manual and verifies translations, existing routes and local resources. Authoring inputs and maintenance instructions are in [.CyDocBuild/README.md](.CyDocBuild/README.md); only the complete `Documentation/` export is distributed with the application.

The [automation manual](Documentation/Documentation.html#/en/automation) covers the CLI, Python SDK and MCP. The [C++ SDK manual](Documentation/Documentation.html#/en/cpp-sdk) covers linking and scanner and queue APIs.

After building, use `python tools/package.py` to assemble the portable application in `dist/CyDSize`, then `python tools/archive.py` to produce the Windows x64 ZIP and its SHA-256 checksum. The packaging script specifies the embedded Python archive and checksum it requires.

To produce the offline setup, complete managed portable and update payloads, use the official **CyInstaller 0.1.0** Windows x64 release pinned in [.cyinstaller/engine.lock.json](.cyinstaller/engine.lock.json). Verify its GitHub digest and `SHA256SUMS.txt` before running it; keep the verified archive beside both extracted engine executables. Use the source checkout at the pinned commit for notices.

```powershell
python tools/release-installer.py --cyinstall build/release-tools/cyinstaller-0.1.0/cyinstall.exe --cyinstaller-source ../CyInstaller
```

Release files go to `dist/installer/v<VERSION>`. No key or signature workflow is used. For a subsequent compatible GitHub-mode release, pass its predecessor's `update.json` with `--previous`. Use `tools/verify-installer.ps1 -CyInstall <verified-engine> -Release <release-directory>` for isolated setup, portable/update, integrity and rollback checks. See [.cyinstaller/README.md](.cyinstaller/README.md) for the release and trust-migration contract.

</details>

---

## License

CyDSize is licensed under the [GNU General Public License version 3](LICENSE) (`GPL-3.0-only`). Third-party components retain their own terms.

### Third-party libraries

| Library · source | License · terms | Use / scope |
| --- | --- | --- |
| [CyUI](https://github.com/MrMybal/CyUI) | [MIT](licenses/CyUI-MIT.txt) | Native graphical interface and Markdown chat rendering. |
| [Dear ImGui](https://github.com/ocornut/imgui) | [MIT](licenses/ImGui-MIT.txt) | Immediate-mode UI and Win32/Direct3D backends, through pinned CyUI. |
| [CyDoc](https://github.com/MrMybal/CyDoc) | [MIT](licenses/CyDoc-MIT.txt) | Manual generation and bundled offline reader. Node tools are build-time dependencies. |
| [CyInstaller](https://github.com/MrMybal/CyInstaller) | [MIT](https://github.com/MrMybal/CyInstaller/blob/v0.1.0/LICENSE) | Offline setup, managed portable and local update/rollback engine; full notices accompany releases. |
| [CyMCPSDK](https://github.com/MrMybal/CyMCPSDK) | MIT | Native chat, shared registry and MCP transports. |
| [libcurl](https://curl.se/libcurl/) | curl license | Native HTTP(S) client. |
| [nlohmann/json](https://github.com/nlohmann/json) | [MIT](licenses/nlohmann-json-MIT.txt) | Native JSON reports, preferences and history. |
| [JetBrains Mono](https://github.com/JetBrains/JetBrainsMono) | [SIL OFL 1.1](licenses/JetBrainsMono-OFL.txt) | Monospace font embedded in the native interface through CyUI. |
| [CPython](https://www.python.org/) | [PSF and component notices](https://docs.python.org/3.11/license.html) | Private portable runtime for the Python SDK and compatibility launcher. |

This table is an index. Preserve the [full third-party notices](licenses/THIRD_PARTY.md), reader notices in `Documentation/DocData/` and Python dependency license metadata included with portable builds. Exact source revisions are recorded in [dependencies.lock.json](dependencies.lock.json).

## References and links

- [English manual](Documentation/Documentation.html#/en/overview) · [Manuel français](Documentation/Documentation.html#/fr/overview).
- [Source repository](https://github.com/MrMybal/CyDSize) · [Issue tracker](https://github.com/MrMybal/CyDSize/issues).
- [Version notes](VERSION.md) · [CyUI](https://github.com/MrMybal/CyUI) · [CyDoc](https://github.com/MrMybal/CyDoc) · [CyMCPSDK](https://github.com/MrMybal/CyMCPSDK).
