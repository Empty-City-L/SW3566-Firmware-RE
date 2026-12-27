#!/usr/bin/env python3
"""Build a synthetic ELF32 RISC-V executable from ESP application segments.

Addresses come from the parsed image headers (see analysis/metadata/image_parse.json);
nothing is guessed. Program headers let Ghidra map each segment at its real VMA.
"""
import json
import os
import struct
import sys

EM_RISCV = 243
PT_LOAD = 1
PF_X, PF_W, PF_R = 1, 2, 4

out_dir = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
img = json.load(open(os.path.join(out_dir, "analysis", "metadata", "image_parse.json"), encoding="utf-8"))
app = next(i for i in img["images"] if i["label"].startswith("factory"))
data = open(os.path.join(out_dir, "original", "SW3566_v2_basic.merged.bin"), "rb").read()

exec_addrs = {0x40380000, 0x42000020, 0x40383C28, 0x50000000}
segs = []
for s in app["segments"]:
    flags = PF_R | (PF_W if s["load_addr"] in (0x3FC92400,) else 0)
    if s["load_addr"] in exec_addrs:
        flags |= PF_X
    segs.append((s["load_addr"], s["data_off"], s["length"], flags))

ehsize, phentsize = 52, 32
phoff = ehsize
hdr_end = ehsize + phentsize * len(segs)
# place segment data after headers, aligned to 16
offset = hdr_end
placed = []
for vaddr, foff, ln, flags in segs:
    offset = (offset + 15) & ~15
    placed.append((vaddr, foff, ln, flags, offset))
    offset += ln
blob = bytearray(offset)

e_ident = b"\x7fELF" + bytes([1, 1, 1, 0]) + bytes(8)
ehdr = e_ident + struct.pack("<HHIIIIIHHHHHH",
                             2, EM_RISCV, 1, int(app["entry_addr"], 16),
                             phoff, 0, 0, ehsize, phentsize,
                             len(segments := placed), 0, 0, 0)
blob[:ehsize] = ehdr
for i, (vaddr, foff, ln, flags, poff) in enumerate(placed):
    ph = struct.pack("<IIIIIIII", PT_LOAD, poff, vaddr, vaddr, ln, ln, flags, 4)
    blob[phoff + i * phentsize: phoff + (i + 1) * phentsize] = ph
    blob[poff:poff + ln] = data[foff:foff + ln]

path = os.path.join(out_dir, "analysis", "app_segments.elf")
open(path, "wb").write(blob)
print("wrote", path, len(blob))
for vaddr, foff, ln, flags, poff in placed:
    print(f"  vaddr 0x{vaddr:08x} len 0x{ln:06x} file 0x{foff:06x} flags R{bool(flags & PF_W) and 'W' or ''}{bool(flags & PF_X) and 'X' or ''}")
