"""Click the real task UI in its existing hidden renderer, using disposable inputs only."""
from pathlib import Path
import argparse
import json
import subprocess
import uuid
import time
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
def capture(base,name,steps,language='fr',*,page=6,scan=None,extra=()):
    script=base/'clicks.json';script.write_text(json.dumps(steps),encoding='utf-8')
    args=[renderer,'--capture',output/(name+'.png'),'--history-dir',base/'history','--page',page,
          '--lang',language,'--capture-input',script]
    if scan is not None:
        args.extend(['--scan',scan])
    args.extend(extra)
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
directory=folder/'Sample folder'
directory.mkdir()
(directory/'example.txt').write_text('inside folder',encoding='utf-8')
target='tree:'+str(directory)
capture(base,'folder-menu',[click(target,1)],page=0,scan=folder,extra=('--view','folder','--show-map'))
for tag,page,steps,expected,extra in [
        ('tree-right-click',0,[click(target,1)],directory,()),
        ('folder-right-click',0,[click(target,1)],directory,('--view','folder','--show-map')),
        ('map-right-click',0,[click('map:'+str(directory),1)],directory,('--view','folder','--show-map')),
        ('largest-right-click',1,[click('largest:'+str(selected),1)],selected,()),
        ('actions-click',0,[click('tree:'+str(other)),click('actions-button')],other,())]:
    result=capture(base,tag,[*steps,dict(click('recycle-action'),inspectClick=True)],page=page,scan=folder,extra=extra)
    assert result['recycleClicks']==[str(expected)],result
    assert result['tasks']==[] and latest(base)==[] and expected.exists(),result
    print('PASS: Recycle Bin menu click:',tag)
for tag,steps in [
        ('direct-confirm',[click(target),click('delete-direct')]),
        ('context-confirm',[click(target,1),click('delete-context')]),
        ('largest-confirm',[click('largest:'+str(selected)),click('delete-direct')])]:
    page=1 if tag=='largest-confirm' else 0
    result=capture(base,tag,steps,page=page,scan=folder)
    assert result['confirmingResolution'] and not result['tasks'],result
    assert (directory/'example.txt').read_text()=='inside folder' and selected.exists()
    print('PASS: direct confirmation without recycling:',tag)
result=capture(base,'direct-cancel',[click(target),click('delete-direct'),click('resolution-cancel')],page=0,scan=folder)
assert not result['confirmingResolution'] and not latest(base) and directory.exists(),result
result=capture(base,'access-explorer',[click(target,1),click('access-context')],page=0,scan=folder)
assert result['accessRoot']==str(directory) and result['accessError']==0 and result['accessCount']==0,result
assert not latest(base) and (directory/'example.txt').read_text()=='inside folder'
# Old numeric failures and new HRESULT records should be readable without
# creating oversized files or changing the user's Recycle Bin quota.
entries=[]
for code,name in [(0x80270021,'Access'),(0x80270027,'Busy'),(0x80270038,'Long path'),(0x80270037,'Large folder')]:
    entries.append(dict(schemaVersion=1,id=name,originalPath=str(folder/name),bytes=80*1024**3,
                        state='failed',action='recycle',createdAt=1,readyAt=1,identityRecorded=True,fileId=42,volumeId=7,directory=True,
                        error='Windows operation failed: Windows error '+str(code)))
entries[-1]['windowsError']=0x80270037
blocked=folder/'Access'/'Nested'/'Native'
blocked.mkdir(parents=True)
entries[0].update(error=f'Cannot access {blocked}: Accès refusé. [0x80070005]',windowsError=0x80070005)
entries.append(dict(entries[-1],id='Generic',originalPath=str(directory),windowsError=0,queuedOrder=5,
                    error='Windows cannot recycle this item. Check the drive’s Recycle Bin settings and size limit. Permanent deletion was blocked.'))
(base/'history/history.jsonl').write_text(''.join(json.dumps(e)+'\n' for e in entries),encoding='utf-8')
for tag,steps in [
        ('access-task',[click('row:Access'),click('access-task-button')]),
        ('access-row',[click('access-row:Access')]),
        ('access-menu',[click('row:Access',1),click('access-task-context')])]:
    result=capture(base,tag,steps)
    assert result['accessRoot']==str(blocked) and result['accessError']==0 and result['accessCount']==0,result
result=capture(base,'access-dismiss',[click('access-row:Access'),click('access-close')])
assert 'accessRoot' not in result and latest(base)==entries and blocked.exists(),result
print('PASS: permissions review from Explorer and failed task, exact child path and no automatic changes.')
result=capture(base,'recycle-errors',[click('row:Large folder')])
assert result['unresolvedCount']==len(result['tasks'])==5 and all(e['state']=='failed' for e in result['tasks']),result
for tag,steps in [
        ('failed-direct',[click('delete-row:Generic')]),
        ('failed-context',[click('row:Generic',1),click('permanent-context')]),
        ('force-confirm',[click('row:Generic'),click('force-button')]),
        ('permanent-confirm',[click('row:Generic'),click('permanent-button')])]:
    result=capture(base,tag,steps)
    assert result['confirmingResolution'] and result['unresolvedCount']==5,result
result=capture(base,'filtered-errors',[click('problem-filter'),click('filter:1'),click('row:Large folder')])
assert result['unresolvedCount']==5 and latest(base)==entries,result
result=capture(base,'failed-explorer',[click(target,1),click('force-context')],page=0,scan=folder)
assert result['confirmingResolution'] and latest(base)==entries,result
print('PASS: persistent failures, cause filter, direct and context actions, recoverable and irreversible dialogs.')
if options.selection_only:
    raise SystemExit(0)

# Keep two actual application processes alive on the same history while
# each queues a different item. Release them separately to avoid racing
# the preview-only diagnostics output file.
base=ROOT/'artifacts'/('task-ui-'+uuid.uuid4().hex)
folder=base/'input'/'Sample folder'
folder.mkdir(parents=True)
file=base/'input'/'Sample file.txt'
file.write_text('sample file contents')
(folder/'Nested.txt').write_text('sample nested contents')
(folder/'Added after scan.txt').write_text('new contents after scheduling')
(base/'history').mkdir()
workers=[]
try:
    for index,path in enumerate((file,folder)):
        script=base/f'clicks-{index}.json'
        row='tree:'+str(path)
        script.write_text(json.dumps([click(row,1),click('recycle-action'),
                                       dict(click(row),gate=f'finish-{index}')]),encoding='utf-8')
        workers.append(subprocess.Popen([renderer,'--capture',output/f'concurrent-{index}.png',
            '--history-dir',base/'history','--page','0','--scan',base/'input','--view','folder',
            '--lang','fr','--capture-input',script]))
    deadline=time.monotonic()+60
    while time.monotonic()<deadline:
        if (base/'history/history.jsonl').exists():
            try:
                rows=latest(base)
            except json.JSONDecodeError:
                continue
            if len(rows)==2 and all(r['state']=='trashed' for r in rows):
                break
        time.sleep(.2)
    else:
        raise AssertionError('The two concurrent jobs did not finish in time')
    events=[json.loads(line) for line in (base/'history/history.jsonl').read_text(encoding='utf-8').splitlines()]
    owners={e['owner'] for e in events if e['state']=='running'}
    assert len(owners)==2 and not file.exists() and not folder.exists(),events
finally:
    try:
        for index,process in enumerate(workers):
            (base/'history'/f'finish-{index}').touch()
            assert process.wait(timeout=45)==0
            status=json.loads((base/'history/capture-diagnostics.json').read_text(encoding='utf-8'))
            assert status['inputSteps']==3 and len(status['tasks'])==2,status
    finally:
        for index in range(len(workers)):
            (base/'history'/f'finish-{index}').touch(exist_ok=True)
        invoke([fixtures,'--restore-ui-fixture',base])
print('PASS: two concurrent UI processes, two queue owners, shared journal and restored fixtures.')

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
