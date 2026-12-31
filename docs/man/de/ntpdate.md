<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/ntpdate.md)

# NAME

**ntpdate** - die Uhr über das Netzwerk stellen

# ÜBERSICHT

**ntpdate**
\[**-q**]
\[**-w** *sekunden*]
\[*server ...*]

# BESCHREIBUNG

**ntpdate**
fragt einen Zeitserver im Internet und stellt Datum und Uhrzeit.
Antwortet ein
*server*
nicht, versucht es den nächsten.
Ohne
*server*
nimmt es die aus
*ntp.conf*.

Zeitserver wissen nicht, wo du bist, deshalb braucht
**ntpdate**
deine Zeitzone.
Sie steht in der Variablen
`TZ`
oder in der Datei
*TZ*,
geschrieben wie in Unix:
`CET-1CEST,M3.5.0,M10.5.0/3`
ist die Zeit in Deutschland mit Sommerzeit,
`UTC0`
ist die Weltzeit.

*a:&#92;autoexec.bat*
ruft
**ntpdate**
beim Start auf.

# OPTIONEN

**-q**

> Die Zeit nur zeigen, die Uhr nicht stellen.

**-w** *sekunden*

> Höchstens so viele
> *sekunden*
> auf das Netzwerk warten.

# DATEIEN

*a:&#92;dos&#92;etc&#92;ntp.conf*

> Die Zeitserver.

*a:&#92;dos&#92;etc&#92;TZ*

> Die Zeitzone.

# RÜCKGABEWERT

0

> Die Uhr ist gestellt, oder mit
> **-q**
> wurde die Zeit gezeigt.

1

> Es kam keine Antwort, oder es gibt kein Netzwerk.

2

> Eine Option ist falsch.

# BEISPIELE

	ntpdate

	ntpdate -q pool.ntp.org

# SIEHE AUCH

[date](date.md),
[host](host.md),
[time](time.md)

Retro-DOS - 31. Dezember 2026
