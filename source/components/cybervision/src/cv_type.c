// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cv_type.c
//      Purpose :   Typing : keys pressed on the keypads in turn (control.py's TYPE).
//      Date :      17th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Each character is a key : A-Z (either case) and 0-9 themselves, return or newline
//      ENT, space ON, backspace ($08) OFF, escape ($1B) CLR. Bit 7 set : on the second pad.
//
//      A key is held for 3 frames, then let go for 3 ; the next is not pressed until the
//      last has been read (INP 1), so none is lost however long the program takes.
//
//      Booting (-run, the tape menu's "reset and run") types the tape's boot line : there a
//      key also waits until the program is looking for one (it tests EF3), because programs
//      read INP 1 once first, to forget any key pressed before they asked.
//

#include <string.h>
#include "common_module.h"
#include "cv_module.h"

#define MAX_TYPED       (1024)
#define HOLD_FRAMES     (3)
#define MAX_WAIT        (180 * CV_FRAME_RATE)                                       // Booting : give up (3 minutes)

static uint8_t queue[MAX_TYPED];                                                    // Key codes to press
static int head,tail;
static int frames;                                                                  // Frames into this key (held, then up)
static bool booting;                                                                // Each key only when it is wanted
static int waited;                                                                  // Frames waited for that

/**
 * @brief      The key code for a character, -1 if none.
 */
static int _Code(uint8_t c) {
    int pad = (c & 0x80) ? 0x80 : 0;
    int code = CVKeypadCode(c & 0x7F);
    return (code < 0) ? -1 : (code | pad);
}

/**
 * @brief      Type text.
 *
 * @return     false if a character has no key, or there is too much : nothing typed.
 */
bool CVTypeText(const uint8_t *text,int count) {
    if (count > MAX_TYPED - (tail - head)) return false;
    for (int i = 0;i < count;i++) if (_Code(text[i]) < 0) return false;
    if (head == tail) head = tail = 0;
    for (int i = 0;i < count;i++) {
        if (tail == MAX_TYPED) {                                                    // Move what's left down.
            memmove(queue,queue + head,tail - head);
            tail -= head;head = 0;
        }
        queue[tail++] = (uint8_t)_Code(text[i]);
    }
    return true;
}

/**
 * @brief      Type the keys that start a program, each as the program asks for one.
 *
 * @param[in]  text  As CVTypeText(), with \\n for ENT and \\b OFF (two characters each, as in a
 *                   tape's header)
 *
 * @return     false if it can't be typed.
 */
bool CVTypeBoot(const char *text) {
    uint8_t keys[128];
    int n = 0;
    for (const char *p = text;*p != '\0' && n < (int)sizeof(keys);p++) {
        if (p[0] == '\\' && p[1] == 'n') { keys[n++] = '\n';p++; }
        else if (p[0] == '\\' && p[1] == 'b') { keys[n++] = '\b';p++; }
        else keys[n++] = *p;
    }
    CVTypeReset();
    if (!CVTypeText(keys,n)) return false;
    booting = n > 0;
    return true;
}

/**
 * @brief      Reset, and type the keys the tape's header says will start it.
 */
void CVResetAndRun(void) {
    char boot[128];
    CVReset();
    if (CVTapeKey("boot",boot,sizeof(boot)) && !CVTypeBoot(boot)) LOG("The tape's boot line can't be typed");
}

bool CVTypeIsBooting(void) {
    return booting;
}

/**
 * @brief      Typing still going on.
 */
bool CVTypeIsTyping(void) {
    return head != tail;
}

int CVTypingLeft(void) { return tail - head; }

/**
 * @brief      Stop typing.
 */
void CVTypeReset(void) {
    head = tail = frames = waited = 0;
    booting = false;
}

/**
 * @brief      Each frame, before the keypads are read : hold the key, let it go, the next.
 */
void CVTypeUpdate(void) {
    if (head == tail) return;
    if (frames == 0 && CVKeypadIsWaiting()) return;                                 // The last not read yet.
    if (frames == 0 && booting && !CVKeypadIsWanted()) {                            // Not asked for yet
        if (++waited > MAX_WAIT) {
            LOG("The program hasn't asked for a key : the rest of its boot line isn't typed");
            CVTypeReset();
        }
        return;
    }
    waited = 0;
    if (frames < HOLD_FRAMES) CVKeypadPress(queue[head]);
    if (++frames == HOLD_FRAMES * 2) {
        frames = 0;head++;
        if (head == tail) booting = false;
    }
}
