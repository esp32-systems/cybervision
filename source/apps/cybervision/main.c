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
//      Runs the Cybervision in real time, a frame every 60th of a second (cv_machine.c). F12
//      is the tape menu, F8 the tape popup (cv_tapemenu.c), F10 the debugger, and F11, held,
//      runs it flat out (warp). The menu's choices are kept in cv.cfg ; these options, in
//      the runtime (as make run ARGS="..."), are used over it :
//
//          -speed 1|2|8|unlimited  The 1802 at its own speed, 2 or 8 times it, or flat out
//          -deck fast|real         The tape fast, or in real time (with its voice)
//          -load <tape>            A tape in the deck (.cvt or .wav), on the storage : the ROM
//                                  loads it, as it does whatever is in the deck
//          -run <tape>             The same, and the tape's boot keys are typed
//
//      It is run flat out while a fast tape loads, and (with a fast tape) until the boot keys
//      have been typed.
//
//      At the start the 1802 is timed flat out, and that is logged : how much faster than the
//      Cybervision it could go. The keypads are the PC's keys (cv_keypad.c).
//

#include "cvpc.h"
#include "cpu_module.h"
#include "cv_module.h"
#include "keyboard_module.h"
#include "usb_keycodes.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif
#include <string.h>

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

static const char *tapeName = NULL;                                                 // -load, -run
static bool runTape = false;                                                        // -run : type its boot keys

/**
 * @brief      Read the command line (the runtime's ; the board has none), over cv.cfg.
 */
static void _Options(void) {
    for (int i = 0;i < COMArgumentCount();i++) {
        const char *a = COMArgument(i);
        bool more = i + 1 < COMArgumentCount();
        if (strcmp(a,"-speed") == 0 && more) {
            int speed = CVSpeedFromName(COMArgument(++i));
            if (speed >= 0) cvConfig.speed = speed; else LOG("-speed : 1, 2, 8 or unlimited");
        }
        else if (strcmp(a,"-deck") == 0 && more) {
            const char *deck = COMArgument(++i);
            if (strcmp(deck,"fast") == 0 || strcmp(deck,"real") == 0) cvConfig.realTime = deck[0] == 'r';
            else LOG("-deck : fast or real");
        }
        else if (strcmp(a,"-load") == 0 && more) tapeName = COMArgument(++i);
        else if (strcmp(a,"-run") == 0 && more) { tapeName = COMArgument(++i);runTape = true; }
    }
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
    CVConfigLoad();
    _Options();
    _TimeCPU();
    CVTapeSetFast(!cvConfig.realTime);
    if (tapeName != NULL) CVTapeInsert(tapeName);                                   // The command line's tape, or cv.cfg's
    else if (cvConfig.tape[0] != '\0') CVTapeInsert(cvConfig.tape);                 // (it logs it, and any trouble)
    CVReset();
    char boot[128];
    if (runTape && CVTapeKey("boot",boot,sizeof(boot)) && !CVTypeBoot(boot)) LOG("The tape's boot line can't be typed");
    #ifdef CPU_DEBUGGER
    DBGSetIdle(CTLUpdate);                                                          // control.py, while it is stopped
    #endif
    LOG("Cybervision running : 4K RAM, the ROM at $8000");
    uint64_t next = COMClockMicroseconds();
    uint32_t frame = 0;
    bool waiting = false;
    while (COMAppRunning()) {
        CTLUpdate();                                                                // Commands from the PC
        uint64_t now = COMClockMicroseconds();
        if (CVTapeMenuUpdate()) { COMUpdate();next = now;continue; }                // The menu open : the machine stopped.
        bool flatOut = cvConfig.speed == CV_SPEED_UNLIMITED || KBDIsUSBKeyDown(KEY_F11) ||          // F11 held : warp
                                    CVTapeIsLoading() || (CVTypeIsBooting() && CVTapeIsFast());
        if (flatOut) next = now;                                                    // Flat out : no waiting.
        if (now >= next && !CTLIsPaused()) {
            if (now - next > 10 * FRAME_US) next = now;                             // Too far behind : catch up.
            next += FRAME_US + (frame++ % 3 != 0 ? 1 : 0);                          // (16,666 and 2/3)
            CVRunFrame();
            for (int n = 1;!flatOut && n < CVSpeedFrames(cvConfig.speed);n++) CVRunFrame();        // 2, 8 times : more in one
            if (CVIsWaitingForTape() != waiting) {                                  // Log the ROM reaching its tape wait.
                waiting = !waiting;
                if (waiting) LOG("The ROM is waiting for a tape (the motor on)");
            }
        }
        COMUpdate();
    }
    return 0;
}
