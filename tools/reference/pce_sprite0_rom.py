"""Make a tiny HuCard that counts VDC sprite 0 collision IRQs in work RAM at $2000.

    python tools/reference/pce_sprite0_rom.py OUT.pce [SPRITE1_DX] [ROWS]

Two 16x16 opaque sprites share a position (or SPRITE1_DX dots apart) and the
VDC's collision IRQ is enabled. The IRQ1 handler reads the status port and
increments $2000 when bit 0 was set. Run it in ours and in Mednafen with
`tools/reference/pce_mednafen.py OUT.pce OUT --frames 120 --headless ...`;
the counter is byte 0 of the work RAM at each frame.
"""
import sys

dx = int(sys.argv[2]) if len(sys.argv) > 2 else 0
rows = int(sys.argv[3]) if len(sys.argv) > 3 else 1

def st0(reg): return bytes((0x03, reg))
def st1(value): return bytes((0x13, value & 0xFF))
def st2(value): return bytes((0x23, value >> 8))
def vdc(reg, value): return st0(reg) + st1(value) + st2(value)
def vram(addr, value): return vdc(0, addr) + vdc(2, value)

code = bytearray()
code += bytes((0x78, 0xD4))              # SEI, CSH
code += bytes((0xA9, 0xFF, 0x53, 0x01))  # TAM0 = $FF: I/O at page 0
code += bytes((0xA9, 0xF8, 0x53, 0x02))  # TAM1 = $F8: work RAM at page 1

# Two 16x16 patterns at VRAM 0 and $40: plane 0's first ROWS rows opaque.
for base in (0, 0x40):
    for off in (0, 0x10, 0x20, 0x30):
        code += vram(base + off, 0xFFFF if off == 0 else 0)
    for row in range(1, rows):
        code += vram(base + row, 0xFFFF)

# SATB at VRAM $100: sprite 0 and sprite 1, patterns 0 and 1.
code += vdc(0, 0x100)
for w in (64, 96, 0, 0, 64, 96 + dx, 2, 0x000F):
    code += vdc(2, w)

for reg, value in ((9, 0), (0x0B, 0x001F), (0x0C, 0x1102), (0x0D, 0x00EF),
                   (0x0E, 0), (5, 0x0041), (0x0F, 0), (0x13, 0x100)):
    code += vdc(reg, value)

code += bytes((0xA9, 0x00, 0x8D, 0x00, 0x20))  # collision count at $2000 = 0
code += bytes((0x58, 0x80, 0xFE))              # CLI; BRA *

assert len(code) < 0x200, hex(len(code))
rom = bytearray(b'\xFF' * 0x2000)
rom[:len(code)] = code

# IRQ1: read the VDC status, count a collision bit, return. handler at $E200.
handler = bytes((0xAD, 0x00, 0x00,  # LDA $0000  (VDC status, clears it)
                 0x29, 0x01,        # AND #$01
                 0xF0, 0x03,        # BEQ +3
                 0xEE, 0x00, 0x20,  # INC $2000
                 0x40))             # RTI
rom[0x200:0x200 + len(handler)] = handler
rom[0x1FF8:0x1FFA] = (0x00, 0xE2)  # IRQ1
rom[0x1FFA:0x1FFC] = (0x00, 0xE2)  # timer (not used)
rom[0x1FFE:0x2000] = (0x00, 0xE0)  # reset

with open(sys.argv[1], 'wb') as fh:
    fh.write(rom)
print('wrote', sys.argv[1], len(code), 'bytes of code; dx', dx, 'rows', rows)
