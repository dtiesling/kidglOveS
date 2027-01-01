#!/usr/bin/env python3
"""Use the finished updater for a Mac or Windows, on that system, with a card: an image of ours, opened as a disk.
    tests/updater.py out/kidgloves-updater-... FOLDER_WITH_IMAGES FOLDER_FOR_PICTURES
Says nothing about USB or a real card reader."""
import gzip, os, struct, subprocess, sys, tempfile, time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools/updater"))
import update_card
MAC = sys.platform == "darwin"
app, images, shots = (Path(a).resolve() for a in sys.argv[1:])
work = Path(tempfile.mkdtemp())
shots.mkdir(exist_ok=True)

def powershell(command):
    return subprocess.run(["powershell", "-NoProfile", "-Command", "$ErrorActionPreference='Stop';" + command], check=True, text=True, stdout=subprocess.PIPE).stdout

def vhd_end(size):
    """What makes a virtual disk for Windows of an image, when put behind it"""
    end = struct.pack(">8sIIQI4sI4sQQHBBII16s", b"conectix", 2, 0x10000, 2**64 - 1, 0, b"kg  ", 0x10000, b"Wi2k",
                      size, size, size // 512 // 16 // 63, 16, 63, 2, 0, os.urandom(16)).ljust(512, b"\0")
    return end[:64] + struct.pack(">I", ~sum(end) & 0xFFFFFFFF) + end[68:]

def insert(disk):
    if MAC: subprocess.check_call(["hdiutil", "attach", "-imagekey", "diskimage-class=CRawDiskImage", str(disk)])
    else: powershell(f"Mount-DiskImage -ImagePath '{disk}' | Out-Null")
    for _ in range(30):
        cards = update_card.find_cards()
        if cards: return cards[0]
        time.sleep(1)
    if not MAC: print(powershell("Get-Disk | Out-String; Get-Partition | Out-String; Get-Volume | Out-String"))
    raise SystemExit("the card doesn't show up")

def eject(disk, card):
    if MAC: subprocess.check_call(["hdiutil", "detach", str(card)])
    else: powershell(f"Dismount-DiskImage -ImagePath '{disk}' | Out-Null")
    for _ in range(30):
        if not update_card.find_cards(): return
        time.sleep(1)
    raise SystemExit("the card doesn't go away")

def picture(name):
    path = shots / f"{name}.png"
    if MAC: subprocess.run(["screencapture", "-x", str(path)])
    else: powershell("Add-Type -AssemblyName System.Windows.Forms,System.Drawing; $s=[Windows.Forms.Screen]::PrimaryScreen.Bounds;"
                     "$b=New-Object Drawing.Bitmap $s.Width,$s.Height; [Drawing.Graphics]::FromImage($b).CopyFromScreen(0,0,0,0,$b.Size);"
                     f"$b.Save('{path}')")

if MAC:                                     # unpacked as it is after downloading
    subprocess.check_call(["ditto", "-x", "-k", str(app), str(work)])
    app = next(work.glob("*.app")) / "Contents/MacOS/kidglOveS Updater"

for image in sorted(images.glob("kidgloves-*.img.gz")):
    board = image.name.split("-")[1]
    disk, log = work / f"{board}.{'img' if MAC else 'vhd'}", work / f"{board}.txt"
    raw = gzip.decompress(image.read_bytes())
    raw += bytes(-len(raw) % (1 << 20))
    disk.write_bytes(raw if MAC else raw + vhd_end(len(raw)))
    want = update_card.read_image(image)

    card = insert(disk)
    for name in want: (card / name).write_bytes(b"old")
    (card / "my notes.txt").write_bytes(b"mine")
    eject(disk, card)
    want["my notes.txt"] = b"mine"
    if board == "r36s": want["screen.txt"] = b"old"         # the screen that was picked stays

    p = subprocess.Popen([str(app), "--by-itself", str(log)])
    time.sleep(8); picture(f"{board}-1-connect")
    card = insert(disk)
    time.sleep(2); picture(f"{board}-2-found")
    for _ in range(120):
        if log.exists() and log.stat().st_size: break
        assert p.poll() is None, f"the updater stopped with {p.returncode}"
        time.sleep(1)
    time.sleep(1); picture(f"{board}-3-done")
    result = log.read_text(encoding="utf-8") if log.exists() else "nothing happened"
    assert result == "done\n", result
    eject(disk, card)                       # and back, so that it is read from the card
    time.sleep(3); picture(f"{board}-4-ejected")
    p.wait(60)
    card = insert(disk)
    for name, contents in want.items():
        assert (card / name).read_bytes() == contents, f"{name} is not what it should be"
    left = [f.name for f in card.rglob("*.new")]
    assert not left, left
    eject(disk, card)
    print(f"ok    {board}: updated, and the rest is as it was")
