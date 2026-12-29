// Retro-DOS, C-Bibliothek
#pragma once

int unlink(const char *path);
int isatty(int handle);                     // 1 = Tastatur oder Bildschirm
int access(const char *path, int mode);     // 0 = vorhanden, 2 = beschreibbar
