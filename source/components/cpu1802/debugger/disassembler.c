// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      disassembler.c
//      Purpose :   1802 debugger : disassembly, and where step over stops.
//      Date :      17th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include "common_module.h"
#include "cpu_module.h"
#include "cpu_debugger.h"
#include "debugger_local.h"

/**
 * @brief      A byte of memory, as the CPU sees it, with no I/O side effects.
 */
static uint8_t _Peek(uint16_t address) {
    return CPUPeek(address);
}

/**
 * @brief      Disassemble one instruction (RCA mnemonics).
 *
 * @param[in]  address  Where it is
 * @param      buffer   The text
 *
 * @return     The instruction's length
 */
int DBGDisassemble(uint16_t address,char *buffer) {
    return CPUDisassemble(address,_Peek,buffer);
}

/**
 * @brief      Where step over (F8) stops : after a SEP to another register (a call, which
 *             returns with a SEP back, leaving the PC after it and its inline bytes).
 *
 * @param[in]  address  The PC
 *
 * @return     The address after it, or -1 if it is not a call.
 */
int32_t DBGStepOverAddress(uint16_t address) {
    uint8_t op = _Peek(address);
    if ((op & 0xF0) != 0xD0 || (op & 15) == cpu1802.p) return -1;
    if ((op & 15) == 5 && CPUGetInlineBytes(4) == 2) return -1;                     // RETN (SCRT) is not a call.
    return (uint16_t)(address + 1 + CPUGetInlineBytes(op & 15));
}
