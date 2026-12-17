// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cvvideo_module.h
//      Purpose :   The Cybervision's display : $0800-$0FFF as 64 x 32 cells of 2 x 3 blocks.
//      Date :      17th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdint.h>
#include <stdbool.h>

#define CV_CELLS_ACROSS     (64)
#define CV_CELLS_DOWN       (32)
#define CV_VIDEO_SIZE       (CV_CELLS_ACROSS * CV_CELLS_DOWN)                       // 2K : $0800-$0FFF

void CVVideoInitialise(const uint8_t *videoRam);                                    // The 2K the display reads
void CVVideoWritten(int offset);                                                    // A cell has been written (0-2047)
void CVVideoEndFrame(void);                                                         // Draw the cells written since the last
void CVVideoRedraw(void);                                                           // All of them, next frame
uint32_t CVVideoColour(int colour);                                                 // Colour 0-3 as $RRGGBB
