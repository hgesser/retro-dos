// Retro-DOS, C-Bibliothek
#pragma once

#define P_WAIT 0                    // etwas anderes gibt es nicht

// Programm mit vollem Pfad starten. Die Liste beginnt mit argv[0] und
// endet mit NULL. Liefert den Rückgabewert, -1 = nicht gefunden
int spawnl(int mode, const char *program, const char *arg0, ...);
