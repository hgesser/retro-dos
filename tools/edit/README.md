# EDIT

Das ist FreeDOS EDIT 0.9c, angepasst für Retro-DOS. Es beruht auf der
Fensterbibliothek D-Flat (DFlat+). Die Autoren stehen in `contrib.txt`.

Quelle: https://github.com/boeckmann/edit, Commit 88b8960 vom 2. Juni 2025.

**Lizenz:** GNU General Public License, Version 2, siehe `COPYING`. Sie gilt
für alles in diesem Ordner, auch für die Änderungen und für `retrodos.c`.

## Änderungen für Retro-DOS (Dezember 2026)

Geänderte Dateien haben am Anfang einen Vermerk, die meisten Änderungen
stehen in `#ifdef __RETRODOS__`.

- `retrodos.c` ersetzt `console.c`, `mouse.c` und `portab.c`. Diese sprachen
  direkt mit dem BIOS und dem Bildspeicher des PC. Jetzt laufen Bildschirm und
  Tastatur über `screen.h` und `keyboard.h` aus der C-Bibliothek.
- Der Bildschirm hat 80 x 30 Zeichen.
- Pfade und Dateinamen dürfen lang sein.
- Dateien dürfen 300.000 statt 64.000 Bytes groß sein.
- Die Hilfedatei wird mit festen Zahlengrößen gelesen, denn `int` hatte
  früher 16 Bit.
- In `editbox.c` ist ein Zugriff vor den Anfang des Textes behoben.
- Es gibt keine Maus, keinen Ton und keine Umschaltung der Zeilenzahl.

## Dateien

- `build.mk`: Regeln für `make`, zusätzlich zu denen im Makefile
- `help/edit.txt`: Text der Hilfe. `huffc` und `fixhelp` machen daraus beim
  Übersetzen auf dem Mac `edit.hlp`
