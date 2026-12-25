// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cpu1802_module.h
//      Purpose :   RCA CDP1802 (COSMAC) CPU emulation, interface.
//      Date :      9th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

#include <common_module.h>

//
//      The CPU's state. The emulator works on it directly, so the application's memory and
//      I/O macros may read and change it (for example the EF flags, when an input is read).
//
typedef struct _CPU1802State {
    uint16_t r[16];                                                                 // Scratchpad registers R0-RF
    uint8_t d;                                                                      // Accumulator
    uint8_t p,x;                                                                    // Program counter and index register selectors
    uint8_t t;                                                                      // X,P saved on an interrupt (or by MARK)
    uint8_t n;                                                                      // Low 4 bits of the last instruction (I/O)
    bool df;                                                                        // Data flag (carry, no borrow)
    bool ie;                                                                        // Interrupt enable
    bool q;                                                                         // The Q output
    bool idle;                                                                      // Waiting after IDL, for an interrupt.
    uint8_t ef;                                                                     // EF1-EF4 asserted, bits 0-3 (B1 tests bit 0)
    volatile bool interrupt;                                                        // The INT line asserted.
    uint64_t totalCycles;                                                           // Machine cycles (8 clocks) run since the reset,
    uint64_t idleCycles;                                                            // of which in IDL.
} CPU1802STATE;

extern CPU1802STATE cpu1802;

#define CPU_PC              (cpu1802.r[cpu1802.p])                                  // The program counter.

#define CPU_EF1             (0x01)                                                  // EF flag bits
#define CPU_EF2             (0x02)
#define CPU_EF3             (0x04)
#define CPU_EF4             (0x08)

void CPUSetInterrupt(bool asserted);                                                // Set the INT line (level)
void CPUSetEF(int flags,bool asserted);                                             // Set or clear EF flags (CPU_EFn)

//
//      These are in cpu_execute.h, which one C file of the machine includes after defining the memory and I/O
//      macros.
//
void CPUReset(void);                                                                // P=X=0, R0=0, IE on, Q off, and the cycles from 0
void CPURun(uint64_t until);                                                        // Until totalCycles is at least this
void CPUStep(void);                                                                 // One instruction
