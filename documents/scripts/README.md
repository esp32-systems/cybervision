# The scripts

Python 3 programs, in `source/scripts`, run on the PC. Each says how to use it at its top.

| Script | Does | Needs |
| --- | --- | --- |
| [control.py](control.md) | Controls the emulator : typing, the screen, tapes, files, memory | pyserial, for the board |
| [cvtape.py](cvtape.md) | Turns a recording into a byte tape, and back ; lists and changes one | numpy |
| `disrom.py` | Disassembles the ROM into `rom.asm`, with the comments in `disrom_notes.py` | |
| `makefont4001.py` | Makes the 4001's character ROM and its pictures | Pillow |
| `bin2c.py` | Turns the ROM into a C array, when building | |

```
python3 source/scripts/disrom.py roms/cybervision2001.bin > documents/rom.asm
python3 source/scripts/makefont4001.py roms/font4001.bin documents/font4001.png documents/screen4001.jpg
```

`source/tests/testtapes.py` loads and runs each tape in the PC's emulator, without a window, and checks the screen it gets to. Run it after `make emulators`.
