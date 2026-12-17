// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cv_tapewav.c
//      Purpose :   A .wav put straight in the deck : its bytes decoded while it plays.
//      Date :      17th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The same decoding as source/scripts/cvtape.py (documents/tapeformat.md), done a
//      piece at a time, each frame, so the board can do it in the background : the deck
//      offers each byte as it is found, and waits if the CPU gets ahead of the decoding.
//
//      Two passes over the data channel (the right of a stereo recording, else the only
//      one). The first finds its average and its level (the 99th percentile of how far
//      it swings). The second : a Schmitt trigger whose threshold is 30% of the peak over
//      the nearest 2.5ms, but never under 6% of the level ; the time between crossings
//      sorted into short (under 190us : half a cycle of 3934Hz) and long (190-400us :
//      1967Hz) ; four shorts a 0, two longs a 1 ; then a start bit 1, 8 bits highest
//      first, a stop bit 0 make a byte.
//

#include <string.h>
#include <stdlib.h>
#include "common_module.h"
#include "storage_module.h"
#include "cv_module.h"

#ifdef ESP_PLATFORM
#define BUDGET          (20000)                                                     // Samples a frame : the board (80K read)
#else
#define BUDGET          (4000000)                                                   // The PC : all at once, near enough
#endif
#define BINS            (1024)                                                      // The level's histogram, of |x| / 32
#define SHORT_MAX_US    (190)
#define LONG_MAX_US     (400)
#define MAX_BLOCK       (64)                                                        // Samples in half a millisecond, at most

static bool decoding;
static CVWAV wav;
static int channel,pass;
static uint32_t histogram[BINS];
static int64_t sum;
static int32_t mean,level;
static int blockSize;                                                               // Half a millisecond of samples
static int16_t blocks[5][MAX_BLOCK];                                                // The last five, for the envelope
static int32_t peaks[5];
static int blocksRead;                                                              // Blocks of the second pass read
static uint32_t sampleIndex;                                                        // The first sample of the block worked on
static int side;                                                                    // The trigger : 1 high, -1 low, 0 neither yet
static uint32_t lastEdge;                                                           // When it last crossed (us)
static bool crossed;                                                                // It has crossed once
static uint32_t lengths[4],lengthEnds[4];                                           // Half cycles waiting to make a bit
static int lengthCount;
static int8_t bits[10];                                                             // Bits waiting to make a byte : -1 bad
static uint32_t bitEnds[10];
static int bitCount;

/**
 * @brief      Start decoding a .wav.
 *
 * @return     false if it can't be read.
 */
bool CVTapeWavStart(const char *name) {
    CVTapeWavStop();
    if (!CVWavOpen(&wav,name)) return false;
    channel = (wav.channels == 2) ? 1 : 0;
    pass = 1;
    memset(histogram,0,sizeof(histogram));
    sum = 0;
    blockSize = wav.rate / 2000;
    if (blockSize < 1) blockSize = 1;
    if (blockSize > MAX_BLOCK) blockSize = MAX_BLOCK;
    decoding = true;
    return true;
}

void CVTapeWavStop(void) {
    if (decoding) CVWavClose(&wav);
    decoding = false;
}

int CVTapeWavChannels(void) {
    return wav.channels;
}

bool CVTapeWavIsDecoding(void) {
    return decoding;
}

/**
 * @brief      The bits so far : a byte if they make one (a start bit 1, then 8 good bits
 *             and a stop bit), else move on one.
 */
static void _Framing(bool flush) {
    while (bitCount >= 10 || (flush && bitCount > 0)) {
        if (bitCount < 10) { bitCount = 0;return; }
        bool good = bits[0] == 1;
        for (int i = 1;i < 10 && good;i++) good = bits[i] >= 0;
        int used = 1;
        if (good) {
            uint8_t value = 0;
            for (int i = 1;i <= 8;i++) value = (value << 1) | bits[i];
            CVTapeAppendByte(value,bitEnds[9]);
            used = 10;
        }
        memmove(bits,bits + used,(bitCount - used) * sizeof(bits[0]));
        memmove(bitEnds,bitEnds + used,(bitCount - used) * sizeof(bitEnds[0]));
        bitCount -= used;
    }
}

static void _Bit(int bit,uint32_t end) {
    bits[bitCount] = bit;bitEnds[bitCount++] = end;
    _Framing(false);
}

/**
 * @brief      The half cycles so far : a bit if they make one, else a bad bit.
 */
static void _HalfCycles(bool flush) {
    while (lengthCount > 0) {
        uint32_t v = lengths[0];
        int used = 1,bit = -1;
        if (v <= SHORT_MAX_US) {
            if (lengthCount < 4) { if (!flush) return; }
            else if (lengths[1] <= SHORT_MAX_US && lengths[2] <= SHORT_MAX_US && lengths[3] <= SHORT_MAX_US) { bit = 0;used = 4; }
        } else if (v <= LONG_MAX_US) {
            if (lengthCount < 2) { if (!flush) return; }
            else if (lengths[1] > SHORT_MAX_US && lengths[1] <= LONG_MAX_US) { bit = 1;used = 2; }
        }
        _Bit(bit,lengthEnds[used - 1]);
        memmove(lengths,lengths + used,(lengthCount - used) * sizeof(uint32_t));
        memmove(lengthEnds,lengthEnds + used,(lengthCount - used) * sizeof(uint32_t));
        lengthCount -= used;
    }
}

/**
 * @brief      The trigger has crossed, at a time.
 */
static void _Edge(uint32_t us) {
    if (crossed) {
        if (lengthCount == 4) _HalfCycles(true);                                    // (Can't happen : 4 always decide.)
        lengths[lengthCount] = us - lastEdge;lengthEnds[lengthCount++] = us;
        _HalfCycles(false);
    }
    lastEdge = us;crossed = true;
}

/**
 * @brief      Work through the block two before the newest, with the envelope from the
 *             two either side of it.
 */
static void _Block(int which,uint32_t first) {
    int32_t env = 0;
    for (int i = 0;i < 5;i++) if (peaks[i] > env) env = peaks[i];
    int32_t threshold = env * 3 / 10;
    if (threshold < level * 6 / 100) threshold = level * 6 / 100;
    for (int i = 0;i < blockSize;i++) {
        int32_t x = blocks[which][i] - mean;
        int now = (x > threshold) ? 1 : ((x < -threshold) ? -1 : 0);
        if (now != 0 && now != side) {
            if (side != 0) _Edge((uint32_t)((uint64_t)(first + i) * 1000000 / wav.rate));
            side = now;
        }
    }
}

/**
 * @brief      Decode some more : called each frame.
 */
void CVTapeWavStep(void) {
    static int16_t chunk[4096];
    if (!decoding) return;
    int budget = BUDGET;
    while (budget > 0 && decoding) {
        if (pass == 1) {                                                            // The level
            int n = CVWavReadChannel(&wav,chunk,4096,channel);
            for (int i = 0;i < n;i++) {
                sum += chunk[i];
                int b = abs(chunk[i]) >> 5;
                histogram[b < BINS ? b : BINS - 1]++;
            }
            budget -= n;
            if (n < 4096) {                                                         // The end : on to the second pass
                mean = wav.frames ? (int32_t)(sum / (int64_t)wav.frames) : 0;
                uint32_t want = wav.frames / 100,above = 0;
                level = 0;
                for (int b = BINS - 1;b >= 0;b--) {
                    above += histogram[b];
                    if (above >= want) { level = b << 5;break; }
                }
                pass = 2;blocksRead = 0;side = 0;lastEdge = 0;crossed = false;
                memset(peaks,0,sizeof(peaks));
                lengthCount = bitCount = 0;
                CVWavSeek(&wav,0);
            }
        } else {                                                                    // The bytes
            int k = blocksRead % 5;
            int n = CVWavReadChannel(&wav,blocks[k],blockSize,channel);
            for (int i = n;i < blockSize;i++) blocks[k][i] = (int16_t)mean;
            int32_t peak = 0;
            for (int i = 0;i < n;i++) { int32_t v = abs(blocks[k][i] - mean);if (v > peak) peak = v; }
            peaks[k] = peak;
            blocksRead++;
            budget -= blockSize;
            if (blocksRead >= 3) _Block((blocksRead - 3) % 5,(blocksRead - 3) * blockSize);
            if (n < blockSize) {                                                    // The end
                for (int extra = 2;extra > 0;extra--) {
                    peaks[blocksRead % 5] = 0;
                    blocksRead++;
                    _Block((blocksRead - 3) % 5,(blocksRead - 3) * blockSize);
                }
                _HalfCycles(true);
                _Framing(true);
                LOG("Tape : decoded, %u bytes",(unsigned)CVTapeCount());
                CVTapeWavStop();
            }
        }
    }
}
