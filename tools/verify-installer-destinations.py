"""Test packaging corrections without rebuilding CyDSize or changing real installations."""
import argparse
import ctypes
from ctypes import wintypes
import hashlib
import json
import os
from pathlib import Path
import runpy
import shutil
import socket
import subprocess
import tempfile
import time
from urllib.request import Request, urlopen
import winreg
import zipfile

ROOT = Path(__file__).resolve().parents[1]
VERSION = json.loads((ROOT / '.CyDocBuild/cydoc.config.json').read_text('utf-8'))['version']
REGISTRY = r'Software\CyInstaller-Sandbox\HKCU\Software\Microsoft\Windows\CurrentVersion\Uninstall\mrmybal.cydsize'


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def extract(archive, destination):
    destination.mkdir(parents=True)
    with zipfile.ZipFile(archive) as package:
        assert package.testzip() is None
        for item in package.infolist():
            assert (destination / item.filename).resolve().is_relative_to(destination.resolve())
        package.extractall(destination)


def wait(probe, label):
    deadline = time.monotonic() + 150
    while time.monotonic() < deadline:
        value = probe()
        if value:
            return value
        time.sleep(.1)
    raise AssertionError('Timed out: ' + label)


def registry():
    try:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, REGISTRY, 0, winreg.KEY_READ | winreg.KEY_WOW64_64KEY) as key:
            return {name: winreg.QueryValueEx(key, name)[0] for name in ('DisplayName', 'DisplayVersion', 'InstallLocation')}
    except FileNotFoundError:
        return None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cyinstall', required=True, type=Path)
    parser.add_argument('--release', required=True, type=Path)
    parser.add_argument('--previous-version', default='0.2.11')
    args = parser.parse_args()
    previous_version = args.previous_version
    engine = args.cyinstall.resolve(strict=True)
    release = args.release.resolve(strict=True)
    runpy.run_path(str(ROOT / 'tools/release-installer.py'))['verify_engine'](engine)
    manifest = json.loads((release / 'cyinstaller.json').read_text(encoding='utf-8'))
    assert manifest['app']['id'] == 'mrmybal.cydsize' and manifest['app']['name'] == 'CyDSize'
    assert manifest['install']['default_dir'] == '{programs}/{app.name}'
    assert manifest['install']['allow_custom_dir'] is True and manifest['signing'] == {'mode': 'github'}
    report = ROOT / 'artifacts' / ('release-' + VERSION + '-destinations')
    report.mkdir(parents=True, exist_ok=True)
    work = Path(tempfile.mkdtemp(prefix='destinations-', dir=report))
    env = {key: value for key, value in os.environ.items() if key not in ('CYINSTALLER_SIGNING_KEY', 'CYINSTALLER_ROTATE_FROM_KEY')}
    env.update(CYI_TEST_NO_ELEVATION='1', __COMPAT_LAYER='RunAsInvoker', PYTHONUTF8='1')
    checks = []

    def run(executable, *parts, expected=0):
        result = subprocess.run([str(executable), *map(str, parts)], env=env, capture_output=True,
                                encoding='utf-8', errors='replace', timeout=300)
        assert result.returncode == expected, (parts, result.returncode, result.stdout, result.stderr)
        return result

    def command(local, *parts, expected=0):
        return run(local, '--json', *parts, expected=expected)

    def receipt(sandbox):
        return json.loads((sandbox / 'LocalAppData/CyInstaller/apps/mrmybal.cydsize/receipt.json').read_text(encoding='utf-8'))

    def launch(directory, startup_state):
        with socket.socket() as channel:
            channel.bind(('127.0.0.1', 0))
            port = channel.getsockname()[1]
        data = directory / 'data'
        data.mkdir(exist_ok=True)
        prefs = data / 'preferences.json'
        settings = json.loads(prefs.read_text(encoding='utf-8')) if prefs.exists() else {}
        settings.update(language='fr', theme='violet', mcpAccessProfile='free')
        prefs.write_text(json.dumps(settings), encoding='utf-8')
        startup = subprocess.STARTUPINFO()
        startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
        startup.wShowWindow = 0
        process = subprocess.Popen([str(directory / 'CyDSize.exe'), '--desktop-mcp-port', str(port)], env=env, startupinfo=startup)
        try:
            def ready():
                assert process.poll() is None, 'Application exited before startup confirmation'
                request = Request(f'http://127.0.0.1:{port}/v1', json.dumps({
                    'method': 'invoke', 'name': 'desktop_state', 'arguments': {}}).encode(), {'Content-Type': 'application/json'})
                try:
                    with urlopen(request, timeout=3) as reply:
                        state = json.load(reply)
                    return state if state['updates']['managed'] and not state['updates']['busy'] and state['queue']['ready'] else None
                except OSError:
                    return None
            state = wait(ready, 'application data and update initialization')
            assert state['updates']['code'] == 0, state['updates']
            assert not startup_state.exists(), 'Pending startup was not confirmed'
        finally:
            # Normal close of this owned test process, with no desktop takeover.
            user32 = ctypes.WinDLL('user32', use_last_error=True)
            callback_type = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
            user32.GetWindowThreadProcessId.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]
            user32.PostMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
            user32.EnumWindows.argtypes = [callback_type, wintypes.LPARAM]
            @callback_type
            def close(window, _):
                owner = wintypes.DWORD()
                user32.GetWindowThreadProcessId(window, ctypes.byref(owner))
                if owner.value == process.pid:
                    user32.PostMessageW(window, 0x10, 0, 0)
                return True
            user32.EnumWindows(close, 0)
            assert process.wait(timeout=30) == 0

    try:
        mirror = work / 'releases/MrMybal/CyDSize'
        shutil.copytree(release, mirror / ('v' + VERSION))
        env['CYI_RELEASES_DIR'] = str(work / 'releases')
        payload = work / 'old-payload'
        extract(ROOT / 'dist/installer' / ('v' + previous_version) / f'CyDSize-{previous_version}-win-x64.zip', payload)
        project = work / 'project'
        (project / 'assets').mkdir(parents=True)
        shutil.copy2(release / 'cyinstaller.json', project / 'cyinstaller.json')
        shutil.copy2(ROOT / 'resources/cydsize.ico', project / 'assets/cydsize.ico')
        shutil.copy2(ROOT / 'LICENSE', project / 'LICENSE')
        (project / 'CHANGELOG.md').write_text(f'## [{previous_version}]\n\n- Unpublished destination test baseline using the earlier application binary.\n', encoding='utf-8')
        baseline = mirror / ('v' + previous_version)
        env['CYI_SANDBOX'] = str(work / 'generation-sandbox')
        command(engine, 'release', '--manifest', project / 'cyinstaller.json', '--changelog', project / 'CHANGELOG.md',
                '--app-dir', payload, '--platform', 'win-x64', '--version', previous_version, '--out', baseline, '--no-websetup')
        for mode in ('default', 'custom'):
            sandbox = work / (mode + '-sandbox')
            env['CYI_SANDBOX'] = str(sandbox)
            target = sandbox / 'LocalAppData/Programs/CyDSize' if mode == 'default' else work / 'Emplacement choisi É #1/CyDSize'
            options = [] if mode == 'default' else ['--dir', target]
            local = target / '_cyinstall/cyinstall.exe'
            state = sandbox / 'LocalAppData/CyInstaller/apps/mrmybal.cydsize/startup.json'
            shortcut = sandbox / 'StartMenu/CyDSize.lnk'

            def check_installed(version):
                installed = receipt(sandbox)
                assert Path(installed['install_dir']) == target and installed['version'] == version
                assert installed['app_id'] == 'mrmybal.cydsize' and installed['signing'] == {'mode': 'github'}
                entry = registry()
                assert entry['DisplayName'] == 'CyDSize' and entry['DisplayVersion'] == version
                assert Path(entry['InstallLocation']) == target and shortcut.is_file()
                command(local, 'verify')

            # A fresh unrelated occupied folder must remain untouched. Recognized
            # folders left by this engine's own uninstall support reinstallation.
            unrelated = work / (mode + '-unrelated') / 'CyDSize'
            unrelated.mkdir(parents=True)
            marker = unrelated / 'user-owned.txt'
            marker.write_text('Unrelated user data', encoding='utf-8')
            occupied = subprocess.run([str(release / f'CyDSize-{VERSION}-win-x64-setup.exe'), '--silent', '--dir', str(unrelated)],
                                      env=env, capture_output=True, timeout=150)
            assert occupied.returncode != 0 and not (unrelated / 'CyDSize.exe').exists(), (occupied.returncode, occupied.stdout, occupied.stderr)
            assert marker.read_text('utf-8') == 'Unrelated user data'
            run(release / f'CyDSize-{VERSION}-win-x64-setup.exe', '--silent', *options)
            check_installed(VERSION)
            launch(target, state)
            data = target / 'data'
            (data / 'preserve.txt').write_text('Destination test: preserve user data.', encoding='utf-8')
            saved = {str(p.relative_to(data)): digest(p) for p in data.rglob('*') if p.is_file()}
            command(local, 'uninstall', '--yes')
            wait(lambda: not (target / 'CyDSize.exe').exists(), 'uninstall application files')
            wait(lambda: not (target / '_cyinstall').exists(), 'deferred engine cleanup before reinstallation')
            assert not shortcut.exists() and registry() is None
            assert all(digest(data / name) == value for name, value in saved.items())
            run(release / f'CyDSize-{VERSION}-win-x64-setup.exe', '--silent', *options)
            check_installed(VERSION)
            assert all(digest(data / name) == value for name, value in saved.items())
            command(local, 'uninstall', '--yes')
            wait(lambda: not (target / 'CyDSize.exe').exists(), 'uninstall reinstalled application files')
            wait(lambda: not (target / '_cyinstall').exists(), 'deferred engine cleanup after reinstallation')
            assert all(digest(data / name) == value for name, value in saved.items())
            backup = work / (mode + '-data-backup')
            shutil.copytree(data, backup)
            assert data.resolve().is_relative_to(work.resolve())
            shutil.rmtree(data)  # Only the identified test data, already verified in the external backup.
            wait(lambda: not target.exists() or not any(target.iterdir()), 'empty destination after uninstall')
            run(baseline / f'CyDSize-{previous_version}-win-x64-setup.exe', '--silent', *options)
            check_installed(previous_version)
            shutil.copytree(backup, data, dirs_exist_ok=True)
            command(local, 'update', '--download-only', expected=102)
            command(local, 'update', '--apply')
            check_installed(VERSION)
            assert all(digest(data / name) == value for name, value in saved.items())
            launch(target, state)
            command(local, 'uninstall', '--yes')
            wait(lambda: not (target / '_cyinstall').exists(), 'deferred engine cleanup after update')
            assert registry() is None and not shortcut.exists() and (data / 'preserve.txt').read_text() == 'Destination test: preserve user data.'
            checks.append(mode + ': actual setup, canonical labels, startup, occupied-folder refusal, supported reinstall with data, ' + previous_version + '-to-' + VERSION + ' update at the same path and data-preserving uninstall')
            print('PASS:', checks[-1], flush=True)

        portable = work / 'portable'
        extract(release / f'CyDSize-{VERSION}-win-x64-portable.zip', portable)
        moved = work / 'Portable déplacée'
        shutil.move(portable, moved)
        portable_receipt = json.loads((moved / '_cyinstall/state/receipt.json').read_text(encoding='utf-8'))
        assert portable_receipt['install_dir'] == '.' and portable_receipt['paths']['data'] == 'data'
        command(moved / '_cyinstall/cyinstall.exe', 'verify')
        launch(moved, moved / '_cyinstall/state/startup.json')
        checks.append('Complete corrected portable: relative receipt, folder move, local engine verification and real application startup')
        print('PASS:', checks[-1], flush=True)
        (report / 'destinations-verification.json').write_text(json.dumps({'version': VERSION, 'checks': checks}, indent=2) + '\n', encoding='utf-8')
    except BaseException:
        print('Retained isolated test fixture:', work, flush=True)
        raise
    else:
        assert work.resolve().is_relative_to(report.resolve())
        shutil.rmtree(work)


if __name__ == '__main__':
    main()
