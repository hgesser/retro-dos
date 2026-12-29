// Retro-DOS, C-Bibliothek
// fcntl.h: Dateien ohne Puffer öffnen, der Rest steht in io.h. Zeilenenden
// werden hier nie umgewandelt, O_BINARY ist darum ohne Wirkung
#pragma once

#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR   2
#define O_CREAT  0x0100
#define O_TRUNC  0x0200
#define O_EXCL   0x0400
#define O_APPEND 0x0800             // beginnt am Ende
#define O_BINARY 0x8000

int open(const char *path, int flags, ...);
