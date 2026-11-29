---
id: updates
title: Install, update or move CyDSize
description: Choose the installer or autonomous portable, keep your data and recover a previous version.
section: Start here
parent: overview
order: 1.5
previous: quickstart#installation
next: quickstart#first-scan
revision: 3
---

## Choose a Windows x64 distribution {#download}

Download from the [CyDSize 0.2.11 release](https://github.com/MrMybal/CyDSize/releases/tag/v0.2.11). This development release supports Windows x64; it has no Linux build. The private repository requires an authorized GitHub account for manual downloads.

| File | Purpose |
| --- | --- |
| `CyDSize-0.2.11-win-x64-setup.exe` | Complete offline installer for the current Windows user. |
| `CyDSize-0.2.11-win-x64-portable.zip` | Complete portable: extract the whole archive into its own folder. |
| `*-portable-payload.zip` and `CyDSize-0.2.11-win-x64.zip` | Update payloads for CyInstaller; use the complete portable or setup to start using the application. |

The setup proposes `%LOCALAPPDATA%\Programs\CyDSize` for the current user and lets you choose another folder with the required write permissions. Program Files is not mandatory. The application, final default folder, Start menu shortcut and Windows uninstall entry are named **CyDSize**. Choose an empty folder for a fresh installation; migrate an occupied legacy folder first.

In either edition, start `CyDSize.exe` and accept the Windows elevation prompt. The portable also includes `Launch-French.cmd` and the standalone **CyInstallerUpdate.exe** updater. Keep the complete extracted directory together.

## Keep your data and move a portable {#data}

Preferences remain in `data/preferences.json`, recycling history in `data/trash/`, and assistant data in `data/assistant/`, beside the executable. Each portable has its own data and local `_cyinstall/` engine/state. Close CyDSize before moving its entire folder. Start the executable from its new location; the updater resolves this copy's relative paths.

CyInstaller preserves `data/` during updates and rollback. Keep a separate backup of that directory. An update does not restore items removed from the Windows Recycle Bin. Re-add the [Windows Explorer context-menu entry](doc:overview#options) if you move the application.

## Check and apply an update {#check}

Open **Options → Updates → Check for updates**. Both installed and managed portable copies use their own CyInstaller engine. An external client can request the same window with `desktop_action` and `action: check_updates`; controlled profiles require confirmation in CyDSize.

`desktop_state` includes an `updates` object with the engine's status, result code/message, busy state and available version. Use it to distinguish a failed check from an up-to-date result.

```steps
{"items":[{"title":"Review the available version","body":"Read the version and release notes in the CyInstaller window. Choose **Later** to keep working.","result":"CyDSize stays open if you postpone the update."},{"title":"Accept the update","body":"Allow CyInstaller to download and verify the update. Let CyDSize close normally when requested; its preferences and queued-task history are saved through the normal shutdown path.","result":"CyInstaller replaces the managed files, then relaunches CyDSize with the previous-version information."},{"title":"Confirm a healthy start","body":"Let the application initialize and check your language, preferences and task history.","result":"CyDSize confirms startup to CyInstaller only after its interface and data are ready. Your data stays in the same copy."}]}
```

The standalone portable updater opens the same CyInstaller workflow when CyDSize is closed. An installed copy and another portable remain separate.

## Understand verification and private downloads {#verification}

This release explicitly uses **GitHub verification mode**: the configured repository, HTTPS and SHA-256 hashes provide the download/integrity checks. It has no cryptographic publisher signature and requires no signing key. A modified payload is refused. Keep the release's `SHA256SUMS.txt` with downloaded packages when checking them independently.

CyInstaller's online checks/downloads require release assets readable without authentication. **They are unavailable while this distribution repository remains private.** No GitHub token is stored in CyDSize. Download the complete setup or portable manually using your authorized GitHub account instead. Do not interpret an online check error as “up to date”.

## Migrate an older copy {#migration}

For an unmanaged portable, close it, extract the new complete portable into a separate empty folder and copy only its `data/` into the new folder before launch. Keep the old folder until you have checked the new copy. Do not transfer an old `_cyinstall/` directory.

Earlier **local** 0.2.10 installer builds used Ed25519. No such release was published in this repository, but an installation made from one of those setups retains its signed trust policy. An installation that adopted Ed25519 or root authority verification refuses an ordinary downgrade to GitHub mode. Keep that policy intact.

To migrate without replacing it, use the new managed portable in a separate folder and transfer the backed-up `data/`. If you prefer the installed edition, back up `data/`, uninstall the old registered installation while retaining its data, then install the new setup into an empty folder and restore your backup. Retain the old trusted setup and backup until the new copy works. Do not erase or edit a receipt to bypass verification.

Changing the default folder affects new installations only. An existing managed copy keeps its registered path, including an earlier custom folder. To relocate an installed copy, close it, back up `data/` outside the program folder, uninstall through its registered CyInstaller entry while keeping user data, then install into the chosen empty destination and restore the backup. If retained data still occupies the intended target, preserve it outside that folder and check that the target is empty before setup. Never rename an installed folder manually or edit receipt/registry paths. This packaging correction keeps version 0.2.11 and does not trigger a same-version online update.

## Roll back or recover {#recovery}

CyInstaller retains one preceding version after a successful managed update. Its startup recovery window offers rollback if the new version cannot be confirmed; that action preserves user data. No previous version exists immediately after a fresh installation or initial portable extraction.

Keep the complete folder and any error message if an operation fails. An integrity failure leaves the update unapplied. See [Troubleshooting](doc:troubleshooting) for application/data failures. For private-repository download errors, use the manual download procedure above.
