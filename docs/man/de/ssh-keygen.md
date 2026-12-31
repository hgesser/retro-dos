<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/ssh-keygen.md)

# NAME

**ssh-keygen** - einen Schlüssel erzeugen, um sich ohne Passwort anzumelden

# ÜBERSICHT

**ssh-keygen**
\[**-t** *art*]
\[**-b** *bits*]
\[**-C** *kommentar*]
\[**-f** *datei*]  
**ssh-keygen**
**-l** | **-y**
\[**-f** *datei*]  
**ssh-keygen**
**-R** *rechner*

# BESCHREIBUNG

**ssh-keygen**
erzeugt einen eigenen Schlüssel für
[ssh](ssh.md)
und
[scp](scp.md).
Er hat zwei Teile in zwei Dateien:
*id\_ed25519*
ist privat und bleibt hier,
*id\_ed25519.pub*
ist öffentlich und kommt auf die Server.
Ein Server, der den öffentlichen Schlüssel kennt, lässt dich ohne Passwort hinein.

Wer die private Datei hat, kann sich damit anmelden, zum Beispiel, wenn ein USB-Stick
verloren geht.
Lösche dann auf den Servern die Zeile des Schlüssels aus
*.ssh/authorized\_keys*.

# OPTIONEN

**-b** *bits*

> Größe des Schlüssels, bei
> `rsa`
> 1024 bis 4096, normalerweise 3072, bei
> `ecdsa`
> 256, 384 oder 521.

**-C** *kommentar*

> Text am Ende des öffentlichen Schlüssels, der sagt, wem er gehört.

**-f** *datei*

> Diese Datei benutzen.

**-l**

> Den Fingerabdruck eines Schlüssels zeigen, auch eines öffentlichen.

**-R** *rechner*

> Den Schlüssel eines Servers vergessen, zum Beispiel, weil er neu installiert wurde.

**-t** *art*

> Art des Schlüssels:
> `ed25519`
> ist die übliche,
> `ecdsa`
> und
> `rsa`
> sind für alte Server.

**-y**

> Den öffentlichen Schlüssel zeigen, der zu einem privaten gehört.

# UMGEBUNG

`HOME`,
siehe
[ssh](ssh.md).

# DATEIEN

*a:&#92;dos&#92;etc&#92;ssh&#92;id\_ed25519*

> Der private Schlüssel, oder im Verzeichnis
> *.ssh*
> in
> `HOME`.
> Die anderen heißen
> *id\_ecdsa*
> und
> *id\_rsa*.

# RÜCKGABEWERT

0, nach einem Fehler 1, bei falschen Optionen 2.

# BEISPIELE

Einen Schlüssel auf Laufwerk D: erzeugen, damit er nach dem Ausschalten noch da ist, und
auf einen Server bringen.
Dabei wird zum letzten Mal nach dem Passwort gefragt:

	set HOME=d:\

	ssh-keygen

	type d:\.ssh\id_ed25519.pub | ssh pi@raspberry "mkdir -p .ssh; cat >> .ssh/authorized_keys"

	ssh pi@raspberry

Die Dateien sind dieselben wie bei OpenSSH unter Linux und macOS.

# GRENZEN

Der private Schlüssel kann kein Passwort haben.
Schlüssel mit Passwort von einem anderen Rechner funktionieren hier nicht.

# SIEHE AUCH

[scp](scp.md),
[ssh](ssh.md),
[sshd](sshd.md)

Retro-DOS - 31. Dezember 2026
