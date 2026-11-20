"""Exercise native SDK parity and the actual MCP stdio transport."""
from contextlib import closing
import queue
import threading
import time
import sqlite3
import uuid
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from urllib.request import Request, urlopen
from unittest.mock import patch

ROOT = Path(os.environ.get('CYDSIZE_TEST_ROOT', Path(__file__).resolve().parents[1]))
sys.path.insert(0, str(ROOT / 'sdk/python'))
sys.path.insert(0, str(ROOT / 'app'))
from cydsize import Client, ScanError


class IntegrationTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix='cydsize-integration-')
        self.base = Path(self.temp.name)
        self.input = self.base / 'entrée 日本語'
        self.input.mkdir()
        (self.input / 'video.bin').write_bytes(b'x' * 4096)
        (self.input / 'résumé.txt').write_bytes(b'y' * 37)
        (self.input / 'Empty').mkdir()
        self.client = Client()

    def tearDown(self):
        self.temp.cleanup()

    def test_python_sdk_and_exports(self):
        report = self.base / 'report.json'
        csv = self.base / 'report.csv'
        result = self.client.scan(self.input, threads=4, limit=1, json_output=report, csv_output=csv)
        self.assertEqual(result['totalBytes'], 4133)
        self.assertEqual(result['fileCount'], 2)
        self.assertFalse(result['partial'])
        self.assertEqual(len(result['largestFiles']), 1)
        self.assertEqual(json.loads(report.read_text('utf-8')), result)
        self.assertIn('résumé.txt', csv.read_text('utf-8-sig'))
        limited = self.client.scan(self.input, max_nodes=1)
        self.assertEqual(limited['state'], 'limited')
        self.assertTrue(limited['partial'])
        with self.assertRaises(ValueError):
            self.client.scan(self.input, threads=0)
        self.assertTrue(any(d['path'].endswith('\\') for d in self.client.drives()))

    def test_overlapping_exports_preserve_the_destination(self):
        report = self.base / 'report.json'
        with self.assertRaises(ScanError):
            self.client.scan(self.input, json_output=report, csv_output=report)
        self.assertFalse(report.exists())
        report.write_bytes(b'original report')
        alias = self.base / 'other.csv'
        os.link(report, alias)
        with self.assertRaises(ScanError):
            self.client.scan(self.input, json_output=report, csv_output=alias)
        self.assertEqual(report.read_bytes(), b'original report')

    def test_unrepresentable_root_returns_utf8_json_error(self):
        root = self.base / ('folder-' + chr(0xD800))
        root.mkdir()
        failed = subprocess.run([self.client.executable, 'scan', root], capture_output=True, timeout=5)
        self.assertEqual(failed.returncode, 1)
        self.assertTrue(json.loads(failed.stderr.decode('utf-8'))['error'])

    def test_sdk_cancellation_stops_owned_process(self):
        def cancelled():
            raise InterruptedError('Test cancellation')
        with self.assertRaises(InterruptedError):
            self.client.scan(self.input, check_cancelled=cancelled)

    def test_sdk_delivers_live_progress_while_draining_stdout(self):
        acknowledgement = self.base / 'progress-received'
        # The child cannot finish until the callback acknowledges its progress.
        script = """
import json, pathlib, sys, time
sys.stdout.write(' ' * 131072)
sys.stdout.flush()
print(json.dumps({'files': 3, 'bytes': 41}), file=sys.stderr, flush=True)
deadline = time.monotonic() + 5
while not pathlib.Path(sys.argv[1]).exists():
    if time.monotonic() >= deadline: sys.exit(1)
    time.sleep(.01)
print('{}')
"""
        popen = subprocess.Popen
        def start_child(_args, **options):
            return popen([sys.executable, '-c', script, str(acknowledgement)], **options)
        updates = []
        def received(value):
            updates.append(value)
            acknowledgement.touch()
        with patch('cydsize.subprocess.Popen', side_effect=start_child):
            self.assertEqual(self.client.scan(self.input, on_progress=received), {})
        self.assertEqual(updates, [{'files': 3, 'bytes': 41}])

    def invoke(self, name, arguments, *, flags=(), store='jobs-store', status=0):
        args = self.base / 'args.json'
        args.write_text(json.dumps(arguments, ensure_ascii=False), encoding='utf-8')
        result = self.cli('invoke', name, '--params-file', args, store=store, flags=flags)
        self.assertEqual(result.returncode, status, result.stderr)
        return json.loads(result.stdout if status == 0 else result.stderr)

    def cli(self, *args, flags=(), store='jobs-store'):
        return subprocess.run([self.client.executable, '--data-dir', self.base / store, *flags, *args],
                              capture_output=True, encoding='utf-8', timeout=20)

    def test_shared_registry_cli_and_persistent_reports(self):
        self.assertIn('scan PATH', self.cli('--help').stdout)
        operations = json.loads(self.cli('list-operations').stdout)
        self.assertIn('scan_directory', {op['name'] for op in operations})
        schema = json.loads(self.cli('describe-operation', 'scan_directory').stdout)
        self.assertEqual(schema['inputSchema']['required'], ['path'])
        denied = self.invoke('scan_directory', {'path': str(self.input)}, flags=['--read-only'], status=1)
        self.assertEqual(denied['error']['code'], 'AccessDenied')
        job = self.invoke('scan_directory', {'path': str(self.input)})
        self.assertEqual(job['state'], 'Completed', job)
        self.assertEqual(job['outputs']['summary']['totalBytes'], 4133)
        self.assertEqual(self.invoke('cy_get_job', {'jobId': job['jobId']}), job)
        prefix = self.invoke('read_report', {'jobId': job['jobId'], 'format': 'csv'})
        self.assertIn('résumé.txt', prefix['text'])
        self.assertTrue(prefix['eof'])
        export = {'jobId': job['jobId'], 'destination': str(self.base / 'exported')}
        self.assertEqual(self.invoke('cy_export_job', export, status=1)['error']['code'], 'AccessDenied')
        output = self.invoke('cy_export_job', export, flags=['--allow-export'])
        self.assertEqual(Path(output['csv']).read_bytes(), Path(job['outputs']['csv']).read_bytes())
        self.assertTrue(self.invoke('cy_finish_task', {'jobId': job['jobId']})['finished'])
        self.assertFalse(Path(job['outputs']['csv']).exists())

    def test_mcp_stdio_discovers_scans_denies_export_and_recovers_completed_job(self):
        arguments = {'path': str(self.input), 'maxNodes': 1000}
        with Mcp(self.client.executable, self.base / 'jobs-store') as mcp:
            discovered = mcp.request('tools/list')['tools']
            self.assertTrue({'op_scan_directory', 'cy_get_job', 'list_drives'} <= {tool['name'] for tool in discovered})
            self.assertTrue(mcp.call('list_drives', {})['structuredContent']['drives'])
            queued = mcp.call('op_scan_directory', {'parameters': arguments})['structuredContent']
            self.assertEqual(queued['state'], 'Queued')
            deadline = time.monotonic() + 10
            while True:
                job = mcp.call('cy_get_job', {'jobId': queued['jobId']})['structuredContent']
                if job['state'] not in ('Queued', 'Running'):
                    break
                self.assertLess(time.monotonic(), deadline, job)
                time.sleep(.05)
            self.assertEqual(job['state'], 'Completed', job)
            self.assertTrue(mcp.call('cy_export_job', {'jobId': job['jobId'],
                                                       'destination': str(self.base / 'denied')})['isError'])
        with Mcp(self.client.executable, self.base / 'jobs-store', '--read-only') as mcp:
            self.assertEqual(mcp.call('cy_get_job', {'jobId': queued['jobId']})['structuredContent'], job)
            self.assertTrue(mcp.call('op_scan_directory', {'parameters': arguments})['isError'])
            self.assertTrue(mcp.call('cy_cancel_job', {'jobId': queued['jobId']})['isError'])

    def test_mcp_job_cancellation_before_worker_can_start(self):
        # Hold the same per-store scan slot from the test process so the request is
        # genuinely cancellable without relying on the speed of directory enumeration.
        import ctypes
        from ctypes import wintypes
        kernel = ctypes.WinDLL('kernel32', use_last_error=True)
        kernel.CreateFileW.argtypes = [wintypes.LPCWSTR, wintypes.DWORD, wintypes.DWORD,
                                       wintypes.LPVOID, wintypes.DWORD, wintypes.DWORD, wintypes.HANDLE]
        kernel.CreateFileW.restype = wintypes.HANDLE
        kernel.CloseHandle.argtypes = [wintypes.HANDLE]
        store = self.base / 'jobs-store'
        store.mkdir()
        lock = kernel.CreateFileW(str(store / 'scan.lock'), 0x40000000, 0, None, 4, 0x80, None)
        self.assertNotEqual(lock, ctypes.c_void_p(-1).value)
        try:
            with Mcp(self.client.executable, store) as mcp:
                start = mcp.call('op_scan_directory', {'parameters': {'path': str(self.input)}})
                identifier = start['structuredContent']['jobId']
                self.assertTrue(mcp.call('cy_cancel_job', {'jobId': identifier})['structuredContent']['cancelRequested'])
                for _ in range(80):
                    response = mcp.call('cy_get_job', {'jobId': identifier})
                    self.assertFalse(response.get('isError'), response)
                    job = response['structuredContent']
                    if job['state'] not in ('Queued', 'Running'):
                        break
                    time.sleep(.025)
                self.assertEqual(job['state'], 'Cancelled', job)
                self.assertNotIn('outputs', job)
                abandoned = mcp.call('op_scan_directory', {'parameters': {'path': str(self.input)}})
                stopped_id = abandoned['structuredContent']['jobId']
                mcp.process.kill()
                mcp.process.wait(timeout=5)
            self.assertEqual(self.invoke('cy_get_job', {'jobId': stopped_id}, status=1)['code'], 'Interrupted')
        finally:
            kernel.CloseHandle(lock)

    def test_compact_discovery_native_grep_and_authorization(self):
        with Mcp(self.client.executable, self.base / 'compact', '--compact', '--read-only') as mcp:
            tools = {entry['name'] for entry in mcp.request('tools/list')['tools']}
            self.assertIn('cy_tools_describe', tools)
            description = mcp.call('cy_tools_describe', {'name': 'scan_directory'})['structuredContent']
            self.assertEqual(description['inputSchema']['required'], ['path'])
            reply = mcp.call('cy_resources_grep', {'text': 'Recycling'})
            self.assertIn('desktop interface', reply['content'][0]['text'])
            denied = mcp.call('cy_tools_call', {'name': 'scan_directory', 'arguments': {'path': str(self.input)}})
            self.assertTrue(denied['isError'])
        self.assertEqual(json.loads(self.cli('describe', 'scan_directory').stdout)['name'], 'scan_directory')

    def test_expired_resource_recovers_from_retained_report_without_replay(self):
        store = self.base / 'expiring'
        with Mcp(self.client.executable, store, '--report-ttl', '1') as mcp:
            job = mcp.call('scan_directory', {'path': str(self.input)})['structuredContent']
            args = {'jobId': job['jobId']}
            reference = mcp.call('open_report_resource', args)['structuredContent']['resource']
            time.sleep(1.15)
            with self.assertRaisesRegex(AssertionError, 'unavailable or expired'):
                mcp.request('resources/read', {'uri': reference['uri']})
            refreshed = mcp.call('open_report_resource', args)['structuredContent']['resource']
            self.assertNotEqual(refreshed['uri'], reference['uri'])
            self.assertEqual(len(list((store / 'jobs').iterdir())), 1)
            self.assertEqual(mcp.call('cy_get_job', args)['structuredContent'], job)

    def test_authenticated_loopback_uses_the_same_instance_and_policy(self):
        token = uuid.uuid4().hex + uuid.uuid4().hex
        server = subprocess.Popen([self.client.executable, '--data-dir', self.base / 'remote',
                                   'serve', '--port', '0'], stderr=subprocess.PIPE, stdout=subprocess.DEVNULL,
                                  encoding='utf-8', env={**os.environ, 'CYMCP_TOKEN': token})
        lines = queue.Queue()
        reader = threading.Thread(target=lambda: lines.put(server.stderr.readline()), daemon=True)
        reader.start()
        try:
            listening = lines.get(timeout=8).split()[3]
            base = [self.client.executable, '--connect', listening + '/v1']
            denied = subprocess.run([*base, 'describe'], capture_output=True, encoding='utf-8',
                                    env={**os.environ, 'CYMCP_TOKEN': 'a' * 32}, timeout=10)
            self.assertEqual(denied.returncode, 1, denied.stderr)
            self.assertEqual(json.loads(denied.stderr)['error']['code'], 'AccessDenied')
            args = self.base / 'remote.json'
            args.write_text(json.dumps({'path': str(self.input)}), encoding='utf-8')
            result = subprocess.run([*base, 'invoke', 'scan_directory', '--params-file', args],
                                    capture_output=True, encoding='utf-8',
                                    env={**os.environ, 'CYMCP_TOKEN': token}, timeout=10)
            self.assertEqual(result.returncode, 0, result.stderr)
            job = json.loads(result.stdout)
            self.assertEqual(job['state'], 'Completed')
            self.assertEqual(self.invoke('cy_get_job', {'jobId': job['jobId']}, store='remote'), job)
            headers = {'Authorization': 'Bearer ' + token, 'Content-Type': 'application/json',
                       'Accept': 'application/json, text/event-stream'}
            def rpc(method, params, identifier=None):
                request = {'jsonrpc': '2.0', 'method': method, 'params': params}
                if identifier is not None:
                    request['id'] = identifier
                with urlopen(Request(listening + '/mcp', json.dumps(request).encode(), headers), timeout=8) as reply:
                    session = reply.headers.get('Mcp-Session-Id')
                    if session:
                        headers['Mcp-Session-Id'] = session
                    return json.loads(reply.read()) if identifier is not None else None
            protocol = '2025-11-25'
            self.assertEqual(rpc('initialize', {'protocolVersion': protocol, 'capabilities': {},
                'clientInfo': {'name': 'fixture', 'version': '1'}}, 1)['result']['protocolVersion'], protocol)
            headers['MCP-Protocol-Version'] = protocol
            rpc('notifications/initialized', {})
            remote = rpc('tools/call', {'name': 'cy_get_job', 'arguments': {'jobId': job['jobId']}}, 2)
            self.assertEqual(remote['result']['structuredContent'], job)
        finally:
            server.terminate()
            server.wait(timeout=10)
            reader.join()
            server.stderr.close()

    def test_large_report_resource_recovers_all_chunks_and_metrics_contain_no_content(self):
        folder = self.input
        for _ in range(4):
            folder = folder / ('long-é' * 6)
            folder.mkdir()
        for index in range(3700):
            (folder / ('entry-' + '文' * 24 + str(index))).touch()
        metrics = self.base / 'metrics.jsonl'
        with Mcp(self.client.executable, self.base / 'jobs-store', '--spool', '--metrics', str(metrics)) as mcp:
            job = mcp.call('scan_directory', {'path': str(self.input)})['structuredContent']
            path = Path(job['outputs']['csv'])
            self.assertGreater(path.stat().st_size, 1024 * 1024)
            opened = mcp.call('open_report_resource', {'jobId': job['jobId'], 'format': 'csv'})
            uri = opened['structuredContent']['resource']['uri']
            first = mcp.request('resources/read', {'uri': uri})
            uri = json.loads(first['contents'][0]['text'])['firstUri']
            output = []
            while uri:
                response = mcp.request('resources/read', {'uri': uri})
                output.append(response['contents'][0]['text'])
                uri = response['_meta']['com.cymcp/chunk'].get('nextUri')
            self.assertEqual(''.join(output).encode(), path.read_bytes())
        payload = metrics.read_text('utf-8')
        self.assertTrue(payload)
        self.assertNotIn('résumé.txt', payload)
        self.assertNotIn(str(self.input), payload)

    def test_import_retained_legacy_job_without_replaying(self):
        old = self.base / 'old'
        output = old / 'Workspaces' / 'fixture'
        output.mkdir(parents=True)
        report = output / 'report.json'
        csv = output / 'report.csv'
        report.write_text('{"totalBytes": 31}', encoding='utf-8')
        csv.write_text('sample', encoding='utf-8')
        identifier = str(uuid.uuid4())
        with closing(sqlite3.connect(old / 'state.sqlite3')) as db, db:
            db.execute('create table records(kind text, id text, value text)')
            db.execute('insert into records values (?, ?, ?)', ('jobs', identifier, json.dumps({
                'state': 'Completed', 'outputs': {'file': str(report), 'csv': str(csv),
                                                  'summary': {'totalBytes': 31}}})))
        result = subprocess.run([sys.executable, ROOT / 'app/tool.py', 'migrate-reports', old,
                                 '--data-dir', self.base / 'jobs-store'],
                                capture_output=True, encoding='utf-8', timeout=20)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(json.loads(result.stdout)['imported'], 1)
        restored = self.invoke('cy_get_job', {'jobId': identifier})
        self.assertEqual(restored['outputs']['summary']['totalBytes'], 31)
        self.assertEqual(Path(restored['outputs']['csv']).read_text('utf-8'), 'sample')
        self.assertTrue(csv.exists())

    def test_legacy_python_mcp_launcher_uses_native_registry(self):
        with Mcp((sys.executable, ROOT / 'app/tool.py'), self.base / 'historical-launch') as mcp:
            reply = mcp.call('op_list_drives', {'parameters': {}})['structuredContent']
            self.assertEqual(reply['state'], 'Completed')
            self.assertTrue(reply['outputs']['drives'])
            self.assertEqual(mcp.call('cy_get_job', {'jobId': reply['jobId']})['structuredContent'], reply)


class Mcp:
    def __init__(self, executable, store, *flags):
        launch = executable if isinstance(executable, tuple) else (executable,)
        self.process = subprocess.Popen([*launch, '--data-dir', store, *flags, 'mcp'],
                                        stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                        text=True, encoding='utf-8')
        self.queue = queue.Queue()
        self.reader = threading.Thread(target=self.read_stdout, daemon=True)
        self.reader.start()
        self.identifier = 0

    def read_stdout(self):
        for line in self.process.stdout:
            self.queue.put(line)

    def __enter__(self):
        try:
            self.request('initialize', {'protocolVersion': '2025-11-25', 'capabilities': {},
                                        'clientInfo': {'name': 'fixture', 'version': '1'}})
            self.send({'jsonrpc': '2.0', 'method': 'notifications/initialized'})
            return self
        except BaseException:
            self.close()
            raise

    def __exit__(self, *_):
        self.close()

    def close(self):
        self.process.stdin.close()
        try:
            self.process.wait(timeout=8)
        except subprocess.TimeoutExpired:
            self.process.kill()
            self.process.wait(timeout=5)
        self.reader.join(timeout=2)
        self.process.stdout.close()
        self.process.stderr.close()

    def send(self, message):
        self.process.stdin.write(json.dumps(message) + '\n')
        self.process.stdin.flush()

    def request(self, method, arguments=None):
        self.identifier += 1
        self.send({'jsonrpc': '2.0', 'id': self.identifier, 'method': method, 'params': arguments or {}})
        while True:
            line = self.queue.get(timeout=20)
            reply = json.loads(line)
            if reply.get('id') == self.identifier:
                if 'error' in reply:
                    raise AssertionError(reply)
                return reply['result']

    def call(self, name, arguments):
        return self.request('tools/call', {'name': name, 'arguments': arguments})


if __name__ == '__main__':
    unittest.main()
