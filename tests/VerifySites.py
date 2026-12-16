# FollowerSafeFire - Friendly fire filter for Skyrim Special Edition
# Copyright (C) 2026 YukineLuna
# SPDX-License-Identifier: GPL-3.0-or-later
"""Compare the compiled locator against independently verified SE and AE fixtures.
Usage: python tests/VerifySites.py SkyrimSE.exe version[lib]-*.bin [SiteTest.exe]
"""
import struct
import subprocess
import sys
import tempfile
from pathlib import Path


def addresses(file):
    def read(fmt):
        return struct.unpack("<" + fmt, file.read(struct.calcsize("<" + fmt)))[0]

    def decode(mode, prev):
        if mode == 0:
            return read("Q")
        if mode == 1:
            return prev + 1
        if mode <= 5:
            delta = read("B" if mode < 4 else "H")
            return prev - delta if mode % 2 else prev + delta
        return read("H" if mode == 6 else "I")

    fmt = read("I")
    version = tuple(read("I") for _ in range(4))
    if fmt == 5:
        assert version == (1, 7, 104, 0)
        file.read(64)
        assert read("I") == 8 and read("I") == 0
        count = read("I")
        for index, (rva,) in enumerate(struct.iter_unpack("<I", file.read(count * 4))):
            if rva:
                yield index, rva
        return
    assert fmt == 1 and version == (1, 5, 97, 0)
    file.read(read("I"))
    width, count = read("I"), read("I")
    index = rva = 0
    for _ in range(count):
        tag = read("B")
        scale = width if tag & 128 else 1
        index = decode(tag & 15, index)
        rva = scale * decode((tag >> 4) & 7, rva // scale)
        yield index, rva


game, library = map(Path, sys.argv[1:3])
tester = Path(sys.argv[3]) if len(sys.argv) > 3 else Path(__file__).resolve().parents[1] / "build/out/Release/SiteTest.exe"
image = game.read_bytes()
with library.open("rb") as file:
    ae = file.peek(1)[0] == 5
    db = dict(addresses(file))

pe = struct.unpack_from("<I", image, 60)[0]
assert image[pe:pe+4] == b"PE\0\0"
machine, count, _, _, _, opt = struct.unpack_from("<HHIIIH", image, pe + 4)
assert machine == 0x8664
base = struct.unpack_from("<Q", image, pe + 48)[0]
sections = [struct.unpack_from("<III", image, pe + 24 + opt + 40*i + 12) for i in range(count)]


def at(rva, size):
    for va, length, raw in sections:
        if va <= rva and rva + size <= va + length:
            position = raw + rva - va
            return image[position:position+size]
    raise ValueError(hex(rva))


# Offsets here are regression oracles, never inputs to the plugin.
if ae:
    calls = [(37496, 0xF4), (37496, 0x130), (44001, 0x37A), (44002, 0x163), (44004, 0xDD)]
    combat, finalize, tables, add, stats = 38561, 44017, (207894, 208048), 38786, 38291
    assert at(db[38586]+0x104, 4) == bytes.fromhex("41 8B 45 18")
    assert at(db[38586]+0x438, 4) == bytes.fromhex("41 8B 45 20")
    assert at(db[38626]+0x64, 5) == bytes.fromhex("48 85 F6 0F 84")
    assert at(db[stats], 8) == bytes.fromhex("48 8D 81 60 FF FF FF C3")
else:
    calls = [(36496, 0xF2), (36496, 0x10D), (42832, 0x396), (42833, 0x163), (42835, 0xD5)]
    combat, finalize, tables, add, stats = 37608, 42845, (261401, 261920), 37832, 37342
    assert at(db[37633]+0xC6, 4) == bytes.fromhex("41 8B 47 18")
    assert at(db[37633]+0x322, 4) == bytes.fromhex("41 8B 47 20")
    assert at(db[37672]+0x64, 5) == bytes.fromhex("48 85 F6 0F 84")
    assert at(db[stats], 8) == bytes.fromhex("48 8D 81 68 FF FF FF C3")

expected = []
for i, (caller, offset) in enumerate(calls):
    site = db[caller] + offset
    op, disp = struct.unpack("<Bi", at(site, 5))
    assert op == (0xE8 if i < 2 else 0xE9)
    assert site + 5 + disp == db[combat if i < 2 else finalize]
    expected.append(site)

for table in tables:
    slots = struct.unpack("<QQ", at(db[table]+8, 16))
    assert slots == (base+db[add], base+db[stats])
    expected.append(db[table])

output = subprocess.check_output([tester, game, library], text=True)
assert [int(rva, 16) for rva in output.split("RVAs:")[1].split()] == expected
print(output.strip(), "OK")

if ae:
    # Corrupt only temporary, private copies of the V5 database.
    with tempfile.TemporaryDirectory() as directory:
        bad = Path(directory) / library.name
        for key, value, reason in [
            (combat, 0, "missing"),
            (combat, db[finalize], "matching calls"),
            (finalize, db[combat], "matching tail jump"),
            (add, db[stats], "MagicTarget slots"),
            (tables[1], db[tables[0]], "Duplicate"),
        ]:
            data = bytearray(library.read_bytes())
            struct.pack_into("<I", data, 96 + 4 * key, value)
            bad.write_bytes(data)
            process = subprocess.run([tester, game, bad], capture_output=True, text=True)
            assert process.returncode == 1 and reason in process.stderr, (key, process)
        print("Rejected missing ID, wrong command/tail targets, bad magic slots and duplicate sites")
