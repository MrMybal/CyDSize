"""Fetch exact dependency sources into this project's external directory."""
from pathlib import Path
import json
import subprocess

ROOT = Path(__file__).resolve().parents[1]
for name, spec in json.loads((ROOT / 'dependencies.lock.json').read_text()).items():
    destination = ROOT / 'external' / name
    if destination.exists():
        head = subprocess.check_output(['git', '-C', str(destination), 'rev-parse', 'HEAD'], text=True).strip()
        if head != spec['commit']:
            raise SystemExit(f'{name} is at {head}; expected {spec["commit"]}. Existing checkout left intact.')
        continue
    destination.mkdir(parents=True)
    subprocess.run(['git', 'init', str(destination)], check=True)
    subprocess.run(['git', '-C', str(destination), 'remote', 'add', 'origin', spec['url']], check=True)
    subprocess.run(['git', '-C', str(destination), 'fetch', '--depth', '1', 'origin', spec['commit']], check=True)
    subprocess.run(['git', '-C', str(destination), 'checkout', '--detach', 'FETCH_HEAD'], check=True)
print('Dependency sources match dependencies.lock.json')
