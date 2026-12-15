"""Validate the 1.5.97 patch sites against a local, unmodified SE executable.
Usage: python tests/VerifySites.py SkyrimSE.exe version-1-5-97-0.bin
"""
import re
import struct
import sys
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

    assert read("I") == 1
    assert [read("I") for _ in range(4)] == [1, 5, 97, 0]
    file.read(read("I"))
    width, count = read("I"), read("I")
    index = rva = 0
    for _ in range(count):
        tag = read("B")
        scale = width if tag & 128 else 1
        index = decode(tag & 15, index)
        rva = scale * decode((tag >> 4) & 7, rva // scale)
        yield index, rva


image = Path(sys.argv[1]).read_bytes()
with Path(sys.argv[2]).open("rb") as file:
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


code = (Path(__file__).resolve().parents[1] / "src/Plugin.cpp").read_text(encoding="utf-8")
calls = re.findall(r"hook(<true>)?\((\d+), (0x[\dA-F]+), (\d+),", code)
assert len(calls) == code.count("ok &= hook") == 6
assert {int(c) for tail, c, _, t in calls if tail and t == '42845'} == {42832, 42833, 42835}
for tail, caller, offset, target in calls:
    site = db[int(caller)] + int(offset, 16)
    op, disp = struct.unpack("<Bi", at(site, 5))
    assert op == (0xE9 if tail else 0xE8) and site + 5 + disp == db[int(target)], (caller, offset, target)

# The physical response can recover an actor from sourceRef if aggressor is
# absent. Check both offsets and the null-attacker exit in the reaction code.
assert at(db[37633]+0xC6, 4) == bytes.fromhex("41 8B 47 18")
assert at(db[37633]+0x322, 4) == bytes.fromhex("41 8B 47 20")
assert at(db[37672]+0x64, 5) == bytes.fromhex("48 85 F6 0F 84")
for table in (261401, 261920):
    slots = struct.unpack("<QQ", at(db[table]+8, 16))
    assert slots == (base+db[37832], base+db[37342])
assert at(db[37342], 8) == bytes.fromhex("48 8D 81 68 FF FF FF C3")
print("Verified 3 Populate tails, 3 calls, source offsets, null check and both MagicTarget tables")
