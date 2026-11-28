"""Build the hidden native UI renderer and SDK discovery probe for local tests."""
from build import cmake_path, run

run([cmake_path(), '--build', 'build/native', '--config', 'Release', '--target',
     'cydsize-ui-preview', 'cydsize-mcp-probe', '--parallel', '4'])
