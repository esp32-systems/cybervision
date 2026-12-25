# Limits of the emulation

There is no schematic of the Cybervision, and nobody here has one : the emulator follows its ROM, its tapes, Emma 02's behaviour, and a video of a real one. Three programs are known, and all three load and run. [hardware.md](hardware.md) has what each thing rests on.

## The machine

- **The 2001 only.** The 3001 (more RAM) and the 4001 (a prototype : [4001.md](4001.md)) aren't done.
- **Memory** where nothing is known to be ($1000-$7FFF, $8400-$FFFF) reads $FF. On a real one it may be mirrors of the RAM and ROM.
- **Reset** : the ROM is at $0000 until the first fetch from $8000 up. How the real one does it isn't known. Reset clears the memory, as if it had been switched off, and rewinds the tape, which a real deck wouldn't.
- **Ports** nothing is known about read $FF, and are logged the first time a program uses one. None of the three does.

## The 1802

- Every instruction, checked against the data sheet (336 checks), a whole instruction at a time. No DMA : nothing is known to use it.
- **The speed** is Emma 02's 2.51748MHz. Escape's sounds and delays are within 0.3% of a real machine's.

## The display

- Drawn once a frame, at its end. A program can't tell where the picture is, as far as is known.
- **No specks** : a real one shows white specks while the CPU writes to the screen.
- **The colours** are Emma 02's : white, yellow, green, pink. The real green is yellower.
- It fills the screen ; on a television it has a black border.

## The keypads

- A key is seen once, when it is pressed : no repeat, and letting go isn't seen. This is Emma 02's behaviour, and the programs are happy with it.

## The tape

- **Reading only.** Dollarwatch's recording isn't done : where a program writes to the tape isn't known for certain.
- **Fast** isn't how the machine was : it skips the voice, and the time it would take.
- When the motor stops the tape runs on for 100ms. That is a guess, but Sub-Chase needs something like it.
- A byte is 5.05ms, the average of two recordings ; each deck differs by a percent or two.
- **Sub-Chase** : two of its loads were damaged on the recording and are mended from copies elsewhere on the same tape. Its `.wav`, in the deck as it is, isn't mended, and its "no briefing" route waits for ever.

## Sound

- The speaker is one bit, `OUT 4` bit 0, with its level filtered out. Mixed with the voice, at levels chosen by ear.
- Faster than the real speed, whole frames of sound are left out : the pitch is right but it is chopped up.

## On the board

- Everything compiles for it, but only steps 1 and 2 of the plan (the test picture, the 1802 and the ROM's title) have been recorded as checked there : the tape, the sound, the keypads and the menu have been tested on the PC.
