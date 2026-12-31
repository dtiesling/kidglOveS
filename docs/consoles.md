# Consoles, files and folders

Every major console up to the first PlayStation and the Nintendo 64, and the handhelds of that time and a little after:

| Console | Files | Emulator | Needs in `BIOS` |
|---|---|---|---|
| Game Boy, Game Boy Color | `.gb` `.gbc` | Gambatte | |
| Game Boy Advance | `.gba` | mGBA | |
| Virtual Boy | `.vb` | Beetle VB | |
| NES | `.nes` `.unf` | FCEUmm | |
| Famicom Disk System | `.fds` | FCEUmm | `disksys.rom` |
| Super Nintendo | `.sfc` `.smc` | Snes9x | |
| Nintendo 64 | `.n64` `.z64` `.v64` | Mupen64Plus-Next | |
| SG-1000, Master System, Game Gear | `.sg` `.sms` `.gg` | Genesis Plus GX | |
| Mega Drive (Genesis) | `.md` `.gen` `.smd` `.bin`\* | Genesis Plus GX | |
| Mega CD (Sega CD) | disc | Genesis Plus GX | `bios_CD_U.bin`, `bios_CD_E.bin` or `bios_CD_J.bin`, for the game's region |
| 32X | `.32x` | PicoDrive | |
| PlayStation | disc, `.pbp` | PCSX ReARMed | nothing, but some games only run with a real one, such as `scph5501.bin` |
| PC Engine (TurboGrafx-16) | `.pce` | Beetle PCE Fast | |
| PC Engine CD (TurboGrafx-CD) | disc | Beetle PCE Fast | `syscard3.pce` |
| Neo Geo | `.neo` | Geolith | `aes.zip` or `neogeo.zip` |
| Neo Geo CD | disc | Geolith | `neocdz.zip` |
| Neo Geo Pocket, Color | `.ngp` `.ngc` | Beetle NeoPop | |
| Atari 2600 | `.a26` `.bin`\* | Stella 2014 | |
| Atari 5200 | `.a52` `.bin`\* | a5200 | |
| Atari 7800 | `.a78` `.bin`\* | ProSystem | |
| Lynx | `.lnx` | Handy | |
| WonderSwan, Color | `.ws` `.wsc` | Beetle Cygne | |
| ColecoVision | `.col` `.bin`\* | Gearcoleco | `colecovision.rom` |
| Intellivision | `.int` `.bin`\* | FreeIntv | `exec.bin` and `grom.bin` |
| Odyssey 2 (Videopac) | `.bin`\* | O2EM | `o2rom.bin` |
| Vectrex | `.vec` `.bin`\* | vecx | |

\* Many consoles use `.bin`, so it only counts inside a folder with the console's name, such as
`Atari 2600/`. The same goes for `.rom`.

- **Folders:** games can be anywhere on the card, in folders of any name and depth. Only `Saves`, `BIOS` and `Logs` at the
  top of the card are left out. Saves go by the folder and the file's name, so renaming or moving a game makes it a new one.
  The folder `Games` doesn't count: `Games/NES/Cat.nes` and `NES/Cat.nes` are the same game.
- **Discs** are `.cue` with `.bin`, `.iso` or `.chd`. The console is read from the disc itself. A `.chd` can't be
  looked into, so it is taken for a PlayStation game unless it is in a folder called `Sega CD`,
  `PC Engine CD` or `Neo Geo CD`.
- **More than one disc:** list the `.cue` or `.chd` files in a text file ending in `.m3u`, one per line. It becomes one
  game on the shelf. SELECT + L2 + R2 puts in the next disc.
- **BIOS:** some consoles need a file from the real machine. It goes into the folder `BIOS` on the card. None are
  included. A game that lacks one says which.
- **Not here:** Saturn, 3DO and Jaguar are from the same years, but too much for this handheld's processor.

Games on cartridge can be zipped, discs can't. No games are included except 2048.

## Nintendo 64

The only console here that is drawn by the graphics chip. It has not been tried on the handheld yet: expect some games to
be slow or to have faults in the picture.

| Nintendo 64 | RG35XX Pro |
|---|---|
| Control stick | Left stick |
| D-pad | D-pad |
| A, B, START | A, B, START |
| Z | L2 or R2 |
| L, R | L1, R1 |
| C buttons | Right stick; X is also C up and Y is C left |

A memory pak is always plugged in, and there is no rumble. The place in a game takes about 17 MB on the card for each
game, much more than on the other consoles.
