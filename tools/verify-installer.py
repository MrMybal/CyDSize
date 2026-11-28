"""Exercise real CyDSize setups and managed portables in isolated GitHub-mode fixtures."""
import argparse
import contextlib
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
import zipfile

ROOT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--cyinstall', required=True, type=Path)
parser.add_argument('--release', required=True, type=Path)
args = parser.parse_args()
ENGINE = args.cyinstall.resolve(strict=True)
RELEASE = args.release.resolve(strict=True)
runpy.run_path(str(ROOT/'tools/release-installer.py'))['verify_engine'](ENGINE)
VERSION = json.loads((RELEASE/'update.json').read_text())['version']
PREFIX = f'CyDSize-{VERSION}-win-x64'
REPORT = ROOT/'artifacts'/f'release-{VERSION}'
REPORT.mkdir(parents=True, exist_ok=True)
checks = []
environment = {k:v for k,v in os.environ.items() if k not in ('CYINSTALLER_SIGNING_KEY','CYINSTALLER_ROTATE_FROM_KEY')}
environment.update(CYI_TEST_NO_ELEVATION='1', __COMPAT_LAYER='RunAsInvoker')
user32 = ctypes.WinDLL('user32', use_last_error=True)
user32.GetWindowThreadProcessId.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]
user32.PostMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
user32.ShowWindow.argtypes = [wintypes.HWND, ctypes.c_int]
CALLBACK = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
user32.EnumWindows.argtypes = [CALLBACK, wintypes.LPARAM]
kernel32 = ctypes.WinDLL('kernel32', use_last_error=True)
kernel32.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
kernel32.OpenProcess.restype = wintypes.HANDLE
kernel32.WaitForSingleObject.argtypes = [wintypes.HANDLE, wintypes.DWORD]
kernel32.CloseHandle.argtypes = [wintypes.HANDLE]


def run(exe, *parts, expected=0, timeout=100):
    result = subprocess.run([str(exe), *map(str, parts)], env=environment,
                            capture_output=True, text=True, encoding='utf-8', errors='replace', timeout=timeout)
    assert result.returncode == expected, (Path(exe).name, parts, result.returncode, result.stdout, result.stderr)
    events = []
    for line in result.stdout.splitlines():
        try: event = json.loads(line)
        except ValueError: continue
        if event.get('type') == 'result': events.append(event)
    return events[-1] if events else {}


def engine(exe, *parts, expected=0):
    return run(exe, '--json', *parts, expected=expected, timeout=300 if parts and parts[0]=='release' else 150)


def wait(probe, label, seconds=150):
    deadline = time.monotonic()+seconds
    while time.monotonic()<deadline:
        value = probe()
        if value: return value
        time.sleep(.15)
    raise AssertionError('Timed out: '+label)


def extract(archive, destination):
    destination.mkdir(parents=True)
    with zipfile.ZipFile(archive) as package:
        assert package.testzip() is None
        for item in package.infolist():
            assert (destination/item.filename).resolve().is_relative_to(destination.resolve())
        package.extractall(destination)


def hashes(directory):
    return {str(p.relative_to(directory)):hashlib.sha256(p.read_bytes()).hexdigest()
            for p in directory.rglob('*') if p.is_file()}


def process_windows(pid, message=None):
    found = []
    @CALLBACK
    def visit(window, _):
        owner = wintypes.DWORD()
        user32.GetWindowThreadProcessId(window, ctypes.byref(owner))
        if owner.value == pid:
            found.append(window)
            if message is not None: user32.PostMessageW(window, message, 0, 0)
            else: user32.ShowWindow(window, 0)
        return True
    user32.EnumWindows(visit, 0)
    return found


def close(pid):
    assert process_windows(pid, 0x10), f'No normal-close window for PID {pid}'


def processes(directory, name='CyDSize.exe'):
    # Inspect only test copies. Credentials never enter process arguments.
    script = f"Get-CimInstance Win32_Process -Filter \"Name = '{name}'\" | Select-Object ProcessId,ExecutablePath,CommandLine | ConvertTo-Json -Compress"
    result = subprocess.run(['powershell','-NoProfile','-Command',"[Console]::OutputEncoding = [Text.UTF8Encoding]::new($false); "+script], capture_output=True, text=True, encoding='utf-8', check=True)
    values = json.loads(result.stdout) if result.stdout.strip() else []
    if isinstance(values, dict): values = [values]
    target = str(directory/name).lower()
    return [p for p in values if (p.get('ExecutablePath') or '').lower() == target]


def start_app(directory):
    with socket.socket() as channel:
        channel.bind(('127.0.0.1',0)); port = channel.getsockname()[1]
    data = directory/'data';data.mkdir(exist_ok=True)
    prefs = data/'preferences.json'
    value = json.loads(prefs.read_text()) if prefs.exists() else {}
    value.update(language='fr', theme='violet', mcpAccessProfile='free')
    prefs.write_text(json.dumps(value))
    startup = subprocess.STARTUPINFO(); startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW; startup.wShowWindow = 0
    app = subprocess.Popen([str(directory/'CyDSize.exe'),'--desktop-mcp-port',str(port)], env=environment, startupinfo=startup)
    def invoke(operation, arguments=None):
        request = Request(f'http://127.0.0.1:{port}/v1', json.dumps({'method':'invoke','name':operation,'arguments':arguments or {}}).encode(),
                          {'Content-Type':'application/json'})
        with urlopen(request, timeout=3) as response: return json.load(response)
    def ready():
        if app.poll() is not None: raise AssertionError('CyDSize startup failed: '+str(app.returncode))
        try: return invoke('desktop_state')
        except OSError: return None
    wait(ready, 'real CyDSize window and desktop service')
    return app, invoke


def seed(directory):
    data = directory/'data';(data/'assistant/conversations').mkdir(parents=True,exist_ok=True)
    (data/'preferences.json').write_text(json.dumps({'language':'fr','theme':'violet','mcpAccessProfile':'free'}))
    (data/'assistant/conversations/fixture.txt').write_text('Keep this test conversation. Épreuve.',encoding='utf-8')


def preserved(directory):
    prefs = json.loads((directory/'data/preferences.json').read_text())
    assert prefs['language']=='fr' and prefs['theme']=='violet'
    assert (directory/'data/assistant/conversations/fixture.txt').read_text(encoding='utf-8')=='Keep this test conversation. Épreuve.'


def receipt(directory, portable):
    if portable: return json.loads((directory/'_cyinstall/state/receipt.json').read_text())
    path = Path(environment['CYI_SANDBOX'])/'LocalAppData/CyInstaller/apps/mrmybal.cydsize/receipt.json'
    return json.loads(path.read_text())


def close_test_processes(work):
    script="Get-CimInstance Win32_Process | Where-Object { $_.Name -in @('CyDSize.exe','cyinstall-ui.exe') } | Select-Object ProcessId,ExecutablePath,CommandLine | ConvertTo-Json -Compress"
    result=subprocess.run(['powershell','-NoProfile','-Command',"[Console]::OutputEncoding = [Text.UTF8Encoding]::new($false); "+script],capture_output=True,text=True,encoding='utf-8')
    values=json.loads(result.stdout) if result.stdout.strip() else []
    if isinstance(values,dict):values=[values]
    own=[p for p in values if (p.get('ExecutablePath') or '').lower().startswith(str(work).lower()+'\\')]
    pids={p['ProcessId'] for p in own}
    own += [p for p in values if p not in own and any('--wait-pid '+str(pid) in (p.get('CommandLine') or '') for pid in pids)]
    for process in own:process_windows(process['ProcessId'],0x10)
    for process in own:
        handle=kernel32.OpenProcess(0x100000,False,process['ProcessId'])
        if handle:
            kernel32.WaitForSingleObject(handle,25000)
            kernel32.CloseHandle(handle)


@contextlib.contextmanager
def test_workspace():
    path=Path(tempfile.mkdtemp(prefix='cydsize-release-test-',dir=REPORT)).resolve()
    assert path.is_relative_to(REPORT.resolve())
    try:yield str(path)
    except BaseException:
        print('Retained isolated failure fixture:',path,flush=True)
        raise
    else:
        assert path.is_relative_to(REPORT.resolve()) and path.name.startswith('cydsize-release-test-')
        shutil.rmtree(path)


with test_workspace() as temporary, contextlib.ExitStack() as cleanup:
    work = Path(temporary).resolve()
    cleanup.callback(close_test_processes,work)
    environment.update(CYI_SANDBOX=str(work/'production-sandbox'), CYI_RELEASES_DIR=str(work/'production-mirror'))
    installed_new = work/'production-installed'
    run(RELEASE/(PREFIX+'-setup.exe'), '--silent', '--dir', installed_new)
    assert not (installed_new/'data/preferences.json').exists()
    engine(installed_new/'_cyinstall/cyinstall.exe','verify')
    assert receipt(installed_new,False)['signing']=={'mode':'github'}
    user_portable = work/'production-portable'
    extract(RELEASE/(PREFIX+'-portable.zip'), user_portable)
    assert (user_portable/'CyInstallerUpdate.exe').is_file()
    assert receipt(user_portable,True)['install_dir']=='.'
    assert receipt(user_portable,True)['paths']['data']=='data'
    engine(user_portable/'_cyinstall/cyinstall.exe','verify')
    for edition in (installed_new,user_portable):
        cli = subprocess.check_output([str(edition/'cydsize-cli.exe'),'--help'], text=True)
        assert ('CyDSize '+VERSION) in cli
    checks.append('Actual production offline setup and complete portable: integrity, local engine/receipt, GitHub mode, correct CLI version and no personal data')
    print('PASS:',checks[-1],flush=True)

    # A real preceding application binary, regenerated as an unpublished GitHub-mode test baseline.
    environment.update(CYI_SANDBOX=str(work/'upgrade-sandbox'), CYI_RELEASES_DIR=str(work/'releases'))
    mirror = Path(environment['CYI_RELEASES_DIR'])/'MrMybal/CyDSize'
    baseline_payload = work/'baseline-payload'
    extract(ROOT/'dist/installer/v0.2.10/CyDSize-0.2.10-win-x64.zip', baseline_payload)
    project = work/'project';(project/'assets').mkdir(parents=True)
    shutil.copy2(RELEASE/'cyinstaller.json',project/'cyinstaller.json')
    shutil.copy2(ROOT/'resources/cydsize.ico',project/'assets/cydsize.ico')
    shutil.copy2(ROOT/'LICENSE',project/'LICENSE')
    (project/'CHANGELOG.md').write_text('## [0.2.10]\n\n- Isolated preceding application binary.\n')
    base = mirror/'v0.2.10'
    engine(ENGINE,'release','--manifest',project/'cyinstaller.json','--changelog',project/'CHANGELOG.md',
           '--app-dir',baseline_payload,'--platform','win-x64','--version','0.2.10','--out',base,'--no-websetup')
    installed = work/'installed-baseline'
    run(base/'CyDSize-0.2.10-win-x64-setup.exe','--silent','--dir',installed)
    copy_a, copy_b = work/'portable-A', work/'portable-B'
    for directory in (copy_a,copy_b): extract(base/'CyDSize-0.2.10-win-x64-portable.zip',directory)
    for directory in (installed,copy_a,copy_b): seed(directory)
    protected_installed, protected_b = hashes(installed), hashes(copy_b)
    moved = work/'Portable déplacée';shutil.move(copy_a,moved);copy_a=moved
    local_engine = copy_a/'_cyinstall/cyinstall.exe'
    engine(local_engine,'verify')
    next_release = mirror/('v'+VERSION)
    shutil.copytree(RELEASE,next_release)
    payload = next(next_release.glob('*-portable-payload.zip'))
    original = payload.read_bytes();payload.write_bytes(original+b'altered')
    engine(local_engine,'update','--download-only',expected=4)
    assert receipt(copy_a,True)['version']=='0.2.10'
    payload.write_bytes(original)
    engine(local_engine,'check',expected=100)
    engine(local_engine,'update','--download-only',expected=102)
    app, invoke = start_app(copy_a)
    update = subprocess.Popen([str(local_engine),'--json','update','--apply','--wait-pid',str(app.pid),'--relaunch'],env=environment,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
    time.sleep(.5);close(app.pid);assert app.wait(timeout=20)==0
    stdout,stderr = update.communicate(timeout=90)
    assert update.returncode==0,(stdout,stderr)
    relaunched = wait(lambda:processes(copy_a),'portable relaunch')[0]
    assert '--cy-updated-from' in relaunched['CommandLine'] and '0.2.10' in relaunched['CommandLine']
    wait(lambda:not (copy_a/'_cyinstall/state/startup.json').exists(),'portable startup confirmation')
    close(relaunched['ProcessId']);wait(lambda:not processes(copy_a),'normal portable close')
    assert receipt(copy_a,True)['version']==VERSION
    preserved(copy_a)
    assert hashes(installed)==protected_installed and hashes(copy_b)==protected_b
    moved_again=work/'Portable moved again';shutil.move(copy_a,moved_again);copy_a=moved_again
    local_engine=copy_a/'_cyinstall/cyinstall.exe'
    engine(local_engine,'rollback');engine(local_engine,'verify');preserved(copy_a)
    assert receipt(copy_a,True)['version']=='0.2.10'
    checks.append('Portable 0.2.10 to '+VERSION+': moved folder, altered payload refused, verified download/apply, normal close/relaunch with --cy-updated-from, application startup confirmation, preserved data, installed/second-copy isolation and rollback after another move')
    print('PASS:',checks[-1],flush=True)

    installed_engine=installed/'_cyinstall/cyinstall.exe'
    engine(installed_engine,'update','--download-only',expected=102)
    app,_ = start_app(installed)
    with socket.socket() as channel:
        channel.bind(('127.0.0.1',0));relaunch_port=channel.getsockname()[1]
    update=subprocess.Popen([str(installed_engine),'--json','update','--apply','--wait-pid',str(app.pid),'--relaunch','--relaunch-args',f'--desktop-mcp-port {relaunch_port}'],env=environment,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
    time.sleep(.5);close(app.pid);assert app.wait(timeout=20)==0
    stdout,stderr=update.communicate(timeout=90);assert update.returncode==0,(stdout,stderr)
    relaunched=wait(lambda:processes(installed),'installed relaunch')[0]
    assert '--cy-updated-from' in relaunched['CommandLine']
    state=Path(environment['CYI_SANDBOX'])/'LocalAppData/CyInstaller/apps/mrmybal.cydsize'
    try:
        wait(lambda:not (state/'startup.json').exists(),'installed application startup confirmation')
    except AssertionError:
        request=Request(f'http://127.0.0.1:{relaunch_port}/v1',json.dumps({'method':'invoke','name':'desktop_state','arguments':{}}).encode(),{'Content-Type':'application/json'})
        with urlopen(request,timeout=5) as reply:print('Installed startup diagnostics:',json.load(reply),flush=True)
        raise
    close(relaunched['ProcessId']);wait(lambda:not processes(installed),'normal installed close')
    engine(installed_engine,'verify');preserved(installed)
    assert receipt(installed,False)['version']==VERSION
    engine(installed_engine,'rollback');engine(installed_engine,'verify');preserved(installed)
    assert receipt(installed,False)['version']=='0.2.10'
    checks.append('Installed 0.2.10 to '+VERSION+': same local engine, verified update, normal close/relaunch, application startup confirmation, data preservation and rollback')
    print('PASS:',checks[-1],flush=True)

    # Verify the application's real shared Options/automation handler, then postpone by closing its updater.
    environment.update(CYI_SANDBOX=str(work/'production-sandbox'),CYI_RELEASES_DIR=str(work/'production-mirror'))
    production_mirror=Path(environment['CYI_RELEASES_DIR'])/'MrMybal/CyDSize'/('v'+VERSION)
    shutil.copytree(RELEASE,production_mirror)
    seed(user_portable)
    app,invoke=start_app(user_portable)
    wait(lambda:invoke('desktop_action',{'action':'check_updates'}).get('opened'),'CyDSize update-window handoff')
    def updater_process():
        script="Get-CimInstance Win32_Process -Filter \"Name = 'cyinstall-ui.exe'\" | Select-Object ProcessId,ExecutablePath,CommandLine | ConvertTo-Json -Compress"
        result=subprocess.run(['powershell','-NoProfile','-Command',"[Console]::OutputEncoding = [Text.UTF8Encoding]::new($false); "+script],capture_output=True,text=True,encoding='utf-8',check=True)
        value=json.loads(result.stdout) if result.stdout.strip() else []
        if isinstance(value,dict):value=[value]
        return next((p for p in value if '--wait-pid '+str(app.pid) in (p.get('CommandLine') or '') and process_windows(p['ProcessId'])),None)
    updater=wait(updater_process,'real CyInstaller update window')
    wait(lambda:process_windows(updater['ProcessId']),'updater window')
    close(updater['ProcessId']);time.sleep(.5)
    assert app.poll() is None
    close(app.pid);assert app.wait(timeout=20)==0;preserved(user_portable)
    checks.append('Actual CyDSize Options/automation update handler opens its own CyInstaller UI; postponing keeps CyDSize running, then normal close preserves settings')
    print('PASS:',checks[-1],flush=True)

    # Startup recovery remains available without accepting an unconfirmed version.
    environment.update(CYI_SANDBOX=str(work/'upgrade-sandbox'),CYI_RELEASES_DIR=str(work/'releases'))
    engine(installed_engine,'config','set','skipped_versions','')
    engine(installed_engine,'update')
    for _ in range(3):engine(installed_engine,'startup')
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    app=subprocess.Popen([str(installed/'CyDSize.exe')],env=environment,startupinfo=startup)
    recovery=wait(updater_process,'application startup code-103 recovery handoff')
    assert 'startup' in recovery['CommandLine']
    assert app.wait(timeout=20)==0
    close(recovery['ProcessId'])
    engine(installed_engine,'rollback');preserved(installed)
    assert receipt(installed,False)['version']=='0.2.10'
    checks.append('Unconfirmed startup triggers the real application code-103 handoff and normal close; recovery supports rollback without losing data')
    print('PASS:',checks[-1],flush=True)

    # Existing locally distributed signed setups keep their policy: no unsigned downgrade bridge.
    environment.update(CYI_SANDBOX=str(work/'old-signed-sandbox'))
    old_release=ROOT/'dist/installer/v0.2.10'
    old_setup=old_release/'CyDSize-0.2.10-win-x64-setup.exe'
    sums={name.lstrip(' *'):digest for digest,name in (line.split(None,1) for line in (old_release/'SHA256SUMS.txt').read_text().splitlines() if line.strip())}
    assert hashlib.sha256(old_setup.read_bytes()).hexdigest()==sums[old_setup.name]
    signed_copy=work/'old-signed-install'
    run(old_setup,'--silent','--dir',signed_copy)
    seed(signed_copy)
    previous=receipt(signed_copy,False)
    assert previous.get('publisher_key','').startswith('ed25519:') or previous.get('signing',{}).get('mode')=='ed25519'
    before=hashes(signed_copy)
    result=subprocess.run([str(signed_copy/'_cyinstall/cyinstall.exe'),'--json','update','--download-only'],env=environment,capture_output=True,text=True)
    # Earlier engines fetch the required signature before reading the new policy.
    # A missing signature is therefore reported as NETWORK_ERROR, still failing closed.
    missing_signature = result.returncode == 5 and any(
        event.get('error') == 'NETWORK_ERROR' and '404' in event.get('message','')
        and 'update.json.sig' in event.get('message','')
        for event in (json.loads(line) for line in result.stdout.splitlines() if line.startswith('{')))
    assert result.returncode in (2,4) or missing_signature,(result.returncode,result.stdout,result.stderr)
    assert receipt(signed_copy,False)['version']=='0.2.10' and hashes(signed_copy)==before
    checks.append('Actual earlier local Ed25519 setup refuses the GitHub-mode update and leaves its application/data/trust intact')
    print('PASS:',checks[-1],flush=True)

(REPORT/'verification.json').write_text(json.dumps({'version':VERSION,'verification_mode':'github','checks':checks},indent=2)+'\n')
print('PASS: real distributions and update integration; no signing key generated or used.')
