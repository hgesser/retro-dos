// SPDX-License-Identifier: GPL-3.0-or-later
/*

   mTCP Netcat.cpp
   Copyright (C) 2006-2026 Michael B. Brutman (mbbrutman@gmail.com)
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


   Description: Netcat for DOS.

   Changes:

   2026-12-30: Changed for Retro-DOS, see README.md
   2011-05-27: Initial release as open source software
   2015-01-18: Minor change to Ctrl-Break and Ctrl-C handling.

*/



// Netcat for Dos.  This version only supports TCP ports.
//
// The RECV_INTERFACE define needs some explanation.  My original TCP
// code did not have a ring buffer for incoming data - it expected the
// user app to read raw packets instead of calling something that looks
// like a recv syscall.  This is faster because it avoids a memcpy, but
// it is more error prone because a user might forget to return the buffer
// to the TCP stack, thus running it out of incoming buffers.
//
// If RECV_INTERFACE is set we'll tell the TCP stack to setup a receive
// buffer for incoming data, which is how a normal user would expect
// to get data from a socket.  If it is not set, we make the code snarf
// data from raw packets.  Both options are present so that I can exercise
// both code paths to maintain them.
//
// Data is sent using a pretty low level interface too.  Don't program
// like this in your own apps. :-)  (This is the only app I have that
// still uses these interfaces.  They might not exist in future versions.)



// Netcat user interface
//
// Text mode
//
// The default behavior is to read and write stdin and stdout in text mode.
// This means that when CR/LF is read it will be changed to just a newline
// (LF) character, and when a newline (NL) is written it will be written as
// CR/LF.
//
//   Read from stdin: CR/LF -> NL (LF) -> NL (LF) received on remote side
//   Recv from socket: NL (LF) -> NL (LF) -> CR/LF written to stdout
//
// If you desire the NL to be sent as CR/LF then use the -telnet_nl option.
//
//   Read from stdin: CR/LF -> NL (LF) -> CR/LF received on remote side
//   Recv from socket: CR/LF -> NL (LF) -> CR/LF written to stdout
//
// Text mode also interprets Ctrl-Z as EOF.
//
//
// Binary mode
//
// No interpretation of CR/LF or NL at all - everything is read and written
// as is.  The -telnet_nl option is not valid.  Ctrl-Z is not interpreted.
//
//   Read from stdin: CR/LF -> CR/LF -> CR/LF
//   Recv from socket: CR/LF -> CR/LF -> CR/LF



// Keyboard handling
//
// Keyboard handling is close to the way that reading from stdin works.
// The key difference is in the Enter key.
//
//   BINARY mode: Enter generates a CR.
//   Text mode: Enter generates a Unix style NL (LF)
//   Text mode with Telnet: Enter generates Telnet style NL (CR/LF)
//
// Pressing Ctrl-M or pressing Ctrl-J generates CR and LF directly
// with no translation.  (LF may still be interpreted as a NL
// on the other side.)
//
// Retro-DOS: In text mode a line is sent when it is complete, like on Unix.
// Until then Backspace corrects it.  Ctrl-Z and Alt-X send what is there.
// BINARY mode and -char send every key at once.




//
// Default is that if the other side closes we exit the loop and close
//   right away.  Need a flag to override this behavior so that we close
//   only when stdin runs out.
//
// Default is that when we run out of stdin we close our half of the
//   connection.  Need a flag to determine how long to wait for the other
//   side to acknowledge our close before exiting the read loop and forcing
//   the socket closed.



// Return codes:
// 0 - All good (or at least mostly worked)
// 1 - Args or setup error
// 2 - TCP/IP initialization failed
// 3 - Connectivity error
// 4 - Session timeout or error after starting.  (Ctrl-Break, send err, etc.)

#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mtcp.h"



// RECV_INTERFACE adds another layer of buffering, which is more
// convenient for the user but slower.  Use this option for testing,
// but leave it turned off for performance.

// Retro-DOS: always on, there is no other way to get the data.

#define RECV_INTERFACE
uint16_t RCV_BUF_SIZE = 8192;





#define CR (13)   // Carriage return
#define LF (10)   // Line feed
#define NL (10)   // Unix style newline


// Function prototypes

static void parseArgs( int argc, char *argv[] );
static void parseEnv( void );
static void shutdown( int rc );
static void checkStdinStdout( void );

static int8_t  writeOutput( uint8_t *outputBuffer, uint16_t outputBufferLen );
static void    echoKey( uint8_t c );
static int8_t  sendKeys( TcpSocket *s, const uint8_t *keys, uint16_t len );
static int     readInput( uint8_t *buffer, uint16_t bufferLen );


// Global vars and flags

char     ServerAddrName[80];     // Server name
uint16_t ServerPort;             // Only used when we are a client.
uint16_t LclPort = 0;            // Local port to use for our socket (0 means not set)

int8_t   Listening = -1;         // Are we the server (1) or the client (0)?

uint8_t  Verbose = 0;            // Verbose mode flag
uint8_t  BinaryMode = 0;         // Are we in ASCII (default) or BINARY mode?
uint8_t  Telnet_NL = 0;          // Are we sending newlines as CR/LF?
uint8_t  SendEveryKey = 0;       // Do not wait for the end of the line
uint8_t  LocalEcho = 1;          // Are we providing local echo?
uint32_t WaitAfterClose = 0;     // How long to wait for incoming data after stdin closes (in ms)
int8_t   CloseOnRemoteClose = 1; // Close immediately if other side closes
uint8_t  Silent = 0;             // Suppress all output unless it comes from the socket
uint32_t SessionTimeout = 0;     // Kill the session after this many milliseconds.  (0 does nothing.)


// Internal flags and vars

uint8_t  IsStdinFile = 0;
uint8_t  IsStdoutFile = 0;

uint32_t TotalBytesReceived = 0;
uint32_t TotalBytesSent     = 0;

// Can be overridden by environment variables
uint16_t READ_BUF_SIZE  = 8192;  // Size of buffer used for reading stdin
uint16_t WRITE_BUF_SIZE = 8192;  // Size of buffer used for writing stdout




// Used for outgoing data
typedef struct {
  TcpBuffer b;
  uint8_t data[1460];
} DataBuf;




// Ctrl-Break and Ctrl-C handlers.

// Check this flag once in a while to see if the user wants out.
volatile uint8_t CtrlBreakDetected = 0;

void ctrlBreakHandler( ) {
  CtrlBreakDetected = 1;
}

void ctrlCHandler( ) {
  // Do Nothing - Ctrl-C is a legal character
}



static char CopyrightMsg1[] = "mTCP Netcat by M Brutman (mbbrutman@gmail.com) (C)opyright 2007-2026\n";
static char CopyrightMsg2[] = "Version: " __DATE__ "\n\n";


int main( int argc, char *argv[] ) {

  parseEnv( );

  if ( Silent == 0 ) fprintf( stderr, "%s  %s", CopyrightMsg1, CopyrightMsg2 );

  parseArgs( argc, argv );


  // Allocate buffer space early to see if we have enough memory.

  uint8_t *fileReadBuffer = (uint8_t *)malloc( READ_BUF_SIZE );
  uint8_t *fileWriteBuffer = (uint8_t *)malloc( WRITE_BUF_SIZE );

  if ( (fileReadBuffer == NULL) || (fileWriteBuffer == NULL) ) {
    if ( Silent == 0 ) fprintf( stderr, "\nFailed to allocate file buffers - try reducing them.\n" );
    exit(1);
  }


  // Initialize TCP/IP

  if ( Utils::parseEnv( ) != 0 ) {
    exit(2);
  }

  if ( Utils::initStack( 2, TCP_SOCKET_RING_SIZE, ctrlBreakHandler, ctrlCHandler ) ) {
    if ( Silent == 0 ) fprintf( stderr, "\nFailed to initialize TCP/IP - exiting\n" );
    exit(2);
  }


  // From this point forward you have to call the shutdown( ) routine to
  // exit because we have the timer interrupt hooked.



  // Find out if we are interactive or redirecting to files.  (Note that
  // stdin and stdout are handled independently.)
  checkStdinStdout( );


  // Some debug output
  if ( Verbose ) {
    fprintf( stderr, "IsStdinFile: %s  IsStdoutFile: %s  BinaryMode: %s  Telnet_NL: %s\n", (IsStdinFile?"yes":"no"), (IsStdoutFile?"yes":"no"), (BinaryMode?"yes":"no"), (Telnet_NL?"yes":"no") );
    fprintf( stderr, "Close after Close received: %s  Wait seconds after stdin closes: %u\n", (CloseOnRemoteClose?"yes":"no"), WaitAfterClose );
    fprintf( stderr, "File read buffer: %u  File write buffer: %u  TCP recv buffer: %u\n\n", READ_BUF_SIZE, WRITE_BUF_SIZE, RCV_BUF_SIZE );
  }


  // WaitAfterClose and SessionTimeout should be in milliseconds
  WaitAfterClose = WaitAfterClose * 1000ul;
  SessionTimeout = SessionTimeout * 1000ul;

  TcpSocket *mySocket;

  int8_t rc = -1;
  if ( Listening == 0 ) {

    if ( Silent == 0 ) fprintf( stderr, "Resolving server address - press Ctrl-C to abort\n\n" );

    IpAddr_t serverAddr;

    if ( Dns::resolve( ServerAddrName, serverAddr, 1 ) != 0 ) {
      if ( Silent == 0 ) fprintf( stderr, "Error resolving server: %s\n", mtcp_error( ) );
      shutdown( 3 );
    }

    mySocket = TcpSocketMgr::getSocket( );

    mySocket->setRecvBuffer( RCV_BUF_SIZE );

    if ( Silent == 0 ) fprintf( stderr, "Server resolved to %d.%d.%d.%d - connecting\n\n", serverAddr[0], serverAddr[1], serverAddr[2], serverAddr[3] );

    rc = mySocket->connect( LclPort, serverAddr, ServerPort, 10000 );
  }
  else {

    if ( Silent == 0 ) fprintf( stderr, "Waiting for a connection on port %u. Press [ESC] to abort.\n\n", LclPort );

    TcpSocket *listeningSocket = TcpSocketMgr::getSocket( );
    if ( listeningSocket->listen( LclPort, RCV_BUF_SIZE ) != 0 ) {
      if ( Silent == 0 ) fprintf( stderr, "Cannot listen: %s\n", mtcp_error( ) );
      shutdown( 3 );
    }

    // Listen is non-blocking.  Need to wait
    while ( 1 ) {

      if ( CtrlBreakDetected ) {
        rc = -1;
        break;
      }

      Utils::processPackets( );

      mySocket = TcpSocketMgr::accept( );
      if ( mySocket != NULL ) {
        listeningSocket->close( );
        TcpSocketMgr::freeSocket( listeningSocket );
        rc = 0;
        break;
      }

      if ( biosIsKeyReady( ) ) {

        char c = biosKeyRead( );

        if ( (c == 27) || (c == 3) ) {
          rc = -1;
          break;
        }
      }


    }


  }

  if ( rc != 0 ) {
    if ( Silent == 0 ) fprintf( stderr, "Socket open failed%s%s\n", CtrlBreakDetected || Listening ? "" : ": ",
                                CtrlBreakDetected || Listening ? "" : mtcp_error( ) );
    shutdown( 3 );
  }

  if ( Listening == 0 ) {
    if ( Silent == 0 ) fprintf( stderr, "Connected!\n\n" );
  }
  else {
    if ( Silent == 0 ) fprintf( stderr, "Connection received from %d.%d.%d.%d:%u\n\n",
             mySocket->dstHost[0], mySocket->dstHost[1],
             mySocket->dstHost[2], mySocket->dstHost[3],
             mySocket->dstPort );
  }



  // By this point we have a connection ...

  clockTicks_t startTime = TIMER_GET_CURRENT( );

  int maxPacketSize = MyMTU - TCP_HEADERS;


  uint8_t errorStop = 0;
  uint8_t remoteClosed = 0;
  uint8_t stdinClosed = 0;

  clockTicks_t stdinClosedTime = 0;

  uint16_t bytesRead = 0;
  uint16_t bytesToRead = WRITE_BUF_SIZE; // Bytes to read from socket

  uint16_t bytesToSend = 0;
  uint16_t bytesSent = 0;

  uint8_t  endOfInputFile = 0;

  uint8_t  isKeyCached = 0;  // Keyboard handling - did we have a keystroke?
  uint8_t  keyLine[1024];    // What the user has typed, but we have not sent yet
  uint16_t keyLineLen = 0;

  uint16_t cachedKey = 0;      // Saved keystroke, if we have one.


  clockTicks_t loopStart = TIMER_GET_CURRENT( );

  while ( 1 ) {

    if ( CtrlBreakDetected ) {
      if ( Silent == 0 ) fprintf( stderr, "\nNetcat: Ctrl-C detected\n" );
      errorStop = 2;
      break;
    }

    if ( SessionTimeout) {
      if ( Timer_diff( loopStart, TIMER_GET_CURRENT() ) > TIMER_MS_TO_TICKS(SessionTimeout) ) {
        errorStop = 5;
        break;
      }
    }

    // Service the connection
    Utils::processPackets( );


    // Process incoming packets first.
    if ( remoteClosed == 0 ) {

      // If our stdin closed already then we will only take bytes from the
      // socket for a limited time.  (The default is 0, so this will normally
      // trip quickly.
      if ( stdinClosed ) {
        if ( Timer_diff( stdinClosedTime, TIMER_GET_CURRENT( ) ) > TIMER_MS_TO_TICKS(WaitAfterClose) ) {
          // Wait time is exceeded.  Break out of the main loop.
          break;
        }
      }


      while ( 1 ) {

        int16_t recvRc = mySocket->recv( fileWriteBuffer+bytesRead, bytesToRead );

        if ( recvRc > 0 ) {

          TotalBytesReceived += recvRc;
          bytesRead += recvRc;
          bytesToRead -= recvRc;

          if ( (bytesToRead == 0) || (IsStdoutFile == 0) ) {
            if ( writeOutput( fileWriteBuffer, bytesRead ) != 0 ) {
              errorStop = 1;
              break;
            }
            bytesToRead = WRITE_BUF_SIZE;
            bytesRead = 0;
          }
        }
        else {
          // No data or an error - break this local receive loop
          // if ( recvRc < 0 ) {
          //   if ( mySocket->isClosed( ) ) {
          //     // It is only an error if the socket really went closed.
          //     errorStop = 3;
          //   }
          // }
          break;
        }

      }


      // If we exited the receive loop early because of an error, break out
      // of the main loop.
      if ( errorStop ) break;


      remoteClosed = mySocket->isRemoteClosed( );

      if ( remoteClosed ) {
        if ( Verbose ) fprintf( stderr, "\nNetcat: Remote side closed: " );
        if ( CloseOnRemoteClose ) {
          // User wants to hang around after the other side closes.
          if ( Verbose ) fprintf( stderr, "Closing our side\n" );
          if ( IsStdinFile && (stdinClosed == 0) ) errorStop = 7;
          break;
        }
        else {
          if ( Verbose ) fprintf( stderr, "-nocorc used, leaving our side open!\n" );
        }
      }

    }
    else {
      // It is possible that the other side closed before we did, or even
      // simultaneously.  If they are closed already and we are closed,
      // then leave the main loop.
      if ( stdinClosed ) break;
    }



    // Check for keyboard input.

    if ( (isKeyCached == 0) && biosIsKeyReady( ) ) {

      // We are not holding a key and a new keystroke is ready.

      uint16_t key = biosKeyRead( );
      uint8_t ekey = key >> 8;

      // Is this a special key?
      if ( (key & 0xff) == 0 ) {


        if ( ekey == 45 ) { // Alt-X
          if ( (stdinClosed == 0) && sendKeys( mySocket, keyLine, keyLineLen ) ) {
            errorStop = 4;
            break;
          }
          keyLineLen = 0;
          stdinClosed = 1;
          stdinClosedTime = TIMER_GET_CURRENT( );
          mySocket->shutdown( TCP_SHUT_WR );
          if ( Verbose ) fprintf( stderr, "\nNetcat: Local side closed\n" );
        }
        else if ( ekey == 18 ) { // Alt-E
          LocalEcho = !LocalEcho;
          if ( Silent == 0 ) fprintf( stderr, "\nNetcat: Local echo %s\n", LocalEcho ? "on" : "off" );
        }
        else if ( ekey == 31 ) { // Alt-S
          if ( Silent == 0 ) fprintf( stderr, "\nNetcat: Bytes Sent: %u  Rcvd: %u  Stdin closed: %s  Remote closed: %s\n",
                           TotalBytesSent, TotalBytesReceived, (stdinClosed?"yes":"no"), (remoteClosed?"yes":"no") );
        }
        else if ( ekey == 35 ) { // Alt-H
          if ( Silent == 0 ) fprintf( stderr, "\n\nNetcat quick help:\n" );
          if ( Silent == 0 ) fprintf( stderr, "  Alt-X: Close   Alt-E: Toggle Echo   Alt-S: Status   Ctrl-C: Exit\n\n" );
        }

      }

      else {

        // If we are being redirected from a file throw the key away.
        // If we are reading interactively from the keyboard save the
        // key

        if ( IsStdinFile == 0 ) {
          isKeyCached = 1;
          cachedKey = key;
        }

      }

    }




    // Do we have outgoing packets?

    if ( (IsStdinFile == 0) ) {

      if ( isKeyCached ) {

        // Special keys are already handled by this point, so it is a normal
        // key we are dealing with.

        isKeyCached = 0;

        uint16_t key = cachedKey;

        uint8_t keyChar = key & 0xff;
        uint8_t ekey = key >> 8;

        uint8_t tmpBuf[2];
        uint8_t tmpBufLen = 1; // Probably always one char generated
        tmpBuf[0] = keyChar;   // Probably always the original char

        if ( keyChar == 26 ) {
          if ( BinaryMode == 0 ) {
            if ( (stdinClosed == 0) && sendKeys( mySocket, keyLine, keyLineLen ) ) {
              errorStop = 4;
              break;
            }
            keyLineLen = 0;
            stdinClosed = 1;
            stdinClosedTime = TIMER_GET_CURRENT( );
            mySocket->shutdown( TCP_SHUT_WR );
            if ( Verbose ) fprintf( stderr, "\nNetcat: Local side closed\n" );
          }
          else {
            if ( Silent == 0 ) fprintf( stderr, "\nNetcat: Ctrl-Z detected and sent in binary mode.  Use Alt-X to signal EOF.\n" );
          }
        }

        else if ( (keyChar == 13) && (ekey == 0x1c) ) {
          // This is the Enter key by itself
          if ( BinaryMode == 0 ) {
            if ( Telnet_NL == 0 ) {
              // Convert to Unix NL
              tmpBuf[0] = NL;
              }
            else {
              tmpBuf[0] = CR;
              tmpBuf[1] = LF;
              tmpBufLen = 2;
            }
          }
        }


        if ( stdinClosed == 0 ) {

          if ( BinaryMode || SendEveryKey ) {
            if ( LocalEcho ) echoKey( keyChar );
            if ( sendKeys( mySocket, tmpBuf, tmpBufLen ) ) {
              errorStop = 4;
              break;
            }
          }
          else if ( keyChar == 8 ) {
            if ( keyLineLen > 0 ) {
              keyLineLen--;
              if ( LocalEcho ) echoKey( keyChar );
            }
          }
          else {
            uint8_t lineEnd = (keyChar == CR) || (keyChar == LF);

            // If the line is full only its end fits.
            if ( lineEnd || (keyLineLen < sizeof(keyLine) - 2) ) {
              memcpy( keyLine + keyLineLen, tmpBuf, tmpBufLen );
              keyLineLen += tmpBufLen;
              if ( LocalEcho ) echoKey( keyChar );
            }

            if ( lineEnd ) {
              if ( sendKeys( mySocket, keyLine, keyLineLen ) ) {
                errorStop = 4;
                break;
              }
              keyLineLen = 0;
            }
          }

        }

      }

    } // End if reading interactively


    else {

      // If we are out of data to send and we have not already encountered
      // the end of file, then try to read some more data.

      if ( (bytesToSend == 0) && (!endOfInputFile) ) {

        int inputRc = readInput( fileReadBuffer, READ_BUF_SIZE );
        if ( inputRc < 0 ) {
          errorStop = 6;
          break;
        }
        bytesToSend = inputRc;
        bytesSent = 0;
        if ( bytesToSend == 0 ) {
          endOfInputFile = 1;
          stdinClosed = 1;
          stdinClosedTime = TIMER_GET_CURRENT( );
          mySocket->shutdown( TCP_SHUT_WR );
          if ( Silent == 0 ) fprintf( stderr, "\nNetcat: EOF detected on STDIN\n" );
        }

      }

      // Push packets out


      while ( bytesToSend ) {

        if ( !mySocket->outgoing.hasRoom() ) break;

        DataBuf *buf = (DataBuf *)TcpBuffer::getXmitBuf( );

        if ( buf == NULL ) break;

        uint16_t bytesConsumed;
        uint16_t packetLen;

        if ( (BinaryMode == 1) || (Telnet_NL == 0) ) {

          bytesConsumed = maxPacketSize;
          if ( bytesToSend < maxPacketSize ) {
            bytesConsumed = bytesToSend;
          }

          memcpy( buf->data,
                  fileReadBuffer+bytesSent,
                  bytesConsumed );

          packetLen = bytesConsumed;

        }
        else {

          uint16_t offset = 0;

          uint16_t limit = maxPacketSize-1;
          if ( bytesToSend < limit ) {
            limit = bytesToSend;
          }

          // Scan for NL and add a CR if we find it.
          uint16_t i;
          for ( i=0; i < limit; i++ ) {
            if ( fileReadBuffer[bytesSent+i] == 10 ) {
              buf->data[i] = 13; buf->data[i+1] = 10; offset = 1; i++; break;
            }
            else {
              buf->data[i] = fileReadBuffer[bytesSent+i];
            }
          }

          bytesConsumed = i;
          packetLen = bytesConsumed + offset;
        }

        TotalBytesSent += packetLen;
        buf->b.setDataLen( packetLen );

        int16_t rc = mySocket->enqueue( &buf->b );
        if ( rc ) {
          if ( Silent == 0 ) fprintf( stderr, "\nNetcat: Error enqueuing packet: %d\n", rc );
          errorStop = 4;
          mySocket->shutdown( TCP_SHUT_WR );
          break;
        }

        bytesSent += bytesConsumed;
        bytesToSend -= bytesConsumed;

      }


    } // end if reading from a file

  }


  // Flush remaining socket receive buffer.

  if ( bytesRead ) {
    if ( writeOutput( fileWriteBuffer, bytesRead ) != 0 ) errorStop = 1;
  }

  if ( errorStop && (Silent == 0) ) {
    fprintf(stderr, "\nWarning: netcat ended early: " );
    switch ( errorStop ) {
      case 1: fprintf( stderr, "Probable error writing output\n\n" ); break;
      case 2: fprintf( stderr, "You pressed Ctrl-C\n\n" ); break;
      case 3: fprintf( stderr, "Error on socket receive\n\n" ); break;
      case 4: fprintf( stderr, "Error on socket send\n\n" ); break;
      case 5: fprintf( stderr, "Session timeout\n\n" ); break;
      case 6: fprintf( stderr, "Error reading stdin\n\n" ); break;
      case 7: fprintf( stderr, "The other side closed before everything was sent\n\n" ); break;
      default: fprintf( stderr, "Error code: %d\n\n", errorStop ); break;
    }
  }


  mySocket->close( );

  TcpSocketMgr::freeSocket( mySocket );


  // Compute stats

  uint32_t elapsedMs = Timer_diff( startTime, TIMER_GET_CURRENT( ) ) * 55;
  uint32_t elapsedSecs = elapsedMs / 1000;

  if ( Silent == 0 ) fprintf( stderr, "\nElapsed time: %u.%03u   Bytes sent: %u  Received: %u\n",
                   elapsedSecs, (elapsedMs%1000), TotalBytesSent, TotalBytesReceived );

  int8_t endRc = 0;
  if ( errorStop ) endRc = 4;
  shutdown( endRc );

  return 0;
}



// Retro-DOS: Text mode is done here and not in the C library.  It works like in
// DOS: lines in files and on the screen end with CR/LF, for the program only with
// a newline (LF).


// writeOutput - handles all writing to stdout
//
// In text mode every newline gets a CR, unless the other side has already sent
// one.  So incoming CR/LF pairs do not become CR/CR/LF.
//
// Returns:
//
//  0 if all goes well
// -1 on error

int8_t writeOutput( uint8_t *outputBuffer, uint16_t outputBufferLen ) {

  static uint8_t lastChar = 0;

  // If write doesn't write the full amount it is probably an error.
  if ( BinaryMode ) {
    return write( 1, outputBuffer, outputBufferLen ) == outputBufferLen ? 0 : -1;
  }

  uint8_t text[1024];
  int textLen = 0;

  for ( uint16_t i=0; i < outputBufferLen; i++ ) {
    if ( (outputBuffer[i] == LF) && (lastChar != CR) ) text[textLen++] = CR;
    text[textLen++] = lastChar = outputBuffer[i];
    if ( (textLen > (int)sizeof(text) - 2) || (i == outputBufferLen - 1) ) {
      if ( write( 1, text, textLen ) != textLen ) return -1;
      textLen = 0;
    }
  }

  return 0;
}


// echoKey - shows what the user types
//
// Not on stdout, because that may be a file for the data of the other side.

void echoKey( uint8_t c ) {
  if ( c == CR || c == LF ) fputs( "\n", stderr );
  else if ( c == 8 ) fputs( "\b \b", stderr );
  else if ( c == 9 ) fputc( ' ', stderr );      // So that Backspace removes it
  else if ( c >= 32 ) fputc( c, stderr );
  else fputc( '.', stderr );
}


// sendKeys - sends what the user has typed.  Returns -1 on error

int8_t sendKeys( TcpSocket *s, const uint8_t *keys, uint16_t len ) {

  if ( len == 0 ) return 0;

  // We send only one buffer at a time, so there is always one.
  DataBuf *buf = (DataBuf *)TcpBuffer::getXmitBuf( );
  if ( buf == NULL ) return -1;

  memcpy( buf->data, keys, len );
  buf->b.setDataLen( len );
  if ( s->enqueue( &buf->b ) != 0 ) return -1;

  TotalBytesSent += len;
  return 0;
}


// readInput - reads from a file on stdin
//
// In text mode CR/LF becomes LF, and Ctrl-Z ends the file.
//
// Returns the number of bytes, 0 at the end and -1 on error

int readInput( uint8_t *buffer, uint16_t bufferLen ) {

  static uint8_t ended = 0;

  while ( !ended ) {

    int bytes = read( 0, buffer, bufferLen - 1 );
    if ( (bytes <= 0) || BinaryMode ) return bytes;

    // Is there a LF behind a CR at the end?
    if ( buffer[bytes-1] == CR && read( 0, buffer+bytes, 1 ) == 1 ) bytes++;

    int len = 0;
    for ( int i=0; (i < bytes) && !ended; i++ ) {
      if ( buffer[i] == 26 ) ended = 1;
      else if ( (buffer[i] != CR) || (i+1 == bytes) || (buffer[i+1] != LF) ) buffer[len++] = buffer[i];
    }
    if ( len ) return len;
  }

  return 0;
}



const char *HelpText[] = {
  "\nnetcat -target <ipaddr> <port> [options]\n",
  "netcat -listen <port> [options]\n\n",
  "Options:\n",
  "  -help        Shows this help\n",
  "  -verbose     Print extra status messages\n",
  "  -bin         Treat files as binary\n",
  "  -telnet_nl   Send and receive newline (NL) as telnet newline (CR/LF)\n",
  "  -char        Send every key at once instead of whole lines\n",
  "  -noecho      Do not show what you type\n",
  "  -w <n>       How long to wait for network traffic after stdin closes\n",
  "  -nocorc      Do not Close on remote close\n",
  "  -srcport <n> Specify local port number for connections\n\n",
  "You can redirect using stdin and stdout, or use interactively.\n",
  NULL
};

void usage( void ) {
  uint8_t i=0;
  while ( HelpText[i] != NULL ) {
    fputs( HelpText[i], stderr );
    i++;
  }
  exit( 1 );
}


void errorMsg( const char *msg ) {
  fputs( msg, stderr );
  usage( );
}


static void parseArgs( int argc, char *argv[] ) {

  int i=1;
  for ( ; i<argc; i++ ) {

    if ( stricmp( argv[i], "-help" ) == 0 ) {
      usage( );
    }
    else if ( stricmp( argv[i], "-verbose" ) == 0 ) {
      Verbose = 1;
    }
    else if ( stricmp( argv[i], "-bin" ) == 0 ) {
      BinaryMode = 1;
    }
    else if ( stricmp( argv[i], "-telnet_nl" ) == 0 ) {
      Telnet_NL = 1;
    }

    else if ( stricmp( argv[i], "-target" ) == 0 ) {

      if ( Listening != -1 ) {
        errorMsg( "Specify -listen or -target, but not both\n" );
      }

      i++;
      if ( i == argc ) {
        errorMsg( "Need to provide a target server\n" );
      }

      if ( strlen( argv[i] ) >= sizeof(ServerAddrName) ) {
        errorMsg( "The name of the server is too long\n" );
      }
      strcpy( ServerAddrName, argv[i] );

      i++;
      if ( i == argc ) {
        errorMsg( "Need to provide a target port\n" );
      }

      ServerPort = atoi( argv[i] );

      Listening = 0;
    }
    else if ( stricmp( argv[i], "-listen" ) == 0 ) {

      if ( Listening != -1 ) {
        errorMsg( "Specify -listen or -target, but not both\n" );
      }

      i++;
      if ( i == argc ) {
        errorMsg( "Need to specify a port to listen on\n" );
      }

      LclPort = atoi( argv[i] );

      if ( LclPort == 0 ) {
        errorMsg( "Use a non-zero port to listen on\n" );
      }

      Listening = 1;
    }

    else if ( stricmp( argv[i], "-echo" ) == 0 ) {
      LocalEcho = 1;    // Always on in Retro-DOS, but the option still works
    }
    else if ( stricmp( argv[i], "-char" ) == 0 ) {
      SendEveryKey = 1;
    }
    else if ( stricmp( argv[i], "-noecho" ) == 0 ) {
      LocalEcho = 0;
    }

    else if ( stricmp( argv[i], "-srcport" ) == 0 ) {

      if ( Listening == -1 ) {
        errorMsg( "Specify a target to connect to first\n" );
      }
      if ( Listening == 1 ) {
        errorMsg( "The -srcport option is not valid with -listen\n" );
      }

      i++;
      if ( i == argc ) {
        errorMsg( "Need to specify a port number with -srcport\n" );
      }

      LclPort = atoi( argv[i] );
    }

    else if ( stricmp( argv[i], "-nocorc" ) == 0 ) {
      CloseOnRemoteClose = 0;
    }

    else if ( stricmp( argv[i], "-w" ) == 0 ) {
      i++;
      if ( i == argc ) {
        fprintf( stderr, "Need to specify the number of seconds with -w\n" );
        exit(1);
      }
      WaitAfterClose = atoi( argv[i] );
    }
    else if ( stricmp( argv[i], "-timeout" ) == 0 ) {
      i++;
      if ( i == argc ) {
        fprintf( stderr, "Need to specify the number of seconds with -timeout\n" );
        exit(1);
      }
      SessionTimeout = atoi( argv[i] );
    }
    else {
      fprintf( stderr, "Unknown option %s\n", argv[i] );
      usage( );
    }

  }

  if ( BinaryMode && Telnet_NL ) {
    errorMsg( "Do not specify -bin and -telnet_nl together\n" );
  }


  if ( Listening == -1 ) {
    errorMsg( "Must specify either -listen or -target\n" );
  }

}



static void parseEnv( void ) {

  char *c;
  c = getenv( "READBUF" );
  if ( c!= NULL ) {
    uint16_t tmp = atoi( c );
    if ( (tmp >= 512) && (tmp <=32768) ) READ_BUF_SIZE = tmp;
  }

  c = getenv( "WRITEBUF" );
  if ( c!= NULL ) {
    uint16_t tmp = atoi( c );
    if ( (tmp >= 512) && (tmp <=32768) ) WRITE_BUF_SIZE = tmp;
  }

  c = getenv( "NC_SILENT" );
  if ( c!= NULL ) {
    Silent = 1;
  }
}




static void shutdown( int rc ) {
  Utils::endStack( );
  Utils::dumpStats( stderr );
  exit( rc );
}



static void checkStdinStdout( void ) {
  IsStdinFile  = !isatty( 0 );
  IsStdoutFile = !isatty( 1 );
}
