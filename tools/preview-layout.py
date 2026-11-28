"""Capture the real C++ interface with isolated disposable scan fixtures."""
from pathlib import Path
import subprocess
import tempfile
from build import ROOT

renderer = ROOT / 'build/native/preview/Release/cydsize-ui-preview.exe'
if not renderer.is_file():
    raise SystemExit('First run python tools/build-ui-preview.py')
output = ROOT / 'artifacts/layout-0.2.11'
output.mkdir(parents=True, exist_ok=True)
with tempfile.TemporaryDirectory(prefix='fixture-', dir=output) as temporary:
    fixture = Path(temporary)
    source = fixture / 'Disque de démonstration'
    source.mkdir()
    for index, name in enumerate(('Projets', 'Téléchargements', 'Vidéos', 'Photos', 'Documents', 'Archives', 'Musique', 'Applications')):
        folder = source / name
        folder.mkdir()
        (folder / 'exemple.dat').write_bytes(b'x' * ((12 - index) * 4096))
    for index in range(48):
        (source / f'Fichier {index+1:02}.dat').write_bytes(b'x' * ((48-index) * 256))
    cases = {
        'files-fr': ['--lang', 'fr'],
        'panels-fr': ['--lang', 'fr', '--show-map', '--show-details'],
        'compact-fr': ['--lang', 'fr', '--capture-width', '960', '--capture-height', '640'],
        'files-en': ['--lang', 'en'],
        'light-fr': ['--lang', 'fr', '--theme', 'light-grey'],
    }
    for name, options in cases.items():
        destination = output / f'{name}.png'
        subprocess.run([str(renderer), '--capture', str(destination), '--history-dir', str(fixture / 'history'), '--scan', str(source), *options], check=True, timeout=45)
        if not destination.is_file() or destination.stat().st_size < 1000:
            raise RuntimeError(f'Missing native capture: {destination}')
        print(destination)
