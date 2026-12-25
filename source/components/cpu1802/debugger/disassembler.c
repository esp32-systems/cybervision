// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      disassembler.c
//      Purpose :   CDP1802 disassembler, for the debugger.
//      Date :      9th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      RCA mnemonics. SEP Rn is often a call to a subroutine that reads bytes following it :
//      inlineBytes[] says how many. The Cybervision's ROM and programs have none.
//

#include <stdio.h>
#include <string.h>
#include "common_module.h"
#include "cpu1802_module.h"
#include "cpu_debugger.h"
#include "debugger_local.h"

static const int8_t inlineBytes[16] = { 0 };                                        // After each SEP Rn

static const char *ops7[16] = {
    "RET","DIS","LDXA","STXD","ADC","SDB","SHRC","SMB",
    "SAV","MARK","REQ","SEQ","ADCI","SDBI","SHLC","SMBI"
};
static const char *opsF[16] = {
    "LDX","OR","AND","XOR","ADD","SD","SHR","SM",
    "LDI","ORI","ANI","XRI","ADI","SDI","SHL","SMI"
};
static const char *shortBranch[16] = {
    "BR","BQ","BZ","BDF","B1","B2","B3","B4",
    "SKP","BNQ","BNZ","BNF","BN1","BN2","BN3","BN4"
};
static const char *longBranch[16] = {
    "LBR","LBQ","LBZ","LBDF","NOP","LSNQ","LSNZ","LSNF",
    "LSKP","LBNQ","LBNZ","LBNF","LSIE","LSQ","LSZ","LSDF"
};
static const char *regOps[16] = {
    "LDN","INC","DEC",NULL,"LDA","STR",NULL,NULL,
    "GLO","GHI","PLO","PHI",NULL,"SEP","SEX",NULL
};

/**
 * @brief      Disassemble one instruction.
 *
 * @param[in]  address  Its address
 * @param      buffer   Text (at least 32 characters)
 *
 * @return     Its length in bytes
 */
int DBGDisassemble(uint16_t address,char *buffer) {
    uint8_t op = dbgPeek(address);
    uint8_t b1 = dbgPeek((uint16_t)(address+1)),b2 = dbgPeek((uint16_t)(address+2));
    int n = op & 15,hi = op >> 4;
    if (op == 0x00) { strcpy(buffer,"IDL");return 1; }
    if (op == 0x60) { strcpy(buffer,"IRX");return 1; }
    if (op == 0x68) { strcpy(buffer,"DB $68");return 1; }
    if (hi == 0x6) {
        sprintf(buffer,"%s %d",(n < 8) ? "OUT" : "INP",n & 7);
        return 1;
    }
    if (hi == 0x7) {
        if (n >= 0xC) { sprintf(buffer,"%s $%02X",ops7[n],b1);return 2; }
        strcpy(buffer,ops7[n]);return 1;
    }
    if (hi == 0x3) {
        if (n == 8) { strcpy(buffer,"SKP");return 1; }
        sprintf(buffer,"%s $%04X",shortBranch[n],((address+1) & 0xFF00) | b1);
        return 2;
    }
    if (hi == 0xC) {
        if ((n & 4) != 0 || n == 8) { strcpy(buffer,longBranch[n]);return 1; }
        sprintf(buffer,"%s $%04X",longBranch[n],(b1 << 8) | b2);
        return 3;
    }
    if (hi == 0xF) {
        if (n >= 8 && n != 0xE) { sprintf(buffer,"%s $%02X",opsF[n],b1);return 2; }
        strcpy(buffer,opsF[n]);return 1;
    }
    if (hi == 0xD) {                                                                // SEP, maybe with inline bytes
        int count = inlineBytes[n];
        if (count == 1) { sprintf(buffer,"SEP R%X,$%02X",n,b1);return 2; }
        if (count == 2) { sprintf(buffer,"SEP R%X,$%02X,$%02X",n,b1,b2);return 3; }
        sprintf(buffer,"SEP R%X",n);return 1;
    }
    sprintf(buffer,"%s R%X",regOps[hi],n);
    return 1;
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
    uint8_t op = dbgPeek(address);
    if ((op & 0xF0) != 0xD0 || (op & 15) == cpu1802.p) return -1;
    return (uint16_t)(address + 1 + inlineBytes[op & 15]);
}
