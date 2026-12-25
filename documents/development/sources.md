# Sources

No code was copied from another emulator. Emma 02 and MAME were read, to see how the hardware behaves. `hardware.md` has where each fact is from.

| Source | Used for |
| --- | --- |
| comx-35 (the owner's), commit `5d1beb4` | The framework, the 1802, the debugger, the menu, settings, `control` and `control.py` |
| dai (the owner's) | The deck's menu and typing, in the first version |
| The CyberVision Information Center, https://cybervision.mattpilz.com/ | The chips, photographs, and a commented disassembly of the ROM |
| A video of a real one, https://www.youtube.com/watch?v=Ny_wlzNvWjs | The timing, the colours, the sound |

## The licence, and what may be published

- **MIT** (`LICENSE`), with the parts by others in `NOTICE`.
- **The ROM, its disassembly, the tapes and the catalogue aren't ours to publish**, so they aren't in the repository. The owner's copy has them in `documents/reference`, `build/roms` and `disks`.
- `font4001.bin`, the 4001's characters, is ours : `makefont4001.py` makes it.
