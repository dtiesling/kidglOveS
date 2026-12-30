#!/usr/bin/env python3
"""Start an image on the handheld over USB, without a card. Nothing is written to the device:
everything goes to its memory and is gone when it is switched off. For a Mac.

    tools/usb-boot.py kidgloves-rg35xxpro.img.gz
    tools/usb-boot.py IMAGE --bootloader u-boot-sunxi-with-spl.bin   # try another bootloader
    tools/usb-boot.py IMAGE --dtb rg35xxpro.dtb --overlay DIR        # try other files
    tools/usb-boot.py IMAGE --bootloader LOGGING --log boot.txt      # fetch the kernel's log, see below
    tools/usb-boot.py IMAGE --dry-run                                # only show what would be sent

Needs sunxi-fel (https://github.com/linux-sunxi/sunxi-tools) in PATH or in $SUNXI_FEL.
The handheld must be in USB recovery mode ("FEL"): both cards out, switched off, then connected to
the DC/OTG port. A plain USB-C to USB-C cable may not work; the original cable with an adapter does.
Hold both volume buttons for about four seconds to go back to recovery mode for the next start.

--log restarts the handheld after about ten seconds in Linux and saves the kernel's log. It needs a
bootloader whose Trusted Firmware has tools/usb-boot-log.patch, which keeps the memory on over that
restart. Never put that bootloader on a card.
"""
import argparse, binascii, gzip, os, re, shutil, struct, subprocess, sys, tempfile, time

# U-Boot's own addresses for the H616 family (kernel_addr_r and so on).
KERNEL, FDT, SCRIPT, RAMDISK = 0x40080000, 0x4FA00000, 0x4FC00000, 0x4FF00000
SECTOR = 512


def boot_script(text):
    """The script in the format U-Boot's "source" and sunxi-fel recognise (mkimage -T script)."""
    body = text.encode()
    data = struct.pack(">II", len(body), 0) + body
    def header(crc):
        # magic, header crc, time, size, load, entry, data crc, Linux, arm, script, uncompressed.
        # "arm" although this is arm64: sunxi-fel ignores scripts for anything else.
        return struct.pack(">7I4B32s", 0x27051956, crc, 0, len(data), 0, 0,
                           binascii.crc32(data), 5, 2, 6, 0, b"kidgloves usb")
    return header(binascii.crc32(header(0))) + data


# The image's own inittab with one more program. Older images do everything in "boot".
INIT = """%s
::once:/usr/lib/kidgloves/%s
::respawn:/usr/lib/kidgloves/session
::ctrlaltdel:/sbin/reboot
"""
RETURN_SCRIPT = """#!/bin/sh
# Both volume buttons (PE1 and PE2, low when pressed) held: restart, without a card that is
# recovery mode. Only after both were seen released.
n=0; armed=
while sleep 1; do
	v=$(( $(devmem 0x0300b0a0 32) & 6 ))
	[ $v = 6 ] && armed=1
	if [ $v = 0 ] && [ -n "$armed" ]; then n=$((n+1)); else n=0; fi
	[ $n -ge 3 ] && reboot -f
done
"""

# For --log. If Linux hangs, the watchdog brings the handheld back after 16 seconds, but without the
# log. The registers of the clock (MARKS) survive every restart and tell how far it got.
# [0] U-Boot, [1] the changed firmware, [2] programs, [6] where the log is, [7] 2 = keep memory on.
MARKS, LOG_SIZE = 0x07000100, 0x20000
WATCHDOG = "mw.l 0x030090b4 1; mw.l 0x030090b8 0xb1; mw.l 0x030090b0 0x14af\n"
LOG_ARGS = "initcall_blacklist=sunxi_wdt_driver_init printk.devkmsg=on"
LOG_SCRIPT = """#!/bin/sh
# Copies what only programs know into the kernel log, then restarts.
report() {
	echo "== $1"
	cat /tmp/boot.log /tmp/launcher.log
	for c in /sys/class/drm/card*-*; do echo "$c $(cat $c/status) $(cat $c/enabled) $(head -n 1 $c/modes)"; done
	grep . /sys/class/backlight/*/brightness /sys/class/backlight/*/bl_power
	grep -E 'Name' /proc/bus/input/devices
	grep . /sys/class/power_supply/*/capacity
	ps | grep -v ' \\['
}
devmem 0x07000108 32 0x41
for n in 1 2; do
	devmem 0x030090b0 32 0x14af	# 16 more seconds
	sleep 5
	report $n 2>&1 | while read -r l; do echo "kg: $l" > /dev/kmsg; done
	devmem 0x07000108 32 0x5$n
done
devmem 0x030090b0 32 0x14af
reboot -f
"""


# How packed files start, and what unpacks them here
PACKED = {b"\x1f\x8b": "gzip", b"\x28\xb5\x2f\xfd": "zstd", b"\x04\x22\x4d\x18": "lz4", b"\x02\x21\x4c\x18": "lz4"}


def unpacked(data):
    for start, tool in PACKED.items():
        if data.startswith(start):
            tool = shutil.which(tool) or sys.exit(f"{tool} is missing: brew install {tool}")
            return subprocess.run([tool, "-dc"], input=data, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, check=True).stdout
    return data


def cpio(files):
    """More files for the system in memory; the kernel accepts archives one after another."""
    out = b""
    for i, (name, mode, data) in enumerate(files + [("TRAILER!!!", 0, b"")], 1):
        name = name.encode() + b"\0"
        head = b"070701" + b"".join(b"%08X" % v for v in
            (i, mode, 0, 0, 1, 0, len(data), 0, 0, 0, 0, len(name), 0)) + name
        out += head + b"\0" * (-len(head) % 4) + data + b"\0" * (-len(data) % 4)
    return gzip.compress(out)


def wait_for(fel, seconds, otherwise):
    until = time.time() + seconds
    while True:
        try:
            if subprocess.run([fel, "version"], capture_output=True, timeout=5).returncode == 0:
                return
        except subprocess.TimeoutExpired:
            pass
        if time.time() > until:
            sys.exit(otherwise)
        time.sleep(1)


def fetch_log(fel, log_at, where, work):
    print("Waiting for the handheld to restart...", flush=True)
    time.sleep(3)
    wait_for(fel, 60, "it did not come back: hold power for ten seconds")
    time.sleep(1)
    subprocess.run([fel, "writel", "0x030090b8", "0"], check=True)     # watchdog off
    marks = [int(subprocess.run([fel, "readl", hex(MARKS + 4 * n)], capture_output=True, text=True,
                                check=True).stdout, 16) for n in range(3)]
    print("got as far as: U-Boot %#x, restart %#x, programs %#x" % tuple(marks))
    if marks[1] != 0x33:
        sys.exit("no log: Linux hung, or the bootloader does not have tools/usb-boot-log.patch")
    raw, piece = b"", os.path.join(work, "piece")
    for at in range(0, LOG_SIZE, 0x8000):
        subprocess.run([fel, "read", hex(log_at + at), "0x8000", piece], check=True)
        with open(piece, "rb") as f:
            raw += f.read()
    with open(where + ".raw", "wb") as f:
        f.write(raw)
    if b"Linux version" not in raw:
        print("this does not look like the log: --log-at is probably wrong for this kernel")
    lines = [m.decode("ascii", "replace") for m in re.findall(rb"[\t\n\x20-\x7e]{6,}", raw)]
    with open(where, "w") as f:
        f.write("\n".join(lines) + "\n")
    print(f"{len(lines)} pieces of text in {where}")


def unpack(image, work):
    """Bootloader and the files of the KGBOOT partition, whatever they are called there."""
    with open(image, "rb") as f:
        packed = f.read(2) == b"\x1f\x8b"
    with (gzip.open if packed else open)(image, "rb") as f:
        disk = f.read()
    start, count = struct.unpack_from("<II", disk, 446 + 8)
    if disk[510:512] != b"\x55\xaa" or disk[8196:8204] != b"eGON.BT0":
        sys.exit(f"{image} is not a card image for this handheld")
    loader = os.path.join(work, "u-boot.bin")
    with open(loader, "wb") as f:
        f.write(disk[8192:start * SECTOR])
    fat, mnt = os.path.join(work, "boot.vfat"), os.path.join(work, "mnt")
    with open(fat, "wb") as f:
        f.write(disk[start * SECTOR:(start + count) * SECTOR])
    subprocess.run(["hdiutil", "attach", "-quiet", "-readonly", "-nobrowse", "-mountpoint", mnt,
                    "-imagekey", "diskimage-class=CRawDiskImage", fat], check=True)
    try:
        shutil.copyfile(os.path.join(mnt, "extlinux/extlinux.conf"), os.path.join(work, "extlinux.conf"))
        with open(os.path.join(work, "extlinux.conf")) as f:
            text = f.read()
        for key, name in (("KERNEL", "Image"), ("FDT", "rg35xxpro.dtb"), ("INITRD", "system")):
            there = re.search(rf"^\s*{key}\s+/(\S+)", text, re.M).group(1)
            shutil.copyfile(os.path.join(mnt, there), os.path.join(work, name))
    finally:
        subprocess.run(["hdiutil", "detach", "-quiet", mnt], check=True)
    return loader


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("image")
    p.add_argument("--bootloader", help="use this one instead of the one in the image")
    p.add_argument("--dtb", help="use this device tree instead of the one in the image")
    p.add_argument("--log", metavar="FILE", help="restart by itself and save the kernel's log")
    p.add_argument("--overlay", metavar="DIR", help="put the files in this folder over those of the system")
    p.add_argument("--log-at", type=lambda v: int(v, 0), default=0x40efec10,
                   help="where __log_buf ends up in memory; changes with every kernel build")
    p.add_argument("--append", default="", help="more kernel arguments")
    p.add_argument("--wait", type=int, default=60, help="seconds to wait for the handheld")
    p.add_argument("--dry-run", action="store_true")
    a = p.parse_args()
    fel = os.environ.get("SUNXI_FEL") or shutil.which("sunxi-fel")
    if not fel and not a.dry_run:
        sys.exit("sunxi-fel is missing, see the top of this file")

    with tempfile.TemporaryDirectory() as work:
        loader = unpack(a.image, work)
        path = lambda name: os.path.join(work, name)
        if a.dtb:
            shutil.copyfile(a.dtb, path("rg35xxpro.dtb"))
        if a.log:
            a.append += " " + LOG_ARGS
        name, text = ("usb-log", LOG_SCRIPT) if a.log else ("usb-return", RETURN_SCRIPT)
        with open(path("system"), "rb") as f:
            system = unpacked(f.read())
        early = "::sysinit:/usr/lib/kidgloves/" + \
                ("early\n::once:/usr/lib/kidgloves/boot" if b"usr/lib/kidgloves/early\0" in system else "boot")
        with open(path("system"), "ab") as f:
            f.write(cpio([("etc/inittab", 0o100644, (INIT % (early, name)).encode()),
                          ("usr/lib/kidgloves/" + name, 0o100755, text.encode())]))
        if a.overlay:
            files = []
            for folder, _, names in os.walk(a.overlay):
                if folder != a.overlay:     # Linux drops files whose folder is missing
                    files.append((os.path.relpath(folder, a.overlay), 0o040755, b""))
                for name in sorted(names):
                    full = os.path.join(folder, name)
                    with open(full, "rb") as f:
                        files.append((os.path.relpath(full, a.overlay),
                                      0o100755 if os.access(full, os.X_OK) else 0o100644, f.read()))
            with open(path("system"), "ab") as f:
                f.write(cpio(files))
        with open(path("extlinux.conf")) as f:
            args = re.search(r"^\s*APPEND\s+(.*)$", f.read(), re.M).group(1)
        # Kernel memory from its own header: it needs more than the size of the file.
        with open(path("Image"), "rb") as f:
            kernel = unpacked(f.read())
        if a.bootloader:                    # the image's own unpacks it, this one may not
            with open(path("Image"), "wb") as f:
                f.write(kernel)
        need = struct.unpack_from("<Q", kernel, 16)[0]
        if KERNEL + need > FDT or os.path.getsize(path("rg35xxpro.dtb")) > SCRIPT - FDT:
            sys.exit("the kernel or device tree is too big for its place in memory")
        size = os.path.getsize(path("system"))
        marks = "".join(f"mw.l {MARKS + 4 * n:#x} {v:#x}\n" for n, v in
                        ((0, 0x21), (1, 0), (2, 0), (6, a.log_at), (7, 2)))
        with open(path("boot.scr"), "wb") as f:
            f.write(boot_script((WATCHDOG + marks if a.log else "") + f"setenv bootargs '{args} {a.append}'\n"
                                f"booti {KERNEL:#x} {RAMDISK:#x}:{size:#x} {FDT:#x}\n"))
        cmd = [fel or "sunxi-fel", "-v", "-p", "uboot", a.bootloader or loader,
               "write", hex(KERNEL), path("Image"), "write", hex(FDT), path("rg35xxpro.dtb"),
               "write", hex(RAMDISK), path("system"), "write", hex(SCRIPT), path("boot.scr")]
        if a.dry_run:
            for name in ("Image", "rg35xxpro.dtb", "system", "boot.scr"):
                print(f"{os.path.getsize(path(name)):>10}  {name}")
            print(open(path("boot.scr"), "rb").read()[72:].decode() + " ".join(cmd))
            return
        print("Waiting for the handheld in USB recovery mode...")
        wait_for(fel, a.wait, "not found: cards out, switched off, then connect the USB cable")
        # Memory still on means the last start came back by the restart that --log uses.
        # Devices may still write to memory then, so reset everything first.
        if int(subprocess.run([fel, "readl", "0x0300180c"], capture_output=True, text=True).stdout or "0", 16):
            print("Full reset first...", flush=True)
            subprocess.run([fel, "wdreset"], check=True)
            time.sleep(3)
            wait_for(fel, 30, "it did not come back from the reset: hold power for ten seconds")
        code = subprocess.run(cmd).returncode
        if code == 0 and a.log:
            fetch_log(fel, a.log_at, a.log, work)
        sys.exit(code)


if __name__ == "__main__":
    main()
