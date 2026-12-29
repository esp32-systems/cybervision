// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   The Cybervision emulator
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Runs the Cybervision in real time, a frame (a 60th of a second) at a time. Scroll Lock stops it, in the
//      debugger (the runtime's -debug starts it stopped), and Print Screen opens the menu. In the runtime
//      the options in help.txt can be given.
//

#include "cybervision.h"
#include "input.h"
#include "menu.h"
#include "roms_module.h"
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

static ROMFILE romFiles[] = {                                                       // In /systems/roms/cybervision
    { "cybervision2001.bin",CV_ROM_SIZE,NULL },
    { NULL,0,NULL }
};

static const char *tapeOption = NULL,*typeOption = NULL,*screenshot = NULL,*dumpFile = NULL;
static int framesOption = 0,speedOption = -1;
static bool runOption = false;
#ifdef RUNTIME
static const char *wavOption = NULL;
#endif

/**
 * @brief      Read the command line (the runtime's ; the board has none), over the settings.
 */
static void _Options(void) {
    for (int i = 0;i < COMArgumentCount();i++) {
        char *option = COMArgument(i),*value = COMArgument(i + 1);
        if (value == NULL) continue;
        if (strcmp(option,"-load") == 0) tapeOption = value;
        if (strcmp(option,"-run") == 0) { tapeOption = value;runOption = true; }
        if (strcmp(option,"-deck") == 0) CVTapeSetFast(strcasecmp(value,"real") != 0);
        if (strcmp(option,"-type") == 0) typeOption = value;
        if (strcmp(option,"-speed") == 0) speedOption = (strcasecmp(value,"max") == 0) ? 0 : atoi(value);
        if (strcmp(option,"-frames") == 0) framesOption = atoi(value);
        if (strcmp(option,"-screenshot") == 0) screenshot = value;
        if (strcmp(option,"-dump") == 0) dumpFile = value;
        #ifdef RUNTIME
        if (strcmp(option,"-wav") == 0) wavOption = value;
        #endif
    }
}

/**
 * @brief      Text from the command line, with \\n made a new line.
 */
static void _Unescape(char *out,const char *in,int size) {
    int n = 0;
    while (*in != '\0' && n < size - 1) {
        if (in[0] == '\\' && in[1] == 'n') { out[n++] = '\n';in += 2; }
        else out[n++] = *in++;
    }
    out[n] = '\0';
}

/**
 * @brief      Save the display, for -screenshot : a PPM file, red, green and blue bytes (the
 *             frame buffer is blue, green, red).
 *
 * @return     false if it can't be.
 */
static bool _SavePicture(void) {
    FILE *f = fopen(screenshot,"wb");
    if (f == NULL) { LOG("Can't write %s",screenshot);return false; }
    fprintf(f,"P6\n%d %d\n255\n",DSP_WIDTH,DSP_HEIGHT);
    const uint8_t *p = DSPGetFrameBuffer();
    for (int i = 0;i < DSP_WIDTH * DSP_HEIGHT;i++,p += 3) { fputc(p[2],f);fputc(p[1],f);fputc(p[0],f); }
    return fclose(f) == 0;
}

/**
 * @brief      Save memory, for -dump : the 4K of RAM (its second half is the screen), and the registers.
 *
 * @return     false if it can't be.
 */
static bool _SaveMemory(void) {
    FILE *f = fopen(dumpFile,"wb");
    if (f == NULL) { LOG("Can't write %s",dumpFile);return false; }
    fwrite(CVGetRAM(),1,CV_RAM_SIZE,f);
    fwrite(cpu1802.r,1,sizeof(cpu1802.r),f);
    const uint8_t r[] = { cpu1802.d,cpu1802.df,cpu1802.p,cpu1802.x,cpu1802.t,cpu1802.ie,cpu1802.q,cpu1802.ef };
    fwrite(r,1,sizeof(r),f);
    return fclose(f) == 0;
}

/**
 * @brief      Get its ROM, from the storage : it waits until it is there.
 *
 * @return     false if it never will be, or it is being closed.
 */
static bool _LoadROM(void) {
    CTLSetWaiting(true);
    if (!ROMLoad("cybervision",romFiles,CTLUpdate)) return false;
    CTLSetWaiting(false);
    return true;
}

/**
 * @brief      Run the Cybervision.
 *
 * @return     Never returns on the board.
 */
int MAINPROGRAM(void) {
    DSPInitialise();
    HIDInitialise();
    SNDInitialise();
    STGInitialise();
    if (!_LoadROM()) return 1;
    static const CTLMENU menu = { MEN_ROWS,MEN_COLUMNS,MENIsOpen,MENGetSelected,MENGetText };
    CTLSetMenu(&menu);INPInitialise();
    CVSetROM(romFiles[0].data);
    CVInitialise();
    SETLoad();
    _Options();
    if (speedOption >= 0) CVSetSpeed(speedOption);
    #ifdef RUNTIME
    if (wavOption != NULL) CVRecordSound(wavOption);
    #endif
    if (tapeOption != NULL && CVTapeInsert(tapeOption) && runOption) CVResetAndRun();
    if (typeOption != NULL) {
        static char text[2048];
        _Unescape(text,typeOption,sizeof(text));
        if (!CVTypeText((const uint8_t *)text,strlen(text))) LOG("There is no key for some of that");
    }
    #ifdef CPU_DEBUGGER
    DBGSetIdle(CTLUpdate);                                                          // Commands work in the debugger too.
    #endif
    LOG("Cybervision 2001 : Print Screen the menu, Scroll Lock the debugger");
    CVStartClock();
    while (COMAppRunning()) {
        CTLUpdate();                                                                // Commands from control.py
        if (MENUpdate()) { COMUpdate();continue; }                                  // It is open : the Cybervision is stopped
        INPUpdate();
        const int next = CVGetFrameCount() + 1;
        if (framesOption > 0 && next >= framesOption) CVDrawNextFrame();
        const bool frame = CVUpdate();
        if (frame && framesOption > 0 && next >= framesOption) break;
        COMUpdate();
    }
    CVRecordSoundEnd();
    if (screenshot != NULL && !_SavePicture()) return 1;
    if (dumpFile != NULL && !_SaveMemory()) return 1;
    return 0;
}
