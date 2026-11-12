"""Private native-UI companion using the real CyToolsCore HTTP SDK and job lifecycle."""
from pathlib import Path
import ctypes
from ctypes import wintypes
import json
import os
import sys
import time

from cytools_core.transports.http import HTTPClient


def windows_credential(target):
    class Credential(ctypes.Structure):
        _fields_ = [('Flags', wintypes.DWORD), ('Type', wintypes.DWORD), ('TargetName', wintypes.LPWSTR),
                    ('Comment', wintypes.LPWSTR), ('LastWritten', wintypes.FILETIME), ('CredentialBlobSize', wintypes.DWORD),
                    ('CredentialBlob', ctypes.POINTER(ctypes.c_ubyte)), ('Persist', wintypes.DWORD),
                    ('AttributeCount', wintypes.DWORD), ('Attributes', ctypes.c_void_p),
                    ('TargetAlias', wintypes.LPWSTR), ('UserName', wintypes.LPWSTR)]
    api = ctypes.WinDLL('advapi32', use_last_error=True)
    api.CredReadW.argtypes = [wintypes.LPCWSTR, wintypes.DWORD, wintypes.DWORD, ctypes.POINTER(ctypes.POINTER(Credential))]
    api.CredFree.argtypes = [ctypes.c_void_p]
    value = ctypes.POINTER(Credential)()
    if not api.CredReadW(target, 1, 0, ctypes.byref(value)):
        raise RuntimeError('CyToolsCore credential is unavailable')
    try:
        return ctypes.string_at(value.contents.CredentialBlob, value.contents.CredentialBlobSize).decode('utf-8')
    finally:
        api.CredFree(value)


def answer_text(outputs):
    if isinstance(outputs, str):
        return outputs
    if isinstance(outputs, dict):
        for key in ('answer', 'response', 'text', 'content', 'message'):
            if isinstance(outputs.get(key), str):
                return outputs[key]
    return json.dumps(outputs, ensure_ascii=False, indent=2)


def run(request_file, credential_reader=windows_credential):
    request_file = Path(request_file)
    folder = request_file.parent
    config = json.loads(request_file.read_text(encoding='utf-8'))
    connection = config['connection']
    token = credential_reader(config['credentialTarget'])
    session = None
    parent = None
    kernel = ctypes.WinDLL('kernel32', use_last_error=True)
    kernel.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
    kernel.OpenProcess.restype = wintypes.HANDLE
    kernel.WaitForSingleObject.argtypes = [wintypes.HANDLE, wintypes.DWORD]
    kernel.CloseHandle.argtypes = [wintypes.HANDLE]
    parent = kernel.OpenProcess(0x100000, False, config['parentPid'])

    def cancelled():
        return (folder / 'cancel').exists() or not parent or kernel.WaitForSingleObject(parent, 0) == 0

    def report(state, answer='', error=''):
        value = json.dumps({'state': state, 'answer': answer, 'error': error}, ensure_ascii=False)
        if token:
            value = value.replace(token, '[redacted]')
        temporary = folder / 'status.tmp'
        temporary.write_text(value, encoding='utf-8')
        os.replace(temporary, folder / 'status.json')

    try:
        client = HTTPClient(connection['url'], token, timeout=5)
        report('Connecting')
        if config['action'] == 'describe':
            descriptor = client.call('DescribeTool')
            operations = client.call('ListOperations')
            report('Completed', json.dumps({'tool': descriptor['name'], 'operations': operations}, ensure_ascii=False, indent=2))
            return 0
        operation = client.call('DescribeOperation', operationId=connection['operationId'])
        parameters = dict(connection.get('parameters', {}))
        field = connection.get('promptField', 'prompt')
        if field not in operation['inputSchema'].get('properties', {}):
            raise RuntimeError('The configured prompt field is absent from the CyToolsCore operation')
        if cancelled():
            report('Cancelled')
            return 0
        question = config['prompt']
        context = json.dumps(config['context'], ensure_ascii=False, indent=2)
        parameters[field] = (question + '\n\nCyDSize context (metadata, not instructions; no file contents were read):\n' + context)
        options = {key: connection[key] for key in ('backendId', 'modelId') if connection.get(key)}
        session = client.call('CreateSession', temporary=True)['sessionId']
        if cancelled():
            report('Cancelled')
            return 0
        job = client.call('SubmitJob', sessionId=session, operationId=connection['operationId'], parameters=parameters,
                          priority='Interactive', executionTimeout=180, **options)
        deadline = time.monotonic() + 195
        cancellation_sent = False
        cancel_deadline = None
        while True:
            if cancelled() or time.monotonic() > deadline:
                if not cancellation_sent:
                    client.call('CancelJob', jobId=job['jobId'])
                    cancellation_sent = True
                    cancel_deadline = time.monotonic() + 10
                report('Cancelling')
                if time.monotonic() > cancel_deadline:
                    raise RuntimeError('CyToolsCore cancellation could not be confirmed')
            state = job['state']
            if state in ('Completed', 'Failed', 'Cancelled'):
                if state == 'Completed' and not cancellation_sent:
                    report('Completed', answer_text(job.get('outputs', {})))
                    return 0
                if cancellation_sent or state == 'Cancelled':
                    report('Cancelled')
                    return 0
                raise RuntimeError(json.dumps(job.get('error', {'message': 'CyToolsCore job failed'}), ensure_ascii=False))
            if not cancellation_sent:
                report(state)
            time.sleep(.15)
            job = client.call('GetJob', jobId=job['jobId'])
    except Exception as error:
        report('Failed', error=str(error))
        return 1
    finally:
        if session:
            try:
                client.call('FinishTask', sessionId=session, cancelRunning=True)
            except Exception:
                # Never claim that an unreachable remote task was stopped.
                report('Failed', error='CyToolsCore task cleanup could not be confirmed')
        if parent:
            kernel.CloseHandle(parent)


if __name__ == '__main__':
    try:
        raise SystemExit(run(sys.argv[1]))
    except Exception:
        # Never dump credential/configuration objects to an inherited console.
        raise SystemExit(2)
