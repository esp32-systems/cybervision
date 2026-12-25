// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      control.c
//      Purpose :   Control of the Cybervision from the PC, over the serial link.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A program on the PC (source/scripts/control.py) sends commands over the serial
//      link : on the board the USB-C port the log uses, in the runtime a TCP port (-control).
//      They are done by CTLUpdate(), between the Cybervision's frames.
//
//      A command is a line of text : a word, then its arguments, separated by spaces. Every
//      number, and every name or data, is in hex (names and data as two digits a byte), so
//      nothing needs quoting. The reply is a line : "OK", perhaps followed by a space and
//      the answer, or "ERR" and a message.
//
//      HELLO                       Start : the log is turned off. OK CVCONTROL <version>
//      BYE                         End : the log is turned on again (also after 10s silence).
//      STATUS                      OK <paused> <frames to run> <frame count> <keys left to type> <ready> <waiting> : waiting is 1 for a key, 2
//                                  for a tape, else 0. Ready is waiting, with nothing left to type
//      DIR <dir>                   OK <entries> : each <D or F>:<size>:<name>, comma separated
//      READ <file> <offset> <n>    OK <data> : up to n bytes (n up to 4096) from offset
//      WRITE <file> <offset> <data>   Write into an existing file (extending it at its end)
//      CREATE <file>               A new empty file (replacing any)
//      DELETE <file>               Delete a file, or an empty directory
//      RENAME <old> <new>
//      MKDIR <dir>
//      TAPE                        OK <next> <count> <ms> <motor> <fast> <lost> <name> : the deck
//      TAPE INSERT <name>          Put one in. Also TAPE RUN <name>, which resets and starts it
//      TAPE EJECT, REWIND, FAST, REAL   Empty it, rewind it, fast or real time
//      SCREEN                      OK <data> : the screen's memory, $0800-$0FFF
//      REGS                        OK <r0> ... <rf> <d> <df> <p> <x> <t> <ie> <q> <ef>
//      SETREG <reg> <value>        R0-RF D DF P X T IE Q
//      PEEK <address> <n>          OK <data> : up to 4096 bytes, as the CPU sees them
//      POKE <address> <data>       As if the CPU did
//      TYPE [text]                 Type it, 250 keys at most ; bit 7 is the second pad. OK <keys left to type>
//      RUN <frames>                Run that many frames, then pause
//      RESET [1]                   Reset it, clearing the memory. 1 : and type the keys that start the tape
//      PAUSE, RESUME               Stop and start it
//      KEYS <modifiers> [codes]    Hold these USB keys (hex pairs, 6 at most), until the next KEYS
//      MENU                        OK, and if the menu is open the row chosen and its text, 40 x 20
//      SOUND                       OK <data> : the last 10ms played, 16 bit samples, left, right
//      LINE <y>                    OK <count><colour>... : a line of the display (720), count 3
//                                  digits, colour 6 (red, green, blue) ; or = as the one above
//      SPEED [n]                   Speed : 1-16 times, 0 flat out. OK <speed>
//      STATS                       OK <us> <machine cycles> <us busy> <frames> <drawn> <free memory>
//      PROFILE                     OK <counts a second> <cpu> <video> <others>, totals
//      TASKS                       OK <name>:<core>:<us>, ... since the last TASKS (the board)
//

#include <string.h>
#include <ctype.h>
#include "control_module.h"
#include "cv_module.h"
#include "cpu1802_module.h"
#include "keyboard_module.h"
#include "sound_module.h"
#include "storage_module.h"
#include "display_module.h"

#define VERSION         (1)
#define TYPING_SIZE     (250)                                                       // Characters waiting to be typed
#define MAX_DATA        (4096)                                                      // Bytes a command or reply carries
#define LINE_SIZE       (DSP_WIDTH * 9 + 64)                                        // (A LINE, with every pixel different)
#define TIMEOUT_MS      (10000)                                                     // Silence : the log comes back.
#define TIME_SLICE_MS   (20)                                                        // Longest CTLUpdate() runs for

static char command[LINE_SIZE];                                                     // The line coming in
static int commandLength = 0;
static char reply[LINE_SIZE];                                                       // The line going out
static uint8_t data[MAX_DATA];
static bool connected = false;
static uint32_t lastCommand;

// *******************************************************************************************
//
//                                      Arguments
//
// *******************************************************************************************

static char *arguments[4];
static int argumentCount;

static int _Digit(char c) {
    c = toupper(c);
    return (c >= '0' && c <= '9') ? c - '0' : (c >= 'A' && c <= 'F') ? c - 'A' + 10 : -1;
}

//
//      An argument as a number.
//
static bool _Number(int n,uint32_t *value) {
    if (n >= argumentCount || *arguments[n] == '\0') return false;
    *value = 0;
    for (char *p = arguments[n];*p != '\0';p++) {
        int d = _Digit(*p);
        if (d < 0) return false;
        *value = (*value << 4) | d;
    }
    return true;
}

//
//      An argument as bytes (two digits each), into a buffer : returns the count, -1 if bad.
//
static int _Bytes(int n,uint8_t *buffer,int size) {
    if (n >= argumentCount) return -1;
    char *p = arguments[n];
    int count = 0;
    while (p[0] != '\0') {
        int h = _Digit(p[0]),l = (p[1] != '\0') ? _Digit(p[1]) : -1;
        if (h < 0 || l < 0 || count >= size) return -1;
        buffer[count++] = (h << 4) | l;
        p += 2;
    }
    return count;
}

//
//      An argument as a name (bytes, ended with a zero).
//
static bool _Name(int n,char *name) {
    int count = _Bytes(n,(uint8_t *)name,FS_MAXFILENAMESIZE);
    if (count < 0) return false;
    name[count] = '\0';
    return true;
}

// *******************************************************************************************
//
//                                      Replies
//
// *******************************************************************************************

static void _Reply(const char *text) {
    strcpy(reply,text);
}

static void _AddHex(const uint8_t *bytes,int count) {
    static const char hex[] = "0123456789ABCDEF";
    char *p = reply + strlen(reply);
    for (int i = 0;i < count && p - reply < LINE_SIZE - 4;i++) {
        *p++ = hex[bytes[i] >> 4];*p++ = hex[bytes[i] & 15];
    }
    *p = '\0';
}

static void _AddText(const char *format,uint32_t value) {
    int n = strlen(reply);
    snprintf(reply + n,LINE_SIZE - n,format,(unsigned)value);
}

static void _Error(const char *message,int32_t code) {
    snprintf(reply,LINE_SIZE,"ERR %s (%d)",message,(int)code);
}

// *******************************************************************************************
//
//                                      File commands
//
// *******************************************************************************************

static void _Dir(void) {
    char name[FS_MAXFILENAMESIZE+1];
    if (!_Name(1,name)) { _Error("name",0);return; }
    int32_t h = FSOpenDirectory(name[0] == '\0' ? "/" : name);
    if (h < 0) { _Error("directory",h);return; }
    _Reply("OK ");
    FSOBJECTINFO info;
    bool first = true;
    int32_t e;
    while ((e = FSReadDirectory(h,&info)) == 0 || e == FSERR_BADNAME) {
        if (e != 0) continue;                                                       // (Too long a name.)
        if (strlen(reply) + strlen(info.name) * 2 + 16 >= LINE_SIZE) break;
        if (!first) strcat(reply,",");
        first = false;
        _AddText(info.isDirectory ? "D:%X:" : "F:%X:",info.size);
        _AddHex((uint8_t *)info.name,strlen(info.name));
    }
    FSCloseDirectory(h);
}

static void _Read(void) {
    char name[FS_MAXFILENAMESIZE+1];
    uint32_t offset,count;
    if (!_Name(1,name) || !_Number(2,&offset) || !_Number(3,&count) || count > MAX_DATA) { _Error("arguments",0);return; }
    int32_t h = FSOpen(name);
    if (h < 0) { _Error("open",h);return; }
    int32_t got = FSSeek(h,offset);
    if (got >= 0) got = FSRead(h,data,count);
    FSClose(h);
    if (got < 0 && got != FSERR_EOF) { _Error("read",got);return; }
    _Reply("OK ");
    _AddHex(data,got < 0 ? 0 : got);
}

static void _Write(void) {
    char name[FS_MAXFILENAMESIZE+1];
    uint32_t offset;
    int count = _Bytes(3,data,MAX_DATA);
    if (!_Name(1,name) || !_Number(2,&offset) || count < 0) { _Error("arguments",0);return; }
    int32_t h = FSOpen(name);
    if (h < 0) { _Error("open",h);return; }
    int32_t done = FSSeek(h,offset);
    if (done >= 0) done = FSWrite(h,data,count);
    int32_t closed = FSClose(h);
    if (done != count) { _Error("write",done);return; }
    if (closed < 0) { _Error("close",closed);return; }
    _Reply("OK");
}

static void _NameCommand(int32_t (*action)(char *),const char *what) {
    char name[FS_MAXFILENAMESIZE+1];
    if (!_Name(1,name)) { _Error("name",0);return; }
    int32_t e = action(name);
    if (e < 0) _Error(what,e); else _Reply("OK");
}

static int32_t _DeleteAny(char *name) {                                             // A file, or an empty directory
    int32_t h = FSOpenDirectory(name);
    if (h >= 0) {                                                                   // It is a directory.
        FSCloseDirectory(h);
        return FSDeleteDirectory(name);
    }
    return FSDelete(name);
}

static void _Rename(void) {
    char from[FS_MAXFILENAMESIZE+1],to[FS_MAXFILENAMESIZE+1];
    if (!_Name(1,from) || !_Name(2,to)) { _Error("names",0);return; }
    int32_t e = FSRename(from,to);
    if (e < 0) _Error("rename",e); else _Reply("OK");
}

// *******************************************************************************************
//
//                                      Cybervision commands
//
// *******************************************************************************************

static void _Tape(void) {
    char name[FS_MAXFILENAMESIZE+1];
    if (argumentCount < 2) {
        _Reply("OK");
        _AddText(" %X",CVTapeNext());_AddText(" %X",CVTapeCount());_AddText(" %X",CVTapePositionMs());
        _AddText(" %d",CVMotor());_AddText(" %d",CVTapeIsFast());_AddText(" %X ",CVTapeLost());
        _AddHex((const uint8_t *)CVTapeName(),strlen(CVTapeName()));
        return;
    }
    char *what = arguments[1];
    for (char *q = what;*q != '\0';q++) *q = toupper(*q);
    _Reply("OK");
    if (strcmp(what,"INSERT") == 0 || strcmp(what,"RUN") == 0) {
        if (!_Name(2,name)) _Error("name",0);
        else if (!CVTapeInsert(name)) _Error("not a tape",0);
        else if (what[0] == 'R') CVResetAndRun();
    }
    else if (strcmp(what,"EJECT") == 0) CVTapeEject();
    else if (strcmp(what,"REWIND") == 0) CVTapeRewind();
    else if (strcmp(what,"FAST") == 0) CVTapeSetFast(true);
    else if (strcmp(what,"REAL") == 0) CVTapeSetFast(false);
    else _Error("tape",0);
}

static void _Screen(void) {
    _Reply("OK ");
    _AddHex(CVGetRAM() + 0x0800,0x0800);
}

static void _Status(void) {
    const int waitingFor = CVIsWaitingForKey() ? 1 : CVIsWaitingForTape() ? 2 : 0;
    _Reply("OK");
    _AddText(" %d",CVIsPaused());_AddText(" %X",CVFramesLeft());_AddText(" %X",CVGetFrameCount());
    _AddText(" %X",CVTypingLeft());_AddText(" %d",waitingFor != 0 && CVTypingLeft() == 0);_AddText(" %d",waitingFor);
}

static void _Registers(void) {
    _Reply("OK");
    for (int i = 0;i < 16;i++) _AddText(" %04X",cpu1802.r[i]);
    _AddText(" %02X",cpu1802.d);_AddText(" %X",cpu1802.df);_AddText(" %X",cpu1802.p);_AddText(" %X",cpu1802.x);
    _AddText(" %02X",cpu1802.t);_AddText(" %X",cpu1802.ie);_AddText(" %X",cpu1802.q);_AddText(" %X",cpu1802.ef);
}

static void _SetRegister(void) {
    uint32_t value;
    if (argumentCount < 3 || !_Number(2,&value)) { _Error("arguments",0);return; }
    char *r = arguments[1];
    for (char *p = r;*p != '\0';p++) *p = toupper(*p);
    _Reply("OK");
    if (r[0] == 'R' && _Digit(r[1]) >= 0 && r[2] == '\0') cpu1802.r[_Digit(r[1])] = value;
    else if (strcmp(r,"D") == 0) cpu1802.d = value;
    else if (strcmp(r,"DF") == 0) cpu1802.df = value != 0;
    else if (strcmp(r,"P") == 0) cpu1802.p = value & 15;
    else if (strcmp(r,"X") == 0) cpu1802.x = value & 15;
    else if (strcmp(r,"T") == 0) cpu1802.t = value;
    else if (strcmp(r,"IE") == 0) cpu1802.ie = value != 0;
    else if (strcmp(r,"Q") == 0) cpu1802.q = value != 0;
    else _Error("register",0);
}

static void _Peek(void) {
    uint32_t address,count;
    if (!_Number(1,&address) || !_Number(2,&count) || count > MAX_DATA) { _Error("arguments",0);return; }
    for (uint32_t i = 0;i < count;i++) data[i] = CVRead((address + i) & 0xFFFF);
    _Reply("OK ");
    _AddHex(data,count);
}

static void _Poke(void) {
    uint32_t address;
    int count = _Bytes(2,data,MAX_DATA);
    if (!_Number(1,&address) || count < 0) { _Error("arguments",0);return; }
    for (int i = 0;i < count;i++) CVWrite((address + i) & 0xFFFF,data[i]);
    _Reply("OK");
}

static void _Type(void) {
    int count = (argumentCount > 1) ? _Bytes(1,data,TYPING_SIZE) : 0;
    if (count < 0) { _Error("arguments",0);return; }
    if (CVTypingLeft() + count > TYPING_SIZE) { _Error("no room",0);return; }
    if (!CVTypeText(data,count)) { _Error("there is no key for some of it",0);return; }
    _Reply("OK");_AddText(" %X",CVTypingLeft());
}

static void _Speed(void) {
    uint32_t n;
    if (argumentCount > 1) {
        if (!_Number(1,&n) || n > CV_MAX_SPEED) { _Error("arguments",0);return; }
        CVSetSpeed(n);
    }
    _Reply("OK");_AddText(" %X",CVGetSpeed());
}

static void _AddHex64(int64_t v) {                                                  // " <hex>", or " -1"
    int n = strlen(reply);
    if (v < 0) snprintf(reply + n,LINE_SIZE - n," -1");
    else snprintf(reply + n,LINE_SIZE - n," %llX",(unsigned long long)v);
}

static void _Statistics(void) {
    _Reply("OK");
    _AddHex64(COMClockMicroseconds());_AddHex64(cvCycles);_AddHex64(cvTimeCPU + cvTimeVideo + cvTimeOther);
    _AddText(" %X",CVGetFrameCount());_AddText(" %X",CVGetFramesDrawn());_AddText(" %X",COMGetFreeSystemMemory());
}

static void _Profile(void) {
    _Reply("OK");
    _AddText(" %X",1000000);
    _AddHex64(cvTimeCPU);_AddHex64(cvTimeVideo);_AddHex64(cvTimeOther);
}

static void _Tasks(void) {
    static COMTASKTIME tasks[24];
    int count = COMGetTaskTimes(tasks,24);
    _Reply("OK ");
    for (int i = 0;i < count;i++) {
        for (char *p = tasks[i].name;*p != '\0';p++) if (*p == ' ' || *p == ',' || *p == ':') *p = '_';
        int n = strlen(reply);
        snprintf(reply + n,LINE_SIZE - n,"%s%s:%d:%X",i ? "," : "",tasks[i].name,tasks[i].core,(unsigned)tasks[i].us);
    }
}

//
//      A line of the display, as runs of a colour : most are the same as the one above, or have
//      few, so a picture is quick to send.
//
static void _Line(void) {
    uint32_t y;
    if (!_Number(1,&y) || y >= DSP_HEIGHT) { _Error("line",0);return; }
    static const uint8_t *fb = NULL;
    if (y == 0 || fb == NULL) fb = DSPGetFrameBuffer();                             // (It waits for lines being drawn.)
    if (fb == NULL) { _Error("no display",0);return; }
    const uint8_t *p = fb + y * DSP_STRIDE;
    if (y > 0 && memcmp(p,p - DSP_STRIDE,DSP_STRIDE) == 0) { _Reply("OK =");return; }
    _Reply("OK ");
    char *out = reply + 3;
    for (int x = 0;x < DSP_WIDTH && out - reply < LINE_SIZE - 16;) {
        int start = x;
        const uint8_t *c = p + x * 3;
        while (x < DSP_WIDTH && memcmp(p + x * 3,c,3) == 0) x++;
        out += sprintf(out,"%03X%02X%02X%02X",x - start,c[2],c[1],c[0]);
    }
}

static void _Sound(void) {
    static int16_t samples[SOUND_RECENT * 2];
    SNDGetRecent(samples);
    _Reply("OK ");
    _AddHex((const uint8_t *)samples,sizeof(samples));
}

static void _Keys(void) {
    uint32_t modifiers;
    int count = (argumentCount > 2) ? _Bytes(2,data,6) : 0;
    if (!_Number(1,&modifiers) || count < 0) { _Error("arguments",0);return; }
    KBDHoldKeys(modifiers,data,count);
    _Reply("OK");
}

static const CTLMENU *menu = NULL;
void CTLSetMenu(const CTLMENU *m) { menu = m; }

static void _Menu(void) {
    _Reply("OK");
    if (menu == NULL || !menu->isOpen()) return;
    _AddText(" %X ",menu->selected());
    for (int row = 0;row < menu->rows;row++) _AddHex((const uint8_t *)menu->text(row),menu->columns);
}

static void _Run(void) {
    uint32_t frames;
    if (!_Number(1,&frames)) { _Error("arguments",0);return; }
    CVRunFrames(frames);
    CVDrawNextFrame();                                                              // (So a picture is of now.)
    _Reply("OK");
}

// *******************************************************************************************
//
//                                      Commands
//
// *******************************************************************************************

static bool waiting = false;                                                        // For the ROMs : there is no machine
void CTLSetWaiting(bool on) { waiting = on; }

static bool _IsForFiles(const char *word) {
    static const char *words[] = { "HELLO","BYE","DIR","READ","WRITE","ZERO","CREATE","DELETE","MKDIR","RENAME","LINE" };
    for (unsigned i = 0;i < sizeof(words) / sizeof(words[0]);i++) if (strcmp(word,words[i]) == 0) return true;
    return false;
}

static void _Execute(void) {
    argumentCount = 0;                                                              // Split into words.
    char *p = command;
    while (*p != '\0' && argumentCount < 4) {
        while (*p == ' ') p++;
        if (*p == '\0') break;
        arguments[argumentCount++] = p;
        while (*p != ' ' && *p != '\0') p++;
        if (*p == ' ') *p++ = '\0';
    }
    if (argumentCount == 0) return;                                                 // (Blank : no reply.)
    char *word = arguments[0];
    for (char *q = word;*q != '\0';q++) *q = toupper(*q);
    if (strcmp(word,"HELLO") == 0) {
        connected = true;COMSetLogging(false);
        snprintf(reply,LINE_SIZE,"OK CVCONTROL %d",VERSION);
    } else if (!connected) {                                                        // Anything else first : ignored.
        return;
    } else if (waiting && strcmp(word,"STATUS") == 0) { _Reply("OK 1 0 0");         // Paused
    } else if (waiting && !_IsForFiles(word)) { _Error("it isn't ready",0);
    } else if (strcmp(word,"BYE") == 0) { _Reply("OK"); }
    else if (strcmp(word,"STATUS") == 0) _Status();
    else if (strcmp(word,"DIR") == 0) _Dir();
    else if (strcmp(word,"READ") == 0) _Read();
    else if (strcmp(word,"WRITE") == 0) _Write();
    else if (strcmp(word,"CREATE") == 0) _NameCommand(FSCreate,"create");
    else if (strcmp(word,"DELETE") == 0) _NameCommand(_DeleteAny,"delete");
    else if (strcmp(word,"MKDIR") == 0) _NameCommand(FSCreateDirectory,"mkdir");
    else if (strcmp(word,"RENAME") == 0) _Rename();
    else if (strcmp(word,"TAPE") == 0) _Tape();
    else if (strcmp(word,"SCREEN") == 0) _Screen();
    else if (strcmp(word,"LINE") == 0) _Line();
    else if (strcmp(word,"KEYS") == 0) _Keys();
    else if (strcmp(word,"MENU") == 0) _Menu();
    else if (strcmp(word,"SOUND") == 0) _Sound();
    else if (strcmp(word,"REGS") == 0) _Registers();
    else if (strcmp(word,"SETREG") == 0) _SetRegister();
    else if (strcmp(word,"PEEK") == 0) _Peek();
    else if (strcmp(word,"POKE") == 0) _Poke();
    else if (strcmp(word,"TYPE") == 0) _Type();
    else if (strcmp(word,"RUN") == 0) _Run();
    else if (strcmp(word,"SPEED") == 0) _Speed();
    else if (strcmp(word,"STATS") == 0) _Statistics();
    else if (strcmp(word,"PROFILE") == 0) _Profile();
    else if (strcmp(word,"TASKS") == 0) _Tasks();
    else if (strcmp(word,"RESET") == 0) { if (argumentCount > 1) CVResetAndRun(); else CVReset(); _Reply("OK"); }
    else if (strcmp(word,"PAUSE") == 0) { CVPause(true);CVDrawNextFrame();_Reply("OK"); }
    else if (strcmp(word,"RESUME") == 0) { CVPause(false);_Reply("OK"); }
    else _Error("unknown command",0);
    strcat(reply,"\n");
    COMSerialWriteBlock((const uint8_t *)reply,strlen(reply));
    if (strcmp(word,"BYE") == 0) { connected = false;COMSetLogging(true); }
}

/**
 * @brief      Do any commands that have come in, for up to 20ms.
 */
void CTLUpdate(void) {
    uint32_t start = COMClock();
    int c;
    while (COMClock() - start < TIME_SLICE_MS && (c = COMSerialRead()) >= 0) {
        if (c == '\n' || c == '\r') {
            command[commandLength] = '\0';
            if (commandLength > 0) {
                _Execute();
                lastCommand = COMClock();                                           // (Afterwards, as some take a while.)
            }
            commandLength = 0;
        } else if (commandLength < LINE_SIZE - 1) {
            command[commandLength++] = c;
        }
    }
    if (connected && COMClock() - lastCommand > TIMEOUT_MS) {                       // Gone quiet : the log back.
        connected = false;COMSetLogging(true);
    }
}
