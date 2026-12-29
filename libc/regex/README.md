# Reguläre Ausdrücke

`locale_impl.h` und diese Datei gehören zu Retro-DOS. Alle anderen Dateien
stammen unverändert aus **musl 1.1.21** (https://musl.libc.org), Ordner
`src/regex`. Dieser Teil ist TRE von Ville Laurikari. Die Lizenzen (MIT und
BSD, 2 Klauseln) stehen in `COPYRIGHT` und in den Dateien selbst.

Benutzt wird er über `<regex.h>`. Ein Zeichen ist dabei immer ein Byte.
