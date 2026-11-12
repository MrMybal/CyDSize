"""Assemble a portable app with a private, relocatable Python runtime for MCP."""
from pathlib import Path
import hashlib
import json
import shutil
import subprocess
import sys
import zipfile
from build import ROOT, cmake_path, run

DESTINATION = ROOT / 'dist/CyDSize'
EMBED = ROOT / 'build/python-3.11.9-embed-amd64.zip'
EMBED_HASH = '009d6bf7e3b2ddca3d784fa09f90fe54336d5b60f0e0f305c37f400bf83cfd3b'
if not EMBED.is_file():
    raise SystemExit('Download https://www.python.org/ftp/python/3.11.9/python-3.11.9-embed-amd64.zip into build/ first.')
if hashlib.sha256(EMBED.read_bytes()).hexdigest() != EMBED_HASH:
    raise SystemExit('Embedded Python archive hash mismatch')
DESTINATION.mkdir(parents=True, exist_ok=True)
for name in ('CyDSize.exe', 'cydsize-cli.exe'):
    shutil.copy2(ROOT / 'build/native/bin/Release' / name, DESTINATION / name)
for name in ('Documentation', 'licenses', 'assets', 'app', 'sdk/python', 'sdk/examples'):
    shutil.copytree(ROOT / name, DESTINATION / name, dirs_exist_ok=True, ignore=shutil.ignore_patterns('__pycache__', '*.pyc', '*.egg-info', '*-logo-v*.png'))
for name in ('Launch-French.cmd', 'README.md', 'README.fr.md', 'VERSION.md', 'VERSION.fr.md', 'LICENSE', 'NOTICE'):
    shutil.copy2(ROOT / name, DESTINATION / name)
for obsolete in ('assets/branding/cydsize.svg', 'Documentation/DocData/assets/cydsize.svg'):
    (DESTINATION / obsolete).unlink(missing_ok=True)
run([cmake_path(), '--install', 'build/native', '--config', 'Release', '--prefix', DESTINATION / 'sdk/cpp'])
python = DESTINATION / 'runtime/python'
python.mkdir(parents=True, exist_ok=True)
with zipfile.ZipFile(EMBED) as archive:
    for item in archive.infolist():
        destination = python / item.filename
        if item.is_dir():
            destination.mkdir(parents=True, exist_ok=True)
            continue
        content = archive.read(item)
        if destination.is_file() and destination.read_bytes() == content:
            continue
        destination.parent.mkdir(parents=True, exist_ok=True)
        destination.write_bytes(content)
packages = python / 'Lib/site-packages'
shutil.copytree(ROOT / 'runtime/python/Lib/site-packages', packages, dirs_exist_ok=True,
    ignore=shutil.ignore_patterns('__pycache__', '*.pyc', '__editable__*', 'pip', 'pip-*', 'setuptools', 'setuptools-*', '_distutils_hack', 'pkg_resources', 'distutils-precedence.pth'))
shutil.copytree(ROOT / 'external/CyToolsCore/cytools_core', packages / 'cytools_core', dirs_exist_ok=True,
    ignore=shutil.ignore_patterns('__pycache__', '*.pyc'))
shutil.copytree(ROOT / 'sdk/python/cydsize', packages / 'cydsize', dirs_exist_ok=True,
    ignore=shutil.ignore_patterns('__pycache__', '*.pyc'))
(python / 'python311._pth').write_text('python311.zip\n.\nLib/site-packages\nimport site\n', encoding='utf-8')
config = {'mcpServers': {'cydsize': {'command': str(python / 'python.exe'),
    'args': [str(DESTINATION / 'app/tool.py'), '--data-dir', str(DESTINATION / 'data/mcp'), 'mcp']}}}
(DESTINATION / 'mcp-config.json').write_text(json.dumps(config, indent=2), encoding='utf-8')
shutil.copy2(python / 'LICENSE.txt', DESTINATION / 'licenses/Python.txt')
hashes = {str(path.relative_to(DESTINATION)): hashlib.sha256(path.read_bytes()).hexdigest()
    for path in (DESTINATION / 'CyDSize.exe', DESTINATION / 'cydsize-cli.exe')}
(DESTINATION / 'checksums.json').write_text(json.dumps(hashes, indent=2))
print(DESTINATION)
