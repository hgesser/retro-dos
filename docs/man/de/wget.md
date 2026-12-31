<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/wget.md)

# NAME

**wget** - eine Datei von einem Webserver laden

# ÜBERSICHT

**wget**
\[**-q**]
\[**-O** *datei*]
\[**--no-check-certificate**]
*adresse*

# BESCHREIBUNG

**wget**
lädt die Datei unter der
*adresse*
und speichert sie im aktuellen Verzeichnis.
Die Adresse beginnt mit
`http://`
oder
`https://`,
fehlt beides, benutzt
**wget**
http.
Ein anderer Port steht nach einem Doppelpunkt hinter dem Namen des Servers.

Die Datei heißt wie der letzte Teil der Adresse, oder
*index.html*,
wenn dort nichts steht.
Eine vorhandene Datei überschreibt
**wget**
nur, wenn du sie mit
**-O**
angibst.
Nennt der Server eine andere Adresse, macht
**wget**
dort weiter.

Mit https sind die Daten verschlüsselt, und
**wget**
prüft, ob es mit dem richtigen Server spricht.
Dafür muss das Datum stimmen, denn Zertifikate gelten nur für eine bestimmte
Zeit.

# OPTIONEN

Die Optionen stehen vor der Adresse.

**-q**

> Nur Fehler anzeigen.

**-O** *datei*

> Unter diesem Namen speichern und eine vorhandene Datei überschreiben.
> Bei
> `-`
> geht der Inhalt in die Ausgabe, zum Beispiel in eine Pipe.

**--no-check-certificate**

> Bei https jeden Server akzeptieren.
> Die Daten sind verschlüsselt, aber niemand weiß, wer am anderen Ende sitzt.

# DATEIEN

*a:&#92;dos&#92;etc&#92;ssl&#92;cert.pem*

> Zertifikate der Stellen, denen
> **wget**
> vertraut.
> Eigene Zertifikate kannst du am Ende ergänzen.

# RÜCKGABEWERT

0

> Die Datei ist vollständig.

1

> Der Download ist fehlgeschlagen, oder die Datei gibt es schon.

2

> Eine Option ist falsch oder die Adresse fehlt.

# BEISPIELE

Eine Datei auf Laufwerk C: laden:

	c:

	wget https://example.org/datei.zip

Eine Seite lesen, ohne sie zu speichern:

	wget -O - http://example.org | more

# GRENZEN

Eine Datei auf einem Laufwerk kann höchstens 4 GB groß sein.
Abgebrochene Downloads beginnen wieder von vorn.
Passwörter und Proxy-Server werden nicht unterstützt.

# SIEHE AUCH

[host](host.md),
[netsurf](netsurf.md),
[ntpdate](ntpdate.md),
[ping](ping.md)

Retro-DOS - 31. Dezember 2026
