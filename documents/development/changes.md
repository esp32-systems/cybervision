# Changes

Newest first.

## 1st January 2027 : version 1.5

- **Ctrl-F11 opens the menu**, and closes it. It was Print Screen, which Windows and Linux use for a picture of the screen. Print Screen is now an ordinary key.
- **The Windows and Linux downloads have `control.py`**, which works the emulator from a script or the command line. It needs Python 3. `control.md` has its commands.
- `install.md` explains the launcher, which keeps several emulators on the board.

## 1st January 2027 : version 1.4

- **On the SD card, everything but the ROMs is in `/software/cybervision`**, which was `/cybervision`. Move yours, or it won't find them. That is the games, the disks, and the settings. The ROMs stay in `/systems/roms/cybervision`.
- **The function keys are the computer's own again** : of those that controlled the emulator only Ctrl-F12 (turbo) is left, and the rest is in the menu (Print Screen).
- **On the PC, a file is started by its name by itself**, as the last thing on the line. `-start` is for one on the storage. `usage.md` has them.
- The parts that the emulators have in common are in one place, https://github.com/esp32-systems/components, as `source/shared`. Nothing is different to use. A `git clone` needs `--recurse-submodules`, or the first `make` fetches it.

## 29th December 2026 : version 1.3

- **On the SD card, the ROMs go in `/systems/roms/cybervision`**, which were in `/roms`. **Everything else is in `/cybervision`**. Move yours, or it won't find them.
- **A quick tap of Scroll Lock always stops it for the debugger**, and quick taps of the debugger's own keys work too. One that was let go before the debugger looked was missed.
- **The menu's lists start in `/cybervision`**, if it is there and nothing has been chosen yet, and not at the top of the card.
- **The lists of files show everything.** What can't be used here is grey, after the rest.

## 28th December 2026 : version 1.2

- **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift, on a board that has the launcher.
- **The debugger shows memory as separate bytes**, not run together.
- **`control.py` is the same in every one of these emulators.** What is only for this one is in `machine.py`, beside it. All the commands are in `documents/control.md`. Some have changed : `tape run` is `start`, `run` takes its frames in decimal. It can `try` a file from the PC, and `shot` takes PNG or PPM.
- **The debugger's keys are the same in every one of these emulators.** Up and Down move its memory, and Escape runs it. They are all in `documents/usage.md`.
- **The debugger's cycles are those since the frame began**, in decimal.

## 26th December 2026 : version 1.1

- **The board's green LED flashes while something loads.**
- **"Load and run the tape" in the menu** runs the one that is in, and only asks for one if there is none.
- **The menu doesn't flash** as the selection moves : only the rows that changed are drawn.
- **In a list of files, a letter goes to the first name that starts with it**, and again to the next.
- **The debugger's disassembly is in lower case**, but for its hex numbers.

## 25th December 2026 : version 1.0

- **Version 1.0 is released.**

## 25th December 2026 : the reference design

It follows `/aux/systems/common/reference.md`. The three tapes come to the same screens, and Escape's sound is the same (`../validation.md`).

- **The ROM is a file**, in `/roms/cybervision` on the SD card, and no longer built in (`../roms.md`).
- **The ROM, its disassembly, the tapes and the catalogue are out of the repository**, as they aren't ours to publish. They are still in the owner's copy.
- **The shared parts** (common, display, USB, HID, keyboard, sound, storage, ROMs, network, the build, the runtime, and the debugger) are the COMX-35's.
- **The 1802** is the COMX-35's, which was the same but for the debugger. `CPU_EFTEST` was added to it. It has the tests of both.
- **The display is 1280 x 720**, where it was 1024 x 768. A block is 7 pixels, not 8, so there is a border.
- **The menu** is on Print Screen, as well as F12, and has the tape list and the speed in it. F8 still opens the list.
- **The debugger** is on Scroll Lock, where it was F10.
- **ESC** is CLR. It closed the PC's program before, so CLR was Ctrl-Escape there. That resets it now.
- **The settings** are in `cybervision.cfg`, where they were in `cv.cfg`.
- **`-speed`** is a number, 1 to 16, or 0 for flat out. `-type`, `-frames`, `-screenshot`, `-dump` and `-wav` are new.
- **A tape's name is always in the storage.** On the PC it could be a full path before.
- **`runtests.py`** has the tests, and `control.py` is the COMX-35's, with `tape`.

## 17th December 2026

It was written, in eleven steps : the 1802, the machine, the keypads, `control.py`, `cvtape.py`, the deck, the sound and voice, the menu, and the timing, checked against a video of a real one.
