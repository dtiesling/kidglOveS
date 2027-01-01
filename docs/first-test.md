# First test on a real RG35XX Pro

You need the device, charged, and a spare microSD card (4 GB or more). **The card will be
erased.** Nothing is written to the device itself or to the card in the second slot. Take the
original card out and keep it safe: putting it back is how you undo all of this.

## Write the card on your Mac

1. Install [balenaEtcher](https://etcher.balena.io) and put the spare card in your Mac.
2. Choose "Flash from file" and pick the `kidgloves-rg35xxpro-vX.Y.Z.img.gz` you downloaded. There is no need to unpack it.
   If your browser already did, the `.img` file works just as well.
3. Choose the card as the target. **Check its size and name**: everything on it goes.
4. Flash, and allow it when macOS asks for your password or for access to the card.
5. If macOS says the disk is not readable, choose **Eject**, never Initialize.
   A small drive called KGBOOT may appear in Finder. Eject it and take the card out.

<details><summary>Or in Terminal, without Etcher</summary>

Find the card. It is the one marked `external, physical` (or `internal, physical` in a built-in
card slot) whose size matches:

    diskutil list

Then write it, with the version you downloaded in place of `X.Y.Z` and your card's number in place of
`N` both times. **The wrong number erases
the wrong disk.** Nothing is shown while it works; Ctrl-T shows progress.

    diskutil unmountDisk /dev/diskN
    gunzip -c ~/Downloads/kidgloves-rg35xxpro-vX.Y.Z.img.gz | sudo dd of=/dev/rdiskN bs=4m
    diskutil eject /dev/diskN

</details>

## Start it

1. Put the card in slot **TF1**.
2. Unplug the charger and hold the power button until a light comes on, up to about ten
   seconds. Give the first start a minute.

## If something shows up

Tick these off:

- [ ] Switch off, on again, and time it from pressing the button to the games. `Logs/boot.txt` says when the card was ready and `Logs/launcher.txt` when the games were on screen, both counted from the start of Linux
- [ ] A red mitten and the name kidglOveS appear (only as long as the card needs), then the game 2048, right way up, colours right (orange on pale blue)
- [ ] Holding START + SELECT for a second asks you to make a PIN and set the clock
- [ ] D-pad, A, B, X, Y, START, SELECT, MENU, L1, R1, L2, R2
- [ ] Left stick moves on the shelf in the right directions
- [ ] 2048 plays; MENU goes straight back to the games; choosing it again goes on where you were
- [ ] A Game Boy and a Super Nintendo game run smoothly, with clean sound
- [ ] So do the ones that ask the most of the processor: PlayStation, 32X, Mega CD, Neo Geo and Virtual Boy
- [ ] A PlayStation game saves, goes on after MENU, and changes discs with SELECT + L2 + R2
- [ ] With a second card in TF2 that has games in some folder (try exFAT and FAT32), they are on the shelf and play. `Logs/boot.txt` has a line starting with `second card:`
- [ ] Without it, they are gone from the shelf, and back with their saves when it is back
- [ ] With a second card in TF2 and a USB data cable to a computer, **Copy games by USB** in the grown-ups' menu: a drive shows up, and the handheld says "Connected". A copied game is on the shelf after ejecting the drive, and plays. Note how long a big file takes. `Logs/launcher.txt` has lines starting with `USB:`
- [ ] The same once more, but pull the cable without ejecting: the handheld asks for the cable again, and B goes back
- [ ] The handheld still charges, switched on and off
- [ ] Volume buttons; loudest volume in the grown-ups' menu
- [ ] Headphones play and silence the speaker, also when plugged in before a game starts; the speaker is back when they come out. `Logs/launcher.txt` has a line `headphones: in` or `headphones: out` each time
- [ ] Brightness in the grown-ups' menu
- [ ] **Start a game over** in the grown-ups' menu: the game begins at its title
- [ ] **Take the gloves off** in the grown-ups' menu: the mitten comes off a hand in under a second without stuttering (`Logs/launcher.txt` has a line `glove off:` with the number of frames), then a slate blue list of all games, hidden ones too. The cloth behind it doesn't shimmer. A game played there starts from the beginning, and the kids' shelf goes on where it was
- [ ] Power button: screen off, and on again
- [ ] A battery symbol shows up at the top right once the charge is down to 15 %, and goes away when charging
- [ ] "Turn off" really turns it off; the clock is right after ten minutes off
- [ ] Charging while switched off

## If the screen stays dark

Wait two full minutes, then hold power for about ten seconds to switch off. Put the card in your Mac and look
in Finder's sidebar, under Locations.

| What you find | What it means |
|---|---|
| A drive called KIDGLOVES with `Logs/boot.txt` | The system started and the screen didn't. The log says why |
| Only KGBOOT, no KIDGLOVES | It stopped in the bootloader or early in the kernel |

The light tells how far it got:

| Light | What it means |
|---|---|
| None at all | The bootloader on this card did not start |
| Green, blinking fast | The bootloader runs, but neither kind of memory works with its settings |
| Green, steady, no red at any time | It stopped while setting up memory or loading the next step |
| Green and red together (orange or yellow) for good | Memory works. It stopped before or while loading Linux |
| Green and red together, then only green | Linux started. Look at the card, as above |
| Red after the picture was there | The launcher keeps stopping: `Logs/launcher.txt` says why |

Note the light, its colour, and whether the screen glowed at all.

**If the handheld will not start with the original card either**, a failed start can leave it
stuck. Hold power for ten seconds or press the small reset button, then try again.

## Send back

The whole `Logs` folder from the KIDGLOVES drive (right-click it and choose Compress to get
one file), the list above, and what the sticker on the back says. The logs
hold hardware details and game file names, nothing else.
