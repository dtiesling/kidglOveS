#!/usr/bin/env python3
"""Put a new version of kidglOveS on a card that already has one. Games, saves and settings stay.

    python3 update_card.py kidgloves-rg35xxpro-vX.Y.Z.img.gz
    python3 update_card.py kidgloves-rg35xxpro-vX.Y.Z.img.gz /Volumes/KGBOOT    # if it can't find the card

Only replaces the files of the system, on the drive called KGBOOT, so it needs no special rights. The drive
with the games is not touched, and neither is the bootloader, which is in front of both. Needs Python 3.8
and nothing else, on a Mac, Linux or Windows. The card can be in a card reader, or in the handheld: connect
that with a USB cable and choose "Update by USB" in the grown-ups' menu. app.py is the same with a window.
"""
import argparse, glob, gzip, os, shutil, string, struct, sys, zlib
from pathlib import Path

# A file that only the system for this handheld has
HANDHELDS = {"rg35xxpro.dtb": "RG35XX Pro", "screens/screen1.dtb": "R36S"}
KEEP = {"screen.txt"}                       # which screen this R36S has


class Problem(Exception):
    """Why there is no update, for the person in front of the computer"""


def read_image(path):
    """All files on the boot partition of an image, as {"folder/name": contents}. It is FAT32, made by genimage."""
    with open(path, "rb") as f:
        packed = f.read(2) == b"\x1f\x8b"
    with (gzip.open if packed else open)(path, "rb") as f:
        image = f.read()                    # to the end, which also checks what was downloaded
    if image[510:512] != b"\x55\xaa" or image[450] != 0x0C:
        raise ValueError("no boot partition")
    start, sectors = struct.unpack_from("<II", image, 454)
    fs = image[start * 512:(start + sectors) * 512]
    if len(fs) != sectors * 512 or fs[82:87] != b"FAT32":
        raise ValueError("the boot partition is cut short or not FAT32")
    sector, per_cluster, reserved, fats = struct.unpack_from("<HBHB", fs, 11)
    fat_size, = struct.unpack_from("<I", fs, 36)
    root, = struct.unpack_from("<I", fs, 44)
    data, cluster_size = (reserved + fats * fat_size) * sector, per_cluster * sector

    def chain(cluster):
        parts = []
        while 2 <= cluster < 0x0FFFFFF8:
            if len(parts) * cluster_size > len(fs):
                raise ValueError("a file without an end")
            at = data + (cluster - 2) * cluster_size
            parts.append(fs[at:at + cluster_size])
            cluster = struct.unpack_from("<I", fs, reserved * sector + cluster * 4)[0] & 0x0FFFFFFF
        return b"".join(parts)

    files = {}

    def folder(cluster, prefix):
        entries, long = chain(cluster), ""
        for i in range(0, len(entries), 32):
            e = entries[i:i + 32]
            if e[0] == 0:
                break
            if e[0] == 0xE5:
                long = ""
                continue
            if e[11] == 0x0F:               # a piece of a long name, last one first
                long = (e[1:11] + e[14:26] + e[28:32]).decode("utf-16-le").split("\0")[0] + long
                continue
            base, ext = (part.decode("ascii").rstrip() for part in (e[:8], e[8:11]))
            if e[12] & 0x08: base = base.lower()
            if e[12] & 0x10: ext = ext.lower()
            name, long = long or (f"{base}.{ext}" if ext else base), ""
            if e[11] & 0x08 or name in (".", ".."):     # the label of the drive
                continue
            first = struct.unpack_from("<H", e, 20)[0] << 16 | struct.unpack_from("<H", e, 26)[0]
            if e[11] & 0x10:
                folder(first, f"{prefix}{name}/")
                continue
            size, = struct.unpack_from("<I", e, 28)
            files[prefix + name] = chain(first)[:size]
            if len(files[prefix + name]) != size:
                raise ValueError(f"{name} is cut short")

    folder(root, "")
    return files


def handheld(has):
    """Which handheld a system is for; has(file) tells whether it has that file."""
    if has("system.zst"):
        for file, name in HANDHELDS.items():
            if has(file):
                return name


def find_cards():
    if os.name == "nt":
        drives = [f"{letter}:\\" for letter in string.ascii_uppercase[2:]]
    else:
        drives = [d for where in ("/Volumes/*", "/media/*", "/media/*/*", "/run/media/*/*", "/mnt", "/mnt/*") for d in glob.glob(where)]
    found = []
    for drive in map(Path, drives):
        try:
            if handheld(lambda file: (drive / file).is_file()):
                found.append(drive)
        except OSError:                     # an empty card reader, or a drive of somebody else
            pass
    return found


def to_card(f):
    """What was written to f is on the card, not just in the memory of this computer."""
    f.flush()
    os.fsync(f.fileno())
    if sys.platform == "darwin":
        import fcntl
        fcntl.fcntl(f.fileno(), fcntl.F_FULLFSYNC)


def same(path, contents):
    """Compares with what is on the card, where the computer lets us get past its memory."""
    with open(path, "rb", buffering=0) as f:
        if sys.platform == "darwin":
            import fcntl
            fcntl.fcntl(f.fileno(), fcntl.F_NOCACHE, 1)
        elif hasattr(os, "posix_fadvise"):
            os.posix_fadvise(f.fileno(), 0, 0, os.POSIX_FADV_DONTNEED)
        with memoryview(contents) as rest:
            at = 0
            while True:
                piece = f.read(1 << 20)
                if not piece:
                    return at == len(contents)
                if piece != rest[at:at + len(piece)]:
                    return False
                at += len(piece)


def write(card, files, say):
    """Writes everything next to the old files first. Until all of it is there and right, the card starts
    the old version. Only then the names change, which takes no time."""
    new = {card / f"{name}.new": card / name for name in files}
    try:
        for (path, _), (name, contents) in zip(new.items(), files.items()):
            say(f"Writing {name}")
            path.parent.mkdir(exist_ok=True)
            with open(path, "wb") as f:
                f.write(contents)
                to_card(f)
        say("Checking what was written")
        for path, contents in zip(new, files.values()):
            if not same(path, contents):
                raise OSError(f"{path.name} is not on the card as it was written. The card may be worn out")
    except BaseException:
        for path in new:
            try: path.unlink()
            except OSError: pass
        raise
    for path, old in new.items():
        os.replace(path, old)
    if hasattr(os, "sync"):
        os.sync()


def update(image, card, say=print):
    """Puts the system of an image on a card."""
    try:
        files = read_image(image)
    except (OSError, EOFError, ValueError, IndexError, struct.error, zlib.error) as e:
        raise Problem(f"Can't read {image}: {e}\nIs it a kidglOveS image, and did the download finish?\nNothing was changed.")
    ours = handheld(files.__contains__)
    theirs = handheld(lambda file: (card / file).is_file())
    if not ours:
        raise Problem(f"{image} is not a kidglOveS image.\nNothing was changed.")
    if not theirs:
        raise Problem(f"{card} is not the KGBOOT drive of a kidglOveS card. A new card has to be written as a whole first.\nNothing was changed.")
    if theirs != ours:
        raise Problem(f"The card is for the {theirs}, but this image is for the {ours}.\nNothing was changed.")
    try:
        files = {name: contents for name, contents in files.items() if not (name in KEEP and (card / name).exists())}
        if shutil.disk_usage(card).free < sum(map(len, files.values())) + (1 << 20):
            raise Problem(f"Not enough room on {card}. Remove what you put there yourself; games belong on the KIDGLOVES drive.\nNothing was changed.")
        say(f"Updating {card} ({ours}). Leave it connected.")
        write(card, files, say)
    except (OSError, KeyboardInterrupt) as e:
        raise Problem(f"That didn't work: {e or 'stopped'}\nUpdate again before you use the card.")


def main():
    p = argparse.ArgumentParser(description="Put a new version of kidglOveS on a card that already has one. Games, saves and settings stay.")
    p.add_argument("image", help="the new version, such as kidgloves-rg35xxpro-vX.Y.Z.img.gz")
    p.add_argument("card", nargs="?", type=Path, help="the drive called KGBOOT, if it isn't found by itself")
    a = p.parse_args()
    cards = [a.card] if a.card else find_cards()
    if not cards:
        sys.exit("No kidglOveS card found. Put it in this computer, or connect the handheld and choose\n"
                 "'Update by USB' in the grown-ups' menu. Then wait for the drive called KGBOOT.\n"
                 "If it is there, write where it is after the name of the image.")
    if len(cards) > 1:
        sys.exit("There is more than one kidglOveS card. Write which one after the name of the image:\n  " + "\n  ".join(map(str, cards)))
    try:
        update(a.image, cards[0])
    except Problem as e:
        sys.exit(str(e))
    print("Done. Now eject KGBOOT, and KIDGLOVES too if it is there.")


if __name__ == "__main__":
    main()
