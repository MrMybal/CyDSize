"""CyDSize's Python SDK. All filesystem analysis runs in the native C++ CLI."""
from __future__ import annotations
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
from queue import Empty, Queue
import subprocess
from typing import Callable

__version__ = '0.2.11'


class ScanError(RuntimeError):
    pass


class Client:
    def __init__(self, executable: str | Path | None = None):
        candidates = []
        if executable is not None:
            candidates.append(Path(executable))
        elif os.environ.get('CYDSIZE_CLI'):
            candidates.append(Path(os.environ['CYDSIZE_CLI']))
        else:
            for root in Path(__file__).resolve().parents:
                candidates.extend((root / 'cydsize-cli.exe', root / 'build/native/bin/Release/cydsize-cli.exe'))
        self.executable = next((path.resolve() for path in candidates if path.is_file()), None)
        if self.executable is None:
            raise FileNotFoundError('Cannot find cydsize-cli.exe. Pass executable= or set CYDSIZE_CLI.')

    def drives(self) -> list[dict]:
        result = subprocess.run([str(self.executable), 'drives'], capture_output=True, check=True,
                                encoding='utf-8', creationflags=subprocess.CREATE_NO_WINDOW)
        return json.loads(result.stdout)

    def scan(self, path: str | Path, *, threads: int = 2, max_nodes: int = 80_000_000,
             limit: int = 100, json_output: str | Path | None = None,
             csv_output: str | Path | None = None,
             check_cancelled: Callable[[], None] | None = None,
             on_progress: Callable[[dict], None] | None = None) -> dict:
        """Return a logical-size report. check_cancelled may raise to stop the native
        process; the child is always reaped before this method returns or raises.
        Scan errors inside subfolders are reported by partial/errorCount in the result.
        """
        if type(threads) is not int or not 1 <= threads <= 8:
            raise ValueError('threads must be an integer between 1 and 8')
        if type(max_nodes) is not int or not 1 <= max_nodes <= 100_000_000:
            raise ValueError('max_nodes must be between 1 and 100000000')
        if type(limit) is not int or not 1 <= limit <= 100_000:
            raise ValueError('limit must be between 1 and 100000')
        target = Path(os.path.abspath(path))
        if not target.is_dir():
            raise ValueError('Choose a directory or a drive')
        args = [str(self.executable), 'scan', str(target), '--threads', str(threads),
                '--max-nodes', str(max_nodes), '--limit', str(limit)]
        if json_output is not None:
            args.extend(('--json', str(Path(json_output).resolve())))
        if csv_output is not None:
            args.extend(('--csv', str(Path(csv_output).resolve())))
        if on_progress is not None:
            args.append('--progress')
        with subprocess.Popen(args, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                              encoding='utf-8', creationflags=subprocess.CREATE_NO_WINDOW) as process:
            lines = Queue()

            def read_stderr():
                try:
                    for line in process.stderr:
                        lines.put(line)
                finally:
                    lines.put(None)

            with ThreadPoolExecutor(max_workers=2) as readers:
                try:
                    stdout = readers.submit(process.stdout.read)
                    stderr = readers.submit(read_stderr)
                    diagnostics = []
                    while True:
                        if check_cancelled is not None:
                            check_cancelled()
                        try:
                            line = lines.get(timeout=.1)
                        except Empty:
                            continue
                        if line is None:
                            break
                        if on_progress is not None:
                            try:
                                update = json.loads(line)
                            except ValueError:
                                update = None
                            if isinstance(update, dict) and 'files' in update and 'bytes' in update:
                                on_progress(update)
                                continue
                        diagnostics.append(line)
                    stderr.result()
                    while process.poll() is None:
                        if check_cancelled is not None:
                            check_cancelled()
                        try:
                            process.wait(timeout=.1)
                        except subprocess.TimeoutExpired:
                            continue
                    if process.returncode not in (0, 3):
                        raise ScanError(''.join(diagnostics).strip() or f'Native scanner exited with code {process.returncode}')
                    return json.loads(stdout.result())
                finally:
                    if process.poll() is None:
                        process.terminate()
