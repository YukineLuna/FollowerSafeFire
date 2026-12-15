"""Offline SKSE export/version smoke test. Does not call Load outside the game."""
import ctypes as ct
from pathlib import Path
import sys

class Info(ct.Structure):
    _fields_ = [("infoVersion", ct.c_uint32), ("name", ct.c_char_p), ("version", ct.c_uint32)]

dll = ct.CDLL(str(Path(sys.argv[1]).resolve()))
assert dll.SKSEPlugin_Load
assert ct.c_uint32.in_dll(dll, "SKSEPlugin_Version").value == 1
query = dll.SKSEPlugin_Query
query.argtypes = [ct.c_void_p, ct.POINTER(Info)]
query.restype = ct.c_bool
for runtime, editor, supported in [(0x01050610, 0, True), (0x01050610, 1, False),
                                    (0x01060000, 0, False), (0x01050500, 0, False)]:
    api = (ct.c_uint32 * 12)(0x02000140, runtime, 0, editor)
    info = Info()
    assert query(api, ct.byref(info)) == supported
    assert info.infoVersion == 1 and info.name == b"FollowerSafeFire" and info.version == 0x01000000
print("DLL exports and version gates OK")
