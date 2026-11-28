"""Reproducible Windows build using installed VS 2022 C++ tools."""
from pathlib import Path
import os
import json
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]
ENV = {key.upper(): value for key, value in os.environ.items()}


def cmake_path():
    available = shutil.which('cmake')
    if available:
        return available
    vswhere = Path(os.environ.get('ProgramFiles(x86)', 'C:/Program Files (x86)')) / 'Microsoft Visual Studio/Installer/vswhere.exe'
    installation = subprocess.check_output([str(vswhere), '-latest', '-requires', 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64', '-property', 'installationPath'], text=True).strip()
    candidate = Path(installation) / 'Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe'
    if not candidate.is_file():
        raise RuntimeError('Install Visual Studio 2022 C++ tools and CMake support.')
    return str(candidate)


def run(args, **kwargs):
    subprocess.run([str(value) for value in args], cwd=ROOT, env=ENV, check=True, **kwargs)


if __name__ == '__main__':
    cmake = cmake_path()
    spec = json.loads((ROOT / 'dependencies.lock.json').read_text())['CyMCPSDK']
    candidates = [ROOT / 'external/CyMCPSDK']
    if 'local' in spec:
        candidates.append((ROOT / spec['local']).resolve())
    mcp = None
    for candidate in candidates:
        if not (candidate / 'CMakeLists.txt').is_file():
            continue
        head = subprocess.check_output(['git', '-c', f'safe.directory={candidate.as_posix()}', '-C', str(candidate), 'rev-parse', 'HEAD'], text=True).strip()
        if head == spec['commit']:
            mcp = candidate
            break
    if mcp is None:
        raise RuntimeError('Prepare the pinned CyMCPSDK checkout with tools/bootstrap.py')
    run([cmake, '-S', '.', '-B', 'build/native', '-G', 'Visual Studio 17 2022', '-A', 'x64', '-DBUILD_TESTING=ON',
         '-DCYDSIZE_MCP_SOURCE_DIR=' + str(mcp)])
    run([cmake, '--build', 'build/native', '--config', 'Release', '--parallel', '4'])
    run([Path(cmake).with_name('ctest.exe'), '--test-dir', 'build/native', '-C', 'Release', '--output-on-failure'])
