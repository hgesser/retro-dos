// Retro-DOS, C library
#pragma once

#define P_WAIT 0                    // there is nothing else

// Start a program by its full path. The list begins with argv[0] and ends with
// NULL. Returns the exit code, -1 = not found
int spawnl(int mode, const char *program, const char *arg0, ...);
