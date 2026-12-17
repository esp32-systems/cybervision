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
//      What the ROM uses (rom.asm) : INP 1 a key, EF3 a key waiting (cv_keypad.c) ; INP 2 a
//      tape byte, EF2 a byte waiting ; Q the tape's motor. The tape comes in step 7.
//      Every other port, and EF1 and EF4, are what the programs may use (plan, section 3.7) :
//      each one is logged the first time it is used, until it is known.
//

#include "common_module.h"
#include "cpu_module.h"
#include "cv_module.h"

static uint8_t inputsSeen,outputsSeen;                                              // Ports logged, a bit each

/**
 * @brief      Reset the I/O.
 */
void CVIOReset(void) {
    CPUSetEF(CPU_EF1 | CPU_EF2 | CPU_EF3 | CPU_EF4,false);
    CVKeypadReset();
    CVTypeReset();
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
        case 2:                                                                     // A tape byte (step 7)
            return 0x00;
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
    if ((outputsSeen & (1 << port)) == 0) {
        outputsSeen |= (1 << port);
        LOG("OUT %d ($%02X) at $%04X : not known",port,data,CPU_PC - 1);
    }
}

/**
 * @brief      Each frame, before it runs : the keypads (EF3), the tape (EF2, step 7).
 */
void CVIOUpdateFlags(void) {
    CVTypeUpdate();
    CVKeypadUpdate();
}
