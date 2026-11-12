"""CyDSize vault adapter for the unchanged AIChat HTTP providers."""
import ctypes
from ctypes import wintypes
import os

ENVIRONMENT = {'openai': 'OPENAI_API_KEY', 'openrouter': 'OPENROUTER_API_KEY',
               'anthropic': 'ANTHROPIC_API_KEY', 'openai-compatible': 'AICHAT_OPENAI_COMPATIBLE_KEY'}


def resolve(provider_id):
    variable = ENVIRONMENT.get(provider_id)
    if variable and os.environ.get(variable, '').strip():
        return os.environ[variable].strip()
    if os.name != 'nt' or provider_id not in ENVIRONMENT:
        return ''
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
    if not api.CredReadW('CyDSize/AI/' + provider_id, 1, 0, ctypes.byref(value)):
        return ''
    try:
        return ctypes.string_at(value.contents.CredentialBlob, value.contents.CredentialBlobSize).decode('utf-8')
    finally:
        api.CredFree(value)


def status(provider_id):
    variable = ENVIRONMENT.get(provider_id, '')
    environment = bool(variable and os.environ.get(variable, '').strip())
    configured = bool(resolve(provider_id))
    return {'configured': configured, 'source': 'environment' if environment else 'stored' if configured else 'none',
            'environmentVariable': variable, 'encrypted': configured and not environment}
