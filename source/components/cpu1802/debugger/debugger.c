// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      debugger.c
//      Purpose :   1802 debugger : keys, running, stopping, stepping and breakpoints.
//      Date :      17th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The DAI emulator's 8080 debugger (from the QL's, the C65's and the Neo6502's), on
//      the board and in the runtime. Running, the CPU runs at full speed, stopping
//      before an instruction at the breakpoint or the step over address
//      (cpu1802.breakAddress[]). F10 is checked between calls of CPUExecute().
//
//      It is always on. F10 stops the program ; stopped, the keys are :
//
//          F1          Reset                   F7          Step
//          F2          Disassembly at the PC   F8          Step over (a SEP call)
//          F5, F10     Run                     F9          Breakpoint at the disassembly's
//          0-9 A-F     Disassembly address                 top, or none if it is there
//          SHIFT 0-F   Memory address          TAB (held)  The display, not the debugger
//
//      When it runs again it waits (half a second at most) for the keys to be let go : the
//      program doesn't see them (the hex digits are keypad keys). While stopped,
//      CPUExecute() waits here (keeping the display, USB and keys going) until it is told
//      to step or run.
//

#include "common_module.h"
#include "keyboard_module.h"
#include "sound_module.h"
#include "usb_keycodes.h"
#include "cpu_module.h"
#include "cpu_debugger.h"
#include "debugger_local.h"

const char *(*dbgInfo)(void) = NULL;
static void (*resetMachine)(void) = NULL;
static void (*idleWork)(void) = NULL;

/**
 * @brief      Something to call while stopped, waiting for a key : the control link, so
 *             control.py's shot, key and regs work then too.
 */
void DBGSetIdle(void (*idle)(void)) {
    idleWork = idle;
}

/**
 * @brief      The machine's reset, which F1 calls (CPUReset() alone if there is none).
 */
void DBGSetReset(void (*reset)(void)) {
    resetMachine = reset;
}

/**
 * @brief      A line the machine shows under the registers (the ROM bank, say), made
 *             when the screen is drawn.
 */
void DBGSetInfo(const char *(*info)(void)) {
    dbgInfo = info;
}

DEBUGGERSTATE dbg = {
    .running = true,
    .breakpoint = -1,
    .stepBreakpoint = -1
};

static bool startStopped = false,started = false;
static bool stepRequest = false,resetRequest = false,runRequest = false;
static uint32_t lastKeyCheck,lastDraw;

/**
 * @brief      Start stopped, in the debugger, rather than running (-debug).
 */
void DBGStartStopped(void) {
    startStopped = true;
}

/**
 * @return     true if the debugger's screen is on the display : the application should
 *             not draw.
 */
bool DBGIsShowing(void) {
    return dbg.showing;
}

// *******************************************************************************************
//
//                                  Running and stopping
//
// *******************************************************************************************

/**
 * @brief      Draw the screen, now, and show it (or take it off).
 */
static void Redraw(void) {
    DBGDrawScreen();
    DBGPlatformShow();
    lastDraw = COMClock();
}

/**
 * @brief      Stop : no break addresses, sound off, the screen showing the PC.
 */
static void Stop(void) {
    cpu1802.breakAddress[0] = cpu1802.breakAddress[1] = -1;
    dbg.running = false;
    dbg.stepBreakpoint = -1;
    dbg.codeAddress = CPU_PC;
    DBGPlatformSound(false);
    dbg.showing = true;
    Redraw();
}

/**
 * @brief      Run one instruction (and any interrupt taken before it), with no break
 *             addresses.
 *
 * @return     Cycles
 */
static int StepOne(void) {
    int32_t b0 = cpu1802.breakAddress[0],b1 = cpu1802.breakAddress[1];
    cpu1802.breakAddress[0] = cpu1802.breakAddress[1] = -1;
    int cycles = CPUExecuteInstructions(1);
    cpu1802.breakAddress[0] = b0;cpu1802.breakAddress[1] = b1;
    return cycles;
}

/**
 * @brief      Wait (half a second at most) until no key is down, so the program doesn't
 *             see the debugger's keys.
 */
static void WaitKeysUp(void) {
    uint32_t start = COMClock();
    while (COMAppRunning() && COMClock() - start < 500) {
        bool any = false;
        for (int i = 4;i < 256 && !any;i++) any = KBDIsUSBKeyDown(i);
        if (!any) break;
        COMUpdate();
    }
}

/**
 * @brief      Start running (F5, F10, or stepping over a call). If the PC is on a break
 *             address, that instruction is run first.
 *
 * @return     Cycles run getting off it.
 */
static int Run(void) {
    int cycles = 0;
    uint16_t pc = CPU_PC;
    if ((int32_t)pc == dbg.breakpoint || (int32_t)pc == dbg.stepBreakpoint) cycles = StepOne();
    cpu1802.breakAddress[0] = dbg.breakpoint;
    cpu1802.breakAddress[1] = dbg.stepBreakpoint;
    dbg.running = true;
    dbg.showing = false;
    DBGPlatformShow();                                                              // The display back.
    WaitKeysUp();
    DBGPlatformSound(true);
    return cycles;
}

// *******************************************************************************************
//
//                                          Keys
//
// *******************************************************************************************

static const uint8_t hexKeys[16] = {
    KEY_0,KEY_1,KEY_2,KEY_3,KEY_4,KEY_5,KEY_6,KEY_7,KEY_8,KEY_9,KEY_A,KEY_B,KEY_C,KEY_D,KEY_E,KEY_F
};
static bool wasDown[256];

/**
 * @brief      Check the keys (at most once a millisecond), acting on those that have gone
 *             down : the keyboard state, as USB key codes, on the board and in the runtime.
 */
static void Keys(void) {
    uint32_t now = COMClock();
    if (now == lastKeyCheck) return;
    lastKeyCheck = now;
    bool keys[256];                                                                 // The keys down, by USB code.
    for (int i = 0;i < 256;i++) keys[i] = KBDIsUSBKeyDown(i);
    #define PRESSED(k)  (keys[k] && !wasDown[k])
    bool changed = false;
    if (dbg.running) {
        if (PRESSED(KEY_F10)) Stop();                                               // F10 : stop
    } else {
        for (int i = 0;i < 16;i++) {                                                // Hex digits into the code address,
            if (PRESSED(hexKeys[i])) {                                              // with SHIFT or CTRL the data address.
                bool data = KBDIsKeyDown(KBD_MODIFIER);
                uint16_t *a = data ? &dbg.dataAddress : &dbg.codeAddress;
                *a = ((*a << 4) | i) & 0xFFFF;
                changed = true;
            }
        }
        if (PRESSED(KEY_F1)) resetRequest = true;                                   // F1 : reset
        if (PRESSED(KEY_F2)) { dbg.codeAddress = CPU_PC;changed = true; }        // F2 : back to the PC
        if (PRESSED(KEY_F5) || PRESSED(KEY_F10)) runRequest = true;                 // F5, F10 : run
        if (PRESSED(KEY_F7)) stepRequest = true;                                    // F7 : step
        if (PRESSED(KEY_F8)) {                                                      // F8 : step over a call
            dbg.stepBreakpoint = DBGStepOverAddress(CPU_PC);
            if (dbg.stepBreakpoint < 0) stepRequest = true; else runRequest = true;
        }
        if (PRESSED(KEY_F9)) {                                                      // F9 : the breakpoint here, or
            dbg.breakpoint = (dbg.breakpoint == (int32_t)dbg.codeAddress) ? -1 : (int32_t)dbg.codeAddress;
            changed = true;                                                         // none if it was here.
        }
        bool showing = !keys[KEY_TAB];                                              // TAB held : the display.
        if (showing != dbg.showing) { dbg.showing = showing;changed = true; }
    }
    for (int i = 0;i < 256;i++) wasDown[i] = keys[i];
    if (changed) Redraw();
}

// *******************************************************************************************
//
//                                      CPUExecute()
//
// *******************************************************************************************

/**
 * @brief      CPUExecute(), under the debugger.
 *
 * @param[in]  cycles  Cycles to run
 *
 * @return     Cycles run. When stopped it waits here, so it can return having run nothing
 *             only if the application has been closed, or when it stops.
 */
int DBGExecute(int cycles) {
    if (!started) {                                                                 // First time : set up, stopping if -debug.
        started = true;
        cpu1802.breakAddress[0] = cpu1802.breakAddress[1] = -1;
        DBGPlatformStart();
        if (startStopped) Stop();
    }
    Keys();
    int done = 0;
    while (true) {
        if (resetRequest) {                                                         // F1
            resetRequest = false;
            if (resetMachine != NULL) resetMachine(); else CPUReset();
            dbg.codeAddress = CPU_PC;
            Redraw();
        }
        if (dbg.running) break;
        if (runRequest) {                                                           // F5, F10, F8 on a call
            runRequest = false;
            done += Run();
            break;
        }
        if (stepRequest) {                                                          // F7, F8 not on a call
            stepRequest = false;
            done += StepOne();
            dbg.codeAddress = CPU_PC;
            Redraw();
            return done;
        }
        if (!COMAppRunning()) return cycles;                                        // Closed : let the application end.
        if (idleWork != NULL) idleWork();
        COMUpdate();                                                                // Display, USB, keys.
        Keys();
        if (COMClock() - lastDraw >= 100) Redraw();                                 // Keep the cycle count etc. current.
    }
    done += CPUExecuteInstructions(cycles);                                         // Full speed.
    if (cpu1802.breakHit) {                                                          // Stopped at a break address.
        cpu1802.breakHit = false;
        Stop();
    }
    return done;
}
