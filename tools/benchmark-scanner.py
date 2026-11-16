"""Alternate old/new metadata scans and verify identical retained totals (no file contents)."""
from pathlib import Path
import argparse
import hashlib
import json
import statistics
import subprocess
import time

parser=argparse.ArgumentParser()
parser.add_argument('path',type=Path)
parser.add_argument('--baseline',type=Path,required=True)
parser.add_argument('--candidate',type=Path,required=True)
parser.add_argument('--rounds',type=int,default=3)
parser.add_argument('--output',type=Path,required=True)
args=parser.parse_args()
assert 1<=args.rounds<=10
rows=[];reference=None
for turn in range(args.rounds):
    cases=[('baseline',args.baseline,['--threads','2']),('candidate',args.candidate,['--threads','auto'])]
    if turn%2:cases.reverse()
    for name,executable,options in cases:
        began=time.perf_counter()
        result=subprocess.run([str(executable.resolve()),'scan',str(args.path.resolve()),'--limit','1',*options],
                              capture_output=True,text=True,encoding='utf-8',check=True,timeout=120)
        value=json.loads(result.stdout)
        totals={key:value[key] for key in ('state','fileCount','folderCount','nodeCount','totalBytes','errorCount','skippedLinks')}
        if reference is None:reference=totals
        assert totals==reference,{'case':name,'expected':reference,'actual':totals}
        row={'case':name,'round':turn+1,'engineSeconds':value['elapsedSeconds'],'wallSeconds':time.perf_counter()-began,
             'workerThreads':value.get('workerThreads',2),'version':value['version'],**totals}
        rows.append(row);print(json.dumps(row),flush=True)
medians={name:statistics.median(row['engineSeconds'] for row in rows if row['case']==name) for name in ('baseline','candidate')}
report={'conditions':'Repeated metadata scans in alternating order; Windows cache is warm. No cache purge or file-content reads.',
        'runs':rows,'medianSeconds':medians,'speedup':medians['baseline']/medians['candidate'],
        'baselineSha256':hashlib.sha256(args.baseline.read_bytes()).hexdigest(),
        'candidateSha256':hashlib.sha256(args.candidate.read_bytes()).hexdigest()}
args.output.parent.mkdir(parents=True,exist_ok=True);args.output.write_text(json.dumps(report,indent=2),encoding='utf-8')
print('Median comparison:',json.dumps({'seconds':medians,'speedup':report['speedup']}))
