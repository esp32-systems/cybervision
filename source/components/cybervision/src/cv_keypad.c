// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cv_keypad.c
//      Purpose :   The two 40-key keypads : the PC's keys and gamepads to INP 1 and EF3.
//      Date :      17th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A key going down puts its code in a latch and sets EF3 ; INP 1 reads the latch and
//      clears EF3. No repeat, and a release isn't seen ; when a key is let go while another
//      is held, the one still held is latched (Emma 02's behaviour, read ; the ROM's GetKey
//      reads INP 1 once first, to clear the latch). The codes are the ROM's KeyTable ($81D4,
//      its disassembly) : bit 7 for the second pad.
//
//      From the PC :
//
//          A-Z, 0-9            themselves
//          Return              ENT                 Space       ON
//          Backspace           OFF                 Esc         CLR
//          the arrows          E J F A (up down left right : Sub-Chase's)
//          Caps Lock           the second pad (a lock : pressed once, then again)
//
//      A tape's header can change them, for its game (CVKeypadSetKeys) : "keys: 4=A UP=E".
//
//      Gamepads : player 0's on the first pad, player 1's on the second : the D-pad as the
//      arrows, any button ENT.
//

#include <string.h>
#include <strings.h>
#include <ctype.h>
#include "common_module.h"
#include "cpu1802_module.h"
#include "cv_module.h"
#include "keyboard_module.h"
#include "hid_module.h"
#include "usb_keycodes.h"

#define PAD_2           (0x80)                                                      // The second pad's bit
#define NO_KEY          (0xFF)

#define CODE_ENT        (0x07)                                                      // The ROM's KeyTable
#define CODE_ON         (0x0F)
#define CODE_OFF        (0x27)
#define CODE_CLR        (0x47)

static const uint8_t letterCodes[26] = {                                            // A-Z
    0x08,0x10,0x20,0x40,0x00,0x09,0x11,0x21,0x41,0x01,
    0x0A,0x12,0x22,0x42,0x02,0x0B,0x13,0x23,0x43,0x03,
    0x44,0x04,0x45,0x05,0x46,0x06 };
static const uint8_t digitCodes[10] = {                                             // 0-9
    0x17,0x0E,0x16,0x26,0x0D,0x15,0x25,0x0C,0x14,0x24 };

static uint8_t keyMap[256];                                                         // Each PC key's code, by its USB code
static bool keyMapReady;
static bool tested,wanted;                                                          // EF3 tested : this frame, the last

static bool waitForUp = false;                                                      // Ignore the keys down now, until they go up
static uint8_t latch;                                                               // The code INP 1 reads
static bool ready;                                                                  // EF3
static bool secondPad;                                                              // Caps Lock
static bool capsWasDown;
static bool down[256];                                                              // Codes held, last frame
static uint8_t typed = NO_KEY;                                                      // A code pressed from outside, this frame

/**
 * @brief      Set EF3 and the latch.
 */
static void _Latch(uint8_t code) {
    latch = code;
    ready = true;
    CPUSetEF(CPU_EF3,true);
}

/**
 * @brief      Reset : nothing latched, the first pad.
 */
void CVKeypadReset(void) {
    latch = 0;ready = false;
    tested = wanted = false;typed = NO_KEY;
    memset(down,0,sizeof(down));
    CPUSetEF(CPU_EF3,false);
}

/**
 * @brief      INP 1 : the latched code, and EF3 cleared.
 */
uint8_t CVKeypadRead(void) {
    ready = false;
    CPUSetEF(CPU_EF3,false);
    return latch;
}

/**
 * @brief      A PC key's USB code from its name : A-Z, 0-9, - = . , / UP DOWN LEFT RIGHT SPACE.
 */
static int _PCKey(const char *name,int n) {
    static const struct { const char *name;uint8_t key; } names[] = {
        { "UP",KEY_UP },{ "DOWN",KEY_DOWN },{ "LEFT",KEY_LEFT },{ "RIGHT",KEY_RIGHT },{ "SPACE",KEY_SPACE },
        { "-",KEY_MINUS },{ ",",KEY_COMMA },{ ".",KEY_DOT },{ "/",KEY_SLASH } };
    if (n == 1) {
        int c = toupper((unsigned char)name[0]);
        if (c >= 'A' && c <= 'Z') return KEY_A + c - 'A';
        if (c >= '1' && c <= '9') return KEY_1 + c - '1';
        if (c == '0') return KEY_0;
    }
    for (int i = 0;i < (int)(sizeof(names) / sizeof(names[0]));i++) {
        if ((int)strlen(names[i].name) == n && strncasecmp(name,names[i].name,n) == 0) return names[i].key;
    }
    return -1;
}

/**
 * @brief      A keypad key's code from its name : A-Z, 0-9, ON, OFF, ENT, CLR.
 */
static int _PadKey(const char *name,int n) {
    if (n == 1) return isalnum((unsigned char)name[0]) ? CVKeypadCode(name[0]) : -1;
    if (n == 2 && strncasecmp(name,"ON",2) == 0) return CODE_ON;
    if (n == 3 && strncasecmp(name,"OFF",3) == 0) return CODE_OFF;
    if (n == 3 && strncasecmp(name,"ENT",3) == 0) return CODE_ENT;
    if (n == 3 && strncasecmp(name,"CLR",3) == 0) return CODE_CLR;
    return -1;
}

/**
 * @brief      The PC's keys : the usual ones, then a game's own over them.
 *
 * @param[in]  keys  Pairs, a PC key = a keypad key, with spaces between : "4=A UP=E -=ON"
 *
 * @return     false if a pair makes no sense : it is left out.
 */
bool CVKeypadSetKeys(const char *keys) {
    memset(keyMap,NO_KEY,sizeof(keyMap));
    for (int i = 0;i < 26;i++) keyMap[KEY_A + i] = letterCodes[i];
    for (int i = 0;i < 10;i++) keyMap[i == 0 ? KEY_0 : KEY_1 + i - 1] = digitCodes[i];
    keyMap[KEY_ENTER] = CODE_ENT;keyMap[KEY_SPACE] = CODE_ON;
    keyMap[KEY_BACKSPACE] = CODE_OFF;keyMap[KEY_ESC] = CODE_CLR;
    keyMap[KEY_UP] = CVKeypadCode('E');keyMap[KEY_DOWN] = CVKeypadCode('J');
    keyMap[KEY_LEFT] = CVKeypadCode('F');keyMap[KEY_RIGHT] = CVKeypadCode('A');
    keyMapReady = true;
    bool ok = true;
    while (*keys != '\0') {
        int n = strcspn(keys," ");
        const char *equals = memchr(keys,'=',n);
        if (equals != NULL) {
            int from = _PCKey(keys,equals - keys),to = _PadKey(equals + 1,keys + n - equals - 1);
            if (from >= 0 && to >= 0) keyMap[from] = to; else ok = false;
        } else if (n > 0) ok = false;
        keys += n;
        while (*keys == ' ') keys++;
    }
    return ok;
}

/**
 * @brief      The CPU has tested EF3 : a program wants a key.
 */
void CVKeypadTested(void) {
    tested = true;
}

/**
 * @brief      EF3 was tested in the last frame.
 */
bool CVKeypadIsWanted(void) {
    return wanted;
}

/**
 * @brief      Press a key from outside (control.py, typing) : held for this frame.
 */
void CVKeypadPress(uint8_t code) {
    typed = code;
}

/**
 * @brief      A key is latched and not yet read (EF3).
 */
bool CVKeypadIsWaiting(void) {
    return ready;
}

/**
 * @brief      The first pad's code for a character : A-Z (either case), 0-9, return or
 *             newline ENT, space ON, backspace OFF, escape CLR. -1 if none.
 */
int CVKeypadCode(char c) {
    if (c >= 'a' && c <= 'z') c -= 32;
    if (c >= 'A' && c <= 'Z') return letterCodes[c - 'A'];
    if (c >= '0' && c <= '9') return digitCodes[c - '0'];
    if (c == '\r' || c == '\n') return CODE_ENT;
    if (c == ' ') return CODE_ON;
    if (c == '\b') return CODE_OFF;
    if (c == 0x1B) return CODE_CLR;
    return -1;
}

/**
 * @brief      The second pad is chosen (Caps Lock).
 */
bool CVKeypadSecondPad(void) {
    return secondPad;
}

/**
 * @brief      Add a gamepad's codes to those held.
 */
static void _Gamepad(bool held[256],int player,uint8_t pad) {
    HIDGAMEPAD *g = HIDReadGamepad(player);
    if (g == NULL || !g->connected) return;
    if (g->dy < 0) held[keyMap[KEY_UP] | pad] = true;
    if (g->dy > 0) held[keyMap[KEY_DOWN] | pad] = true;
    if (g->dx < 0) held[keyMap[KEY_LEFT] | pad] = true;
    if (g->dx > 0) held[keyMap[KEY_RIGHT] | pad] = true;
    if (g->a || g->b || g->x || g->y) held[CODE_ENT | pad] = true;
}

void CVKeyboardWait(void) { waitForUp = true; }

static bool _AnyKeyDown(void) {
    for (int i = 4;i < 256;i++) if (KBDIsUSBKeyDown(i)) return true;                // (0-3 : none, errors.)
    return false;
}

/**
 * @brief      Each frame : the keys held now, the new ones latched.
 */
void CVKeypadUpdate(void) {
    bool held[256];
    memset(held,0,sizeof(held));
    if (!keyMapReady) CVKeypadSetKeys("");
    wanted = tested;tested = false;
    if (waitForUp) waitForUp = _AnyKeyDown();
    bool caps = !waitForUp && KBDIsUSBKeyDown(KEY_CAPSLOCK);                                      // Caps Lock : the second pad
    if (caps && !capsWasDown) secondPad = !secondPad;
    capsWasDown = caps;
    uint8_t pad = secondPad ? PAD_2 : 0;
    for (int i = 0;i < 256;i++) if (!waitForUp && keyMap[i] != NO_KEY && KBDIsUSBKeyDown(i)) held[keyMap[i] | pad] = true;
    _Gamepad(held,0,0);
    _Gamepad(held,1,PAD_2);
    if (typed != NO_KEY) { held[typed] = true;typed = NO_KEY; }
    int pressed = -1,stillHeld = -1;
    bool released = false;
    for (int c = 0;c < 256;c++) {
        if (held[c] && !down[c]) pressed = c;                                       // New this frame
        if (held[c] && down[c]) stillHeld = c;
        if (!held[c] && down[c]) released = true;
        down[c] = held[c];
    }
    if (pressed >= 0) _Latch((uint8_t)pressed);
    else if (released && stillHeld >= 0) _Latch((uint8_t)stillHeld);              // Emma 02 : the one still held
}
