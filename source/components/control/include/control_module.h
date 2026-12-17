// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      control_module.h
//      Purpose :   Control of the Cybervision from the PC, over the serial link, interface.
//      Date :      11th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include "common_module.h"

void CTLUpdate(void);                                                               // Do any commands that have come.
bool CTLIsPaused(void);                                                             // The Cybervision is paused (PAUSE). 
