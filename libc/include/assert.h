// Retro-DOS, C-Bibliothek
#undef assert
#ifdef NDEBUG
#define assert(x) ((void)0)
#else
#define assert(x) ((x) ? (void)0 : __assert_fail(#x, __FILE__, __LINE__))
#endif

[[noreturn]] void __assert_fail(const char *text, const char *file, int line);
