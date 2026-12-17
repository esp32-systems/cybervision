# The Cybervision's tapes

How a Cybersette carries its programs, and the emulator's byte tape (`.cvt`) made from one. Found by decoding the three recordings we have (`source/scripts/cvtape.py`, 17th December 2026), with the ROM's loader (`rom.asm`) for the bytes' meaning.

## The sound

- **Channels** : stereo, the data on the right, a voice on the left (Escape, Sub-Chase) ; or mono, data only (Dollarwatch).
- **Bits** : one every 508µs (1967 baud). A **0** is two cycles of 3934Hz, a **1** one cycle of 1967Hz : the same length.
- **Rest** : between bytes and blocks the line sends 0s (3934Hz).
- **A byte** : a start bit **1**, the 8 bits **highest first**, a stop bit **0** : 10 bits, 5.08ms. Sometimes there is an extra 0 between bytes (5.5ms apart).

```
  ... 0 0 0 | 1 | b7 b6 b5 b4 b3 b2 b1 b0 | 0 | 0 0 ... | 1 | ...
     resting start      the byte             stop  resting  start
```

A whole 2K program takes about 10.5 seconds.

## The bytes

The ROM's loader reads them from `INP 2` (EF2 says one is ready) with the motor (Q) on :

```
anything        up to 255 bytes (the recordings have BD 00 00 00 : a 1 in the leader's noise, then 0s)
A5 A5           the sync : the ROM shows "STAND BY . . ."
spare           1 byte, not used (the recordings have A5 : so A5 A5 A5)
start           2 bytes, high first
end             2 bytes, high first : the last byte loaded
more            1 byte : not 0 if another program follows (its own sync first)
data            start to end
```

There is no checksum. When the last program is in, the ROM stops the motor and runs $0500 (an `LBR $0500` it builds at $07FD). A tape with no sync in its first 255 bytes gets "CHECK THE TAPE.", and a key starts again.

## What the recordings hold

| Tape | Length | Bytes | Blocks | The ROM loads | Then |
| --- | --- | --- | --- | --- | --- |
| Dollarwatch | 13.8s | 2,060 | 1 | $0000-$07FF at 1.3s | nothing more |
| Escape (107) | 207s | 11,160 | 39 | $0000-$07FF at 1.5s | its own loads : $0980-$0FFF (the screen) at 13s, $0000-$07C0 at 23s, $0000-$0720 at 35s, $0000-$04FF at 116s, $0000-$07C0 at 195s ; and 33 short blocks |
| Sub-Chase | 232s | 9,920 | 47 | $0000-$07FF at 6.7s | another $0000-$07FF at 33s, $0500-$07FF at 45s, $0000-$04FF at 51s, $0000-$01FF at 112s, and short blocks ; at 216s and 228s the loads of 33s and 45s again |

- Every program, the first or not, starts as the ROM expects (`BD 00 00 00 A5 A5 A5`, start, end, more) : the programs load the later ones with the same format, presumably with their own copy of the loader (Emma 02 marks tape routines at $0089 and $0668 in RAM).
- The **short blocks** are 9 bytes, `2A 00 00 A5 A5 A5 A5 A5 A5` (sometimes `00`, `50`, `80`, `90`, `F0` or `A5` for the `2A`), between the voice's passages : cues the programs wait for with their own code. They are made so that the ROM's loader, if it meets one, passes over it : it reads `A5 A5` as a sync, then a load of one byte to $A5A5 (where there is nothing) with the next block's first byte as its "more", not 0, so it goes on to the next program.
- **Escape** decodes with no errors.
- **Sub-Chase** is a whole side of the Introductory Cybersette, not one program. Its last two loads (216s, 228s) are second copies of those at 33s and 45s, with dropouts : the tape's level falls to a fifth, and 3 bytes are lost from each (and 2 spoilt in the second). The first copies are whole, and the `.cvt` has the damaged ones mended from them (`cvtape.py mend`, noted in its header) : choosing no briefing loads everything through to the last copy, which must be whole for the game to start.
- The recordings may have been trimmed at their start : Escape's first program is 1.5s in.

## The byte tape (`.cvt`)

The bytes, when they come, and a header ; made from a recording by `cvtape.py decode`, and committed in `tapes/` (the recordings are not : `tapes/wav/`, local only).

```
"CVT" $1A           4 bytes     the mark
length              2 bytes     the header's length, low byte first
header                          UTF-8 lines, "key: value"
blocks                          each : a time (4 bytes, low first : ms from the tape's start),
                                a length (2 bytes, low first), the bytes
```

A block is a run of bytes less than 20ms apart ; a gap starts a new one. The emulator offers a block's bytes from its time (real time) or as soon as the CPU reads the last (fast).

**The header** : `title`, `source` (the recording), `length`, `voice` (the recording whose left channel is the voice, played in real time), `number` (the catalogue's), `series`, `note`, `mended`, and :

- `boot` : the keys that start it, typed by `-run` and the menu's "reset and run", each when the program asks for one : letters, digits, space (ON), `\n` (ENT), `\b` (OFF). Escape's is `1YOU\n2` : one player, initials YOU, no instructions.
- `keys` : the game's own keys, over the usual ones : pairs of a PC key (A-Z, 0-9, `-` `,` `.` `/`, UP DOWN LEFT RIGHT SPACE) and a keypad key (A-Z, 0-9, ON, OFF, ENT, CLR), as `4=A UP=E`. Escape's bat has eight places, the left column of the pad (A F K P 7 4 1 ON, top to bottom), so its line puts them on 4 5 6 7 8 9 0 - (as Emma 02 does).

## In the emulator

- **A `.cvt`** : its bytes, at their times. Fast mode (the default) gives each byte as soon as the last is read ; real time gives them as the tape reaches them, and plays the voice : the left channel of the recording named by `voice:`, looked for beside the `.cvt`, then in a `wav` directory beside it (`tapes/wav/`, where the recordings are kept, not committed).
- **A `.wav`** goes in the deck as it is : the emulator decodes it as `cvtape.py` does (`cv_tapewav.c`), a piece each frame, offering bytes as it finds them ; a stereo one's left channel is its voice. On the PC that takes a few frames ; on the board, several seconds for a long tape. The three recordings decode to the same bytes as their `.cvt`s, but Sub-Chase's isn't mended (its no-briefing route waits for ever at the end).

## cvtape.py

```
cvtape.py decode <tape.wav> [tape.cvt] [--channel left|right] [--set key=value ...]
cvtape.py list <tape.cvt>               the header, the blocks, what the ROM loads
cvtape.py wav <tape.cvt> [tape.wav]     a stereo recording : the data right, silence left
cvtape.py set <tape.cvt> key=value ...  change the header (key= removes a line)
cvtape.py mend <tape.cvt> <bad> <good>  a block spoilt by dropouts : its program from the sync on
                                        replaced by a good copy's, if no more than 4 bytes differ
                                        (blocks by their time in seconds ; noted as `mended`)
```

- **Decoding** : a Schmitt trigger on the data channel, its threshold 30% of the signal's peak over the nearest 2.5ms (so dropouts are read) but never under 6% of the recording's level (so the noise between the data isn't) ; the half cycles sorted into short (under 190µs) and long (190-400µs) ; four shorts a 0, two longs a 1 ; then the bytes framed as above.
- **Checked** : each tape decoded, made back into a `.wav` and decoded again : the same bytes, the blocks' times within 1ms.
