// Retro-DOS, C-Bibliothek
#pragma once

extern int errno;

#define ENOENT  2       // Datei oder Pfad nicht gefunden
#define ESRCH   3
#define EINTR   4       // kommt hier nie vor
#define EIO     5
#define ENOEXEC 8       // kein Programm für Retro-DOS
#define EBADF   9
#define ENOMEM  12
#define EACCES  13
#define EEXIST  17
#define EXDEV   18      // anderes Laufwerk
#define ENODEV  19
#define EINVAL  22
#define EMFILE  24      // zu viele offene Dateien
#define ENOSPC  28
#define ESPIPE  29
#define EDOM    33
#define ERANGE  34
#define ENOSYS  38      // gibt es hier nicht
#define EFAULT  14
#define ENOTEMPTY 39    // Verzeichnis ist nicht leer
