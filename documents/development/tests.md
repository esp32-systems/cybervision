# Tests

```
make -C source/cybervision emulator
make -C source/components/cpu1802/test
python3 source/tests/runtests.py
```

It needs the ROM, in `build/roms/cybervision`, and the three tapes, in `disks`. All of it takes less than a minute. A group's name after it runs only that.

| | |
| --- | --- |
| `cpu1802/test` | Every instruction : the arithmetic with every D, operand and carry (3.2 million checks), and one by one against the data sheet (326) |
| `tapes` | Each tape, fast, to the screen it should get to |
| `real` | Escape in real time : the same screen, and no byte lost |
| `control` | `control.py`, the menu and the settings |
