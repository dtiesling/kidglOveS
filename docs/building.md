# Building kidglOveS

On Linux, with the [usual Buildroot tools](https://buildroot.org/downloads/manual/manual.html#requirement):

    make            # about an hour the first time; image in build/output/images
    make launcher   # after changing only launcher/
    make check      # plays through the launcher on this computer (set KG_CORES)
    make qemu       # boots the finished image in QEMU and uses it

What was compiled once is kept in `build/ccache` (2 GB at most), so building again in a new output folder is
much faster than the first time.

`KG_CORES` is a folder of libretro cores built for your own computer.

To publish a version, use `/release` in Claude Code, also in a cloud session. It opens a pull request with the
release notes. Merging it makes GitHub Actions tag `main`, then build, test and publish the image. The steps are
in [.claude/skills/release](../.claude/skills/release/SKILL.md).

| Where | What |
|---|---|
| `launcher/` | The shelf, the grown-ups' menu and the game player: one C program, no GPU, no toolkit |
| `os/board/rg35xxpro/` | Kernel and bootloader configuration, patches, start-up scripts, image layout |
| `os/package/` | Buildroot packages for the emulators, button driver and launcher |
| `tests/qemu.py` | End-to-end test of the image |
| `site/` | The website, plain HTML. Changes on `main` are published by themselves. To see it here: `python3 -m http.server -d site` |

The finished image is `build/output/images/kidgloves-rg35xxpro.img.gz`. To install it, follow the
[README](../README.md#install).
