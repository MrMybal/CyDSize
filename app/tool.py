"""CyDSize's CyToolsCore adapter. Native C++ owns all disk enumeration."""
from pathlib import Path
import os
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'sdk' / 'python'))
from cydsize import Client, ScanError
from cytools_core import Runtime, load_manifest, CyToolError
from cytools_core.transports.cli import run_cli


def create_runtime(data_dir, **options):
    runtime = Runtime(load_manifest(Path(__file__).with_name('CyTool.json')), data_dir, **options)

    def native_client():
        try:
            return Client()
        except FileNotFoundError as error:
            raise CyToolError('MissingDependency', str(error), recoverable=True) from None

    def list_drives(context, parameters):
        context.cancellation.check()
        return {'drives': native_client().drives()}

    def scan_directory(context, parameters):
        context.cancellation.check()
        report = context.path('outputs/report.json')
        csv = context.path('outputs/report.csv')
        context.progress(0, currentStep='Enumerating directory metadata')

        def progress(value):
            context.cancellation.check()
            context.progress(0, currentStep=f"{value.get('files', 0)} files / {value.get('bytes', 0)} logical bytes")

        try:
            summary = native_client().scan(parameters['path'], threads=parameters['threads'],
                max_nodes=parameters['maxNodes'], limit=parameters['limit'],
                json_output=report, csv_output=csv,
                check_cancelled=context.cancellation.check, on_progress=progress)
        except (ScanError, ValueError, OSError) as error:
            raise CyToolError('ScanFailed', str(error), recoverable=True) from None
        context.cancellation.check()
        context.progress(100, currentStep=summary['state'])
        return {'file': str(report), 'mimeType': 'application/json', 'csv': str(csv), 'summary': summary}

    runtime.register('list_drives', list_drives)
    runtime.register('scan_directory', scan_directory,
        estimate=lambda p, _backend, _model: {'ramBytes': 64 * 1024**2 + p['maxNodes'] * 300, 'cpuThreads': p['threads']})
    return runtime


if __name__ == '__main__':
    args = sys.argv[1:]
    if '--data-dir' not in args:
        args = ['--data-dir', str(ROOT / 'data' / 'mcp'), *args]
    def local_runtime(data_dir, **options):
        runtime = create_runtime(data_dir, **options)
        # A user launching this local CLI/MCP explicitly grants metadata reads
        # as their Windows account. Supplied authenticated identities keep
        # their own permissions; no remote identity is granted access here.
        if not os.environ.get('CYTOOLS_TOKEN'):
            credential = runtime.create_client('local-cydsize', ['filesystemExternal'])
            os.environ['CYTOOLS_TOKEN'] = credential['token']
        return runtime
    raise SystemExit(run_cli(local_runtime, args))
