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
| **Print Screen**, F12 | The menu |
| **F8** | Its list of tapes |
| **Scroll Lock** | The debugger |
| **Ctrl-F12** | Turbo, on or off |
| **F11**, held | As fast as it will go |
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

Print Screen opens it over the Cybervision's picture. The machine stops while it is open. Up and down move, Return chooses, left and right change, Escape closes.

| | |
| --- | --- |
| Reset | It starts again and the tape is rewound, so the ROM loads it |
| Reset, and run the tape | And the keys that start it are typed |
| Put in a tape, and run it | Choose one, and do the same with it |
| Tape | Choose what is in the deck, or nothing. As on a real one, reset it to load it |
| Wind it | Left and right wind it a block at a time. Return rewinds it |
| Tape's speed | Fast, or real time |
| Speed | The Cybervision's |

Under them is what the tape's header says. The choices, and the tape, are kept in `cybervision.cfg` (in `/cybervision` on the SD card). Options on the command line are used after them.

## The debugger

Scroll Lock stops the 1802 and shows its registers, code and memory, with the keys at the bottom of its screen.

## control.py

`source/scripts/control.py` controls it on the board through the USB-C port, or with `-r` on the PC (started with `-control`) : tapes, typing, the screen as text, files, memory, registers, pictures and speed. With no arguments it lists its commands.

```
python3 source/scripts/control.py -r tape run escape.cvt
python3 source/scripts/control.py -r screen
```
