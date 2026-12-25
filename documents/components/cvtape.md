# cvtape.py : tapes

It turns a recording of a Cybersette into the byte tape (`.cvt`) the emulator uses, and back. The format, and how the decoding works, are in `../tapeformat.md`. It needs numpy.

| | |
| --- | --- |
| `cvtape.py decode <tape.wav> [tape.cvt]` | Decode a recording. `--channel left` or `right` if the data isn't where it is expected (the right, if it is stereo) ; `--set key=value ...` for header lines |
| `cvtape.py list <tape.cvt>` | The header, the blocks, and what the ROM would load |
| `cvtape.py wav <tape.cvt> [tape.wav]` | Make a recording of it, for a real machine |
| `cvtape.py set <tape.cvt> key=value ...` | Change header lines ; `key=` removes one |
| `cvtape.py mend <tape.cvt> <bad> <good>` | Mend a block spoilt by dropouts from a good copy of it on the same tape : both by their time, in seconds |

## A new tape

1. `cvtape.py decode new.wav`. It says how many bytes had a bad stop bit : there should be none.
2. `cvtape.py list new.cvt`. The ROM should load something and run $0500. An error here is a dropout, or the wrong channel.
3. `cvtape.py set new.cvt title=... note=...`
4. Run it. If it asks questions first, `boot=` has the keys that answer them, and `keys=` any keys of its own :

    ```
    cvtape.py set escape.cvt 'boot=1YOU\n2' 'keys=4=A 5=F 6=K 7=P 8=7 9=4 0=1 -=ON'
    ```
5. Add it to `TAPES` in `source/tests/runtests.py`, which prints the checksum of the screen it gets to if that isn't the one given.
