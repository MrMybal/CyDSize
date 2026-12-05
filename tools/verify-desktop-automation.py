"""Verify CLI and MCP against a live, hidden CyDSize window."""
import argparse
import ctypes
from ctypes import wintypes
import json
import os
from pathlib import Path
import shutil
import socket
import subprocess
import tempfile
import time
from urllib.request import Request, urlopen
from urllib.error import HTTPError

from build import ROOT

SDK_VERSION = '0.8.0'
PROBE = ROOT / 'build/native/test-tools/Release/cydsize-mcp-probe.exe'
SKIP_NATIVE_PROBE = False


def wait_for(condition, label, process):
    deadline = time.monotonic() + 60
    while time.monotonic() < deadline:
        if process.poll() is not None:
            raise AssertionError(f'Preview exited while waiting for {label}: {process.stderr.read()}')
        value = condition()
        if value:
            return value
        time.sleep(.04)
    raise AssertionError(f'Timed out waiting for {label}')


def check_discovery(url, token_required):
    address = url.removesuffix('/mcp')
    with urlopen(address + '/.well-known/cymcp', timeout=5) as response:
        assert response.status == 200 and response.headers['Cache-Control'] == 'no-store'
        assert json.load(response) == {'name': 'CyDSize', 'version': SDK_VERSION,
            'path': '/mcp', 'protocol': 'mcp', 'requiresToken': token_required}
    if SKIP_NATIVE_PROBE:
        return  # HTTP discovery and actual MCP requests are still exercised below.
    result = subprocess.run([PROBE, url], timeout=8, capture_output=True, text=True, check=True)
    info = json.loads(result.stdout)
    assert info['name'] == 'CyDSize' and info['version'] == SDK_VERSION, info
    if token_required:
        assert info['status'] == 'authentication_required' and info['advertised'], info
    else:
        assert info['status'] == 'active' and info['protocol'], info


def open_mcp(url, authorization=None):
    headers = {**(authorization or {}), 'Content-Type': 'application/json',
               'Accept': 'application/json, text/event-stream'}

    def rpc(method, params, identifier=None):
        request = {'jsonrpc': '2.0', 'method': method, 'params': params}
        if identifier is not None:
            request['id'] = identifier
        with urlopen(Request(url, json.dumps(request).encode(), headers), timeout=8) as response:
            if session := response.headers.get('Mcp-Session-Id'):
                headers['Mcp-Session-Id'] = session
            return json.load(response)['result'] if identifier is not None else None

    protocol = '2025-11-25'
    initialized = rpc('initialize', {'protocolVersion': protocol, 'capabilities': {},
        'clientInfo': {'name': 'desktop-fixture', 'version': '1'}}, 1)
    assert initialized['protocolVersion'] == protocol, initialized
    assert initialized['serverInfo'] == {'name': 'CyDSize', 'version': SDK_VERSION}, initialized
    headers['MCP-Protocol-Version'] = protocol
    rpc('notifications/initialized', {})

    def call(name, arguments, identifier):
        gateway = name in ('cy_tools_search', 'cy_tools_describe', 'cy_tools_call',
                           'cy_resources_read', 'cy_resources_grep', 'cy_tools_execute')
        reply = rpc('tools/call', {'name': name if gateway else 'cy_tools_call',
                    'arguments': arguments if gateway else {'name': name, 'arguments': arguments}}, identifier)
        assert not reply.get('isError'), reply
        return reply['structuredContent']

    return rpc, call


def check_hub(hub, workspace, url, token_required):
    workspace.mkdir()
    for _ in range(3):
        result = subprocess.run([hub, '--workspace', workspace, '--list'], cwd=workspace,
                                capture_output=True, encoding='utf-8', timeout=30, check=True)
        inventory = json.loads(result.stdout)
        matches = [item for item in inventory['servers']
                   if item.get('source') == 'Local TCP' and item.get('connection', {}).get('url') == url]
        if matches:
            break
        time.sleep(.2)
    assert len(matches) == 1, matches
    server = matches[0]
    assert server['name'] == 'CyDSize' and server['serverVersion'] == SDK_VERSION, server
    expected = 'authentication_required' if token_required else 'verified'
    assert server['status'] == expected, server
    print(f'PASS: CyMCPHub discovered CyDSize {SDK_VERSION} as {expected}.', flush=True)


def run(base, profile=None):
    token_required = profile in ('token_only', 'protected')
    controlled = profile in (None, 'local_controlled', 'protected')
    scan = base / 'Scan'
    folder = scan / 'Folder'
    folder.mkdir(parents=True)
    target = scan / 'target.txt'
    target.write_bytes(b'CyDSize fixture')
    (folder / 'inside.bin').write_bytes(b'123')
    other = base / 'Other'
    other.mkdir()
    history = base / 'history'
    history.mkdir()
    preferences = {'theme': 'navy'}
    if profile is not None:
        preferences['mcpAccessProfile'] = profile
    (history / 'preferences.json').write_text(json.dumps(preferences), encoding='utf-8')
    steps = base / 'steps.json'
    steps.write_text(json.dumps([
        {'target': 'desktop-decline', 'gate': 'decline'},
        {'target': 'desktop-approve', 'gate': 'approve'},
    ]), encoding='utf-8')
    renderer = ROOT / 'build/native/preview/Release/cydsize-ui-preview.exe'
    executable = ROOT / 'build/native/bin/Release/cydsize-cli.exe'
    arguments = [renderer, '--scan', scan, '--history-dir', history, '--capture', base / 'result.png',
                 '--capture-desktop']
    if controlled:
        arguments.extend(['--capture-input', steps])
    with subprocess.Popen(arguments,
                          stderr=subprocess.PIPE, encoding='utf-8') as process:
        try:
            connection_file = history / 'desktop-connection.json'

            def ready():
                try:
                    return json.loads(connection_file.read_text(encoding='utf-8'))
                except (OSError, ValueError):
                    return None

            connection = wait_for(ready, 'loopback service', process)
            assert connection['url'].startswith('http://127.0.0.1:') and connection['url'].endswith('/mcp')
            address = connection['url'].removesuffix('/mcp')
            assert ('headers' in connection) == token_required
            check_discovery(connection['url'], token_required)
            authorization = connection.get('headers', {})
            token = authorization.get('Authorization', '').removeprefix('Bearer ')
            args_file = base / 'parameters.json'

            def cli(*args, token=token, error=None):
                try:
                    result = subprocess.run([executable, '--connect', address, *args], timeout=60,
                                            capture_output=True, encoding='utf-8',
                                            env={**os.environ, 'CYMCP_TOKEN': token})
                except subprocess.TimeoutExpired as timeout:
                    print('CLI timeout:', args[:2], 'output:', timeout.stdout, 'diagnostic:', timeout.stderr, flush=True)
                    raise
                if error:
                    assert result.returncode == 1 and json.loads(result.stderr)['error']['code'] == error, result.stderr
                    return
                assert result.returncode == 0, result.stderr
                return json.loads(result.stdout)

            def invoke(name, arguments=None, error=None):
                args_file.write_text(json.dumps(arguments or {}), encoding='utf-8')
                return cli('invoke', name, '--params-file', args_file, error=error)

            if token_required:
                cli('describe', 'desktop_scan', token='a' * 32, error='AccessDenied')
                cli('describe', 'desktop_scan', token='', error='AccessDenied')
                for headers in ({}, {'Authorization': 'Bearer ' + 'a' * 32}):
                    try:
                        open_mcp(connection['url'], headers)
                    except HTTPError as error:
                        assert error.code == 401
                    else:
                        raise AssertionError('Protected MCP accepted an absent or invalid token')
            assert cli('describe', 'desktop_scan')['name'] == 'desktop_scan'
            rpc, mcp = open_mcp(connection['url'], authorization)
            assert 'cy_tools_search' in {tool['name'] for tool in rpc('tools/list', {}, 2)['tools']}
            found = mcp('cy_tools_search', {'category': 'desktop', 'query': 'Recycle Bin'}, 3)
            assert 'desktop.task_action' in {tool['name'] for tool in found['tools']}

            def scan_done():
                request = Request(address + '/v1', json.dumps({'method':'invoke','name':'desktop_state','arguments':{}}).encode(),
                                  {**authorization, 'Content-Type':'application/json'})
                with urlopen(request, timeout=10) as reply:
                    state = json.load(reply)
                return state if state['scan']['state'] == 'completed' and state['queue']['ready'] else None

            state = wait_for(scan_done, 'scan and queue', process)
            assert state['mcpAccessProfile'] == (profile or 'local_controlled'), state
            scan_id = state['scanId']
            assert state['scan']['files'] == 2, state
            items = invoke('desktop_items', {'kind': 'children', 'nodeId': 0, 'scanId': scan_id, 'limit': 1})
            second = invoke('desktop_items', {'kind': 'children', 'nodeId': 0, 'scanId': scan_id,
                                              'offset': items['nextOffset']})
            ids = {item['name']: item['id'] for item in items['items'] + second['items']}
            assert set(ids) == {'Folder', 'target.txt'}, ids

            mcp('desktop_settings', {'theme': 'violet', 'language': 'fr', 'view': 'folder', 'details': True}, 3)
            assert invoke('desktop_state')['settings']['theme'] == 'violet'
            assert invoke('desktop_navigate', {'action': 'page', 'page': 'options'})['page'] == 'options'
            assert invoke('desktop_navigate', {'action': 'open', 'nodeId': ids['Folder'],
                                               'scanId': scan_id})['folderId'] == ids['Folder']
            invoke('desktop_navigate', {'action': 'select', 'nodeIds': [], 'scanId': scan_id}, error='InvalidParameters')
            state = invoke('desktop_navigate', {'action': 'select', 'nodeId': ids['target.txt'], 'scanId': scan_id})
            assert state['selection'] == [ids['target.txt']], state

            invoke('desktop_task_action', {'action': 'pause'})
            recycle = {'action': 'recycle', 'nodeIds': [ids['target.txt']], 'scanId': scan_id}
            request = mcp('desktop_task_action', recycle, 4)
            if controlled:
                assert request['status'] == 'awaiting_confirmation'
                assert invoke('desktop_confirmation', {'requestId': request['requestId']}) == request
                assert invoke('desktop_tasks')['total'] == 0 and target.exists()
                (history / 'decline').touch()

                def outcome(request, status):
                    reply = invoke('desktop_confirmation', {'requestId': request['requestId']})
                    return reply if reply['status'] == status else None

                wait_for(lambda: outcome(request, 'declined'), 'declined confirmation', process)
                assert invoke('desktop_tasks')['total'] == 0 and target.exists()
                request = invoke('desktop_task_action', recycle)
                assert request['status'] == 'awaiting_confirmation'
                (history / 'approve').touch()
                completed = wait_for(lambda: outcome(request, 'completed'), 'approved confirmation', process)
                task_ids = completed['result']['queuedTaskIds']
                invoke('scan_directory', {'path': str(scan), 'maxNodes': 1000}, error='AccessDenied')
            else:
                task_ids = request['queuedTaskIds']
                invoke('desktop_action', {'action': 'export_json', 'scanId': scan_id}, error='InvalidParameters')
                job = invoke('scan_directory', {'path': str(scan), 'maxNodes': 1000})
                assert job['outputs']['summary']['fileCount'] == 2, job
                reports = base / 'reports'
                result = invoke('cy_export_job', {'jobId': job['jobId'], 'destination': str(reports)})
                assert Path(result['file']).is_file() and Path(result['csv']).is_file(), result
                assert invoke('cy_finish_task', {'jobId': job['jobId']})['finished']
            assert len(task_ids) == 1
            tasks = invoke('desktop_tasks')
            assert tasks['paused'] and tasks['items'][0]['taskId'] == task_ids[0] and target.exists(), tasks
            assert invoke('desktop_task_action', {'action': 'cancel', 'taskIds': task_ids})['cancelledTasks'] == 1

            changed = invoke('desktop_scan', {'action': 'start', 'path': str(other), 'showExplorer': False})
            assert changed['scanId'] != scan_id
            invoke('desktop_navigate', {'action': 'select', 'nodeId': ids['target.txt'], 'scanId': scan_id},
                   error='StaleScan')
            invoke('desktop_task_action', recycle, error='StaleScan')
            assert target.exists()
            (history / 'desktop-stop').touch()
            assert process.wait(timeout=15) == 0, process.stderr.read()
            diagnostics = json.loads((history / 'capture-diagnostics.json').read_text(encoding='utf-8'))
            assert diagnostics['theme'] == 'violet' and diagnostics['inputSteps'] == (2 if controlled else 0), diagnostics
        finally:
            if process.poll() is None:
                process.terminate()
                process.wait(timeout=10)


def close_release(process):
    if process.poll() is not None:
        return
    user32 = ctypes.WinDLL('user32')
    callback = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    user32.EnumWindows.argtypes = [callback, wintypes.LPARAM]
    user32.GetWindowThreadProcessId.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]
    user32.PostMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]

    @callback
    def close_window(window, _):
        owner = wintypes.DWORD()
        user32.GetWindowThreadProcessId(window, ctypes.byref(owner))
        if owner.value == process.pid:
            user32.PostMessageW(window, 0x0010, 0, 0)  # WM_CLOSE
        return True

    user32.EnumWindows(close_window, 0)
    try:
        process.wait(timeout=20)
    except subprocess.TimeoutExpired:
        process.terminate()
        process.wait(timeout=30)


def run_release(base, profile=None, hub=None):
    base.mkdir()
    production = ROOT / 'build/native/bin/Release'
    app = Path(shutil.copy2(production / 'CyDSize.exe', base))
    (base / 'data').mkdir()
    if profile:
        (base / 'data/preferences.json').write_text(json.dumps({'mcpAccessProfile': profile}), encoding='utf-8')
    scan = base / 'scan'
    scan.mkdir()
    (scan / 'sample.txt').write_text('sample', encoding='utf-8')
    with socket.socket() as reservation:
        reservation.bind(('127.0.0.1', 0))
        port = reservation.getsockname()[1]
    url = f'http://127.0.0.1:{port}'
    startup = subprocess.STARTUPINFO()
    startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    startup.wShowWindow = subprocess.SW_HIDE
    args = [app, '--desktop-mcp-port', str(port), '--scan', scan]
    invoker = False
    try:
        process = subprocess.Popen(args, startupinfo=startup)
    except OSError as error:
        if error.winerror != 740:
            raise
        # Run the unchanged Release binary using the test runner's existing token.
        process = subprocess.Popen(args, startupinfo=startup, env={**os.environ, '__COMPAT_LAYER': 'RunAsInvoker'})
        invoker = True

    def post(endpoint, payload, expected=200):
        request = Request(url + endpoint, json.dumps(payload).encode(), {
            'Content-Type': 'application/json', 'Accept': 'application/json, text/event-stream',
        })
        try:
            with urlopen(request, timeout=3) as reply:
                assert reply.status == expected
                return json.load(reply)
        except HTTPError as error:
            if expected != 200 and error.code == expected:
                return True
            raise

    def invoke(name, arguments=None):
        return post('/v1', {'method': 'invoke', 'name': name, 'arguments': arguments or {}})

    try:
        def ready():
            try:
                with urlopen(url + '/health', timeout=2) as reply:
                    return reply.status == 200
            except OSError:
                return False

        wait_for(ready, 'Release MCP listener', process)
        check_discovery(url + '/mcp', profile == 'protected')
        if hub:
            check_hub(hub, base / 'hub', url + '/mcp', profile == 'protected')
        if profile == 'protected':
            assert post('/v1', {'method': 'describe'}, expected=401)
            assert post('/mcp', {'jsonrpc': '2.0', 'id': 1, 'method': 'initialize', 'params': {
                'protocolVersion': '2025-11-25', 'capabilities': {}, 'clientInfo': {'name': 'test', 'version': '1'},
            }}, expected=401)
        else:
            def completed_scan():
                state = invoke('desktop_state')
                return state if state['scan']['state'] == 'completed' else None

            state = wait_for(completed_scan, 'Release window scan', process)
            assert state['mcpAccessProfile'] == (profile or 'local_controlled') and state['scan']['files'] == 1, state
            _, mcp = open_mcp(url + '/mcp')
            assert mcp('desktop_state', {}, 2)['scanId'] == state['scanId']
            assert mcp('desktop_settings', {'theme': 'violet'}, 3)['settings']['theme'] == 'violet'
            assert invoke('desktop_state')['settings']['theme'] == 'violet'
            path = base / 'report.json'
            result = invoke('desktop_action', {'action': 'export_json', 'scanId': state['scanId'], 'path': str(path)})
            if profile != 'free':
                assert result['status'] == 'awaiting_confirmation' and not path.exists(), result
                assert invoke('desktop_confirmation', {'requestId': result['requestId']}) == result
                return invoker
            assert Path(result['path']) == path and json.loads(path.read_text('utf-8'))['fileCount'] == 1, result
            config = base / 'saved.json'
            assert Path(invoke('desktop_action', {'action': 'save_configuration', 'path': str(config)})['path']) == config
            config.write_text(json.dumps({**json.loads(config.read_text()), 'threads': 3}), encoding='utf-8')
            invoke('desktop_action', {'action': 'load_configuration', 'path': str(config)})
            saved = json.loads((base / 'data/preferences.json').read_text('utf-8'))
            assert saved['mcpAccessProfile'] == 'free' and saved['theme'] == 'violet' and saved['threads'] == 3, saved
    finally:
        close_release(process)
    return invoker


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--hub', type=Path, help='CyMCPHubMcp.exe to test automatic local discovery')
    parser.add_argument('--skip-native-probe', action='store_true', help='Exercise HTTP/CLI/MCP without the optional SDK probe executable')
    options = parser.parse_args()
    SKIP_NATIVE_PROBE = options.skip_native_probe
    hub = options.hub.resolve(strict=True) if options.hub else None
    output = ROOT / 'artifacts'
    output.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='desktop-automation-', dir=output) as temporary:
        base = Path(temporary)
        for profile in (None, 'free', 'local_controlled', 'token_only', 'protected'):
            run(base / (profile or 'legacy'), profile)
        invoker = run_release(base / 'release-local-controlled', hub=hub)
        invoker |= run_release(base / 'release-free', 'free')
        invoker |= run_release(base / 'release-protected', 'protected', hub)
    print('PASS: public discovery' + ('' if SKIP_NATIVE_PROBE else ' and the SDK probe') + ' for all four profiles, legacy preferences, CLI, MCP, validation and exports.')
    if SKIP_NATIVE_PROBE:
        print('LIMIT: the optional native SDK probe was skipped; HTTP discovery and the actual MCP transport were tested.')
    print('PASS: Release defaulted to Local controlled with confirmation, accepted Free writes and returned HTTP 401 for Protected.'
          + (' The Release executable used the test runner token.' if invoker else ''))
