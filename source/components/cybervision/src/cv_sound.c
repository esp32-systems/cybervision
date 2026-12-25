// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cv_sound.c
//      Purpose :   The sound : the speaker bit (OUT 4, bit 0) and, in real time, the tape's
//                  voice, made into samples a frame at a time.
//      Date :      17th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The programs make sound by writing bytes to OUT 4 : bit 0 is the speaker (EMMA ;
//      Escape's and Sub-Chase's note routine at $056F counts a byte down from $FF to 0
//      through OUT 4, so bit 0 is a square wave, its half period 14 + 4n machine cycles for
//      a note byte n). Each change of the bit is kept with the machine cycle it happened at,
//      and at the end of the frame the frame's samples are made from them : each sample is
//      how much of its time the bit was 1, so pitches come out right whatever the rate.
//      A high pass filter takes off the level the bit is left at, as the television's
//      speaker would.
//
//      The voice : in real time, with the motor on, the left channel of the recording the
//      tape's header names (voice: Escape.wav) is played from where the deck is (cv_tape.c
//      says how far it moved in the frame). The recording is looked for beside the .cvt,
//      then in a "wav" directory beside it. Fast mode has no voice : the tape isn't
//      played, only its bytes.
//
//      The samples go into a ring, which the sound task (another core on the board, SDL's
//      thread on the PC) takes them from. If it runs dry, the last sample is held ; if more
//      than 50ms is waiting (the emulation running a little fast), a frame's samples are
//      dropped, so the sound never lags the picture by more than that.
//
//      -wav records what is made into a .wav on the PC, whatever the speed, for testing.
//

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "common_module.h"
#include "storage_module.h"
#include "sound_module.h"
#include "cpu1802_module.h"
#include "cv_module.h"

#define RING_SIZE       (16384)                                                     // Samples : about a third of a second
#define MAX_EDGES       (4096)                                                      // Changes of the bit in a frame
#define MAX_FRAME       (1024)                                                      // Samples in a frame (800 at 48kHz)
#define SPEAKER_LEVEL   (6000)                                                      // The bit's swing
#define VOICE_LEVEL     (2)                                                         // The voice, as a fraction : 1 / this
#define MAX_WAITING     (2400)                                                      // Samples waiting : 50ms, at most

static int16_t ring[RING_SIZE];
static volatile uint32_t ringIn,ringOut;                                            // Written by the CPU's side ; the sound's
static int16_t lastSample;

static uint32_t edgeCycle[MAX_EDGES];                                               // The bit's changes this frame
static uint8_t edgeLevel[MAX_EDGES];
static int edgeCount;
static uint8_t level,frameStartLevel;                                               // The bit now ; at the frame's start
static int32_t frame[MAX_FRAME];                                                    // The frame's samples, made here
static uint32_t sampleRate;
static uint32_t fraction;                                                           // Samples a frame : rate / 60, with this left over
static int32_t filterIn,filterOut;                                                  // The high pass filter

static FILE *recording = NULL;                                                      // -wav
static uint32_t recorded;                                                           // Samples in it

// *******************************************************************************************
//
//                                      The voice
//
// *******************************************************************************************

static CVWAV voice;                                                                 // The recording, if one is open
static bool voiceOpen;
static uint32_t voiceNext;                                                          // Its next sample frame, if read in order

/**
 * @brief      Open the recording the tape's header names, if there is one.
 *
 * @param[in]  tapeName  The .cvt's name
 */
void CVSoundSetVoice(const char *tapeName) {
    if (voiceOpen) { CVWavClose(&voice);voiceOpen = false; }
    char name[FS_MAXFILENAMESIZE+1],path[FS_MAXFILENAMESIZE+1];
    if (!CVTapeKey("voice",name,sizeof(name))) return;
    if (strchr(name,'/') != NULL) return;                                           // A plain name, beside the tape
    strncpy(path,tapeName,sizeof(path) - 1);path[sizeof(path) - 1] = '\0';
    char *slash = strrchr(path,'/');
    int base = (slash == NULL) ? 0 : (int)(slash - path) + 1;
    const char *tries[] = { "","wav/" };
    for (int i = 0;i < 2 && !voiceOpen;i++) {
        snprintf(path + base,sizeof(path) - base,"%s%s",tries[i],name);
        voiceOpen = CVWavOpen(&voice,path);
    }
    if (voiceOpen) LOG("Tape voice : %s",path); else LOG("Tape voice : %s not found",name);
    voiceNext = 0xFFFFFFFF;
}

/**
 * @brief      Add the voice for this frame : the recording from the deck's position at the
 *             frame's start to its end, stretched or squeezed to the frame's samples.
 *
 * @param[in]  from     The deck's position at the frame's start (machine cycles)
 * @param[in]  to       And at its end : the same if it didn't move
 * @param[in]  samples  The frame's samples
 */
static void _MixVoice(uint32_t from,uint32_t to,int samples) {
    static int16_t buffer[MAX_FRAME * 2 + 8];
    if (!voiceOpen || to <= from) return;
    uint64_t start = (uint64_t)from * voice.rate / (CV_CLOCK_HZ / 8);               // In the recording's sample frames
    uint64_t end = (uint64_t)to * voice.rate / (CV_CLOCK_HZ / 8);
    uint32_t n = (uint32_t)(end - start);
    if (n == 0) return;
    if (n > MAX_FRAME * 2) n = MAX_FRAME * 2;                                       // (More than twice the speed : skip.)
    if (start != voiceNext) CVWavSeek(&voice,(uint32_t)start);
    int got = CVWavRead(&voice,buffer,n);                                           // The left channel
    voiceNext = (uint32_t)start + n;
    if (got <= 0) return;
    for (int i = 0;i < samples;i++) {                                               // Linear interpolation
        uint32_t p = (uint32_t)((uint64_t)i * got * 256 / samples);
        uint32_t k = p >> 8,f = p & 255;
        int32_t a = buffer[k],b = (k + 1 < (uint32_t)got) ? buffer[k + 1] : a;
        frame[i] += ((a * (256 - (int32_t)f) + b * (int32_t)f) >> 8) / VOICE_LEVEL;
    }
}

// *******************************************************************************************
//
//                                      The speaker
//
// *******************************************************************************************

/**
 * @brief      The sound task wants samples : from the ring, stereo, the same in both.
 */
static void _Source(int16_t *stereo,int frames) {
    for (int i = 0;i < frames;i++) {
        if (ringOut != ringIn) {
            lastSample = ring[ringOut];
            ringOut = (ringOut + 1) & (RING_SIZE - 1);
        }
        stereo[i * 2] = stereo[i * 2 + 1] = lastSample;
    }
}

/**
 * @brief      Start the sound : silent.
 */
void CVSoundInitialise(void) {
    sampleRate = SNDGetSampleFrequency();
    CVSoundReset();
    SNDSetSource(_Source);
}

/**
 * @brief      Reset : the bit 0, nothing waiting.
 */
void CVSoundReset(void) {
    level = frameStartLevel = 0;
    edgeCount = 0;
    filterIn = filterOut = 0;
}

/**
 * @brief      OUT 4 : bit 0 is the speaker.
 *
 * @param[in]  data   The byte
 * @param[in]  cycle  The machine cycle in the frame it happened at
 */
void CVSoundOut(uint8_t data,uint32_t cycle) {
    uint8_t bit = data & 1;
    if (bit == level) return;
    level = bit;
    if (edgeCount < MAX_EDGES) {
        edgeCycle[edgeCount] = cycle;edgeLevel[edgeCount++] = bit;
    }
}

/**
 * @brief      The frame has run : make its samples, and put them in the ring.
 *
 * @param[in]  cycles     The machine cycles it ran
 * @param[in]  tapeFrom   The deck's position at its start (machine cycles)
 * @param[in]  tapeTo     And at its end
 */
void CVSoundEndFrame(uint32_t cycles,uint32_t tapeFrom,uint32_t tapeTo) {
    fraction += sampleRate;                                                         // Samples this frame
    int samples = fraction / CV_FRAME_RATE;
    fraction -= samples * CV_FRAME_RATE;
    if (samples > MAX_FRAME) samples = MAX_FRAME;
    if (cycles == 0) cycles = 1;
    //
    //      The speaker : each sample, the part of its time the bit was 1. A sample spans
    //      cycles x [i, i + 1) in units of a cycle / samples.
    //
    memset(frame,0,sizeof(int32_t) * samples);
    uint64_t span = cycles;                                                         // A sample, in those units
    uint64_t at = 0;
    uint8_t bit = frameStartLevel;
    for (int e = 0;e <= edgeCount;e++) {
        uint64_t until = (e < edgeCount ? (uint64_t)(edgeCycle[e] < cycles ? edgeCycle[e] : cycles) : cycles) * samples;
        if (bit && until > at) {                                                    // [at, until) is 1
            uint64_t p = at;
            while (p < until) {
                uint32_t s = (uint32_t)(p / span);
                uint64_t stop = (uint64_t)(s + 1) * span;
                if (stop > until) stop = until;
                frame[s] += (int32_t)((stop - p) * (2 * SPEAKER_LEVEL) / span);
                p = stop;
            }
        }
        if (until > at) at = until;
        if (e < edgeCount) bit = edgeLevel[e];
    }
    frameStartLevel = level;
    edgeCount = 0;
    for (int i = 0;i < samples;i++) {                                               // The high pass filter : no level left
        int32_t x = frame[i];
        filterOut = x - filterIn + (filterOut * 255) / 256;
        filterIn = x;
        frame[i] = filterOut;
    }
    if (!CVTapeIsFast()) _MixVoice(tapeFrom,tapeTo,samples);                       // The voice, in real time
    uint32_t waiting = (ringIn - ringOut) & (RING_SIZE - 1);
    bool keep = waiting < MAX_WAITING;                                              // Too far ahead : this frame is dropped
    for (int i = 0;i < samples;i++) {                                               // Into the ring
        int32_t v = frame[i];
        if (v > 32767) v = 32767;
        if (v < -32768) v = -32768;
        uint32_t next = (ringIn + 1) & (RING_SIZE - 1);
        if (keep && next != ringOut) { ring[ringIn] = (int16_t)v;ringIn = next; }
        if (recording != NULL) { int16_t s = (int16_t)v;fwrite(&s,2,1,recording);recorded++; }
    }
}

void CVSoundClear(void) { ringOut = ringIn; }

/**
 * @brief      Record the sound (whatever the speed), as a .wav, 16 bit mono.
 */
bool CVRecordSound(const char *name) {
    static const uint8_t blank[44];
    recording = fopen(name,"wb");
    if (recording == NULL) { LOG("Can't write %s",name);return false; }
    recorded = 0;
    fwrite(blank,1,sizeof(blank),recording);                                        // (Its header, when it is known)
    return true;
}

void CVRecordSoundEnd(void) {
    if (recording == NULL) return;
    const uint32_t bytes = recorded * 2;
    uint32_t header[11] = { 0x46464952,bytes + 36,0x45564157,0x20746D66,16,0x00010001,sampleRate,sampleRate * 2,0x00100002,0x61746164,bytes };
    fseek(recording,0,SEEK_SET);
    fwrite(header,1,sizeof(header),recording);
    fclose(recording);
    recording = NULL;
}
