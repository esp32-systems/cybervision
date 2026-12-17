// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cv_wav.c
//      Purpose :   .wav files : reading a channel of one (the tape's voice, its data), and
//                  writing a mono one (control.py's sound recording).
//      Date :      17th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      PCM only : 8 bit (unsigned) or 16 bit (signed, low byte first), mono or stereo, any
//      rate. The chunks are found by walking them from the RIFF header.
//

#include <string.h>
#include "common_module.h"
#include "storage_module.h"
#include "cv_module.h"

static uint32_t _Long(const uint8_t *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint16_t _Word(const uint8_t *p) { return p[0] | (p[1] << 8); }

/**
 * @brief      Open a .wav for reading.
 *
 * @return     false if it can't be opened, or isn't a PCM .wav this reads.
 */
bool CVWavOpen(CVWAV *w,const char *name) {
    uint8_t buffer[16];
    memset(w,0,sizeof(CVWAV));
    w->handle = FSOpen((char *)name);
    if (w->handle < 0) return false;
    if (FSRead(w->handle,buffer,12) != 12 || memcmp(buffer,"RIFF",4) != 0 || memcmp(buffer + 8,"WAVE",4) != 0) {
        CVWavClose(w);return false;
    }
    uint32_t at = 12;
    bool format = false;
    while (true) {                                                                  // The chunks
        FSSeek(w->handle,at);
        if (FSRead(w->handle,buffer,8) != 8) { CVWavClose(w);return false; }
        uint32_t size = _Long(buffer + 4);
        if (memcmp(buffer,"fmt ",4) == 0) {
            if (FSRead(w->handle,buffer,16) != 16 || _Word(buffer) != 1) { CVWavClose(w);return false; }
            w->channels = _Word(buffer + 2);w->rate = _Long(buffer + 4);w->bits = _Word(buffer + 14);
            format = (w->channels == 1 || w->channels == 2) && (w->bits == 8 || w->bits == 16) && w->rate > 0;
        }
        if (memcmp(buffer,"data",4) == 0) {
            if (!format) { CVWavClose(w);return false; }
            w->dataStart = at + 8;
            w->frameSize = w->channels * w->bits / 8;
            w->frames = size / w->frameSize;
            CVWavSeek(w,0);
            return true;
        }
        at += 8 + size + (size & 1);
    }
}

/**
 * @brief      Close it (if open).
 */
void CVWavClose(CVWAV *w) {
    if (w->handle >= 0) FSClose(w->handle);
    w->handle = -1;
}

/**
 * @brief      Move to a sample frame.
 */
void CVWavSeek(CVWAV *w,uint32_t frame) {
    if (frame > w->frames) frame = w->frames;
    w->position = frame;
    FSSeek(w->handle,w->dataStart + frame * w->frameSize);
}

/**
 * @brief      Read sample frames : one channel of them, as 16 bit samples.
 *
 * @param      out      Where they go
 * @param[in]  count    How many
 * @param[in]  channel  0 left (or the only one), 1 right (the left, if mono)
 *
 * @return     How many were read : fewer at the end.
 */
int CVWavReadChannel(CVWAV *w,int16_t *out,int count,int channel) {
    static uint8_t raw[4096];
    int done = 0;
    if (channel >= w->channels) channel = 0;
    while (done < count && w->position < w->frames) {
        int n = count - done;
        if (n > (int)(sizeof(raw) / w->frameSize)) n = sizeof(raw) / w->frameSize;
        if ((uint32_t)n > w->frames - w->position) n = w->frames - w->position;
        int32_t got = FSRead(w->handle,raw,n * w->frameSize);
        if (got <= 0) break;
        n = got / w->frameSize;
        for (int i = 0;i < n;i++) {
            const uint8_t *p = raw + i * w->frameSize + channel * (w->bits / 8);
            out[done + i] = (w->bits == 8) ? (int16_t)((p[0] - 128) << 8) : (int16_t)_Word(p);
        }
        done += n;w->position += n;
    }
    return done;
}

int CVWavRead(CVWAV *w,int16_t *out,int count) {
    return CVWavReadChannel(w,out,count,0);
}

/**
 * @brief      Write 16 bit mono samples as a .wav.
 *
 * @return     false if it can't be written.
 */
bool CVWavWrite(const char *name,const int16_t *samples,uint32_t count,uint32_t rate) {
    uint8_t h[44];
    uint32_t bytes = count * 2;
    memcpy(h,"RIFF",4);
    uint32_t v[] = { 36 + bytes };
    h[4] = v[0];h[5] = v[0] >> 8;h[6] = v[0] >> 16;h[7] = v[0] >> 24;
    memcpy(h + 8,"WAVEfmt ",8);
    const uint8_t fmt[] = { 16,0,0,0, 1,0, 1,0 };
    memcpy(h + 16,fmt,8);
    h[24] = rate;h[25] = rate >> 8;h[26] = rate >> 16;h[27] = rate >> 24;
    uint32_t bps = rate * 2;
    h[28] = bps;h[29] = bps >> 8;h[30] = bps >> 16;h[31] = bps >> 24;
    h[32] = 2;h[33] = 0;h[34] = 16;h[35] = 0;
    memcpy(h + 36,"data",4);
    h[40] = bytes;h[41] = bytes >> 8;h[42] = bytes >> 16;h[43] = bytes >> 24;
    FSCreate((char *)name);
    int32_t f = FSOpen((char *)name);
    if (f < 0) return false;
    FSWrite(f,h,44);
    static uint8_t b[2048];
    uint32_t n = 0;
    for (uint32_t i = 0;i < count;i++) {                                            // Low byte first, whatever the CPU
        b[n++] = (uint8_t)samples[i];b[n++] = (uint8_t)(samples[i] >> 8);
        if (n == sizeof(b) || i == count - 1) { FSWrite(f,b,n);n = 0; }
    }
    FSClose(f);
    return true;
}
