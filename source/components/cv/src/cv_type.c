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

#include <string.h>
#include "common_module.h"
#include "cv_module.h"

#define MAX_TYPED       (1024)
#define HOLD_FRAMES     (3)

static uint8_t queue[MAX_TYPED];                                                    // Key codes to press
static int head,tail;
static int frames;                                                                  // Frames into this key (held, then up)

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
 * @brief      Typing still going on.
 */
bool CVTypeIsTyping(void) {
    return head != tail;
}

/**
 * @brief      Stop typing.
 */
void CVTypeReset(void) {
    head = tail = frames = 0;
}

/**
 * @brief      Each frame, before the keypads are read : hold the key, let it go, the next.
 */
void CVTypeUpdate(void) {
    if (head == tail) return;
    if (frames == 0 && CVKeypadIsWaiting()) return;                                 // The last not read yet.
    if (frames < HOLD_FRAMES) CVKeypadPress(queue[head]);
    if (++frames == HOLD_FRAMES * 2) { frames = 0;head++; }
}
