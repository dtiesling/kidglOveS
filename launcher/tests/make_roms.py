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

def w16(*v): return struct.pack("<%dH" % len(v), *v)

def famicom_disk(): return b"FDS\x1a\x01".ljust(16, b"\0") + bytes(65500)
def famicom_bios():
    """Not Nintendo's: it only fills the screen, like all the firmware below."""
    r = bytearray(nes()[16:16 + 0x4000][:0x2000])
    end = r.index(b"\x4c", 5)
    r[end:end + 3] = b"\x4c" + w16(0xE000 + end)
    r[0x1FFA:] = w16(0xE000, 0xE000, 0xE000)
    return bytes(r)

def z80_tms(data, ctrl, color, org=0):
    """The video chip of the SG-1000 and ColecoVision, with an empty picture: only the backdrop shows."""
    code = bytearray([0xF3])
    for reg, v in (0, 0), (1, 0xC0), (2, 0), (3, 0), (4, 0), (5, 0), (6, 0), (7, color):
        code += bytes([0x3E, v, 0xD3, ctrl, 0x3E, 0x80 | reg, 0xD3, ctrl])
    return bytes(code + b"\x18\xfe")
def sg(): return z80_tms(0xBE, 0xBF, 0x08).ljust(0x4000, b"\0")
def coleco(): return (b"\xaa\x55" + bytes(8) + w16(0x8024)).ljust(0x24, b"\0").ljust(0x24) + z80_tms(0xBE, 0xBF, 0x02).ljust(0x2000 - 0x24, b"\0")
def coleco_bios(): return bytes.fromhex("F3310074" "2A0A80" "E9").ljust(0x2000, b"\0")

def atari2600():
    line, loop = "8502", "CAD0FB"                    # sta WSYNC; dex, bne back to it
    code = bytes.fromhex("78D8A2FF9A" "A9028500" + line * 3 + "A9008500" "8501" "A9448509" "A200" + line + loop + line * 3)
    code += b"\x4c" + w16(0xF005)
    return code.ljust(0xFFA, b"\xff") + w16(0xF000, 0xF000, 0xF000)

def atari7800():
    code = bytes.fromhex("78D8A2FF9A" "A9078501"
        "A922A200" "9D0018" "9D0019" "E8D0F7"        # a list of lines that all show the list at 2222,
        "A9008D2222" "8D2322"                        # which is empty
        "A918852C" "A9008530" "A9448520" "A940853C")
    code += b"\x4c" + w16(0xC000 + len(code))
    rom = code.ljust(0x3FFA, b"\xff") + w16(0xC000, 0xC000, 0xC000)
    h = bytearray(128)
    h[0:10] = b"\x01ATARI7800"
    h[49:53] = struct.pack(">I", len(rom))
    h[100:128] = b"ACTUAL CART DATA STARTS HERE"
    return bytes(h) + rom

def atari5200():
    code = bytes.fromhex("78D8" "A9008D0ED4" "8D00D4" "8507" "A9448D1AC0" "850C" "4C0C40")
    return code.ljust(0x7FFD, b"\xff") + b"\x00" + w16(0x4000)

def lynx():
    """In the format of home-made games: straight into memory, no boot program."""
    code = bytes.fromhex("78D8" "A9008DF9FF"
        "A99E8D00FD" "A9188D01FD" "A9688D08FD" "A91F8D09FD"          # line and picture timers
        "A9298D93FD" "A90D8D92FD" "A9008D94FD" "A9208D95FD"
        "A20F" "A90F9DA0FD" "A9009DB0FD" "CA" "10F3" "80FE")         # all sixteen colours green
    return b"\x80\x08" + struct.pack(">HH", 0x200, len(code) + 10) + b"BS93" + code

def intellivision(): return bytes(0x2000)
def odyssey_bios(): return bytes.fromhex("23F739" "B9A3" "2338" "91" "B9A0" "2320" "91" "040D").ljust(1024, b"\0")
def vectrex():
    return (b"g GCE 2026\x80" + b"\xfd\x0d" + b"\xf8\x50\x20\xb0" + b"KIDTEST\x80" + b"\0" + b"\x20\xfe").ljust(0x1000, b"\0")

def pc_engine():
    code = bytes.fromhex("78D4D8" "A9FF5301" "A9008D0004")
    for hi in 0, 1: code += bytes([0xA9, 0, 0x8D, 2, 4, 0xA9, hi, 0x8D, 3, 4, 0xA9, 0x38, 0x8D, 4, 4, 0xA9, 0, 0x8D, 5, 4])   # red
    code += b"\x80\xfe"
    return (code.ljust(0x1FF6, b"\xff") + w16(*[0xE000] * 5)).ljust(0x8000, b"\xff")

def wonderswan():
    code = bytes.fromhex("FA" "B000E601" "B000E61C" "B000E61D" "B000E620" "B000E621" "EBFE")
    return code.ljust(0xFFF0, b"\0") + bytes.fromhex("EA000000F0").ljust(16, b"\0")

def neo_pocket():
    code = bytes.fromhex("F1188100" "80" "F1E08302" "0F00" "68FE")   # backdrop on; red
    head = b"COPYRIGHT BY SNK CORPORATION" + struct.pack("<I", 0x200040) + b"\0\0\0\x10" + b"KIDTEST".ljust(12)
    return (head.ljust(0x40, b"\0") + code).ljust(0x10000, b"\xff")

def virtual_boy():
    out = []
    movhi = lambda imm, a, b: out.extend([0x2F << 10 | b << 5 | a, imm & 0xFFFF])
    movea = lambda imm, a, b: out.extend([0x28 << 10 | b << 5 | a, imm & 0xFFFF])
    sth = lambda src, disp, base: out.extend([0x35 << 10 | src << 5 | base, disp & 0xFFFF])
    movhi(4, 0, 1); movea(-0x2400, 1, 1)             # r1 = 3dc00, the column table
    movea(0x200, 0, 2); movea(0x00FE, 0, 3)
    loop = len(out)
    sth(3, 0, 1)
    out.append(0x11 << 10 | 1 << 5 | 2)              # add 2, r1
    out.append(0x11 << 10 | 2 << 5 | 31)             # add -1, r2
    out.append(0x4A << 9 | ((loop - len(out)) * 2 & 0x1FF))          # bne
    movhi(6, 0, 1); movea(-0x800, 1, 1)              # r1 = 5f800
    for reg, v in (0x24, 0x40), (0x26, 0x60), (0x28, 0x70), (0x70, 3), (0x22, 0x302), (0x42, 2):
        movea(v, 0, 3); sth(3, reg, 1)
    out.append(0x45 << 9)                            # br to itself
    rom = bytearray(w16(*out).ljust(0x10000, b"\0"))
    start = []; out = start
    movhi(0x700, 0, 1)
    start.append(0x06 << 10 | 1)                     # jmp [r1]
    rom[0xFFF0:0xFFF0 + len(start) * 2] = w16(*start)
    return bytes(rom)

def swapped(b): r = bytearray(b); r[::2], r[1::2] = b[1::2], b[::2]; return bytes(r)
def neo_cpu():
    """68000: kick the watchdog, set the backdrop to green, for ever."""
    w = [0x46FC, 0x2700, 0x13FC, 0, 0x30, 1, 0x33FC, 0x00F0, 0x40, 0x1FFE, 0x60EE]
    at = 0xC00000 + 0x400
    rom = bytearray(0x20000)
    rom[:0x100] = struct.pack(">II", 0x10F300, at) + struct.pack(">I", at) * 62
    rom[0x400:0x400 + len(w) * 2] = struct.pack(">%dH" % len(w), *w)
    return bytes(rom)
def neo_geo():
    h = bytearray(4096)
    h[:4] = b"NEO\x01"
    h[4:28] = struct.pack("<6I", 0x100000, 0x20000, 0x20000, 0x80000, 0, 0x100000)
    h[44:51] = b"KIDTEST"
    return bytes(h) + bytes(0x100000 + 0x20000 * 2 + 0x80000 + 0x100000)
def zipped(**files):
    import io
    b = io.BytesIO()
    with zipfile.ZipFile(b, "w", zipfile.ZIP_DEFLATED) as z:
        for n, d in files.items(): z.writestr(n.replace("__", "-").replace("_", "."), d)
    return b.getvalue()
def neo_bios(): return zipped(neo__epo_bin=swapped(neo_cpu()), **{"000__lo_lo": bytes(0x20000)})

# ---- discs ----
def iso(system, files, first=b""):
    """The least that counts as a disc: sectors of 2048 bytes, all files in the root folder."""
    both = lambda v, f: struct.pack("<" + f, v) + struct.pack(">" + f, v)
    def record(name, at, size, folder=False):
        r = both(at, "I") + both(size, "I") + bytes(7) + bytes([2 if folder else 0, 0, 0]) + both(1, "H") + bytes([len(name)]) + name
        r += b"\0" * (len(r) % 2)
        return bytes([len(r) + 2, 0]) + r
    at, body, folder = 20, b"", record(b"\0", 19, 2048, True) + record(b"\1", 19, 2048, True)
    for name, d in sorted(files.items()):
        folder += record(name.encode() + b";1", at, len(d))
        body += d.ljust(-(-len(d) // 2048) * 2048, b"\0")
        at = 20 + len(body) // 2048
    pvd = bytearray(2048)
    pvd[:8] = b"\x01CD001\x01\0"
    pvd[8:72] = system.ljust(32) + b"KIDTEST".ljust(32)
    pvd[80:88] = both(at, "I"); pvd[120:132] = both(1, "H") * 2 + both(2048, "H"); pvd[132:140] = both(10, "I")
    pvd[140:144] = struct.pack("<I", 18); pvd[148:152] = struct.pack(">I", 18)
    pvd[156:190] = record(b"\0", 19, 2048, True)
    path = b"\x01\0" + struct.pack("<I", 19) + b"\x01\0\0\0"
    return first.ljust(16 * 2048, b"\0") + bytes(pvd) + b"\xffCD001\x01".ljust(2048, b"\0") + path.ljust(2048, b"\0") + folder.ljust(2048, b"\0") + body

def raw(data, mode, before=0):
    """Sectors as they are on the disc, 2352 bytes each, after some silence."""
    bcd = lambda v: v // 10 * 16 + v % 10
    out = [bytes(2352 * before)]
    for i in range(0, len(data), 2048):
        n = i // 2048 + before + 150
        head = b"\0" + b"\xff" * 10 + b"\0" + bytes([bcd(n // 4500), bcd(n // 75 % 60), bcd(n % 75), mode])
        out.append((head + (b"\0\0\x08\0" * 2 if mode == 2 else b"") + data[i:i + 2048]).ljust(2352, b"\0"))
    return b"".join(out)

def cue(name, mode, before=0):
    time = "%02d:%02d:%02d" % (before // 4500, before // 75 % 60, before % 75)
    sound = "  TRACK 01 AUDIO\r\n    INDEX 01 00:00:00\r\n" if before else ""
    return ('FILE "%s" BINARY\r\n%s  TRACK %02d MODE%d/2352\r\n    INDEX 01 %s\r\n' % (name, sound, 2 if before else 1, mode, time)).encode()

def playstation(color=0x00FF00):
    gpu = [(4, 0), (4, 0x08000001), (4, 0x06C60260), (4, 0x07040010), (4, 0x05000000), (4, 0x03000000),
           (0, 0x02000000 | color), (0, 0), (0, 240 << 16 | 320)]
    code = [0x3C081F80, 0x35081810]                  # t0 = 1f801810
    for port, v in gpu:
        code += [0x3C090000 | v >> 16, 0x35290000 | v & 0xFFFF, 0xAD090000 | port, 0, 0, 0, 0]
    code += [0x1000FFFF, 0]
    text = struct.pack("<%dI" % len(code), *code).ljust(2048, b"\0")
    head = bytearray(b"PS-X EXE".ljust(2048, b"\0"))
    head[0x10:0x20] = struct.pack("<4I", 0x80010000, 0, 0x80010000, 2048)
    head[0x30:0x34] = struct.pack("<I", 0x801FFF00)
    return iso(b"PLAYSTATION", {"SYSTEM.CNF": b"BOOT = cdrom:\\MAIN.EXE;1\r\nTCB = 4\r\nEVENT = 10\r\nSTACK = 801FFF00\r\n",
                                "MAIN.EXE": bytes(head) + text}).ljust(400 * 2048, b"\0")

def mega_cd(): return iso(b"MEGA_CD", {"A.TXT": b"x"}, b"SEGADISCSYSTEM  ").ljust(400 * 2048, b"\0")
def mega_cd_bios(): return md()
def pc_engine_cd(): return (bytes(2048 + 32) + b"PC Engine CD-ROM SYSTEM").ljust(400 * 2048, b"\0")
def neo_geo_cd(): return iso(b"", {"IPL.TXT": b"\x1a"}).ljust(400 * 2048, b"\0")

def nintendo64():
    """Fills the screen: green. Red while the stick points right, white while it points up, blue with A, yellow with a C button,
    magenta with the D-pad. After B it is cyan instead of green, for as long as the machine is on."""
    code = []
    R = dict(zero=0, t0=8, t1=9, t2=10, t3=11, t4=12, t5=13, s0=16, s1=17, s2=18, s3=19, s4=20)
    i = lambda op, rs, rt, n: code.append(op << 26 | R[rs] << 21 | R[rt] << 16 | n & 0xFFFF)
    def li(r, v): i(15, "zero", r, v >> 16); i(13, r, r, v)
    def sw(r, base, off): i(43, base, r, off)
    def branch(op, a, b, to): i(op, a, b, to - len(code) - 1); code.append(0)         # and nothing in the slot after it
    li("s0", 0xA4400000)                                                             # the video chip: 320x240, 16 bits
    for n, v in enumerate((0x320E, 0x100000, 320, 0x200, 0, 0x03E52239, 0x20D, 0xC15, 0x0C150C15, 0x006C02EC, 0x002501FF, 0x000E0204, 0x200, 0x400)):
        li("t0", v); sw("t0", "s0", n * 4)
    li("s1", 0xA0200000)                                                             # memory for the controller and the drawing list
    li("s2", 0xA4800000); li("s3", 0xA4100000); li("s4", 0x07C107C1)
    loop = len(code)
    def busy():
        at = len(code); i(35, "s2", "t0", 0x18); i(12, "t0", "t0", 3); branch(5, "t0", "zero", at)
    ask = [0xFF010401, 0xFFFFFFFF, 0xFE000000] + [0] * 12 + [1]
    for n, v in enumerate(ask): li("t0", v); sw("t0", "s1", n * 4)
    li("t1", 0x200000); li("t2", 0x1FC007C0)
    sw("t1", "s2", 0); sw("t2", "s2", 0x10); busy()
    sw("t1", "s2", 0); sw("t2", "s2", 0x04); busy()
    i(35, "s1", "t3", 4)                                                             # buttons, stick x, stick y
    def when(mask, color, reg="t5"):
        li("t0", mask); code.append(R["t3"] << 21 | R["t0"] << 16 | R["t0"] << 11 | 0x24)              # and
        i(4, "t0", "zero", 3); code.append(0); li(reg, color)
    when(0x40000000, 0x07FF07FF, "s4")
    code.append(R["s4"] << 21 | R["t5"] << 11 | 0x25)                                # or: move
    code.append(R["t3"] << 16 | R["t4"] << 11 | 16 << 6 | 0x00); code.append(R["t4"] << 16 | R["t4"] << 11 | 24 << 6 | 0x03)       # x
    i(10, "t4", "t0", 40); i(5, "t0", "zero", 3); code.append(0); li("t5", 0xF801F801)
    code.append(R["t3"] << 16 | R["t4"] << 11 | 24 << 6 | 0x00); code.append(R["t4"] << 16 | R["t4"] << 11 | 24 << 6 | 0x03)       # y
    i(10, "t4", "t0", 40); i(5, "t0", "zero", 3); code.append(0); li("t5", 0xFFFFFFFF)
    when(0x80000000, 0x003F003F); when(0x000F0000, 0xFFC1FFC1); when(0x0F000000, 0xF83FF83F)
    draw = [0xED000000, 0x005003C0, 0xEF300000, 0, 0xFF10013F, 0x100000, 0xF7000000, None, 0xF64FC3BC, 0, 0xE9000000, 0]
    for n, v in enumerate(draw):
        if v is not None: li("t0", v)
        sw("t0" if v is not None else "t5", "s1", 0x100 + n * 4)
    li("t0", 0x200100); sw("t0", "s3", 0); li("t0", 0x200100 + len(draw) * 4); sw("t0", "s3", 4)
    at = len(code); i(35, "s0", "t0", 0x10); i(10, "t0", "t0", 0x1F0); branch(5, "t0", "zero", at)     # once per picture
    at = len(code); i(35, "s0", "t0", 0x10); i(10, "t0", "t0", 0x1F0); branch(4, "t0", "zero", at)
    branch(4, "zero", "zero", loop)
    head = struct.pack(">IIII", 0x80371240, 15, 0x80000400, 0x1444).ljust(0x20, b"\0") + b"KIDGLOVES".ljust(20) + bytes(7) + b"NKGE\0"
    return (head + struct.pack(">%dI" % len(code), *code)).ljust(1 << 20, b"\0")

def disc_into(folder, name, data, mode, before=0):
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, name + ".bin"), "wb") as f: f.write(raw(data, mode, before))
    with open(os.path.join(folder, name + ".cue"), "wb") as f: f.write(cue(name + ".bin", mode, before))

BIOS = {"disksys.rom": famicom_bios, "colecovision.rom": coleco_bios, "exec.bin": lambda: bytes(0x2000), "grom.bin": lambda: bytes(0x800),
        "o2rom.bin": odyssey_bios, "syscard3.pce": lambda: pc_engine().ljust(0x40000, b"\xff"), "bios_CD_U.bin": mega_cd_bios,
        "aes.zip": neo_bios}
def bios_into(folder):
    os.makedirs(folder, exist_ok=True)
    for name, make in BIOS.items():
        with open(os.path.join(folder, name), "wb") as f: f.write(make())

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
