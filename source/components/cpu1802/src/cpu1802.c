// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cpu1802.c
//      Purpose :   CDP1802 state, and its input lines.
//      Date :      9th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include "cpu1802_module.h"

CPU1802STATE cpu1802;

/**
 * @brief      Set the INT line. An interrupt is taken before the next instruction if IE is
 *             set ; the line stays asserted until the hardware clears it (usually when the
 *             interrupt is acknowledged : CPU_ACKNOWLEDGE()).
 *
 * @param[in]  asserted  true to assert it
 */
void CPUSetInterrupt(bool asserted) {
    cpu1802.interrupt = asserted;
}

/**
 * @brief      Set or clear EF flags.
 *
 * @param[in]  flags     CPU_EF1 .. CPU_EF4, or'ed
 * @param[in]  asserted  true if asserted (B1-B4 branch)
 */
void CPUSetEF(int flags,bool asserted) {
    if (asserted) cpu1802.ef |= flags; else cpu1802.ef &= ~flags;
}
