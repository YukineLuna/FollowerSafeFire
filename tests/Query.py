# FollowerSafeFire - Friendly fire filter for Skyrim Special Edition
# Copyright (C) 2026 YukineLuna
# SPDX-License-Identifier: GPL-3.0-or-later
"""Offline SKSE export/version smoke test. Does not call Load outside the game."""
import ctypes as ct
from pathlib import Path
import sys

class Info(ct.Structure):
    _fields_ = [("infoVersion", ct.c_uint32), ("name", ct.c_char_p), ("version", ct.c_uint32)]

dll = ct.CDLL(str(Path(sys.argv[1]).resolve()))
assert dll.SKSEPlugin_Load
metadata = (ct.c_uint32 * (0x310 // 4)).in_dll(dll, "SKSEPlugin_Version")
assert tuple(metadata[:2]) == (1, 0x01010000)
# AE loaders inspect version independence flags instead of calling Query.
assert metadata[0x304 // 4] & 2  # V5
assert metadata[0x308 // 4] == 5  # Address Library + post-629 structs
assert metadata[0x30C // 4] == 0x01050610
query = dll.SKSEPlugin_Query
query.argtypes = [ct.c_void_p, ct.POINTER(Info)]
query.restype = ct.c_bool
for runtime, editor, supported in [
    (0x01050610, 0, True), (0x01050610, 1, False),
    (0x01061410, 0, True), (0x01062800, 0, True),  # 1.6.321, 1.6.640
    (0x01064920, 0, True), (0x010649B0, 0, True),  # Steam and GOG
    (0x01070680, 0, True), (0x01070680, 1, False),
    (0x010400F0, 0, False), (0x01050500, 0, False), (0x02000000, 0, False)
]:
    api = (ct.c_uint32 * 12)(0x02000140, runtime, 0, editor)
    info = Info()
    assert query(api, ct.byref(info)) == supported
    assert info.infoVersion == 1 and info.name == b"FollowerSafeFire" and info.version == metadata[1]
print("DLL exports and version gates OK")
