# First test on a real RG35XX Pro

You need the device, charged, and a spare microSD card (4 GB or more). **The card will be
erased.** Nothing is written to the device itself or to the card in the second slot. Take the
original card out and keep it safe: putting it back is how you undo all of this.

1. Write `kidgloves-rg35xxpro.img.gz` to the spare card and put it in slot **TF1**.
2. Hold the power button until a light comes on. Give the first start a minute.

## If something shows up

Tick these off:

- [ ] PIN screen appears, right way up, colours right (dark blue to purple)
- [ ] D-pad, A, B, X, Y, START, SELECT, MENU, L1, R1, L2, R2
- [ ] Left stick moves on the shelf in the right directions
- [ ] 2048 plays
- [ ] A Game Boy and a Super Nintendo game run smoothly, with clean sound
- [ ] Volume buttons; loudest volume in the grown-ups' menu
- [ ] Headphones silence the speaker
- [ ] Brightness in the grown-ups' menu
- [ ] Power button: screen off, and on again
- [ ] Battery symbol looks believable; it turns yellow when charging
- [ ] "Turn off" really turns it off; the clock is right after ten minutes off
- [ ] Charging while switched off

## If the screen stays dark

Wait two full minutes, then hold power for about ten seconds to switch off. Put the card in a computer.

| What you find | What it means |
|---|---|
| A drive KIDGLOVES with `Logs/boot.txt` | The system started and the screen didn't. The log says why |
| Only KGBOOT, no KIDGLOVES | It stopped in the bootloader or early in the kernel |

A red light means that the launcher keeps stopping: `Logs/launcher.txt` says why.

Note whether any light came on, what colour, and whether the screen glowed at all.

## Send back

The whole `Logs` folder, the list above, and what the sticker on the back says. The logs
hold hardware details and game file names, nothing else.
