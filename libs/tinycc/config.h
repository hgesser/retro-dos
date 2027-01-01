/* config.h: written by hand for Retro-DOS, in place of the one from configure */
#define TCC_VERSION "0.9.28rc"
#define TCC_TARGET_ARM64 1
#define TCC_TARGET_RETRODOS 1
#define CONFIG_TCC_SEMLOCK 0        /* no threads */
#define CONFIG_TCC_BACKTRACE 0      /* these need signals */
#define CONFIG_TCC_BCHECK 0
#define CONFIG_TCC_PREDEFS 0        /* read include/tccdefs.h at run time */
#define CONFIG_TCC_STATIC 1         /* no dlopen() */
/* Everything is in one directory, the one of tcc.com */
#ifdef __RETRODOS__
extern const char *tcc_directory(void);
#define CONFIG_TCCDIR tcc_directory()
#endif
#define CONFIG_TCC_SYSINCLUDEPATHS "{B}/include"
#define CONFIG_TCC_LIBPATHS "{B}/lib"
#define CONFIG_TCC_CRTPREFIX "{B}/lib"
