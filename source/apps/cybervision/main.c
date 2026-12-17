// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   The Cybervision 2001 : for now (step 1 of the plan) a test pattern.
//      Date :      17th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Draws a video RAM ($0800-$0FFF : 64 x 32 cells, documents/hardware.md, Display) the
//      way the machine will : each cell 2 x 3 blocks, bits 7-6 the colour, bits 5-0 the
//      blocks. Each block is 8 x 8 pixels, so a cell is 16 x 24 and the 128 x 96 picture
//      fills the 1024 x 768 display. It checks the hardware layer on the board and the PC ;
//      control.py works : shot, key, the files.
//
//      The pattern : a frame of full cells ; the four colours as bars ; every one of the 64
//      block patterns in each colour ; "CV" in blocks. The colours are Emma 02's, for now :
//      they move to the video part (cvvideo) with the machine.
//

#include "cvpc.h"
#include <string.h>

extern const uint8_t cybervisionRom[];                                              // cybervision_rom.c : roms/cybervision2001.bin
extern const uint32_t cybervisionRom_size;

#define CELLS_ACROSS    (64)
#define CELLS_DOWN      (32)
#define BLOCK_SIZE      (8)                                                         // Pixels a block, across and down

static const uint32_t cvColours[4] = { 0xFFFFFF,0xFFFF00,0x00FF00,0xFFC0CB };      // White, yellow, green, red (pink)

static uint8_t videoRAM[CELLS_ACROSS * CELLS_DOWN];                                 // $0800-$0FFF

/**
 * @brief      Draw one cell of the video RAM.
 *
 * @param      x,y     The cell, 0-63 across, 0-31 down
 * @param      value   Its byte
 */
static void _DrawCell(int x,int y,uint8_t value) {
    static const uint8_t bits[3][2] = { { 0x10,0x20 },{ 0x04,0x08 },{ 0x01,0x02 } }; // Left, right : top, middle, bottom
    int px = x * 2 * BLOCK_SIZE,py = y * 3 * BLOCK_SIZE;
    uint32_t ink = cvColours[value >> 6];
    for (int r = 0;r < 3;r++) {
        for (int c = 0;c < 2;c++) {
            DSPFillRect(px + c * BLOCK_SIZE,py + r * BLOCK_SIZE,BLOCK_SIZE,BLOCK_SIZE,
                                        (value & bits[r][c]) ? ink : 0x000000);
        }
    }
}

/**
 * @brief      Set a cell of the video RAM.
 */
static void _Poke(int x,int y,uint8_t value) {
    videoRAM[x + y * CELLS_ACROSS] = value;
}

/**
 * @brief      Fill the video RAM with the test pattern.
 */
static void _MakeTestPattern(void) {
    memset(videoRAM,0,sizeof(videoRAM));
    for (int x = 0;x < CELLS_ACROSS;x++) { _Poke(x,0,0x3F);_Poke(x,CELLS_DOWN-1,0x3F); }   // A white frame
    for (int y = 0;y < CELLS_DOWN;y++) { _Poke(0,y,0x3F);_Poke(CELLS_ACROSS-1,y,0x3F); }
    for (int c = 0;c < 4;c++) {                                                     // The colours as bars
        for (int x = 0;x < 14;x++) {
            _Poke(2 + c * 15 + x,2,(c << 6) | 0x3F);_Poke(2 + c * 15 + x,3,(c << 6) | 0x3F);
        }
    }
    for (int c = 0;c < 4;c++) {                                                     // The 64 patterns in each colour,
        for (int p = 0;p < 64;p++) {                                                // 32 a row, a gap between cells
            _Poke(2 + (p % 16) * 2,6 + c * 5 + (p / 16),(c << 6) | p);
        }
    }
    static const char *cv[5] = { "XXX X   X","X   X   X","X    X X ","X    X X ","XXX   X  " };
    for (int y = 0;y < 5;y++) {                                                     // "CV" in full cells
        for (int x = 0;x < 9;x++) {
            if (cv[y][x] == 'X') _Poke(44 + x,24 + y,0x80 | 0x3F);
        }
    }
}

/**
 * @brief      Draw the whole video RAM.
 */
static void _DrawScreen(void) {
    for (int y = 0;y < CELLS_DOWN;y++) {
        for (int x = 0;x < CELLS_ACROSS;x++) _DrawCell(x,y,videoRAM[x + y * CELLS_ACROSS]);
    }
    DSPFlush(0,DSP_HEIGHT);
}

/**
 * @brief      Show the test pattern, and answer control.py.
 *
 * @return     Never returns on the board.
 */
int MAINPROGRAM(void) {
    DSPInitialise();
    HIDInitialise();
    SNDInitialise();
    STGInitialise();
    _MakeTestPattern();
    _DrawScreen();
    LOG("Cybervision : the skeleton, a test pattern (%u bytes of ROM, first $%02X)",
                                        (unsigned)cybervisionRom_size,cybervisionRom[0]);
    while (COMAppRunning()) {
        CTLUpdate();                                                                // Commands from the PC
        COMUpdate();
    }
    return 0;
}
