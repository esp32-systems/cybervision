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
bool CVInitialise(const uint8_t *rom,uint32_t romSize);                             // false if the ROM is wrong
void CVReset(void);                                                                 // As at power on : RAM cleared
void CVRunFrame(void);                                                              // A 60th of a second
uint8_t CVRead(uint16_t address);                                                   // As the CPU sees it
void CVWrite(uint16_t address,uint8_t data);
uint8_t *CVGetRAM(void);
bool CVMotor(void);                                                                 // The tape's motor (Q)
bool CVIsWaitingForTape(void);                                                      // The ROM's loader, waiting for a byte
bool CVIsWaitingForKey(void);                                                       // The ROM, waiting for a key
const char *CVInfo(void);                                                           // A line for the debugger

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
bool CVWavWrite(const char *name,const int16_t *samples,uint32_t count,uint32_t rate);  // Mono, 16 bit

//
//      The sound (cv_sound.c)
//
void CVSoundInitialise(void);
void CVSoundReset(void);
void CVSoundOut(uint8_t data,uint32_t cycle);                                       // OUT 4, at a cycle of the frame
void CVSoundEndFrame(uint32_t cycles,uint32_t tapeFrom,uint32_t tapeTo);
void CVSoundSetVoice(const char *tapeName);                                         // The recording its header names
bool CVSoundRecord(const char *name,int seconds);                                   // The next seconds, into a .wav
bool CVSoundIsRecording(void);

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
int CVKeypadCode(char c);                                                           // A character's key code, -1 none

//
//      Typing (cv_type.c)
//
bool CVTypeText(const uint8_t *text,int count);                                     // false : a character has no key
bool CVTypeBoot(const char *text);                                                  // Keys for the program, as it asks for them
bool CVTypeIsBooting(void);
bool CVTypeIsTyping(void);
void CVTypeUpdate(void);                                                            // Each frame
void CVTypeReset(void);

//
//      The settings (cv_config.c), kept in cv.cfg
//
typedef enum { CV_SPEED_1,CV_SPEED_2,CV_SPEED_8,CV_SPEED_UNLIMITED,CV_SPEEDS } CVSPEED;
typedef struct {
    CVSPEED speed;
    bool realTime;                                                                  // The tape : real time, not fast
    char tape[FS_MAXFILENAMESIZE+1];                                                // In the deck : "" empty
} CVCONFIG;
extern CVCONFIG cvConfig;
bool CVConfigLoad(void);                                                            // false : there is no cv.cfg
bool CVConfigSave(void);
int CVSpeedFromName(const char *name);                                              // -1 if it isn't one
int CVSpeedFrames(CVSPEED speed);                                                   // Frames in a 60th of a second : 0 flat out

//
//      The tape menu, and the popup (cv_tapemenu.c)
//
bool CVTapeMenuUpdate(void);                                                        // true if open : the machine stops
