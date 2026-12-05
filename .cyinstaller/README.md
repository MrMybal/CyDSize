# CyDSize distribution and update integration

The permanent application ID is `mrmybal.cydsize`. Keep it and the existing `data/` layout. Installed configuration is `data/preferences.json`; portable configuration/data both belong to `data/`, with cache/log subdirectories. Runtime update calls must use the engine in the current copy's `_cyinstall/`, never a global installation found by ID.

The manifest explicitly sets `signing.mode` to `github`. This uses the configured GitHub repository, HTTPS and SHA-256. It does not create a cryptographic publisher signature. Do not generate a key, pass `--key`, or add an Actions signing workflow. `engine.lock.json` pins the verified Windows x64 engine archive already distributed with the previous application release and its source provenance.

## Local release

Read current CyInstaller `main` instructions (`AGENTS.md` and the French integration guide) independently of the pinned engine source used for license notices. The packaging correction follows commit `d0d6ae28e4cbcf3139e97bcb7a42d1e33fa17e79`. Keep `app.name=CyDSize`, `install.default_dir={programs}/{app.name}`, `install.allow_custom_dir=true`, user scope and the existing parent directory. Shortcut and uninstall labels use the real product name; technical `_cyinstall/` names remain unchanged.

Read current CyInstaller `main` instructions (`AGENTS.md` and the French integration guide) independently of the pinned engine source used for license notices. The packaging correction follows commit `d0d6ae28e4cbcf3139e97bcb7a42d1e33fa17e79`. Keep `app.name=CyDSize`, `install.default_dir={programs}/{app.name}`, `install.allow_custom_dir=true`, user scope and the existing parent directory. Shortcut and uninstall labels use the real product name; technical `_cyinstall/` names remain unchanged.

1. Read the matching CyInstaller integration/migration guide at `Documentation/DocData/guides/CYINSTALLER-INTEGRATION.fr.md` in its source checkout. Verify that its HEAD matches `engine.lock.json`.
2. Download the pinned `cyinstall-win-x64.zip` and `SHA256SUMS.txt` from the official release. Verify both the GitHub asset digest and the archive's checksum before extraction/execution. Keep the archive beside the extracted engines; the packaging script checks it again and compares both EXEs with its contents.
3. Increment the application version in CMake, the program/report strings, Windows VERSIONINFO/manifest, Python SDK, README/version notes and CyDoc configuration. Add a dated changelog section. Preserve existing documentation IDs/anchors and review both languages.
4. Run `python tools/bootstrap.py`, `python tools/build.py`, `tools/build-docs.ps1`, localization and relevant desktop/SDK checks. A shared dependency at another revision is kept intact; bootstrap/build use an isolated pinned copy.
5. Run `python tools/package.py`, then `python tools/release-installer.py --cyinstall <verified-engine> --cyinstaller-source <matching-source>`. Its GitHub mode strips signing-key environment variables and accepts no key argument. Use `--previous` only for an earlier compatible GitHub-mode `update.json`.
6. Run `tools/verify-installer.ps1 -CyInstall <verified-engine> -Release dist/installer/v<VERSION>`. Keep test fixtures, scanner reports and credentials outside payloads.

Publish all generated files in `dist/installer/v<VERSION>`: offline setup, complete `*-portable.zip`, installed and portable update payloads, engine archive, `cyinstaller.json`, `update.json` and `SHA256SUMS.txt`. The unmanaged `tools/archive.py` archive is a compatibility packaging tool; the generated CyInstaller portable is the user-facing portable distribution.

For a packaging-only correction, reuse the validated `dist/CyDSize` application binaries and keep the application version. Regenerate the bilingual manual and copy the complete `Documentation/` export into that staging directory, then call `release-installer.py --out <new-empty-directory>` with the verified engine and an isolated source checkout at `engine.lock.json`'s commit. Do not bootstrap, compile or run package.py just to repackage. Compare hashes of reused binaries and user data before and after. Run `tools/verify-installer-destinations.py --cyinstall <verified-engine> --release <corrected-directory>` for default/custom paths, startup, updates and data-preserving uninstall. Scan before coherently replacing the existing release assets; keep its version and tag.

Changing defaults does not relocate existing installations. Never rename installed folders or rewrite receipts/registry paths. Use registered uninstall with an external data backup and reinstall into an empty chosen folder. If retained data occupies that folder, preserve it outside the program target first. Do not add a suffix to bypass occupied-folder validation. Portable folder moves use the complete portable layout.

For a packaging-only correction, reuse the validated `dist/CyDSize` application binaries and keep the application version. Regenerate the bilingual manual and copy the complete `Documentation/` export into that staging directory, then call `release-installer.py --out <new-empty-directory>` with the verified engine and an isolated source checkout at `engine.lock.json`'s commit. Do not bootstrap, compile or run package.py just to repackage. Compare hashes of reused binaries and user data before and after. Run `tools/verify-installer-destinations.py --cyinstall <verified-engine> --release <corrected-directory>` for default/custom paths, startup, updates and data-preserving uninstall. Scan before coherently replacing the existing release assets; keep its version and tag.

Changing defaults does not relocate existing installations. Never rename installed folders or rewrite receipts/registry paths. Use registered uninstall with an external data backup and reinstall into an empty chosen folder. If retained data occupies that folder, preserve it outside the program target first. Do not add a suffix to bypass occupied-folder validation. Portable folder moves use the complete portable layout.

The runtime has no GitHub authentication. `MrMybal/CyDSize` is public and its release assets support anonymous downloads. Preserve repository visibility and never embed a GitHub token. If assets become private, online updates cannot fetch them. Inspect workflow triggers/state before commits/tags/publication and use `[skip ci]`; build and scan locally.

## Trust migration

There was no published 0.2.10 release. Local 0.2.10 setup builds nevertheless used Ed25519 and may have established that policy in local installations. Keep their public metadata/signatures and trusted setup available where needed. A signed/root installation must refuse an ordinary update to GitHub mode; do not alter its receipt or silently weaken its policy.

Use a fresh managed portable in a separate empty folder and copy the backed-up `data/`, leaving the old installation intact. For a new installed copy, the user must first back up the data and uninstall the old registered installation while retaining it, then perform a fresh setup and restore the backup. Do not copy an old `_cyinstall/` into the new copy.

## Application lifecycle

`AppUpdates` runs `startup`, waits for presented UI and loaded preferences/history, then runs `confirm` when required. Automatic checks use `check --auto`; manual requests open `cyinstall-ui update ui --wait-pid PID --relaunch`. The Options button and desktop `check_updates` action share `request_update()`. Controlled automation requires local confirmation. The normal WM_CLOSE path saves preferences and drains/preserves queue history. `--cy-updated-from` is accepted on relaunch. Code 103 hands startup recovery to the installed/local engine.
