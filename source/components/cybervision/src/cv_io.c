// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cv_io.c
//      Purpose :   The Cybervision's INP and OUT, and its EF lines.
//      Date :      17th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      What the ROM uses (documents/development/hardware.md) : INP 1 a key, EF3 a key waiting (cv_keypad.c) ; INP 2 a
//      tape byte, EF2 a byte waiting (cv_tape.c) ; Q the tape's motor. Every other port,
//      and EF1 and EF4, are what the programs may use (plan, section 3.7) : each one is
//      logged the first time it is used, with where, until it is known.
//

#include "common_module.h"
#include "cpu1802_module.h"
#include "cv_module.h"

static uint8_t inputsSeen,outputsSeen,flagsSeen;                                    // Ports and EFs logged, a bit each

/**
 * @brief      Reset the I/O.
 */
void CVIOReset(void) {
    CPUSetEF(CPU_EF1 | CPU_EF2 | CPU_EF3 | CPU_EF4,false);
    CVKeypadReset();
    CVTypeReset();
    CVTapeRewind();
    CVSoundReset();
}

/**
 * @brief      INP n : the byte the port puts on the bus.
 *
 * @param[in]  port  1-7
 */
uint8_t CVInput(int port) {
    switch (port) {
        case 1:                                                                     // A key
            return CVKeypadRead();
        case 2:                                                                     // A tape byte
            return CVTapeRead();
    }
    if ((inputsSeen & (1 << port)) == 0) {
        inputsSeen |= (1 << port);
        LOG("INP %d at $%04X : not known",port,CPU_PC - 1);
    }
    return 0xFF;
}

/**
 * @brief      OUT n : a byte from memory to the port.
 *
 * @param[in]  port  1-7
 * @param[in]  data  The byte
 */
void CVOutput(int port,uint8_t data) {
    if (port == 4) return;                                                          // The speaker : cv_sound.c (cv_machine.c)
    if ((outputsSeen & (1 << port)) == 0) {
        outputsSeen |= (1 << port);
        LOG("OUT %d ($%02X) at $%04X : not known",port,data,CPU_PC - 1);
    }
}

/**
 * @brief      A program tests EF n (B1-B4, BN1-BN4) : EF1 and EF4, which the ROM doesn't use,
 *             are logged the first time, and EF2 and EF3 outside the ROM.
 *
 * @param[in]  n     1-4
 */
void CVIOTestEF(int n) {
    uint16_t pc = CPU_PC - 2;
    if (n == 3) CVKeypadTested();
    if (pc >= 0x8000 && (n == 2 || n == 3)) return;                               // The ROM's own
    if ((flagsSeen & (1 << n)) == 0) {
        flagsSeen |= (1 << n);
        LOG("EF%d tested at $%04X",n,pc);
    }
}

/**
 * @brief      Each frame, before it runs : the keypads (EF3). The tape (EF2) moves with the CPU (cv_tape.c).
 */
void CVIOUpdateFlags(void) {
    CVTypeUpdate();
    CVKeypadUpdate();
}
