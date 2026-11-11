"""Build and run a separate consumer of the installed C++ SDK."""
from build import ROOT, cmake_path, run
cmake = cmake_path()
run([cmake, '-S', 'sdk/examples', '-B', 'build/consumer', '-G', 'Visual Studio 17 2022', '-A', 'x64',
     '-DCMAKE_PREFIX_PATH=' + str(ROOT / 'dist/CyDSize/sdk/cpp')])
run([cmake, '--build', 'build/consumer', '--config', 'Release'])
run([ROOT / 'build/consumer/Release/cydsize-sdk-example.exe', ROOT / 'include'])
run([ROOT / 'build/consumer/Release/cydsize-trash-sdk-example.exe', ROOT / 'build/consumer/sdk-history'])
