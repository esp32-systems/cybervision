// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.c
//      Purpose :   Keys that aren't the Cybervision's.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Print Screen, F12       The menu
//      F8                      Its list of tapes
//      Ctrl-Escape             Reset, clearing the memory
//      Ctrl-F12                Turbo, on or off : as fast as it will go
//
//      F11, held, is as fast as it will go (cv_run.c). The keyboard gives each key here as it goes down. The Cybervision's keys are read by the
//      machine (cv_keypad.c), as is the gamepad. Scroll Lock is the debugger's.
//

#include "cybervision.h"
#include "input.h"
#include "menu.h"
#include "usb_keycodes.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#define ANY_CTRL        (0x11)                                                      // Modifiers' bits

static volatile bool resetWanted = false,turboWanted = false;

/**
 * @brief      A key has gone down, or up. (This is in the keyboard's handler.)
 */
static void _KeyHandler(uint8_t code,uint8_t modifiers,bool isDown) {
    const bool ctrl = (modifiers & ANY_CTRL) != 0;
    if (!isDown) return;
    #ifdef CPU_DEBUGGER
    if (DBGIsStopped()) { DBGKeyPressed(code);return; }                             // They are the debugger's.
    #endif
    if (ctrl && code == KEY_F12) { turboWanted = true;return; }
    if (MENKey(code)) return;
    #ifdef CPU_DEBUGGER
    DBGKeyPressed(code);
    #endif
    if (ctrl && code == KEY_ESC) resetWanted = true;
}

void INPInitialise(void) { KBDSetKeyHandler(_KeyHandler); }

void INPUpdate(void) {
    if (resetWanted) { resetWanted = false;CVKeyboardWait();CVReset(); }
    if (turboWanted) { turboWanted = false;CVSetSpeed(CVGetSpeed() == 0 ? 1 : 0); }
}
