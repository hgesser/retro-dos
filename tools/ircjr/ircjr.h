// SPDX-License-Identifier: GPL-3.0-or-later
// 2026-12-30: Changed for Retro-DOS, see README.md
/*

   mTCP Ircjr.h
   Copyright (C) 2008-2026 Michael B. Brutman (mbbrutman@gmail.com)
   mTCP web page: http://www.brutman.com/mTCP


   This file is part of mTCP.

   mTCP is free software: you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation, either version 3 of the License, or
   (at your option) any later version.

   mTCP is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with mTCP.  If not, see <http://www.gnu.org/licenses/>.


   Description: Some common defines and inline functions for IRCjr

   Changes:

   2011-05-27: Initial release as open source software

*/


#ifndef _IRCJR_H
#define _IRCJR_H



// Configuration

#define INPUT_ROWS (3)
#define SCBUFFER_MAX_INPUT_LEN (240)



// Common defines and utilities


#include <stdint.h>
#include <stdio.h>
#include "bdos.h"
#include "mtcp.h"

// The original beeps if a key does not make sense.  We have no sound.
#define ERRBEEP( )

static inline void fillUsingWord( void *target, uint16_t fillWord, uint16_t len ) {
  uint16_t *t = (uint16_t *)target;
  while ( len-- ) *t++ = fillWord;
}


// Colors

extern uint8_t scErr;          // Error messages
extern uint8_t scNormal;       // Normal text
extern uint8_t scBright;       // Bright/Bold
extern uint8_t scReverse;      // Black on white
extern uint8_t scServerMsg;    // Message from the IRC server
extern uint8_t scUserMsg;      // Input from the local user
extern uint8_t scOtherUserMsg; // Message from an IRC user
extern uint8_t scActionMsg;    // Used for CTCP ACTION
extern uint8_t scTitle;        // Title - used only at startup
extern uint8_t scLocalMsg;     // For locally injected messages (like help, stats)

extern uint8_t scBorder;       // Border lines on help window
extern uint8_t scCommandKey;   // Used in help menu


extern uint8_t ColorScheme;


extern uint8_t mIRCtoCGAMap[];



#endif
