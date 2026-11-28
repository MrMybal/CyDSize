"""Archive only distributable files, preserving a single portable root folder."""
from pathlib import Path
import hashlib
import zipfile

root = Path(__file__).resolve().parents[1]
package = root / 'dist/CyDSize'
import re
version = re.search(r'project\(CyDSize VERSION (\d+\.\d+\.\d+)', (root/'CMakeLists.txt').read_text())[1]
archive_path = root / f'dist/CyDSize-{version}-windows-x64.zip'
with zipfile.ZipFile(archive_path, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
    for path in sorted(package.rglob('*')):
        relative = path.relative_to(package)
        if not path.is_file() or '__pycache__' in relative.parts or relative.parts[0] == 'data' or path.suffix == '.pyc':
            continue
        archive.write(path, Path('CyDSize') / relative)
digest = hashlib.sha256(archive_path.read_bytes()).hexdigest()
archive_path.with_suffix('.zip.sha256').write_text(f'{digest}  {archive_path.name}\n')
with zipfile.ZipFile(archive_path) as archive:
    error = archive.testzip()
    if error:
        raise SystemExit(f'Archive CRC error: {error}')
print(f'{archive_path}: {archive_path.stat().st_size / 1024**2:.1f} MiB / SHA256 {digest}')
