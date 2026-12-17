// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cpu_module.h
//      Purpose :   RCA CDP1802 (COSMAC) CPU emulation, interface.
//      Date :      17th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      From the COMX-35 emulator's 1802, with the DAI emulator's interface to the debugger
//      (break addresses, not breakpoints written into memory). See documents/library/cpu1802.md
//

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
    volatile bool stopExecution;                                                    // CPUStopExecution() was called
    int32_t breakAddress[2];                                                        // Debugger : the breakpoint, step over (-1 none)
    bool breakHit;                                                                  // and a stop at one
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
void CPUStopExecution(void);                                                        // End CPUExecute() after this instruction.

//
//      Disassembly (src/cpu_disassemble.c), in RCA mnemonics : read8 reads memory. SEP Rn
//      is often a call to a subroutine that reads the bytes after it : CPUSetInlineBytes()
//      says how many (none by default ; with the Standard Call and Return Technique, R4
//      has 2 and SEP R4 is shown as CALL $nnnn, SEP R5 as RETN).
//
int CPUDisassemble(uint16_t address,uint8_t (*read8)(uint16_t),char *buffer);      // Returns the length in bytes.
void CPUSetInlineBytes(int reg,int count);                                          // Bytes after SEP Rn (SCRT : R4, 2)
int CPUGetInlineBytes(int reg);

extern uint8_t debuggerFont[];                                                      // 5 x 7, $20-$7F : the debugger's, and the tape menu's

//
//      These two are in cpu_execute.h, which one C file of the application includes after
//      defining the memory and I/O macros. See documents/library/cpu1802.md
//
void CPUReset(void);                                                                // Reset : P=X=0, R0=0, IE on, Q off.
int CPUExecute(int cycles);                                                         // Run at least that many machine cycles,
                                                                                    // returns the number run.
