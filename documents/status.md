# Status : where the work is, for resuming

Written 17th December 2026. The plan is `documents/plan.md` ; its order of work is section 5.

## Done

| Step | | When |
| --- | --- | --- |
| - | The plan and this file, the ROM in `roms/`, `cybersettes.pdf` | 17th December 2026, PR #1 |
| - | `documents/cybersettes.pdf` : the 40 Cybersettes from the 1978 Montgomery Ward catalogue, the Introductory Cybersette's eight programs, five screens and both catalogue pages | 17th December 2026 |
| 1 | The skeleton, the board build's fix, `documents/4001.md` ; checked on the board | 17th December 2026, PRs #2, #3 |
| 2 | The 1802, its tests and debugger ; the ROM disassembled (`rom.asm`) ; the 4001 specification. On the board : the title screen, the 1802 flat out at 28 times the real speed | 17th December 2026, PR #4 |
| 3 | The machine : `cvvideo`, `cv` (memory, reset, frame, I/O) ; the 4001 specification amended | 17th December 2026, PR #5 |
| - | The 4001 : a cartridge, 32 x 16 text, the character ROM (`font4001.bin`, `font4001.png`) | 17th December 2026, PR #6 |
| 4 | The keypads | 17th December 2026, PR #7 |
| 5 | control.py : type, screen, status, ready, regs, setreg, peek, poke, reset | 17th December 2026, PR #8 |
| - | The 4001 : 8 x 6 characters, the 5 x 5 font back | 17th December 2026, PR #9 |
| 6 | cvtape.py, the three tapes as `.cvt`, `tapeformat.md` | 17th December 2026, PR #10 |
| 7 | The tape deck : the three tapes load and run | 17th December 2026, PR #11 |
| 8 | Sound : the speaker, the voice, .wav in the deck | 17th December 2026, PR #12 |
| - | The 4001 : the keyboard found to match GRI's Model 756 (its PDFs added, then taken out again) | 17th December 2026, PRs #13, #14 |
| 9 | The tape menu (F12), the popup (F8), `cv.cfg`, `-load`, `-run`, `-speed`, F11 | 17th December 2026, branch `tapemenu` |
| 10 | The timing checked against a real machine, and put right | 17th December 2026, branch `timing` |
| 11 | The documents | 17th December 2026, branch `documents` |
| - | The 4001 : Paul's rewrite of the specification ; one 2K display memory for graphics and text, an encoded keyboard | 17th December 2026, branch `spec4001` |

The repository is `codeberg.org/paulscottrobson/cybervision` ; `/aux/claude/cybervision` is its checkout.

## Where it stopped (17th December 2026)

Steps 1 and 2 are merged (PRs #2-#4), step 1 checked on the board. Step 3 merged (PR #5). Step 4 merged (PR #7). Step 5 merged (PR #8). Step 7 merged (PR #11). Step 8 merged (PR #12). The 4001's specification, rewritten, is on branch `spec4001`, not merged. Step 9 is on branch `tapemenu`, step 10 on `timing`, step 11 on `documents`. That is the plan's last step. To do : the board, where only steps 1 and 2 are recorded as checked ; then what is in the plan as later (tape writing, the 3001 and 4001).

## Step 11 (done, branch `documents`)

- README, `gettingstarted.md`, `limits.md`, `library/` (cpu1802, cv, cvvideo, control), `scripts/` (README, control, cvtape). The plan's 3.9 agrees with `4001.md`.

## Step 10 (done, branch `timing`)

- Escape in the video of a real machine, its pitches, delays and tape, against the emulator : the same to 0.3% (`hardware.md`, Timing). The clock stays 2.51748MHz.
- Mended : the tape's times were 0.2% out against the voice's, so in real time the voice ran late, by 0.4s at Escape's end and 0.5s at Sub-Chase's ; a byte is 5.05ms, the recordings' average (was 5.08) ; the part of a cycle a frame, and its last instruction's overrun, are carried to the next.
- Found : the display gives way to the CPU (specks in the picture). The colours : Emma 02's kept, the real green is yellower.

## Step 9 (done, branch `tapemenu`)

- `cv_tapemenu.c`, from the DAI's : F12 the menu (the tape, winding it, fast or real time, the speed, reset, reset and run), F8 the list of tapes alone. `cv_config.c` : its choices kept in `cv.cfg`. While one is open ESC only closes it, not the PC's window.
- `-speed 1|2|8|unlimited`, `-deck fast|real`, `-load`, `-run`. F11 held is warp ; flat out while a fast tape loads, and until the boot keys are typed.
- `boot` and `keys` in a tape's header (`tapeformat.md`). A boot key waits until the program tests EF3.
- The arrows' left and right were the wrong way round : in Sub-Chase F is left and A right (E up, J down), found by trying them.
- `source/tests/testtapes.py` : the three tapes run headless to a screen they should get to : all pass. Both builds compile ; not run on the board.

## The 4001's specification (branch `spec4001`)

- One 2K display memory at $0800-$0FFF for both displays : the `OUT 1` / `OUT 2` flip-flop changes how it is shown, not what the CPU sees. No separate alpha memory at $7800 any more ; RAM may go to $7FFF.
- The keyboard is an encoded ASCII one (likely GRI's Model 756), beside the pads, not a remapping of them. `INP 3` and EF4 for it are a guess.
- The text is 7-bit ASCII, bit 7 inverting, no colour ; `font4001.bin` is 1K, with lower case (ours : the 2513's data sheet has none). The keyboard's bit 6 is from B6A (both cases), its codes from GRI's table.
- The K / D / G marks and the notes are gone from `documents/4001.md`.

## Step 8 (done, PR #12)

- `cv_sound.c` : `OUT 4` bit 0 is the speaker. Each change is kept with its machine cycle (the core's own count, through the `OUT` hook), and each frame's samples are made from them (the part of each sample the bit was 1), high-pass filtered, into a ring the sound task plays from ; at most 50ms waits. Escape : its title's 648Hz tone, its game's 240, 900 and 1,656Hz bounces.
- The voice : in real time, the left channel of the tape's recording (`voice:` in its header), from where the deck is. Escape's instructions played in real time : the voice in step with the original (checked by correlation, 6 seconds against 6).
- `cv_wav.c` : .wav reading and writing. `cv_tapewav.c` : a .wav straight in the deck, decoded a piece a frame ; the three recordings give the same bytes as cvtape.py.
- `control.py sound [file] [seconds]` : records what is played into a .wav.
- Both builds compile.

## Step 7 (done, PR #11)

- `cv_tape.c` : the deck. A `.cvt` in it ; EF2 and `INP 2` ; it moves only with the motor (Q) ; fast mode (the default : the next byte as soon as the last is read) and real time (5.08ms a byte, a byte not read in time lost) ; reset rewinds it. When the motor stops the tape coasts on 100ms, and the bytes it passes are lost.
- The frame runs in slices of 64 machine cycles, the deck moving between them. The core's new `CPU_EFTEST(n)` hook logs EF tests ; `INP` and `OUT` to unknown ports were logged already.
- `control.py tape <file.cvt> | eject | rewind | fast | real`, and `tape` alone for where the deck is ; the debugger's info line shows the tape's position.
- Dollarwatch, Escape and Sub-Chase load and run on the PC : Escape to its game (two loads more, its menus) ; Sub-Chase to its game, skipping the briefing. Sub-Chase needed two things : the coasting (its program stops the motor inside a cue block) and its last two loads mended from their first copies (`cvtape.py mend`).
- Seen : `OUT 4` ($FF), EF2 / `INP 2` and EF3 in the programs' own code. The board build compiles.
- To load a tape : `tape <file>` then `reset` (a tape changed in the middle of a load is read on as data, as on the real machine).

## Step 6 (done, PR #10)

- `source/scripts/cvtape.py` : decode (`.wav` to `.cvt`), list (with the ROM's loader run over it), wav (back to a recording), set (the header). `documents/tapeformat.md` : the sound, the bytes, what the three recordings hold, the `.cvt`.
- The format, found : a bit every 508us, a 0 two cycles of 3934Hz, a 1 one of 1967Hz ; a byte a start bit 1, 8 bits highest first, a stop bit 0.
- `tapes/` : dollarwatch.cvt, escape.cvt, sub-chase.cvt. Each one's first program is $0000-$07FF, run at $0500 ; Escape and Sub-Chase load more themselves. Sub-Chase is a whole side ; its last two loads repeat earlier ones with dropouts.
- Checked : the three decoded, made back into `.wav` and decoded again, the same bytes.

## Step 5 (done, PR #8)

- `control.c` : STATUS (paused, typing, ready, and what the ROM waits for : a key at its BN3, a tape at its BN2), TYPE, SCREEN (the video RAM), REGS, SETREG, PEEK, POKE, RESET. `cv_type.c` : typing on the keypads, each key held 3 frames and the next only once the last is read.
- `control.py` : type (with \\n ENT, \\b OFF, \\e CLR, {2} the second pad), screen (the cells as Unicode's 2 x 3 sextant blocks, -c in colour), status, ready [-w], regs, setreg, peek, poke, reset. The debugger on F10 and `-debug` came with step 2.
- Checked on the PC : with the CPU sent to the ROM's BadTape ($806D, by setreg), the screen showed "CHECK THE TAPE.", STATUS said it waited for a key, `type a` took it back to the title waiting for a tape : the ROM's own key path, so step 4's too.

## Step 4 (done, PR #7)

- `cv_keypad.c` : the PC's keys and gamepads to the two pads. A key going down latches its code and sets EF3 ; `INP 1` reads it and clears EF3 (Emma 02's behaviour). A-Z, 0-9 themselves, Return ENT, Space ON, Backspace OFF, Esc CLR, the arrows E J F A (put right in step 9), Caps Lock the second pad ; gamepad 0 the first pad, 1 the second (the D-pad the arrows, any button ENT). `CVKeypadPress` for control.py, `CVKeypadSetArrows` for per-game arrows.
- Checked on the PC : a key sets EF3 (the debugger shows it) ; the ROM's own key path with step 5.

## Step 3 (done, PR #5)

- `cvvideo` : the display, $0800-$0FFF as 64 x 32 cells of 2 x 3 blocks, the cells written drawn at the end of each frame. Emma 02's colours for now.
- `cv` : `cv_machine.c` (the memory map, the ROM at $0000 from reset until the first fetch from $8000 up, unmapped reads $FF, 60 frames of 5,244 machine cycles, Q as the motor) and `cv_io.c` (INP 1 / INP 2 and EF2 / EF3 for steps 4 and 7 ; any other port logged the first time it is used).
- The app is the DAI's main loop over `CVRunFrame`. The ROM shows CYBERVISION, starts the motor and waits for a tape, which is logged. PC checked ; board compiled.
- The reset question (plan 3.2) is settled the DAI's way, the ROM mirrored at $0000 ; the real circuit is still unknown.
- `documents/4001.md` : the specification amended (text or graphics by `OUT 2` / `OUT 1`, no overlay ; text bytes with the colour in bits 7-6 and 6-bit ASCII).

## Step 2 (done, PR #4)

- `source/components/cpu1802` : the COMX's 1802 (`cpu_execute.h`, the instructions unchanged), with the DAI's breakpoints and `CPUStopExecution`, `$68` a NOP. The disassembler (`src/cpu_disassemble.c`, the COMX's, given a reader ; SCRT's CALL / RETN only if set up), and the DAI's debugger on F10 with the 1802's registers (R0-RF, P highlighted, X marked ; D DF P X T IE Q EF INT IDLE ; M(R(X))). F8 steps over a SEP to another register.
- `test/` : `make` runs 336 checks of every opcode against the data sheet (all 256 run) : all pass.
- The app runs the ROM : 4K RAM, the ROM mirrored at $0000 until the first fetch from $8000, 60 frames of 5,244 machine cycles. It clears the screen and shows CYBERVISION in colour 3 (the screenshot matches), then waits for a tape. The 1802 flat out on the PC : 543 times the Cybervision's speed. Board : compiles ; not run there.
- `documents/rom.asm` : the ROM disassembled and commented, by `source/scripts/disrom.py` (the comments in `disrom_notes.py`, ours). It found that programs run at **$0500**, not $0005 as written before, and that a byte after the sync is read and not used : checked by running the loader on a made-up tape. hardware.md and the plan are corrected.

## Step 1 (done but for the board, branch `skeleton`, merged)

- Copied from the DAI's `main` : the environment, the hardware layer (common display usb keyboard hid sound storage), the SDL3 runtime, `bin2c.py`, the top `Makefile`. `control` and `control.py` from the DAI's step 1 (the generic commands : the link, the files, SHOT, KEY, PAUSE, RESUME ; HELLO answers CVCONTROL), as the DAI's `main` versions are full of the DAI's own. `daipc.h` is `cvpc.h`, `daipc_download` is `cvpc_download`, the window is "Cybervision Runtime System". The part lists name `cpu1802 control cvvideo cv`, which come in the next steps.
- `source/apps/cybervision` : a test pattern drawn as the machine's display will be (a 64 x 32 video RAM, 2 x 3 blocks of 8 x 8 pixels, bits 7-6 the colour) : the four colours, all 64 block patterns in each, "CV". The ROM is built in (`cybervision_rom.c`, by `bin2c.py`).
- Checked on the PC : builds with no warnings, headless, `control.py -r shot` and `ls`. The picture is right.
- **Not yet checked on the board** (nothing on the board unless asked).

## What was found

- **Emma 02's machine files** (`data/Xml/Cybervision/*.xml`, in the v2.00.23 Linux package of `github.com/etxmato/emma_02_installation`) : 1802 at 2.51748MHz, ROM $8000-$83FF, RAM $0000-$0FFF, start at $8000, EF1/2/4 high and EF3 low at reset, the keypad on `INP 1` / EF3 (bit 7 the second pad), the cassette on `INP 2` / EF2 (FSK 1967 / 3934Hz, start bit 1, 8 data bits, data right, voice left), sound a bit on `OUT 4`.
- **The display**, from Emma 02's `src/sn76430n.cpp` (read, not copied) : $0800-$0FFF, 64 x 32 cells of 2 x 3 dots, colour in bits 7-6, dots in bits 5-0. 128 x 96, which is 1024 x 768 at 8 times.
- **The CyberVision Information Center** (`https://cybervision.mattpilz.com/`) : the chip list (2K data RAM + 2K video RAM in 2101s, CDP1834 ROM, four CDP1852 ports, CD4532B keypad encoder, SN76430N sync / colour generator with a 3.58MHz crystal : NTSC), the keypads (two 40-key pads, 8 x 5, no arrows ; codes in the ROM at $81D4), high resolution logic board photographs (a zip), data sheets, and `downloads/CyberVision 2001 (ROM).zip` : 2708 / 2716 / 2732 images and a commented disassembly. Its 2708 image is the same as Emma 02's (SHA-1 `ea81c028e1d88571b9d0dcc47d52ab9d0ac390b6`). No schematic, tape timing, sound or software list.
- **The ROM**, from that disassembly : it uses only Q (the motor : `SEQ` $804E, `REQ` $80C6), EF2 / `INP 2` (a tape byte, $80D0) and EF3 / `INP 1` (a key, $812A). The loader : $A5 $A5 within 255 bytes (else "CHECK THE TAPE"), "STAND BY", a byte not used, then programs as start, end, more-flag, bytes ; it runs the program at $0500 (corrected : `rom.asm`). My own quick disassembly had shown `OUT 2`, `INP 5`, `OUT 7` and others : they were bytes in its data tables, and are gone from the plan.
- **The COSMAC ELF gallery** (`http://www.cosmacelf.com/gallery/cybervision/` : its https certificate has expired, http works) : photographs of the 2001 and 3001, a 4001 prototype and its block diagram, and the Wards 1978 catalogue pages 2 and 3 (485 x 640 only : no larger copies on the site). The Cybersette list was read from page 3.
- **The tapes** : `wave/` in `emma_02_installation` has `Dollarwatch.wav`, `Escape.wav`, `Sub-Chase.wav` for the Cybervision ; the rest there are FRED tapes. "Introductory Series 1 - Side A" is named by Emma 02 but not there. Of the catalogue's 40 titles only Escape (107) is known as a recording.
- Matt Powers' history of the Cybervision (Gamasutra, 2014, linked from the gallery) is gone : its address now goes to Game Developer's index.
- **The 1802 to use** : `/aux/claude/old/comx35/comx-35/source/library/cpu1802` ; the DAI (`/aux/claude/dai-computer`) gives the ESP32-P4 and SDL3 layers.

## To find out

The plan's section 3.7 : mostly what the programs on the tapes use, the reset mapping, the colours, the clock, the tape's bit order.

## Notes

- `tapes/wav/` : Dollarwatch (mono 16-bit 44.1kHz : data only, no voice), Escape and Sub-Chase (stereo : the voice left, data right), from `emma_02_installation/wave/`.
- Downloads, the throwaway disassembler and the script that made `cybersettes.pdf` (`makepdf.py`) were kept in the session scratchpad, not here.
- Emma 02's source is copyright Marcel van Tongeren with a non-commercial licence : another reason it is read, never copied. No terms are given for the Information Center's downloads.
