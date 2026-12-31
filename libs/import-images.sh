#!/bin/bash
# Retro-DOS
# SPDX-License-Identifier: GPL-2.0-or-later
#
# import-images.sh: take over the libraries that read pictures from the directory with
# the unpacked source archives:
#
#     bash libs/import-images.sh DIRECTORY
#
# Copies what is needed to read PNG, JPEG and WebP, unchanged. The headers that
# describe the system are filled in here

set -e
from=$(cd "$1" && pwd)
cd "$(dirname "$0")"

# copy TARGET SOURCE FILE...
copy() {
    to=$1; dir=$from/$2; shift 2
    for f; do
        mkdir -p "$(dirname "$to/$f")"
        cp "$dir/$f" "$to/$f"
    done
}

# ---- libpng ----

copy png libpng-1.6.59 LICENSE png.h pngconf.h pngdebug.h pnginfo.h pngpriv.h pngstruct.h \
    png.c pngerror.c pngget.c pngmem.c pngpread.c pngread.c pngrio.c pngrtran.c \
    pngrutil.c pngset.c pngtrans.c \
    arm/{arm_init,filter_neon_intrinsics,palette_neon_intrinsics}.c
# Without everything for writing
sed -E '/PNG_(WRITE|SIMPLIFIED_WRITE|SAVE_INT_32|CONVERT_tIME|TIME_RFC1123)/d' \
    "$from/libpng-1.6.59/scripts/pnglibconf.h.prebuilt" > png/pnglibconf.h

# ---- libjpeg-turbo ----

# The files in src/wrapper read others in src, once for every number of bits
j=libjpeg-turbo-3.2.2
copy jpeg $j LICENSE.md README.ijg \
    $(cd "$from/$j" && ls src/j*.h simd/*.h simd/arm/*.h) \
    src/{jaricom,jcomapi,jdapimin,jdarith,jdatasrc,jdhuff,jdicc,jdinput,jdlhuff}.c \
    src/{jdmarker,jdmaster,jdphuff,jerror,jmemmgr,jmemnobs,jpeg_nbits,jstdhuff}.c \
    src/{jdapistd,jdcoefct,jdcolor,jdcolext,jdcol565,jddctmgr,jddiffct,jdlossls}.c \
    src/{jdmainct,jdmerge,jdmrgext,jdmrg565,jdpostct,jdsample,jutils}.c \
    src/{jidctflt,jidctfst,jidctint,jidctred,jquant1,jquant2}.c \
    src/wrapper/template.c \
    src/wrapper/{jdapistd,jddiffct,jdcolor,jdlossls,jdmainct,jdpostct,jdsample,jutils}-{8,12,16}.c \
    src/wrapper/{jdcoefct,jddctmgr,jdmerge,jidctflt,jidctfst,jidctint,jidctred,jquant1,jquant2}-{8,12}.c \
    simd/jsimd.c simd/arm/aarch64/{jccolext-neon,jchuff-neon,jsimdcpu}.c \
    $(cd "$from/$j" && ls simd/arm/*.c)

# fill IN OUT: what CMake does. Every #cmakedefine not named here is off
fill() {
    sed -E -e 's/@JPEG_LIB_VERSION@/62/; s/@VERSION@/3.2.2/' \
        -e 's/@LIBJPEG_TURBO_VERSION_NUMBER@/3002002/; s/@COPYRIGHT_YEAR@/2009-2026/' \
        -e 's/@BUILD@/retrodos/; s/@CMAKE_PROJECT_NAME@/libjpeg-turbo/; s/@SIZE_T@/8/' \
        -e 's/@HIDDEN@//; s/@INLINE@/inline __attribute__((always_inline))/' \
        -e 's/@THREAD_LOCAL@//; s/@SIMD_ARCHITECTURE@/ARM64/' \
        -e 's/^#cmakedefine (D_ARITH_CODING_SUPPORTED|WITH_SIMD) 1/#define \1 1/' \
        -e 's/^#cmakedefine (HAVE_BUILTIN_CTZL|HAVE_VLD1.*)$/#define \1/' \
        -e 's/^#cmakedefine (.*)/\/* \1 is off *\//' \
        "$from/$j/$1" > "$2"
}
fill src/jconfig.h.in         jpeg/jconfig.h
fill src/jconfigint.h.in      jpeg/jconfigint.h
fill src/jversion.h.in        jpeg/jversion.h
fill simd/arm/neon-compat.h.in jpeg/neon-compat.h

# ---- libwebp, only for reading ----

w=libwebp-1.6.0
copy webp $w COPYING PATENTS AUTHORS \
    $(cd "$from/$w" && ls src/dec/*.[ch] src/dsp/*.h src/utils/*.h) \
    src/webp/{decode,encode,format_constants,mux_types,types}.h \
    src/dsp/{alpha_processing,dec,filters,lossless,rescaler,upsampling,yuv}{,_neon}.c \
    src/dsp/{cpu,dec_clip_tables}.c \
    src/utils/{bit_reader,color_cache,filters,huffman,quant_levels_dec}_utils.c \
    src/utils/{random,rescaler,thread}_utils.c src/utils/{palette,utils}.c
