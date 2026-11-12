"""Render actual UI captures using disposable sample data and a temporary drive."""
from pathlib import Path
import ctypes
from ctypes import wintypes
import subprocess
import tempfile
from build import ROOT

renderer = ROOT / 'build/native/preview/Release/cydsize-ui-preview.exe'
if not renderer.is_file():
    raise SystemExit('First run python tools/build-ui-preview.py')
public = ROOT / 'assets/screenshots'
private = ROOT / 'artifacts/readme-captures'
public.mkdir(parents=True, exist_ok=True)
private.mkdir(parents=True, exist_ok=True)
kernel = ctypes.WinDLL('kernel32', use_last_error=True)
kernel.GetLogicalDrives.restype = wintypes.DWORD
kernel.QueryDosDeviceW.argtypes = [wintypes.LPCWSTR, wintypes.LPWSTR, wintypes.DWORD]
mask = kernel.GetLogicalDrives()
letter = next((value for value in 'RSTUVWXYZ' if not mask & (1 << (ord(value) - ord('A')))), None)
if not letter:
    raise SystemExit('No unused drive letter for sample captures')
drive = letter + ':'

with tempfile.TemporaryDirectory(prefix='sample-', dir=private) as temporary:
    fixture = Path(temporary).resolve()
    assert fixture.is_relative_to(private.resolve())
    source = fixture / 'SampleDrive'
    source.mkdir()
    for index, name in enumerate(('Projects', 'Downloads', 'Videos', 'Pictures', 'Documents', 'Archives', 'Music', 'Tools')):
        folder = source / name
        folder.mkdir()
        (folder / 'sample.dat').write_bytes(b'x' * ((12 - index) * 4096))
    for index in range(48):
        (source / f'Sample {index+1:02}.dat').write_bytes(b'x' * ((48-index) * 256))
    workspace=source/'Projects/Workspace'
    (workspace/'Images').mkdir(parents=True)
    (workspace/'Images/main.PNG').write_bytes(b'x'*4096)
    (workspace/'Images/preview.png').write_bytes(b'x'*2048)
    (workspace/'notes.txt').write_bytes(b'x'*3072)
    (workspace/'cache.bin').write_bytes(b'x'*1024)
    (source/'Projects/main.cpp').write_bytes(b'x'*2048)
    (source/'Pictures/snapshot.jpg').write_bytes(b'x'*3072)
    subprocess.run(['subst', drive, str(fixture)], check=True)
    try:
        cases = [
            (public / 'explorer-en.png', []),
            (public / 'explorer-fr.png', ['--lang', 'fr']),
            (public / 'folder-fr.png', ['--lang','fr','--view','folder','--open-folder','Projects/Workspace']),
            (public / 'types-fr.png', ['--lang','fr','--page','2','--filter-types','.png,.txt']),
            (public / 'filtered-fr.png', ['--lang','fr','--filter-types','.png,.txt']),
            (public / 'folder-en.png', ['--view','folder','--open-folder','Projects/Workspace']),
            (public / 'types-en.png', ['--page','2','--filter-types','.png,.txt']),
            (public / 'filtered-en.png', ['--filter-types','.png,.txt']),
            (private / 'compact-fr.png', ['--lang','fr','--capture-width','960','--capture-height','640']),
            (private / 'panels-fr.png', ['--lang', 'fr', '--show-map', '--show-details']),
            (private / 'options-en.png', ['--page', '4']),
            (private / 'options-fr.png', ['--page', '4', '--lang', 'fr']),
            (private / 'tasks-en.png', ['--page', '6']),
            (private / 'tasks-fr.png', ['--page', '6', '--lang', 'fr']),
        ]
        for destination, options in cases:
            subprocess.run([str(renderer), '--capture', str(destination), '--history-dir', str(fixture / 'history'),
                            '--scan', drive + '\\SampleDrive', *options], check=True, timeout=45)
            print(destination.relative_to(ROOT))
    finally:
        target = ctypes.create_unicode_buffer(32768)
        if kernel.QueryDosDeviceW(drive, target, len(target)) and target.value == '\\??\\' + str(fixture):
            subprocess.run(['subst', drive, '/D'], check=True)
        else:
            raise RuntimeError('Temporary drive mapping changed; it was left untouched')
