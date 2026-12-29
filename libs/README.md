# Bibliotheken

`pack` gehört zu Retro-DOS: eine gemeinsame Schnittstelle für die drei
Kompressoren (`pack.h`), dazu Dateinamen (`names.h`), der Aufbau von ZIP-Dateien
(`zip.h`) und das Hauptprogramm von `gzip`, `bzip2` und `xz`.

Der Rest ist übernommen, geholt am 29. Dezember 2026:

| Ordner | Quelle | Lizenz |
|---|---|---|
| `zlib` | zlib 1.4, https://zlib.net | zlib-Lizenz, siehe `zlib/LICENSE` |
| `bzip2` | bzip2 1.0.8, https://sourceware.org/bzip2/ | nach Art von BSD, siehe `bzip2/LICENSE` |
| `xz` | liblzma aus den XZ Utils 5.8.5, https://tukaani.org/xz/ | 0BSD, siehe `xz/COPYING.0BSD` |
| `magic` | file und libmagic 5.48, https://astron.com/pub/file/ | BSD, 2 Klauseln, siehe `magic/COPYING` |

Die übernommenen Dateien sind bis auf eine Zeile unverändert, es fehlen nur
nicht gebrauchte. Von
Retro-DOS stammen darin `zlib/gzguts.h`, `xz/config.h` und `xz/signal.h`.

## magic

- Geändert ist in `file.h` die Zeile für `PATHSEP`: Mehrere Dateien mit Regeln
  trennt hier ein Strichpunkt, weil der Doppelpunkt zum Laufwerk gehört.
- `magic.h` ist `magic.h.in` mit eingesetzter Versionsnummer.
- Von Retro-DOS stammen `config.h`, der Ordner `retrodos` und die Regel
  `magic/retrodos`, an der `file` unsere Programme erkennt.
- `magic/` enthält alle Regeln als Text. `make` baut `file` auch für den Mac und
  übersetzt sie damit in `tools/file/magic.mgc`. Diese Datei kommt nach `\dos`.
- `file.c` ist das eigentliche Programm. `tools/file/main.c` löst vorher
  Platzhalter wie `*.txt` auf.
