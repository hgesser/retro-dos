<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/command.md)

# NAME

**command** - der Kommandointerpreter von Retro-DOS

# ÜBERSICHT

**command**
\[**/c** *befehl* | **/p** \[**/d**]]

# BESCHREIBUNG

COMMAND.COM liest Befehle von der Tastatur oder aus einer Batch-Datei und führt
sie aus.
Es startet zusammen mit Retro-DOS und führt zuerst
*autoexec.bat*
aus.
Es sucht diese Datei im Hauptverzeichnis aller Laufwerke, beginnend mit C:, und nimmt
die erste, die es findet.
Nur wenn es keine gibt, nimmt es die von A:, das Änderungen vergisst.
[dmesg](dmesg.md)
zeigt, welche es war.

Einige Befehle sind Teil von COMMAND.COM:
[call](call.md),
[cd](cd.md),
[cls](cls.md),
[color](color.md),
[copy](copy.md),
[date](date.md),
[del](del.md),
[dir](dir.md),
[echo](echo.md),
[exit](exit.md),
[goto](goto.md),
[if](if.md),
[md](md.md),
[move](move.md),
[path](path.md),
[pause](pause.md),
[prompt](prompt.md),
[rd](rd.md),
[rem](rem.md),
[ren](ren.md),
[set](set.md),
[shift](shift.md),
[time](time.md),
[type](type.md)
und
[ver](ver.md).
Alles andere ist der Name eines Programms oder einer Batch-Datei.
COMMAND.COM sucht es im aktuellen Verzeichnis und dann in denen von
[path](path.md).
Fehlt die Endung, probiert es
*.com*,
*.exe*
und
*.bat*
in dieser Reihenfolge.
Programme für MS-DOS laufen in
[x86](x86.md).

Ein Buchstabe mit Doppelpunkt, etwa
`c:`,
wechselt das aktuelle Laufwerk.
Groß- und Kleinschreibung spielt keine Rolle.
Namen mit Leerzeichen gehören in Anführungszeichen.

Umleitungen und Pipes:

`> datei`

> Die Ausgabe in diese Datei schreiben, eine vorhandene wird ersetzt.

`>> datei`

> Die Ausgabe an diese Datei anhängen.

`< datei`

> Die Eingabe aus dieser Datei lesen.

`a | b`

> Die Ausgabe von a wird zur Eingabe von b.
> Zuerst läuft a bis zum Ende, dann startet b.
> Dazwischen stehen die Daten in einer Datei im Verzeichnis
> `TEMP`
> oder auf Laufwerk A:.

Batch-Dateien sind Textdateien mit einem Befehl pro Zeile.
Ein
`@`
vor einem Befehl bedeutet, dass er nicht angezeigt wird.
Eine Zeile, die mit einem Doppelpunkt beginnt, ist eine Marke für
[goto](goto.md).
Vor dem Ausführen einer Zeile wird das ersetzt:

`%0`

> Name der Batch-Datei.

`%1`

> Ihr erster Parameter, und so weiter bis
> `%9`.

`%NAME%`

> Wert der Variablen NAME.

`%%`

> Ein einzelnes Prozentzeichen.

# OPTIONEN

**/c** *befehl*

> Nur diesen Befehl ausführen und dann beenden.
> Auch hier geht
> `%NAME%`.

**/p**

> *autoexec.bat*
> ausführen und für immer bleiben,
> [exit](exit.md)
> beendet dieses COMMAND.COM nicht.
> So startet Retro-DOS das erste.

**/p /d**

> Dasselbe ohne
> *autoexec.bat*.

# TASTEN

Links, Rechts

> Den Cursor bewegen.

Pos1, Ende

> Zum Anfang oder Ende der Zeile gehen.

Rückschritt, Entf

> Das Zeichen vor oder unter dem Cursor löschen.

Auf, Ab

> Frühere Zeilen, bis zu 32.

Tab, Umschalt-Tab

> Einen Namen ergänzen, nächster oder voriger Treffer.
> Aus dem ersten Wort wird ein Programm aus dem aktuellen Verzeichnis oder aus
> `PATH`,
> aus einem Wort nach
> [man](man.md)
> der Name einer Hilfeseite, sonst eine Datei oder ein Verzeichnis.

Esc

> Die Zeile löschen.

Strg-C

> Einen Befehl oder ein Programm abbrechen.

# DATEIEN

*c:&#92;autoexec.bat*

> Befehle, die beim Start ausgeführt werden, auch auf D: und so weiter.

*a:&#92;autoexec.bat*

> Dasselbe, wenn kein anderes Laufwerk diese Datei hat.

# BEISPIELE

	dir a:\dos | sort > liste.txt

	command /c dir c:\

	copy a:\autoexec.bat d:\

# SIEHE AUCH

[dmesg](dmesg.md),
[exit](exit.md),
[if](if.md),
[man](man.md),
[path](path.md),
[set](set.md),
[x86](x86.md)

Retro-DOS - 31. Dezember 2026
