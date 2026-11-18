"""Click the real task UI in its existing hidden renderer, using disposable inputs only."""
from pathlib import Path
import argparse
import json
import subprocess
import uuid
from build import ROOT

renderer=ROOT/'build/native/preview/Release/cydsize-ui-preview.exe'
fixtures=ROOT/'build/native/Release/cydsize-trash-tests.exe'
output=ROOT/'artifacts/task-actions'
output.mkdir(parents=True,exist_ok=True)

def invoke(arguments):subprocess.run([str(value) for value in arguments],check=True,timeout=90)
def latest(base):
    result={}
    for line in (base/'history/history.jsonl').read_text(encoding='utf-8').splitlines():
        row=json.loads(line);result[row['id']]=row
    return list(result.values())
def click(target,button=0):return {'target':target,'button':button}
def capture(base,name,steps,language='fr',*,page=6,scan=None):
    script=base/'clicks.json';script.write_text(json.dumps(steps),encoding='utf-8')
    args=[renderer,'--capture',output/(name+'.png'),'--history-dir',base/'history','--page',page,
          '--lang',language,'--capture-input',script]
    if scan is not None:
        args.extend(['--scan',scan])
    invoke(args)
    diagnostic=json.loads((base/'history/capture-diagnostics.json').read_text(encoding='utf-8'))
    assert diagnostic['inputSteps']==len(steps),diagnostic
    (output/(name+'.json')).write_text(json.dumps(diagnostic,ensure_ascii=False,indent=2),encoding='utf-8')
    return diagnostic

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--selection-only',action='store_true',help='Check selection targets without using the Windows Recycle Bin.')
options=parser.parse_args()
base=ROOT/'artifacts'/('task-ui-'+uuid.uuid4().hex)
folder=base/'input'
folder.mkdir(parents=True)
selected=folder/'selected.txt'
other=folder/'other.txt'
selected.write_text('selected file',encoding='utf-8')
other.write_text('keep this file',encoding='utf-8')
result=capture(base,'largest-ctrl-selection',[{'target':'largest:'+str(selected),'ctrl':True,'inspectRecycle':True}],
               page=1,scan=folder)
assert result['selectedCount']==1 and result['recycleTargets']==[str(selected)],result
assert result['tasks']==[] and latest(base)==[],result
assert selected.read_text(encoding='utf-8')=='selected file' and other.read_text(encoding='utf-8')=='keep this file'
print('PASS: Ctrl+click in Largest files prepares only the selected file, with zero tasks submitted.')
if options.selection_only:
    raise SystemExit(0)

for case in ('context','paused-cancel','batch','empty-selection','retry'):
    base=ROOT/'artifacts'/('task-ui-'+uuid.uuid4().hex)
    invoke([fixtures,'--ui-fixture',base])
    try:
        rows=latest(base);file=next(row for row in rows if not row['directory'])
        if case=='context':
            result=capture(base,case,[click('row:'+file['id'],1),click('restore-context')],'en')
            row=next(row for row in result['tasks'] if row['id']==file['id'])
            assert row['state']=='restored' and not row['inBin'],result
        elif case=='paused-cancel':
            result=capture(base,'paused-restore',[click('queue-toggle'),click('row:'+file['id'],1),click('restore-context')])
            row=next(row for row in result['tasks'] if row['id']==file['id'])
            assert row['state']=='queued' and row['inBin'] and result['taskPaused'],result
            assert 'queue is paused' in result['taskMessage'],result
            result=capture(base,case,[click('row:'+file['id'],1),click('cancel-context')])
            row=next(row for row in result['tasks'] if row['id']==file['id'])
            assert row['state']=='cancelled' and row['inBin'],result
        elif case=='batch':
            result=capture(base,case,[*[click('check:'+row['id']) for row in rows],click('restore-selection')])
            assert all(row['state']=='restored' and not row['inBin'] for row in result['tasks']),result
        elif case=='empty-selection':
            result=capture(base,case,[click('restore-selection')])
            assert result['taskMessage'].startswith('No selected item can be restored'),result
            assert all(row['state']=='trashed' for row in result['tasks']),result
        else:
            retry=base/'input/Retry folder';retry.mkdir();(retry/'Changed.txt').write_text('current folder contents',encoding='utf-8')
            failed=dict(file,id='{'+str(uuid.uuid4()).upper()+'}',originalPath=str(retry),state='failed',inBin=False,
                        recycledPath='',recycledPidl='',restoredPath='',recycledAt=0,restoredAt=0,expectedModified=1,
                        error='The item changed since the scan; rescan before recycling it')
            with (base/'history/history.jsonl').open('a',encoding='utf-8') as stream:stream.write(json.dumps(failed)+'\n')
            result=capture(base,case,[click('row:'+failed['id'],1),click('retry-context')])
            history=[row for row in latest(base) if row['originalPath']==str(retry)]
            assert len(history)==2 and any(row['state']=='trashed' for row in history),result
            assert not retry.exists()
        print('PASS: real UI clicks:',case)
    finally:
        invoke([fixtures,'--restore-ui-fixture',base])
        if case=='retry':assert (base/'input/Retry folder/Changed.txt').read_text(encoding='utf-8')=='current folder contents'
print('PASS: context restore, paused restore with explicit feedback, cancellation, batch restore, empty-selection feedback and original contents restored.')
