"""Produce an offline CyInstaller release from the locally assembled CyDSize portable."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import zipfile


ROOT = Path(__file__).resolve().parents[1]


def verify_engine(executable):
    """Verify the downloaded archive and extracted tools before running either EXE."""
    lock = json.loads((ROOT / '.cyinstaller/engine.lock.json').read_text(encoding='utf-8'))
    archive = executable.parent / lock['archive']
    if not archive.is_file() or hashlib.sha256(archive.read_bytes()).hexdigest() != lock['sha256']:
        raise RuntimeError('CyInstaller archive does not match the pinned release SHA-256')
    with zipfile.ZipFile(archive) as package:
        for name in ('cyinstall.exe', 'cyinstall-ui.exe'):
            installed = executable.with_name(name)
            if not installed.is_file() or hashlib.sha256(installed.read_bytes()).digest() != hashlib.sha256(package.read(name)).digest():
                raise RuntimeError(f'{name} differs from the verified CyInstaller archive')
    return lock


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cyinstall', type=Path, required=True, help='Path to cyinstall.exe beside cyinstall-ui.exe')
    parser.add_argument('--cyinstaller-source', type=Path, required=True, help='CyInstaller source tree for license notices')
    parser.add_argument('--previous', type=Path, help='update.json from the preceding CyInstaller release')
    parser.add_argument('--out', type=Path, help='Empty release directory. Defaults to dist/installer/v<VERSION>.')
    parser.add_argument('--no-websetup', action='store_true', help='Omit the online bootstrap executable')
    args = parser.parse_args()
    cyinstall = args.cyinstall.resolve(strict=True)
    lock = verify_engine(cyinstall)
    source = args.cyinstaller_source.resolve(strict=True)
    revision = subprocess.check_output(['git', '-c', f'safe.directory={source.as_posix()}', '-C', str(source), 'rev-parse', 'HEAD'], text=True).strip()
    if revision != lock['commit']:
        parser.error('CyInstaller license/source checkout must match the pinned release commit')
    policy = json.loads((ROOT / '.cyinstaller/cyinstaller.json').read_text(encoding='utf-8'))
    if policy['signing'] != {'mode': 'github'}:
        parser.error('This distribution explicitly requires signing.mode=github')
    if policy['app']['name'] != 'CyDSize' or policy['install'].get('allow_custom_dir') is not True:
        parser.error('Keep the product name CyDSize and explicitly allow custom installation directories')
    if args.previous:
        previous = json.loads(args.previous.read_text(encoding='utf-8'))
        if previous.get('signing', {}).get('mode') != 'github':
            parser.error('A signed predecessor cannot downgrade to GitHub mode; use a separate fresh installation')

    cmake = (ROOT / 'CMakeLists.txt').read_text(encoding='utf-8')
    version = re.search(r'^project\(CyDSize VERSION (\d+\.\d+\.\d+)\b', cmake, re.MULTILINE)[1]
    output = (args.out or ROOT / 'dist/installer' / f'v{version}').resolve()
    portable = ROOT / 'dist/CyDSize'
    if not (portable / 'CyDSize.exe').is_file():
        parser.error('Build the application and run tools/package.py first')

    with tempfile.TemporaryDirectory(prefix='cydsize-installer-', dir=ROOT / 'dist') as staging:
        stage = Path(staging)
        manifest = stage / 'cyinstaller.json'
        shutil.copy2(ROOT / '.cyinstaller/cyinstaller.json', manifest)
        payload = stage / 'payload'
        shutil.copytree(portable, payload, ignore=shutil.ignore_patterns(
            'data', '_cyinstall', '__pycache__', '*.pyc', '*.key', '*.pem', '*.pfx', '*.p12'))
        (stage / 'assets').mkdir()
        shutil.copy2(ROOT / 'resources/cydsize.ico', stage / 'assets/cydsize.ico')
        shutil.copy2(ROOT / 'LICENSE', stage / 'LICENSE')
        shutil.copy2(stage / 'assets/cydsize.ico', payload / 'assets/cydsize.ico')
        notices = payload / 'licenses/CyInstaller'
        shutil.copytree(args.cyinstaller_source / 'licenses', notices)
        shutil.copy2(args.cyinstaller_source / 'LICENSE', notices / 'LICENSE')
        command = [cyinstall, 'release', '--manifest', manifest, '--changelog', ROOT / 'CHANGELOG.md',
                   '--app-dir', payload, '--platform', 'win-x64', '--version', version,
                   '--out', output]
        if args.no_websetup:
            command.append('--no-websetup')
        if args.previous:
            command += ['--previous', args.previous.resolve(strict=True)]
        environment = {name: value for name, value in os.environ.items()
                       if name not in ('CYINSTALLER_SIGNING_KEY', 'CYINSTALLER_ROTATE_FROM_KEY')}
        subprocess.run(command, check=True, env=environment)
    print(output)


if __name__ == '__main__':
    main()
