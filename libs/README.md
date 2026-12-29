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

Die übernommenen Dateien sind unverändert, es fehlen nur nicht gebrauchte. Von
Retro-DOS stammen darin `zlib/gzguts.h`, `xz/config.h` und `xz/signal.h`.
