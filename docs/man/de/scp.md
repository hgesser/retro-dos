<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/scp.md)

# NAME

**scp** - Dateien von und zu anderen Rechnern kopieren

# ÜBERSICHT

**scp**
\[**-Cpqrv**]
\[**-c** *verfahren*]
\[**-i** *schlüssel*]
\[**-l** *grenze*]
\[**-P** *port*]
*datei ...*
*ziel*

# BESCHREIBUNG

**scp**
kopiert Dateien über
[ssh](ssh.md).
Entweder die Dateien oder das Ziel liegen auf einem anderen Rechner.
Dafür schreibt man
*benutzer*@*rechner*:*datei*,
eine
*datei*
ohne
`/`
am Anfang liegt dort im Home-Verzeichnis des Benutzers.
Ist
*ziel*
ein Verzeichnis, bekommen die Dateien darin dieselben Namen.

Ein einzelner Buchstabe vor dem Doppelpunkt ist ein Laufwerk, wie in
*d:&#92;datei.txt*.
`*`
und
`?`
funktionieren auf beiden Seiten.
Umlaute in Namen werden umgewandelt.
Aus Zeichen, die hier in Namen nicht möglich sind, zum Beispiel
`:`,
wird
`_`.

# OPTIONEN

**-C**

> Wird akzeptiert, komprimiert aber nicht.

**-c** *verfahren*

> Dieses Verschlüsselungsverfahren benutzen, siehe
> [ssh](ssh.md).

**-i** *schlüssel*

> Mit diesem privaten Schlüssel anmelden, siehe
> [ssh-keygen](ssh-keygen.md).

**-l** *grenze*

> Höchstens so viele kbit/s benutzen.

**-P** *port*

> Port des Servers, normalerweise 22.
> Anders als bei
> [ssh](ssh.md)
> ein Großbuchstabe.

**-p**

> Die Kopien bekommen die Zeit der Dateien.

**-q**

> Den Fortschritt nicht zeigen.

**-r**

> Verzeichnisse mit allem darin kopieren.

**-v**

> Zeigen, was passiert.

# UMGEBUNG

`HOME`
und
`USER`,
siehe
[ssh](ssh.md).

# RÜCKGABEWERT

0, wenn alles kopiert ist, sonst 1.

# BEISPIELE

	scp brief.txt pi@raspberry:

	scp pi@raspberry:/etc/hosts d:\

	scp -r pi@raspberry:bilder d:\bilder

	scp -P 2222 *.txt anna@example.org:texte

# GRENZEN

Mit
**-r**
von einem anderen Rechner darf es das Ziel noch nicht geben.
Mehrere Dateien von einem anderen Rechner brauchen je eine Anmeldung, praktisch ist
deshalb ein eigener Schlüssel oder ein Name mit
`*`.
Eine Datei, die es am Ziel schon gibt, wird ohne Frage überschrieben, wie bei
[copy](copy.md).
Der andere Rechner braucht das Programm
`scp`,
Server, die nur SFTP kennen, lehnen die Verbindung ab.

**scp**
stammt aus Dropbear von Matt Johnston und ursprünglich aus OpenSSH.

# SIEHE AUCH

[ssh](ssh.md),
[ssh-keygen](ssh-keygen.md),
[sshd](sshd.md),
[wget](wget.md)

Retro-DOS - 31. Dezember 2026
