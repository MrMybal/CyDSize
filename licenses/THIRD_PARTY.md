# Third-party components

| Component | Version | License | Source |
| --- | --- | --- | --- |
| CyUI | 1.3.0 | MIT | https://github.com/MrMybal/CyUI |
| Dear ImGui | bundled with pinned CyUI | MIT | https://github.com/ocornut/imgui |
| CyDoc | 0.2.0 | MIT | https://github.com/MrMybal/CyDoc |
| CyMCPSDK | 0.7.5 | MIT | https://github.com/MrMybal/CyMCPSDK |
| CyInstaller | 0.1.0 (release commit 410d520) | MIT and bundled component notices | https://github.com/MrMybal/CyInstaller |
| nlohmann/json | 3.11.3 and 3.12.0 | MIT | https://github.com/nlohmann/json |
| cpp-httplib and PicoSHA2 | bundled with the pinned SDK | MIT | SDK third-party notices |
| libcurl | 8.23.0 in the Windows portable build | curl license | [curl](https://curl.se/) and the packaged `curl.txt` |
| MD4C, Lexilla, Scintilla and stb | bundled with pinned CyUI | permissive, see bundled notices | CyUI third-party sources |
| JetBrains Mono | 2.304 | SIL OFL 1.1 | https://github.com/JetBrains/JetBrainsMono |
| Python | 3.11.9 embedded | PSF | https://www.python.org/ |

Full notices for the native components accompany this file. The generated
CyDoc reader retains its dependency notices in Documentation/DocData. The
embedded Python standard library supports the existing Python launcher and SDK.
CyUI loads Windows
interface fonts from the operating system; these fonts are not redistributed.

Exact source revisions are recorded in dependencies.lock.json in the source project.
