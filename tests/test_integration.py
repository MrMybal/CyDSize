"""Exercise native SDK parity and the actual MCP stdio transport."""
import asyncio
import json
import os
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(os.environ.get('CYDSIZE_TEST_ROOT', Path(__file__).resolve().parents[1]))
sys.path.insert(0, str(ROOT / 'sdk/python'))
sys.path.insert(0, str(ROOT / 'app'))
from cydsize import Client
from tool import create_runtime
from cytools_core import CyToolError
from mcp import ClientSession, StdioServerParameters
from mcp.client.stdio import stdio_client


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

    def test_sdk_cancellation_stops_owned_process(self):
        def cancelled():
            raise InterruptedError('Test cancellation')
        with self.assertRaises(InterruptedError):
            self.client.scan(self.input, check_cancelled=cancelled)

    def test_runtime_output_validation_and_isolation(self):
        with create_runtime(self.base / 'runtime') as runtime:
            actor = runtime.authenticate(runtime.create_client('A', ['filesystemExternal'])['token'])
            other = runtime.authenticate(runtime.create_client('B')['token'])
            session = runtime.create_session(actor, temporary=False)['sessionId']
            job = runtime.submit(actor, session, 'scan_directory', {'path': str(self.input), 'maxNodes': 1000})
            job = runtime.wait(actor, job['jobId'])
            self.assertEqual(job['state'], 'Completed', job)
            self.assertEqual(job['outputs']['summary']['totalBytes'], 4133)
            self.assertTrue(Path(job['outputs']['file']).is_file())
            self.assertTrue(Path(job['outputs']['csv']).is_file())
            with self.assertRaises(CyToolError):
                runtime.get_job(other, job['jobId'])
            with self.assertRaises(CyToolError):
                runtime.submit(actor, session, 'scan_directory', {'path': str(self.input), 'threads': 0})
            self.assertEqual(runtime.ledger.snapshot()['reservations'], {})

    def test_real_mcp_scan_and_temporary_task_cleanup(self):
        async def scenario():
            parameters = StdioServerParameters(command=sys.executable,
                args=[str(ROOT / 'app/tool.py'), '--data-dir', str(self.base / 'mcp'), 'mcp'],
                env={**os.environ, 'PYTHONUTF8': '1'})
            async with stdio_client(parameters) as (read, write):
                async with ClientSession(read, write) as session:
                    await session.initialize()
                    catalog = await session.list_tools()
                    names = {tool.name for tool in catalog.tools}
                    self.assertTrue({'op_scan_directory', 'op_list_drives', 'cy_get_job'} <= names)
                    reply = await session.call_tool('op_scan_directory', {'parameters': {'path': str(self.input), 'threads': 2, 'maxNodes': 1000}})
                    self.assertFalse(reply.isError, reply)
                    job = json.loads(reply.content[0].text)
                    deadline = asyncio.get_running_loop().time() + 15
                    while job['state'] not in ('Completed', 'Failed', 'Cancelled'):
                        self.assertLess(asyncio.get_running_loop().time(), deadline, job)
                        await asyncio.sleep(.05)
                        reply = await session.call_tool('cy_get_job', {'jobId': job['jobId']})
                        self.assertFalse(reply.isError, reply)
                        job = json.loads(reply.content[0].text)
                    self.assertEqual(job['state'], 'Completed', job)
                    self.assertEqual(job['outputs']['summary']['totalBytes'], 4133)
                    output = Path(job['outputs']['file'])
                    self.assertTrue(output.exists())
                    finished = await session.call_tool('cy_finish_task', {})
                    self.assertFalse(finished.isError, finished)
                    self.assertFalse(output.exists())
        asyncio.run(scenario())


if __name__ == '__main__':
    unittest.main(verbosity=2)
