"""Compatibility launcher for installations using the historical Python entry point."""
import argparse
from contextlib import closing
import json
import os
from pathlib import Path
import shutil
import sqlite3
import subprocess
import sys
import tempfile
import uuid


ROOT = Path(__file__).resolve().parents[1]


def executable():
    for candidate in (ROOT / 'cydsize-cli.exe', ROOT / 'build/native/bin/Release/cydsize-cli.exe'):
        if candidate.is_file():
            return candidate
    raise FileNotFoundError('Build or install cydsize-cli.exe first.')


def migrate_reports(arguments):
    parser = argparse.ArgumentParser(description='Import retained reports from an older CyDSize job database')
    parser.add_argument('source', type=Path, help='Directory containing state.sqlite3 and Workspaces')
    parser.add_argument('--data-dir', type=Path, default=ROOT / 'data' / 'automation')
    options = parser.parse_args(arguments)
    source = options.source.resolve(strict=True)
    workspace = (source / 'Workspaces').resolve()
    destination = options.data_dir.resolve() / 'jobs'
    subprocess.run([executable(), '--data-dir', options.data_dir, 'diagnose'],
                   stdout=subprocess.DEVNULL, check=True)
    database = (source / 'state.sqlite3').as_uri() + '?mode=ro'
    imported = skipped = 0
    with closing(sqlite3.connect(database, uri=True)) as db:
        rows = db.execute("SELECT id, value FROM records WHERE kind='jobs'")
        for identifier, raw in rows:
            key = uuid.UUID(identifier).hex
            job = json.loads(raw)
            target = destination / key
            if target.exists():
                skipped += 1
                continue
            progress = job.get('progress') or {}
            if not isinstance(progress, dict):
                progress = {}
            result = {'jobId': identifier, 'state': job.get('state'), 'progress': progress}
            with tempfile.TemporaryDirectory(dir=destination, prefix='import-') as temporary:
                stage = Path(temporary) / 'record'
                stage.mkdir()
                if result['state'] == 'Completed':
                    outputs = job.get('outputs') or {}
                    for field, name in (('file', 'report.json'), ('csv', 'report.csv')):
                        original = outputs.get(field)
                        report = Path(original).resolve() if isinstance(original, str) else None
                        if not report or not report.is_relative_to(workspace) or not report.is_file():
                            result['artifactsDeleted'] = True
                            break
                        shutil.copyfile(report, stage / name)
                    if result.get('artifactsDeleted'):
                        (stage / 'report.json').unlink(missing_ok=True)
                        (stage / 'report.csv').unlink(missing_ok=True)
                    else:
                        summary = outputs.get('summary') or {}
                        complete = len(json.dumps(summary, ensure_ascii=False).encode()) <= 256 * 1024
                        if not complete:
                            summary = {key: value for key, value in summary.items() if not isinstance(value, list)}
                        result['outputs'] = {'file': str(target / 'report.json'), 'csv': str(target / 'report.csv'),
                                             'summary': summary, 'summaryComplete': complete, 'mimeType': 'application/json'}
                elif result['state'] not in ('Failed', 'Cancelled'):
                    result['state'] = 'Interrupted'
                (stage / 'job.json').write_text(json.dumps(result, ensure_ascii=False), encoding='utf-8')
                stage.rename(target)
            imported += 1
    print(json.dumps({'imported': imported, 'alreadyPresent': skipped}))
    return 0


def main(args):
    if args and args[0] == 'migrate-reports':
        return migrate_reports(args[1:])
    if '--data-dir' not in args and '--connect' not in args:
        args = ['--data-dir', str(ROOT / 'data' / 'mcp'), *args]
    return subprocess.call([executable(), *args])


if __name__ == '__main__':
    try:
        raise SystemExit(main(sys.argv[1:]))
    except (OSError, ValueError, sqlite3.Error, subprocess.CalledProcessError) as error:
        print(json.dumps({'error': str(error)}), file=sys.stderr)
        raise SystemExit(1)
