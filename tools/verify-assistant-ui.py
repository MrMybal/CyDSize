"""Exercise the real chat panel and native business tools with an offline provider."""
from pathlib import Path
import argparse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import subprocess
import tempfile
import threading
from build import ROOT

parser=argparse.ArgumentParser()
parser.add_argument('--live',action='store_true',help='Also discover installed clients during a sample scan')
options=parser.parse_args()
renderer=ROOT/'build/native/preview/Release/cydsize-ui-preview.exe'
output=ROOT/'artifacts/assistant-ui-regression'
output.mkdir(parents=True,exist_ok=True)

with tempfile.TemporaryDirectory(prefix='sample-',dir=output) as temporary:
    base=Path(temporary)
    scan=base/'SampleDrive';scan.mkdir()
    (scan/'sample.txt').write_text('Sample scan metadata',encoding='utf-8')
    good={'id':'codex','name':'Codex','kind':'session','available':True,'status':'Connected',
          'requiresApiKey':False,'requiresModel':False,'models':[{'id':'sample-model'}]}
    old=dict(good,requiresApiKey='[REDACTED]')
    malformed=[good,None,dict(good),{'id':False}]
    for index,(key,value) in enumerate((('available','true'),('requiresApiKey','[REDACTED]'),
                                      ('requiresModel','false'),('models',{}),('models',[None,{'id':True}]))):
        malformed.append(dict(good,id=f'invalid-{index}',**{key:value}))

    def capture(name,arguments,page=5):
        history=base/name;history.mkdir()
        subprocess.run([str(renderer),'--capture',str(output/(name+'.png')),'--history-dir',str(history),
                        '--scan',str(scan),'--page',str(page),*arguments],check=True,timeout=120)
        value=json.loads((history/'capture-diagnostics.json').read_text(encoding='utf-8'))
        assert not value['assistantWindow'],value
        assert 'denominator' in value,'The disk scan must remain available'
        (output/(name+'.json')).write_text(json.dumps(value,ensure_ascii=False,indent=2),encoding='utf-8')
        return value

    for language in ('en','fr'):
        fixture=base/'providers.json'
        fixture.write_text(json.dumps([old]),encoding='utf-8')
        value=capture('old-masked-'+language,['--lang',language,'--capture-providers',str(fixture)])
        assert value['assistantProviders']==1 and not value['assistantConfigured'],value
        assert value['assistantError']=='Some assistant providers returned invalid data',value
        fixture.write_text(json.dumps(malformed),encoding='utf-8')
        value=capture('malformed-'+language,['--lang',language,'--capture-providers',str(fixture)])
        assert value['assistantProviders']==6 and value['assistantConfigured'],value
        assert value['assistantError']=='Some assistant providers returned invalid data',value
        fixture.write_text(json.dumps([good]),encoding='utf-8')
        value=capture('valid-'+language,['--lang',language,'--capture-providers',str(fixture)])
        assert value['assistantProviders']==1 and value['assistantConfigured'] and not value['assistantError'],value

    for cancel in (False, True):
        name = 'offline-chat-cancel' if cancel else 'offline-chat-tool'
        parameters = json.dumps({'path': str(scan), 'cancel': cancel}, ensure_ascii=False)
        value = capture(name, ['--capture-ask', parameters, '--lang', 'fr'], page=7)
        assert value['assistantStreamedFrames'] > 0, value
        actual = value['assistantAnswer']
        if cancel:
            assert actual == 'Scanning fixture...', value
            assert not list((base / name / 'assistant/automation/jobs').glob('*/report.json'))
        else:
            assert actual == f'Scanning fixture... {(scan / "sample.txt").stat().st_size}', value
            reports = list((base / name / 'assistant/automation/jobs').glob('*/report.json'))
            assert len(reports) == 1 and json.loads(reports[0].read_text('utf-8'))['fileCount'] == 1, value
    print('PASS: ChatUI delivered live text, ran the native scan tool and cancelled an interrupted turn.')
    responses = []

    class OllamaFixture(BaseHTTPRequestHandler):
        def log_message(self, *args):
            pass

        def reply(self, data, mime='application/json'):
            self.send_response(200)
            self.send_header('Content-Type', mime)
            self.send_header('Content-Length', str(len(data)))
            self.end_headers()
            self.wfile.write(data)

        def do_GET(self):
            if self.path != '/api/tags':
                self.send_error(404)
                return
            self.reply(b'{"models":[{"model":"fixture"}]}')

        def do_POST(self):
            if self.path != '/api/chat':
                self.send_error(404)
                return
            payload = json.loads(self.rfile.read(int(self.headers['Content-Length'])))
            self.server.calls.append(payload)
            tools = [message for message in payload['messages'] if message['role'] == 'tool']
            if not tools:
                result = {'message': {'tool_calls': [{'function': {'name': 'desktop_settings',
                                                                  'arguments': {'theme': 'violet'}}}]},
                          'done': True, 'done_reason': 'stop'}
            else:
                responses.append(json.loads(tools[-1]['content']))
                result = {'message': {'content': 'Window changed.'}, 'done': True, 'done_reason': 'stop'}
            self.reply((json.dumps(result) + '\n').encode(), 'application/x-ndjson')

    with ThreadingHTTPServer(('127.0.0.1', 0), OllamaFixture) as server:
        server.calls = []
        worker = threading.Thread(target=server.serve_forever, daemon=True)
        worker.start()
        try:
            endpoint = f'http://127.0.0.1:{server.server_port}'
            parameters = json.dumps({'path': str(scan), 'ollamaEndpoint': endpoint})
            value = capture('offline-ollama-tool', ['--capture-ask', parameters], page=7)
            assert value['assistantAnswer'] == 'Window changed.' and value['theme'] == 'violet', value
            assert len(server.calls) == 2 and any(
                item['function']['name'] == 'desktop_settings' for item in server.calls[0]['tools']), server.calls
            assert responses[0]['page'] == 'chat' and responses[0]['settings']['theme'] == 'violet', responses
        finally:
            server.shutdown()
            worker.join()
    print('PASS: the native Ollama adapter used the shared tools to change the live window theme.')
    if options.live:
        # Enough small entries to exercise rendering while discovery and enumeration overlap.
        for index in range(300):
            folder=scan/f'Folder {index:03}';folder.mkdir()
            for child in range(100):(folder/f'Sample {child:03}.txt').touch()
        value=capture('live-fr',['--lang','fr','--capture-detect'])
        assert value['assistantProviders']>=9 and value['assistantState']=='Completed',value
        assert not value['assistantError'],value
        assert value['assistantDetectionFrames']>0 and value['assistantConcurrentScanFrames']>0,value
        print('PASS: main MCP/SDK page rendered during concurrent sample scan and live provider detection.')
print('PASS: main MCP/SDK page survives old masked flags and malformed provider rows in English and French.')
