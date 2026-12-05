"""Fetch exact dependency sources into this project's external directory."""
from pathlib import Path
import json
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def revision(source, *, allow_unborn=False):
    try:
        return subprocess.check_output(
            ['git', '-c', f'safe.directory={source.as_posix()}', '-C', str(source),
             'rev-parse', '--verify', '--quiet', 'HEAD'], text=True).strip()
    except subprocess.CalledProcessError as error:
        if not allow_unborn or error.returncode != 1:
            raise
        return None


for name, spec in json.loads((ROOT / 'dependencies.lock.json').read_text()).items():
    local = (ROOT / spec['local']).resolve() if 'local' in spec else None
    if name not in ('CyUI', 'CyMCPSDK') and local and (local / 'CMakeLists.txt').is_file():
        head = revision(local)
        if head != spec['commit']:
            print(f'{name}: shared checkout is at another revision; preparing an isolated pinned checkout')
        else:
            print(f'{name}: using local source at {head}')
            continue
    destination = ROOT / 'external' / ('CyUI-Chat' if name == 'CyUI' else name)
    if destination.exists():
        if name in ('CyUI', 'CyMCPSDK'):
            if destination.resolve() != destination or not (destination / '.git').is_dir():
                raise SystemExit(f'{destination} must be a standalone checkout. Existing files left intact.')
            changes = subprocess.check_output(
                ['git', '-c', f'safe.directory={destination.as_posix()}', '-C', str(destination),
                 'status', '--porcelain'], text=True)
            if changes:
                raise SystemExit(f'{name} has local changes in {destination}. Existing checkout left intact.')
        head = revision(destination, allow_unborn=name in ('CyUI', 'CyMCPSDK'))
        if head == spec['commit']:
            continue
        if name not in ('CyUI', 'CyMCPSDK'):
            raise SystemExit(f'{name} is at {head}; expected {spec["commit"]}. Existing checkout left intact.')
    else:
        destination.mkdir(parents=True)
        subprocess.run(['git', 'init', str(destination)], check=True)
        subprocess.run(['git', '-C', str(destination), 'remote', 'add', 'origin', spec['url']], check=True)

    source = spec['url']
    git = ['git', '-c', f'safe.directory={destination.as_posix()}']
    if local and local.is_dir():
        git += ['-c', f'safe.directory={local.as_posix()}']
        available = subprocess.run([*git, '-C', str(local), 'cat-file', '-e', spec['commit'] + '^{commit}'],
                                   stderr=subprocess.DEVNULL)
        if available.returncode == 0:
            # Fetch committed objects only, leaving the shared source and its working tree alone.
            source = str(local)
    subprocess.run([*git, '-C', str(destination), 'fetch', '--depth', '1', source, spec['commit']], check=True)
    subprocess.run([*git, '-C', str(destination), 'checkout', '--detach', spec['commit']], check=True)
print('Dependency sources match dependencies.lock.json')
