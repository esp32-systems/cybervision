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
//      The Cybervision's tape interface gives the CPU whole bytes : EF2 says one has come,
//      INP 2 reads it and clears EF2 (documents/tapeformat.md). The deck holds a .cvt, made
//      by source/scripts/cvtape.py : a header, then blocks of bytes, each with the time
//      (ms from the tape's start) its first byte begins.
//
//      The deck moves only while the motor (Q) is on. Its position is counted in machine
//      cycles. A byte takes 10 bits at 1967 baud, 5.08ms : 1,600 machine cycles. So the
//      n-th byte of a block is there 1,600 x (n + 1) cycles after the block's time.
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
#include "common_module.h"
#include "storage_module.h"
#include "cpu_module.h"
#include "cv_module.h"

#define BYTE_CYCLES     (1600)                                                      // 5.08ms of machine cycles
#define CYCLES_PER_MS   (CV_CLOCK_HZ / 8 / 1000)                                    // 314
#define MAX_TAPE        (256 * 1024)                                                // Biggest .cvt
#define HEADER_SIZE     (2048)
#define COAST_CYCLES    (100 * CYCLES_PER_MS)                                       // The tape runs on, the motor off

static uint8_t *bytes;                                                              // The tape's bytes, in order
static uint32_t *arrives;                                                           // When each is there (cycles)
static uint32_t count;                                                              // How many
static uint32_t next;                                                               // The next to come
static uint32_t position;                                                           // The deck's position (cycles)
static uint8_t latch;                                                               // The byte INP 2 reads
static bool fast = true;
static uint32_t lost;                                                               // Bytes not read in time
static char header[HEADER_SIZE];                                                    // The .cvt's header text
static char tapeName[FS_MAXFILENAMESIZE+1];

/**
 * @brief      Empty the deck.
 */
void CVTapeEject(void) {
    free(bytes);free(arrives);
    bytes = NULL;arrives = NULL;
    count = next = position = lost = 0;
    header[0] = tapeName[0] = '\0';
    CPUSetEF(CPU_EF2,false);
}

/**
 * @brief      Put a .cvt in the deck, at its start.
 *
 * @param[in]  name  On the storage (or, on the PC, a full path)
 *
 * @return     false if it can't be read, or isn't a .cvt : the deck is then empty.
 */
bool CVTapeInsert(const char *name) {
    CVTapeEject();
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
    bytes = malloc(size);arrives = malloc(size * sizeof(uint32_t));
    if (bytes == NULL || arrives == NULL) { free(data);CVTapeEject();return false; }
    uint32_t p = 6 + n;
    while (p + 6 <= (uint32_t)size) {                                               // The blocks
        uint32_t ms = data[p] | (data[p+1] << 8) | (data[p+2] << 16) | ((uint32_t)data[p+3] << 24);
        uint32_t length = data[p+4] | (data[p+5] << 8);
        p += 6;
        for (uint32_t i = 0;i < length && p < (uint32_t)size;i++) {
            bytes[count] = data[p++];
            arrives[count++] = ms * CYCLES_PER_MS + (i + 1) * BYTE_CYCLES;
        }
    }
    free(data);
    strncpy(tapeName,name,FS_MAXFILENAMESIZE);
    LOG("Tape %s : %u bytes, %u.%us",name,(unsigned)count,
        (unsigned)(count ? arrives[count-1] / CYCLES_PER_MS / 1000 : 0),(unsigned)(count ? arrives[count-1] / CYCLES_PER_MS / 100 % 10 : 0));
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
    if (count == 0 || !CVMotor()) return;                                           // Empty, or stopped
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
            if (lost++ == 0) LOG("Tape : a byte not read in time, at %ums",(unsigned)(position / CYCLES_PER_MS));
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
uint32_t CVTapePositionMs(void) {
    return position / CYCLES_PER_MS;
}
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
