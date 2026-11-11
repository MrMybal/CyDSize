"""Check the elevation requirement in the compiled EXE without launching it."""
import ctypes
from ctypes import wintypes
from pathlib import Path
import sys
import xml.etree.ElementTree as ET

kernel = ctypes.WinDLL('kernel32', use_last_error=True)
kernel.LoadLibraryExW.argtypes = [wintypes.LPCWSTR, wintypes.HANDLE, wintypes.DWORD]
kernel.LoadLibraryExW.restype = wintypes.HMODULE
kernel.FindResourceW.argtypes = [wintypes.HMODULE, ctypes.c_void_p, ctypes.c_void_p]
kernel.FindResourceW.restype = wintypes.HANDLE
kernel.SizeofResource.argtypes = [wintypes.HMODULE, wintypes.HANDLE]
kernel.SizeofResource.restype = wintypes.DWORD
kernel.LoadResource.argtypes = [wintypes.HMODULE, wintypes.HANDLE]
kernel.LoadResource.restype = wintypes.HANDLE
kernel.LockResource.argtypes = [wintypes.HANDLE]
kernel.LockResource.restype = ctypes.c_void_p
kernel.FreeLibrary.argtypes = [wintypes.HMODULE]
kernel.FreeLibrary.restype = wintypes.BOOL


def verify(path):
    # Load resources as data: no code is executed and no elevation is requested.
    module = kernel.LoadLibraryExW(str(path.resolve()), None, 0x02 | 0x20)
    if not module:
        raise ctypes.WinError(ctypes.get_last_error())
    try:
        resource = kernel.FindResourceW(module, 1, 24)  # EXE manifest, RT_MANIFEST
        if not resource:
            raise ctypes.WinError(ctypes.get_last_error())
        size = kernel.SizeofResource(module, resource)
        handle = kernel.LoadResource(module, resource)
        data = kernel.LockResource(handle) if handle else None
        if not data or not size:
            raise ctypes.WinError(ctypes.get_last_error())
        manifest = ET.fromstring(ctypes.string_at(data, size))
        levels = manifest.findall('.//{urn:schemas-microsoft-com:asm.v3}requestedExecutionLevel')
        if len(levels) != 1 or levels[0].get('level') != 'requireAdministrator' or levels[0].get('uiAccess') != 'false':
            raise RuntimeError(f'{path}: missing mandatory administrator manifest')
        print(f'PASS: {path} embeds requireAdministrator, uiAccess=false')
    finally:
        kernel.FreeLibrary(module)


if __name__ == '__main__':
    root = Path(__file__).resolve().parents[1]
    for executable in sys.argv[1:] or [root / 'build/native/bin/Release/CyDSize.exe']:
        verify(Path(executable))
