"""Exercise the companion against a real isolated CyToolsCore HTTP runtime."""
import importlib.util
import json
import os
from pathlib import Path
import tempfile
import threading
import time
import unittest

from cytools_core import Runtime, CyToolError
from cytools_core.transports.http import make_server

ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('assistant_bridge',ROOT/'app/assistant_bridge.py')
bridge=importlib.util.module_from_spec(spec)
spec.loader.exec_module(bridge)


class AssistantBridgeTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory(prefix='cydsize-assistant-')
        self.base=Path(self.temp.name)
        manifest=json.loads((ROOT/'app/CyTool.json').read_text())
        operation=manifest['operations'][0].copy()
        operation.update(id='ask_item',name='Ask fixture',description='Isolated protocol fixture',permissions=[],
                         inputSchema={'type':'object','properties':{'prompt':{'type':'string'}},'required':['prompt'],'additionalProperties':False},
                         outputSchema={'type':'object','properties':{'answer':{'type':'string'}},'required':['answer'],'additionalProperties':False})
        manifest['operations']=[operation]
        self.runtime=Runtime(manifest,self.base/'runtime')
        self.token=self.runtime.create_client('fixture')['token']
        self.received=[]
        self.workspaces=[]

        def answer(context,params):
            self.received.append(params['prompt']);self.workspaces.append(context.workspace)
            if params['prompt'].startswith('failure'):
                raise CyToolError('FixtureError',self.token)
            if params['prompt'].startswith('wait'):
                for _ in range(500):context.cancellation.sleep(.01)
            return {'answer':'Protocol fixture response'}

        self.runtime.register('ask_item',answer)
        self.runtime.__enter__()
        self.server=make_server(self.runtime)
        self.thread=threading.Thread(target=self.server.serve_forever,daemon=True);self.thread.start()
        self.request={'action':'send','credentialTarget':'fixture',
                      'connection':{'url':f'http://127.0.0.1:{self.server.server_port}/v1','operationId':'ask_item','promptField':'prompt'},
                      'prompt':'Explain this item','context':{'item':{'path':'R:\\SampleDrive\\été 日本語\\item.bin','logicalBytes':123}},'parentPid':os.getpid()}

    def tearDown(self):
        self.server.shutdown();self.server.server_close();self.thread.join();self.runtime.close();self.temp.cleanup()

    def run_bridge(self):
        path=self.base/'request.json';path.write_text(json.dumps(self.request),encoding='utf-8')
        code=bridge.run(path,credential_reader=lambda _:self.token)
        return code,json.loads((self.base/'status.json').read_text(encoding='utf-8'))

    def test_real_core_job_metadata_and_cleanup(self):
        code,status=self.run_bridge()
        self.assertEqual(code,0);self.assertEqual(status['state'],'Completed',status)
        self.assertEqual(status['answer'],'Protocol fixture response')
        transmitted=json.loads(self.received[0].split('contents were read):\n',1)[1])
        self.assertEqual(transmitted['item']['path'],self.request['context']['item']['path'])
        self.assertNotIn(self.token,self.received[0])
        self.assertTrue(self.workspaces);self.assertTrue(all(not path.exists() for path in self.workspaces))

    def test_provider_failure_and_redaction(self):
        self.request['prompt']='failure'
        code,status=self.run_bridge()
        self.assertEqual(code,1);self.assertEqual(status['state'],'Failed')
        self.assertNotIn(self.token,json.dumps(status));self.assertIn('[redacted]',status['error'])

    def test_cancellation_and_cleanup(self):
        self.request['prompt']='wait'
        def cancel():
            deadline=time.monotonic()+5
            while not self.received and time.monotonic()<deadline:time.sleep(.01)
            (self.base/'cancel').touch()
        worker=threading.Thread(target=cancel);worker.start()
        code,status=self.run_bridge();worker.join()
        self.assertEqual(code,0);self.assertEqual(status['state'],'Cancelled',status)
        self.assertTrue(all(not path.exists() for path in self.workspaces))

    def test_describe_does_not_send_context_or_create_a_job(self):
        self.request['action']='describe'
        code,status=self.run_bridge()
        self.assertEqual(code,0);self.assertIn('ask_item',status['answer']);self.assertFalse(self.received)

    def test_cancelled_before_submission_sends_no_question(self):
        (self.base/'cancel').touch()
        code,status=self.run_bridge()
        self.assertEqual(code,0);self.assertEqual(status['state'],'Cancelled')
        self.assertFalse(self.received);self.assertFalse(self.workspaces)

    def test_unknown_prompt_field_is_rejected_before_submission(self):
        self.request['connection']['promptField']='absent'
        code,status=self.run_bridge()
        self.assertEqual(code,1);self.assertEqual(status['state'],'Failed');self.assertFalse(self.received)

    def test_insecure_remote_endpoint_is_rejected(self):
        self.request['connection']['url']='http://example.invalid/v1'
        code,status=self.run_bridge()
        self.assertEqual(code,1);self.assertIn('HTTPS',status['error']);self.assertFalse(self.received)


if __name__=='__main__':unittest.main()
