<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/ssh.md)

# NAME

**ssh** - auf einem anderen Rechner arbeiten, verschlüsselt

# ÜBERSICHT

**ssh**
\[**-qTty**]
\[**-c** *verfahren*]
\[**-i** *schlüssel*]
\[**-K** *sekunden*]
\[**-l** *benutzer*]
\[**-p** *port*]
\[*benutzer*@]*rechner*
\[*befehl*]

# BESCHREIBUNG

**ssh**
meldet dich auf einem anderen Rechner an, zum Beispiel mit Linux oder macOS, und
zeigt dessen Kommandozeile.
Alles ist verschlüsselt, auch das Passwort.
*rechner*
ist ein Name oder eine IP-Adresse.

Was der andere Rechner ausgibt, hat einen schwarzen Hintergrund.
Auch Programme, die den ganzen Bildschirm benutzen, funktionieren, zum Beispiel
`vim`
oder
`htop`.
Die Verbindung endet mit dem Befehl
`exit`.

Mit einem
*befehl*
führt
**ssh**
nur diesen aus und zeigt seine Ausgabe.

## Der Schlüssel des Servers

Jeder Server hat einen Schlüssel.
Bei der ersten Verbindung zeigt
**ssh**
dessen Fingerabdruck und fragt, ob er stimmt.
Auf dem Server zeigt
`ssh-keygen -lf`
mit der Datei seines öffentlichen Schlüssels denselben Fingerabdruck, zum Beispiel mit
*/etc/ssh/ssh\_host\_ed25519\_key.pub*.
Nach
`y`
merkt sich
**ssh**
den Schlüssel.
Hat der Server später einen anderen, lehnt
**ssh**
die Verbindung ab: Entweder wurde der Server neu installiert, oder jemand dazwischen
gibt sich als der Server aus.
Im ersten Fall vergisst
`ssh-keygen -R`
mit dem Namen des Servers den alten Schlüssel.

## Anmelden ohne Passwort

[ssh-keygen](ssh-keygen.md)
erzeugt einen eigenen Schlüssel.
Kennt der Server dessen öffentlichen Teil, fragt
**ssh**
nicht nach einem Passwort.

## Tasten während der Verbindung

Alle Tasten gehen an den anderen Rechner, auch Strg-C.
Am Anfang einer Zeile haben diese eine Bedeutung für
**ssh**
selbst:

**~.**

> Die Verbindung beenden, auch wenn der andere Rechner nicht mehr antwortet.

**~~**

> Ein
> `~`
> senden.

# OPTIONEN

**-c** *verfahren*

> Eins dieser Verschlüsselungsverfahren benutzen, getrennt durch Kommas.
> `-c help`
> zeigt eine Liste.

**-i** *schlüssel*

> Mit dem privaten Schlüssel in dieser Datei anmelden.

**-K** *sekunden*

> Nach so vielen Sekunden Stille etwas senden, damit ein Router die Verbindung nicht
> vergisst.

**-l** *benutzer*

> Der Benutzername, statt
> *benutzer*@.

**-p** *port*

> Port des Servers, normalerweise 22.

**-q**

> Die Begrüßung des Servers vor der Anmeldung nicht zeigen.

**-T**

> Ohne Terminal arbeiten.

**-t**

> Auch für einen
> *befehl*
> ein Terminal benutzen.
> Programme, die den ganzen Bildschirm benutzen, brauchen das.

**-y**

> Den Schlüssel eines unbekannten Servers ohne Frage akzeptieren.

**ssh**
ohne Parameter zeigt alle Optionen.

# UMGEBUNG

`HOME`

> Ist es gesetzt, liegen die Dateien wie unter Linux dort im Verzeichnis
> *.ssh*.

`TERM`

> Name des Terminals für den anderen Rechner, normalerweise
> `linux`.

`USER`

> Benutzername, wenn im Aufruf keiner steht.

# DATEIEN

*a:&#92;dos&#92;etc&#92;ssh&#92;known\_hosts*

> Schlüssel der Server, die
> **ssh**
> kennt.
> In Meldungen heißt die Datei
> *~/.ssh/known\_hosts*.

*a:&#92;dos&#92;etc&#92;ssh&#92;id\_ed25519*

> Dein privater Schlüssel.
> Gibt es ihn nicht, benutzt
> **ssh**
> auch
> *id\_ecdsa*
> oder
> *id\_rsa*.

# RÜCKGABEWERT

Der des
*befehl*
auf dem anderen Rechner, oder 1, wenn die Verbindung nicht geklappt hat.

# BEISPIELE

	ssh pi@192.168.1.10

	ssh -p 2222 anna@example.org

	ssh -t pi@raspberry htop

	ssh pi@raspberry uname -a

Laufwerk A: vergisst Änderungen beim Ausschalten.
Damit die Schlüssel auf einem anderen Laufwerk bleiben, zum Beispiel in
*autoexec.bat*:

	set HOME=d:\

# GRENZEN

Private Schlüssel, die selbst ein Passwort haben, funktionieren nicht.
Weiterleiten von Ports und Arbeiten im Hintergrund
(**-f**)
sind nicht möglich.
Zeichen, die im Zeichensatz des PC fehlen, erscheinen als ähnliche oder als
`?`.
Ohne Zufallszahlen von der Hardware, zum Beispiel in QEMU, arbeitet
**ssh**
nicht, denn die Verschlüsselung wäre nicht sicher.

**ssh**
ist der Client von Dropbear von Matt Johnston.

# SIEHE AUCH

[host](host.md),
[netcat](netcat.md),
[ping](ping.md),
[scp](scp.md),
[ssh-keygen](ssh-keygen.md),
[sshd](sshd.md)

Retro-DOS - 31. Dezember 2026
