#!/usr/bin/env python3
"""Write one tiny home-made game per console. Each just fills the screen with a
colour, which is enough to show that the right emulator started and drew."""
import os, struct, sys, zlib, zipfile

def gb(color):
    rom = bytearray(0x8000)
    rom[0x100:0x104] = b"\x00\xc3\x50\x01"
    rom[0x104:0x134] = bytes.fromhex(
        "CEED6666CC0D000B03730083000C000D0008111F8889000EDCCC6EE6DDDDD999BBBB67636E0EECCCDDDC999FBBB9333E")
    rom[0x134:0x13C] = b"KIDTEST\0"
    rom[0x147:0x14A] = b"\x03\x00\x02"              # MBC1 + RAM + battery, 8 KB save
    if color: rom[0x143] = 0xC0
    code = bytes([0xF3, 0xAF, 0xE0, 0x40])           # di; lcd off
    code += bytes([0x3E, 0x0A, 0xEA, 0x00, 0x00, 0x21, 0x00, 0xA0, 0x34])     # save RAM on; inc [a000]
    if color:                                        # palette 0, colour 0 = pure green
        code += bytes([0x3E, 0x80, 0xE0, 0x68, 0x3E, 0xE0, 0xE0, 0x69, 0x3E, 0x03, 0xE0, 0x69])
    code += bytes([0x3E, 0xFF, 0xE0, 0x47, 0x3E, 0x91, 0xE0, 0x40, 0x18, 0xFE])
    rom[0x150:0x150 + len(code)] = code
    x = 0
    for b in rom[0x134:0x14D]: x = (x - b - 1) & 255
    rom[0x14D] = x
    return bytes(rom)

def nes():
    code = bytes.fromhex(
        "78D8A2FF9A"                                 # sei cld ldx ff txs
        "2C022010FB" "2C022010FB"                    # wait for two vblanks
        "A93F8D0620A9008D0620A9168D0720"             # palette entry 0 = red
        "A9008D0620A9008D0620A90A8D0120")            # background on
    code += b"\x4c" + struct.pack("<H", 0xC000 + len(code))
    prg = code.ljust(0x3FFA, b"\xff") + struct.pack("<HHH", 0xC000, 0xC000, 0xC000)
    return b"NES\x1a\x01\x01\x00\x00" + bytes(8) + prg + bytes(0x2000)

def nes_demo():
    """Red and white stripes for about eight seconds, then something else in every frame."""
    vblank = "2C022010FB"
    code = bytes.fromhex("78D8A2FF9A" + vblank * 2 +
        "A93F8D0620A9008D0620A9168D0720A9308D0720"   # red, white
        "A9008D0620A9008D0620A90A8D0120"
        "A2F0" + vblank * 2 + "CAD0F3" "A000")       # 240 x 2 frames
    code += bytes.fromhex(vblank + "A93F8D0620A9008D0620" "C88C0720" "A9008D06208D0620") + b"\x4c" + struct.pack("<H", 0xC000 + len(code))
    prg = code.ljust(0x3FFA, b"\xff") + struct.pack("<HHH", 0xC000, 0xC000, 0xC000)
    return b"NES\x1a\x01\x01\x00\x00" + bytes(8) + prg + b"\xf0" * 8 + bytes(0x2000 - 8)

def snes():
    rom = bytearray(0x8000)
    code = bytes.fromhex("7818FB" "E230" "A98F8D0021" "9C2121" "A9008D2221" "A97C8D2221" "A90F8D0021" "80FE")
    rom[:len(code)] = code                           # backdrop = blue
    rom[0x7FC0:0x7FD5] = b"KIDTEST".ljust(21)
    rom[0x7FD5:0x7FDC] = bytes([0x20, 0, 5, 0, 1, 0x33, 0])
    rom[0x7FFC:0x7FFE] = struct.pack("<H", 0x8000)
    s = (sum(rom) + 0x1FE) & 0xFFFF
    rom[0x7FDC:0x7FE0] = struct.pack("<HH", s ^ 0xFFFF, s)
    return bytes(rom)

def md():
    rom = bytearray(0x20000)
    rom[0:8] = struct.pack(">II", 0xFFFE00, 0x200)
    for i in range(2, 64): rom[i * 4:i * 4 + 4] = struct.pack(">I", 0x200)
    rom[0x100:0x110] = b"SEGA MEGA DRIVE "
    rom[0x1F0:0x1F3] = b"JUE"
    w = [0x46FC, 0x2700,
         0x13FC, 0x0000, 0x00A1, 0x0001,             # (harmless byte write)
         0x33FC, 0x8004, 0x00C0, 0x0004,             # VDP register 0
         0x33FC, 0x8144, 0x00C0, 0x0004,             # display on
         0x33FC, 0x8700, 0x00C0, 0x0004,             # backdrop = colour 0
         0x23FC, 0xC000, 0x0000, 0x00C0, 0x0004,     # CRAM write, address 0
         0x33FC, 0x00EE, 0x00C0, 0x0000,             # yellow
         0x60FE]
    rom[0x200:0x200 + len(w) * 2] = struct.pack(">%dH" % len(w), *w)
    return bytes(rom)

def sms(gg=False):
    code = bytearray([0xF3])
    def out(port, v): code.extend([0x3E, v, 0xD3, port])
    out(0xBF, 0x00); out(0xBF, 0xC0)                 # palette 0, colour 0
    if gg: out(0xBE, 0x0F); out(0xBE, 0x0F)          # magenta
    else: out(0xBE, 0x3C)                            # cyan
    out(0xBF, 0x04); out(0xBF, 0x80)                 # mode 4
    out(0xBF, 0x40); out(0xBF, 0x81)                 # display on
    code += b"\x18\xfe"
    rom = bytearray(0x8000)
    rom[:len(code)] = code
    rom[0x7FF0:0x7FF8] = b"TMR SEGA"
    rom[0x7FFF] = 0x6C if gg else 0x4C
    return bytes(rom)

def gba():
    # mode 3, background 2 on, then fill the picture with orange
    arm = [0xE3A00301,                               # mov r0, #0x04000000
           0xE3A01B01, 0xE2811003,                   # mov r1, #0x400; add r1, #3
           0xE1C010B0,                               # strh r1, [r0]
           0xE3A02406,                               # mov r2, #0x06000000
           0xE59F3014,                               # ldr r3, [pc, #20]
           0xE3A04C96,                               # mov r4, #0x9600 (38400 pixels)
           0xE0C230B2,                               # strh r3, [r2], #2
           0xE2544001,                               # subs r4, #1
           0x1AFFFFFC,                               # bne loop
           0xEAFFFFFE, 0x00000000,                   # hang
           0x0000021F]                               # the colour
    rom = bytearray(0x200)
    rom[0:4] = struct.pack("<I", 0xEA00002E)
    rom[0xA0:0xAC] = b"KIDTEST".ljust(12, b"\0")
    rom[0xB2] = 0x96
    rom[0xBD] = (-(sum(rom[0xA0:0xBD]) + 0x19)) & 255
    rom[0xC0:0xC0 + len(arm) * 4] = struct.pack("<%dI" % len(arm), *arm)
    return bytes(rom)

ROMS = {"Forest Walk (Demo).gb": lambda: gb(False), "Colour Hop.gbc": lambda: gb(True),
        "Little_Red_Car (USA).nes": nes, "Ocean, The.sfc": snes, "Sunny Day.md": md,
        "Ice Slide.sms": sms, "Pocket Party.gg": lambda: sms(True), "Orange Orchard.gba": gba}

if __name__ == "__main__":
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    for name, make in ROMS.items():
        with open(os.path.join(out, name), "wb") as f: f.write(make())
    with zipfile.ZipFile(os.path.join(out, "Zipped Forest.zip"), "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("readme.txt", "not a game")
        z.writestr("Zipped Forest.gbc", gb(True))
