// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cv_module.h
//      Purpose :   The Cybervision 2001 : the machine.
//      Date :      17th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "storage_module.h"

#define CV_ROM_SIZE         (1024)
#define CV_RAM_SIZE         (0x1000)                                                // $0000-$0FFF, the screen included
#define CV_CLOCK_HZ         (2517480)                                               // The CPU's clock (Emma 02's figure)
#define CV_FRAME_RATE       (60)                                                    // NTSC
#define CV_FRAME_CYCLES     (CV_CLOCK_HZ / 8 / CV_FRAME_RATE)                       // Machine cycles a frame : 5,244 (and 3/4 : cv_machine.c)

//
//      The machine (cv_machine.c)
//
void CVSetROM(const uint8_t *rom);                                                  // Give it the 1K ROM, before :
void CVInitialise(void);
void CVReset(void);                                                                 // As at power on : RAM cleared
void CVRunFrame(bool draw);                                                         // A 60th of a second
uint32_t CVGetFrameCount(void);                                                     // Since the reset
uint8_t CVRead(uint16_t address);                                                   // As the CPU sees it
void CVWrite(uint16_t address,uint8_t data);
uint8_t *CVGetRAM(void);
bool CVMotor(void);                                                                 // The tape's motor (Q)
bool CVIsWaitingForTape(void);                                                      // The ROM's loader, waiting for a byte
bool CVIsWaitingForKey(void);                                                       // The ROM, waiting for a key

//
//      The I/O (cv_io.c)
//
void CVIOReset(void);
uint8_t CVInput(int port);                                                          // INP 1-7
void CVOutput(int port,uint8_t data);                                               // OUT 1-7
void CVIOUpdateFlags(void);                                                         // The EF lines from the parts
void CVIOTestEF(int n);                                                             // A program tests EF n (logged)

//
//      The tape deck (cv_tape.c)
//
bool CVTapeInsert(const char *name);                                                // A .cvt : false if it can't be
void CVTapeEject(void);
void CVTapeRewind(void);
void CVTapeSetFast(bool on);                                                        // Fast (the default) or real time
bool CVTapeIsFast(void);
void CVTapeMotor(bool on);                                                          // Q has changed
void CVTapeRun(int cycles);                                                         // The deck moves on, if the motor runs
uint8_t CVTapeRead(void);                                                           // INP 2 : EF2 cleared
const char *CVTapeName(void);                                                       // "" if empty
uint32_t CVTapeCount(void);                                                         // Its bytes
uint32_t CVTapeNext(void);                                                          // The next byte to come
uint32_t CVTapePositionMs(void);
uint32_t CVTapeLengthMs(void);
bool CVTapeIsTurning(void);                                                         // The motor on, bytes to come
bool CVTapeIsLoading(void);                                                         // Fast, the motor on, bytes to come
void CVTapeWind(int step);                                                          // To the next block (1), or back (-1)
uint32_t CVTapeLost(void);                                                          // Bytes not read in time (real time)
bool CVTapeKey(const char *key,char *value,int size);                               // A header line
uint32_t CVTapePositionCycles(void);                                                // Where the deck is (machine cycles)
void CVTapeAppendByte(uint8_t value,uint32_t endUs);                                // A byte decoded from a .wav

//
//      A .wav in the deck, decoded as it plays (cv_tapewav.c)
//
bool CVTapeWavStart(const char *name);
void CVTapeWavStop(void);
void CVTapeWavStep(void);                                                           // Each frame : decode some more
bool CVTapeWavIsDecoding(void);
int CVTapeWavChannels(void);

//
//      .wav files (cv_wav.c)
//
typedef struct {
    int32_t handle;
    uint32_t rate,channels,bits,frameSize;
    uint32_t dataStart,frames,position;                                             // Position : the next sample frame
} CVWAV;
bool CVWavOpen(CVWAV *w,const char *name);
void CVWavClose(CVWAV *w);
void CVWavSeek(CVWAV *w,uint32_t frame);
int CVWavReadChannel(CVWAV *w,int16_t *out,int count,int channel);                  // 0 left, 1 right
int CVWavRead(CVWAV *w,int16_t *out,int count);                                     // The left channel

//
//      The sound (cv_sound.c)
//
void CVSoundInitialise(void);
void CVSoundReset(void);
void CVSoundOut(uint8_t data,uint32_t cycle);                                       // OUT 4, at a cycle of the frame
void CVSoundEndFrame(uint32_t cycles,uint32_t tapeFrom,uint32_t tapeTo);
void CVSoundSetVoice(const char *tapeName);                                         // The recording its header names
void CVSoundClear(void);                                                            // Drop what hasn't been played
bool CVRecordSound(const char *name);                                               // To a .wav (the PC)
void CVRecordSoundEnd(void);

//
//      The keypads (cv_keypad.c)
//
void CVKeypadReset(void);
uint8_t CVKeypadRead(void);                                                         // INP 1 : the latch ; EF3 cleared
void CVKeypadUpdate(void);                                                          // Each frame : the PC's keys, gamepads
void CVKeypadPress(uint8_t code);                                                   // Press a code for a frame (control.py)
bool CVKeypadSetKeys(const char *keys);                                             // A tape's own keys : "4=A UP=E", "" the usual
bool CVKeypadSecondPad(void);                                                       // Caps Lock on
bool CVKeypadIsWaiting(void);                                                       // A key latched, not yet read (EF3)
void CVKeypadTested(void);                                                          // The CPU has tested EF3
bool CVKeypadIsWanted(void);                                                        // It did in the last frame
void CVKeyboardWait(void);                                                          // Ignore the keys down now, until they go up
int CVKeypadCode(char c);                                                           // A character's key code, -1 none

//
//      Typing (cv_type.c)
//
bool CVTypeText(const uint8_t *text,int count);                                     // false : a character has no key
bool CVTypeBoot(const char *text);                                                  // Keys for the program, as it asks for them
void CVResetAndRun(void);                                                           // And type what starts the tape
bool CVTypeIsBooting(void);
bool CVTypeIsTyping(void);
int CVTypingLeft(void);                                                             // Keys
void CVTypeUpdate(void);                                                            // Each frame
void CVTypeReset(void);

//
//      Running it at the right speed (cv_run.c)
//
#define CV_MAX_SPEED        (16)                                                    // Times real speed ; 0 is flat out
bool CVUpdate(void);                                                                // Run a frame if it is time : true if it did
void CVSetSpeed(int times);                                                         // 1-16 ; 0 flat out
int CVGetSpeed(void);
void CVPause(bool on);
bool CVIsPaused(void);
void CVRunFrames(uint32_t frames);                                                  // Run them, then pause
uint32_t CVFramesLeft(void);
uint32_t CVGetFramesDrawn(void);                                                    // Ever
void CVDrawNextFrame(void);                                                         // Whatever the speed (a screenshot)
bool CVIsRunningFast(void);                                                         // Flat out : chosen, F11, or loading a tape
void CVStartClock(void);                                                            // Time starts again from now
const char *CVBuildCommit(void);

extern uint64_t cvTimeCPU,cvTimeVideo,cvTimeOther;                                  // Microseconds spent, ever
extern uint64_t cvCycles;                                                           // Machine cycles run, ever
