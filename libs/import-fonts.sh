#!/bin/bash
# Retro-DOS
# SPDX-License-Identifier: GPL-2.0-or-later
#
# import-fonts.sh: take over FreeType and the DejaVu fonts from the directory with the
# unpacked source archives:
#
#     bash libs/import-fonts.sh DIRECTORY
#
# Copies what is needed to draw TrueType fonts, unchanged. Only the list of modules and
# the options are filled in here

set -e
from=$(cd "$1" && pwd)
cd "$(dirname "$0")"
CC=${HOST_CC:-cc}

# ---- FreeType ----

f=$from/freetype-2.15.0
mkdir -p freetype/config
cp "$f/LICENSE.TXT" "$f/docs/GPLv2.TXT" freetype/

cat > freetype/config/modules.h <<'END'
FT_USE_MODULE( FT_Module_Class, autofit_module_class )
FT_USE_MODULE( FT_Driver_ClassRec, tt_driver_class )
FT_USE_MODULE( FT_Module_Class, sfnt_module_class )
FT_USE_MODULE( FT_Renderer_Class, ft_smooth_renderer_class )
END

# Without compressed, colored and variable fonts, and without the programs in fonts that
# fit letters to the pixels: autofit does that
off='FT_CONFIG_OPTION_(ENVIRONMENT_PROPERTIES|USE_LZW|USE_ZLIB|POSTSCRIPT_NAMES'
off=$off'|ADOBE_GLYPH_LIST|MAC_FONTS|GUESSING_EMBEDDED_RFORK|INCREMENTAL|SVG)'
off=$off'|TT_CONFIG_OPTION_(EMBEDDED_BITMAPS|COLOR_LAYERS|POSTSCRIPT_NAMES|SFNT_NAMES'
off=$off'|BYTECODE_INTERPRETER|SUBPIXEL_HINTING|GX_VAR_SUPPORT|VARC|BDF)'
sed -E "s,^#define ($off)( .*)?\$,/* #define \\1 */," \
    "$f/include/freetype/config/ftoption.h" > freetype/config/options.h

# The files that the compiler needs for these
sources="src/base/ftbase.c src/base/ftdebug.c src/base/ftinit.c src/base/ftsystem.c
         src/autofit/autofit.c src/sfnt/sfnt.c src/smooth/smooth.c src/truetype/truetype.c"
for s in $sources; do
    $CC -MM -DFT2_BUILD_LIBRARY -Ifreetype/config "-DFT_CONFIG_MODULES_H=<modules.h>" \
        "-DFT_CONFIG_OPTIONS_H=<options.h>" -I"$f/include" "$f/$s"
done | tr ' \\' '\n\n' | grep "^$f/" | sort -u | while read -r file; do
    # Shorten a path like src/base/../autofit
    name=$(cd "$(dirname "$file")" && pwd)/$(basename "$file")
    name=${name#$f/}
    mkdir -p "freetype/$(dirname "$name")"
    cp "$f/$name" "freetype/$name"
done
cp "$f/include/freetype/ftadvanc.h" freetype/include/freetype/

# ---- DejaVu, for \dos\netsurf\fonts ----

d=$from/dejavu-fonts-ttf-2.37
to=netsurf/res/fonts
mkdir -p $to
cp "$d/LICENSE" $to/license.txt
for n in Sans Sans-Bold Sans-Oblique Sans-BoldOblique Serif Serif-Bold SansMono SansMono-Bold; do
    cp "$d/ttf/DejaVu$n.ttf" $to/
done
