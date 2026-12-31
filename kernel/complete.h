// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// complete.h: complete names of files, programs and manual pages

#pragma once

#define WORD_SIZE 256

// What is being completed. Stays the same while only Tab is pressed
struct completion {
    int  start;                 // the word starts here in the line
    enum { COMPLETE_FILE, COMPLETE_DIR, COMPLETE_PROGRAM, COMPLETE_PAGE } kind;
    char word[WORD_SIZE];       // as typed, without quotes
    char name[WORD_SIZE];       // last name found, empty = none yet
};

// Find the word in the line that ends at position cursor
void complete_begin(struct completion *c, const char *text, int cursor);
// Take the next matching name in alphabetical order, or the previous one with
// direction = -1. out receives what replaces the word in the line, and has room
// for size characters. 0 = found
int  complete_next(struct completion *c, int direction, char *out, int size);
