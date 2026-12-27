// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cv_machine.c
//      Purpose :   The Cybervision 2001 : memory, reset, the frame, Q.
//      Date :      17th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      $0000-$07FF RAM ; $0800-$0FFF RAM, the screen (cvvideo) ; $8000-$83FF the ROM. The
//      rest reads $FF and ignores writes : whether the RAM and ROM are mirrored isn't known
//      (plan, section 3.7), and $FF is Emma 02's choice.
//
//      At reset the 1802 starts at $0000 with P = 0, and the ROM's first instructions move
//      the PC to $8003. So the ROM is seen at $0000 too, from reset until the first fetch
//      from $8000 or above (plan, section 3.2). How the real machine does it isn't known.
//
//      A frame is a 60th of a second : 5,244.75 machine cycles at 2.51748MHz (the part, and
//      what the last instruction ran over, are carried to the next), run in slices of 64 so
//      the tape's bytes come when they should. The CPU can't tell where the beam is,
//      so the screen is drawn at the frame's end.
//

#include <string.h>
#include <stdio.h>
#include "common_module.h"
#include "cpu1802_module.h"
#include "cv_module.h"
#include "cvvideo_module.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

static uint8_t rom[CV_ROM_SIZE];
static uint8_t ram[CV_RAM_SIZE];
static bool romAtZero;                                                              // From reset, until a fetch from $8000 up.
static uint64_t frameStart;                                                         // The CPU's cycles when this frame began
static uint32_t frames;                                                             // Since the reset
static uint32_t resets;                                                             // Ever
uint64_t cvTimeCPU,cvTimeVideo,cvTimeOther;                                         // Microseconds spent, ever
uint64_t cvCycles;                                                                  // Machine cycles run, ever
static bool motor;                                                                  // Q : the tape's motor

#define SLICE_CYCLES    (64)                                                        // The tape is looked at this often

// *******************************************************************************************
//
//                                  Memory, and the 1802
//
// *******************************************************************************************

/**
 * @brief      Read memory as the CPU sees it.
 */
static inline uint8_t _Read(uint16_t a) {
    if (a >= 0x8000) return (a < 0x8000 + CV_ROM_SIZE) ? rom[a & (CV_ROM_SIZE - 1)] : 0xFF;
    if (romAtZero) return rom[a & (CV_ROM_SIZE - 1)];
    return (a < CV_RAM_SIZE) ? ram[a] : 0xFF;
}

/**
 * @brief      Fetch an instruction's byte : the first from $8000 up ends the ROM at $0000.
 */
static inline uint8_t _Fetch(uint16_t a) {
    if (a >= 0x8000) romAtZero = false;
    return _Read(a);
}

/**
 * @brief      Write memory : RAM only. A write to the screen marks the cell.
 */
static inline void _Write(uint16_t a,uint8_t d) {
    if (a < CV_RAM_SIZE) {
        ram[a] = d;
        if (a >= 0x0800) CVVideoWritten(a - 0x0800);
    }
}


/**
 * @brief      OUT : port 4 is the speaker, timed to the machine cycle since the frame began.
 */
static inline void _Output(int port,uint8_t data,uint64_t now) {
    if (port == 4) CVSoundOut(data,(uint32_t)(now - frameStart));
    CVOutput(port,data);
}

/**
 * @brief      Q has changed : it is the tape's motor (the ROM's SEQ and REQ).
 */
static void _SetQ(bool q) {
    if (q != motor) CVTapeMotor(q);
    motor = q;
}

#define CPU_READ(a)             _Read(a)
#define CPU_WRITE(a,d)          _Write(a,d)
#define CPU_FETCH(a)            _Fetch(a)
#define CPU_INPUT(p)            CVInput(p)
#define CPU_OUTPUT(p,d,a)       _Output(p,d,s->totalCycles + done)
#define CPU_SETQ(q)             _SetQ(q)
#define CPU_EFTEST(n)           CVIOTestEF(n)

#include "cpu_execute.h"

// *******************************************************************************************
//
//                                      The machine
//
// *******************************************************************************************

#ifdef CPU_DEBUGGER
/**
 * @brief      The debugger's lines for the machine : the motor, the flags, and where the tape is.
 */
static void _DebugInfo(int item,const char **name,char *value) {
    static const char *names[] = { "MOTOR","ROM@0","KEY","BYTE","TAPE","OF" };
    *name = names[item];
    if (item == 0) sprintf(value," %s",motor ? "on" : "off");
    if (item == 1) sprintf(value," %s",romAtZero ? "yes" : "no");
    if (item == 2) sprintf(value," %s",(cpu1802.ef & CPU_EF3) ? "yes" : "no");
    if (item == 3) sprintf(value," %s",(cpu1802.ef & CPU_EF2) ? "yes" : "no");
    if (item == 4) sprintf(value," %u",(unsigned)CVTapeNext());
    if (item == 5) sprintf(value," %u",(unsigned)CVTapeCount());
}
#endif

void CVSetROM(const uint8_t *image) { memcpy(rom,image,CV_ROM_SIZE); }

/**
 * @brief      Start the machine. CVSetROM() goes first.
 */
void CVInitialise(void) {
    CVVideoInitialise(ram + 0x0800);
    CVSoundInitialise();
    #ifdef CPU_DEBUGGER
    static const DBGMACHINE machine = { CVRead,CPURun,CPUStep,CVReset,_DebugInfo };
    DBGSetMachine(&machine);
    #endif
    CVReset();
}

/**
 * @brief      Reset, as at power on : the RAM cleared, the ROM at $0000 again.
 */
void CVReset(void) {
    memset(ram,0,sizeof(ram));
    romAtZero = true;
    motor = false;
    frames = 0;frameStart = 0;resets++;
    CVIOReset();
    CPUReset();
    CVVideoRedraw();
}

/**
 * @brief      Run the CPU to a time. It can take several goes, as the debugger may stop it.
 *
 * @return     false if it was reset on the way, or it is all being closed.
 */
static bool _RunTo(uint64_t until) {
    const uint32_t before = resets;
    while (cpu1802.totalCycles < until) {
        #ifdef CPU_DEBUGGER
        DBGExecute(until);
        #else
        CPURun(until);
        #endif
        if (resets != before || !COMAppRunning()) return false;
    }
    return true;
}

/**
 * @brief      Run a frame : a 60th of a second, then the screen.
 *
 * @param[in]  draw  Whether to draw it (what isn't drawn now is with the next that is)
 */
void CVRunFrame(bool draw) {
    #ifdef CPU_DEBUGGER
    DBGNewFrame();
    #endif
    static int due = 0;                                                             // Owed, in 60ths of a cycle
    const uint64_t start = COMClockMicroseconds();
    frames++;
    CVIOUpdateFlags();
    CVTapeWavStep();                                                                // A .wav in the deck : decode some more
    const uint32_t tapeFrom = CVTapePositionCycles();
    due += CV_CLOCK_HZ / 8;
    const int frameCycles = due / CV_FRAME_RATE;
    int done = 0;
    frameStart = cpu1802.totalCycles;
    const uint64_t a = COMClockMicroseconds();
    while (done < frameCycles) {                                                    // In slices, for the tape's bytes
        const uint64_t before = cpu1802.totalCycles;
        const int slice = (frameCycles - done < SLICE_CYCLES) ? frameCycles - done : SLICE_CYCLES;
        if (!_RunTo(before + slice)) { due = 0;return; }
        const int n = (int)(cpu1802.totalCycles - before);
        CVTapeRun(n);
        done += n;
    }
    const uint64_t b = COMClockMicroseconds();
    cvCycles += done;
    due -= done * CV_FRAME_RATE;                                                    // What is left (or was overrun)
    CVSoundEndFrame(done,tapeFrom,CVTapePositionCycles());
    const uint64_t c = COMClockMicroseconds();
    if (draw) CVVideoEndFrame();
    const uint64_t d = COMClockMicroseconds();
    cvTimeCPU += b - a;cvTimeVideo += d - c;cvTimeOther += (a - start) + (c - b);
}

uint32_t CVGetFrameCount(void) { return frames; }

/**
 * @brief      Memory as the CPU sees it.
 */
uint8_t CVRead(uint16_t address) {
    return _Read(address);
}

void CVWrite(uint16_t address,uint8_t data) {
    _Write(address,data);
}

uint8_t *CVGetRAM(void) {
    return ram;
}

/**
 * @brief      The tape's motor : Q.
 */
bool CVMotor(void) {
    return motor;
}

/**
 * @brief      The ROM's loader waiting for a tape byte (its BN2 at $80D0, the motor on).
 */
bool CVIsWaitingForTape(void) {
    return motor && !romAtZero && CPU_PC == 0x80D0;
}

/**
 * @brief      The ROM waiting for a key (its BN3 at $812B).
 */
bool CVIsWaitingForKey(void) {
    return !romAtZero && CPU_PC == 0x812B;
}
