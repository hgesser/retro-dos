// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
#undef assert
#ifdef NDEBUG
#define assert(x) ((void)0)
#else
#define assert(x) ((x) ? (void)0 : __assert_fail(#x, __FILE__, __LINE__))
#endif

#ifdef __cplusplus
extern "C"
#endif
[[noreturn]] void __assert_fail(const char *text, const char *file, int line);
