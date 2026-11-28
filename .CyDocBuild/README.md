# Maintaining the CyDSize manual

This is documentation tooling guidance, outside the human manual. Application instructions and the requested scope take precedence. CyDoc is pinned to **0.2.0**, commit `9837f815cdaa67e3206f68e15d04f4700f040dbf`, in `../dependencies.lock.json`. Its guides are in `../external/CyDoc/ai/`: read `README.md`, `UPDATE.md`, `INTEGRATION.md` and `AUTHORING.md` before updating the integration.

## Inputs and output

- Edit `manual/en/` first, then fully translate `manual/fr/`. Keep page IDs, explicit anchors, media/node/port IDs and navigation targets identical across languages. Increment `revision` and the reviewed French `sourceRevision` together when meaning changes.
- `cydoc.config.json` owns the application version, local logo, locales, modules and output path. Enable only the required image and graph readers. Static diagrams need no extra module.
- Keep real screenshots and other assets in `assets/`, with logical `assets/...` references in Markdown. Screenshots come from the application's `assets/screenshots/` and have complete English/French variants.
- `../Documentation/` is generated. Do not edit its manifests, bundles or `DocAI.md` by hand. The assistant sidecar stays outside the reader's content and search. Keep build instructions and working records outside `manual/`.
- `reader.html` supplies only application metadata, its existing logo as favicon and a bilingual JavaScript requirement. It retains the stock reader's scripts, styles and mount point. CyDoc's default template references a demo favicon absent from consumer assets; `export.mjs` installs this application-owned entry after compilation and includes the CyDoc MIT notice.

## Generate and check

Requirements: Node.js 22+, npm and the pinned CyDoc source checkout. From the project root:

```powershell
python tools/bootstrap.py
.\tools\build-docs.ps1
```

`bootstrap.py` prepares missing dependencies but refuses to replace a different existing revision. For an existing **clean** CyDoc checkout at the old revision, fetch the pinned commit from its configured remote and check it out detached before running the build. Preserve any local changes first; do not reset them.

The wrapper calls `.CyDocBuild/build.ps1`. It checks the pinned revision, builds CyDoc, then calls `export.mjs` to run the CLI `check` (which also writes the export), install the entry template/notice and run `verify.mjs`. The verifier checks complete translations, old routes and anchors in `contracts/legacy-routes.json`, hierarchy, guide/API classification, section search, local assets and README/application help destinations. Keep that compatibility contract when reorganizing pages.

For an already built toolchain:

```powershell
node .CyDocBuild/export.mjs
```

The human learning path runs overview → quickstart → scanning → sizes → recycle-bin → troubleshooting. The separate integration path runs automation → cpp-sdk. `parent` determines the tree/breadcrumb, independently of `previous`/`next`. Existing page IDs and explicit anchors remain public addresses.

## Distribution and reader checks

Ship the complete `Documentation/` directory, including `Documentation.html`, `DocAI.md` and `DocData/`. CMake and `tools/package.py` already copy this directory recursively. Never ship this authoring workspace with the manual. When removing assets later, generate into a fresh staging directory before assembling a clean distribution; CyDoc does not remove old copied asset files automatically.

Open the real export using `file://`, exercise both languages, explicit anchors, search, breadcrumbs and the two reading paths. Check the image, both static diagrams and the integration graph, including text alternatives, enlargement, Escape and a narrow layout. A headless browser can verify the export without taking control of the desktop. Record results in the conversation or private working records, never in the human manual. Source-level help checks do not establish that Windows F1 and the default browser were exercised.

`node .CyDocBuild/browser-check.mjs` runs these browser checks in headless Chrome with a separate profile under `artifacts/cydoc-reader/` and HTTP(S) blocked. It captures local desktop/narrow previews there. Set `CYDOC_CHROME` if Chrome is installed elsewhere; no npm browser-testing package is needed.
