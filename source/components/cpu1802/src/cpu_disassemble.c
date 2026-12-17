// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cpu_disassemble.c
//      Purpose :   CDP1802 disassembler.
//      Date :      17th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The COMX-35 emulator's, in lower case. RCA mnemonics, numbers in hex with a $. SEP Rn is often a
//      call to a subroutine that reads bytes following it : CPUSetInlineBytes() says how
//      many. With 2 for R4 (the Standard Call and Return Technique's CALL, SEP R4 followed
//      by the address) SEP R4 is shown as CALL $nnnn, and SEP R5 as RETN.
//

#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "cpu_module.h"

static int8_t inlineBytes[16];                                                      // None : the Cybervision's ROM doesn't
                                                                                    // use SCRT.
/**
 * @brief      Set the number of bytes that follow a SEP Rn (the subroutine reads them).
 *
 * @param[in]  reg    Register 0-15
 * @param[in]  count  Bytes, 0 for none
 */
void CPUSetInlineBytes(int reg,int count) {
    inlineBytes[reg & 15] = (int8_t)count;
}

/**
 * @brief      The number of bytes that follow a SEP Rn.
 */
int CPUGetInlineBytes(int reg) {
    return inlineBytes[reg & 15];
}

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
 * @param      read8    Reads a byte of memory
 * @param      buffer   Text (at least 32 characters)
 *
 * @return     Its length in bytes
 */
static int _Disassemble(uint16_t address,uint8_t (*read8)(uint16_t),char *buffer) {
    uint8_t op = read8(address);
    uint8_t b1 = read8((uint16_t)(address+1)),b2 = read8((uint16_t)(address+2));
    int n = op & 15,hi = op >> 4;
    if (op == 0x00) { strcpy(buffer,"IDL");return 1; }
    if (op == 0x60) { strcpy(buffer,"IRX");return 1; }
    if (op == 0x68) { strcpy(buffer,"DB $68");return 1; }                         // Not an 1802 instruction.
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
        if (n == 4 && count == 2) { sprintf(buffer,"CALL $%04X",(b1 << 8) | b2);return 3; }
        if (n == 5 && count == 0 && inlineBytes[4] == 2) { strcpy(buffer,"RETN");return 1; }   // (SCRT in use)
        if (count == 1) { sprintf(buffer,"SEP R%X,$%02X",n,b1);return 2; }
        if (count == 2) { sprintf(buffer,"SEP R%X,$%02X,$%02X",n,b1,b2);return 3; }
        sprintf(buffer,"SEP R%X",n);return 1;
    }
    sprintf(buffer,"%s R%X",regOps[hi],n);
    return 1;
}

/**
 * @brief      Disassemble one instruction, in lower case (it reads better).
 *
 * @param[in]  address  Its address
 * @param      read8    Reads a byte of memory
 * @param      buffer   The text
 *
 * @return     The instruction's length
 */
int CPUDisassemble(uint16_t address,uint8_t (*read8)(uint16_t),char *buffer) {
    int length = _Disassemble(address,read8,buffer);
    for (char *p = buffer;*p != '\0';p++) *p = (char)tolower((unsigned char)*p);
    return length;
}
