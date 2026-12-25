# Cybervision 2001 : hardware

Compiled from these sources, marked where it matters :

- **ROM** : what the ROM does, from the CyberVision Information Center's commented disassembly (`https://cybervision.mattpilz.com/`, `downloads/CyberVision 2001 (ROM).zip`, REV 1.0, 27th March 2023), checked against our own reading of `build/roms/cybervision/cybervision2001.bin`.
- **CIC** : the CyberVision Information Center's pages : the chips on the logic board, the keypads, the SN76430N.
- **EMMA** : Emma 02 (`github.com/etxmato/emma_02`) : its machine files (`data/Xml/Cybervision/*.xml`) and source (`src/sn76430n.cpp`, `src/cvkeypad.cpp`), read for behaviour, never copied.
- **CAT** : the Montgomery Ward 1978 catalogue, pages 2 and 3 (`documents/cybersettes.pdf`).
- **4001** : ARI's Cybervision 4001 system diagram (29th October 1979, COSMAC ELF gallery), "fully backward compatible" with the 2001 : `documents/4001.md`.
- **DEC** : our own decoding of the three recordings (`source/scripts/cvtape.py`), 17th December 2026.
- **VID** : a real Cybervision running : Matt Pilz, "CyberVision 2001: April Repair Effort and Demonstration", `https://www.youtube.com/watch?v=Ny_wlzNvWjs`, Escape from about 1:00. The reference for what the emulator should look and sound like : the colours, where the picture sits, Escape's keys, its speed, the sound. Frames looked at : section Display.

Nothing here was measured on a machine but what VID's sound and picture give (section Timing), and there is no schematic. Where the sources disagree, or something is a guess, it says so. Kept up to date as the work finds more (the plan's section 3.7) ; each change dated in the list at the end.

## Summary

| | |
| --- | --- |
| Made | 1978-79, by Authorship Resource Inc. (ARI) for Montgomery Ward ; about 10,000 sold. The 3001 is the same machine with more RAM ; a 4001 prototype with BASIC in ROM was never sold |
| CPU | RCA CDP1802 (U1). Clock about 2.52MHz : 2.51748MHz (EMMA), "assuming 2.52MHz" (ROM's comments). An 8-clock machine cycle : about 315,000 a second. Its relation to the 3.58MHz crystal : not known |
| RAM | 2K data (U6-U21) and 2K video (U41-U56), each sixteen 2101 (256 x 4 static) (CIC) |
| ROM | 1K, CDP1834CE mask ROM (U22), "Original ROM by John Powers / ARI, '77" (ROM) |
| I/O | Four CDP1852 8-bit ports (U2-U5) (CIC) ; their port numbers are not known beyond what the ROM uses |
| Display | 64 x 32 cells of 2 x 3 blocks : 128 x 96, four colours on black. The SN76430N (U80) makes the sync and colour, 3.58MHz crystal : NTSC |
| Keypads | Two, 40 keys each, A-Z, 0-9, ON, OFF, CLEAR, ENTER |
| Cassette | Built in, stereo : data on the right channel, a voice on the left. Byte-wide to the CPU |
| Sound | Through the television. Not used by the ROM |
| Power | Three 7805 regulators (U39, U90, U91) |

## Memory map

| Address | | Source |
| --- | --- | --- |
| $0000-$07FF | Data RAM. The ROM's stack grows down from $07FF ; programs from tape are run at $0500 | ROM |
| $0800-$0FFF | Video RAM (section Display) | ROM, EMMA |
| $1000-$7FFF | Not known : nothing, or mirrors of the RAM. EMMA : nothing | - |
| $8000-$83FF | ROM | ROM, EMMA |
| $8400-$FFFF | Not known : nothing, or mirrors of the ROM | - |

The ROM's own RAM use : RF the stack pointer at $07FF ; the `LBR $0500` it builds at $07FD-$07FF (from RB, set to $0500 at reset) to run a loaded program ; RD used as a pointer for tape input from $07FF (ROM).

## At reset

- The 1802 clears P, X, R0 and starts at $0000. The ROM's first instructions are `LDI $80 ; PHI R0`, so the ROM must be seen at $0000 at reset : how the hardware does it is not known. The emulator mirrors the ROM at $0000 until the first fetch from $8000 or above (plan, section 3.2). EMMA simply starts at $8000.
- EF lines at reset (EMMA) : EF1 1, EF2 1, EF3 0, EF4 1.
- The ROM clears the screen, starts the cassette motor and shows "CYBERVISION", then waits for a tape (CIC).

## I/O used by the ROM

| | | |
| --- | --- | --- |
| `INP 1` | The key code (section Keypads) | ROM $812A, $812D |
| EF3 | A key is ready | ROM $812B (`BN3`) |
| `INP 2` | The next byte from tape | ROM $80D2 |
| EF2 | A byte from tape is ready | ROM $80D0 (`BN2`) |
| Q | The cassette motor : 1 runs | ROM `SEQ` $804E, `REQ` $80C6 |

Nothing else : no `OUT`, no interrupts, no DMA, no `IDL`. (A quick disassembly here once showed `OUT 2`, `INP 5`, `OUT 7` and others : they are bytes in the ROM's data tables.)

Used by programs, not by the ROM, according to EMMA : `OUT 4` bit 0 the sound, `OUT 4` with Q and EF1 writing to tape. Not checked.

## Display

- **Memory** : $0800-$0FFF, one byte a cell. The cell's column is address bits 0-5 (64 across), its row bits 6-10 (32 down) (EMMA ; the ROM's clear routine agrees : "64 (63 used) bytes per 3 screen lines", "32 * 3 lines = 96 lines").
- **A cell** : 2 dots across, 3 down.

  | Bits | |
  | --- | --- |
  | 7-6 | The colour of the cell's dots |
  | 5, 4 | Top row : right, left |
  | 3, 2 | Middle row : right, left |
  | 1, 0 | Bottom row : right, left |

  So 128 x 96 dots, each cell's dots one colour, the rest black. The ROM writes its text with $C0 in the top bits (ROM, $83BC).
- **Colours** : EMMA : 0 white, 1 yellow, 2 green, 3 red (shown as pink, $FFC0CB). The SN76430N's own video inputs give yellow and light blue, with the background set by a voltage on pin 3 (CIC) : so which colours the four values really give is not certain.
- **The chip** : the SN76430N (U80) is a sync generator, colour generator and video mixer for 1970s TV games, not a display controller : the dots come from logic reading the video RAM. No original data sheet is known. Horizontal sync about 4.85µs, vertical sync 3 lines, blanking 19 lines, colour burst 14 cycles (CIC, from "How to Repair Video Games", 1978).
- **Frame** : NTSC, 60Hz (the 3.58MHz crystal). Whether the CPU can tell where the picture is : not known. EMMA redraws once a field.
- **What a real one shows** (VID, Escape, looked at frame by frame 17th December 2026) :
  - Four colours on black, as EMMA : **white** (most text), a **light yellow-green** (highlighted text : "ESCAPE", "1. ONE", "2. NO"), **yellow** (the game's frame and scores) and a **pink-red** (the title's bricks : pinkish white faces, red edges ; the stripes in the game). So EMMA's choice, pink for the fourth, looks right ; green is yellower than EMMA's pure $00FF00. To settle with better pictures (step 10 looked again, at text with all four together : the same four, the second an amber yellow, the green a yellow-green, the fourth a very pale pink).
  - Text : about 4 dots wide and 5 high a character, so 2 cells across and 2 down (with gaps), as the ROM's own text ; about 16 characters a line on the text screens. A solid block after a question is the cursor (it may flash : not seen yet).
  - The picture does not fill the television : a black border all round, wider at the sides.
  - Escape's title is a wall of bricks with "ESCAPE!" in a hole ; then questions (one or two players, the player's initials, instructions ?), "NOW BUILDING ESCAPE WALLS... ONE MOMENT...", "CHOOSE A FIELD : 1. COLDITZ 2. DEVILS ISLAND 3. STALAG 17", and the game : two players (CYB, the machine, and the initials) with scores at the top in a yellow frame, a field on the left, coloured stripes on the right.
  - Answers are given by the number keys. The pad seen is the 40-key one, in a black frame.
- **The picture's timing** (4001) : a 3.58MHz oscillator and TV sync generator, then a 6.04MHz phase locked loop, then display address counters. 6.04MHz is likely the dot clock or a multiple. The CPU has its own clock.
- **Sharing the memory** (4001) : the display memory is reached by the CPU and the display through a multiplexer. Not shown which waits, but VID answers it : white specks are scattered over the picture just while the CPU is writing to it (Escape's title coming off the tape, each new screen of text), so **the picture misses a byte** and the CPU doesn't wait. The emulator doesn't show the specks.
- **Text** : drawn in blocks from the ROM's own character table : each character a column of bytes using their low six bits (ROM).

## Keypads

- Two plastic membrane pads (TI), marked LEFT and RIGHT, interchangeable, each on a 13-wire ribbon to a 24-pin Burndy connector ; an 8 x 5 matrix, the CD4532B priority encoder U58 (CIC).
- 40 keys : A-Z, 0-9, ON, OFF, CLEAR, ENTER. No arrows : programs use letters.
- `INP 1` gives the key's code, bit 7 set for the second pad ; EF3 says a key is waiting. The ROM reads `INP 1`, waits for EF3, reads `INP 1` again.
- A latch (EMMA's behaviour) : a key going down latches its code and sets EF3 ; `INP 1` reads it and clears EF3. No repeat, no release seen ; when a key is let go while another is held, the held one is latched. The ROM's first `INP 1` fits this : it clears a stale key (ROM). How the CD4532B and the CDP1852 do it on the board is not known.
- The codes (ROM, the table at $81D4) :

  | Keys | Codes |
  | --- | --- |
  | 0-9 | $17 $0E $16 $26 $0D $15 $25 $0C $14 $24 |
  | A-J | $08 $10 $20 $40 $00 $09 $11 $21 $41 $01 |
  | K-T | $0A $12 $22 $42 $02 $0B $13 $23 $43 $03 |
  | U-Z | $44 $04 $45 $05 $46 $06 |
  | ON, ENTER, OFF, CLEAR | $0F $07 $27 $47 |

- Not known : whether a release is seen, whether a held key repeats.

## Cassette

- **The recording** (DEC) : FSK, a bit every 508us (1967 baud) : a 0 is two cycles of 3934Hz, a 1 one cycle of 1967Hz. The line rests at 0. A byte is a start bit 1, its 8 bits highest first, a stop bit 0 : 10 bits, 5.08ms (sometimes an extra 0 between bytes). EMMA's "start bit 1" agrees. All in `documents/tapeformat.md`. On the logic board : CD4098B monostables U23, U26 and a CD4034B U24 on the cassette input (CIC) ; a CA3130 (U27) and a CD4046B PLL (U84) may be the demodulator (a guess).
- **Speed** (4001) : 2000 baud, read and write, with motor control from the CPU. (DEC : 1967 baud, a bit one cycle of the low tone.)
- **To the CPU** : whole bytes. EF2 says one is ready, `INP 2` reads it.
- **Channels** : data right, voice left (EMMA, CIC). The voice is played to the television ; some tapes (Dollarwatch) are mono, data only.
- **Motor** : Q (ROM). When it stops, the tape coasts on for a moment, and bytes passing then are lost : the emulator takes 100ms (a guess). Sub-Chase needs some : its program stops the motor one byte into a cue block, and the rest must be gone before the ROM's loader looks again (DEC, step 7).
- **The programs load their own parts** with the ROM's loader, from $804F (with the motor started there), so later parts have the same format as the first (DEC).
- **Cue blocks** : 9 bytes, `2A 00 00 A5 A5 A5 A5 A5 A5` (sometimes `00`, `50`, `80`, `90`, `F0` or `A5` first), between the voice's passages. The programs read them with their own code (EF2 at $0597, Escape and Sub-Chase). If the ROM's loader meets one, it takes it as a sync and a one-byte load to $A5A5 (nothing there) whose "more" byte, the next block's first, is not 0 : so it goes on to the next program, harmlessly (DEC).
- **Seen in use by the programs** (step 7's log) : `OUT 4` ($FF, at $0583), EF2 and `INP 2` at $0597, EF3 at $0616 (their own key wait). Not EF1, EF4, or another `INP` or `OUT` so far (DEC).
- **The format** (ROM's loader, $8062-$80C7) :

  ```
  anything            up to 255 bytes until the first $A5 (else "CHECK THE TAPE" ; a key restarts)
  $A5 $A5             the sync ; the ROM shows "STAND BY . . ."
  spare               1 byte, read and not used
  start               2 bytes, high first : where the program goes
  end                 2 bytes, high first : its last byte
  more                1 byte : not 0 if another program follows
  data                start to end inclusive
  (start, end, more, data again, while more is not 0)
  ```

  When the last is in, the ROM stops the motor and jumps to $0500 with P = 0, X = D (RD = $07FF). No checksum. Checked by running the ROM's loader on the emulator's 1802 with a made-up tape. The whole ROM, commented : [rom.asm](`reference/rom.asm`, not in the repository).
- Programs in RAM work the tape themselves too : EMMA marks $0668 (fast forward) and $0089 (record) in RAM.

## Timing

A real machine (VID, its sound and frames) against the emulator, 17th December 2026, the CPU at 2.51748MHz (EMMA) and the tape in real time :

| | VID | Emulator | |
| --- | --- | --- | --- |
| Escape's bounces (median of about 40 pieces of sound each) | 240.2Hz | 240.2Hz | CPU |
| | 896.9Hz | 899.1Hz | CPU : 0.2% |
| | 1,650.5Hz | 1,656.0Hz | CPU : 0.3% |
| "THANK YOU" on the screen | 2.06s | 2.06s | CPU |
| "NOW BUILDING ESCAPE WALLS" until it is wiped | 13.5s | 13.6s | tape (about 10s of it) and CPU |
| The tape's 1 tone, heard in the sound | 1,959Hz | 1,967Hz nominal | the deck's speed |

(The video's frames are 0.04s apart ; its own clock isn't known to better than 0.1% or so.) So the CPU's clock is 2.517MHz to about 0.3%, perhaps a little less, and it isn't slowed by the display.

The recordings' bytes come every 5.04-5.07ms (Escape, Sub-Chase) and 5.15ms (Dollarwatch) : decks differ by a percent or two. The emulator uses 5.05ms.

## Sound

The ROM makes no sound. EMMA : one bit, `OUT 4` bit 0. DEC (step 8) agrees : Escape's and Sub-Chase's note routine ($056F) plays a list of note bytes n, each by counting a byte down from $FF to 0 through `OUT 4` with a delay of n between : bit 0 changes at every step, a square wave with a half period of 14 + 4n machine cycles, 255 half periods a note (so low notes last longer). Escape's title plays 648Hz (n = 57) ; its game 240, 900 and 1,656Hz.

The tape's voice is on the recording's left channel, heard (in real time) through the same television. Escape's voice starts 34 seconds in, with its instructions. The 4001's diagram has a "tone output" from the tape write circuit's side into the RF modulator, with the cassette's voice : the television's speaker is the only sound. The logic board has "audio decoding" at its top (CIC). To find from the programs.

## Chips (CIC)

| | |
| --- | --- |
| U1 | CDP1802 CPU |
| U2-U5 | CDP1852 8-bit I/O ports |
| U6-U21 | 2101 static RAM : data |
| U22 | CDP1834CE 1K ROM |
| U23, U26 | CD4098B dual monostable (cassette) |
| U24 | CD4034B bus register |
| U27 | CA3130 op-amp |
| U41-U56 | 2101 static RAM : video |
| U58, U88 | CD4532B priority encoders (U58 the keypads) |
| U80 | SN76430N sync / colour generator, 3.58MHz crystal |
| U84 | CD4046B PLL |
| U39, U90, U91 | 7805 regulators |

91 chips in all. The CIC's table has some mistakes (part numbers and data sheet links that don't match). High resolution photographs of the board are on the CIC (`downloads/CyberVision Logic Board Photographs (High Resolution).zip`) : the place to look for the reset logic, the port decoding and the clock.

## Changes

- 17th December 2026 : the speed checked against VID (Timing) ; the picture, not the CPU, gives way when both want the display memory (Display) ; from VID.
- 17th December 2026 : the speaker's square wave and the note routine (Sound), from DEC.
- 17th December 2026 : the motor's coasting, the programs' own loads, cue blocks, the ports the programs use (Cassette), from DEC.
- 17th December 2026 : the tape's bits and bytes (Cassette), from DEC.
- 17th December 2026 : the keypad's latch (Keypads), from EMMA.
- 17th December 2026 : the ROM disassembled (`reference/rom.asm`, not in the repository) : programs run at $0500, not $0005 as written before ; the spare byte after the sync.
- 17th December 2026 : written, from the ROM, CIC, EMMA and CAT. VID added as a source, and what its frames show (Display). What the 4001's diagram says about the 2001 (Display, Cassette, Sound).
