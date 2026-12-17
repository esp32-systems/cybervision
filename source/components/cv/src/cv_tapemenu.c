// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cv_tapemenu.c
//      Purpose :   The tape menu (F12), and the tape popup (F8).
//      Date :      17th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      F12 opens the tape menu over the Cybervision's screen, and the Cybervision stops (and
//      is silent) while it is open :
//
//          Tape            What is in the deck. ENTER chooses, DELETE empties it.
//          Position        Where the tape is. LEFT, RIGHT wind it a block ; ENTER rewinds it.
//          Deck            Fast (the bytes as soon as they are wanted), or real time, with
//                          the voice.
//          Speed           The Cybervision's own, 2 or 8 times it, or unlimited (flat out).
//          Reset           Reset the Cybervision : the tape is rewound, and the ROM loads it.
//          Reset and run   The same, and the tape's boot keys are typed as it asks for them.
//
//          Up, down        Move
//          Left, right     Change the setting (position, deck, speed)
//          ENTER           Choose
//          R               Reset
//          ESC, F12        Close it
//
//      Below them, the tape's title, note and boot keys, from its header. Choosing a tape
//      lists the directories and tapes on the storage (.cvt .wav), from where the deck's tape
//      is : up, down, Page Up, Page Down move, ENTER puts it in the deck (or goes into a
//      directory), R puts it in and then resets and runs it, ESC goes back.
//
//      F8 opens the list of tapes alone : ESC closes it.
//
//      Each change is kept in cv.cfg (cv_config.c). It is drawn with the debugger's 5 x 7
//      characters. The commit the emulator was built from is in the frame, bottom right.
//
//      From the DAI's (dai_tapemenu.c).
//

#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <stdio.h>
#include "cv_module.h"
#include "cpu_module.h"
#include "cvvideo_module.h"
#include "keyboard_module.h"
#include "usb_keycodes.h"
#include "display_module.h"
#include "sound_module.h"
#include "storage_module.h"
#include "commit.h"                                                                 // BUILD_COMMIT (made by the build)
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#define COLUMNS         (48)                                                        // Characters across
#define ROWS            (22)                                                        // and down
#define LIST_TOP        (3)                                                         // The list : its rows
#define LIST_ROWS       (15)
#define CHAR_W          (6)                                                         // A character : 5 x 7 in 6 x 9
#define CHAR_H          (9)
#define SCALE           (3)                                                         // Pixel size
#define BOX_WIDTH       ((COLUMNS + 2) * CHAR_W * SCALE)                            // With a character's border
#define BOX_HEIGHT      ((ROWS + 2) * CHAR_H * SCALE)
#define BOX_X           ((DSP_WIDTH - BOX_WIDTH) / 2)
#define BOX_Y           ((DSP_HEIGHT - BOX_HEIGHT) / 2)
#define MAX_ENTRIES     (256)

#define COLOUR_BORDER   (0x2040C0)                                                  // (Blue,
#define COLOUR_PAPER    (0x000000)                                                  // black,
#define COLOUR_INK      (0xFFFFFF)                                                  // white,
#define COLOUR_TITLE    (0xFFE040)                                                  // and yellow.)

enum { ITEM_TAPE,ITEM_POSITION,ITEM_DECK,ITEM_SPEED,ITEM_RESET,ITEM_RUN,ITEMS };

typedef struct {
    char name[FS_MAXFILENAMESIZE+1];
    bool isDirectory;
} ENTRY;

enum { CLOSED,MENU,FILES };

static int page = CLOSED;                                                           // What is shown
static bool popup = false;                                                          // From F8
static bool releasing = false;                                                      // Closed : waiting for the keys to go up
static int item = 0;                                                                // The menu's item
static char directory[FS_MAXFILENAMESIZE+1];                                        // The directory shown ("/...")
static ENTRY *entries = NULL;
static int entryCount,selected,top;
static bool wasDown[256];
static bool dirty;                                                                  // A key pressed : draw it again
static char text[ROWS][COLUMNS+1];                                                  // What is shown
static bool inverse[ROWS];                                                          // Rows shown reversed
static const char *message = "";                                                    // About the last tape chosen
static const char *speedNames[CV_SPEEDS] = { "the Cybervision's (2.52MHz)","2 times","8 times","unlimited (flat out)" };

// *******************************************************************************************
//
//                                      The directory
//
// *******************************************************************************************

static int _Compare(const void *a,const void *b) {
    const ENTRY *ea = a,*eb = b;
    if (ea->isDirectory != eb->isDirectory) return ea->isDirectory ? -1 : 1;
    return strcasecmp(ea->name,eb->name);
}

static bool _IsTape(const char *name) {
    int n = strlen(name);
    return n > 4 && (strcasecmp(name + n - 4,".cvt") == 0 || strcasecmp(name + n - 4,".wav") == 0);
}

static void _Add(const char *name,bool isDirectory) {
    strncpy(entries[entryCount].name,name,FS_MAXFILENAMESIZE);
    entries[entryCount].name[FS_MAXFILENAMESIZE] = '\0';
    entries[entryCount++].isDirectory = isDirectory;
}

//
//      Read the directory : "(empty)", then ".." and the directories, then the tapes.
//
#define ENTRY_EMPTY     (0)

static bool _ReadDirectory(void) {
    entryCount = 0;
    _Add("(empty)",false);
    if (strcmp(directory,"/") != 0) _Add("..",true);
    int first = entryCount;
    int32_t h = FSOpenDirectory(directory);
    if (h >= 0) {
        FSOBJECTINFO info;
        int32_t e;
        while (entryCount < MAX_ENTRIES && ((e = FSReadDirectory(h,&info)) == 0 || e == FSERR_BADNAME)) {
            if (e != 0 || info.name[0] == '.') continue;
            if (!info.isDirectory && !_IsTape(info.name)) continue;
            _Add(info.name,info.isDirectory);
        }
        FSCloseDirectory(h);
    }
    qsort(entries + first,entryCount - first,sizeof(ENTRY),_Compare);
    selected = top = 0;
    return h >= 0;
}

//
//      The full name of an entry : false if it is too long. Without the leading "/" for
//      the storage, but a full path on the PC (a tape from -load) keeps it.
//
static bool _FullName(char *buffer,const char *name) {
    const char *d = directory;
    if (CVTapeName()[0] != '/') d++;                                                // (Past the "/".)
    int n = strlen(d);
    if (n + strlen(name) + 2 > FS_MAXFILENAMESIZE) return false;
    strcpy(buffer,d);
    if (n > 0 && buffer[n-1] != '/') strcat(buffer,"/");
    strcat(buffer,name);
    return true;
}

//
//      Start where the deck's tape is : in the directory holding it, with it selected.
//
static void _StartAt(void) {
    message = "";
    const char *name = CVTapeName();
    if (*name == '/') name++;
    const char *slash = strrchr(name,'/');
    int n = (slash == NULL) ? 0 : slash - name;
    if (n == 0 || n + 2 > FS_MAXFILENAMESIZE) strcpy(directory,"/");
    else { directory[0] = '/';memcpy(directory + 1,name,n);directory[n + 1] = '\0'; }
    if (!_ReadDirectory()) { strcpy(directory,"/");_ReadDirectory(); }
    const char *last = (slash == NULL) ? name : slash + 1;
    if (last[0] == '\0') return;
    for (int i = ENTRY_EMPTY + 1;i < entryCount;i++) {
        if (strcasecmp(entries[i].name,last) == 0) selected = i;
    }
}

// *******************************************************************************************
//
//                                          Drawing
//
// *******************************************************************************************

static void _Print(int row,const char *s) {
    memset(text[row],' ',COLUMNS);text[row][COLUMNS] = '\0';
    int n = strlen(s);
    memcpy(text[row],s,n > COLUMNS ? COLUMNS : n);
}

//
//      Text over as many rows as it needs, up to last, broken at spaces : the next row.
//
static int _PrintWrapped(int row,int last,const char *s) {
    while (*s != '\0' && row <= last) {
        int n = strlen(s);
        if (n > COLUMNS) {
            n = COLUMNS;
            while (n > 0 && s[n] != ' ') n--;
            if (n == 0) n = COLUMNS;
        }
        char line[COLUMNS+1];
        memcpy(line,s,n);line[n] = '\0';
        _Print(row++,line);
        s += n;
        while (*s == ' ') s++;
    }
    return row;
}

//
//      A character : 5 columns of 7 dots (bit 0 the top), in a 6 x 9 space. col and row
//      count from inside the border (-1 is the border).
//
static void _DrawCharacter(uint8_t *fb,int col,int row,char c,uint32_t ink,uint32_t paper) {
    if (c < 0x20 || c > 0x7E) c = '?';
    const uint8_t *glyph = debuggerFont + (c - 0x20) * 5;
    int x = BOX_X + (col + 1) * CHAR_W * SCALE,y = BOX_Y + (row + 1) * CHAR_H * SCALE;
    uint8_t inkBytes[3] = { ink & 0xFF,(ink >> 8) & 0xFF,ink >> 16 };
    uint8_t paperBytes[3] = { paper & 0xFF,(paper >> 8) & 0xFF,paper >> 16 };
    for (int line = 0;line < CHAR_H * SCALE;line++) {
        int r = line / SCALE - 1;                                                   // (A blank line above and below.)
        uint8_t *p = fb + (y + line) * DSP_STRIDE + x * DSP_BYTES_PER_PIXEL;
        for (int i = 0;i < CHAR_W * SCALE;i++) {
            int column = i / SCALE;
            bool on = column < 5 && r >= 0 && r < 7 && (glyph[column] & (1 << r)) != 0;
            const uint8_t *b = on ? inkBytes : paperBytes;
            *p++ = b[0];*p++ = b[1];*p++ = b[2];
        }
    }
}

static const char *_TapeName(void) {
    return (CVTapeName()[0] == '\0') ? "-" : CVTapeName();
}

static void _MenuText(void) {
    char line[FS_MAXFILENAMESIZE + 48];                                             // (_Print() cuts it to fit.)
    for (int i = 0;i < ROWS;i++) _Print(i,"");
    _Print(0,"Cybervision 2001 : the tape and settings");
    for (int i = 0;i < ITEMS;i++) {
        int row = 2 + i + (i >= ITEM_RESET ? 1 : 0);                                // (A line between.)
        uint32_t at = CVTapePositionMs() / 100,length = CVTapeLengthMs() / 100;
        line[0] = '\0';
        if (i == ITEM_TAPE) snprintf(line,sizeof(line)," Tape      %s",_TapeName());
        if (i == ITEM_POSITION) snprintf(line,sizeof(line)," Position  %u.%us of %u.%us",
                                (unsigned)(at / 10),(unsigned)(at % 10),(unsigned)(length / 10),(unsigned)(length % 10));
        if (i == ITEM_DECK) snprintf(line,sizeof(line)," Deck      %s",CVTapeIsFast() ? "fast" : "real time, with the voice");
        if (i == ITEM_SPEED) snprintf(line,sizeof(line)," Speed     %s",speedNames[cvConfig.speed]);
        if (i == ITEM_RESET) snprintf(line,sizeof(line)," Reset");
        if (i == ITEM_RUN) snprintf(line,sizeof(line)," Reset and run the tape");
        _Print(row,line);
        inverse[row] = (i == item);
    }
    char value[200];
    int row = 10;
    if (CVTapeKey("title",value,sizeof(value))) row = _PrintWrapped(row,ROWS - 6,value);
    if (CVTapeKey("note",value,sizeof(value))) row = _PrintWrapped(row,ROWS - 6,value);
    if (row <= ROWS - 6 && CVTapeKey("boot",value,sizeof(value))) {
        snprintf(line,sizeof(line),"Types %.100s",value);_Print(row,line);
    }
    _Print(ROWS - 4,"LEFT RIGHT change, wind the tape");
    _Print(ROWS - 3,"ENTER choose, rewind  DELETE empty the deck");
    _Print(ROWS - 2,"R reset");
    _Print(ROWS - 1,"ESC or F12 close");
}

static void _FilesText(void) {
    char line[FS_MAXFILENAMESIZE + 32];
    snprintf(line,sizeof(line),"Tape : %s",_TapeName());
    _Print(0,line);
    _Print(1,directory);
    _Print(2,"");
    if (selected < top) top = selected;                                             // Scroll
    if (selected >= top + LIST_ROWS) top = selected - LIST_ROWS + 1;
    for (int i = 0;i < LIST_ROWS;i++) {
        int n = top + i;
        line[0] = '\0';
        if (n < entryCount) snprintf(line,sizeof(line)," %s%s",entries[n].name,entries[n].isDirectory ? "/" : "");
        _Print(LIST_TOP + i,line);
        inverse[LIST_TOP + i] = (n == selected && n < entryCount);
    }
    _Print(ROWS - 4,message);
    _Print(ROWS - 3,"ENTER put it in the deck (or open a directory)");
    _Print(ROWS - 2,"R put it in, reset and run it");
    _Print(ROWS - 1,popup ? "ESC close" : "ESC back");
}

//
//      The frame, with the commit the emulator was built from in its bottom edge, right
//      justified : drawn when it is opened, and then all the rows are.
//
static void _DrawFrame(uint8_t *fb) {
    DSPFillRect(BOX_X,BOX_Y,BOX_WIDTH,BOX_HEIGHT,COLOUR_BORDER);
    const char *commit = BUILD_COMMIT;
    int start = COLUMNS + 1 - (int)strlen(commit);
    for (int i = 0;commit[i] != '\0' && start >= 0;i++) _DrawCharacter(fb,start + i,ROWS,commit[i],COLOUR_INK,COLOUR_BORDER);
    DSPFlush(BOX_Y,BOX_HEIGHT);
}

//
//      Draw what has changed : only the rows that are different, each over the old one
//      (nothing is cleared first, which would flash).
//
static void _Draw(bool all) {
    static char shownText[ROWS][COLUMNS+1];                                         // What is on the display
    static bool shownInverse[ROWS];
    memset(inverse,0,sizeof(inverse));
    if (page == MENU) _MenuText(); else _FilesText();
    uint8_t *fb = DSPGetFrameBuffer();
    if (fb == NULL) return;
    if (all) _DrawFrame(fb);
    for (int row = 0;row < ROWS;row++) {
        if (!all && inverse[row] == shownInverse[row] && strcmp(text[row],shownText[row]) == 0) continue;
        uint32_t ink = (row == 0) ? COLOUR_TITLE : COLOUR_INK,paper = COLOUR_PAPER;
        if (inverse[row]) { uint32_t t = ink;ink = paper;paper = t; }
        for (int col = 0;col < COLUMNS;col++) _DrawCharacter(fb,col,row,text[row][col],ink,paper);
        DSPFlush(BOX_Y + (row + 1) * CHAR_H * SCALE,CHAR_H * SCALE);
        strcpy(shownText[row],text[row]);shownInverse[row] = inverse[row];
    }
}

// *******************************************************************************************
//
//                                      Keys and choosing
//
// *******************************************************************************************

static bool _Pressed(uint8_t key) {                                                 // Newly down
    bool down = KBDIsUSBKeyDown(key);
    bool pressed = down && !wasDown[key];
    wasDown[key] = down;
    dirty |= pressed;
    return pressed;
}

static bool _AnyKeyDown(void) {
    for (int i = 4;i < 256;i++) if (KBDIsUSBKeyDown(i)) return true;                // (0-3 : none, errors.)
    return false;
}

static void _Close(void) {
    page = CLOSED;releasing = true;
    SNDMute(false);
    CVVideoRedraw();                                                                // The whole screen again.
}

//
//      On the PC, ESC closes the window : not while a menu is open.
//
static void _EscapeCloses(bool on) {
    #ifdef RUNTIME
    SYSSetEscapeCloses(on);
    #endif
}

static void _Open(int what) {
    _EscapeCloses(false);
    page = what;popup = (what == FILES);
    SNDMute(true);
    for (int i = 0;i < 256;i++) wasDown[i] = KBDIsUSBKeyDown(i);                    // Only keys pressed from now.
    if (what == FILES) _StartAt();
    _Draw(true);
}

//
//      Reset, and type the tape's boot keys : then the menu closes.
//
static void _ResetAndRun(void) {
    char boot[128];
    CVReset();
    if (CVTapeKey("boot",boot,sizeof(boot)) && !CVTypeBoot(boot)) LOG("The tape's boot line can't be typed");
    _Close();
}

//
//      The tape or directory selected. run : reset and run it too.
//
static void _ChooseFile(bool run) {
    ENTRY *e = &entries[selected];
    char name[FS_MAXFILENAMESIZE+1];
    if (selected == ENTRY_EMPTY) {
        if (run) return;
        CVTapeEject();
    } else if (strcmp(e->name,"..") == 0) {                                         // Up a directory
        if (run) return;
        char *slash = strrchr(directory,'/');
        if (slash == directory) slash[1] = '\0'; else *slash = '\0';
        _ReadDirectory();
        return;
    } else if (e->isDirectory) {                                                    // Into a directory
        if (run) return;
        int n = strlen(directory);
        if (n + strlen(e->name) + 2 > FS_MAXFILENAMESIZE) return;
        if (directory[n-1] != '/') strcat(directory,"/");
        strcat(directory,e->name);
        _ReadDirectory();
        return;
    } else {                                                                        // A tape
        if (!_FullName(name,e->name)) return;
        if (!CVTapeInsert(name)) { message = "That isn't a tape this can read";return; }
    }
    CVConfigSave();
    if (run) _ResetAndRun();
    else if (popup) _Close();
    else page = MENU;
}

static void _ChooseItem(void) {
    if (item == ITEM_TAPE) { page = FILES;_StartAt(); }
    if (item == ITEM_POSITION) CVTapeRewind();
    if (item == ITEM_RESET) { CVReset();_Close(); }
    if (item == ITEM_RUN) _ResetAndRun();
}

//
//      Change the setting selected, to the one before (-1) or after (1).
//
static void _ChangeItem(int step) {
    if (item == ITEM_POSITION) { CVTapeWind(step);return; }
    if (item == ITEM_DECK) CVTapeSetFast(!CVTapeIsFast());
    else if (item == ITEM_SPEED) cvConfig.speed = (cvConfig.speed + CV_SPEEDS + step) % CV_SPEEDS;
    else return;
    CVConfigSave();
}

static void _MenuKeys(void) {
    if (_Pressed(KEY_UP) && item > 0) item--;
    if (_Pressed(KEY_DOWN) && item < ITEMS - 1) item++;
    if (_Pressed(KEY_DELETE) && item == ITEM_TAPE) { CVTapeEject();CVConfigSave(); }
    if (_Pressed(KEY_LEFT)) _ChangeItem(-1);
    if (_Pressed(KEY_RIGHT)) _ChangeItem(1);
    if (_Pressed(KEY_ENTER) || _Pressed(KEY_KPENTER)) _ChooseItem();
    if (page == MENU && _Pressed(KEY_R)) { CVReset();_Close(); }
    if (page == MENU && (_Pressed(KEY_ESC) || _Pressed(KEY_F12))) _Close();
}

static void _ListKeys(void) {
    if (_Pressed(KEY_UP) && selected > 0) selected--;
    if (_Pressed(KEY_DOWN) && selected < entryCount - 1) selected++;
    if (_Pressed(KEY_PAGEUP)) selected = (selected > LIST_ROWS) ? selected - LIST_ROWS : 0;
    if (_Pressed(KEY_PAGEDOWN)) selected = (selected + LIST_ROWS < entryCount) ? selected + LIST_ROWS : entryCount - 1;
    if (dirty) message = "";
    if (_Pressed(KEY_ENTER) || _Pressed(KEY_KPENTER)) _ChooseFile(false);
    else if (_Pressed(KEY_R)) _ChooseFile(true);
    else if (_Pressed(KEY_ESC) || (popup && _Pressed(KEY_F8))) { if (popup) _Close(); else page = MENU; }
}

/**
 * @brief      The tape menu (F12) and the tape popup (F8). Call it each time round the
 *             main loop.
 *
 * @return     true if one is open : the Cybervision should not run.
 */
bool CVTapeMenuUpdate(void) {
    if (releasing) {                                                                // So the Cybervision doesn't get them.
        releasing = _AnyKeyDown();
        if (releasing) return true;
        _EscapeCloses(true);
        for (int i = 0;i < 256;i++) wasDown[i] = false;
    }
    if (page == CLOSED) {
        bool f12 = _Pressed(KEY_F12),f8 = _Pressed(KEY_F8);
        #ifdef CPU_DEBUGGER
        if (DBGIsShowing()) return false;                                           // (F8 is its own there.)
        #endif
        if (!(f12 || f8) || !STGIsAvailable()) return false;
        if (entries == NULL) entries = malloc(sizeof(ENTRY) * MAX_ENTRIES);
        if (entries == NULL) return false;
        _Open(f12 ? MENU : FILES);
        return true;
    }
    dirty = false;
    int was = page;
    if (page == MENU) _MenuKeys(); else _ListKeys();
    if (page != CLOSED && (dirty || page != was)) _Draw(page != was);
    return true;
}
