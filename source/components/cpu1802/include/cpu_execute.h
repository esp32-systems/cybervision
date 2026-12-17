// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cpu_execute.h
//      Purpose :   RCA CDP1802 CPU emulation core.
//      Date :      17th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The COMX-35 emulator's 1802. This is the emulator itself. It is included by ONE C
//      file of the application, after defining how memory and I/O are accessed, so they
//      are compiled inline :
//
//          #define CPU_READ(address)           ...  (address is uint16_t, gives uint8_t)
//          #define CPU_WRITE(address,data)     ...  (address is uint16_t, data is uint8_t)
//          #define CPU_INPUT(port)             ...  INP 1-7 : the byte on the bus (uint8_t)
//          #define CPU_OUTPUT(port,data,addr)  ...  OUT 1-7 : the byte on the bus (M(R(X))),
//                                                   and the address bus (R(X)) as it was.
//          #include "cpu_execute.h"
//
//      Optional :
//
//          CPU_FETCH(address)      Reads the bytes of the instructions. Defaults to CPU_READ.
//          CPU_PEEK(address)       Reads memory for the debugger's display, with no I/O
//                                  side effects. Defaults to CPU_FETCH.
//          CPU_SETQ(q)             Q has changed (SEQ, REQ) : q is the new value.
//          CPU_ACKNOWLEDGE()       An interrupt has been taken. Defaults to clearing the
//                                  INT line (cpu1802.interrupt).
//          CPU_EFTEST(n)           A B1-B4 or BN1-BN4 has tested EF n (1-4) : for logging.
//          CPU_TRAP(pc)            Checked before each instruction : if it is true (it has
//                                  done something instead, such as changed the PC), the
//                                  instruction is not run, and it is checked again. For
//                                  traps in a ROM ; keep it quick.
//
//      This defines CPUReset() and CPUExecute(), declared in cpu_module.h, which any file
//      can call. Cycles are machine cycles (8 clocks) : 2 an instruction, 3 for the long
//      branches and skips ($Cx), 1 to take an interrupt. DMA is not emulated.
//
//      With CPU_DEBUGGER defined, CPUExecute() goes through the debugger (debugger/
//      cpu_debugger.h) : the run loop is CPUExecuteInstructions(), which stops before an
//      instruction at a break address (cpu1802.breakAddress[]). Nothing is written into
//      memory, so breakpoints work in ROM.
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include "cpu_module.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#ifndef CPU_READ
#error "Define CPU_READ(address) before including cpu_execute.h"
#endif
#ifndef CPU_WRITE
#error "Define CPU_WRITE(address,data) before including cpu_execute.h"
#endif
#ifndef CPU_INPUT
#error "Define CPU_INPUT(port) before including cpu_execute.h"
#endif
#ifndef CPU_OUTPUT
#error "Define CPU_OUTPUT(port,data,address) before including cpu_execute.h"
#endif
#ifndef CPU_FETCH
#define CPU_FETCH(address)  CPU_READ(address)
#endif
#ifndef CPU_PEEK
#define CPU_PEEK(address)   CPU_FETCH(address)
#endif
#ifndef CPU_SETQ
#define CPU_SETQ(q)         {}
#endif
#ifndef CPU_ACKNOWLEDGE
#define CPU_ACKNOWLEDGE()   { cpu1802.interrupt = false; }
#endif
#ifndef CPU_EFTEST
#define CPU_EFTEST(n)       {}
#endif
#ifndef CPU_TRAP
#define CPU_TRAP(pc)        (false)
#endif
#ifndef KEEPINRAM
#define KEEPINRAM(f)        f
#endif

/**
 * @brief      Reset the CPU : I, N, Q, X, P and R0 are cleared, IE is set. The other
 *             registers are unchanged (as on the chip).
 */
void CPUReset(void) {
    cpu1802.n = 0;
    cpu1802.x = cpu1802.p = 0;
    cpu1802.r[0] = 0;
    cpu1802.ie = true;
    cpu1802.idle = false;
    if (cpu1802.q) { cpu1802.q = false;CPU_SETQ(false); }
    cpu1802.breakHit = false;
    cpu1802.totalCycles = cpu1802.idleCycles = 0;
}

//
//      The ALU operations. a is the first operand (D for ADD, M for SD), b the second.
//
#define ADDC(a,b,c)     { uint32_t _r = (uint32_t)(a) + (uint32_t)(b) + (c);s->d = (uint8_t)_r;s->df = _r > 0xFF; }
#define SUBB(a,b,c)     { uint32_t _r = (uint32_t)(a) + (uint32_t)((b) ^ 0xFF) + (c);s->d = (uint8_t)_r;s->df = _r > 0xFF; }

/**
 * @brief      Run instructions.
 *
 * @param[in]  cycles  Machine cycles to run (it may run a few more, to finish an instruction)
 *
 * @return     Machine cycles run : fewer only after CPUStopExecution(), or (with the
 *             debugger) at a break address.
 */
#ifdef CPU_DEBUGGER
int KEEPINRAM(CPUExecuteInstructions)(int cycles) {
#else
int KEEPINRAM(CPUExecute)(int cycles) {
#endif
    CPU1802STATE *s = &cpu1802;
    int done = 0;
    s->stopExecution = false;
    while (done < cycles && !s->stopExecution) {
        if (s->interrupt && s->ie) {                                                // Interrupt : X,P to T, X=2, P=1, IE off.
            s->t = (uint8_t)((s->x << 4) | s->p);
            s->x = 2;s->p = 1;s->ie = false;
            s->idle = false;
            CPU_ACKNOWLEDGE();
            done += 1;
            continue;
        }
        if (s->idle) {                                                              // IDL : wait (for an interrupt).
            s->idleCycles += cycles - done;
            done = cycles;
            break;
        }
        #ifdef CPU_DEBUGGER
        if ((int32_t)s->r[s->p] == s->breakAddress[0] || (int32_t)s->r[s->p] == s->breakAddress[1]) {
            s->breakHit = true;                                                     // A break address : stop before it.
            break;
        }
        #endif
        if (CPU_TRAP(s->r[s->p])) { done += 2;continue; }                         // Trapped : done instead.
        uint8_t op = CPU_FETCH(s->r[s->p]);
        s->r[s->p]++;
        int n = op & 0x0F;
        s->n = (uint8_t)n;
        done += 2;
        switch (op >> 4) {
            case 0x0:                                                               // IDL, LDN Rn
                if (n == 0) s->idle = true; else s->d = CPU_READ(s->r[n]);
                break;
            case 0x1:                                                               // INC Rn
                s->r[n]++;break;
            case 0x2:                                                               // DEC Rn
                s->r[n]--;break;
            case 0x3: {                                                             // Short branches
                bool test;
                switch (n & 7) {
                    case 0:  test = true;break;                                     // BR / SKP
                    case 1:  test = s->q;break;                                     // BQ / BNQ
                    case 2:  test = (s->d == 0);break;                              // BZ / BNZ
                    case 3:  test = s->df;break;                                    // BDF / BNF
                    default: test = (s->ef & (1 << ((n & 7) - 4))) != 0;            // B1-B4 / BN1-BN4
                             CPU_EFTEST((n & 7) - 3);break;                         // EF1-EF4 tested
                }
                if (n & 8) test = !test;
                uint16_t pc = s->r[s->p];
                if (test) s->r[s->p] = (uint16_t)((pc & 0xFF00) | CPU_FETCH(pc));
                else s->r[s->p] = pc + 1;
                break;
            }
            case 0x4:                                                               // LDA Rn
                s->d = CPU_READ(s->r[n]);s->r[n]++;break;
            case 0x5:                                                               // STR Rn
                CPU_WRITE(s->r[n],s->d);break;
            case 0x6:
                if (n == 0) {                                                       // IRX
                    s->r[s->x]++;
                } else if (n < 8) {                                                 // OUT 1-7 : M(R(X)) to the bus, R(X)+1
                    uint16_t addr = s->r[s->x];
                    CPU_OUTPUT(n,CPU_READ(addr),addr);
                    s->r[s->x]++;
                } else if (n == 8) {                                                // $68 : not an 1802 instruction (the
                                                                                    // 1804/5/6's prefix) : nothing.
                } else {                                                            // INP 1-7 : the bus to M(R(X)) and D
                    uint8_t data = CPU_INPUT(n & 7);
                    CPU_WRITE(s->r[s->x],data);
                    s->d = data;
                }
                break;
            case 0x7:
                switch (n) {
                    case 0x0: case 0x1: {                                           // RET, DIS : X,P from M(R(X)), R(X)+1
                        uint8_t xp = CPU_READ(s->r[s->x]);
                        s->r[s->x]++;
                        s->x = xp >> 4;s->p = xp & 15;
                        s->ie = (n == 0);
                        break;
                    }
                    case 0x2: s->d = CPU_READ(s->r[s->x]);s->r[s->x]++;break;      // LDXA
                    case 0x3: CPU_WRITE(s->r[s->x],s->d);s->r[s->x]--;break;       // STXD
                    case 0x4: ADDC(s->d,CPU_READ(s->r[s->x]),s->df);break;         // ADC
                    case 0x5: SUBB(CPU_READ(s->r[s->x]),s->d,s->df);break;         // SDB
                    case 0x6: {                                                     // SHRC
                        bool c = s->d & 1;
                        s->d = (uint8_t)((s->d >> 1) | (s->df ? 0x80 : 0));s->df = c;
                        break;
                    }
                    case 0x7: SUBB(s->d,CPU_READ(s->r[s->x]),s->df);break;         // SMB
                    case 0x8: CPU_WRITE(s->r[s->x],s->t);break;                     // SAV
                    case 0x9:                                                       // MARK : T = X,P to M(R2), X=P, R2-1
                        s->t = (uint8_t)((s->x << 4) | s->p);
                        CPU_WRITE(s->r[2],s->t);
                        s->x = s->p;s->r[2]--;
                        break;
                    case 0xA: case 0xB:                                             // REQ, SEQ
                        if (s->q != (n == 0xB)) { s->q = (n == 0xB);CPU_SETQ(s->q); }
                        break;
                    case 0xC: ADDC(s->d,CPU_FETCH(s->r[s->p]),s->df);s->r[s->p]++;break;   // ADCI
                    case 0xD: SUBB(CPU_FETCH(s->r[s->p]),s->d,s->df);s->r[s->p]++;break;   // SDBI
                    case 0xE: {                                                     // SHLC
                        bool c = (s->d & 0x80) != 0;
                        s->d = (uint8_t)((s->d << 1) | (s->df ? 1 : 0));s->df = c;
                        break;
                    }
                    case 0xF: SUBB(s->d,CPU_FETCH(s->r[s->p]),s->df);s->r[s->p]++;break;   // SMBI
                }
                break;
            case 0x8: s->d = (uint8_t)s->r[n];break;                                // GLO
            case 0x9: s->d = (uint8_t)(s->r[n] >> 8);break;                         // GHI
            case 0xA: s->r[n] = (uint16_t)((s->r[n] & 0xFF00) | s->d);break;        // PLO
            case 0xB: s->r[n] = (uint16_t)((s->r[n] & 0x00FF) | (s->d << 8));break; // PHI
            case 0xC: {                                                             // Long branches and skips
                done++;                                                             // 3 machine cycles.
                bool test;
                switch (n & 3) {
                    case 0:  test = true;break;                                     // LBR, NOP, LSKP, LSIE
                    case 1:  test = s->q;break;
                    case 2:  test = (s->d == 0);break;
                    default: test = s->df;break;
                }
                if (n == 0x4) break;                                                // NOP
                if (n == 0xC) test = s->ie;                                         // LSIE
                bool skip = (n & 4) != 0;                                           // $C4-$C7, $CC-$CF skip ;
                if (n & 8) test = !test;                                            // $C8-$CF invert,
                if (skip) {                                                         // so long skips invert again
                    test = !test;                                                   // ($C5 LSNQ ... $CF LSDF).
                    if (test) s->r[s->p] += 2;
                } else {
                    uint16_t pc = s->r[s->p];
                    if (test) s->r[s->p] = (uint16_t)((CPU_FETCH(pc) << 8) | CPU_FETCH((uint16_t)(pc+1)));
                    else s->r[s->p] = pc + 2;
                }
                break;
            }
            case 0xD: s->p = (uint8_t)n;break;                                      // SEP
            case 0xE: s->x = (uint8_t)n;break;                                      // SEX
            case 0xF: {
                if (n == 0x6) {                                                     // SHR
                    s->df = s->d & 1;s->d >>= 1;break;
                }
                if (n == 0xE) {                                                     // SHL
                    s->df = (s->d & 0x80) != 0;s->d <<= 1;break;
                }
                uint8_t m;
                if (n & 8) { m = CPU_FETCH(s->r[s->p]);s->r[s->p]++; }              // Immediate,
                else m = CPU_READ(s->r[s->x]);                                      // or M(R(X)).
                switch (n & 7) {
                    case 0: s->d = m;break;                                         // LDX, LDI
                    case 1: s->d |= m;break;                                        // OR, ORI
                    case 2: s->d &= m;break;                                        // AND, ANI
                    case 3: s->d ^= m;break;                                        // XOR, XRI
                    case 4: ADDC(s->d,m,0);break;                                   // ADD, ADI
                    case 5: SUBB(m,s->d,1);break;                                   // SD, SDI
                    case 7: SUBB(s->d,m,1);break;                                   // SM, SMI
                }
                break;
            }
        }
    }
    s->totalCycles += done;
    return done;
}

#undef ADDC
#undef SUBB

#ifdef CPU_DEBUGGER
/**
 * @brief      CPUExecute(), through the debugger.
 */
int CPUExecute(int cycles) {
    return DBGExecute(cycles);
}

/**
 * @brief      Read memory for the debugger's display, with no I/O side effects.
 */
uint8_t CPUPeek(uint16_t address) {
    return CPU_PEEK(address);
}
#endif
