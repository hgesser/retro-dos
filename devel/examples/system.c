// system.c: one source for several systems. The compilers define macros that tell for which
// one the program is made
// Retro-DOS: tcc system.c       macOS or Linux: cc system.c -o system

#include <stdio.h>

#ifdef __RETRODOS__
#include <bdos.h>
#include <screen.h>
#define SYSTEM "Retro-DOS"
#elif defined __APPLE__
#define SYSTEM "macOS"
#elif defined __linux__
#define SYSTEM "Linux"
#else
#define SYSTEM "an unknown system"
#endif

#ifdef __TINYC__                // first, because others pretend to be GCC
#define COMPILER "TCC"
#elif defined __clang__
#define COMPILER "Clang"
#elif defined __GNUC__
#define COMPILER "GCC"
#else
#define COMPILER "an unknown compiler"
#endif

int main(void)
{
    printf("Made for %s with %s\n", SYSTEM, COMPILER);
#ifdef __RETRODOS__
    struct drive_info info;     // function 36h of the BDOS, 0 = current drive
    if (bdos_call2(0x36, 0, (uint64_t)&info) == 0)
        printf("Free on this drive: %lu MB\n", (unsigned long)(info.free / 1000000));
    printf("The screen has %d x %d characters\n", SCREEN_WIDTH, SCREEN_HEIGHT);
#endif
    return 0;
}
