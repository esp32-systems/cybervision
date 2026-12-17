# cybervision

An emulator of the Cybervision 2001 (Montgomery Ward, 1978 : RCA CDP1802), for the Olimex ESP32-P4-PC board and the PC (SDL3), from one source. Not built yet : see [documents/plan.md](documents/plan.md) and [documents/status.md](documents/status.md).

| | |
| --- | --- |
| documents/plan.md | The plan |
| documents/status.md | Where the work is |
| documents/hardware.md | The hardware, as far as it is known |
| documents/rom.asm | The ROM, disassembled and commented (`source/scripts/disrom.py`) |
| documents/4001.md | The 4001 prototype : what it would need |
| documents/cybersettes.pdf | The Cybersette tapes from the 1978 Wards catalogue |
| documents/gri-756-flyer.pdf | George Risk Industries' Model 756 ASCII keyboard (1978) : the flyer, with its layout. Likely the 4001's keyboard (`4001.md`) |
| documents/gri-756-technical-data.pdf | The Model 756's technical data : the AY-5-2376 encoder, its pins and options |
| documents/tapeformat.md | The tapes : the sound, the bytes, the `.cvt` |
| roms/cybervision2001.bin | The 1K ROM |
| tapes/*.cvt | Dollarwatch, Escape, Sub-Chase as byte tapes (`source/scripts/cvtape.py`) |
| roms/font4001.bin | The 4001's character ROM (ours : after the 2513's shapes, 8 x 6) : [documents/font4001.png](documents/font4001.png), a screen of it [documents/screen4001.jpg](documents/screen4001.jpg) |
