# Third-party components

| Component | Version | License | Source |
| --- | --- | --- | --- |
| CyUI | 1.2.0 | MIT | https://github.com/MrMybal/CyUI |
| Dear ImGui | bundled with pinned CyUI | MIT | https://github.com/ocornut/imgui |
| CyDoc | 0.1.0 | MIT | https://github.com/MrMybal/CyDoc |
| CyToolsCore | 0.10.1 | MIT | https://github.com/MrMybal/CyToolsCore |
| nlohmann/json | 3.11.3 | MIT | https://github.com/nlohmann/json |
| JetBrains Mono | 2.304 | SIL OFL 1.1 | https://github.com/JetBrains/JetBrainsMono |
| Python | 3.11.9 embedded | PSF | https://www.python.org/ |
| MCP Python SDK | 1.30.0 | MIT | https://github.com/modelcontextprotocol/python-sdk |

Full notices for the native components accompany this file. The generated
CyDoc reader retains its dependency notices in Documentation/DocData. Python
dependency license files and version metadata are retained in the private
runtime's Lib/site-packages/*.dist-info directories. CyUI loads Windows
interface fonts from the operating system; these fonts are not redistributed.

Exact source revisions are recorded in dependencies.lock.json in the source project.

The AI assistant includes a pinned subset of CyTools AIChat (GPL-3.0-only, Cyberalien): provider contracts, CLI/HTTP adapters and its vendored cyai_connectors. Full license: CyTools-AIChat-GPL-3.0.txt. Source revision and exact copied-file hashes: app/assistant_vendor/SOURCE.json. The connector library is distributed under the enclosing AIChat project license; no separate MIT license is asserted. CLI programs, model weights and the complete AIChat application are not redistributed.

HTTPX 0.28.1 (BSD-3-Clause, Encode OSS Ltd) is used by the optional AI HTTP providers. Full text: HTTPX-BSD-3-Clause.txt; source: https://github.com/encode/httpx. Its dependencies retain their full license metadata in the bundled Python runtime.
