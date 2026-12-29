// Retro-DOS
// config.h: was es gibt und was nicht. Sonst erzeugt das Skript configure
// diese Datei. Neben Retro-DOS brauchen wir sie auch für den Mac, dort
// übersetzt mkmagic die Regeln

#define VERSION "5.48"
#define BUILTIN_ELF 1
#define ELFCORE 1

#define HAVE_UNISTD_H 1
#define HAVE_STDINT_H 1
#define HAVE_INTTYPES_H 1
#define HAVE_STRNDUP 1
#define HAVE_STRTOF 1
#define HAVE_ASPRINTF 1
#define HAVE_VASPRINTF 1
#define HAVE_MKSTEMP 1

#ifdef __RETRODOS__
#define MAGIC "\\dos\\magic.mgc"
#define HAVE_FORK 1             // nur dann entpackt er. fork selbst
#define HAVE_SYS_WAIT_H 1       // misslingt immer, siehe retrodos/unix.c
#define HAVE_ZLIB_H 1
#define ZLIBSUPPORT 1
#define HAVE_BZLIB_H 1
#define BZLIBSUPPORT 1
#define HAVE_LZMA_H 1
#define XZLIBSUPPORT 1
#else
#define MAGIC "magic.mgc"
#define HAVE_FORK 0
#define HAVE_PREAD 1
#define HAVE_DPRINTF 1
#define HAVE_STRLCPY 1
#define HAVE_STRLCAT 1
#define HAVE_STRCASESTR 1
#define HAVE_GETLINE 1
#define HAVE_ASCTIME_R 1
#define HAVE_CTIME_R 1
#define HAVE_GMTIME_R 1
#define HAVE_LOCALTIME_R 1
#define HAVE_FMTCHECK 1
#define HAVE_GETOPT_H 1
#define HAVE_STRUCT_OPTION 1
#define HAVE_GETOPT_LONG 1
#endif
