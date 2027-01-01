# GW-BASIC 2026

Ported from https://github.com/evvaletov/gw-basic-2026, version 0.18.3
(Copyright 2026 Eremey Valetov, MIT license, see `LICENSE`). It is a new version
in C, based on the assembly sources released by Microsoft.

Only the interpreter was taken over, not the compiler.

`hal_retrodos.c` (screen and keyboard), `build.mk`, this file and the programs in
`examples` come from Retro-DOS. Changes in the original files, mostly marked with
`__RETRODOS__`:

- `interp.c`: `FILES` with long names, `SHELL` with COMMAND.COM
- `main.c`: a program given on the command line already runs on the BASIC screen,
  Ctrl-C does not leave BASIC. If the output goes to a file, there is only text
- `tui.c`: only scrolls what changes, and `PRINT` appears while the program is
  running. Enter takes the whole line the cursor is in, even across several screen
  lines. Umlauts
- `program_io.c`: programs without an extension get `.BAS`, as in the original
- `tokenizer.c`: `LIST` shows numbers with all digits and does not insert another
  space each time a line is edited
- `input.c`: `INPUT` asks again after wrong input, like the original
- `eval.c`, `virmem.c`: `TIMER` also counts hundredths
- `debug.c`, `hal.h`: small adjustments
- `graphics.c`: display on the screen, text in graphics, `PAINT` fills whole
  strips and stays inside the `VIEW` window, `CIRCLE` with the aspect ratio of
  the original and with arcs across 0 degrees. For this, `interp.c` has `STEP`,
  dashed lines and `GET`/`PUT` with any numeric array

Graphics are like those of a CGA card: `SCREEN 1` with 320 x 200 pixels in 4
colors and `SCREEN 2` with 640 x 200 in 2. Patterns for `PAINT` are missing.
Sound (`SOUND`, `PLAY`, `BEEP`) stays silent.
