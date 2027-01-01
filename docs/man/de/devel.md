<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/devel.md)

# NAME

**devel** - ein Laufwerk für eigene Programme vorbereiten

# ÜBERSICHT

**devel**
*laufwerk*

# BESCHREIBUNG

Laufwerk A: vergisst Änderungen, eigene Programme gehören deshalb auf ein anderes
*laufwerk*.
**devel**
legt dort diese Verzeichnisse an, wenn es sie noch nicht gibt:

*d:&#92;local&#92;src*

> Quelltexte.

*d:&#92;local&#92;bin*

> Fertige Programme.
> Sie starten aus jedem Verzeichnis.

*d:&#92;local&#92;include*

> Header deiner eigenen Bibliotheken.

*d:&#92;local&#92;lib*

> Die Bibliotheken selbst.

Außerdem setzt es die Variablen, die
[tcc](tcc.md)
braucht.
Nach dem Ausschalten sind sie weg, am besten steht der Befehl also in deiner
*autoexec.bat*.
**devel**
ist eine Batchdatei, eine andere muss es deshalb mit
`call`
starten.

# UMGEBUNG

`CPATH`

> Verzeichnis mit deinen Headern.

`LIBRARY_PATH`

> Verzeichnis mit deinen Bibliotheken.

`PATH`

> Bekommt als letztes das Verzeichnis mit deinen Programmen.

`HOME`

> Das
> *laufwerk*,
> wenn es nicht schon gesetzt ist.

# DATEIEN

*a:&#92;dos&#92;devel*

> Der Compiler und alles, was dazugehört.

*a:&#92;dos&#92;devel&#92;examples*

> Beispiele.
> Kopiere sie, bevor du sie änderst oder übersetzt.

# BEISPIELE

	devel d:

	cd d:\local\src

	copy a:\dos\devel\examples\*.*

In der
*autoexec.bat*:

	call devel d:

# SIEHE AUCH

[call](call.md),
[edit](edit.md),
[make](make.md),
[path](path.md),
[set](set.md),
[tcc](tcc.md)

Retro-DOS - 1. Januar 2027
