# cybervision

An emulator of the Cybervision 2001 : Montgomery Ward's home computer of 1978, made by Authorship Resource Inc. (ARI) around RCA's CDP1802. It has the 1802, 4K of RAM, the 1K ROM, the display, the two keypads, the speaker and the cassette deck with its voice, and it loads and runs the three programs known to survive as recordings : Escape, Sub-Chase and Dollarwatch.

It runs on the Olimex ESP32-P4-PC board (HDMI, a USB keyboard) and on a PC (Linux or Windows, SDL3), from one source.

```
make emulators
build/cybervision -storage tapes -run escape.cvt
```

[documents/gettingstarted.md](documents/gettingstarted.md) has the rest ; [documents/limits.md](documents/limits.md) how close it is.

| | |
| --- | --- |
| **Tapes** | As bytes (`.cvt`), loaded in a second or so, or in real time with the voice ; or a `.wav` recording as it is |
| **The tape menu** | F12, or F8 for the tapes alone : choose, wind, reset and run. Kept in `cv.cfg` |
| **Speed** | The Cybervision's own (checked against a video of a real one, to 0.3%), 2 or 8 times it, or flat out |
| **The debugger** | F10 : registers, code, memory, step, a breakpoint |
| **control.py** | From the PC : type, read the screen, load tapes, look at memory, record the sound |

## Documents

| | |
| --- | --- |
| [gettingstarted.md](documents/gettingstarted.md) | Building it, running it, the keys, the tapes |
| [limits.md](documents/limits.md) | What isn't emulated, or is a guess |
| [hardware.md](documents/hardware.md) | The hardware, as far as it is known |
| [tapeformat.md](documents/tapeformat.md) | The tapes : the sound, the bytes, the `.cvt` |
| [rom.asm](documents/rom.asm) | The ROM, disassembled and commented |
| [library/](documents/library) | The parts : [cpu1802](documents/library/cpu1802.md), [cv](documents/library/cv.md) (the machine), [cvvideo](documents/library/cvvideo.md), [control](documents/library/control.md) |
| [scripts/](documents/scripts/README.md) | The Python scripts |
| [4001.md](documents/4001.md) | The 4001 prototype : what it would need |
| [cybersettes.pdf](documents/cybersettes.pdf) | The Cybersette tapes from the 1978 Wards catalogue |
| [plan.md](documents/plan.md), [status.md](documents/status.md) | The plan, and where the work is |

## Files

| | |
| --- | --- |
| roms/cybervision2001.bin | The 1K ROM |
| roms/font4001.bin | The 4001's character ROM (ours : 7-bit ASCII, after the 2513's shapes, 8 x 6) : [documents/font4001.png](documents/font4001.png), a screen of it [documents/screen4001.jpg](documents/screen4001.jpg) |
| tapes/*.cvt | Dollarwatch, Escape, Sub-Chase as byte tapes |
| source/apps/cybervision | The application |
| source/components | The parts it is made of |
| source/runtime | What stands in for the board on the PC |
| source/environment | The makefiles and the board's project |
| source/tests | `testtapes.py` : loads and runs each tape |
