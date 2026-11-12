"""Render actual UI captures using disposable sample data and a temporary drive."""
from pathlib import Path
import ctypes
from ctypes import wintypes
import subprocess
import tempfile
import json
import math
from build import ROOT

renderer = ROOT / 'build/native/preview/Release/cydsize-ui-preview.exe'
if not renderer.is_file():
    raise SystemExit('First run python tools/build-ui-preview.py')
public = ROOT / 'assets/screenshots'
private = ROOT / 'artifacts/readme-captures'
public.mkdir(parents=True, exist_ok=True)
private.mkdir(parents=True, exist_ok=True)
kernel = ctypes.WinDLL('kernel32', use_last_error=True)
kernel.GetLogicalDrives.restype = wintypes.DWORD
kernel.QueryDosDeviceW.argtypes = [wintypes.LPCWSTR, wintypes.LPWSTR, wintypes.DWORD]
mask = kernel.GetLogicalDrives()
letter = next((value for value in 'RSTUVWXYZ' if not mask & (1 << (ord(value) - ord('A')))), None)
if not letter:
    raise SystemExit('No unused drive letter for sample captures')
drive = letter + ':'

with tempfile.TemporaryDirectory(prefix='sample-', dir=private) as temporary:
    fixture = Path(temporary).resolve()
    assert fixture.is_relative_to(private.resolve())
    source = fixture / 'SampleDrive'
    source.mkdir()
    for index, name in enumerate(('Projects', 'Downloads', 'Videos', 'Pictures', 'Documents', 'Archives', 'Music', 'Tools')):
        folder = source / name
        folder.mkdir()
        (folder / 'sample.dat').write_bytes(b'x' * ((12 - index) * 4096))
    for index in range(48):
        (source / f'Sample {index+1:02}.dat').write_bytes(b'x' * ((48-index) * 256))
    workspace=source/'Projects/Workspace'
    (workspace/'Images').mkdir(parents=True)
    (workspace/'Images/main.PNG').write_bytes(b'x'*4096)
    (workspace/'Images/preview.png').write_bytes(b'x'*2048)
    (workspace/'Images/metadata.bin').write_bytes(b'x'*4096)
    (workspace/'notes.txt').write_bytes(b'x'*3072)
    (workspace/'cache.bin').write_bytes(b'x'*1024)
    (source/'Projects/main.cpp').write_bytes(b'x'*2048)
    (source/'Pictures/snapshot.jpg').write_bytes(b'x'*3072)
    scan_bytes=sum(path.stat().st_size for path in source.rglob('*') if path.is_file())
    history=fixture/'history'
    history.mkdir()
    context=fixture/'context.json'
    context.write_text(json.dumps({'metadataOnly':True,'item':{'path':drive+'\\SampleDrive\\Projects\\Workspace','directory':True,'logicalBytes':14336}},ensure_ascii=False),encoding='utf-8')
    provider_fixture=fixture/'providers.json'
    providers=[{'id':key,'name':name,'kind':'session' if index<4 else 'stateless','available':False,'status':'Executable Missing' if index<4 else 'Authentication Required','requiresModel':index>=4,'requiresApiKey':index in (6,7,8),'models':[]} for index,(key,name) in enumerate((('codex','Codex'),('claude-code','Claude Code'),('antigravity','Antigravity'),('opencode','OpenCode'),('ollama','Ollama'),('openai-compatible','LM Studio'),('openai','OpenAI API'),('anthropic','Claude API'),('openrouter','OpenRouter')))]
    provider_fixture.write_text(json.dumps(providers),encoding='utf-8')
    ready_fixture=fixture/'providers-ready.json'
    ready=[dict(value) for value in providers];ready[0].update(available=True,status='Connected',version='Demo',models=[{'id':'demo-model','name':'Demonstration model'}])
    ready_fixture.write_text(json.dumps(ready),encoding='utf-8')
    subprocess.run(['subst', drive, str(fixture)], check=True)
    try:
        cases = [
            (public / 'explorer-en.png', []),
            (public / 'explorer-fr.png', ['--lang', 'fr']),
            (public / 'folder-fr.png', ['--lang','fr','--view','folder','--open-folder','Projects/Workspace']),
            (public / 'types-fr.png', ['--lang','fr','--page','2','--filter-types','.png,.txt']),
            (public / 'filtered-fr.png', ['--lang','fr','--filter-types','.png,.txt']),
            (public / 'folder-en.png', ['--view','folder','--open-folder','Projects/Workspace']),
            (public / 'types-en.png', ['--page','2','--filter-types','.png,.txt']),
            (public / 'filtered-en.png', ['--filter-types','.png,.txt']),
            (private / 'compact-fr.png', ['--lang','fr','--capture-width','960','--capture-height','640']),
            (private / 'panels-fr.png', ['--lang', 'fr', '--show-map', '--show-details']),
            (private / 'options-en.png', ['--page', '4']),
            (private / 'options-fr.png', ['--page', '4', '--lang', 'fr']),
            (private / 'tasks-en.png', ['--page', '6']),
            (private / 'tasks-fr.png', ['--page', '6', '--lang', 'fr']),
            (private / 'filtered-folder-fr.png', ['--lang','fr','--view','folder','--open-folder','Projects/Workspace','--filter-types','.png,.txt','--show-map']),
            (private / 'unfiltered-base-fr.png', ['--lang','fr','--view','folder','--open-folder','Projects/Workspace','--filter-types','.png,.txt','--percentage-base','folder']),
            (private / 'scan-base-fr.png', ['--lang','fr','--view','folder','--open-folder','Projects/Workspace','--filter-types','.png,.txt','--percentage-base','scan']),
            (private / 'multi-selection-fr.png', ['--lang','fr','--capture-select','Projects,Downloads','--show-map']),
            (private / 'assistant-config-fr.png', ['--lang','fr','--assistant-context',str(context)]),
            (private / 'assistant-config-en.png', ['--assistant-context',str(context)]),
            (private / 'assistant-ready-fr.png', ['--lang','fr','--assistant-context',str(context),'--capture-providers',str(ready_fixture)]),
            (private / 'assistant-ready-en.png', ['--assistant-context',str(context),'--capture-providers',str(ready_fixture)]),
        ]
        cases.extend((private/f'theme-{theme}.png',['--theme',theme,'--show-map','--show-details']) for theme in ('navy','mid-grey','light-grey','amber-night','violet'))
        checks=[]
        for destination, options in cases:
            if '--capture-providers' not in options:
                options=[*options,'--capture-providers',str(provider_fixture)]
            subprocess.run([str(renderer), '--capture', str(destination), '--history-dir', str(history),
                            '--scan', drive + '\\SampleDrive', *options], check=True, timeout=45)
            diagnostic=json.loads((history/'capture-diagnostics.json').read_text(encoding='utf-8'))
            assert diagnostic['minTextContrast']>=4.5,diagnostic
            assert diagnostic['minMapContrast']>=4.5,diagnostic
            assert diagnostic['minSemanticContrast']>=4.5,diagnostic
            rows={row['name']:row for row in diagnostic.get('rows',[])}
            name=destination.name
            if name=='filtered-folder-fr.png':
                assert diagnostic['denominator']==9216,diagnostic
                assert set(rows)=={'Images','notes.txt'},diagnostic
                assert rows['Images']['bytes']==6144 and math.isclose(rows['Images']['share'],2/3),diagnostic
                assert math.isclose(rows['notes.txt']['share'],1/3),diagnostic
            elif name in ('unfiltered-base-fr.png','scan-base-fr.png'):
                denominator=14336 if name.startswith('unfiltered') else scan_bytes
                assert diagnostic['denominator']==denominator,diagnostic
                assert math.isclose(rows['Images']['share'],10240/denominator),diagnostic
            elif name=='multi-selection-fr.png':
                assert rows['Projects']['selected'] and rows['Downloads']['selected'],diagnostic
            elif name.startswith('assistant-config'):
                assert diagnostic['assistantWindow'] and not diagnostic['assistantConfigured'],diagnostic
                assert diagnostic['assistantProviders']==9,diagnostic
                assert 'denominator' not in diagnostic, 'Assistant window must not scan the drive'
            elif name.startswith('assistant-ready'):
                assert diagnostic['assistantWindow'] and diagnostic['assistantConfigured'],diagnostic
                assert diagnostic['assistantProvider']=='codex' and diagnostic['assistantProviders']==9,diagnostic
            checks.append({'capture':str(destination.relative_to(ROOT)),**diagnostic})
            print(destination.relative_to(ROOT))
        (private/'verification.json').write_text(json.dumps(checks,ensure_ascii=False,indent=2),encoding='utf-8')
        print(f'PASS: {len(checks)} actual UI captures; contrast, filtered totals, percentage bases, multi-selection and assistant fallback checked.')
    finally:
        target = ctypes.create_unicode_buffer(32768)
        if kernel.QueryDosDeviceW(drive, target, len(target)) and target.value == '\\??\\' + str(fixture):
            subprocess.run(['subst', drive, '/D'], check=True)
        else:
            raise RuntimeError('Temporary drive mapping changed; it was left untouched')
