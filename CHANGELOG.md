# Changelog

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
