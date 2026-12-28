#!/usr/bin/env python3
"""Exercise the real ZX80 editor decoder with each temporary ROM overlay result.

Usage: python3 tests/test_zx80_editor.py /path/to/zx80.rom
The ROM is supplied by the tester; it is not included in the project.
This is an instruction-level focused regression, not a gateware simulation.
"""
import re
import sys
from pathlib import Path

assert len(sys.argv) == 2, __doc__
rom = Path(sys.argv[1]).read_bytes()
assert len(rom) == 4096
rtl = (Path(__file__).resolve().parents[1] /
       "cores/zx81/rtl/zx81_autoload.v").read_text()
# Read the actual RTL overlay byte table and key encodings, not a copy of it.
bc_text = re.search(r"zx80_bc=key_step==1 \? 16'h([0-9a-f]+) :\s*run_phase \? 16'h([0-9a-f]+) : 16'h([0-9a-f]+)", rtl)
assert bc_text
enter, run, load = [int(x, 16) for x in bc_text.groups()]
base = {}
for line in rtl.splitlines():
    if "zx80_patch_data=" not in line or "16'h" not in line:
        continue
    left, right = line.split(": zx80_patch_data=", 1)
    for address in re.findall(r"16'h([0-9a-f]+)", left):
        base[int(address, 16)] = right.split(";")[0]
assert set(base) == set(range(0x13f, 0x14a))

def decode(bc, keyword_mode):
    # Minimal Z80 interpreter for the editor's actual CALL, the synthetic
    # keyboard routine, and the decoder leading to $034D.
    regs = dict(A=0x35, B=0, C=0, D=0xc3, E=0x55, H=0x7f, L=0x81)
    cy = z = False
    stack = []
    pc = 0x320
    overlay = {}
    for addr, expr in base.items():
        if expr == "zx80_bc[7:0]":
            overlay[addr] = bc & 255
        elif expr == "zx80_bc[15:8]":
            overlay[addr] = bc >> 8
        else:
            overlay[addr] = int(expr.removeprefix("8'h"), 16)
    def read(addr):
        return overlay.get(addr, rom[addr])
    def byte():
        nonlocal pc
        v = read(pc)
        pc += 1
        return v
    def word():
        lo = byte()
        return lo | (byte() << 8)
    def jr(take):
        nonlocal pc
        delta = byte()
        if take:
            pc += delta if delta < 128 else delta - 256
    def calc(v):
        nonlocal z, cy
        cy = not 0 <= v <= 255
        regs["A"] = v & 255
        z = regs["A"] == 0
    for _ in range(300):
        if pc == 0x34d:
            assert not stack
            return regs["A"]
        if pc == 0x323:
            assert (regs["B"] << 8 | regs["C"]) == bc
            assert regs["D"] == regs["E"] == regs["A"] == 0
            assert (regs["H"] << 8 | regs["L"]) == 0x4022
            assert not cy and z and not stack
        op = byte()
        if op == 0xcd:
            target = word()
            stack.append(pc)
            pc = target
        elif op == 0xc9:
            pc = stack.pop()
        elif op in (1, 0x11, 0x21):
            lo, hi = {1:("C","B"),0x11:("E","D"),0x21:("L","H")}[op]
            regs[lo] = byte()
            regs[hi] = byte()
        elif op == 0xaf:
            calc(0)
        elif op == 0xcb:
            ext = byte()
            if ext == 0x28:  # SRA B
                v = regs["B"]; cy = bool(v & 1)
                regs["B"] = (v >> 1) | (v & 128)
                z = not regs["B"]
            elif ext == 0x19:  # RR C
                v = regs["C"]; c = cy
                cy = bool(v & 1)
                regs["C"] = (v >> 1) | (128 if c else 0)
                z = not regs["C"]
            else:
                raise AssertionError(hex(ext))
        elif op == 0x9f:
            calc(-int(cy))
        elif op == 0xf6:
            calc(regs["A"] | byte())
        elif op == 0x2e:
            regs["L"] = byte()
        elif op == 0x95:
            calc(regs["A"] - regs["L"])
        elif op == 0x85:
            calc(regs["A"] + regs["L"])
        elif op == 0x37:
            cy = True
        elif op == 0x38:
            jr(cy)
        elif op == 0x20:
            jr(not z)
        elif op == 0x28:
            jr(z)
        elif op == 0x30:
            jr(not cy)
        elif op == 0x0c:
            regs["C"] = (regs["C"] + 1) & 255
            z = not regs["C"]
        elif op == 0x48:
            regs["C"] = regs["B"]
        elif op == 0x2d:
            regs["L"] = (regs["L"] - 1) & 255
            z = not regs["L"]
        elif op == 0x5f:
            regs["E"] = regs["A"]
        elif op == 0x19:
            v = (regs["H"] << 8 | regs["L"]) + (regs["D"] << 8 | regs["E"])
            regs["H"], regs["L"] = (v >> 8) & 255, v & 255
            cy = v > 65535
        elif op == 0x7e:
            regs["A"] = read(regs["H"] << 8 | regs["L"])
        elif op == 0xfd:
            assert byte() == 0xcb and byte() == 1 and byte() == 0x56
            z = not keyword_mode  # BIT 2,(IY+1) in the ROM
        elif op == 0xc6:
            calc(regs["A"] + byte())
        elif op == 0xfe:
            v = regs["A"] - byte()
            cy, z = v < 0, v == 0
        else:
            raise AssertionError(f"unexpected opcode {op:02x} at {pc-1:04x}")
    raise AssertionError("decoder did not reach $034D")

for bc, char, token, label in ((load,0x3c,0xfc,"W/LOAD"),(run,0x37,0xf7,"R/RUN"),(enter,0x76,0x76,"NEW LINE")):
    assert decode(bc,False)==char
    assert decode(bc,True)==token
    print(f"PASS: {label}: BC={bc:04X}, character={char:02X}, keyword-mode token={token:02X}")
