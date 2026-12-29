# GW-BASIC 2026

Portiert von https://github.com/evvaletov/gw-basic-2026, Version 0.18.3
(Copyright 2026 Eremey Valetov, MIT-Lizenz, siehe `LICENSE`). Das ist eine
Neufassung in C nach den Assembler-Quellen, die Microsoft freigegeben hat.

Übernommen ist nur der Interpreter, nicht der Compiler.

Von Retro-DOS stammen `hal_retrodos.c` (Bildschirm und Tastatur), `build.mk`,
diese Datei und die Programme in `examples`. In den übernommenen Dateien
geändert, meist mit `__RETRODOS__` markiert:

- `interp.c`: `FILES` mit langen Namen, `SHELL` mit COMMAND.COM
- `main.c`: ein Programm aus der Kommandozeile läuft schon auf dem
  BASIC-Bildschirm, Strg-C verlässt BASIC nicht
- `tui.c`: rollt nur, was sich ändert. Enter übernimmt die ganze Zeile, in der
  der Cursor steht, auch über mehrere Bildschirmzeilen. Umlaute
- `program_io.c`: Programme ohne Endung bekommen `.BAS`, wie beim Original
- `tokenizer.c`: `LIST` zeigt Zahlen mit allen Stellen und fügt nicht bei
  jedem Bearbeiten ein Leerzeichen ein
- `input.c`: `INPUT` fragt bei falschen Angaben noch einmal, wie das Original
- `eval.c`, `virmem.c`: `TIMER` zählt auch Hundertstel
- `debug.c`, `hal.h`: kleine Anpassungen

- `graphics.c`: Anzeige auf dem Bildschirm, Text in der Grafik, `PAINT` füllt
  ganze Streifen und bleibt im Fenster von `VIEW`, `CIRCLE` mit dem
  Seitenverhältnis des Originals und mit Bögen über 0 Grad hinweg. In
  `interp.c` dazu `STEP`, gestrichelte Linien und `GET`/`PUT` mit jedem
  Zahlenfeld

Grafik gibt es wie bei einer CGA-Karte: `SCREEN 1` mit 320 x 200 Pixeln in 4
Farben und `SCREEN 2` mit 640 x 200 in 2. Muster für `PAINT` fehlen. Ton
(`SOUND`, `PLAY`, `BEEP`) bleibt stumm.
