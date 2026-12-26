// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cv_run.c
//      Purpose :   Running the Cybervision in real time, or faster.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A frame is a 60th of a second. The next is due when it should be from the first, so it doesn't drift.
//      A tape in fast mode is loaded flat out, and so are its boot keys typed. So it is while F11 is held.
//
//      One that is late is still run, but isn't drawn, though 10 a second always are. If it is very late
//      it starts again from now. Faster than real, only as many are drawn as can be seen. While it is
//      paused (control.py) nothing runs, but for the frames RUN asked for.
//

#include "storage_module.h"
#include "cv_module.h"
#include "commit.h"                                                                 // BUILD_COMMIT (made by the build)
#include "sound_module.h"
#include "keyboard_module.h"
#include "usb_keycodes.h"

#define SEEN_US         (16000)                                                     // Faster than real, one is only drawn this often.
#define ALWAYS_US       (100000)                                                    // However late, one is drawn this often.
#define FRAME_US(n)     ((uint64_t)(n) * 1000000 / CV_FRAME_RATE)                    // n frames, in microseconds
#define VERY_LATE       (10)                                                        // Frames

static int speed = 1;                                                               // Times real speed, 0 for flat out
static bool paused = false;
static uint32_t framesLeft = 0;                                                     // Paused, but run these first
static bool drawNext = false;                                                       // Whatever else, draw the next
static uint64_t startTime = 0;                                                      // When the first was due,
static uint64_t framesRun = 0;                                                      // and how many there have been since
static uint32_t framesDrawn = 0;

//
//      Flat out it is silent, as the sound would be too fast.
//
static void _StartAgain(void) {
    SNDMute(paused || speed == 0);
    startTime = COMClockMicroseconds();framesRun = 0;
}

void CVStartClock(void) { _StartAgain(); }

void CVSetSpeed(int times) {
    speed = (times < 0) ? 0 : (times > CV_MAX_SPEED) ? CV_MAX_SPEED : times;
    _StartAgain();
}

int CVGetSpeed(void) { return speed; }

void CVPause(bool on) {
    paused = on;framesLeft = 0;
    _StartAgain();
}

bool CVIsPaused(void) { return paused; }

/**
 * @brief      Run some frames, then pause.
 */
void CVRunFrames(uint32_t frames) { CVPause(true);framesLeft = frames; }

uint32_t CVFramesLeft(void) { return framesLeft; }
uint32_t CVGetFramesDrawn(void) { return framesDrawn; }
void CVDrawNextFrame(void) { drawNext = true; }
bool CVIsRunningFast(void) {
    return speed == 0 || KBDIsUSBKeyDown(KEY_F11) || CVTapeIsLoading() || (CVTypeIsBooting() && CVTapeIsFast());
}
const char *CVBuildCommit(void) { return BUILD_COMMIT; }

/**
 * @brief      Run a frame if it is time for one. Call it all the time.
 *
 * @return     true if it did.
 */
bool CVUpdate(void) {
    static uint64_t lastDrawn = 0;
    static bool wasFast = false;
    if (paused && framesLeft == 0) return false;
    const uint64_t now = COMClockMicroseconds();
    const bool fast = CVIsRunningFast();                                          // Chosen, or it is loading
    if (wasFast && !fast) _StartAgain();
    wasFast = fast;
    bool draw = true;
    if (!fast) {
        const uint64_t frame = FRAME_US(1) / speed,nextTime = startTime + FRAME_US(framesRun) / speed;
        if (now < nextTime) return false;
        if (now - nextTime > frame * VERY_LATE) _StartAgain();
        else draw = now - nextTime < frame || now - lastDrawn >= ALWAYS_US;
    }
    if (fast || speed != 1) draw = now - lastDrawn >= SEEN_US;
    if (drawNext) { drawNext = false;draw = true; }
    if (draw) { lastDrawn = now;framesDrawn++; }
    CVRunFrame(draw);
    if (CVTapeIsTurning()) STGLoading();                                                    // Flash the LED
    if (!fast) framesRun++;
    if (framesLeft != 0) framesLeft--;
    return true;
}
