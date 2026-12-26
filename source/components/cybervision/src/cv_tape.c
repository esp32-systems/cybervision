// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cv_tape.c
//      Purpose :   The tape deck : a .cvt in it, its bytes to INP 2 and EF2, while Q runs it.
//      Date :      17th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A .wav can go in the deck too : cv_tapewav.c decodes it while it plays, adding its
//      bytes here as it finds them (the CPU waits, if it gets ahead), and its left channel
//      is the voice (if it is stereo).
//
//      The Cybervision's tape interface gives the CPU whole bytes : EF2 says one has come,
//      INP 2 reads it and clears EF2 (documents/tapeformat.md). The deck holds a .cvt, made
//      by source/scripts/cvtape.py : a header, then blocks of bytes, each with the time
//      (ms from the tape's start) its first byte begins.
//
//      The deck moves only while the motor (Q) is on. Its position is counted in machine
//      cycles. A byte takes 5.05ms, 1,590 machine cycles : what Escape's and Sub-Chase's
//      recordings average (10 bits at 1967 baud would be 5.08). So the n-th byte of a block
//      is there 1,590 x (n + 1) cycles after the block's time.
//
//      Real time : each byte comes when the tape reaches it. If the last one wasn't read,
//      it is lost, as on the real machine (counted, and logged once).
//      Fast (the default) : the next byte comes as soon as the last has been read, gaps and
//      all ; the position jumps to it, so that leaving fast mode carries on from there.
//
//      When the motor stops, the tape coasts on for a while : 100ms here (a guess : a deck's
//      capstan and reels don't stop at once). Bytes passing then are lost. Sub-Chase needs
//      it : its program stops the motor one byte into a 9-byte cue block (2A 00 00 A5 x 6),
//      and the rest of it must be gone, or the ROM's loader takes its A5s for a header.
//
//      Reset rewinds the tape (a real deck wouldn't : but it is what one wants, to load it
//      again).
//

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <strings.h>
#include "common_module.h"
#include "storage_module.h"
#include "cpu1802_module.h"
#include "cv_module.h"

#define BYTE_CYCLES     (1590)                                                      // 5.05ms of machine cycles
#define CYCLES_PER_MS   (CV_CLOCK_HZ / 8 / 1000)                                    // 314 (and a bit : only for short times)
#define MAX_TAPE        (256 * 1024)                                                // Biggest .cvt
#define HEADER_SIZE     (2048)
#define COAST_CYCLES    (100 * CYCLES_PER_MS)                                       // The tape runs on, the motor off

static uint8_t *bytes;                                                              // The tape's bytes, in order
static uint32_t *arrives;                                                           // When each is there (cycles)
static uint32_t count;                                                              // How many
static uint32_t capacity;                                                           // Room for
static uint32_t blockMs,blockIndex,lastUs;                                          // The block being added to
static uint32_t next;                                                               // The next to come
static uint32_t position;                                                           // The deck's position (cycles)
static uint8_t latch;                                                               // The byte INP 2 reads
static bool fast = true;
static uint32_t lost;                                                               // Bytes not read in time
static char header[HEADER_SIZE];                                                    // The .cvt's header text
static char tapeName[FS_MAXFILENAMESIZE+1];

/**
 * @brief      Times from the tape's start, ms to machine cycles and back : exactly, as they
 *             are compared with the voice's over minutes.
 */
static uint32_t _Cycles(uint32_t ms) {
    return (uint32_t)((uint64_t)ms * (CV_CLOCK_HZ / 8) / 1000);
}
static uint32_t _Ms(uint32_t cycles) {
    return (uint32_t)((uint64_t)cycles * 1000 / (CV_CLOCK_HZ / 8));
}

/**
 * @brief      Empty the deck.
 */
void CVTapeEject(void) {
    free(bytes);free(arrives);
    CVTapeWavStop();
    CVKeypadSetKeys("");                                                            // The tape's own keys go with it.
    bytes = NULL;arrives = NULL;
    count = capacity = next = position = lost = 0;
    header[0] = tapeName[0] = '\0';
    CPUSetEF(CPU_EF2,false);
}

/**
 * @brief      Make room for so many bytes.
 */
static bool _Grow(uint32_t want) {
    if (want <= capacity) return true;
    uint32_t c = capacity * 2;                                                      // Doubling, from 16K
    if (c < want) c = want;
    if (c < 16384) c = 16384;
    uint8_t *b = realloc(bytes,c);
    if (b == NULL) return false;
    bytes = b;
    uint32_t *a = realloc(arrives,c * sizeof(uint32_t));
    if (a == NULL) return false;
    arrives = a;capacity = c;
    return true;
}

/**
 * @brief      A byte decoded from a .wav (cv_tapewav.c) : as cvtape.py, a gap of more than
 *             20ms starts a block, whose time is its first byte's start in ms.
 *
 * @param[in]  value  The byte
 * @param[in]  endUs  When its stop bit ended (us from the recording's start)
 */
void CVTapeAppendByte(uint8_t value,uint32_t endUs) {
    const uint32_t byteUs = 5084;                                                   // 10 bits at 1967 baud
    if (count >= MAX_TAPE || !_Grow(count + 1)) return;
    if (count == 0 || endUs - lastUs > 20000 + byteUs) {
        blockMs = (endUs > byteUs ? endUs - byteUs : 0) / 1000;blockIndex = 0;
    }
    lastUs = endUs;
    bytes[count] = value;
    arrives[count++] = _Cycles(blockMs) + (++blockIndex) * BYTE_CYCLES;
}

/**
 * @brief      Put a .cvt in the deck, at its start.
 *
 * @param[in]  name  On the storage
 *
 * @return     false if it can't be read, or isn't a .cvt : the deck is then empty.
 */
bool CVTapeInsert(const char *name) {
    CVTapeEject();
    int n0 = strlen(name);
    if (n0 > 4 && strcasecmp(name + n0 - 4,".wav") == 0) {                          // A recording : decoded as it plays
        if (!CVTapeWavStart(name)) { LOG("Tape %s : not a .wav this can read",name);return false; }
        const char *base = strrchr(name,'/');base = (base == NULL) ? name : base + 1;
        snprintf(header,sizeof(header),"title: %s\n%s%s\n",base,CVTapeWavChannels() == 2 ? "voice: " : "",CVTapeWavChannels() == 2 ? base : "");
        strncpy(tapeName,name,FS_MAXFILENAMESIZE);
        LOG("Tape %s : a recording, decoding it",name);
        CVSoundSetVoice(name);
        return true;
    }
    int32_t h = FSOpen((char *)name);
    if (h < 0) { LOG("Tape %s : can't open it",name);return false; }
    uint8_t *data = malloc(MAX_TAPE);
    int32_t size = 0,got;
    while (data != NULL && size < MAX_TAPE && (got = FSRead(h,data + size,MAX_TAPE - size)) > 0) size += got;
    FSClose(h);
    if (data == NULL || size < 6 || memcmp(data,"CVT\x1A",4) != 0) {
        LOG("Tape %s : not a .cvt",name);free(data);return false;
    }
    uint32_t n = data[4] | (data[5] << 8);                                          // The header
    if (6 + n > (uint32_t)size) { LOG("Tape %s : cut short",name);free(data);return false; }
    memcpy(header,data + 6,n < HEADER_SIZE - 1 ? n : HEADER_SIZE - 1);
    header[n < HEADER_SIZE - 1 ? n : HEADER_SIZE - 1] = '\0';
    if (!_Grow(size)) { free(data);CVTapeEject();return false; }
    uint32_t p = 6 + n;
    while (p + 6 <= (uint32_t)size) {                                               // The blocks
        uint32_t ms = data[p] | (data[p+1] << 8) | (data[p+2] << 16) | ((uint32_t)data[p+3] << 24);
        uint32_t length = data[p+4] | (data[p+5] << 8);
        p += 6;
        for (uint32_t i = 0;i < length && p < (uint32_t)size;i++) {
            bytes[count] = data[p++];
            arrives[count++] = _Cycles(ms) + (i + 1) * BYTE_CYCLES;
        }
    }
    free(data);
    strncpy(tapeName,name,FS_MAXFILENAMESIZE);
    CVSoundSetVoice(name);
    char keys[256];                                                                 // Its own keys, if it has any
    if (CVTapeKey("keys",keys,sizeof(keys)) && !CVKeypadSetKeys(keys)) LOG("Tape %s : its keys line is wrong",name);
    LOG("Tape %s : %u bytes, %u.%us",name,(unsigned)count,
        (unsigned)(CVTapeLengthMs() / 1000),(unsigned)(CVTapeLengthMs() / 100 % 10));
    return true;
}

/**
 * @brief      Back to the start of the tape.
 */
void CVTapeRewind(void) {
    next = position = lost = 0;
    CPUSetEF(CPU_EF2,false);
}

/**
 * @brief      Is the byte the first of a block : 20ms or more after the one before ?
 */
static bool _StartsBlock(uint32_t n) {
    return n == 0 || arrives[n] - arrives[n-1] > BYTE_CYCLES + 20 * CYCLES_PER_MS;
}

/**
 * @brief      Wind the tape (the tape menu) : forward to the start of the next block, or back
 *             to the start of this one, or of the one before if it is there already.
 *
 * @param[in]  step  1 forward, -1 back
 */
void CVTapeWind(int step) {
    if (count == 0) return;
    if (step > 0) {
        if (next < count) next++;
        while (next < count && !_StartsBlock(next)) next++;
    } else if (next > 0) {
        next--;
        while (!_StartsBlock(next)) next--;
    }
    position = (next < count) ? arrives[next] - BYTE_CYCLES : arrives[count-1];
    CPUSetEF(CPU_EF2,false);
}

/**
 * @brief      Fast mode (the default) or real time.
 */
void CVTapeSetFast(bool on) {
    fast = on;
}
bool CVTapeIsFast(void) {
    return fast;
}

/**
 * @brief      The motor has started or stopped (Q). Stopping, the tape coasts on : the
 *             bytes it passes are lost.
 *
 * @param[in]  on    The motor's new state
 */
void CVTapeMotor(bool on) {
    if (on || count == 0) return;
    if (fast && next > 0 && arrives[next-1] > position) position = arrives[next-1];
    position += COAST_CYCLES;
    while (next < count && arrives[next] <= position) next++;
}

/**
 * @brief      The deck moves on : called with the machine cycles just run.
 *
 * @param[in]  cycles  Machine cycles
 */
void CVTapeRun(int cycles) {
    if (tapeName[0] == '\0' || !CVMotor()) return;                                 // Empty, or stopped
    if (fast) {
        if (next < count && (cpu1802.ef & CPU_EF2) == 0) {                          // Read : the next at once
            latch = bytes[next];
            if (arrives[next] > position) position = arrives[next];
            next++;
            CPUSetEF(CPU_EF2,true);
        }
        return;
    }
    position += cycles;
    while (next < count && arrives[next] <= position) {                             // What the tape has reached
        if (cpu1802.ef & CPU_EF2) {
            if (lost++ == 0) LOG("Tape : a byte not read in time, at %ums",(unsigned)_Ms(position));
        }
        latch = bytes[next++];
        CPUSetEF(CPU_EF2,true);
    }
}

/**
 * @brief      INP 2 : the byte, and EF2 cleared.
 */
uint8_t CVTapeRead(void) {
    CPUSetEF(CPU_EF2,false);
    return latch;
}

/**
 * @brief      What is in the deck.
 */
const char *CVTapeName(void) {
    return tapeName;
}
uint32_t CVTapeCount(void) {
    return count;
}
uint32_t CVTapeNext(void) {
    return next;
}
uint32_t CVTapePositionCycles(void) {
    return position;
}
uint32_t CVTapePositionMs(void) {
    return _Ms(position);
}
uint32_t CVTapeLengthMs(void) {
    return count ? _Ms(arrives[count-1]) : 0;
}

/**
 * @brief      A fast tape is loading : the motor on, and bytes still to come. The machine is
 *             then run flat out.
 */
bool CVTapeIsLoading(void) {
    return fast && CVMotor() && next < count;
}

bool CVTapeIsTurning(void) { return CVMotor() && next < count; }                    // The same, fast or not
uint32_t CVTapeLost(void) {
    return lost;
}

/**
 * @brief      A header line's value.
 *
 * @param[in]  key    The key, as "title"
 * @param      value  Where the value goes
 * @param[in]  size   Its size
 *
 * @return     false if there is no such line.
 */
bool CVTapeKey(const char *key,char *value,int size) {
    int n = strlen(key);
    const char *p = header;
    while (*p != '\0') {
        if (strncmp(p,key,n) == 0 && p[n] == ':') {
            p += n + 1;
            while (*p == ' ') p++;
            int i = 0;
            while (*p != '\0' && *p != '\n' && i < size - 1) value[i++] = *p++;
            value[i] = '\0';
            return true;
        }
        while (*p != '\0' && *p != '\n') p++;
        if (*p == '\n') p++;
    }
    return false;
}
