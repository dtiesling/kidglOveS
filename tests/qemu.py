#!/usr/bin/env python3
"""Boot the finished SD card image in QEMU and use it like a parent and a child would.
The kernel, the system and the card are the real ones. The board is not: this says nothing
about the bootloader, panel, buttons, sound or battery."""
import json, os, shutil, socket, subprocess, sys, tempfile, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "launcher/tests"))
import make_roms
IMAGE = Path(sys.argv[1]).resolve()
IMAGES = IMAGE.parent
R36S = IMAGE.name == "kidgloves-r36s.img"
SHOTS = Path(os.environ.get("KG_SHOTS") or tempfile.mkdtemp(prefix="kg-qemu-"))
WORK = Path(tempfile.mkdtemp(prefix="kg-vm-"))
CARD = WORK / "card.img"

class VM:
    def __init__(self, name, second=None, args=""):
        self.name = name
        self.log = open(SHOTS / f"{name}-serial.txt", "w")
        sock = WORK / f"{name}.qmp"
        self.p = subprocess.Popen(["qemu-system-aarch64", "-M", "virt", "-cpu", "cortex-a35" if R36S else "cortex-a53", "-smp", "4", "-m", "1G",
            "-display", "none", "-serial", "stdio", "-monitor", "none", "-qmp", f"unix:{sock},server=on,wait=off",
            "-kernel", str(IMAGES / "Image"), "-initrd", str(IMAGES / "system.zst"),
            "-append", "console=ttyAMA0 loglevel=4 vt.global_cursor_default=0 panic=-1 " + args, "-no-reboot",
            "-global", "virtio-mmio.force-legacy=false",
            "-drive", f"if=none,id=card,format=raw,file={CARD}", "-device", "virtio-blk-device,drive=card",
            "-device", "virtio-gpu-device,xres=640,yres=480", "-device", "virtio-keyboard-device",
            *(["-drive", f"if=none,id=two,format=raw,readonly=on,file={second}", "-device", "virtio-blk-device,drive=two"] if second else [])],
            stdin=subprocess.DEVNULL, stdout=self.log, stderr=subprocess.STDOUT)
        for _ in range(100):
            try:
                self.s = socket.socket(socket.AF_UNIX); self.s.connect(str(sock)); break
            except OSError: time.sleep(0.1)
        self.f = self.s.makefile("r")
        self.f.readline(); self.cmd("qmp_capabilities")
    def cmd(self, c, **a):
        self.s.sendall((json.dumps({"execute": c, "arguments": a}) + "\n").encode())
        while True:
            r = json.loads(self.f.readline())
            if "return" in r: return r["return"]
            if "error" in r: raise RuntimeError(r["error"])
    def key(self, *keys, ms=80, wait=0.35):
        self.cmd("send-key", keys=[{"type": "qcode", "data": k} for k in keys], **{"hold-time": ms})
        time.sleep(ms / 1000 + wait)
    def shot(self, name):
        p = SHOTS / f"{self.name}-{name}.ppm"
        self.cmd("screendump", filename=str(p))
        for _ in range(50):
            if p.exists() and p.stat().st_size > 640 * 480 * 3: break
            time.sleep(0.05)
        return p
    def pixel(self, name, x, y):
        d = self.shot(name).read_bytes()
        assert d.split(None, 3)[1:3] == [b"640", b"480"], d[:20]
        i = len(d) - 640 * 480 * 3 + (y * 640 + x) * 3
        return tuple(d[i:i + 3])
    def until(self, what, x, y, color, seconds, name):
        end = time.time() + seconds
        while time.time() < end:
            assert self.p.poll() is None, f"{self.name}: the machine stopped early"
            try:
                got = self.pixel(name, x, y)
                if all(abs(a - b) < 24 for a, b in zip(got, color)): return
            except (AssertionError, OSError): got = None
            time.sleep(0.4)
        raise AssertionError(f"{self.name}: never saw {what} (last {got})")
    def gone(self, seconds):
        try: self.p.wait(seconds)
        except subprocess.TimeoutExpired: self.p.kill(); raise AssertionError(f"{self.name}: did not power off")

TILE_2048, PAPER = (240, 165, 58), (250, 248, 239)       # PAPER: 2048's own background

def part2():
    """Where the games partition starts, straight from the partition table."""
    with open(CARD, "rb") as f: t = f.read(512)[446:510]
    e = [t[i:i + 16] for i in range(0, 64, 16)]
    assert e[1][4] == 0x0C and not any(e[2]) and not any(e[3]), t.hex()
    start, size = (int.from_bytes(e[1][i:i + 4], "little") * 512 for i in (8, 12))
    assert start >= 100 << 20 and size > 1800 << 20, f"games partition: {size >> 20} MB at {start >> 20} MB"
    return start
def mtools(cmd, *a):
    return subprocess.check_output([cmd, "-i", f"{CARD}@@{part2()}", *a], text=True, errors="replace")

def boot_partition(cmd, *a):
    """The same for the partition with the system"""
    with open(CARD, "rb") as f: start = int.from_bytes(f.read(512)[454:458], "little") * 512
    return subprocess.check_output([cmd, "-i", f"{CARD}@@{start}", *a], text=True, errors="replace")

def r36s_card():
    """What the R36S looks for before there is a system: nothing here can run it, but it has to be in its place."""
    with open(CARD, "rb") as f:
        for sector, magic in (16384, b"LOADER  "), (24576, b"BL3X"):
            f.seek(sector * 512)
            assert f.read(len(magic)) == magic, f"nothing for the bootloader in sector {sector}"
    files = boot_partition("mdir", "-/", "-b", "::")
    script = boot_partition("mtype", "::boot.ini")
    assert script.startswith("ODROIDGOA-UBOOT-CONFIG\n")
    for f in ("Image", "system.zst", "screen.txt", *(f"screens/screen{n}.dtb" for n in range(1, 9))):
        assert f"::/{f}\n" in files, f"{f} is missing:\n{files}"
    for n in range(1, 9): assert f"setenv picked {n};" in script
    assert boot_partition("mtype", "::screen.txt") == "screen=1\n"

def update_card():
    """tools/updater/update_card.py, with a folder that looks like the KGBOOT drive of a card with an older version"""
    with open(IMAGE, "rb") as f: start = int.from_bytes(f.read(512)[454:458], "little") * 512
    new, card = WORK / "new", WORK / "KGBOOT"
    for d in new, card:
        d.mkdir(); subprocess.check_call(["mcopy", "-s", "-i", f"{IMAGE}@@{start}", "::*", str(d)])
    for f in card.rglob("*"):
        if f.is_file(): f.write_bytes(b"old")
    (card / "my notes.txt").write_text("mine")
    subprocess.check_call([sys.executable, str(HERE.parent / "tools/updater/update_card.py"), str(IMAGE), str(card)], stdout=subprocess.DEVNULL)
    want = {f.relative_to(new): f.read_bytes() for f in new.rglob("*") if f.is_file()} | {Path("my notes.txt"): b"mine"}
    if R36S: want[Path("screen.txt")] = b"old"              # the screen that was picked stays
    assert {f.relative_to(card): f.read_bytes() for f in card.rglob("*") if f.is_file()} == want

def turn_off(vm):
    vm.key("ret", "shift_r", ms=2500, wait=1)
    for _ in range(4): vm.key("x")
    vm.key("up"); vm.shot("menu"); vm.key("x")
    vm.gone(20)

try:
    t0 = time.time()
    shutil.copy(IMAGE, CARD)
    os.truncate(CARD, 2 << 30)                              # as if written to a 2 GB card
    if R36S:
        r36s_card()
        print("ok    bootloader, boot script and all screens are on the card")
    update_card()
    print("ok    update_card.py replaces an older system")
    vm = VM("first")
    vm.until("the games", 40, 150, TILE_2048, 90, "shelf")
    print(f"ok    first start: straight to the games after {time.time() - t0:.0f} s")
    vm.key("x", wait=4); vm.until("2048", 320, 470, PAPER, 10, "game")
    vm.key("esc", wait=2); vm.until("the games again", 40, 150, TILE_2048, 10, "after")
    print("ok    played, MENU went back to the games")
    vm.key("ret", "shift_r", ms=2500, wait=1); vm.shot("pin")
    for _ in range(8): vm.key("x")                          # make the PIN 5555
    vm.key("esc", wait=1)
    turn_off(vm)
    print("ok    PIN made, turned off")
    files = mtools("mdir", "-/", "-b", "::")
    for f in ("Games", "settings.ini", "state.txt", "builtin~2048.state", "boot.txt", "READ ME.txt"):
        assert f in files, f"{f} is not on the card:\n{files}"
    assert "pin=5555" in mtools("mtype", "::settings.ini")
    print("ok    games partition made, files where they should be")

    rom = WORK / "Colour Hop.gbc"; rom.write_bytes(make_roms.gb(True))
    gba = WORK / "Orange Orchard.gba"; gba.write_bytes(make_roms.gba())
    mtools("mcopy", str(rom), "::Games/"); mtools("mmd", "::My GBA"); mtools("mcopy", str(gba), "::My GBA/")     # any folder will do
    t0 = time.time(); vm = VM("second", args="kidgloves.screen=3" if R36S else "kidgloves.screen=")
    vm.until("the games", 40, 150, TILE_2048, 90, "shelf")
    print(f"ok    second start: shelf after {time.time() - t0:.0f} s")
    vm.key("right"); vm.key("x"); vm.until("green game", 320, 240, (0, 255, 0), 15, "gbc")
    vm.key("esc", wait=2)
    vm.key("right"); vm.key("right"); vm.key("x"); vm.until("orange game", 320, 240, (255, 132, 0), 15, "gba")
    vm.key("esc", wait=2)
    print("ok    added games play")
    # cut the power with the card in use: the next start must repair it and keep everything
    vm.p.kill(); vm.p.wait()
    vm = VM("third")
    vm.until("the games", 116, 217, (255, 132, 0), 90, "shelf")
    turn_off(vm)
    log = mtools("mtype", "::Logs/boot.txt")
    assert "checking the card" in log, log[:1500]
    assert "Truncating" not in log, log[:2500]
    for f in ("My GBA~Orange Orchard.gba.state", "Colour Hop.gbc.state", "builtin~2048.state", "Colour Hop.gbc.srm"):
        assert f in mtools("mdir", "-/", "-b", "::"), f"{f} was lost"
    assert not any(l.endswith((".new", ".old", ".REC")) for l in mtools("mdir", "-/", "-b", "::").split("\n"))
    assert "TROUBLE" not in log and "first start" not in log
    print("ok    power cut: card repaired, nothing lost")
    if R36S:
        assert boot_partition("mtype", "::screen.txt") == "screen=3\n"     # from the second start, and the third left it alone
        print("ok    the screen that was picked is remembered")

    # a second card, with a small partition in front as a Mac makes it
    two = WORK / "two.img"
    parts = ((2048, 65536), (67584, 131072))                # start and size, in sectors
    table = b"".join(b"\0\xfe\xff\xff\x0c\xfe\xff\xff" + a.to_bytes(4, "little") + n.to_bytes(4, "little") for a, n in parts)
    with open(two, "wb") as f:
        f.write(bytes(446) + table + bytes(32) + b"\x55\xaa"); f.truncate(100 << 20)
    for a, n in parts: subprocess.check_call(["mformat", "-i", f"{two}@@{a * 512}", "-T", str(n), "-h", "16", "-s", "63", "::"])
    at = f"{two}@@{parts[1][0] * 512}"
    subprocess.check_call(["mmd", "-i", at, "::ROMS", "::ROMS/GBC"])
    other = WORK / "Zebra Hop.gbc"; other.write_bytes(make_roms.gb(True))
    subprocess.check_call(["mcopy", "-i", at, str(other), "::ROMS/GBC/"])
    vm = VM("two-cards", two)
    vm.until("the games", 116, 217, (255, 132, 0), 90, "shelf")
    for _ in range(3): vm.key("right")                      # the only one never played, so the last
    vm.key("x"); vm.until("green game from the second card", 320, 240, (0, 255, 0), 15, "zebra")
    vm.key("esc", wait=2)
    # This machine has no port a computer could be plugged into: it has to say so, and the card has to stay ours.
    vm.key("ret", "shift_r", ms=2500, wait=8)               # QEMU takes that long over two keys, and the rest queues up
    for _ in range(4): vm.key("x")
    for _ in range(9): vm.key("down")
    vm.key("x", wait=2); vm.shot("usb")
    vm.key("z", wait=1); vm.key("down")
    vm.key("x", wait=2); vm.shot("update")                  # the same for an update
    vm.key("z", wait=1); vm.key("esc", wait=2)
    vm.key("x"); vm.until("green game after trying USB", 320, 240, (0, 255, 0), 15, "zebra-again")
    vm.key("esc", wait=2)
    turn_off(vm)
    assert "second card: /dev/" in mtools("mtype", "::Logs/boot.txt")
    assert "ROMS~GBC~Zebra Hop.gbc.state" in mtools("mdir", "-/", "-b", "::"), "the save is not on the first card"
    assert mtools("mtype", "::Logs/launcher.txt").count("USB: this port can't do it") == 2
    print("ok    second card: its games play, saves are on the first")
finally:
    if os.environ.get("KG_KEEP"): shutil.copy(CARD, os.environ["KG_KEEP"])
    shutil.rmtree(WORK, ignore_errors=True)
    print("pictures and serial logs:", SHOTS)
