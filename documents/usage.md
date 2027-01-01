# Using the Cybervision emulator

What isn't emulated, or not exactly, is in `limits.md`. For a ready made version, see `install.md`.

## Building it

- For the PC : a C compiler, CMake, make and SDL3.
- For the board : PlatformIO. It fetches the rest the first time.
- Python 3. `control.py` needs pyserial to talk to the board, and `cvtape.py` needs numpy.

| In `source/cybervision` | |
| --- | --- |
| `make emulator` | The PC version, as `build/cybervision` |
| `make run ARGS="..."` | The same, then run it, with `disks` as its SD card |
| `make compile` | Build it for the board |
| `make upload` | Build it, and send it to the board |

It needs its ROM : `roms.md`.

## Options, on the PC

| Option | |
| --- | --- |
| `<file>` | Start this file, from anywhere on the PC. It can be before or after the options |
| `-start <file>` | Start one that is on the storage |
| `-run <tape>` | Put a tape in the deck, and type the keys that start it |
| `-load <tape>` | Put it in. The ROM loads it, and the rest is yours |
| `-deck fast` or `real` | Fast, or real time with the voice |
| `-type <text>` | Type on the keypads. `\n` is ENT |
| `-speed <n>` | 1 to 16 times a real one's speed. 0, or `max`, is flat out |
| `-frames <n>` | Run for n frames, then close |
| `-screenshot <file>` | Save the display when it closes, as a PPM file |
| `-dump <file>` | Save the memory when it closes : the 4K of RAM, and the registers |
| `-wav <file>` | Record the sound |
| `-storage <dir>` | The directory that is the SD card |
| `-headless` | No window |
| `-control [port]` | Let `control.py` control it, on TCP port 6565 |
| `-debug` | Start in the debugger |
| `--help` | List them |

A tape's name is its name in the storage.

## The keys

| PC | Cybervision |
| --- | --- |
| A-Z, 0-9 | The same |
| Return | ENT |
| Space | ON |
| Backspace | OFF |
| Escape | CLR |
| The arrows | E up, J down, F left, A right : what Sub-Chase uses |
| Caps Lock | The second (right) keypad, until it is pressed again |

| Key | |
| --- | --- |
| **Ctrl-F11** | The menu |
| **Scroll Lock** | The debugger |
| **Ctrl-F12** | Turbo, on or off |
| **Ctrl-Escape** | Reset |

A tape can have its own keys over these (`keys` in its header). The first gamepad is the left keypad, and the second the right : its directions are the arrows, and its buttons ENT.

## The tapes

| Tape | | Keys |
| --- | --- | --- |
| Escape | Two players break out through each other's walls. `-run` answers the first questions (one player, initials YOU, no instructions) : choose a level and a field | The bat goes straight to one of eight places : 4 5 6 7 8 9 0 - from top to bottom |
| Sub-Chase | A submarine. `-run` says no to the briefing | The arrows |
| Dollarwatch | Home accounts, kept on tape. It can't record here yet | As it says |

**Fast**, the deck gives each byte as soon as it is wanted, and the emulator runs flat out while it loads : a second or so. The voice is skipped, so screens that it would talk over go by at once.

**In real time** the tape takes as long as it did (Escape's is three and a half minutes), and the voice is heard if the recording that its header names (`voice: Escape.wav`) is beside the `.cvt`, or in a `wav` directory beside it :

```
build/cybervision -storage disks -load escape.cvt -deck real
```

## The menu

Ctrl-F11 opens it over the Cybervision's picture. The machine stops while it is open. Up and down move, Return chooses, left and right change, Escape closes.

| | |
| --- | --- |
| Reset | It starts again and the tape is rewound, so the ROM loads it |
| Load and run the tape | The one that is in, or if there is none it asks for one. It resets, and types the keys that start it |
| Tape | Choose what is in the deck, or nothing. As on a real one, reset it to load it |
| Wind it | Left and right wind it a block at a time. Return rewinds it |
| Tape's speed | Fast, or real time |
| Speed | The Cybervision's |

Under them is what the tape's header says. The choices, and the tape, are kept in `cybervision.cfg` (in `/software/cybervision` on the SD card). Options on the command line are used after them.

## The debugger

Scroll Lock stops the 1802 and shows its registers, code and memory.

| | |
| --- | --- |
| F5, Escape, Scroll Lock | Run |
| F7, F8 | One instruction, or over a call |
| F9 | A breakpoint at the top line, or none |
| F2 | Back to where it is |
| F1 | Restart |
| 0-9, A-F | The code's address. With Shift, the memory's |
| Up, Down | The memory, a screenful back or on |
| Tab, held | The picture |

## Controlling it from the PC

`source/scripts/control.py` controls the emulator from a PC while it runs : the board, over its USB-C cable, or with `-r` the PC version, if that was started with `-control`. In the Windows and Linux downloads it is beside the emulator, as `control.py`, and needs Python 3. It copies files, starts programs, presses keys, takes pictures, reads and changes memory, and measures the speed. [control.md](control.md) has all its commands, as `-h` does.

```
control.py start escape.cvt   put a tape in, and run it
control.py screen             the picture, as text
control.py shot               save the display, as shot.png
```

## The launcher

On a board with the launcher, which keeps several systems in its flash, **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift. The machine is stopped at once, as when the board is reset. Without the launcher it does nothing.
