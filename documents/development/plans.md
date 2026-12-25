# Cybervision 2001 Emulator : the plan

This is the plan it was first made to, in December 2026, all of it done but "later". The files, keys and options have changed since : `changes.md`. The ROM, tapes, `rom.asm` and the catalogue are no longer in the repository.

Written 17th December 2026. A plan for an emulator of the Cybervision 2001 (Montgomery Ward, 1978) on the Olimex ESP32-P4-PC board, with the same code on a PC (SDL3) : one source, two builds, built the way `/aux/claude/dai-computer` is built (which was built the way `/aux/claude/sinclair-ql` is). The 1802 core and its debugger come from `/aux/claude/old/comx35/comx-35`.

The first goal is **the whole machine, from tape** : the 1802, 4K of RAM, the 1K ROM, the SN76430N display, the keypads, the beeper and the cassette, running the programs Emma 02 distributes.

## 0. Conventions

- **RCA mnemonics** for the 1802 (`LDI`, `PLO`, `SEP`, `BN2` ...), as the COMX's disassembler shows them, with the Standard Call and Return Technique's `CALL` / `RETN` shown where a program uses it.
- **No code is copied from outside `/aux/claude`.** Emma 02 (`github.com/etxmato/emma_02`), MAME and anything else outside are read for behaviour, never copied. Code from `/aux/claude` (the DAI, QL, C65 and COMX-35 emulators) may be copied and adapted.
- **The ROM and the tapes are committed** (decided 17th December 2026, asked for), though they come from outside : `roms/cybervision2001.bin`, and the tapes as `.cvt` in `tapes/` (section 4). Code from outside is still never copied.
- **`documents/hardware.md`** holds what is known of the hardware, with its sources : kept up to date as each step finds more (asked for, 17th December 2026).
- The DAI's working rules : every change through a pull request on Codeberg (`codeberg.org/paulscottrobson/cybervision`), the file header style, the commit message style, documents updated when what the user sees changes.

## 1. What it is

The Cybervision 2001 (and the 3001, the same machine with more RAM) : an RCA CDP1802 at about 2.52MHz (an 8-clock machine cycle : about 315,000 cycles a second), 2K of data RAM and 2K of video RAM (sixteen 2101 256 x 4 chips each), a 1K mask ROM (CDP1834, "Original ROM by John Powers / ARI, '77"), a display built from discrete logic reading the video RAM, with a Texas Instruments SN76430N making the sync and colour (a 3.58MHz crystal : NTSC), two 40-key membrane keypads, four CDP1852 I/O ports, and a stereo cassette deck : data on the right channel, a voice on the left. There are no cartridges : every program comes from tape (a *Cybersette*), through the ROM's loader. About 10,000 were sold through Montgomery Ward in 1978-79.

Sources :

- **Emma 02** : its machine files (`data/Xml/Cybervision/*.xml`) and source (`src/sn76430n.cpp`, `src/cvkeypad.cpp`), read, not copied.
- **The CyberVision Information Center**, `https://cybervision.mattpilz.com/` : the chips on the logic board (with data sheets), the keypads, logic board photographs, and the ROM as images with a **commented disassembly** (`downloads/CyberVision 2001 (ROM).zip`, REV 1.0, 27th March 2023, by Marcel van Tongeren, Herb Johnson and Nobuyoshi). Its 1K image is byte for byte Emma 02's. It has no schematic, no tape timing, and its software list is empty.
- **The COSMAC ELF gallery**, `http://www.cosmacelf.com/gallery/cybervision/` : photographs, and the Montgomery Ward 1978 catalogue pages listing the 40 Cybersettes. Those are transcribed, with their pictures, in `documents/cybersettes.pdf`.

What is known so far :

| | |
| --- | --- |
| Memory | Data RAM $0000-$07FF (the ROM's stack from $07FF down ; programs run at $0500), video RAM $0800-$0FFF. ROM $8000-$83FF ; the 1802 starts at 0, so the machine must put the ROM there at reset (how : section 3.2) |
| Display | $0800-$0FFF : 64 x 32 cells, one byte each. Bits 7-6 the colour, bits 5-0 a 2 x 3 block of dots (bits 4,5 the top row, 2,3 the middle, 0,1 the bottom). 128 x 96 dots ; the ROM's comments agree ("64 (63 used) bytes per 3 screen lines", "32 * 3 lines = 96 lines"). The ROM's text is drawn in these blocks from its own character table |
| Keypads | Two pads, 40 keys each (an 8 x 5 matrix, CD4532B encoder) : A-Z, 0-9, ON, OFF, CLEAR, ENTER. No arrows. `INP 1` reads the code, bit 7 set for the second pad ; EF3 says a key is ready. The ROM reads `INP 1`, waits on `BN3`, reads `INP 1` again ($812A) ; its code table is at $81D4 |
| Cassette | FSK, 1967Hz and 3934Hz, a start bit (1), 8 data bits, the stop bit ignored (Emma 02). Byte-wide to the CPU : EF2 says a byte is ready, `INP 2` reads it ($80D0). `SEQ` starts the motor ($804E), `REQ` stops it ($80C6) |
| Tape format | From the ROM's loader : up to 255 bytes of anything, then $A5 $A5 (else "CHECK THE TAPE", and a key restarts), "STAND BY", a byte not used, then for each program : start address, end address (high byte first), a flag (not zero : another program follows), then the bytes from start to end. When the last is in, the motor stops and the ROM jumps to $0500 (an `LBR` it builds at $07FD). The ROM commented : `documents/rom.asm` |
| Sound | Not in the ROM. Emma 02 : a bit on `OUT 4` bit 0. The logic board has "audio decoding" ; programs' own sound, if any, to be found from the tapes |
| EF lines at reset | EF1 1, EF2 1, EF3 0, EF4 1 (Emma 02) |

The goals, as for the DAI :

- One library of parts. Only the hardware layer differs between the board and the PC.
- Boots the ROM, on the board's HDMI, with a USB keyboard.
- Loads the tapes from the SD card (or the PC's storage), quickly, including the voice.
- The debugger, the tape menu, flat out, `control.py`, `-headless`.
- Its documents, in the same places and the same style.

## 2. What is taken from where

| From | Cybervision | |
| --- | --- | --- |
| DAI `source/environment/` | Copied | Makefiles, PlatformIO project, sdkconfig, `commit.cmake`, `download.cmake`. Names changed (`daipc` → `cvpc`). |
| DAI `components/common display usb keyboard hid sound storage` | Copied | The ESP32-P4 hardware layer and the PC versions. Unchanged but for names. |
| DAI `source/runtime/` | Copied | SDL3 runtime. |
| DAI `components/control` | Adapted | The protocol kept. Registers, memory, screen for the 1802 and the Cybervision. |
| DAI `cpu8080/debugger` | Adapted | Its screen, keys, fonts and platform layer (already on the ESP32-P4 and SDL3). |
| COMX `library/cpu1802` | Adapted | `cpu_execute.h` (the core, included after its memory and I/O macros), `cpu1802_module.h`, the disassembler, the debugger's 1802 register screen. Moved from the RP2350 framework's layout into the DAI's component layout. |
| DAI `dai_tapemenu.c`, `dai_config.c`, `dai_type.c`, `dai_screen.c` | Adapted | The tape menu (F12), the popup (F8), `cv.cfg`, typing, the screen as text. |
| DAI `scripts/control.py`, `bin2c.py`, `testgames.sh` | Copied, adapted | |
| DAI `maketape.py`, `daitape.py` | Replaced | `cvtape.py` : `.wav` to a byte tape and back (section 3.5). |
| DAI `cpu8080`, `daivideo`, `ticc`, `daisound`, `dai` | Replaced | By `cpu1802`, `cvvideo`, `cv` (below). |

## 3. The parts

```
source/components/
    common display usb keyboard hid sound storage     (from the DAI)
    control         control.py's server                 (adapted)
    cpu1802         The 1802, its disassembler, debugger/   (from the COMX)
    cvvideo         The SN76430N : $0800-$0FFF as 64 x 32 cells of 2 x 3 dots
    cv              The machine :
                      cv_machine.c    memory map, reset, the frame loop, EF lines, Q
                      cv_io.c         INP / OUT to the parts
                      cv_keypad.c     PC keys to the two keypads
                      cv_tape.c       the deck : motor, position, bytes on EF2 / INP 2, the voice
                      cv_tapeimage.c  the byte tape (.cvt), and .wav read directly
                      cv_sound.c      the beeper, mixed with the tape's voice
                      cv_screen.c     the screen as text (for control.py)
                      cv_type.c       pressing keys (control.py, -type)
                      cv_tapemenu.c   the F12 menu, the F8 tape popup
                      cv_config.c     cv.cfg
source/apps/cybervision/   The emulator ; the ROM by bin2c.py from roms/
source/scripts/     control.py, bin2c.py, cvtape.py, cvdis.py (the ROM's disassembly)
roms/               cybervision2001.bin (committed)
tapes/              the tapes as .cvt (committed) ; wav/ the .wav originals (local only)
documents/          plan.md, status.md, cybersettes.pdf, hardware.md, tapeformat.md, rom.md (the ROM explained),
                    gettingstarted.md, limits.md, library/*.md, scripts/*.md
```

### 3.1 The CPU (cpu1802)

The COMX's 1802, which already runs the COMX's BASIC and games :

- `cpu_execute.h` included by `cv_machine.c` after `CPU_READ`, `CPU_WRITE`, `CPU_FETCH`, `CPU_INPUT`, `CPU_OUTPUT`, `CPU_SETQ`, `CPU_TRAP`, `CPU_POINTER`.
- Timing in machine cycles (2 an instruction, 3 for the long branches and skips). `IDL` waits for an interrupt or DMA ; the Cybervision may have neither (section 3.7), so an `IDL` with nothing to wake it is a stop, shown by the debugger.
- **Testing** : it has run the COMX's ROM and games, which is a good test but not a complete one. Added here : a table of every opcode's result against the data sheet (`documents/1802.pdf` in the COMX), in `source/components/cpu1802/test`, run by `make`. Read again for the flags of `ADC` / `SDB` / `SMB` and `SHRC` / `SHLC`, which the Cybervision's games may use more than BASIC does.
- The DMA and interrupt inputs are kept (the COMX's display used them) though this machine may not need them.

### 3.2 The memory map and reset (cv_machine.c)

| Address | |
| --- | --- |
| $0000-$07FF | RAM, 2K, programs and data |
| $0800-$0FFF | RAM, 2K, the screen (section 3.3) |
| $1000-$7FFF | To find : mirrors of the RAM, or nothing ($FF) |
| $8000-$83FF | ROM, 1K |
| $8400-$FFFF | To find : mirrors of the ROM, or nothing |

- **Reset** : the 1802 starts with R0 = 0, and the ROM's first instructions (`LDI $80 ; PHI R0`) put the PC in the ROM, so at reset the ROM must be seen at $0000 until then. Emma 02 starts at $8000 (its `bootstrap`). Here : the ROM mirrored at $0000 until the first fetch from $8000 or above, as the DAI's reset trick, unless the circuit says otherwise (section 3.7). Settled by step 3 either way.
- Mirrors : decoded as the hardware does once that is known ; until then, as Emma 02 (unmapped reads $FF).

### 3.3 The display (cvvideo)

- 64 x 32 cells from $0800-$0FFF : x is address bits 0-5, y bits 6-10. Each cell 2 x 3 dots ; 128 x 96 dots. Colour from bits 7-6, one of four, the dots from bits 5-0 ; the rest black.
- **Output** : 128 x 96 times 8 is exactly the board's 1024 x 768. No border needed ; a thin one if the picture should look like a television's.
- The colours : white, yellow, green, red as Emma 02 (it uses pink $FFC0CB for red), until the catalogue's pictures and the SN76430N's inputs say otherwise. The RGB values chosen here, listed in `documents/library/cvvideo.md`.
- Drawn as the DAI's is : only the cells written since the last frame, from a dirty map set by `CPU_WRITE` to $0800-$0FFF. 2,048 cells of 8 x 24 pixels, so a full redraw is cheap anyway.
- **The frame** : 60Hz (NTSC : the SN76430N's crystal is 3.58MHz). Emma 02 updates once a field. Whether the CPU can tell when it is drawn (an EF line ?) is to be found from the programs (section 3.7).
- The SN76430N is only the sync, colour and mixing : the dots come from logic reading the video RAM, blocks only (the ROM draws its text in blocks).

### 3.4 The keypads (cv_keypad.c)

- 40 keys a pad, codes $00-$47 (row x 8 + column, so not all used), bit 7 for the second pad. The codes from the ROM's table at $81D4 : 0-9 are $17 $0E $16 $26 $0D $15 $25 $0C $14 $24, A-J $08 $10 $20 $40 $00 $09 $11 $21 $41 $01, K-T $0A $12 $22 $42 $02 $0B $13 $23 $43 $03, U-Z $44 $04 $45 $05 $46 $06, ON $0F, ENTER $07, OFF $27, CLEAR $47.
- **Mapping** : letters and digits as themselves ; Return ENTER, Space ON, Backspace OFF, Esc CLEAR. The pads have no arrows : games use letters for directions (Emma 02 maps the arrows to E, J, A, F for most, to other letters for Escape), so the arrows are per game. The second keypad : with Caps Lock, as Emma 02, and **gamepads** (the DAI's hid) as the two players' directions and fire.
- **Per-game overrides** : Escape maps 0-9 to other keys. The tape's header (section 3.5) carries a `keys` line, so each game can have its own mapping without code.
- EF3 is set while a key is waiting, `INP 1` reads it and clears EF3. Is a held key repeated, and is a key release seen ? To be found from the ROM ($812A-$812D reads `INP 1` twice).
- F8, F10, F11, F12 are free (the Cybervision has no function keys) : F8 tape popup, F10 debugger, F11 warp, F12 menu, as the DAI.

### 3.5 The tape (cv_tape.c, cv_tapeimage.c)

The Cybervision's tape interface delivers **whole bytes** to the CPU : the hardware (or a UART-like part) decodes the FSK, raises EF2, and `INP 2` gives the byte. So the emulator does not need to decode sound while running, nor to trap the ROM : it needs a list of bytes and when each arrives.

**The byte tape (`.cvt`)** : made from a `.wav` once, by `cvtape.py`, and committed :

```
"CVT" $1A              4 bytes   the mark
length                 2 bytes   low byte first : the length of the text
text                             UTF-8 lines "key: value" : title, year, note, boot, keys, ...
blocks                           each : a time (ms from the start, 4 bytes), a length, its bytes
```

- Blocks record where the gaps are (leaders, the silences between parts), so a program that loads several parts, or stops the tape, finds them where they were. The deck's position moves only while the motor runs (Q, or the bit the ROM uses : section 3.7).
- **The voice stays in the `.wav`** (decided 17th December 2026, for now) : the `.cvt` holds the data only, and its header names the recording (`voice: Escape.wav`). In real time, the deck plays that file's left channel, from the same position as the bytes. Putting the voice into the `.cvt` itself (8-bit, or 4-bit ADPCM) can come later.
- **Fast mode (the default)** : the next byte is offered as soon as the CPU has read the last, in the gaps too, and the voice is skipped. **Real time** : bytes at the tape's speed (11 bits at 1967 baud for a 0 is about 5.6ms a byte), the voice played on the left of the sound : the tutorial tapes (Introductory Series) need this to be followed.
- The bytes on a tape are exactly what the ROM's loader reads (section 1, tape format), so `cvtape.py list` shows each program's addresses and checks that the tape ends where its last program does.
- `.wav` can also be put in the deck as it is (decoded when loaded : on the PC at once, on the board in the background), so a tape need not be converted first. On the board the `.cvt` is the usual form : Escape's `.wav` is 36MB, its bytes a few K.
- Writing : `OUT` to the tape (Emma 02 : `OUT 4` with Q, EF1) records blocks into a `.cvt` (`saves.cvt`, as the DAI's). Later, after loading works, if any program saves.
- `cvtape.py` : `.wav` (mono or stereo, any rate) to `.cvt`, `.cvt` to `.wav` (for a real machine), list, set header keys. Its decoder written here : counting zero crossings to tell 1967 from 3934Hz, start bit, 8 bits LSB first (to check), the stop bit ignored.

The tapes (committed as `.cvt`, section 4) :

| Tape | From | |
| --- | --- | --- |
| Dollarwatch | `wave/Dollarwatch.wav` (1.2MB) | not in the 1978 catalogue |
| Escape | `wave/Escape.wav` (36MB) | catalogue no. 107 ; its own key mapping |
| Sub-Chase | `wave/Sub-Chase.wav` (41MB) | one of the eight on the Introductory Cybersette |
| Introductory Series 1, side A | Emma 02's configuration names it, its repository has no file | to find |

(Emma 02's other `.wav` files, Add Drill, Animate Demo, Bowling, Clue, Deduce-LEDs, Demo, Fred Demo and Prog. Apt. Test, are for RCA's FRED, not the Cybervision.)

The catalogue lists 40 Cybersettes in four series, Game (101-110), Education (201-216), Home (301-305) and Story (401-409), and the Introductory Cybersette in the box (TV Adjustments, Bed-time Story, Trivia, Sub-Chase, Biocycles, Designer, Math Fun, Bulldozer) : `documents/cybersettes.pdf`. Of those 40, only Escape is known to survive as a recording. Others found later are added through `cvtape.py`, with the catalogue number in the header (`number: 107`).

### 3.6 Sound (cv_sound.c)

- The beeper : a bit, (Emma 02 : `OUT 4` bit 0 ; perhaps Q too) turned into a square wave in blocks into the sound part, as the QL's beeper. Timed by machine cycles, so its pitch is right at any speed setting.
- The tape's voice, in real-time mode, mixed in : left channel as the tape, or both (the Cybervision had one speaker : the television's).

### 3.7 To find out (before the step that needs it)

The ROM itself is now understood (the Information Center's commented disassembly, which `documents/rom.md` will explain in our own words) : it uses only Q, EF2 / `INP 2` and EF3 / `INP 1`. (An earlier quick disassembly here showed `OUT 2`, `INP 5` and others : those were bytes in its data tables.) What is left is what the **programs** use, and the hardware :

1. What the programs on the tapes use : other ports (the four CDP1852s are U2-U5, their port numbers unknown), EF1 / EF4, Q, `OUT 4` for sound, `IDL`, interrupts. Found by running them with the debugger logging every `INP`, `OUT` and EF test (step 7). Emma 02's `cv_tape_ff` ($0668) and `cv_tape_rec` ($0089) are addresses in RAM : so Escape or Sub-Chase run the tape themselves. So far (step 7) : `OUT 4`, EF2 / `INP 2` and EF3 in the programs' own code, and the ROM's loader called from $804F ; no other port, no EF1 or EF4 (`hardware.md`, Cassette). The sound (step 8) and the tape's writing are still to see.
2. Reset : how the ROM is seen at 0. The logic board photographs (the Information Center) may show it ; else the DAI's way.
3. Mirrors of RAM and ROM.
4. The display : the colours (to compare with the video of a real machine running Escape, `documents/hardware.md`, VID ; Emma 02 : white, yellow, green, red ; the SN76430N's own inputs give yellow and light blue, with the background set by a voltage), the frame (NTSC, from the 3.58MHz crystal : 60Hz), and whether the CPU can tell when it is drawn.
5. The CPU's clock : 2.52MHz is the ROM's comments' assumption, 2.51748MHz Emma 02's. Its relation to the 3.58MHz crystal, from the photographs.
6. The tape bit order and timing : found (step 6, `tapeformat.md`) : 1967 baud, a 1 the low tone, a start bit 1, highest bit first, a stop bit 0.
7. Whether the keypad reports releases or repeats : neither, in Emma 02 (a latch, cleared by `INP 1`) ; done so here (step 4).

### 3.8 The rest

- **The tape menu** (F12) : the deck (a `.cvt` or `.wav` from the storage), its position, rewind, fast / real time, the speed, reset, reset and run (`boot`). The Cybervision stopped while it is open.
- **The tape popup** (F8) : choose the tape, without the whole menu.
- **The debugger** (F10, always) : the COMX's 1802 screen (R0-RF, D, DF, P, X, T, IE, Q, EF1-4), disassembly, memory, step, step over, breakpoint, reset, Tab for the Cybervision's screen.
- **Speed** : 2.51748MHz (the default), x2, x8, unlimited ; `-speed`, the menu, `cv.cfg`. F11 held is warp. Flat out while a fast tape loads.
- **control.py** : type (keys), screen (the 64 x 32 cells as text : one character per block pattern and a colour map), peek, poke, regs, reset, ready (the ROM waiting on `BN3`), shot, key, sound.
- `-headless`, `-debug`, `-load tape`, `-run tape` (load, then the header's `boot` keys).

### 3.9 The 3001 and 4001 (not wanted)

Too little is known about them, and writing to tapes isn't wanted either (the owner, 25th December 2026).

The 3001 is a 2001 with more RAM. The 4001, a prototype, adds a 15K ROM with BASIC, 6K of RAM, a 1K text display shown instead of the graphics, a full keyboard, tape writing and a tone output : `documents/4001.md`. Its ROM isn't known to survive, so it would be built to the specification there, with a ROM written for it, as a machine choice (`-machine`).

## 4. The ROM and the tapes

- **The ROM** : `roms/cybervision2001.bin`, 1024 bytes, SHA-1 `ea81c028e1d88571b9d0dcc47d52ab9d0ac390b6` (Emma 02's `cybervision2001.bin` and the Information Center's `Cybervision2001_2708.bin` are the same ; the copy committed is the Information Center's, dumped clean by Josh Denty, 25th March 2023). `bin2c.py` makes it a C array, so building needs nothing else.
- **The tapes** : `tapes/*.cvt`, made by `cvtape.py` (step 6) from Emma 02's `.wav` files (`github.com/etxmato/emma_02_installation`, `wave/`), data only. The `.wav` files (78MB for the three) stay in `tapes/wav/`, not committed, as the DAI's `wav.zip` : the `.cvt` is enough to load and run a program ; the voice needs its `.wav` beside it (on the SD card, or the PC's storage).
- The ROM's terms, and where it came from, in `documents/rom.md`, as far as they can be found out.

## 5. The order of work

Each step ends with something that can be seen and checked, and goes in as its own pull request. When a step is finished, its name is changed from bold to bold italic (`**The skeleton**` becomes `***The skeleton***`), and the date and the pull request go in `documents/status.md`.

1. ***The skeleton*** : the environment, hardware layer, runtime and `control` copied from the DAI, renamed, building for the board and the PC ; an empty `cybervision` app showing a test pattern of the 64 x 32 cells in the four colours, on both. The ROM built in.
2. ***The CPU*** : the COMX's 1802 moved in as `cpu1802`, its debugger on the DAI's platform layer ; the opcode tests ; the speed on the board.
3. ***The machine*** : the memory map, reset, the display, the frame. The ROM runs : "CYBERVISION" on the screen, the motor on, waiting for a tape. The ROM explained : `documents/rom.asm` (done with step 2).
4. ***The keypads*** : the PC keys, Caps Lock, gamepads. What the ROM does with keys, without a tape, is seen working.
5. ***The debugger*** on F10, `-headless`, `-debug`, `control.py` (type, screen, ready, regs, peek, poke, reset, shot).
6. ***cvtape.py*** : `.wav` to `.cvt`, the three tapes decoded, their bytes checked (the ROM's own checksum, if it has one), `documents/tapeformat.md`.
7. ***The tape*** : the deck, EF2 / `INP 2`, the motor, fast mode. Dollarwatch, Escape and Sub-Chase load and run. Every `INP`, `OUT` and EF test the programs make logged, to answer section 3.7 (1).
8. ***Sound and the voice*** : the beeper ; real-time mode, with the voice played from the tape's `.wav` ; `.wav` straight in the deck.
9. ***The tape menu*** (F12), the popup (F8), `cv.cfg`, `-load`, `-run`, `-speed`, F11.
10. ***Timing*** : cycles per frame, the tape's real speed, Escape's speed and sound checked against the video of a real machine (`hardware.md`, VID), and Emma 02's behaviour.
11. ***The documents*** : README, gettingstarted, limits, hardware.md, library/*.md, scripts/*.md.

## 6. Testing

As the DAI's :

```
(timeout 60 build/cybervision -headless -control > log 2>&1 &)
C="python3 source/scripts/control.py -r"
$C ready -w ; $C screen ; $C shot
pkill -x cybervision
```

- The 1802 against its opcode tests after any change to it.
- The ROM boots headless before each pull request.
- `cvtape.py` : each tape decoded, and the same bytes made back into `.wav` and decoded again.
- Each tape loaded and run headless (`testgames.sh`), its screen checked after a fixed number of frames.
- Anything touching start up or memory : built for the board, and checked there by the user (the DAI's rule : nothing on the board unless asked).

## 7. Decisions

Made (by the request, 17th December 2026) :

1. **Two builds from one source** : the Olimex ESP32-P4-PC and the PC (SDL3), as the DAI.
2. **Built like the DAI emulator**, with the COMX-35's 1802.
3. **No code from outside `/aux/claude`.** Emma 02 read for behaviour only.

Made (17th December 2026, asked for) :

4. **The ROM and the tapes are committed** (section 4) : the ROM as it is, the tapes as `.cvt`. `documents/cybersettes.pdf` too. The `.wav` originals stay local.
5. **The byte tape `.cvt`**, data only, **the voice kept in the `.wav`** for now, **fast mode the default** (section 3.5).
6. **Reset** by mirroring the ROM at 0 until the first fetch from $8000 (section 3.2), until the circuit says otherwise.
7. **60Hz** frame : NTSC (section 3.3).
8. **The repository** : `codeberg.org/paulscottrobson/cybervision`.

## 8. The reference design

- [x] It follows `/aux/systems/common/reference.md`, on the PC, with the same screens and sound as before (25th December 2026).
- [x] It is built for the board.
- [ ] It runs on the board at full speed.
- [ ] It is on GitHub, private. (Its history is clean and audited. GitHub wouldn't make another repository on 25th December 2026 : "too many, too quickly".)
- [ ] It is released, once it has been tried on the board.
