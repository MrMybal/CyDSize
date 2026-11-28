import { spawnSync } from 'node:child_process';
import { copyFile } from 'node:fs/promises';
import { fileURLToPath } from 'node:url';

const root = new URL('../', import.meta.url);
const result = spawnSync(process.execPath, ['external/CyDoc/tools/cli.mjs', 'check', '.CyDocBuild/cydoc.config.json'], {
  cwd: fileURLToPath(root), stdio: 'inherit'
});
if (result.error) throw result.error;
if (result.status !== 0) process.exit(result.status ?? 1);
// Application-owned entry metadata; retain CyDoc's classic-script bootstrap.
await copyFile(new URL('reader.html', import.meta.url), new URL('Documentation/Documentation.html', root));
await copyFile(new URL('licenses/CyDoc-MIT.txt', root), new URL('Documentation/DocData/CyDoc-MIT.txt', root));
await import('./verify.mjs');
