// Retro-DOS, C-Bibliothek
// errno.c: Fehlernummern und Meldungen

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "internal.h"

int errno = 0;

int __set_errno(int64_t error)
{
    switch (error) {
        case ERR_NOT_FOUND:
        case ERR_PATH:      errno = ENOENT;     break;
        case ERR_DRIVE:     errno = ENODEV;     break;
        case ERR_TOO_MANY:  errno = EMFILE;     break;
        case ERR_NOT_EMPTY: errno = ENOTEMPTY;  break;
        case ERR_CURRENT:
        case ERR_ACCESS:    errno = EACCES;     break;
        case ERR_HANDLE:    errno = EBADF;      break;
        case ERR_SEEK:
        case ERR_NAME:
        case ERR_INVALID:   errno = EINVAL;     break;
        case ERR_FORMAT:
        case ERR_VERSION:   errno = ENOEXEC;    break;
        case ERR_MEMORY:    errno = ENOMEM;     break;
        case ERR_FULL:      errno = ENOSPC;     break;
        case ERR_EXISTS:    errno = EEXIST;     break;
        case ERR_DEVICE:    errno = EXDEV;      break;
        default:            errno = EIO;
    }
    return -1;
}

char *strerror(int error)
{
    switch (error) {
        case 0:         return "Kein Fehler";
        case ENOENT:    return "Datei nicht gefunden";
        case EIO:       return "Ein-/Ausgabefehler";
        case EBADF:     return "Datei ist nicht offen";
        case ENOEXEC:   return "Kein Programm für dieses Retro-DOS";
        case ENOMEM:    return "Zu wenig Speicher";
        case EACCES:    return "Zugriff verweigert";
        case EEXIST:    return "Name ist schon vergeben";
        case EXDEV:     return "Verschiedene Laufwerke";
        case ENODEV:    return "Laufwerk nicht gefunden";
        case EINVAL:    return "Ungültige Angabe";
        case EMFILE:    return "Zu viele offene Dateien";
        case ENOSPC:    return "Datenträger voll";
        case ENOTEMPTY: return "Verzeichnis ist nicht leer";
        case ENOSYS:    return "Gibt es hier nicht";
        case EDOM:      return "Wert nicht erlaubt";
        case ERANGE:    return "Zahl zu groß";
    }
    return "Unbekannter Fehler";
}

void perror(const char *s)
{
    int error = errno;
    if (s && *s) fprintf(stderr, "%s: ", s);
    fprintf(stderr, "%s\n", strerror(error));
}

void __assert_fail(const char *text, const char *file, int line)
{
    fprintf(stderr, "%s:%d: assert(%s) trifft nicht zu\n", file, line, text);
    abort();
}
