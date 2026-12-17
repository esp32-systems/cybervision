// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cpu_debugger.h
//      Purpose :   1802 debugger, on the board and in the runtime.
//      Date :      17th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The DAI emulator's 8080 debugger, with the COMX-35 emulator's 1802 parts (the
//      disassembler, the registers). Compiled when CPU_DEBUGGER is defined (CPU_DEBUGGER
//      = 1 in an application's Makefile). cpu_execute.h then calls its run
//      loop CPUExecuteInstructions(), which stops before an instruction at a break address
//      (cpu1802.breakAddress[]), and defines CPUExecute() to call DBGExecute(). Nothing is
//      written into memory.
//
//      It is always on : F10 stops the program and shows the debugger. The runtime's -debug
//      option starts it stopped. See documents/library/cpu1802.md
//
//      The screen is drawn in the middle of the display's frame buffer, over what is there,
//      which is put back when it goes. While it shows, the application should not draw
//      (DBGIsShowing()).
//

#pragma once

#include <stdint.h>
#include <stdbool.h>

void DBGStartStopped(void);                                                         // Start in the debugger (-debug)
int DBGExecute(int cycles);                                                         // CPUExecute(), under the debugger
bool DBGIsShowing(void);                                                            // The debugger's screen is on the display.
int DBGDisassemble(uint16_t address,char *buffer);                                  // One instruction, returns its length.
int32_t DBGStepOverAddress(uint16_t address);                                       // After a SEP call there, else -1.
void DBGSetInfo(const char *(*info)(void));                                         // A line of the machine's, under the registers
void DBGSetReset(void (*reset)(void));                                              // The machine's reset, for F1 (else CPUReset)
void DBGSetIdle(void (*idle)(void));                                                // Called while stopped (the control link)

//
//      Defined in cpu_execute.h, with the application's memory macros.
//
int CPUExecuteInstructions(int cycles);                                             // The emulator's run loop.
uint8_t CPUPeek(uint16_t address);                                                  // Read memory, no I/O side effects (CPU_PEEK8).
