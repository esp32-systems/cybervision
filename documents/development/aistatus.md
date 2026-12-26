# AI status

**Version 1.1 is released**, and its own files were tried on Linux, Windows (Wine) and the board, where it keeps to full speed (26th December 2026).

Read this first. It is for whoever picks the project up.

## What it is

An emulator of the Cybervision 2001 for the Olimex ESP32-P4-PC, and for the PC with SDL3. Everything works but what is in `../limits.md`. It follows the reference design, `/aux/systems/common/reference.md`, since 25th December 2026.

## Where things are

| | |
| --- | --- |
| `source/cybervision` | The application : options, the ROM, keys, menu, settings |
| `source/components/cybervision` | The machine : `components/cybervision.md` has its files |
| `source/components/cvvideo` | Its display |
| `source/components/cpu1802` | The CPU, and its debugger |
| The other components | The COMX-35 emulator's |
| `source/scripts/cvtape.py` | Makes a `.cvt` from a recording |
| `hardware.md` | What is known of a real one, and from where |
| `plans.md` | The plan that it was first made to, with where each part came from |
| `disks`, `documents/reference` | The tapes ; the ROM's disassembly, the script that makes it, and the catalogue. Not committed |

## Working rules

- **The board is shared.** Use it only when the owner says so for that time, and as `/aux/systems/board.md` says. `make compile` is always all right.
- **Commit at the end of each stage, and push it.** It is https://github.com/esp32-systems/cybervision. GitHub builds each push, and makes the releases : `github.md`, which says what to check first.
- Build for the PC and the board, and run `tests.md`, before each commit.
- Change a document in the same commit as what it describes. Take things out of `todo.md` when they are done.
- No code is copied from MAME or Emma 02.

## Known traps

- **`cpu1802.totalCycles` only moves at the end of `CPURun()`.** What needs the exact time of an `OUT` adds the core's own `done` to it, as `_Output()` does.
- **The tape's times must be exact.** Any rounding puts the voice out of step after a few minutes.
- **The deck coasts for 100ms when the motor stops.** Sub-Chase needs it.
- **Programs read `INP 1` once, to forget any key, before they ask for one**, so the keys that start a tape are typed only when it looks at EF3.
