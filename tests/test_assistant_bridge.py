"""Real CyToolsCore jobs around the pinned AIChat provider layer; no paid test calls."""
import json
import os
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import sys
import tempfile
import threading
import time
import unittest
from unittest.mock import patch

ROOT=Path(os.environ.get('CYDSIZE_TEST_ROOT', Path(__file__).resolve().parents[1]))
sys.path.insert(0,str(ROOT/'app'))
from cytools_core import CyToolError
from assistant_bridge import run
from assistant_service import Registry, ProbedAgent, AssistantRedactor, GENERATION_TIMEOUT
from assistant_vendor.aichat.providers.base import Provider, ChatRequest, ChatResult, Delta


class FixtureProvider(Provider):
    id='fixture'
    name='Protocol fixture'
    def __init__(self):
        super().__init__();self.requests=[];self.closed=False
    def detect(self):return {'available':True,'status':'Connected'}
    def chat(self,request,on_delta):
        self.requests.append(request)
        if request.prompt.startswith('failure'):
            raise CyToolError('ProviderFailed',os.environ['CYDSIZE_TEST_SECRET'])
        on_delta(Delta.TEXT,'Partial fixture text')
        if request.prompt.startswith('wait'):
            for _ in range(500):request.cancellation.sleep(.01)
        return ChatResult('Protocol fixture response',transport='fixture')
    def close(self):self.closed=True


class AssistantBridgeTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory(prefix='cydsize-assistant-')
        self.base=Path(self.temp.name)
        self.provider=FixtureProvider()
        self.registry=Registry.__new__(Registry)
        self.registry.providers={'fixture':self.provider}
        self.registry.redactor=AssistantRedactor()
        self.request={'action':'send','provider':'fixture','model':'','prompt':'Explain this item',
                      'context':{'metadataOnly':True,'item':{'path':'R:\\SampleDrive\\été 日本語\\item.bin','logicalBytes':123}},'parentPid':os.getpid()}
    def tearDown(self):self.temp.cleanup()
    def run_bridge(self):
        path=self.base/'request.json';path.write_text(json.dumps(self.request),encoding='utf-8')
        code=run(path,registry_factory=lambda _:self.registry)
        status=json.loads((self.base/'status.json').read_text(encoding='utf-8'))
        self.assertTrue(self.provider.closed)
        self.assertFalse(list(self.base.glob('core-*')),'Owned Core workspaces must be removed')
        return code,status
    def test_real_core_job_exact_unicode_metadata_and_final_snapshot(self):
        code,status=self.run_bridge()
        self.assertEqual(code,0);self.assertEqual(status['state'],'Completed',status)
        self.assertEqual(status['answer'],'Protocol fixture response')
        transmitted=json.loads(self.provider.requests[0].prompt.split('contents were read):\n',1)[1])
        self.assertEqual(transmitted,self.request['context'])
        self.assertIsNotNone(self.provider.requests[0].cancellation)

    def test_burst_stream_coalesces_updates_and_retries_a_locked_status(self):
        snapshot = self.base / 'status.json'
        reply = 'é' * 2000
        posted = threading.Event()
        lock_errors = []
        writes = []
        replace = os.replace
        reader = None

        def stream(request, on_delta):
            for char in reply:
                on_delta(Delta.TEXT, char)
            if not posted.wait(5):
                raise RuntimeError('Stream update did not reach the UI')
            return ChatResult(reply + '!', transport='fixture')

        def replace_with_reader(source, destination):
            nonlocal reader
            if destination != snapshot:
                return replace(source, destination)
            data = json.loads(Path(source).read_text(encoding='utf-8'))
            if data['state'] == 'Completed' and len(lock_errors) < 2:
                if reader is None:
                    reader = snapshot.open('rb')
                try:
                    return replace(source, destination)
                except PermissionError as error:
                    lock_errors.append(error.winerror)
                    if len(lock_errors) == 2:
                        reader.close()
                    raise
            replace(source, destination)
            writes.append(data['state'])
            if data['answer'] == reply:
                posted.set()

        try:
            with patch.object(self.provider, 'chat', side_effect=stream), patch('os.replace', side_effect=replace_with_reader):
                code, status = self.run_bridge()
        finally:
            if reader is not None:
                reader.close()
        self.assertEqual(code, 0, status)
        self.assertEqual(status['answer'], reply + '!')
        self.assertEqual(status['state'], 'Completed')
        self.assertEqual(len(lock_errors), 2)
        self.assertLess(len(writes), 10)

    def test_http_generation_read_timeout_and_cancellation_before_first_byte(self):
        with patch('assistant_service.credentials.resolve', return_value=None):
            provider = Registry(self.base).get('ollama')
        self.registry.providers['ollama'] = provider
        with provider.client() as discovery:
            self.assertEqual(discovery.timeout.read, 8)
        request = ChatRequest(prompt='fixture', settings={'timeout_seconds': GENERATION_TIMEOUT})
        with provider.client(request) as chat:
            self.assertEqual(chat.timeout.read, GENERATION_TIMEOUT)
            self.assertEqual(chat.timeout.connect, 3)

        cancel = self.base / 'cancel'
        closed = threading.Event()
        class SilentProvider(BaseHTTPRequestHandler):
            def do_POST(self):
                self.rfile.read(int(self.headers['Content-Length']))
                cancel.touch()
                self.connection.settimeout(5)
                try:
                    if not self.rfile.read(1):
                        closed.set()
                except ConnectionResetError:
                    closed.set()
                except TimeoutError:
                    pass

        with ThreadingHTTPServer(('127.0.0.1', 0), SilentProvider) as server:
            provider.settings['base_url'] = 'http://127.0.0.1:%d' % server.server_port
            self.request.update(provider='ollama', model='fixture')
            listener = threading.Thread(target=server.serve_forever)
            listener.start()
            try:
                with patch.dict(os.environ, {'NO_PROXY': '127.0.0.1'}):
                    code, status = self.run_bridge()
                self.assertTrue(closed.wait(1), 'Cancellation must interrupt the pending HTTP read')
            finally:
                server.shutdown()
                listener.join()
        self.assertEqual(code, 0, status)
        self.assertEqual(status['state'], 'Cancelled')

    def test_final_status_replaces_a_snapshot_held_by_the_native_reader(self):
        import ctypes
        from ctypes import wintypes
        kernel = ctypes.WinDLL('kernel32', use_last_error=True)
        kernel.CreateFileW.argtypes = [wintypes.LPCWSTR, wintypes.DWORD, wintypes.DWORD, wintypes.LPVOID,
                                       wintypes.DWORD, wintypes.DWORD, wintypes.HANDLE]
        kernel.CreateFileW.restype = wintypes.HANDLE
        kernel.CloseHandle.argtypes = [wintypes.HANDLE]
        snapshot = self.base / 'status.json'
        held = []

        def stream(request, on_delta):
            on_delta(Delta.TEXT, 'Partial')
            deadline = time.monotonic() + 5
            while not snapshot.exists() and time.monotonic() < deadline:
                time.sleep(.01)
            # Same read access and share flags as AssistantCore::read_status().
            handle = kernel.CreateFileW(str(snapshot), 0x80000000, 7, None, 3, 0x80, None)
            if handle == wintypes.HANDLE(-1).value:
                raise ctypes.WinError(ctypes.get_last_error())
            held.append(handle)
            return ChatResult('Complete response')

        try:
            with patch.object(self.provider, 'chat', side_effect=stream):
                code, status = self.run_bridge()
            self.assertEqual(code, 0, status)
            self.assertEqual(status['answer'], 'Complete response')
        finally:
            for handle in held:
                kernel.CloseHandle(handle)
    def test_detection_never_sends_a_question(self):
        self.request['action']='detect'
        code,status=self.run_bridge()
        self.assertEqual(code,0);self.assertTrue(status['providers'][0]['available']);self.assertFalse(self.provider.requests)
    def test_serialized_inventory_preserves_capability_booleans_and_masks_secrets(self):
        self.request['action']='detect'
        secret='fixture-inventory-secret'
        self.provider.requires_api_key=True
        self.registry.redactor.values.append(secret)
        with patch.object(self.provider,'detect',return_value={'available':True,'status':'Connected '+secret,
                 'credential':{'configured':True,'apiKey':secret}}),patch.object(self.provider,'list_models',return_value=[{'id':'sample-model','default':True}]):
            code,status=self.run_bridge()
        self.assertEqual(code,0,status)
        report=status['providers'][0]
        for field in ('available','requiresApiKey','requiresModel'):
            self.assertIs(type(report[field]),bool,(field,report))
            self.assertTrue(report[field])
        self.assertNotIn(secret,json.dumps(status))
        self.assertEqual(report['credential']['apiKey'],'[REDACTED]')
        self.assertIn('[REDACTED]',report['status'])
    def test_capability_exception_never_preserves_credential_values(self):
        redactor=AssistantRedactor()
        for value in (False,True):
            self.assertIs(redactor.clean({'requiresApiKey':value})['requiresApiKey'],value)
        for value in ('fixture-private-value',{'value':'fixture-private-value'},123,None):
            self.assertEqual(redactor.clean({'requiresApiKey':value})['requiresApiKey'],'[REDACTED]')
        self.assertEqual(redactor.clean({'apiKey':False,'accessToken':True}),{'apiKey':'[REDACTED]','accessToken':'[REDACTED]'})
    def test_cancellation_stops_core_job_and_cleans_workspace(self):
        self.request['prompt']='wait'
        def cancel():
            deadline=time.monotonic()+5
            while not self.provider.requests and time.monotonic()<deadline:time.sleep(.01)
            (self.base/'cancel').touch()
        worker=threading.Thread(target=cancel);worker.start()
        code,status=self.run_bridge();worker.join()
        self.assertEqual(code,0);self.assertEqual(status['state'],'Cancelled');self.assertFalse(status['answer'])
    def test_cancel_before_submit_does_not_call_a_provider(self):
        (self.base/'cancel').touch()
        code,status=self.run_bridge()
        self.assertEqual(code,0);self.assertEqual(status['state'],'Cancelled');self.assertFalse(self.provider.requests)
    def test_parent_already_closed_does_not_call_a_provider(self):
        self.request['parentPid']=0
        code,status=self.run_bridge()
        self.assertEqual(code,0);self.assertEqual(status['state'],'Cancelled');self.assertFalse(self.provider.requests)
    def test_failure_never_becomes_success_and_redacts_keys(self):
        self.request['prompt']='failure'
        secret='fixture-private-value'
        with patch.dict(os.environ,{'CYDSIZE_TEST_SECRET':secret}):code,status=self.run_bridge()
        self.assertEqual(code,1);self.assertEqual(status['state'],'Failed')
        self.assertNotIn(secret,json.dumps(status));self.assertIn('[REDACTED]',status['error'])
    def test_unknown_provider_rejected_without_fallback(self):
        self.request['provider']='missing'
        code,status=self.run_bridge()
        self.assertEqual(code,1);self.assertEqual(status['state'],'Failed');self.assertFalse(self.provider.requests)
    def test_installed_cli_requires_successful_sign_in(self):
        provider=ProbedAgent('claude-code')
        self.registry.providers={'claude-code':provider}
        with patch.object(provider,'detect',return_value={'available':True,'status':'Installed'}),patch.object(provider,'authenticate',return_value={'authenticated':False}):
            report=self.registry.inspect('claude-code')
        self.assertFalse(report['available']);self.assertEqual(report['status'],'Authentication Required')
    def test_provider_keys_reuse_environment_without_exporting_values(self):
        from assistant_vendor.aichat import credentials
        with patch.dict(os.environ,{'OPENAI_API_KEY':'fixture-environment-key'}):
            self.assertEqual(credentials.resolve('openai'),'fixture-environment-key')
            state=credentials.status('openai')
        self.assertTrue(state['configured']);self.assertEqual(state['source'],'environment')
        self.assertNotIn('fixture-environment-key',json.dumps(state))
    def test_codex_selects_advertised_default_instead_of_guessing_a_model(self):
        provider=ProbedAgent('codex')
        self.registry.providers={'codex':provider}
        from unittest.mock import Mock
        transport=Mock();transport.list_models.return_value=[{'id':'first-id','model':'actual-first','isDefault':False},{'id':'default-id','model':'actual-default','isDefault':True}]
        with patch.object(provider,'detect',return_value={'available':True,'status':'Installed'}),patch.object(provider,'authenticate',return_value={'authenticated':True}),patch.object(provider,'_instance',return_value=transport):
            report=self.registry.inspect('codex')
        self.assertEqual(report['preferredModel'],'actual-default')
        self.assertEqual(report['models'][0]['id'],'actual-first')
    def test_pinned_upstream_files_remain_unchanged(self):
        import hashlib
        base=ROOT/'app/assistant_vendor'
        source=json.loads((base/'SOURCE.json').read_text())
        for name,digest in source['files'].items():
            self.assertEqual(hashlib.sha256((base/'aichat'/name).read_bytes()).hexdigest(),digest,name)


if __name__=='__main__':unittest.main()
