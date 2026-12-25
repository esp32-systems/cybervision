# control.py : controlling the emulator from the PC

It controls the emulator on the board, through the USB-C port, or (with `-r`) on the PC, started with `-control` :

```
build/cybervision -storage tapes -control &
python3 source/scripts/control.py -r tape escape.cvt
python3 source/scripts/control.py -r reset
```

`make` at the top copies it to `build/control`, ready to run.

| Option | |
| --- | --- |
| `-r` | The emulator on the PC |
| `--port <port>` | The board's port (default `/dev/ttyACM0`, or `COM3` on Windows), or `tcp:host:port` |
| `-v` | Show what is sent |

| The Cybervision | |
| --- | --- |
| `type <text>` | Type on the keypads : A-Z 0-9, space ON, `\n` ENT, `\b` OFF, `\e` CLR ; `{2}` the second pad from there, `{1}` the first |
| `screen [-c]` | The screen as text (Unicode's block characters) ; `-c` in colour |
| `status` | Paused, typing, ready, and what the ROM is waiting for |
| `ready [-w]` | 1 if the ROM is waiting for a key or a tape ; `-w` waits until it is |
| `reset`, `pause`, `resume` | |
| `sound [file] [seconds]` | Record what is played into a `.wav` (5 seconds, at most 30) |
| `key <key> ...` | Press keys of the PC's keyboard, the emulator's own too : `key f12 down enter` |
| `shot [file]` | The display, as a PPM file |

| The tape | |
| --- | --- |
| `tape` | What is in the deck, and where it is |
| `tape <file>` | Put one in : on the storage, or a file on the PC (with `-r`). Then `reset` to load it |
| `tape eject`, `rewind`, `fast`, `real` | |

| The 1802 (numbers in hex) | |
| --- | --- |
| `regs`, `setreg <reg> <value>` | r0-rf d df p x t q ie |
| `peek <address> [n]`, `poke <address> <byte> ...` | Memory, as the CPU sees it |

| Files on the storage | |
| --- | --- |
| `ls [dir]`, `get <file> [local]`, `put <local> [file]` | List, copy from, copy to |
| `rm <file>`, `mv <old> <new>`, `mkdir <dir>` | Delete, rename, make a directory |

The board's log is off while it talks, and comes back when it finishes.
