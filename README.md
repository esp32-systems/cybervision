# cybervision

### Cybervision 2001 emulation on the ESP32-P4-PC board

This is an emulator for the Cybervision 2001, the home computer that Montgomery Ward sold in 1978. It was made by Authorship Resource Inc. around RCA's CDP1802, with two keypads, and a cassette deck that loaded its programs and talked over them. It runs on the Olimex ESP32-P4-PC (HDMI, USB keyboard and gamepads, SD card) and, with the same code, on a PC.

Its ROM and tapes aren't here : `documents/roms.md` says what they are, and where they go. `documents/limits.md` says how close it is to a real one.

| | |
| :-: | --- |
| **Tapes** | As bytes (`.cvt`), loaded in a second or so, or in real time with the voice. Or a `.wav` recording, as it is. |
| **The three known programs** | Escape, Sub-Chase and Dollarwatch load and run. |
| **The timing** | Checked against a video of a real one, to 0.3%. |
| **The menu (Print Screen)** | The tapes, winding, resetting, and the speed. |
| **The debugger (Scroll Lock)** | The registers, code disassembled, and memory. Step, step over, run to a breakpoint, reset. |

```
make -C source/cybervision run ARGS="-run escape.cvt"         on the PC
make -C source/cybervision upload                             on the board
```

## Documents

| In `documents/` | |
| --- | --- |
| `install.md` | Putting a ready made version on the board, or on Windows |
| `roms.md` | The ROM it needs, and where it goes |
| `usage.md` | How to build it and use it, the options, the tapes, the keys, and `control.py` |
| `tapeformat.md` | The tapes : the sound, the bytes, and the `.cvt` |
| `limits.md` | What isn't emulated, or isn't exactly |
| `enhancements.md` | What it has that a real one doesn't |
| `validation.md` | Programs that were tried |
| `todo.md` | What is left to do |
| `components/` | A page for each part |
| `development/` | For working on it. Start with `aistatus.md` |

It is under the MIT licence (`LICENSE`), with some parts by others (`NOTICE`).
