// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      tests.c
//      Purpose :   Checks the CDP1802's instructions, on the PC (make).
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      What each should do is worked out here from the data sheet (MPM-201), another way than the
//      emulation does it. Arithmetic is tried with every D, operand and carry.
//

#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

static uint8_t memory[0x10000];
static int lastPort,lastData,lastAddress;

#define CPU_READ(a)             (memory[(uint16_t)(a)])
#define CPU_WRITE(a,d)          (memory[(uint16_t)(a)] = (d))
#define CPU_INPUT(p)            (0xA0 | (p))
#define CPU_OUTPUT(p,d,a)       { lastPort = (p);lastData = (d);lastAddress = (a); }

#include "cpu1802_module.h"
#include "cpu_execute.h"
#define m memory

static int checks = 0,failures = 0;

static void _Check(const char *name,int op,int got,int wanted) {
    checks++;
    if (got == wanted) return;
    if (failures++ < 20) printf("FAIL %s ($%02X) : %X, not %X\n",name,op,got,wanted);
}

/**
 * @brief      Start with R3 the PC at $1000, R2 (X) at $2000, and an instruction there.
 */
static void _Set(int op,int b1,int b2) {
    CPUReset();
    for (int i = 0;i < 16;i++) cpu1802.r[i] = 0x2000 + i * 0x111;
    cpu1802.p = 3;cpu1802.x = 2;cpu1802.r[3] = 0x1000;cpu1802.r[2] = 0x2000;cpu1802.d = 0;cpu1802.df = false;cpu1802.ef = 0;
    m[0x1000] = op;m[0x1001] = b1;m[0x1002] = b2;m[0x2000] = 0x5A;
}

static int _Cycles(void) {
    const uint64_t before = cpu1802.totalCycles;
    CPUStep();
    return cpu1802.totalCycles - before;
}

static void _Arithmetic(void) {
    static const struct { const char *name;int memory,immediate;bool carry;int kind; } ops[] = {
        { "ADD",0xF4,0xFC,false,0 },{ "ADC",0x74,0x7C,true,0 },{ "SD",0xF5,0xFD,false,1 },
        { "SDB",0x75,0x7D,true,1 },{ "SM",0xF7,0xFF,false,2 },{ "SMB",0x77,0x7F,true,2 }
    };
    for (int o = 0;o < 6;o++) for (int d = 0;d < 256;d++) for (int b = 0;b < 256;b++) for (int c = 0;c < 2;c++) for (int i = 0;i < 2;i++) {
        const int op = i ? ops[o].immediate : ops[o].memory;
        int result;
        if (ops[o].kind == 0) result = d + b + (ops[o].carry ? c : 0);              // DF is the carry,
        else result = 256 + ((ops[o].kind == 1) ? b - d : d - b) - ((ops[o].carry && !c) ? 1 : 0); // or no borrow
        _Set(op,b,0);m[0x2000] = b;cpu1802.d = d;cpu1802.df = c;
        CPUStep();
        _Check(ops[o].name,op,cpu1802.d | (cpu1802.df << 8),result & 0x1FF);
        _Check(ops[o].name,op,cpu1802.r[3],0x1001 + i);
    }
}

static void _Logic(void) {
    for (int d = 0;d < 256;d += 5) for (int b = 0;b < 256;b += 3) for (int i = 0;i < 2;i++) {
        const int wanted[4] = { b,d | b,d & b,d ^ b };
        for (int o = 0;o < 4;o++) {
            const int op = 0xF0 + o + i * 8;
            _Set(op,b,0);m[0x2000] = b;cpu1802.d = d;cpu1802.df = true;
            CPUStep();
            _Check("LDX, OR, AND, XOR",op,cpu1802.d,wanted[o]);
            _Check("LDX, OR, AND, XOR : DF",op,cpu1802.df,1);
        }
    }
    for (int d = 0;d < 256;d++) for (int c = 0;c < 2;c++) {
        const struct { int op,d,df; } shifts[4] = {
            { 0xF6,d >> 1,d & 1 },{ 0x76,(d >> 1) | (c << 7),d & 1 },{ 0xFE,(d << 1) & 255,d >> 7 },{ 0x7E,((d << 1) & 255) | c,d >> 7 }
        };
        for (int i = 0;i < 4;i++) {
            _Set(shifts[i].op,0,0);cpu1802.d = d;cpu1802.df = c;
            CPUStep();
            _Check("shift",shifts[i].op,cpu1802.d | (cpu1802.df << 8),shifts[i].d | (shifts[i].df << 8));
        }
    }
}

static void _Registers(void) {
    for (int n = 0;n < 16;n++) {
        if (n == 3) continue;                                                       // (The PC)
        _Set(0x10 + n,0,0);int r = cpu1802.r[n];CPUStep();_Check("INC",0x10 + n,cpu1802.r[n],r + 1);
        _Set(0x20 + n,0,0);cpu1802.r[n] = 0;CPUStep();_Check("DEC",0x20 + n,cpu1802.r[n],0xFFFF);
        _Set(0x80 + n,0,0);cpu1802.r[n] = 0x12AB;CPUStep();_Check("GLO",0x80 + n,cpu1802.d,0xAB);
        _Set(0x90 + n,0,0);cpu1802.r[n] = 0x12AB;CPUStep();_Check("GHI",0x90 + n,cpu1802.d,0x12);
        _Set(0xA0 + n,0,0);cpu1802.r[n] = 0x12AB;cpu1802.d = 0x77;CPUStep();_Check("PLO",0xA0 + n,cpu1802.r[n],0x1277);
        _Set(0xB0 + n,0,0);cpu1802.r[n] = 0x12AB;cpu1802.d = 0x77;CPUStep();_Check("PHI",0xB0 + n,cpu1802.r[n],0x77AB);
        _Set(0xD0 + n,0,0);CPUStep();_Check("SEP",0xD0 + n,cpu1802.p,n);
        _Set(0xE0 + n,0,0);CPUStep();_Check("SEX",0xE0 + n,cpu1802.x,n);
        _Set(0x40 + n,0,0);r = cpu1802.r[n];m[r] = 0x3C;CPUStep();_Check("LDA",0x40 + n,cpu1802.d,0x3C);_Check("LDA",0x40 + n,cpu1802.r[n],r + 1);
        _Set(0x50 + n,0,0);r = cpu1802.r[n];cpu1802.d = 0xC3;CPUStep();_Check("STR",0x50 + n,m[r],0xC3);_Check("STR",0x50 + n,cpu1802.r[n],r);
        if (n == 0) continue;
        _Set(n,0,0);r = cpu1802.r[n];m[r] = 0x3C;CPUStep();_Check("LDN",n,cpu1802.d,0x3C);_Check("LDN",n,cpu1802.r[n],r);
    }
    _Set(0x72,0,0);CPUStep();_Check("LDXA",0x72,cpu1802.d,0x5A);_Check("LDXA",0x72,cpu1802.r[2],0x2001);
    _Set(0x73,0,0);cpu1802.d = 0x99;CPUStep();_Check("STXD",0x73,m[0x2000],0x99);_Check("STXD",0x73,cpu1802.r[2],0x1FFF);
    _Set(0x60,0,0);CPUStep();_Check("IRX",0x60,cpu1802.r[2],0x2001);
}

/**
 * @brief      Every branch and skip, with each of the things it tests set and not.
 */
static void _Branches(void) {
    for (int n = 0;n < 16;n++) for (int state = 0;state < 256;state++) {
        const bool q = state & 1,zero = state & 2,df = state & 4,ie = state & 8;
        const int ef = state >> 4;
        const bool tests[8] = { true,q,zero,df,ef & 1,(ef & 2) != 0,(ef & 4) != 0,(ef & 8) != 0 };
        #define STATE() { cpu1802.q = q;cpu1802.d = zero ? 0 : 7;cpu1802.df = df;cpu1802.ie = ie;cpu1802.ef = ef; }
        _Set(0x30 + n,0x80,0);STATE();
        const bool take = (n < 8) ? tests[n] : !tests[n - 8];
        _Check("short branch : cycles",0x30 + n,_Cycles(),2);
        _Check("short branch",0x30 + n,cpu1802.r[3],take ? 0x1080 : 0x1002);
        _Set(0xC0 + n,0x45,0x67);STATE();
        int wanted;
        switch (n) {
            case 0x0: wanted = 0x4567;break;                                        // LBR
            case 0x1: wanted = q ? 0x4567 : 0x1003;break;                           // LBQ
            case 0x2: wanted = zero ? 0x4567 : 0x1003;break;                        // LBZ
            case 0x3: wanted = df ? 0x4567 : 0x1003;break;                          // LBDF
            case 0x4: wanted = 0x1001;break;                                        // NOP
            case 0x5: wanted = !q ? 0x1003 : 0x1001;break;                          // LSNQ
            case 0x6: wanted = !zero ? 0x1003 : 0x1001;break;                       // LSNZ
            case 0x7: wanted = !df ? 0x1003 : 0x1001;break;                         // LSNF
            case 0x8: wanted = 0x1003;break;                                        // LSKP
            case 0x9: wanted = !q ? 0x4567 : 0x1003;break;                          // LBNQ
            case 0xA: wanted = !zero ? 0x4567 : 0x1003;break;                       // LBNZ
            case 0xB: wanted = !df ? 0x4567 : 0x1003;break;                         // LBNF
            case 0xC: wanted = ie ? 0x1003 : 0x1001;break;                          // LSIE
            case 0xD: wanted = q ? 0x1003 : 0x1001;break;                           // LSQ
            case 0xE: wanted = zero ? 0x1003 : 0x1001;break;                        // LSZ
            default:  wanted = df ? 0x1003 : 0x1001;break;                          // LSDF
        }
        _Check("long : cycles",0xC0 + n,_Cycles(),3);
        _Check("long branch or skip",0xC0 + n,cpu1802.r[3],wanted);
    }
    _Set(0x30,0x20,0);cpu1802.r[3] = 0x10FF;m[0x10FF] = 0x30;m[0x1100] = 0x20;      // On the last byte of a page, it goes in the next.
    CPUStep();_Check("BR across a page",0x30,cpu1802.r[3],0x1120);
}

static void _Control(void) {
    for (int n = 1;n < 8;n++) {
        _Set(0x60 + n,0,0);CPUStep();
        _Check("OUT",0x60 + n,(lastPort << 8) | lastData,(n << 8) | 0x5A);
        _Check("OUT : address",0x60 + n,lastAddress,0x2000);_Check("OUT : R(X)",0x60 + n,cpu1802.r[2],0x2001);
        _Set(0x68 + n,0,0);CPUStep();
        _Check("INP",0x68 + n,(m[0x2000] << 8) | cpu1802.d,((0xA0 | n) << 8) | 0xA0 | n);
        _Check("INP : R(X)",0x68 + n,cpu1802.r[2],0x2000);
    }
    for (int i = 0;i < 2;i++) {
        _Set(0x70 + i,0,0);m[0x2000] = 0x4B;cpu1802.ie = (i == 1);CPUStep();
        _Check("RET, DIS",0x70 + i,(cpu1802.x << 4) | cpu1802.p,0x4B);
        _Check("RET, DIS : IE",0x70 + i,cpu1802.ie,i == 0);_Check("RET, DIS : R(X)",0x70 + i,cpu1802.r[2],0x2001);
    }
    _Set(0x78,0,0);cpu1802.t = 0xE1;CPUStep();_Check("SAV",0x78,m[0x2000],0xE1);
    _Set(0x79,0,0);cpu1802.x = 9;CPUStep();
    _Check("MARK",0x79,(m[0x2000] << 8) | cpu1802.t,0x9393);_Check("MARK : X",0x79,cpu1802.x,3);_Check("MARK : R2",0x79,cpu1802.r[2],0x1FFF);
    _Set(0x7B,0,0);CPUStep();_Check("SEQ",0x7B,cpu1802.q,1);
    _Set(0x7A,0,0);cpu1802.q = true;CPUStep();_Check("REQ",0x7A,cpu1802.q,0);

    _Set(0x00,0,0);CPUStep();CPURun(100);                                           // IDL waits, until an interrupt.
    _Check("IDL",0x00,cpu1802.r[3],0x1001);_Check("IDL : time",0x00,cpu1802.totalCycles,100);
    cpu1802.r[1] = 0x3000;m[0x3000] = 0xC4;CPUSetInterrupt(true);
    _Check("interrupt : cycles",0x00,_Cycles(),1);
    _Check("interrupt : T",0x00,cpu1802.t,0x23);_Check("interrupt : X, P",0x00,(cpu1802.x << 4) | cpu1802.p,0x21);
    _Check("interrupt : IE, INT",0x00,cpu1802.ie | cpu1802.interrupt,0);
    CPUStep();_Check("interrupt : the first instruction",0xC4,cpu1802.r[1],0x3001);
    _Set(0xC4,0,0);cpu1802.ie = false;CPUSetInterrupt(true);CPUStep();
    _Check("interrupt, with IE off",0xC4,cpu1802.p,3);CPUSetInterrupt(false);
}

int main(void) {
    _Arithmetic();_Logic();_Registers();_Branches();_Control();
    printf("%d checks, %d failed\n",checks,failures);
    return failures != 0;
}
