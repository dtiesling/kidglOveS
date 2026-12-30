# kidglOveS

A small operating system that turns an Anbernic RG35XX Pro into a kid's game shelf.

A red mitten waves while the card is made ready, and there are the games: a page of big
pictures and not much else. Pick one, press A, play. Press MENU to go back to the games.

> **Status: not yet tried on a real RG35XX Pro.** The interface, the emulators and the whole
> system image are tested in emulation. The bootloader, screen, buttons, sound, battery and
> clock can only be checked on the device: see [docs/first-test.md](docs/first-test.md).

## What it does

**For kids**
- One shelf for all consoles, with the last games played in front. No menus and no settings,
  just a small mark on each cover for the console it is for.
- Every game saves itself and goes on exactly where it was left. There are no saves to manage.
- MENU saves and goes straight back to the games.
- A gentle countdown before time is up. Games are saved first.
- A game without a picture gets one by itself: while nobody is playing, it runs unseen for ten
  seconds and its title screen, or whatever else stood still last, goes on the shelf.

**For grown-ups** (hold START + SELECT for a second; nothing on screen gives this away)
- Minutes per day, bedtime and wake-up time, and "15 more minutes".
- Loudest volume, brightness, and which games are on the shelf, listed with their console.
- Offline by construction: the kernel has no networking in it at all.

**Built to be mistreated**
- The system runs from memory and is never written to, so switching off at a bad moment can't break it.
- Each game runs in its own process. If one crashes or hangs, the shelf comes back.
- Saves are replaced whole or not at all.

| Console | Files | Emulator |
|---|---|---|
| Game Boy, Game Boy Color | `.gb` `.gbc` | Gambatte |
| Game Boy Advance | `.gba` | mGBA |
| NES | `.nes` | FCEUmm |
| Super Nintendo | `.sfc` `.smc` | Snes9x |
| Mega Drive, Master System, Game Gear | `.md` `.gen` `.smd` `.sms` `.gg` | Genesis Plus GX |

Any of these can be zipped. No games are included except 2048.

## Using it

These steps are for a Mac.

1. Write `kidgloves-rg35xxpro.img.gz` to a spare microSD card with
   [balenaEtcher](https://etcher.balena.io). [docs/first-test.md](docs/first-test.md) has the
   details. Leave the card that came with the device alone.
2. Put it in the TF1 slot and switch on. The first start prepares the rest of the card,
   then shows the games.
3. Hold START + SELECT, make a PIN and set the clock. Do this before handing it over: whoever
   gets there first picks the PIN. Then choose "Turn off". Put the card in your Mac and drag your games into
   the `Games` folder of the drive called KIDGLOVES in Finder. `READ ME.txt` there explains
   pictures, saves and the PIN. Ignore the other drive, KGBOOT: that is the system.
4. Eject both drives in Finder before taking the card out.

To go back to the original system, put the original card back in.

Good to know:
- The power button turns the screen off. After three minutes it saves and powers down.
- Limits stop a child with the handheld, not one with a computer: settings and PIN are
  plain text on the card, so that a grown-up can't get locked out.
- To start a game from the very beginning, use the game's own menu, or delete its `.state` file
  from the `Saves` folder. Some games also have a button combination for it.
- If the power is cut mid-game, at most about half a minute of play is lost.
- The clock has no time zone. Change it by hand for daylight saving.
- There is no HDMI output and no second-card support yet.

## Building

On Linux, with the [usual Buildroot tools](https://buildroot.org/downloads/manual/manual.html#requirement):

    make            # about an hour the first time; image in build/output/images
    make launcher   # after changing only launcher/
    make check      # plays through the launcher on this computer (set KG_CORES)
    make qemu       # boots the finished image in QEMU and uses it

`KG_CORES` is a folder of libretro cores built for your own computer.

| Where | What |
|---|---|
| `launcher/` | The shelf, the grown-ups' menu and the game player: one C program, no GPU, no toolkit |
| `os/board/rg35xxpro/` | Kernel and bootloader configuration, patches, start-up scripts, image layout |
| `os/package/` | Buildroot packages for the emulators, button driver and launcher |
| `tests/qemu.py` | End-to-end test of the image |

## Thanks and licences

The hardware support is the work of the [ROCKNIX](https://github.com/ROCKNIX/distribution)
project and the linux-sunxi community. The kernel and U-Boot patches, device tree and panel
files in `os/board/rg35xxpro` come from ROCKNIX (commit `36fdfa07eb63`, GPL-2.0; authors are
named in each patch). The patches were only refreshed so they apply exactly.

Font: Fredoka (SIL OFL 1.1). Libraries in `launcher/vendor`: stb (public domain), libretro.h (MIT).

**Snes9x and Genesis Plus GX may not be used commercially.** An image containing them can be
shared for free but not sold, nor sold on a device. Remove
`BR2_PACKAGE_LIBRETRO_SNES9X` and `BR2_PACKAGE_LIBRETRO_GENESIS` if that matters to you.
