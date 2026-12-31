# Building kidglOveS

On Linux, with the [usual Buildroot tools](https://buildroot.org/downloads/manual/manual.html#requirement):

    make            # an hour or more the first time; image in build/output/images
    make launcher   # after changing only launcher/
    make check      # plays through the launcher on this computer (set KG_CORES)
    make qemu       # boots the finished image in QEMU and uses it

`KG_CORES` is a folder of libretro cores built for your own computer. The Nintendo 64 test also needs `KG_EGL`, a libEGL
such as Mesa's `libEGL.so.1`.

To publish a version, use `/release` in Claude Code, also in a cloud session. It opens a pull request with the
release notes. Merging it makes GitHub Actions tag `main`, then build, test and publish the image. The steps are
in [.claude/skills/release](../.claude/skills/release/SKILL.md).

| Where | What |
|---|---|
| `launcher/` | The shelf, the grown-ups' menu and the game player: one C program, no toolkit. Only Nintendo 64 games use the graphics chip |
| `os/board/rg35xxpro/` | Kernel and bootloader configuration, patches, start-up scripts, image layout |
| `os/package/` | Buildroot packages for the emulators, button driver and launcher |
| `tests/qemu.py` | End-to-end test of the image |

The finished image is `build/output/images/kidgloves-rg35xxpro.img.gz`. To install it, follow the
[README](../README.md#install).
