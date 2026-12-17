// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   The Cybervision 2001 : for now (step 2 of the plan) the 1802 running the
//                  ROM, with the debugger.
//      Date :      17th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A minimal machine, enough to run the ROM on the 1802 and see it : 4K of RAM at $0000
//      (video RAM $0800-$0FFF), the ROM at $8000, seen at $0000 too from reset until the
//      first fetch from $8000 or above (the plan, section 3.2). No keypads, tape or EF
//      lines yet (step 3 on) : the ROM clears the screen, shows CYBERVISION and waits for a
//      tape.
//
//      At the start the CPU is timed flat out (logged : how fast it could go), then it runs
//      in real time, 60 frames a second at 2.51748MHz. The screen is drawn from the video
//      RAM, a cell when it is written. F10 is the debugger.
//
//      The colours are Emma 02's, for now : they move to the video part (cvvideo) with the
//      machine.
//

#include "cvpc.h"
#include "cpu_module.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif
#include <string.h>

extern const uint8_t cybervisionRom[];                                              // cybervision_rom.c : roms/cybervision2001.bin
extern const uint32_t cybervisionRom_size;

#define CLOCK_HZ        (2517480)                                                   // The CPU's clock (Emma 02's figure)
#define FRAME_US        (16667)                                                     // 60 frames a second (NTSC)
#define FRAME_CYCLES    (CLOCK_HZ / 8 / 60)                                         // Machine cycles a frame : 5,244

#define CELLS_ACROSS    (64)
#define CELLS_DOWN      (32)
#define BLOCK_SIZE      (8)                                                         // Pixels a block, across and down

static const uint32_t cvColours[4] = { 0xFFFFFF,0xFFFF00,0x00FF00,0xFFC0CB };      // White, yellow, green, red (pink)

static uint8_t ram[0x1000];                                                         // $0000-$0FFF ; the screen $0800-$0FFF
static bool romAtZero;                                                              // From reset, until a fetch from $8000 up.
static bool dirty[CELLS_ACROSS * CELLS_DOWN];                                       // Cells written since they were drawn.
static bool redrawAll;

// *******************************************************************************************
//
//                                  Memory, and the 1802
//
// *******************************************************************************************

/**
 * @brief      Read memory as the CPU sees it.
 */
static inline uint8_t _Read(uint16_t a) {
    if (a >= 0x8000) return (a < 0x8400) ? cybervisionRom[a & 0x3FF] : 0xFF;
    if (romAtZero) return cybervisionRom[a & 0x3FF];
    return (a < 0x1000) ? ram[a] : 0xFF;
}

/**
 * @brief      Fetch an instruction's byte : the first from $8000 up ends the ROM at $0000.
 */
static inline uint8_t _Fetch(uint16_t a) {
    if (a >= 0x8000) romAtZero = false;
    return _Read(a);
}

/**
 * @brief      Write memory : RAM only, and the cell marked to be drawn.
 */
static inline void _Write(uint16_t a,uint8_t d) {
    if (a < 0x1000) {
        ram[a] = d;
        if (a >= 0x0800) dirty[a - 0x0800] = true;
    }
}

#define CPU_READ(a)             _Read(a)
#define CPU_WRITE(a,d)          _Write(a,d)
#define CPU_FETCH(a)            _Fetch(a)
#define CPU_PEEK(a)             _Read(a)
#define CPU_INPUT(p)            (0x00)                                              // Keypads, tape : step 3 on.
#define CPU_OUTPUT(p,d,a)       {}

#include "cpu_execute.h"

/**
 * @brief      Reset the machine : the CPU, and the ROM at $0000 again.
 */
static void _Reset(void) {
    romAtZero = true;
    CPUReset();
}

#ifdef CPU_DEBUGGER
/**
 * @brief      The debugger's line under the registers.
 */
static const char *_Info(void) {
    return romAtZero ? "ROM at 0" : "";
}
#endif

// *******************************************************************************************
//
//                                      The screen
//
// *******************************************************************************************

/**
 * @brief      Draw one cell : 2 x 3 blocks, bits 7-6 the colour.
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
 * @brief      Draw the cells written since the last frame (all of them after the debugger).
 */
static void _DrawScreen(void) {
    #ifdef CPU_DEBUGGER
    if (DBGIsShowing()) { redrawAll = true;return; }
    #endif
    int first = -1,last = -1;
    for (int y = 0;y < CELLS_DOWN;y++) {
        for (int x = 0;x < CELLS_ACROSS;x++) {
            int i = x + y * CELLS_ACROSS;
            if (dirty[i] || redrawAll) {
                dirty[i] = false;
                _DrawCell(x,y,ram[0x0800 + i]);
                if (first < 0) first = y;
                last = y;
            }
        }
    }
    redrawAll = false;
    if (first >= 0) DSPFlush(first * 3 * BLOCK_SIZE,(last - first + 1) * 3 * BLOCK_SIZE);
}

// *******************************************************************************************
//
//                                          Main
//
// *******************************************************************************************

/**
 * @brief      Time the CPU flat out, running the ROM from reset.
 */
static void _TimeCPU(void) {
    _Reset();
    uint64_t start = COMClockMicroseconds();
    uint64_t cycles = 0;
    while (cycles < 2000000) cycles += CPUExecute(20000);
    uint64_t us = COMClockMicroseconds() - start;
    uint64_t khz = cycles * 8 * 1000 / (us ? us : 1);                              // As a clock (8 a machine cycle)
    LOG("The 1802 flat out : %u machine cycles in %ums, a %u.%02uMHz clock : %u times the Cybervision's",
        (unsigned)cycles,(unsigned)(us / 1000),(unsigned)(khz / 1000),(unsigned)(khz % 1000 / 10),
        (unsigned)(khz * 1000 / CLOCK_HZ));
}

/**
 * @brief      Run the Cybervision.
 *
 * @return     Never returns on the board.
 */
int MAINPROGRAM(void) {
    DSPInitialise();
    HIDInitialise();
    SNDInitialise();
    STGInitialise();
    if (cybervisionRom_size != 1024) {
        LOG("The ROM is not 1024 bytes");
        while (COMAppRunning()) COMUpdate();
        return 1;
    }
    _TimeCPU();
    memset(ram,0,sizeof(ram));
    _Reset();
    redrawAll = true;
    #ifdef CPU_DEBUGGER
    DBGSetIdle(CTLUpdate);                                                          // control.py, while it is stopped
    DBGSetReset(_Reset);                                                            // F1
    DBGSetInfo(_Info);
    #endif
    LOG("Cybervision : the ROM running (step 2 : no keypads or tape yet)");
    uint64_t next = COMClockMicroseconds();
    while (COMAppRunning()) {
        CTLUpdate();                                                                // Commands from the PC
        uint64_t now = COMClockMicroseconds();
        if (now >= next && !CTLIsPaused()) {
            if (now - next > 10 * FRAME_US) next = now;                             // Too far behind : catch up.
            next += FRAME_US;
            CPUExecute(FRAME_CYCLES);
            _DrawScreen();
        }
        COMUpdate();
    }
    return 0;
}
