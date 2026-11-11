"""Build the non-distributed, hidden native UI capture renderer."""
from build import cmake_path, run

run([cmake_path(), '--build', 'build/native', '--config', 'Release', '--target', 'cydsize-ui-preview', '--parallel', '4'])
