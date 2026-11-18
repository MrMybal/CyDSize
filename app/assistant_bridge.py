"""Owned native-UI companion: AIChat discovery and local Core jobs, no server setup."""
from pathlib import Path
import ctypes
from ctypes import wintypes
import json
import os
import sys
import tempfile
import shutil
import threading
import time

# Embedded Python deliberately excludes the script directory from its default path.
# Load only this shipped application's adapters, independent of the working directory.
sys.path.insert(0, str(Path(__file__).resolve().parent))

from cytools_core import Runtime
from cytools_core.transports.api import LocalClient
from assistant_service import Registry, manifest, AssistantRedactor
from assistant_vendor.aichat.providers.base import Delta


def run(request_file, registry_factory=Registry):
    request_file = Path(request_file)
    folder = request_file.parent
    request = json.loads(request_file.read_text(encoding='utf-8'))
    kernel = ctypes.WinDLL('kernel32', use_last_error=True)
    kernel.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
    kernel.OpenProcess.restype = wintypes.HANDLE
    kernel.WaitForSingleObject.argtypes = [wintypes.HANDLE, wintypes.DWORD]
    kernel.CloseHandle.argtypes = [wintypes.HANDLE]
    kernel.ReplaceFileW.argtypes = [wintypes.LPCWSTR, wintypes.LPCWSTR, wintypes.LPCWSTR,
                                    wintypes.DWORD, wintypes.LPVOID, wintypes.LPVOID]
    kernel.ReplaceFileW.restype = wintypes.BOOL
    parent = kernel.OpenProcess(0x100000, False, request['parentPid'])
    state = {'state': 'Connecting', 'answer': '', 'error': ''}
    redactor = AssistantRedactor()
    chunks = []
    chunks_lock = threading.Lock()

    def cancelled():
        return (folder / 'cancel').exists() or not parent or kernel.WaitForSingleObject(parent, 0) == 0

    def report(**values):
        state.update(values)
        temporary = folder / 'status.tmp'
        destination = folder / 'status.json'
        temporary.write_text(json.dumps(redactor.clean(state), ensure_ascii=False), encoding='utf-8')
        deadline = time.monotonic() + .5
        while True:
            try:
                os.replace(temporary, destination)
                return
            except OSError as error:
                if getattr(error, 'winerror', None) not in (5, 32, 33):
                    raise
                # MoveFileEx (os.replace) can fail even with FILE_SHARE_DELETE.
                # ReplaceFileW preserves that reader's open snapshot on NTFS.
                if kernel.ReplaceFileW(str(destination), str(temporary), None, 0, None, None):
                    return
                if time.monotonic() >= deadline:
                    raise
                time.sleep(.025)

    def take_chunks():
        with chunks_lock:
            text = ''.join(chunks)
            chunks.clear()
            return text

    try:
        temporary = Path(tempfile.mkdtemp(prefix='core-', dir=folder)).resolve()
        try:
            registry = registry_factory(Path(temporary) / 'workspace')
            redactor.values.extend(getattr(registry, 'redactor', redactor).values)
            runtime = Runtime(manifest(), Path(temporary) / 'runtime')
            session = None

            def handle(context, parameters):
                context.cancellation.check()
                if parameters['action'] == 'detect':
                    result = registry.detect(context.cancellation)
                    context.cancellation.check()
                    return {'providers': result}
                length = 0
                def delta(channel, text):
                    nonlocal length
                    context.cancellation.check()
                    if channel == Delta.TEXT and text:
                        with chunks_lock:
                            length += len(text)
                            if length > 500000:
                                raise RuntimeError('Assistant answer exceeded the display limit')
                            chunks.append(text)
                return {'result': registry.chat(parameters, context, delta)}

            runtime.register('assistant', handle)
            try:
                runtime.start()
                client = LocalClient(runtime, runtime.authenticate(runtime.create_client('native-assistant')['token']))
                if cancelled():
                    report(state='Cancelled')
                    return 0
                session = client.call('CreateSession', temporary=True)['sessionId']
                job = client.call('SubmitJob', sessionId=session, operationId='assistant', priority='Interactive',
                                  executionTimeout=195, parameters={key: request[key] for key in
                                  ('action', 'provider', 'model', 'prompt', 'context') if key in request})
                stopping = False
                deadline = time.monotonic() + 205
                while True:
                    if cancelled() or time.monotonic() > deadline:
                        if not stopping:
                            client.call('CancelJob', jobId=job['jobId'])
                            if request['action'] == 'send':
                                provider = registry.providers.get(request.get('provider'))
                                if provider:
                                    provider.cancel()
                            stopping = True
                            report(state='Cancelling')
                    job = client.call('GetJob', jobId=job['jobId'])
                    status = job['state']
                    if status in ('Completed', 'Failed', 'Cancelled'):
                        if stopping or status == 'Cancelled':
                            report(state='Cancelled', answer='')
                            return 0
                        if status == 'Failed':
                            report(state='Failed', answer=state['answer'] + take_chunks(),
                                   error=str(job.get('error', {}).get('message', 'Assistant request failed')))
                            return 1
                        outputs = job.get('outputs', {})
                        if request['action'] == 'detect':
                            report(state='Completed', providers=outputs['providers'])
                        else:
                            result = outputs['result']
                            report(state='Completed', answer=result['text'], nativeId=result.get('nativeId', ''),
                                   model=result.get('model', ''), transport=result.get('transport', ''))
                        return 0
                    if not stopping:
                        text = take_chunks()
                        if text:
                            report(state='Running', answer=state['answer'] + text)
                    time.sleep(.1)
            finally:
                registry.close()
                if session:
                    try:
                        client.call('FinishTask', sessionId=session, cancelRunning=True)
                    except Exception:
                        report(state='Failed', error='CyToolsCore task cleanup could not be confirmed')
                runtime.close()
        finally:
            if temporary.parent != folder.resolve():
                raise RuntimeError('Assistant workspace is outside its owned request directory')
            # Windows can retain a just-closed process working directory briefly.
            # Avoid TemporaryDirectory's recursive retry on a locked directory.
            for attempt in range(20):
                try:
                    shutil.rmtree(temporary)
                    break
                except FileNotFoundError:
                    break
                except OSError:
                    if attempt==19:
                        raise RuntimeError('Assistant workspace cleanup could not be confirmed') from None
                    time.sleep(.1)
    except Exception as error:
        report(state='Failed', error=str(error))
        return 1
    finally:
        if parent:
            kernel.CloseHandle(parent)


if __name__ == '__main__':
    try:
        raise SystemExit(run(sys.argv[1]))
    except Exception:
        raise SystemExit(2)
