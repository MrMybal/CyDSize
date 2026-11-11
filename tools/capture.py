"""Render all native pages and all CyUI themes to real Direct3D captures."""
from pathlib import Path
import ctypes
import subprocess
from build import ROOT

if not ctypes.windll.shell32.IsUserAnAdmin():
    raise SystemExit('CyDSize requires administrator rights. Run this capture tool from an elevated terminal.')

exe = ROOT / 'build/native/bin/Release/CyDSize.exe'
output = ROOT / 'artifacts'
output.mkdir(exist_ok=True)
for theme in ('navy', 'mid-grey', 'light-grey', 'amber-night', 'violet'):
    subprocess.run([str(exe), '--capture', str(output / f'{theme}.png'), '--scan', str(ROOT / 'external/CyUI'), '--lang', 'fr', '--theme', theme], check=True, timeout=45)
for page in range(1, 7):
    subprocess.run([str(exe), '--capture', str(output / f'page-{page}.png'), '--scan', str(ROOT / 'external/CyUI'), '--lang', 'fr', '--page', str(page)], check=True, timeout=45)
subprocess.run([str(exe), '--capture', str(output / 'welcome-en.png')], check=True, timeout=45)
print('Captured 5 themes, 6 additional pages and the empty state.')
