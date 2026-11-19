"""Fetch exact dependency sources into this project's external directory."""
from pathlib import Path
import json
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def revision(source):
    return subprocess.check_output(
        ['git', '-c', f'safe.directory={source.as_posix()}', '-C', str(source), 'rev-parse', 'HEAD'],
        text=True).strip()


for name, spec in json.loads((ROOT / 'dependencies.lock.json').read_text()).items():
    local = (ROOT / spec['local']).resolve() if 'local' in spec else None
    if local and (local / 'CMakeLists.txt').is_file():
        head = revision(local)
        if head != spec['commit']:
            raise SystemExit(f'{name} local source is at {head}; expected {spec["commit"]}. Existing checkout left intact.')
        print(f'{name}: using local source at {head}')
        continue
    destination = ROOT / 'external' / ('CyUI-Chat' if name == 'CyUI' else name)
    if destination.exists():
        head = revision(destination)
        if head != spec['commit']:
            raise SystemExit(f'{name} is at {head}; expected {spec["commit"]}. Existing checkout left intact.')
        continue
    destination.mkdir(parents=True)
    subprocess.run(['git', 'init', str(destination)], check=True)
    subprocess.run(['git', '-C', str(destination), 'remote', 'add', 'origin', spec['url']], check=True)
    subprocess.run(['git', '-C', str(destination), 'fetch', '--depth', '1', 'origin', spec['commit']], check=True)
    subprocess.run(['git', '-C', str(destination), 'checkout', '--detach', 'FETCH_HEAD'], check=True)
print('Dependency sources match dependencies.lock.json')
