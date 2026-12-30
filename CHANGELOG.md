# Changelog

## [0.2.13] - 2026-12-30

- Scan multiple disks in separate windows. Each window has its own queue and shares the task history.
- Review failed tasks after restarting, filter by cause and retry from the list or context menu. Windows errors show the affected path when available.
- Retry recycling with a recoverable fallback on the same drive, or confirm permanent deletion directly from the selection. Permanent deletion supports long paths and read-only files.
- Recover Modify access for the current Windows account after reviewing the affected paths. The owner is preserved and failed tasks stay paused until you retry them.

## [0.2.12] - 2026-12-05

- CyMCPSDK 0.8.0 with embedded Code Mode enabled by default and a built-in lazy documentation index.
- Discover API categories, load schemas on demand and filter retained results with native paginated grep without replaying commands.
- Embedded readable AI guide and installation-relative CyDoc link, with configurable opt-outs and custom indexes.
- Shared application-owned CyInsight instrumentation remains optional; policies, schemas, cancellation and result ownership are preserved.
- Windows x64 setup, complete portable and update payloads built and tested locally; no GitHub Actions workflow.

## [0.2.11] - 2026-11-28

- First published Windows x64 installer and autonomous portable release, using the verified CyInstaller 0.1.0 engine.
- Explicit GitHub verification mode: HTTPS and SHA-256, with no signing key or cryptographic publisher signature.
- Portable updates use each copy's own `_cyinstall` engine, preserve `data/`, and remain isolated after folder moves.
- Update commands in Options and desktop automation share the same CyInstaller handoff, normal shutdown and relaunch flow.
- CyUI 1.3.0, CyMCPSDK 0.7.5 and CyDoc 0.2.0 integration; complete English/French tutorials, troubleshooting and diagrams.
- Private repository downloads require GitHub access; automatic updates require anonymously accessible release assets.
- Earlier local Ed25519 installations must migrate to a separate empty directory; their trust policy cannot downgrade through an ordinary update.

## [0.2.10] - 2026-11-26

- Added an offline Windows installer and signed updates through CyInstaller.
- Set Local controlled as the default for the desktop MCP. Existing saved profile choices are preserved.
- Updated to CyMCPSDK 0.7.5 with loopback discovery for all access profiles.
