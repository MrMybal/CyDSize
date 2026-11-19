"""Verify CLI and MCP against a live, hidden CyDSize window."""
import json
import os
from pathlib import Path
import subprocess
import tempfile
import time
from urllib.request import Request, urlopen

from build import ROOT


def wait_for(condition, label, process):
    deadline = time.monotonic() + 12
    while time.monotonic() < deadline:
        if process.poll() is not None:
            raise AssertionError(f'Preview exited while waiting for {label}: {process.stderr.read()}')
        value = condition()
        if value:
            return value
        time.sleep(.04)
    raise AssertionError(f'Timed out waiting for {label}')


def run(base):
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
    steps = base / 'steps.json'
    steps.write_text(json.dumps([
        {'target': 'desktop-decline', 'gate': 'decline'},
        {'target': 'desktop-approve', 'gate': 'approve'},
    ]), encoding='utf-8')
    renderer = ROOT / 'build/native/preview/Release/cydsize-ui-preview.exe'
    executable = ROOT / 'build/native/bin/Release/cydsize-cli.exe'
    with subprocess.Popen([renderer, '--scan', scan, '--history-dir', history, '--capture', base / 'result.png',
                           '--capture-desktop', '--capture-input', steps],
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
            address = connection['url'].removesuffix('/mcp') + '/v1'
            token = connection['headers']['Authorization'].removeprefix('Bearer ')
            args_file = base / 'parameters.json'

            def cli(*args, token=token, error=None):
                result = subprocess.run([executable, '--connect', address, *args], timeout=10,
                                        capture_output=True, encoding='utf-8',
                                        env={**os.environ, 'CYMCP_TOKEN': token})
                if error:
                    assert result.returncode == 1 and json.loads(result.stderr)['error']['code'] == error, result.stderr
                    return
                assert result.returncode == 0, result.stderr
                return json.loads(result.stdout)

            def invoke(name, arguments=None, error=None):
                args_file.write_text(json.dumps(arguments or {}), encoding='utf-8')
                return cli('invoke', name, '--params-file', args_file, error=error)

            cli('describe', 'desktop_scan', token='a' * 32, error='AccessDenied')
            cli('describe', 'desktop_scan', token='', error='AccessDenied')
            assert cli('describe', 'desktop_scan')['name'] == 'desktop_scan'
            headers = {**connection['headers'], 'Content-Type': 'application/json',
                       'Accept': 'application/json, text/event-stream'}

            def rpc(method, params, identifier=None):
                request = {'jsonrpc': '2.0', 'method': method, 'params': params}
                if identifier is not None:
                    request['id'] = identifier
                with urlopen(Request(connection['url'], json.dumps(request).encode(), headers), timeout=8) as reply:
                    if session := reply.headers.get('Mcp-Session-Id'):
                        headers['Mcp-Session-Id'] = session
                    return json.loads(reply.read())['result'] if identifier is not None else None

            protocol = '2025-11-25'
            assert rpc('initialize', {'protocolVersion': protocol, 'capabilities': {},
                'clientInfo': {'name': 'desktop-fixture', 'version': '1'}}, 1)['protocolVersion'] == protocol
            headers['MCP-Protocol-Version'] = protocol
            rpc('notifications/initialized', {})
            assert 'desktop_task_action' in {tool['name'] for tool in rpc('tools/list', {}, 2)['tools']}

            def mcp(name, arguments, identifier):
                reply = rpc('tools/call', {'name': name, 'arguments': arguments}, identifier)
                assert not reply.get('isError'), reply
                return reply['structuredContent']

            def scan_done():
                state = invoke('desktop_state')
                return state if state['scan']['state'] == 'completed' and state['queue']['ready'] else None

            state = wait_for(scan_done, 'scan and queue', process)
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
            assert len(task_ids) == 1, completed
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
            assert diagnostics['theme'] == 'violet' and diagnostics['inputSteps'] == 2, diagnostics
        finally:
            if process.poll() is None:
                process.terminate()
                process.wait(timeout=10)


if __name__ == '__main__':
    output = ROOT / 'artifacts'
    output.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='desktop-automation-', dir=output) as temporary:
        run(Path(temporary))
    print('PASS: authenticated CLI and MCP shared the live window, checked scan IDs and required local approval.')
