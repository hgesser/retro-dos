# NC

This is NCN 0.8 (Network Commander for DOS), a file manager in the style of
Norton Commander 5.5, adapted for Retro-DOS. Copyright 2026 Kopf2k.

Source: https://sourceforge.net/projects/dos-smb-commander/, commit b598c4d
of November 15, 2026.

**License:** Mozilla Public License 2.0, see `LICENSE`. It covers everything in
this directory, including the changes and the new files.

## Changes for Retro-DOS (December 2026)

Missing are: network (SMB and FTP), archives (ZIP, 7z, RAR), mouse, graphics modes
and the disassembler for x86 programs. Changed files have a note at the
beginning, the others are unchanged. Comments of the original are in German.

- `retrodos.c`, `retrodos.h`: screen and keyboard, instead of `kbd.c` and
  `gfx.c`. Also placeholders for what does not exist here
- `vfs.c`: access to the drives, rewritten for the BDOS. The path checks and
  error texts come from the original
- `dialogs.c`: choosing a drive, system information, configuration (from `net.c`)
- `hexview.c`: new hex view instead of `hiew.c`
- `+`, `-` and `*` select groups even without a numeric keypad
- Hidden files only appear if the configuration says so
- The language follows `LANG`: German after `set LANG=de`, otherwise English.
  `NCN_LANG` and the choice in the configuration take precedence

## Other files

- `lang_en.inc`: English texts, generated in the original from `nc/lang_en.txt`
  with `python3 tools/sprache.py bauen lang_en.inc`. New texts are in
  `lang_en_retrodos.inc`
- `ncn.mnu`, `ncn.ext`, `tools.mnu`: user menu (F2), assignment of extensions to
  programs and the "Tools" menu. On the drive they are next to `nc.com`, and
  `NCN.INI` is created there on exit
