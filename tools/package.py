"""Assemble the native portable and preserve existing user data on upgrade."""
from pathlib import Path
import hashlib
import json
import shutil
import tempfile
import uuid
import zipfile
from build import ROOT, cmake_path, run


DESTINATION = ROOT / 'dist/CyDSize'
BUILD = ROOT / 'build/native'
EMBED = ROOT / 'build/python-3.11.9-embed-amd64.zip'
EMBED_HASH = '009d6bf7e3b2ddca3d784fa09f90fe54336d5b60f0e0f305c37f400bf83cfd3b'


def source_path(variable):
    prefix = variable + ':PATH='
    for line in (BUILD / 'CMakeCache.txt').read_text('utf-8').splitlines():
        if line.startswith(prefix):
            return Path(line[len(prefix):])
    raise RuntimeError(f'{variable} is missing from the build configuration')


def package():
    cache = (BUILD / 'CMakeCache.txt').read_text('utf-8')
    code_mode = 'CYMCP_BUILD_CODE_MODE:BOOL=ON' in cache
    tracing = 'CYMCP_ENABLE_INSIGHT:BOOL=ON' in cache
    if not EMBED.is_file() or hashlib.sha256(EMBED.read_bytes()).hexdigest() != EMBED_HASH:
        raise RuntimeError('Install the verified CPython 3.11.9 embedded archive in build/ for the legacy launcher')
    DESTINATION.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='cydsize-package-', dir=DESTINATION.parent) as workspace:
        stage = Path(workspace) / 'CyDSize'
        stage.mkdir()
        for name in ('CyDSize.exe', 'cydsize-cli.exe'):
            shutil.copy2(BUILD / 'bin/Release' / name, stage / name)
        # Optional tracing uses one shared runtime alongside both applications.
        insight = BUILD / 'bin/Release/CyInsightLib.dll'
        if tracing:
            shutil.copy2(insight, stage / insight.name)
        for name in ('Documentation', 'licenses', 'assets', 'sdk/python', 'sdk/examples'):
            shutil.copytree(ROOT / name, stage / name,
                            ignore=shutil.ignore_patterns('__pycache__', '*.pyc', '*.egg-info', '*-logo-v*.png'))
        (stage / 'app').mkdir()
        for enabled, notice in ((code_mode, 'QuickJS-NG-MIT.txt'), (tracing, 'CyInsightLib-MIT.txt')):
            generated_notice = BUILD / 'bin/Release/licenses' / notice
            if enabled:
                shutil.copy2(generated_notice, stage / 'licenses' / notice)
        shutil.copy2(ROOT / 'app/tool.py', stage / 'app/tool.py')
        for name in ('Launch-French.cmd', 'README.md', 'README.fr.md', 'VERSION.md', 'VERSION.fr.md', 'LICENSE', 'NOTICE'):
            shutil.copy2(ROOT / name, stage / name)
        run([cmake_path(), '--install', BUILD, '--config', 'Release', '--prefix', stage / 'sdk/cpp'])
        mcp = source_path('CYDSIZE_MCP_SOURCE_DIR')
        cyui = source_path('CYDSIZE_CYUI_SOURCE_DIR')
        for source, names in (
            (mcp, {'LICENSE': 'CyMCPSDK-MIT.txt', 'THIRD_PARTY_NOTICES.md': 'CyMCPSDK-THIRD_PARTY.md',
                   'third_party/curl/COPYING': 'curl.txt',
                   'third_party/picosha2/LICENSE': 'PicoSHA2-MIT.txt', 'third_party/httplib/LICENSE': 'httplib-MIT.txt',
                   'third_party/nlohmann/LICENSE.MIT': 'nlohmann-3.12-MIT.txt'}),
            (cyui, {'third_party/md4c/LICENSE.md': 'MD4C-MIT.txt', 'third_party/scintilla/License.txt': 'Scintilla.txt',
                    'third_party/lexilla/License.txt': 'Lexilla.txt', 'third_party/SciTE-Properties-License.txt': 'SciTE.txt',
                    'third_party/stb/LICENSE': 'stb.txt'}),
        ):
            for filename, notice in names.items():
                shutil.copy2(source / filename, stage / 'licenses' / notice)
        # Keep the original executable path for existing Python launch configurations.
        # Only the standard library and CyDSize's own SDK are installed in it.
        python = stage / 'runtime/python'
        python.mkdir(parents=True)
        with zipfile.ZipFile(EMBED) as archive:
            archive.extractall(python)
        shutil.copytree(ROOT / 'sdk/python/cydsize', python / 'Lib/site-packages/cydsize',
                        ignore=shutil.ignore_patterns('__pycache__', '*.pyc'))
        (python / 'python311._pth').write_text('python311.zip\n.\nLib/site-packages\nimport site\n', encoding='utf-8')
        shutil.copy2(python / 'LICENSE.txt', stage / 'licenses/Python.txt')
        config = {'mcpServers': {'cydsize': {'command': 'cydsize-cli.exe', 'args': ['mcp']}}}
        (stage / 'mcp-config.json').write_text(json.dumps(config, indent=2), encoding='utf-8')
        hashes = {name: hashlib.sha256((stage / name).read_bytes()).hexdigest()
                  for name in ('CyDSize.exe', 'cydsize-cli.exe')}
        (stage / 'checksums.json').write_text(json.dumps(hashes, indent=2), encoding='utf-8')
        backup = None
        if DESTINATION.exists():
            backup = DESTINATION.with_name(f'CyDSize-before-{uuid.uuid4().hex[:8]}')
            DESTINATION.rename(backup)
            try:
                if (backup / 'data').exists():
                    (backup / 'data').rename(stage / 'data')
            except OSError:
                backup.rename(DESTINATION)
                raise
        try:
            stage.rename(DESTINATION)
        except OSError:
            if backup:
                if (stage / 'data').exists():
                    (stage / 'data').rename(backup / 'data')
                backup.rename(DESTINATION)
            raise
        if backup:
            print(f'Previous application files: {backup}')
    print(DESTINATION)


if __name__ == '__main__':
    package()
