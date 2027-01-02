<div align="center">

<img src="docs/images/hello.png" width="480" alt="The kidglOveS start screen: a waving red mitten above the name">

# kidglOveS

**Turn an Anbernic RG35XX Pro, or soon an R36S, into a kid's first game console.**

[Download](../../releases) · [Compatibility](#compatibility) · [Install](#install) · [Add games](#add-games) · [Help](#good-to-know)

</div>

Retro handhelds are a great size for small hands, but their menus are made for grown-ups.
kidglOveS replaces all of that with one shelf of big pictures. Pick a game, press A, play.
Press MENU to come back. Kids can't get lost, change a setting or lose their place, and
grown-ups decide how long and how late.

It runs from its own microSD card. Nothing is installed on the handheld itself, so putting the
original card back brings the original system back.

> [!WARNING]
> **kidglOveS is an ongoing project in beta.** It has been successfully tested on an RG35XX Pro, but
> expect rough edges. The R36S version is new and has not been tried on a real R36S yet.
> If something doesn't work, the [first test guide](docs/first-test.md) can help.

## What it looks like

| | |
|:---:|:---:|
| <img src="docs/images/shelf.png" width="400" alt="The shelf: large game tiles in rows of three, with a mitten peeking over the chosen one"><br>**The shelf.** All games in one place, last played first. | <img src="docs/images/game.png" width="400" alt="The game 2048 being played"><br>**Playing.** 2048 is included. MENU saves and goes back. |
| <img src="docs/images/bedtime.png" width="400" alt="A sleeping mitten under a moon with the words Time for bed!"><br>**Bedtime.** Games are saved before time is up. | <img src="docs/images/grown-ups.png" width="400" alt="The grown-ups' menu with play time, bedtime, volume and other settings"><br>**For grown-ups.** Hidden behind two buttons and a PIN. |
| <img src="docs/images/gloves-off.png" width="400" alt="Gloves off: a slate blue screen like suit cloth, with a list of all games, tabs for each console, and details of the chosen game"><br>**Gloves off.** Every game in one quiet list, for when the kids are asleep. | |

<sub>Pictures come from the real interface, running on a computer. Apart from 2048, the games on the shelf are made-up examples.</sub>

## What it does

- **Shows what's what.** Every cover has a small mark for its console, such as NES or GBA.
- **Shows the battery.** It is on top of the shelf: red when nearly empty, with a flash while charging.
- **Saves by itself.** Every game goes on exactly where it was left.
- **Keeps to your limits.** Set minutes per day, bedtime, wake-up time and the loudest volume.
- **Takes the gloves off.** Grown-ups can play too: every game, no limits, and saves and favorites of their own.
- **Stays offline.** There is no networking in the system at all: no Wi-Fi, no store, no ads.
- **Takes rough handling.** The system itself is never written to, so switching off at a bad moment
  can't break it. If a game crashes, the shelf comes back.

## Compatibility

| Device | Status |
|---|---|
| **[Anbernic RG35XX Pro](https://anbernic.com/products/rg35xxpro)** | Supported (beta) |
| **R36S** | Coming in the next version, experimental: built and tested in an emulator, not on a real one yet |

**An R36S has to be a real one.** Many shops sell clones that look the same with another chip or other parts inside.
kidglOveS is not made for those and may not start. To find out, put the original card in a computer before you start:
a real one has a file called `rk3326-r36s-linux.dtb` or `rk3326-r35s-linux.dtb` on it, while
`rk3326-evb-lp3-v12-linux.dtb` means it is a clone.
The R36S Plus and the R36 models with a square or larger screen are not supported either.

Other models, including the rest of the RG35XX family, are not supported yet. Want kidglOveS on another
device? [Open an issue](../../issues) and tell us which one.

## Install

You need an RG35XX Pro or a real R36S, a spare microSD card (4 GB or more) and a computer with a card reader.
**The spare card will be erased.**

1. **Download** the image for your handheld from [Releases](../../releases): `kidgloves-rg35xxpro-vX.Y.Z.img.gz`,
   or `kidgloves-r36s-vX.Y.Z.img.gz` from the next version on. If it isn't listed there yet, you can
   [build it yourself](docs/building.md).
2. **Write it to the spare card** with [balenaEtcher](https://etcher.balena.io). There is no need to
   unpack it. Check that you picked the right card. If your computer then offers to format or
   initialize the card, say no and eject it.
3. **Start it.** With the handheld off, take out the original card and keep it safe. Put the new one
   in the **TF1** slot and hold the power button until a light comes on. The first start prepares the
   card, so give it a minute. **On an R36S** the screen may stay dark at first: see [below](#the-screen-of-the-r36s).
4. **Make a PIN before handing it over.** Hold **START + SELECT** for a second, choose four numbers
   and set the clock. Whoever gets there first picks the PIN. Limits are in the same menu.

[docs/first-test.md](docs/first-test.md) has more detailed steps for Mac, and help if it won't start.

### The screen of the R36S

The R36S has been built with at least eight different screens, and software can't tell which one is inside. If nothing
shows up after a minute, or the picture is garbled, hold the power button until the light goes out. Then hold
**R1 and one of these buttons**, turn the handheld on, and keep holding them for five seconds:

| With R1 | Screen of |
|---|---|
| Up | R36S-V21 and V22. This is what it tries by itself |
| Right | R36S-V30 |
| Down | R36S-Y02 |
| Left | R36S-V12, "Panel 4" |
| X | R36S-V12, "Panel 0" |
| A, B, Y | Early ones, known as "Panel 1", "Panel 2" and "Panel 3" |

Wait half a minute, and try the next one if it stays dark. The handheld remembers the last one you picked. Names such as
R36S-V21 are on the circuit board inside. There is no need to open the handheld for that, trying is quicker. You can also
write the number, 1 to 8 in the order of this list, into `screen.txt` on the drive called KGBOOT.

## Update

From the next version on, a card that has kidglOveS doesn't have to be written again. Games, saves and settings stay.

1. **Download the updater** from [Releases](../../releases): `kidgloves-updater-mac-vX.Y.Z.zip` or `kidgloves-updater-windows-vX.Y.Z.exe`.
   The new version for every handheld is inside.
2. **Open it.** It is not signed with a paid certificate, so your computer warns you the first time:
   - **Mac:** open the zip and double-click **kidglOveS Updater**. Dismiss the warning, then go to System Settings > Privacy & Security,
     scroll down and choose **Open Anyway**.
   - **Windows:** double-click the file, then choose **More info** and **Run anyway**.
3. **Connect the handheld**, in one of two ways:
   - **By USB, with the card left in:** hold START + SELECT, choose **Update by USB** and plug in a cable that carries data, not
     just power. This needs a card that already has the next version, and has not been tried on a real handheld yet.
   - **In a card reader:** turn the handheld off and put the card in the computer. This works for v0.1.1 too.
4. **Choose Update** when it has found your handheld.
5. **Eject** KGBOOT, and KIDGLOVES if it is there. Turn the handheld off and on again to start the new version.

If it is interrupted, update again. The updater can't change the bootloader: if a version needs a new one, its release notes
say so, and the card has to be written as a whole.

<details><summary>On Linux, or without the app</summary>

Download the image for your handheld and `update_card.py`. With Python 3.8 or newer:

    python3 update_card.py kidgloves-rg35xxpro-vX.Y.Z.img.gz

</details>

## Add games

1. Hold START + SELECT and choose **Turn off**, then put the card in your computer.
2. Copy games you own onto the drive called **KIDGLOVES**. Use the `Games` folder or any folders of your own:
   they are all searched, however deep, except `Saves`, `BIOS` and `Logs`. Leave the other drive, KGBOOT,
   alone: that is the system.
3. For a cover, add a `.png` or `.jpg` with the same name as the game, such as `Space Cat.png` for
   `Space Cat.gb`. Without one, the handheld takes a picture from the first ten seconds of the game
   while the shelf is on screen. Once played, the shelf shows where the game was left off.
4. Eject both drives before taking the card out.

**More room:** a second microSD card in the **TF2** slot can hold more games. Format it as exFAT or FAT32 and
copy games and covers onto it, in any folders you like. Put it in while the handheld is off. The handheld only
reads it: saves, settings and `BIOS` files stay on the first card. This is new and has not been tried on the handheld yet.

**Without taking the second card out:** connect the handheld to a computer with a USB cable that carries data, not just
power. Hold START + SELECT and choose **Copy games by USB**. The card in TF2 shows up as a drive. Copy games onto it and
**eject it on the computer** when you are done: the new games are then on the shelf. Nobody can play meanwhile, and pulling
the cable early can damage what is on the card. The first card, with the saves, is never shared. This has not been tried on
the handheld yet either.

kidglOveS plays the major consoles up to the first PlayStation, and the handhelds of that time and a
little after:

| | |
|---|---|
| **Nintendo** | Game Boy, Game Boy Color, Game Boy Advance, Virtual Boy, NES, Famicom Disk System, Super Nintendo |
| **Sega** | SG-1000, Master System, Game Gear, Mega Drive (Genesis), Mega CD (Sega CD), 32X |
| **Sony** | PlayStation |
| **NEC** | PC Engine (TurboGrafx-16), PC Engine CD |
| **SNK** | Neo Geo, Neo Geo CD, Neo Geo Pocket |
| **Atari** | 2600, 5200, 7800, Lynx |
| **Others** | WonderSwan, ColecoVision, Intellivision, Odyssey 2 (Videopac), Vectrex |

[docs/consoles.md](docs/consoles.md) lists the kinds of files for each, how to add games on discs, and which
consoles need a file from the real machine. One game per `.zip` works too, except for discs. No games are
included except 2048.

## Good to know

- **Choosing games:** hold START + SELECT and pick **Choose games**. A shows or hides one game, and X hides
  every game in the list, or shows them all when every one is hidden. Left and right turn the page, and holding
  up or down keeps scrolling. Y finds games by name or console, or lists only those on the shelf.
- **Playing yourself:** hold START + SELECT and pick **Take the gloves off**. You get every game, hidden ones too,
  without play time, bedtime or loudest volume, and none of it counts as the kids' play time. Your saves are apart
  from theirs, in `Saves/Gloves off`. X makes a game a favorite, or no longer one, and your
  favorites come first. L1 and R1 change the console, Y searches, and START has the options,
  with **Put the gloves back on**. Do that, or turn it off, before handing it over: it always starts with the kids' shelf,
  but waking it from a short nap goes on where you were, without a PIN.
- **Won't charge, or a computer doesn't see it?** Use the USB-A to USB-C cable that came with the handheld. Cables with
  USB-C at both ends may do nothing at all, even good ones. If your computer only has USB-C, put a hub or adapter with a
  USB-A socket in between.
- **Power button:** turns the screen off. After three minutes the handheld saves and powers down.
- **Forgot the PIN?** It is in `settings.ini` on the KIDGLOVES drive. Limits stop a child with the
  handheld, not one with a computer.
- **Backing up:** copy the `Saves` folder. Yours are in there too.
- **Starting a game from the beginning:** choose **Start a game over** in the grown-ups' menu.
  What the game saved by itself is kept, except the best score in 2048.
- **If the power is cut mid-game,** at most about half a minute of play is lost.
- **Daylight saving:** change the clock by hand.
- **On an R36S:** the button marked FN is MENU. Copying games and updating by USB may not work; a card reader does.
- **Not supported yet:** HDMI output.
- **Something wrong?** [Open an issue](../../issues) and describe what you saw. The files in the
  `Logs` folder help; they hold hardware details and the names of your games.

## Building and changing it

See [docs/building.md](docs/building.md).

## Thanks and licences

The hardware support is the work of the [ROCKNIX](https://github.com/ROCKNIX/distribution)
project and the linux-sunxi community. The kernel and U-Boot patches, device tree and panel
files in `os/board/rg35xxpro` come from ROCKNIX (commit `36fdfa07eb63`, GPL-2.0; authors are
named in each patch). The patches were only refreshed so they apply exactly.

Those in `os/board/r36s` come from ROCKNIX too (commit `603169497393`), which builds on the U-Boot that Hardkernel made for
the Odroid Go Advance. What each screen needs was read from the original device trees, as collected by
[dArkOSRE-R36](https://github.com/southoz/dArkOSRE-R36) and [arkos4clone](https://github.com/lcdyk0517/arkos4clone).
The R36S image also contains loaders from [Rockchip](https://github.com/rockchip-linux/rkbin) that come without source code.
They may be passed on, but not taken apart.

The emulators are Gambatte, mGBA, FCEUmm, Snes9x, Genesis Plus GX, PicoDrive, PCSX ReARMed, Beetle (PCE Fast,
NeoPop, Cygne and VB), Geolith, Stella, a5200, ProSystem, Handy, Gearcoleco, FreeIntv, O2EM and vecx, as
libretro cores.

Font: Fredoka (SIL OFL 1.1). Libraries in `launcher/vendor`: stb (public domain), libretro.h (MIT).

**Snes9x, Genesis Plus GX and PicoDrive may not be used commercially.** An image containing them can be
shared for free but not sold, nor sold on a device. Remove `BR2_PACKAGE_LIBRETRO_SNES9X`,
`BR2_PACKAGE_LIBRETRO_GENESIS` and `BR2_PACKAGE_LIBRETRO_PICODRIVE` if that matters to you.
