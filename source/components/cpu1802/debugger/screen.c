// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      screen.c
//      Purpose :   1802 debugger : the screen, as a grid of characters.
//      Date :      17th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A grid of GRID_WIDTH x GRID_HEIGHT characters (the Neo6502 emulator's 5 x 7 font in
//      6 x 8 cells), which platform.c shows. The rows and columns below are from 0, after a
//      blank row at the top and a blank column on the left (and there is a blank row at
//      the bottom, and a blank column on the right) :
//
//          Rows 0-17, columns 0-41     Disassembly from the code address (RCA mnemonics) :
//                                      the address, the bytes, then the instruction from
//                                      column 15 (26 characters at most)
//          Rows 0-7, columns 43-69     R0-RF in two columns : the one that is P
//                                      highlighted, the one that is X marked with a *
//          Rows 9-10, columns 43-69    D DF P X T ; IE Q, EF1-4, INT, IDLE
//          Rows 12-13, columns 43-69   The cycles, the breakpoint ; the machine's line
//                                      (DBGSetInfo)
//          Rows 15-16, columns 43-69   M(R(X)) and the 8 bytes from R(X)
//          Rows 19-26                  Memory from the data address : the address, 16
//                                      bytes each on its own, 16 characters
//

#include <stdio.h>
#include <string.h>
#include "common_module.h"
#include "cpu_module.h"
#include "cpu_debugger.h"
#include "debugger_local.h"

#define CODE_LINES      (18)                                                        // Disassembly lines
#define CODE_WIDTH      (26)                                                        // Its text, at most
#define MEMORY_TOP      (19)                                                        // Memory rows
#define MEMORY_LINES    (8)
#define LEFT_MARGIN     (1)                                                         // A blank column each side,
#define TOP_MARGIN      (1)                                                         // and a blank row above and below.
#define REGISTERS       (43)                                                        // Where the registers start

DBGCELL dbgGrid[GRID_HEIGHT][GRID_WIDTH];                                           // What is shown,
uint8_t dbgRowShift[GRID_HEIGHT];
static DBGCELL work[GRID_HEIGHT][GRID_WIDTH];                                       // and where the screen is drawn first : only
static uint8_t workShift[GRID_HEIGHT];                                              // the changes are copied.
const uint16_t dbgColours[5] = { 0x004,0x0F0,0x0FF,0xFF0,0xF00 };                   // As the Neo6502's.

/**
 * @brief      Put text in the grid. (Not inlined : GCC's array bounds check, -O2, then
 *             wrongly thinks it runs past the end of the strings.)
 */
static __attribute__((noinline)) void Text(int col,int row,const char *text,int colour,int background) {
    row += TOP_MARGIN;
    for (col += LEFT_MARGIN;*text != '\0' && col < GRID_WIDTH - LEFT_MARGIN;text++,col++) {
        int c = (uint8_t)*text;
        if (c < 0x20 || c > 0x7F) c = '?';
        work[row][col].character = c;
        work[row][col].colours = (colour << 4) | background;
    }
}

/**
 * @brief      Put a hex number in the grid.
 */
static void Hex(int col,int row,uint32_t value,int digits,int colour,int background) {
    char buffer[12];
    snprintf(buffer,sizeof(buffer),"%0*X",digits,(unsigned)value);
    Text(col,row,buffer,colour,background);
}

/**
 * @brief      A register : its name, then its value.
 */
static void Register(int col,int row,const char *name,uint32_t value,int digits) {
    Text(col,row,name,DBG_ADDRESS,DBG_BACKGROUND);
    Hex(col + strlen(name) + 1,row,value,digits,DBG_DATA,DBG_BACKGROUND);
}

/**
 * @brief      Fill the grid with the debugger screen.
 */
void DBGDrawScreen(void) {
    for (int row = 0;row < GRID_HEIGHT;row++) {
        workShift[row] = 0;
        for (int col = 0;col < GRID_WIDTH;col++) {
            work[row][col].character = ' ';
            work[row][col].colours = DBG_BACKGROUND;
        }
    }

    char buffer[96];
    uint16_t a = dbg.codeAddress;                                                   // Disassembly
    for (int row = 0;row < CODE_LINES;row++) {
        bool isPC = (a == CPU_PC);
        Hex(0,row,a,4,isPC ? DBG_HIGHLIGHT : DBG_ADDRESS,((int32_t)a == dbg.breakpoint) ? DBG_BREAKPOINT : DBG_BACKGROUND);
        int size = DBGDisassemble(a,buffer);
        buffer[CODE_WIDTH] = '\0';
        for (int i = 0;i < size;i++) Hex(5 + i * 3,row,CPUPeek((uint16_t)(a + i)),2,DBG_DATA,DBG_BACKGROUND);
        Text(15,row,buffer,isPC ? DBG_HIGHLIGHT : DBG_DATA,DBG_BACKGROUND);
        a = (uint16_t)(a + size);
    }

    for (int i = 0;i < 16;i++) {                                                    // R0-RF, in two columns
        char name[4];
        int col = REGISTERS + (i / 8) * 13,row = i % 8;
        bool isP = (i == cpu1802.p);
        snprintf(name,sizeof(name),"R%X",i);
        Text(col,row,name,isP ? DBG_HIGHLIGHT : DBG_ADDRESS,DBG_BACKGROUND);
        if (i == cpu1802.x) Text(col + 2,row,"*",DBG_HIGHLIGHT,DBG_BACKGROUND);
        Hex(col + 4,row,cpu1802.r[i],4,isP ? DBG_HIGHLIGHT : DBG_DATA,DBG_BACKGROUND);
    }
    Register(REGISTERS,9,"D",cpu1802.d,2);                                          // D DF P X T
    Register(REGISTERS + 5,9,"DF",cpu1802.df ? 1 : 0,1);
    Register(REGISTERS + 10,9,"P",cpu1802.p,1);
    Register(REGISTERS + 14,9,"X",cpu1802.x,1);
    Register(REGISTERS + 18,9,"T",cpu1802.t,2);
    Register(REGISTERS,10,"IE",cpu1802.ie ? 1 : 0,1);                               // IE Q EF INT IDLE
    Text(REGISTERS + 5,10,"Q",DBG_ADDRESS,DBG_BACKGROUND);                          // Q's value under DF's
    Hex(REGISTERS + 8,10,cpu1802.q ? 1 : 0,1,DBG_DATA,DBG_BACKGROUND);
    Text(REGISTERS + 10,10,"EF",DBG_ADDRESS,DBG_BACKGROUND);                         // EF1-EF4, 1 if asserted
    for (int i = 0;i < 4;i++) Text(REGISTERS + 13 + i,10,(cpu1802.ef & (1 << i)) ? "1" : "0",DBG_DATA,DBG_BACKGROUND);
    if (cpu1802.interrupt) Text(REGISTERS + 18,10,"INT",DBG_HIGHLIGHT,DBG_BACKGROUND);
    if (cpu1802.idle) Text(REGISTERS + 22,10,"IDLE",DBG_HIGHLIGHT,DBG_BACKGROUND);
    Register(REGISTERS,12,"CY",(uint32_t)cpu1802.totalCycles,10);
    Text(REGISTERS,13,"BP",DBG_ADDRESS,DBG_BACKGROUND);                             // The breakpoint, if there is one.
    if (dbg.breakpoint >= 0) Hex(REGISTERS + 3,13,dbg.breakpoint,4,DBG_DATA,DBG_BACKGROUND);
    else Text(REGISTERS + 3,13,"----",DBG_DATA,DBG_BACKGROUND);
    if (dbgInfo != NULL) Text(REGISTERS + 9,13,dbgInfo(),DBG_DATA,DBG_BACKGROUND);  // The machine's.
    uint16_t rx = cpu1802.r[cpu1802.x];                                             // M(R(X)), and the bytes from R(X)
    Text(REGISTERS,15,"M(RX)",DBG_ADDRESS,DBG_BACKGROUND);
    Hex(REGISTERS + 6,15,CPUPeek(rx),2,DBG_HIGHLIGHT,DBG_BACKGROUND);
    for (int i = 0;i < 8;i++) Hex(REGISTERS + i * 3,16,CPUPeek((uint16_t)(rx + i)),2,DBG_DATA,DBG_BACKGROUND);

    a = dbg.dataAddress;                                                            // Memory : 16 bytes, then as text.
    for (int row = MEMORY_TOP;row < MEMORY_TOP + MEMORY_LINES;row++) {
        Hex(0,row,a,4,DBG_ADDRESS,DBG_BACKGROUND);
        for (int i = 0;i < 16;i++) {
            uint8_t c = CPUPeek((uint16_t)(a + i));
            Hex(6 + i * 3,row,c,2,DBG_DATA,DBG_BACKGROUND);                         // A byte, a space,
            char ch[2] = { (char)((c >= 0x20 && c < 0x7F) ? c : '.'),'\0' };
            Text(54 + i,row,ch,DBG_DATA,DBG_BACKGROUND);                            // then the characters.
        }
        a = (uint16_t)(a + 16);
    }

    for (int row = 0;row < GRID_HEIGHT;row++) {                                     // Copy the changes to the screen.
        dbgRowShift[row] = workShift[row];
        for (int col = 0;col < GRID_WIDTH;col++) {
            if (work[row][col].character != dbgGrid[row][col].character ||
                        work[row][col].colours != dbgGrid[row][col].colours) dbgGrid[row][col] = work[row][col];
        }
    }
}
