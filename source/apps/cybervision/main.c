// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   The Cybervision 2001.
//      Date :      17th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Runs the Cybervision in real time, a frame every 60th of a second (cv_machine.c).
//      F10 is the debugger. At the start the 1802 is timed flat out, and that is logged :
//      how much faster than the Cybervision it could go. The keypads are the PC's keys
//      (cv_keypad.c) ; a tape goes in the deck through control.py (`tape <file.cvt>`, then
//      `reset`) until the tape menu (step 9).
//

#include "cvpc.h"
#include "cpu_module.h"
#include "cv_module.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

extern const uint8_t cybervisionRom[];                                              // cybervision_rom.c : roms/cybervision2001.bin
extern const uint32_t cybervisionRom_size;

#define FRAME_US        (1000000 / CV_FRAME_RATE)                                   // 16,666us

/**
 * @brief      Time the CPU flat out, running the ROM from reset, and log it.
 */
static void _TimeCPU(void) {
    uint64_t start = COMClockMicroseconds();
    uint64_t cycles = 0;
    while (cycles < 2000000) cycles += CPUExecute(20000);
    uint64_t us = COMClockMicroseconds() - start;
    uint64_t khz = cycles * 8 * 1000 / (us ? us : 1);                              // As a clock (8 a machine cycle)
    LOG("The 1802 flat out : %u machine cycles in %ums, a %u.%02uMHz clock : %u times the Cybervision's",
        (unsigned)cycles,(unsigned)(us / 1000),(unsigned)(khz / 1000),(unsigned)(khz % 1000 / 10),
        (unsigned)(khz * 1000 / CV_CLOCK_HZ));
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
    if (!CVInitialise(cybervisionRom,cybervisionRom_size)) {
        LOG("The ROM is not 1024 bytes");
        while (COMAppRunning()) COMUpdate();
        return 1;
    }
    _TimeCPU();
    CVReset();
    #ifdef CPU_DEBUGGER
    DBGSetIdle(CTLUpdate);                                                          // control.py, while it is stopped
    #endif
    LOG("Cybervision running : 4K RAM, the ROM at $8000");
    uint64_t next = COMClockMicroseconds();
    bool waiting = false;
    while (COMAppRunning()) {
        CTLUpdate();                                                                // Commands from the PC
        uint64_t now = COMClockMicroseconds();
        if (now >= next && !CTLIsPaused()) {
            if (now - next > 10 * FRAME_US) next = now;                             // Too far behind : catch up.
            next += FRAME_US;
            CVRunFrame();
            if (CVIsWaitingForTape() != waiting) {                                  // Log the ROM reaching its tape wait.
                waiting = !waiting;
                if (waiting) LOG("The ROM is waiting for a tape (the motor on)");
            }
        }
        COMUpdate();
    }
    return 0;
}
