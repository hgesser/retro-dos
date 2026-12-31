// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// utils/config.h: takes the place of the file from NetSurf and corrects what it assumes
// about the system

#pragma once
#include_next "utils/config.h"

#undef HAVE_SIGPIPE
#undef HAVE_MMAP
#undef WITH_MMAP
#undef HAVE_SCANDIR
#undef HAVE_DIRFD
#undef HAVE_UNLINKAT
#undef HAVE_FSTATAT
#undef HAVE_EXECINFO
#undef HAVE_MKDIR
#undef HAVE_INETATON
#undef HAVE_STRPTIME
#undef HAVE_STRFTIME
#define NO_IPV6
