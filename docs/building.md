# Building kidglOveS

On Linux, with the [usual Buildroot tools](https://buildroot.org/downloads/manual/manual.html#requirement):

    make            # about an hour the first time; image in build/output/images
    make launcher   # after changing only launcher/
    make check      # plays through the launcher on this computer (set KG_CORES)
    make qemu       # boots the finished image in QEMU and uses it

That is for the RG35XX Pro. For the R36S, say so each time: `make BOARD=r36s`, `make BOARD=r36s qemu`. Its image is in
`build/output-r36s/images`, and it can only be built on an x86-64 computer.

What was compiled once is kept in `build/ccache` (2 GB at most), so building again in a new output folder is
much faster than the first time.

`KG_CORES` is a folder of libretro cores built for your own computer.

To put a build on a card that already has kidglOveS, without erasing it: `tools/updater/update_card.py build/output/images/kidgloves-rg35xxpro.img.gz`.
It replaces the files on KGBOOT but not the bootloader in front of it. So a new system should also start with the bootloader of
older versions.

The updater for a Mac and Windows is the same with a window, `tools/updater/app.py`, and has the images inside. Each can only be made on
its own system, so GitHub Actions does it, in `.github/workflows/updater.yml`, and tries it there on a card with `tests/updater.py`.
To see it here: `python3 tools/updater/app.py FOLDER`, with images called `kidgloves-rg35xxpro-vX.Y.Z.img.gz` in the folder.

To publish a version, use `/release` in Claude Code, also in a cloud session. It opens a pull request with the
release notes. Merging it makes GitHub Actions tag `main`, then build, test and publish the image. The steps are
in [.claude/skills/release](../.claude/skills/release/SKILL.md).

| Where | What |
|---|---|
| `launcher/` | The shelf, the grown-ups' menu and the game player: one C program, no GPU, no toolkit |
| `os/board/rg35xxpro/`, `os/board/r36s/` | Kernel and bootloader configuration, patches, image layout for each handheld |
| `os/board/common/` | Start-up scripts and whatever else is the same on all of them |
| `os/package/` | Buildroot packages for the emulators, button driver, launcher and the bootloader of the R36S |
| `tests/qemu.py` | End-to-end test of the image |
| `tools/updater/` | The updater for a card that already has kidglOveS |
| `site/` | The website, plain HTML. Changes on `main` are published by themselves. To see it here: `python3 -m http.server -d site` |

On the R36S, U-Boot runs `os/board/r36s/boot.ini`, which picks the device tree for the screen. Those are in
`os/board/r36s/dts`, one for each. To add a screen, translate `panel-init-sequence` and the timings of its original device
tree into another one of these, and give it a button in `boot.ini`.

The finished image is `build/output/images/kidgloves-rg35xxpro.img.gz`. To install it, follow the
[README](../README.md#install).
