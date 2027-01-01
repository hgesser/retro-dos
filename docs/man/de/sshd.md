<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/sshd.md)

# NAME

**sshd** - von außen arbeiten und Dateien kopieren

# ÜBERSICHT

**service 22**
**sshd**  
**sshd**

# BESCHREIBUNG

Mit
**sshd**
bedienst du Retro-DOS von einem anderen Rechner aus, mit dem üblichen
`ssh`
von Linux, macOS oder Windows.
Die Verbindung ist verschlüsselt.
Alle sehen dasselbe: Was auf dem Bildschirm des Pi steht, erscheint auch im Fenster, und
Tasten wirken von beiden Seiten.
Endet die Verbindung, läuft das Programm im Vordergrund weiter.

**sshd**
ist ein Dienst, siehe
[service](service.md).
Ohne
**service**
bereitet es alles vor:
Es erzeugt den Schlüssel dieses Rechners, falls er noch fehlt, zeigt dessen Fingerabdruck
und sagt, in welche Datei die Schlüssel der Besucher gehören.

## Anmelden

Das geht nur mit Schlüssel, nicht mit Passwort.
Der öffentliche Schlüssel jedes Besuchers steht in einer eigenen Zeile der Datei
*authorized\_keys*.
Der Benutzername spielt keine Rolle.

Wer sich anmeldet, kann alles, was du an der Tastatur kannst.
Trag deshalb nur Schlüssel ein, denen du vertraust, und öffne den Port nicht ohne Not zum
Internet.

Bei der ersten Verbindung zeigt der andere Rechner einen Fingerabdruck.
Er muss derselbe sein, den
**sshd**
hier zeigt.

## Verlassen

Drück Enter, dann
`~`
und
`.`,
oder schließ das Fenster.
`service 22 off`
beendet den Server und auch die Verbindung.

## Dateien kopieren

`scp`
und
`sftp`
des anderen Rechners kopieren Dateien in beide Richtungen, ebenso Programme mit Fenstern,
die SFTP kennen, zum Beispiel FileZilla.
Ein Pfad beginnt mit dem Laufwerk:
*d:/texte/brief.txt*.
Ohne Laufwerk beginnt er in
`HOME`.
In
`sftp`
wechselt
`cd d:/`
das Laufwerk, an allen anderen Stellen heißt es dort
*/d:/*,
und
*/*
zeigt alle Laufwerke.

Umlaute in Namen werden umgewandelt.
Zeichen, die hier nicht möglich sind, werden zu
`_`.
Vorhandene Dateien werden ohne Frage überschrieben.

## Fenster

Der Bildschirm hat 80 Spalten und 30 Zeilen.
In einem kleineren Fenster siehst du den Teil um den Cursor.
Grafik, zum Beispiel von
[netsurf](netsurf.md),
ist nur auf dem Bildschirm des Pi zu sehen.
Ist die Verbindung langsam, fallen Zwischenschritte weg.

# UMGEBUNG

`HOME`

> Die Dateien liegen dort im Verzeichnis
> *.ssh*,
> sonst in
> *a:&#92;dos&#92;etc&#92;ssh*.
> Laufwerk A: vergisst sie beim Ausschalten.
> Setz
> `HOME`
> deshalb auf ein anderes Laufwerk, bevor du
> **service**
> aufrufst.

# DATEIEN

*d:&#92;.ssh&#92;authorized\_keys*

> Öffentliche Schlüssel, die sich anmelden dürfen, im Format von OpenSSH.
> Mit
> `no-pty`
> vor einem Schlüssel kann er nur Dateien kopieren.
> Mit
> `command=`
> kann er gar nichts.

*d:&#92;.ssh&#92;ssh\_host\_ed25519\_key*

> Der private Schlüssel dieses Rechners.
> Gib ihn nie weiter.
> Wird er gelöscht, erzeugt
> **sshd**
> einen neuen, und die anderen Rechner warnen, dass sich der Schlüssel geändert hat.

# RÜCKGABEWERT

0, nach einem Fehler 1, bei falschen Optionen 2.

# BEISPIELE

Alles auf Laufwerk D: vorbereiten und den öffentlichen Schlüssel eines Macs holen, auf dem
"Entfernte Anmeldung"
eingeschaltet ist:

	set HOME=d:\

	sshd

	scp anna@192.168.1.5:.ssh/id_ed25519.pub d:\.ssh\authorized_keys

	service 22 sshd

Danach auf dem Mac, mit der Adresse, die
[ipconfig](ipconfig.md)
zeigt:

	ssh pi@192.168.1.20

Eine Datei hinkopieren und ein Verzeichnis zurück:

	scp brief.txt pi@192.168.1.20:d:/texte/

	scp -r pi@192.168.1.20:d:/texte .

Soll der Server immer da sein, schreib die Zeilen mit
`set`
und
`service`
in die
*autoexec.bat*.

# EINSCHRÄNKUNGEN

Es kann immer nur eine Verbindung geben.
So lange müssen die Programme anderer Dienste warten, zum Beispiel ein Webserver.

Deshalb kommt
`scp`
nicht durch, solange eine Sitzung offen ist, außer beide benutzen dieselbe Verbindung.
Das macht OpenSSH unter Linux und macOS mit diesen Zeilen in seiner Datei
*~/.ssh/config*:

	Host retro

	 HostName 192.168.1.20

	 User pi

	 ControlMaster auto

	 ControlPath ~/.ssh/%C

Danach gehen
`ssh retro`
und
`scp brief.txt retro:d:/`
gleichzeitig.

Verschwindet der andere Rechner ohne Abschied, fällt das nach 45 Sekunden auf.

Einzelne Befehle wie
`ssh pi@192.168.1.20 dir`
und das Weiterleiten von Ports sind nicht möglich.
Dateien, die hier gerade ein Programm benutzt, lassen sich nicht überschreiben.
Verzeichnisse behalten ihre Zeit nicht, und Rechte werden ignoriert.

Die Zufallszahlen für die Verschlüsselung kommen von der Hardware.
Deshalb funktioniert
**sshd**
nicht in QEMU.

# SIEHE AUCH

[dmesg](dmesg.md),
[ipconfig](ipconfig.md),
[scp](scp.md),
[service](service.md),
[ssh](ssh.md),
[ssh-keygen](ssh-keygen.md)

# AUTOREN

Der Server stammt aus Dropbear von
Matt Johnston.

Retro-DOS - 31. Dezember 2026
