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
#include "cpu_module.h"
#include "cv_module.h"
#include "cvvideo_module.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

static uint8_t rom[CV_ROM_SIZE];
static uint8_t ram[CV_RAM_SIZE];
static bool romAtZero;                                                              // From reset, until a fetch from $8000 up.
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
 * @brief      Q has changed : it is the tape's motor (the ROM's SEQ and REQ).
 */
static uint32_t sliceStart;                                                         // The frame's cycles before this CPUExecute()

/**
 * @brief      OUT : port 4 is the speaker, timed to the machine cycle (the core's own
 *             count, done, so far in this CPUExecute()).
 */
static inline void _Output(int port,uint8_t data,int done) {
    if (port == 4) CVSoundOut(data,sliceStart + done);
    CVOutput(port,data);
}

static void _SetQ(bool q) {
    if (q != motor) CVTapeMotor(q);
    motor = q;
}

#define CPU_READ(a)             _Read(a)
#define CPU_WRITE(a,d)          _Write(a,d)
#define CPU_FETCH(a)            _Fetch(a)
#define CPU_PEEK(a)             _Read(a)
#define CPU_INPUT(p)            CVInput(p)
#define CPU_OUTPUT(p,d,a)       _Output(p,d,done)                                   // done : the core's cycles so far, this call
#define CPU_SETQ(q)             _SetQ(q)
#define CPU_EFTEST(n)           CVIOTestEF(n)

#include "cpu_execute.h"

// *******************************************************************************************
//
//                                      The machine
//
// *******************************************************************************************

/**
 * @brief      Start the machine.
 *
 * @param[in]  romImage  The 1K ROM
 * @param[in]  romSize   Its size, which must be 1024
 *
 * @return     false if the ROM is the wrong size.
 */
bool CVInitialise(const uint8_t *romImage,uint32_t romSize) {
    if (romSize != CV_ROM_SIZE) return false;
    memcpy(rom,romImage,CV_ROM_SIZE);
    CVVideoInitialise(ram + 0x0800);
    CVSoundInitialise();
    #ifdef CPU_DEBUGGER
    DBGSetReset(CVReset);                                                           // F1
    DBGSetInfo(CVInfo);
    #endif
    CVReset();
    return true;
}

/**
 * @brief      Reset, as at power on : the RAM cleared, the ROM at $0000 again.
 */
void CVReset(void) {
    memset(ram,0,sizeof(ram));
    romAtZero = true;
    motor = false;
    CVIOReset();
    CPUReset();
    CVVideoRedraw();
}

/**
 * @brief      Run a frame : a 60th of a second, then the screen.
 */
void CVRunFrame(void) {
    CVIOUpdateFlags();
    CVTapeWavStep();                                                                // A .wav in the deck : decode some more
    uint32_t tapeFrom = CVTapePositionCycles();
    static int due = 0;                                                             // Owed, in 60ths of a cycle
    due += CV_CLOCK_HZ / 8;
    int frameCycles = due / CV_FRAME_RATE;
    int done = 0;
    while (done < frameCycles) {                                                // In slices, for the tape's bytes
        sliceStart = done;
        int n = CPUExecute(frameCycles - done < SLICE_CYCLES ? frameCycles - done : SLICE_CYCLES);
        CVTapeRun(n);
        done += n;
        #ifdef CPU_DEBUGGER
        if (DBGIsShowing()) break;
        #endif
        if (n <= 0) break;
    }
    due -= done * CV_FRAME_RATE;                                                    // What is left (or was overrun)
    if (due > CV_FRAME_RATE) due = 0;                                               // (The debugger stopped it : forget it.)
    CVSoundEndFrame(done,tapeFrom,CVTapePositionCycles());
    #ifdef CPU_DEBUGGER
    if (DBGIsShowing()) { CVVideoRedraw();return; }                                 // The debugger has the screen.
    #endif
    CVVideoEndFrame();
}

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

/**
 * @brief      A line for the debugger, under the registers.
 */
const char *CVInfo(void) {
    static char info[48];
    if (romAtZero) return "ROM at 0";
    if (CVTapeCount() == 0) return motor ? "Motor on" : "";
    snprintf(info,sizeof(info),"%s tape %u/%u",motor ? "Motor on," : "Tape",(unsigned)CVTapeNext(),(unsigned)CVTapeCount());
    return info;
}
