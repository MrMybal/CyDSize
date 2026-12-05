"""Offline MCP stdio smoke test against the actual CyDSize executable."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def verify(build, code, defaults=False):
    executable = build / 'bin/Release/cydsize-cli.exe'
    if not executable.is_file():
        executable = build / 'cydsize-cli.exe'
    with tempfile.TemporaryDirectory(prefix='cydsize-mcp080-') as directory:
        command = [str(executable), '--data-dir', directory]
        if not defaults:
            command += ['--documentation-index', str(ROOT / 'sdk/examples/documentation-index.json'),
                        '--code-mode' if code else '--no-code-mode']
        command.append('mcp')
        environment = os.environ.copy()
        environment.pop('CYDSIZE_DOCUMENTATION_INDEX', None)
        environment.pop('CYDSIZE_CODE_MODE', None)
        environment.pop('CYDSIZE_DOCUMENTATION', None)
        process = subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                   stderr=subprocess.PIPE, text=True, encoding='utf-8', env=environment,
                                   creationflags=subprocess.CREATE_NO_WINDOW)
        identifier = 0
        with ThreadPoolExecutor(max_workers=1) as reader:
            def rpc(method, params):
                nonlocal identifier
                identifier += 1
                process.stdin.write(json.dumps({'jsonrpc': '2.0', 'id': identifier,
                                                'method': method, 'params': params}) + '\n')
                process.stdin.flush()
                while True:
                    line = reader.submit(process.stdout.readline).result(timeout=20)
                    if not line:
                        raise AssertionError('MCP ended: ' + process.stderr.read())
                    reply = json.loads(line)
                    if reply.get('id') == identifier:
                        assert 'error' not in reply, reply
                        return reply['result']

            def call(name, args):
                result = rpc('tools/call', {'name': name, 'arguments': args})
                assert not result.get('isError'), result
                return result['structuredContent']

            try:
                assert rpc('initialize', {'protocolVersion': '2025-11-25', 'capabilities': {},
                           'clientInfo': {'name': 'cydsize-offline-test', 'version': '1'}})['serverInfo']['version'] == '0.8.0'
                process.stdin.write('{"jsonrpc":"2.0","method":"notifications/initialized"}\n')
                process.stdin.flush()
                tools = rpc('tools/list', {})['tools']
                assert len(tools) == (6 if code else 5), tools
                assert call('cy_tools_search', {'view': 'categories'})['total_functions'] == 24
                assert len(call('cy_tools_search', {'category': 'reports'})['tools']) == 3
                assert call('cy_tools_describe', {'name': 'volumes.list'})['inputSchema']['type'] == 'object'
                assert 'drives' in call('cy_tools_call', {'name': 'volumes.list'})
                docs = call('cy_tools_search', {'view': 'documentation'})['documentation']
                assert len(docs) == 2
                if defaults:
                    manual = next(item for item in docs if item['kind'] == 'app')
                    from urllib.parse import unquote, urlparse
                    assert Path(unquote(urlparse(manual['uri']).path).lstrip('/')).resolve() == (executable.parent / 'Documentation/Documentation.html').resolve()
                guide = next(item for item in docs if item['kind'] == 'ai')
                assert guide['readable']
                assert 'CyDSize agent guide' in json.dumps(call('cy_resources_read', {'uri': guide['uri']}))
                if code:
                    result = call('cy_tools_execute', {'code':
                        "const a=await tools.call('volumes.list',{});"
                        "const b=await tools.call('documentation.search_help',{text:'scan'});"
                        "return {volumes:a.drives.length,matches:b.matches.length};"})
                    assert result['calls'] == 2 and 'volumes' in result['result'], result
                else:
                    assert 'matches' in call('cy_tools_call', {'name': 'documentation.search_help',
                                              'arguments': {'text': 'scan'}})
                process.stdin.close()
                assert process.wait(timeout=20) == 0, process.stderr.read()
            finally:
                if process.poll() is None:
                    process.kill()
                    process.wait(timeout=10)
        print(f'MCP stdio code_mode={code} defaults={defaults}: discovery/categories/docs/schema/calls OK')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('build', type=Path)
    parser.add_argument('--code-mode', action='store_true')
    parser.add_argument('--defaults', action='store_true', help='Verify released defaults without external configuration')
    arguments = parser.parse_args()
    verify(arguments.build.resolve(), arguments.code_mode or arguments.defaults, arguments.defaults)
