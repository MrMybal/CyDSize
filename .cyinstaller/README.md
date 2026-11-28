# CyDSize distribution and update integration

The permanent application ID is `mrmybal.cydsize`. Keep it and the existing `data/` layout. Installed configuration is `data/preferences.json`; portable configuration/data both belong to `data/`, with cache/log subdirectories. Runtime update calls must use the engine in the current copy's `_cyinstall/`, never a global installation found by ID.

The manifest explicitly sets `signing.mode` to `github`. This uses the configured GitHub repository, HTTPS and SHA-256. It does not create a cryptographic publisher signature. Do not generate a key, pass `--key`, or add an Actions signing workflow. `engine.lock.json` pins the official Windows x64 engine archive and matching source commit.

## Local release

1. Read the matching CyInstaller integration/migration guide at `Documentation/DocData/guides/CYINSTALLER-INTEGRATION.fr.md` in its source checkout. Verify that its HEAD matches `engine.lock.json`.
2. Download the pinned `cyinstall-win-x64.zip` and `SHA256SUMS.txt` from the official release. Verify both the GitHub asset digest and the archive's checksum before extraction/execution. Keep the archive beside the extracted engines; the packaging script checks it again and compares both EXEs with its contents.
3. Increment the application version in CMake, the program/report strings, Windows VERSIONINFO/manifest, Python SDK, README/version notes and CyDoc configuration. Add a dated changelog section. Preserve existing documentation IDs/anchors and review both languages.
4. Run `python tools/bootstrap.py`, `python tools/build.py`, `tools/build-docs.ps1`, localization and relevant desktop/SDK checks. A shared dependency at another revision is kept intact; bootstrap/build use an isolated pinned copy.
5. Run `python tools/package.py`, then `python tools/release-installer.py --cyinstall <verified-engine> --cyinstaller-source <matching-source>`. Its GitHub mode strips signing-key environment variables and accepts no key argument. Use `--previous` only for an earlier compatible GitHub-mode `update.json`.
6. Run `tools/verify-installer.ps1 -CyInstall <verified-engine> -Release dist/installer/v<VERSION>`. Keep test fixtures, scanner reports and credentials outside payloads.

Publish all generated files in `dist/installer/v<VERSION>`: offline setup, complete `*-portable.zip`, installed and portable update payloads, engine archive, `cyinstaller.json`, `update.json` and `SHA256SUMS.txt`. The unmanaged `tools/archive.py` archive is a compatibility packaging tool; the generated CyInstaller portable is the user-facing portable distribution.

The runtime has no GitHub authentication. While `MrMybal/CyDSize` is private, manually authorized downloads work but online update searches/downloads cannot work. Preserve repository visibility and never embed a GitHub token. Inspect workflow triggers/state before commits/tags/publication and use `[skip ci]`; build and scan locally.

## Trust migration

There was no published 0.2.10 release. Local 0.2.10 setup builds nevertheless used Ed25519 and may have established that policy in local installations. Keep their public metadata/signatures and trusted setup available where needed. A signed/root installation must refuse an ordinary update to GitHub mode; do not alter its receipt or silently weaken its policy.

Use a fresh managed portable in a separate empty folder and copy the backed-up `data/`, leaving the old installation intact. For a new installed copy, the user must first back up the data and uninstall the old registered installation while retaining it, then perform a fresh setup and restore the backup. Do not copy an old `_cyinstall/` into the new copy.

## Application lifecycle

`AppUpdates` runs `startup`, waits for presented UI and loaded preferences/history, then runs `confirm` when required. Automatic checks use `check --auto`; manual requests open `cyinstall-ui update ui --wait-pid PID --relaunch`. The Options button and desktop `check_updates` action share `request_update()`. Controlled automation requires local confirmation. The normal WM_CLOSE path saves preferences and drains/preserves queue history. `--cy-updated-from` is accepted on relaunch. Code 103 hands startup recovery to the installed/local engine.
