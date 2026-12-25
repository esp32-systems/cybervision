// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cvvideo.c
//      Purpose :   The Cybervision's display : $0800-$0FFF as 64 x 32 cells of 2 x 3 blocks.
//      Date :      17th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A cell's byte : bits 7-6 the colour, bits 5-0 its six blocks (5 4 the top right and
//      left, 3 2 the middle, 1 0 the bottom), on black. The cell at column x (address bits
//      0-5) and row y (bits 6-10). 128 x 96 blocks, each 7 x 7 pixels : 896 x 672, in
//      the middle of the 1280 x 720 display, with a black border, as on a television.
//
//      The SN76430N makes only the sync and colour ; the blocks come from logic reading the
//      video RAM. The picture is drawn at the end of each frame, only the cells written
//      since the last : the CPU can't tell when the beam passes (nothing in the ROM looks).
//
//      The colours are Emma 02's (white, yellow, green, and red as pink). A video of a real
//      machine (hardware.md, VID) has the same four, the green much yellower ; filmed from a
//      television, it isn't good enough to take values from.
//

#include <string.h>
#include "common_module.h"
#include "display_module.h"
#include "cvvideo_module.h"

#define BLOCK_SIZE      (7)                                                         // Pixels a block, across and down
#define CELL_WIDTH      (2 * BLOCK_SIZE)
#define CELL_HEIGHT     (3 * BLOCK_SIZE)
#define LEFT            ((DSP_WIDTH - CV_CELLS_ACROSS * CELL_WIDTH) / 2)            // Of the picture, on the display
#define TOP             ((DSP_HEIGHT - CV_CELLS_DOWN * CELL_HEIGHT) / 2)

static const uint32_t colours[4] = { 0xFFFFFF,0xFFFF00,0x00FF00,0xFFC0CB };        // White, yellow, green, red (pink)

static const uint8_t *video;                                                        // The video RAM
static bool dirty[CV_VIDEO_SIZE];                                                   // Written since drawn
static bool anyDirty;
static bool redrawAll;

/**
 * @brief      Start the display.
 *
 * @param[in]  videoRam  The 2K it reads ($0800-$0FFF)
 */
void CVVideoInitialise(const uint8_t *videoRam) {
    video = videoRam;
    redrawAll = true;
}

/**
 * @brief      A cell has been written.
 *
 * @param[in]  offset  Its offset in the video RAM, 0-2047
 */
void CVVideoWritten(int offset) {
    dirty[offset & (CV_VIDEO_SIZE - 1)] = true;
    anyDirty = true;
}

/**
 * @brief      Draw everything again at the end of the frame (after the debugger, say).
 */
void CVVideoRedraw(void) {
    redrawAll = true;
}

/**
 * @brief      One of the four colours.
 */
uint32_t CVVideoColour(int colour) {
    return colours[colour & 3];
}

/**
 * @brief      Draw one cell.
 */
static void _DrawCell(int x,int y,uint8_t value) {
    static const uint8_t bits[3][2] = { { 0x10,0x20 },{ 0x04,0x08 },{ 0x01,0x02 } }; // Left, right : top, middle, bottom
    int px = LEFT + x * CELL_WIDTH,py = TOP + y * CELL_HEIGHT;
    uint32_t ink = colours[value >> 6];
    for (int r = 0;r < 3;r++) {
        for (int c = 0;c < 2;c++) {
            DSPFillRect(px + c * BLOCK_SIZE,py + r * BLOCK_SIZE,BLOCK_SIZE,BLOCK_SIZE,
                                        (value & bits[r][c]) ? ink : 0x000000);
        }
    }
}

/**
 * @brief      The frame's end : draw the cells written since the last, and show the rows
 *             they are in.
 */
void CVVideoEndFrame(void) {
    if (!anyDirty && !redrawAll) return;
    int first = -1,last = -1;
    for (int i = 0;i < CV_VIDEO_SIZE;i++) {
        if (dirty[i] || redrawAll) {
            int y = i / CV_CELLS_ACROSS;
            dirty[i] = false;
            _DrawCell(i % CV_CELLS_ACROSS,y,video[i]);
            if (first < 0) first = y;
            last = y;
        }
    }
    redrawAll = anyDirty = false;
    DSPFlush(TOP + first * CELL_HEIGHT,(last - first + 1) * CELL_HEIGHT);
}
