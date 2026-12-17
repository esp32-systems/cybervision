// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cv_config.c
//      Purpose :   cv.cfg : the tape menu's choices, kept on the storage.
//      Date :      17th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      cv.cfg is text, a setting a line, written by the tape menu whenever one is changed :
//
//          speed 1                 1 (the Cybervision's), 2, 8 times it, or unlimited
//          deck fast               fast or real (real time, with the voice)
//          tape games/escape.cvt   What is in the deck (a line not there : empty)
//
//      Lines it doesn't know are ignored. The command line's options are used over it. The
//      tape's position isn't kept : starting is a reset, which rewinds it.
//

#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <stdio.h>
#include "cv_module.h"
#include "storage_module.h"

#define CONFIG_FILE     "cv.cfg"
#define CONFIG_MAX      (1024)                                                      // The file, at most

CVCONFIG cvConfig;                                                                  // 0 : the real speed, fast, empty

static const char *speedNames[CV_SPEEDS] = { "1","2","8","unlimited" };

int CVSpeedFromName(const char *name) {
    for (int i = 0;i < CV_SPEEDS;i++) if (strcasecmp(name,speedNames[i]) == 0) return i;
    return -1;
}

/**
 * @brief      The frames run in each 60th of a second (unlimited : as many as can be, 0).
 */
int CVSpeedFrames(CVSPEED speed) {
    return (speed == CV_SPEED_2) ? 2 : (speed == CV_SPEED_8) ? 8 : (speed == CV_SPEED_UNLIMITED) ? 0 : 1;
}

/**
 * @brief      A line of cv.cfg : "name value".
 */
static void _Line(char *line) {
    while (isspace((unsigned char)*line)) line++;
    char *value = line;
    while (*value != '\0' && !isspace((unsigned char)*value)) value++;
    if (*value != '\0') *value++ = '\0';
    while (isspace((unsigned char)*value)) value++;
    int n = strlen(value);
    while (n > 0 && isspace((unsigned char)value[n-1])) value[--n] = '\0';
    if (strcasecmp(line,"speed") == 0 && CVSpeedFromName(value) >= 0) cvConfig.speed = CVSpeedFromName(value);
    if (strcasecmp(line,"deck") == 0) cvConfig.realTime = strcasecmp(value,"real") == 0;
    if (strcasecmp(line,"tape") == 0 && n < (int)sizeof(cvConfig.tape)) strcpy(cvConfig.tape,value);
}

/**
 * @brief      Read cv.cfg into cvConfig.
 *
 * @return     false if there is none (cvConfig is then as it was).
 */
bool CVConfigLoad(void) {
    if (!STGIsAvailable()) return false;
    int32_t h = FSOpen(CONFIG_FILE);
    if (h < 0) return false;
    static char text[CONFIG_MAX + 1];
    int32_t n = FSRead(h,text,CONFIG_MAX);
    FSClose(h);
    if (n < 0) return false;
    text[n] = '\0';
    cvConfig.tape[0] = '\0';
    char *line = text;
    while (*line != '\0') {
        char *end = line + strcspn(line,"\r\n");
        bool last = (*end == '\0');
        *end = '\0';
        if (line[0] != '#') _Line(line);
        line = last ? end : end + 1;
    }
    return true;
}

/**
 * @brief      Write cvConfig, with what is in the deck now, to cv.cfg.
 *
 * @return     false if it couldn't be written.
 */
bool CVConfigSave(void) {
    if (!STGIsAvailable()) return false;
    cvConfig.realTime = !CVTapeIsFast();
    strncpy(cvConfig.tape,CVTapeName(),sizeof(cvConfig.tape) - 1);
    char text[FS_MAXFILENAMESIZE + 64];
    int n = snprintf(text,sizeof(text),"speed %s\ndeck %s\n",speedNames[cvConfig.speed],cvConfig.realTime ? "real" : "fast");
    if (cvConfig.tape[0] != '\0') n += snprintf(text + n,sizeof(text) - n,"tape %s\n",cvConfig.tape);
    if (FSCreate(CONFIG_FILE) < 0) return false;
    int32_t h = FSOpen(CONFIG_FILE);
    if (h < 0) return false;
    bool ok = FSWrite(h,text,n) == n;
    FSClose(h);
    return ok;
}
