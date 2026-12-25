# Getting started

This emulates the Cybervision 2001, Montgomery Ward's home computer of 1978. It had no BASIC and no keyboard : two keypads, a television, and a cassette deck that loaded its programs and talked over them.

There are two ways to run it, which behave the same :

- **The PC** : in a window, on Linux or Windows.
- **The board** : the Olimex ESP32-P4-PC, with an HDMI monitor, a USB keyboard and an SD card. USB gamepads are optional.

What isn't emulated, or not exactly, is in [limits.md](limits.md).

## What you need

- For the PC : a C compiler, CMake, make and SDL3.
- For the board : PlatformIO (it fetches the rest the first time).
- Python 3 : the build uses it. `control.py` needs pyserial as well to talk to the board, and `cvtape.py` needs numpy.

The ROM is built in, and three tapes are in `tapes/`.

## On the PC

At the top of the repository :

```
make emulators
build/cybervision -storage tapes -run escape.cvt
```

`-storage` is the directory that stands for the SD card (the current directory, if it isn't given). `-run` puts a tape in the deck and types the keys that start it. Without a tape, the ROM shows CYBERVISION and waits for one : F8 lists them.

| Option | Does |
| --- | --- |
| `-run <tape>` | A tape in the deck, and the keys that start it typed (the tape's `boot` line, if it has one) |
| `-load <tape>` | A tape in the deck : the ROM loads it, and the rest is yours |
| `-deck fast` or `real` | Fast (the default), or real time with the voice |
| `-speed 1`, `2`, `8` or `unlimited` | Times the Cybervision's speed |
| `-storage <dir>` | The storage |
| `-debug` | Start in the debugger |
| `-control` | Let `control.py` control it, on TCP port 6565 |
| `-headless` | No window or sound, for testing |
| `--help` | List the options |

A tape is a name in the storage, or a full path on the PC. **Escape** closes the window (but in the tape menu it only closes the menu).

`make run ARGS="..."` in `source/apps/cybervision` builds and runs it too ; its storage is then `source/runtime/storage`.

## On the board

1. Copy the tapes (`tapes/*.cvt`) onto a FAT formatted SD card, and put it in the board. For the voice, put the recordings there as well, in a `wav` directory beside the tapes.
2. Connect the board's USB-C port to the PC, and in `source/apps/cybervision` :

    ```
    make upload
    ```

    `make serial` then shows its log (Ctrl+A Ctrl+X leaves).
3. The ROM's CYBERVISION appears on the monitor. F8 lists the tapes.

If the port isn't `/dev/ttyACM0`, change `SERIAL_PORT` in `source/environment/common.linux.make`.

## The keys

| PC | Cybervision |
| --- | --- |
| A-Z, 0-9 | The same |
| Return | ENT |
| Space | ON |
| Backspace | OFF |
| Escape (Ctrl+Escape on the PC) | CLR |
| The arrows | E up, J down, F left, A right : what Sub-Chase uses |
| Caps Lock | The second (right) keypad, until it is pressed again |
| **F8** | The tapes |
| **F10** | The debugger |
| **F11**, held | Flat out |
| **F12** | The tape menu |

A tape can have its own keys over these (`keys` in its header). The first gamepad is the left keypad, the second the right : its directions are the arrows, its buttons ENT.

## The tapes

| Tape | | Keys |
| --- | --- | --- |
| `escape.cvt` | Two players break out through each other's walls. `-run` answers the first questions (one player, initials YOU, no instructions) : choose a level and a field | The bat goes straight to one of eight places : 4 5 6 7 8 9 0 - from top to bottom |
| `sub-chase.cvt` | A submarine. `-run` says no to the briefing | The arrows |
| `dollarwatch.cvt` | Home accounts, kept on tape. It can't record here yet | As it says |

**Fast or real time.** Fast, the deck gives each byte as soon as it is wanted, and the emulator runs flat out while it loads : a second or so. The voice is skipped, so screens it would talk over go by at once. In **real time** the tape takes as long as it did (Escape is three and a half minutes long) and the voice is heard, if the recording its header names (`voice: Escape.wav`) is beside the `.cvt`, or in a `wav` directory beside it. The recordings aren't in the repository ([tapeformat.md](tapeformat.md) says where they came from). To hear Escape's instructions :

```
build/cybervision -storage tapes -load escape.cvt -deck real
```

A `.wav` can go in the deck as it is, but `cvtape.py decode` makes a `.cvt` of it, a few K instead of tens of megabytes ([scripts/cvtape.md](scripts/cvtape.md)).

## The tape menu

F12 opens it over the Cybervision's screen, and the Cybervision stops while it is open.

| | |
| --- | --- |
| Tape | Return lists the tapes, Delete empties the deck |
| Position | Left and right wind the tape a block at a time, Return rewinds it |
| Deck | Left and right : fast, or real time |
| Speed | Left and right |
| Reset | The Cybervision starts again and the tape is rewound, so the ROM loads it. R does this too |
| Reset and run | And types the keys that start it |

In the list, Return puts a tape in the deck (or opens a directory), and **R** puts it in, resets and runs it. F8 opens the list alone. A tape put in with Return while a program runs is just in the deck, as it would be on the real one : reset to load it.

The choices are kept in `cv.cfg` on the storage, and are used the next time, with the same tape in the deck. Options on the command line are used over them.

## The debugger

F10 stops the 1802 and shows its registers, the code and memory.

| | | | |
| --- | --- | --- | --- |
| F1 | Reset | F7 | Step |
| F2 | The code at the PC | F8 | Step over (a SEP to another register) |
| F5, F10 | Run | F9 | Breakpoint at the top line shown, or none |
| 0-9 A-F | The code's address | Shift 0-F | The memory's address |
| Tab, held | The Cybervision's screen | | |

## From the PC

`source/scripts/control.py` types, reads the screen, loads tapes, copies files and looks at memory, on the board or (with `-r`) the PC's emulator started with `-control` : [scripts/control.md](scripts/control.md).
