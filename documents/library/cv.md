# cv : the machine

`source/components/cv` : everything that is the Cybervision but the 1802 and the display. `cv_module.h` is its interface.

| File | |
| --- | --- |
| `cv_machine.c` | Memory, reset, Q, and `CVRunFrame()` |
| `cv_io.c` | `INP`, `OUT` and the EF lines ; logs any port that isn't known |
| `cv_keypad.c` | The PC's keys and gamepads to `INP 1` and EF3 |
| `cv_type.c` | Typing, and a tape's boot keys |
| `cv_tape.c` | The deck : a `.cvt`'s bytes to `INP 2` and EF2 |
| `cv_tapewav.c`, `cv_wav.c` | A `.wav` in the deck, decoded as it plays ; `.wav` files |
| `cv_sound.c` | The speaker and the voice |
| `cv_config.c` | `cv.cfg` |
| `cv_tapemenu.c` | The tape menu and the popup |

## A frame

`CVRunFrame()` is a 60th of a second, 5,244.75 machine cycles : what doesn't divide, and what the last instruction runs over, go to the next frame. First the typing and the keys are looked at. Then the 1802 runs in slices of 64 cycles, the tape moving on after each. Then the frame's sound is made, and the screen's changed cells are drawn.

The application (`main.c`) calls it 60 times a second, more than once each time at 2 or 8 times the speed, or without waiting when flat out : the speed setting, F11, a fast tape loading, or boot keys still to type (with a fast tape).

## The tape

The deck keeps its bytes with the machine cycle each one arrives at, counted from the tape's start, and moves only while Q is on. In real time a byte is offered when the position reaches it, and lost if the last wasn't read. Fast, the next is offered as soon as the last is read, and the position jumps to it, so changing to real time carries on from the same place. When Q goes off it coasts 100ms.

The times are worked out exactly (`_Cycles()`, `_Ms()`) : the voice is played from the position, and any rounding would put it out of step after a few minutes.

## Boot keys

`CVTypeBoot()` types a tape's `boot` line. Ordinary typing waits only until the last key was read. Boot keys also wait until the program tests EF3, because programs read `INP 1` once, to forget any earlier key, before they ask for one. If three minutes go by without it asking, the rest is dropped.

## Sound

Each change of the speaker bit is kept with its cycle. At the frame's end each sample is the part of its time the bit was 1, then a high pass filter takes the level off, and the voice is added in real time. A ring between this and the sound task holds 50ms at most.

## The menu

`CVTapeMenuUpdate()` is called each time round the main loop, and is true while a menu is open : the machine isn't run. On closing it waits for the keys to be let go, so the Cybervision doesn't see them. Its keys are in [gettingstarted.md](../gettingstarted.md).
