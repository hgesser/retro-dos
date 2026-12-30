// SPDX-License-Identifier: GPL-3.0-or-later
// utils.cpp: words and configuration files for programs from mTCP
//
// getNextToken comes from mTCP, src/TCPLIB/UTILS.CPP,
// Copyright (C) 2006-2026 Michael B. Brutman (mbbrutman@gmail.com),
// https://www.brutman.com/mTCP. The rest belongs to Retro-DOS

#include <ctype.h>
#include <netname.h>
#include <string.h>
#include "mtcp.h"

static FILE *config;

FILE *Utils::openCfgFile(const char *name)
{
    char path[128];
    snprintf(path, sizeof path, "%s%s", NET_CONFIG, name);
    closeCfgFile();
    config = fopen(path, "r");
    return config;
}

void Utils::closeCfgFile(void)
{
    if (config) fclose(config);
    config = 0;
}

int8_t Utils::getAppValue(const char *key, char *val, uint16_t size)
{
    char line[512], word[64];
    *val = 0;
    if (!config || fseek(config, 0, SEEK_SET) != 0) return -1;
    while (fgets(line, sizeof line, config)) {
        size_t n = strlen(line);
        while (n > 0 && isspace((unsigned char)line[n - 1])) line[--n] = 0;
        char *rest = getNextToken(line, word, sizeof word);
        if (!rest || stricmp(word, key) != 0) continue;
        while (isspace((unsigned char)*rest)) rest++;
        strncpy(val, rest, size - 1);
        val[size - 1] = 0;
        return 0;
    }
    return 1;
}

char *Utils::getNextToken( char *input, char *target, uint16_t bufLen ) {

  if ( input == NULL ) {
    *target = 0;
    return NULL;
  }

  // Skip leading whitespace
  int l = strlen(input);
  int i=0;
  while ( (i<l) && (isspace(input[i])) ) {
    i++;
  }

  if ( i == l ) {
    *target=0;
    return NULL;
  }

  /*
  int j=0;
  // We are at the first non-space char
  for ( ; (i<l) && (!isspace(input[i])); i++,j++ ) {
    if ( j < bufLen ) target[j] = input[i];
  }
  */


  // State machine
  //
  // Normal        -> Quote                -> QuoteSeen
  // Normal        -> Space                -> Delimeter found, bail out
  // Normal        -> Normal Char          -> Normal: (Add char to str)
  // QuoteSeen     -> Normal Char or Space -> InQuoteRegion: (Add char to str)
  // QuoteSeen     -> Quote                -> Normal: (add quote to str)
  // InQuoteRegion -> Normal Char or Space -> InQuoteRegion: (Add char to str)
  // InQuoteRegion -> Quote                -> InQ_QSeen
  // InQ-QSeen     -> Normal Char          -> InQuoteRegion: (Add quote and char to str)
  // InQ-QSeen     -> Space                -> Delimeter found, bail out
  // InQ-QSeen     -> Quote                -> InQuoteRegion: (add quote to str)


  // We are at the first non-space character

  enum States { Normal, QuoteSeen, InQuoteRegion, InQuoteRegionQuoteSeen, DelimFound };

  States st = Normal;
  int j=0;

  for ( ; i<l; i++ ) {

    switch (st) {
      case Normal: {
        if ( input[i] == '"' ) { st = QuoteSeen; break; }
        if ( isspace( input[i] ) ) { st = DelimFound; break; }
        if ( j < bufLen) target[j++] = input[i];
        break;
      }
      case QuoteSeen: {
        if ( input[i] == '"' ) {
          st = Normal;
          if ( j < bufLen ) target[j++] = '"';
          break;
        }
        st = InQuoteRegion;
        if ( j < bufLen ) target[j++] = input[i];
        break;
      }
      case InQuoteRegion: {
        if ( input[i] == '"' ) {
          st = InQuoteRegionQuoteSeen;
          break;
        }
        if ( j < bufLen ) target[j++] = input[i];
        break;
      }
      case InQuoteRegionQuoteSeen: {
        if ( isspace( input[i] ) ) {
          st = DelimFound;
          break;
        }
        if ( input[i] == '"' ) {
          st = InQuoteRegion;
          if ( j < bufLen ) target[j++] = '"';
          break;
        }
        st = InQuoteRegion;
        if ( j < bufLen ) target[j++] = '"';
        if ( j < bufLen ) target[j++] = input[i];
        break;
      }
      case DelimFound: break;
    }

    if ( st == DelimFound ) break;

  }

  if ( j < bufLen ) {
    target[j] = 0;
  }
  else {
    target[bufLen-1] = 0;
  }

  if ( i == l ) {
    return NULL;
  }

  return &input[i];
}
