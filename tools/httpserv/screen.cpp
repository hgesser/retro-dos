// SPDX-License-Identifier: GPL-3.0-or-later
// 2026-12-30: Changed for Retro-DOS, see README.md
/*

   mTCP HTTPServ Screen.cpp
   Copyright (C) 2014-2026 Michael B. Brutman (mbbrutman@gmail.com)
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


   Description: Screen handling functions for the http server.

*/


#include <errno.h>
#include <screen.h>
#include <stdarg.h>
#include <string.h>
#include <time.h>

#include "screen.h"
#include "httpserv.h"


// Variables shared (extern) (extern) (extern) (extern) (extern) (extern) (extern) (extern) (extern) with the main program.

int      ScreenCols = 0, ScreenRows = 0;  // Detected at startup
bool     ScreenNeedsPainting;             // Used by the paintScreenIfNeeded macro


// Locals

uint8_t   Screen_errorColor;


// Virtual screen buffer
//
// Scrolling the dispaly takes time on a slow machine and it can make things
// hurt performance.  To improve performance on slow machines we make all
// screen writes to a virtual buffer.  The virtual buffer is copied onto the
// real video buffer on demand, usually twice a second.  This allows us to
// minimize the performance hit from scrolling.
//
// If you use the BIOS_SCREEN_WRITES option you save some memory by not
// creating the virtual buffer, but all of your screen writes will happen
// in real-time through the BIOS.  On faster machines this is not a problem,
// but on older machines this is going to hurt.

// Retro-DOS: the library has such a buffer (see screen.h), so VirtualBuffer is its
// part below the status line.

#define VirtualBuffer (screen[2])

// Static messages

static const char InternalLoggingError[] = "<INTERNAL LOGGING ERROR>";


// Local function prototypes

static void myCprintf( uint8_t x, uint8_t y, uint8_t attr, const char *fmt, ... )
                       __attribute__((format(printf, 4, 5)));


void initScreen( void ) {
  if ( ServicePort ) return;
  Screen_errorColor = 0xC;
  ScreenCols = SCREEN_WIDTH;
  ScreenRows = SCREEN_HEIGHT;
  ScreenNeedsPainting = false;
  drawStaticArea( );
}


// Back to normal output, below what is on the screen

void endScreen( void ) {
  if ( ServicePort ) return;
  screen_cursor( 0, ScreenRows-1, 1 );
  screen_leave( );
  fputs( "\n", stdout );
}


/*
          1         2         3         4         5         6         7
01234567890123456789012345678901234567890123456789012345678901234567890123456789
mTCP HTTPServ: Connects: 00000 Active: 00 Objs Served: 000000    Alt-H for Help
*/

void drawStaticArea( void ) {
  // Clear the screen.
  for ( int i=0; i < ScreenRows * ScreenCols; i++ ) screen[0][i] = 0x0720;
  screen_cursor( 0, 0, 0 );

  // Draw status and separator lines
  myCprintf(  0, 0, 0x1F, "mTCP HTTPServ:" );
  myCprintf( 15, 0, 0x0F, "Connects:" );
  myCprintf( 32, 0, 0x0F, "Active:" );
  myCprintf( 43, 0, 0x0F, "Objs Served:" );
  myCprintf( 66, 0, 0x0F, "Alt-H for Help" );

  for ( int i=0; i < ScreenCols; i++ ) {
    screen[1][i] = 0x07C4;
  }

  myCprintf( 17, 1, 0x7, "[ Verbose:   ]" );
}

void redrawStatusLine( void ) {
  if ( ServicePort ) return;

  myCprintf( 25, 0, 0x07, "%6u", SessionCounter );
  myCprintf( 40, 0, 0x07, "%2d", ActiveClients );
  myCprintf( 56, 0, 0x07, "%6u", ObjectsServed );

  myCprintf( 28, 1, 0x07, "%u", Verbosity );

}


// paintScreen
//
// The library only prints what has changed.

void paintScreen( void ) {
  if ( !ServicePort ) screen_update( );
  ScreenNeedsPainting = false;
}


// flushLogs_private
//
// The macros use this under the covers.  In this context flush means flush the
// in memory logs buffer; we do not need to do a C runtime flush which would
// take longer.  (Add that if you are crashing and need the log messages to
// be fully up to date.)
//
// Don't call this unless you know you have a log file and bytes to write.
// Not have a log file is fatal.  Not having bytes to write is just a waste of
// CPU cycles.  (If you have bytes to write then you have a log file.)

void flushLogs_private( void ) {

  // Empty it first, because a message about an error goes there, too.
  uint16_t bytes = LogFileBufferBytes;
  LogFileBufferBytes = 0;

  uint16_t rc = fwrite( LogFileBuffer, 1, bytes, LogFile );

  if ( rc != bytes ) {
    int lclErrno = errno;
    addToScreen( MSG_ERROR, "Error writing to log file, errno: %d\n", lclErrno );
    Shutdown = 2;
  }


}


// Buffer space used for writing logs and updating the screen.  This buffer
// space is used by addToScreen and myCprintf so make sure that they do not
// call each other.

char logLineBuffer[LOGFILE_MAX_ENTRY_SIZE];

// Number of chars in the timestamp to skip when writing to disk logs
#define SCREEN_TIMESTAMP_CHARS (9)


// addToScreen
//
// addToScreen is the primary method of logging activity, writing both to the
// screen and the log file if active.  If the mTCP trace log is active the
// messages will go there too.

void addToScreen( uint8_t flags, const char *fmt, ... ) {

  // Generally, if the message is to be logged and the log is open then write
  // the message.  This applies even if the user has the lowest level of
  // verbosity set; the log still gets everything even if it is not displayed
  // on the screen.  DEBUG messages are the exception; we don't log those
  // unless the user is actively looking at them.  It would create a lot of
  // noise in the log if we did.

  // Shortcut for DEBUG messages; if the user isn't looking at them then we
  // don't display them or log them.

  if ( ((flags & 0x3) == MSG_DEBUG) && (Verbosity < MSG_DEBUG) ) return;


  int bytesOut = 0;

  struct tm now = {};

  if ( !(flags & MSG_FLAG_NO_TS) ) {
    time_t t = time( NULL );
    now = *localtime( &t );
    bytesOut = sprintf( logLineBuffer, "%02u:%02u:%02u ", now.tm_hour, now.tm_min, now.tm_sec );
  }

  // Remember where the text of the user message starts.
  int16_t userMsgStartPos = bytesOut;

  va_list ap;
  va_start( ap, fmt );
  bytesOut += vsnprintf( logLineBuffer+bytesOut, (LOGFILE_MAX_ENTRY_SIZE-bytesOut), fmt, ap );
  va_end( ap );

  if ( bytesOut > (LOGFILE_MAX_ENTRY_SIZE-1) ) {
    // Truncated output - better than nothing
    logLineBuffer[LOGFILE_MAX_ENTRY_SIZE-1] = 0;
    bytesOut = (LOGFILE_MAX_ENTRY_SIZE-1);
  }
  else if ( bytesOut < 0 ) {
    // Internal error - find and fix this!
    strcpy( logLineBuffer, InternalLoggingError );
    bytesOut = sizeof(InternalLoggingError) - 1;
  }

  if ( !(flags & MSG_FLAG_NOLOG) ) {

    if ( (LogFile != NULL) && (!LogFilePaused) ) {

      int rc;

      if ( !(flags & MSG_FLAG_NO_TS) ) {

        // This timestamp includes the date too.

        rc = sprintf( (LogFileBuffer + LogFileBufferBytes),
                       "%04d-%02d-%02d %02d:%02d:%02d ",
                       now.tm_year + 1900, now.tm_mon + 1, now.tm_mday,
                       now.tm_hour, now.tm_min, now.tm_sec );

        LogFileBufferBytes += rc;

      }

      rc = sprintf( (LogFileBuffer + LogFileBufferBytes), "%s", (logLineBuffer + userMsgStartPos) );
      LogFileBufferBytes += rc;

      flushLogsIfNeeded( );

      // This is good when debugging but it can crush performance.
      #ifdef HTTPSRV_CONSISTENCY_CHECK
      flushLogs_private( );
      fflush( LogFile );
      #endif

    }


  }


  if ( (flags & 0x3) > Verbosity ) return;

  // Every visit starts the service again, so at first it only tells about errors.
  // Otherwise the messages of the kernel would soon be gone from the buffer of dmesg.
  if ( ServicePort ) {
    // With "medium" there is one line for each request, "high" shows everything.
    uint8_t level = flags & 0x3;
    if ( (level == MSG_ERROR) || (ServiceStarted && (level < Verbosity) ) ) {
      fputs( logLineBuffer + userMsgStartPos, stdout );
      if ( (bytesOut == 0) || (logLineBuffer[bytesOut-1] != '\n') ) fputs( "\n", stdout );
      fflush( stdout );
    }
    return;
  }


  // Figure out the screen attr to use.  Things that do not
  // go to the logfile get highlighted.  Errors have higher
  // priority than highlighting.

  uint16_t attr = 0x7;

  if ( flags & MSG_FLAG_NOLOG ) attr = 0xF;
  if ( (flags & 0x3) == MSG_ERROR ) attr = Screen_errorColor;


  attr = attr << 8;

  int x = 0;

  for ( int i = 0; i <= bytesOut; i++ ) {

    // If the user did not terminate with a new line we are going to help them.
    bool last = i == bytesOut;
    if ( last && (x == 0) ) break;

    uint8_t c = last ? 10 : logLineBuffer[i];

    if ( (c == 10) || (x == ScreenCols) ) {
      memmove( VirtualBuffer, VirtualBuffer + ScreenCols, (ScreenRows-3) * ScreenCols * sizeof(uint16_t) );
      for ( int k = 0; k < ScreenCols; k++ ) VirtualBuffer[ (ScreenRows-3) * ScreenCols + k ] = 0x0720;
      x = 0;
    }

    if ( c != 10 ) VirtualBuffer[ (ScreenRows-3) * ScreenCols + x++ ] = attr | c;
  }

  ScreenNeedsPainting = true;

}


// This is not much of a cprintf - it doesn't handle new lines.  The primary
// use is for updating the status line.  It uses the same formatting buffer
// as the logger does, so don't let the logger use this.

static void myCprintf( uint8_t x, uint8_t y, uint8_t attr, const char *fmt, ... ) {

  va_list ap;
  va_start( ap, fmt );
  int bytesOut = vsnprintf( logLineBuffer, LOGFILE_MAX_ENTRY_SIZE, fmt, ap );
  va_end( ap );

  if ( bytesOut > (LOGFILE_MAX_ENTRY_SIZE-1) ) {
    // Truncated output - better than nothing
    logLineBuffer[LOGFILE_MAX_ENTRY_SIZE-1] = 0;
  }
  else if ( bytesOut < 0 ) {
    // Internal error - find and fix this!
    strcpy( logLineBuffer, InternalLoggingError );
    bytesOut = sizeof(InternalLoggingError) - 1;
  }

  for ( int i = 0; logLineBuffer[i] && (x + i < ScreenCols); i++ ) {
    screen[y][x + i] = attr << 8 | (uint8_t)logLineBuffer[i];
  }

  // Only the lines above VirtualBuffer are written here
  ScreenNeedsPainting = true;
}
