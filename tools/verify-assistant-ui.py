"""Regression checks in the existing hidden UI renderer; never sends an AI question."""
from pathlib import Path
import argparse
import json
import subprocess
import tempfile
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

    def capture(name,arguments):
        history=base/name;history.mkdir()
        subprocess.run([str(renderer),'--capture',str(output/(name+'.png')),'--history-dir',str(history),
                        '--scan',str(scan),'--page','5',*arguments],check=True,timeout=120)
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

    if options.live:
        # Enough small entries to exercise rendering while discovery and enumeration overlap.
        for index in range(300):
            folder=scan/f'Folder {index:03}';folder.mkdir()
            for child in range(100):(folder/f'Sample {child:03}.txt').touch()
        value=capture('live-fr',['--lang','fr','--capture-detect'])
        assert value['assistantProviders']==9 and value['assistantState']=='Completed',value
        assert not value['assistantError'],value
        assert value['assistantDetectionFrames']>0 and value['assistantConcurrentScanFrames']>0,value
        print('PASS: main MCP/SDK page rendered during concurrent sample scan and live provider detection.')
print('PASS: main MCP/SDK page survives old masked flags and malformed provider rows in English and French.')
