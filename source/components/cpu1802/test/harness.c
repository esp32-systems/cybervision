// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      harness.c
//      Purpose :   The 1802's opcode tests : every instruction against the data sheet.
//      Date :      17th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Each test sets up the CPU and memory, runs a few instructions and checks the result
//      against what the CDP1802 data sheet says the instruction does : the registers, D,
//      DF, memory, Q, the I/O bus, and the machine cycles. There is no standard 1802 test
//      program (as 8080EXM is for the 8080), so these are written here, one group of
//      opcodes at a time, every one of the 256 run at least once.
//
//      make -C source/components/cpu1802/test
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

static uint8_t mem[0x10000];
static int lastOutPort,lastOutData,lastOutAddress;                                  // The last OUT
static uint8_t inputValue;                                                          // What INP reads
static int lastInPort;
static int qChanges;
static bool stopOnOut;

#define CPU_READ(a)             (mem[(a)])
#define CPU_WRITE(a,d)          { mem[(a)] = (d); }
#define CPU_INPUT(p)            (lastInPort = (p),inputValue)
#define CPU_OUTPUT(p,d,a)       { lastOutPort = (p);lastOutData = (d);lastOutAddress = (a);if (stopOnOut) CPUStopExecution(); }
#define CPU_SETQ(q)             { qChanges++; }

#include "cpu_execute.h"

static int failures = 0,checks = 0,opcodesRun[256];

#define CHECK(cond,...) { checks++;if (!(cond)) { failures++;printf("FAIL %s:%d : ",__func__,__LINE__);printf(__VA_ARGS__);printf("\n"); } }

/**
 * @brief      A fresh CPU and memory : P = 3, X = 2, code at $0100.
 */
static void Setup(void) {
    memset(mem,0,sizeof(mem));
    memset(&cpu1802,0,sizeof(cpu1802));
    cpu1802.breakAddress[0] = cpu1802.breakAddress[1] = -1;
    cpu1802.p = 3;cpu1802.x = 2;
    cpu1802.r[3] = 0x0100;
    lastOutPort = lastOutData = lastOutAddress = lastInPort = -1;
    qChanges = 0;
}

/**
 * @brief      Put bytes at an address.
 */
static void Code(uint16_t address,int count,...) {
    __builtin_va_list args;
    __builtin_va_start(args,count);
    for (int i = 0;i < count;i++) mem[(uint16_t)(address + i)] = (uint8_t)__builtin_va_arg(args,int);
    __builtin_va_end(args);
}

/**
 * @brief      Run instructions, one at a time, counting each opcode.
 *
 * @return     Machine cycles run.
 */
static int Run(int instructions) {
    int cycles = 0;
    for (int i = 0;i < instructions;i++) {
        opcodesRun[mem[CPU_PC]]++;
        cycles += CPUExecute(1);
    }
    return cycles;
}

// *******************************************************************************************
//
//                                      The tests
//
// *******************************************************************************************

static void TestReset(void) {
    Setup();
    cpu1802.q = true;cpu1802.ie = false;cpu1802.r[5] = 0x1234;cpu1802.p = 7;cpu1802.x = 9;
    CPUReset();
    CHECK(cpu1802.p == 0 && cpu1802.x == 0 && cpu1802.r[0] == 0,"P X R0 cleared");
    CHECK(cpu1802.ie && !cpu1802.q && qChanges == 1,"IE on, Q off (and told)");
    CHECK(cpu1802.r[5] == 0x1234,"other registers kept");
}

static void TestRegisterOps(void) {                                                 // 0N-2N, 4N, 5N, 8N-BN, DN, EN
    for (int n = 1;n < 16;n++) {                                                    // LDN (00 is IDL)
        if (n == 3) continue;
        Setup();cpu1802.r[n] = 0x2000;mem[0x2000] = 0x5A;Code(0x100,1,0x00 | n);
        CHECK(Run(1) == 2 && cpu1802.d == 0x5A && cpu1802.r[n] == 0x2000,"LDN R%X",n);
    }
    for (int n = 0;n < 16;n++) {
        if (n == 3) continue;
        Setup();cpu1802.r[n] = 0xFFFF;Code(0x100,1,0x10 | n);Run(1);                // INC
        CHECK(cpu1802.r[n] == 0x0000,"INC R%X wraps",n);
        Setup();cpu1802.r[n] = 0x0000;Code(0x100,1,0x20 | n);Run(1);                // DEC
        CHECK(cpu1802.r[n] == 0xFFFF,"DEC R%X wraps",n);
        Setup();cpu1802.r[n] = 0x3000;mem[0x3000] = 0xA5;Code(0x100,1,0x40 | n);Run(1);  // LDA
        CHECK(cpu1802.d == 0xA5 && cpu1802.r[n] == 0x3001,"LDA R%X",n);
        Setup();cpu1802.r[n] = 0x3000;cpu1802.d = 0x77;Code(0x100,1,0x50 | n);Run(1);    // STR
        CHECK(mem[0x3000] == 0x77 && cpu1802.r[n] == 0x3000,"STR R%X",n);
        Setup();cpu1802.r[n] = 0xBEEF;Code(0x100,2,0x80 | n,0x90 | n);
        Run(1);CHECK(cpu1802.d == 0xEF,"GLO R%X",n);
        Run(1);CHECK(cpu1802.d == 0xBE,"GHI R%X",n);
        Setup();cpu1802.r[n] = 0x0000;cpu1802.d = 0x12;Code(0x100,1,0xA0 | n);Run(1);     // PLO
        CHECK(cpu1802.r[n] == 0x0012,"PLO R%X",n);
        Setup();cpu1802.r[n] = 0x0000;cpu1802.d = 0x34;Code(0x100,1,0xB0 | n);Run(1);     // PHI
        CHECK(cpu1802.r[n] == 0x3400,"PHI R%X",n);
        Setup();Code(0x100,1,0xE0 | n);Run(1);                                      // SEX
        CHECK(cpu1802.x == n,"SEX R%X",n);
        Setup();cpu1802.r[n] = 0x0400;Code(0x100,1,0xD0 | n);Run(1);                // SEP
        CHECK(cpu1802.p == n && CPU_PC == 0x0400,"SEP R%X",n);
    }
    Setup();cpu1802.r[3] = 0x0100;Code(0x100,1,0x13);Run(1);                         // INC R3 : the PC itself
    CHECK(cpu1802.r[3] == 0x0102,"INC R3 (the PC)");
    Setup();Code(0x100,1,0x23);Run(1);
    CHECK(cpu1802.r[3] == 0x0100,"DEC R3 (the PC)");
    Setup();Code(0x100,1,0x43);mem[0x101] = 0x99;Run(1);                             // LDA R3 : an immediate
    CHECK(cpu1802.d == 0x99 && cpu1802.r[3] == 0x0102,"LDA R3");
    Setup();Code(0x100,1,0x03);mem[0x101] = 0x66;Run(1);
    CHECK(cpu1802.d == 0x66 && CPU_PC == 0x0101,"LDN R3");
    Setup();cpu1802.d = 0x42;Code(0x100,1,0x53);Run(1);                              // R3 is past the opcode
    CHECK(mem[0x101] == 0x42,"STR R3");                                             // when it writes.
    Setup();Code(0x100,2,0x83,0x93);Run(1);
    CHECK(cpu1802.d == 0x01,"GLO R3 (the PC, past the opcode)");
    Run(1);CHECK(cpu1802.d == 0x01,"GHI R3");
    Setup();cpu1802.d = 0x40;Code(0x100,1,0xA3);Run(1);
    CHECK(CPU_PC == 0x0140,"PLO R3 : a jump in the page");
    Setup();cpu1802.d = 0x05;Code(0x100,1,0xB3);Run(1);
    CHECK(CPU_PC == 0x0501,"PHI R3 : a jump to another page");
    Setup();Code(0x100,1,0xE3);Run(1);
    CHECK(cpu1802.x == 3,"SEX R3");
    Setup();Code(0x100,1,0xD3);Run(1);
    CHECK(cpu1802.p == 3 && CPU_PC == 0x0101,"SEP R3 (itself)");
}

static void TestIdle(void) {                                                        // 00
    Setup();Code(0x100,1,0x00);
    int c = Run(1);
    CHECK(cpu1802.idle && CPU_PC == 0x0101,"IDL waits");
    c = CPUExecute(100);
    CHECK(c == 100 && cpu1802.idle && CPU_PC == 0x0101,"IDL : time passes, nothing runs");
    cpu1802.ie = true;cpu1802.r[1] = 0x0800;CPUSetInterrupt(true);
    CPUExecute(1);
    CHECK(!cpu1802.idle && cpu1802.p == 1,"an interrupt wakes it");
}

/**
 * @brief      A short branch : $3N then the byte, at $0100 ; taken goes to $01xx.
 */
static void ShortBranch(int op,bool taken,const char *name) {
    Code(0x100,2,op,0x40);
    int c = Run(1);
    uint16_t expect = taken ? 0x0140 : 0x0102;
    if (op == 0x38) expect = 0x0102;                                                // SKP : one byte, skipped
    CHECK(c == 2 && CPU_PC == expect,"%s ($%02X) %s : PC $%04X",name,op,taken ? "taken" : "not taken",CPU_PC);
}

static void TestShortBranches(void) {                                               // 3N
    Setup();ShortBranch(0x30,true,"BR");
    Setup();ShortBranch(0x38,false,"SKP");
    Setup();cpu1802.q = true;ShortBranch(0x31,true,"BQ");
    Setup();cpu1802.q = false;ShortBranch(0x31,false,"BQ");
    Setup();cpu1802.q = false;ShortBranch(0x39,true,"BNQ");
    Setup();cpu1802.q = true;ShortBranch(0x39,false,"BNQ");
    Setup();cpu1802.d = 0;ShortBranch(0x32,true,"BZ");
    Setup();cpu1802.d = 1;ShortBranch(0x32,false,"BZ");
    Setup();cpu1802.d = 1;ShortBranch(0x3A,true,"BNZ");
    Setup();cpu1802.d = 0;ShortBranch(0x3A,false,"BNZ");
    Setup();cpu1802.df = true;ShortBranch(0x33,true,"BDF");
    Setup();cpu1802.df = false;ShortBranch(0x33,false,"BDF");
    Setup();cpu1802.df = false;ShortBranch(0x3B,true,"BNF");
    Setup();cpu1802.df = true;ShortBranch(0x3B,false,"BNF");
    for (int i = 0;i < 4;i++) {                                                     // B1-B4, BN1-BN4
        Setup();CPUSetEF(1 << i,true);ShortBranch(0x34 + i,true,"Bn");
        Setup();CPUSetEF(1 << i,false);ShortBranch(0x34 + i,false,"Bn");
        Setup();CPUSetEF(0x0F ^ (1 << i),true);ShortBranch(0x34 + i,false,"Bn (others set)");
        Setup();CPUSetEF(1 << i,false);ShortBranch(0x3C + i,true,"BNn");
        Setup();CPUSetEF(1 << i,true);ShortBranch(0x3C + i,false,"BNn");
    }
    Setup();cpu1802.r[3] = 0x01FF;Code(0x1FF,2,0x30,0x20);Run(1);                   // The byte in the next page :
    CHECK(CPU_PC == 0x0220,"BR with its byte in the next page goes there : $%04X",CPU_PC);  // that page.
}

/**
 * @brief      A long branch or skip : $CN at $0100, then $12 $34 ; taken goes to $1234,
 *             a skip to $0103, neither to $0103 (branches) or $0101 (skips).
 */
static void LongOp(int op,bool test,const char *name) {
    Code(0x100,3,op,0x12,0x34);
    int c = Run(1);
    bool skip = (op & 4) != 0 || op == 0xC8;
    uint16_t expect;
    if (op == 0xC4) expect = 0x0101;                                                // NOP
    else if (op == 0xC8) expect = 0x0103;                                           // LSKP
    else if (skip) expect = test ? 0x0103 : 0x0101;
    else expect = test ? 0x1234 : 0x0103;
    CHECK(c == 3 && CPU_PC == expect,"%s ($%02X) %s : PC $%04X, %d cycles",name,op,test ? "true" : "false",CPU_PC,c);
}

static void TestLongBranches(void) {                                                // CN
    Setup();LongOp(0xC0,true,"LBR");
    Setup();LongOp(0xC4,true,"NOP");
    Setup();LongOp(0xC8,true,"LSKP");
    Setup();cpu1802.q = true;LongOp(0xC1,true,"LBQ");
    Setup();cpu1802.q = false;LongOp(0xC1,false,"LBQ");
    Setup();cpu1802.d = 0;LongOp(0xC2,true,"LBZ");
    Setup();cpu1802.d = 5;LongOp(0xC2,false,"LBZ");
    Setup();cpu1802.df = true;LongOp(0xC3,true,"LBDF");
    Setup();cpu1802.df = false;LongOp(0xC3,false,"LBDF");
    Setup();cpu1802.q = false;LongOp(0xC9,true,"LBNQ");
    Setup();cpu1802.q = true;LongOp(0xC9,false,"LBNQ");
    Setup();cpu1802.d = 5;LongOp(0xCA,true,"LBNZ");
    Setup();cpu1802.d = 0;LongOp(0xCA,false,"LBNZ");
    Setup();cpu1802.df = false;LongOp(0xCB,true,"LBNF");
    Setup();cpu1802.df = true;LongOp(0xCB,false,"LBNF");
    Setup();cpu1802.q = false;LongOp(0xC5,true,"LSNQ");                            // Long skips : skip if the
    Setup();cpu1802.q = true;LongOp(0xC5,false,"LSNQ");                            // condition is true.
    Setup();cpu1802.d = 5;LongOp(0xC6,true,"LSNZ");
    Setup();cpu1802.d = 0;LongOp(0xC6,false,"LSNZ");
    Setup();cpu1802.df = false;LongOp(0xC7,true,"LSNF");
    Setup();cpu1802.df = true;LongOp(0xC7,false,"LSNF");
    Setup();cpu1802.ie = true;LongOp(0xCC,true,"LSIE");
    Setup();cpu1802.ie = false;LongOp(0xCC,false,"LSIE");
    Setup();cpu1802.q = true;LongOp(0xCD,true,"LSQ");
    Setup();cpu1802.q = false;LongOp(0xCD,false,"LSQ");
    Setup();cpu1802.d = 0;LongOp(0xCE,true,"LSZ");
    Setup();cpu1802.d = 5;LongOp(0xCE,false,"LSZ");
    Setup();cpu1802.df = true;LongOp(0xCF,true,"LSDF");
    Setup();cpu1802.df = false;LongOp(0xCF,false,"LSDF");
}

static void TestIO(void) {                                                          // 60-6F
    Setup();cpu1802.r[2] = 0x2000;Code(0x100,1,0x60);Run(1);                        // IRX
    CHECK(cpu1802.r[2] == 0x2001,"IRX");
    for (int n = 1;n < 8;n++) {                                                     // OUT 1-7
        Setup();cpu1802.r[2] = 0x2000;mem[0x2000] = 0xC3;Code(0x100,1,0x60 | n);
        int c = Run(1);
        CHECK(c == 2 && lastOutPort == n && lastOutData == 0xC3 && lastOutAddress == 0x2000 && cpu1802.r[2] == 0x2001,"OUT %d",n);
    }
    for (int n = 1;n < 8;n++) {                                                     // INP 1-7
        Setup();cpu1802.r[2] = 0x2000;inputValue = 0x5C;Code(0x100,1,0x68 | n);
        int c = Run(1);
        CHECK(c == 2 && lastInPort == n && cpu1802.d == 0x5C && mem[0x2000] == 0x5C && cpu1802.r[2] == 0x2000,"INP %d",n);
    }
    Setup();cpu1802.d = 0x11;cpu1802.r[2] = 0x2000;Code(0x100,1,0x68);Run(1);       // 68 : not an 1802
    CHECK(cpu1802.d == 0x11 && CPU_PC == 0x0101 && lastInPort < 0,"$68 does nothing");  // instruction.
}

static void TestMemoryX(void) {                                                     // 70-73, 78, 79
    Setup();cpu1802.r[2] = 0x2000;mem[0x2000] = 0x5B;Code(0x100,1,0x70);           // RET : X,P from M(R(X)),
    cpu1802.r[0xB] = 0x0300;cpu1802.ie = false;Run(1);                              // R(X)+1, IE on
    CHECK(cpu1802.x == 5 && cpu1802.p == 0xB && cpu1802.r[2] == 0x2001 && cpu1802.ie,"RET");
    Setup();cpu1802.r[2] = 0x2000;mem[0x2000] = 0x5B;Code(0x100,1,0x71);cpu1802.ie = true;Run(1);
    CHECK(cpu1802.x == 5 && cpu1802.p == 0xB && cpu1802.r[2] == 0x2001 && !cpu1802.ie,"DIS");
    Setup();cpu1802.r[2] = 0x2000;mem[0x2000] = 0x99;Code(0x100,1,0x72);Run(1);    // LDXA
    CHECK(cpu1802.d == 0x99 && cpu1802.r[2] == 0x2001,"LDXA");
    Setup();cpu1802.r[2] = 0x2000;cpu1802.d = 0x44;Code(0x100,1,0x73);Run(1);       // STXD
    CHECK(mem[0x2000] == 0x44 && cpu1802.r[2] == 0x1FFF,"STXD");
    Setup();cpu1802.r[2] = 0x2000;cpu1802.t = 0x3C;Code(0x100,1,0x78);Run(1);       // SAV
    CHECK(mem[0x2000] == 0x3C && cpu1802.r[2] == 0x2000,"SAV");
    Setup();cpu1802.r[2] = 0x2000;cpu1802.x = 7;Code(0x100,1,0x79);Run(1);          // MARK : T = X,P ; to M(R2) ;
    CHECK(cpu1802.t == 0x73 && mem[0x2000] == 0x73 && cpu1802.x == 3 && cpu1802.r[2] == 0x1FFF,"MARK");  // X = P ; R2-1
    Setup();cpu1802.r[2] = 0x2000;Code(0x100,1,0xF0);mem[0x2000] = 0x81;Run(1);     // LDX
    CHECK(cpu1802.d == 0x81 && cpu1802.r[2] == 0x2000,"LDX");
}

static void TestQ(void) {                                                           // 7A, 7B
    Setup();Code(0x100,3,0x7B,0x7B,0x7A);
    Run(1);CHECK(cpu1802.q && qChanges == 1,"SEQ");
    Run(1);CHECK(cpu1802.q && qChanges == 1,"SEQ again : no change to tell");
    Run(1);CHECK(!cpu1802.q && qChanges == 2,"REQ");
}

/**
 * @brief      An arithmetic instruction on M(R(X)) (or an immediate), checking D and DF.
 */
static void Arith(int op,uint8_t d,uint8_t m,bool df,uint8_t expectD,bool expectDF,const char *name) {
    Setup();
    cpu1802.d = d;cpu1802.df = df;cpu1802.r[2] = 0x2000;mem[0x2000] = m;
    bool immediate = (op >= 0xF8 && op != 0xFE) || (op >= 0x7C && op <= 0x7F && op != 0x7E);
    Code(0x100,2,op,m);
    Run(1);
    CHECK(cpu1802.d == expectD && cpu1802.df == expectDF && CPU_PC == (immediate ? 0x0102 : 0x0101),
          "%s ($%02X) D=$%02X M=$%02X DF=%d : D=$%02X DF=%d, expected $%02X %d",
          name,op,d,m,df,cpu1802.d,cpu1802.df,expectD,expectDF);
}

static void TestArithmetic(void) {                                                  // 74 75 77 7C 7D 7F F4 F5 F7 FC FD FF
    for (int imm = 0;imm < 2;imm++) {
        int add = imm ? 0xFC : 0xF4,sd = imm ? 0xFD : 0xF5,sm = imm ? 0xFF : 0xF7;
        int adc = imm ? 0x7C : 0x74,sdb = imm ? 0x7D : 0x75,smb = imm ? 0x7F : 0x77;
        Arith(add,0x10,0x20,true,0x30,false,"ADD");                                // ADD ignores DF
        Arith(add,0xF0,0x20,false,0x10,true,"ADD carry");
        Arith(add,0x80,0x80,false,0x00,true,"ADD to 0");
        Arith(adc,0x10,0x20,true,0x31,false,"ADC");
        Arith(adc,0xFF,0x00,true,0x00,true,"ADC carry in");
        Arith(adc,0x10,0x20,false,0x30,false,"ADC no carry");
        Arith(sd,0x10,0x30,false,0x20,true,"SD");                                  // SD : M - D ; DF 1 = no borrow
        Arith(sd,0x30,0x10,true,0xE0,false,"SD borrow");
        Arith(sd,0x30,0x30,false,0x00,true,"SD equal");
        Arith(sm,0x30,0x10,false,0x20,true,"SM");                                  // SM : D - M
        Arith(sm,0x10,0x30,true,0xE0,false,"SM borrow");
        Arith(sm,0x30,0x30,false,0x00,true,"SM equal");
        Arith(sdb,0x10,0x30,true,0x20,true,"SDB no borrow in");                    // SDB : M - D - (not DF)
        Arith(sdb,0x10,0x30,false,0x1F,true,"SDB borrow in");
        Arith(sdb,0x30,0x30,false,0xFF,false,"SDB borrow out");
        Arith(smb,0x30,0x10,true,0x20,true,"SMB no borrow in");                    // SMB : D - M - (not DF)
        Arith(smb,0x30,0x10,false,0x1F,true,"SMB borrow in");
        Arith(smb,0x10,0x10,false,0xFF,false,"SMB borrow out");
    }
}

static void TestLogic(void) {                                                       // F1-F3 F9-FB F8
    for (int imm = 0;imm < 2;imm++) {
        int b = imm ? 0xF8 : 0xF0;
        Arith(b + 1,0xF0,0x0F,true,0xFF,true,"OR");                                // DF unchanged
        Arith(b + 2,0xF0,0x3C,false,0x30,false,"AND");
        Arith(b + 3,0xFF,0x0F,true,0xF0,true,"XOR");
    }
    Arith(0xF8,0x00,0x7E,false,0x7E,false,"LDI");
}

static void TestShifts(void) {                                                      // F6 FE 76 7E
    Arith(0xF6,0x81,0,false,0x40,true,"SHR");
    Arith(0xF6,0x80,0,true,0x40,false,"SHR");
    Arith(0xFE,0x81,0,false,0x02,true,"SHL");
    Arith(0xFE,0x01,0,true,0x02,false,"SHL");
    Arith(0x76,0x81,0,true,0xC0,true,"SHRC");                                       // Through DF
    Arith(0x76,0x02,0,false,0x01,false,"SHRC");
    Arith(0x7E,0x81,0,true,0x03,true,"SHLC");
    Arith(0x7E,0x40,0,false,0x80,false,"SHLC");
}

static void TestInterrupt(void) {
    Setup();cpu1802.ie = true;cpu1802.x = 5;cpu1802.p = 3;cpu1802.r[1] = 0x0800;
    Code(0x100,1,0xC4);
    CPUSetInterrupt(true);
    int c = CPUExecute(1);
    CHECK(c == 1 && cpu1802.t == 0x53 && cpu1802.x == 2 && cpu1802.p == 1 && !cpu1802.ie && !cpu1802.interrupt,
          "interrupt : T = X,P ; X = 2 ; P = 1 ; IE off ; acknowledged");
    Setup();cpu1802.ie = false;Code(0x100,1,0xC4);CPUSetInterrupt(true);
    CPUExecute(1);
    CHECK(cpu1802.p == 3 && CPU_PC == 0x0101,"interrupt ignored with IE off");
}

static void TestStop(void) {                                                        // (Break addresses need the
    Setup();cpu1802.r[2] = 0x2000;Code(0x100,4,0xC4,0x61,0xC4,0xC4);               // debugger : not here.)
    stopOnOut = true;
    int c = CPUExecute(100);
    stopOnOut = false;
    CHECK(CPU_PC == 0x0102 && c == 5,"CPUStopExecution() ends it after that instruction");
}

/**
 * @brief      The disassembler : a few of each kind.
 */
static uint8_t _Read(uint16_t a) { return mem[a]; }

static void Dis(uint16_t a,const char *expect,int length) {
    char buffer[64];
    int n = CPUDisassemble(a,_Read,buffer);
    CHECK(n == length && strcmp(buffer,expect) == 0,"disassembly '%s' (%d), expected '%s' (%d)",buffer,n,expect,length);
}

static void TestDisassembler(void) {
    Setup();
    Code(0x100,16,0xF8,0x80,0xB0,0x3D,0xD0,0x6A,0xC0,0x83,0xF2,0x7B,0x00,0xC4,0xD4,0x12,0x34,0xE2);
    Dis(0x100,"ldi $80",2);Dis(0x102,"phi r0",1);Dis(0x103,"bn2 $01d0",2);
    Dis(0x105,"inp 2",1);Dis(0x106,"lbr $83f2",3);Dis(0x109,"seq",1);Dis(0x10A,"idl",1);
    Dis(0x10B,"nop",1);Dis(0x10C,"sep r4",1);Dis(0x10F,"sex r2",1);
    CPUSetInlineBytes(4,2);
    Dis(0x10C,"call $1234",3);
    CPUSetInlineBytes(4,0);
}

// *******************************************************************************************
//
//                                          Main
//
// *******************************************************************************************

int main(void) {
    TestReset();
    TestRegisterOps();
    TestIdle();
    TestShortBranches();
    TestLongBranches();
    TestIO();
    TestMemoryX();
    TestQ();
    TestArithmetic();
    TestLogic();
    TestShifts();
    TestInterrupt();
    TestStop();
    TestDisassembler();
    int missing = 0;
    for (int i = 0;i < 256;i++) {
        if (opcodesRun[i] == 0) { printf("Not run : $%02X\n",i);missing++; }
    }
    printf("%d checks, %d failed ; %d opcodes not run\n",checks,failures,missing);
    return (failures == 0 && missing == 0) ? 0 : 1;
}
