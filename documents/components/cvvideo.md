# cvvideo : the display

`source/components/cvvideo` : $0800-$0FFF as 64 x 32 cells of 2 x 3 blocks, 128 x 96 blocks in all, each 7 x 7 pixels : 896 x 672, in the middle of the 1280 x 720 display.

A cell's byte :

| Bits | |
| --- | --- |
| 7-6 | The colour |
| 5, 4 | The top blocks : right, left |
| 3, 2 | The middle |
| 1, 0 | The bottom |

| Colour | | RGB |
| --- | --- | --- |
| 0 | White | $FFFFFF |
| 1 | Yellow | $FFFF00 |
| 2 | Green | $00FF00 |
| 3 | Red (pink) | $FFC0CB |

They are Emma 02's, in `colours[]` in `cvvideo.c`. `../development/hardware.md` has what a real one shows.

`CVVideoInitialise()` is given the 2K it reads. The machine calls `CVVideoWritten()` for each byte written there, and `CVVideoEndFrame()` draws the cells that were, at the end of the frame. `CVVideoRedraw()` makes it draw them all, after something else (the debugger, the menu) has used the screen.
