<!-- Generated from man/de by "make docs", do not edit -->

[Retro-DOS-Handbuch](README.md) | [English](../en/dmesg.md)

# NAME

**dmesg** - die Meldungen des Kernels zeigen

# ÜBERSICHT

**dmesg**
\[**-x**]
\[**-l** *level*\[,...]]
\[**-f** *subsystem*\[,...]]

# BESCHREIBUNG

Beim Start und wenn Geräte kommen und gehen, schreibt der Kernel Meldungen in
einen Puffer.
**dmesg**
zeigt sie an.
Jede Zeile beginnt mit der Zeit in Sekunden seit dem Einschalten und dem
Subsystem, also dem Teil des Kernels, von dem die Meldung kommt.

Es gibt vier Levels.
Alle erscheinen auch auf den seriellen Schnittstellen, aber nur manche auf dem
Bildschirm:

	*Level*    *Bildschirm*  *Bedeutung*  
	notice     nein          Information  
	verbose    ja            Information, die man gleich sehen soll  
	warn       ja            etwas funktioniert nicht, gelb  
	crit       ja            etwas Wichtiges funktioniert nicht, rot

Während ein Programm läuft, warten neue Meldungen, bis COMMAND.COM wieder
Befehle annimmt.
**dmesg**
kennt sie schon vorher.

Was Programme auf dem zweiten Kern ausgeben und welche Dienste starten, zeigt nur
**dmesg**,
siehe
[service](service.md).
Probleme mit ihnen erscheinen wie alle anderen.

# OPTIONEN

**-l** *level*

> Nur Meldungen mit diesem Level.
> Mehrere Levels werden durch Kommas getrennt.

**-f** *subsystem*

> Nur Meldungen dieses Subsystems, auch mehrere mit Kommas:
> `core`,
> `drives`,
> `memory`,
> `network`,
> `pci`,
> `screen`,
> `sd`,
> `serial`,
> `service`,
> `system`,
> `usb`
> und
> `wlan`.
> Programme, die auf dem zweiten Kern des Prozessors laufen, haben hier ihren eigenen
> Namen, siehe
> [service](service.md).

**-x**

> Auch den Level jeder Meldung zeigen.

# RÜCKGABEWERT

0

> Es gibt Meldungen.

1

> Keine Meldung passt.

2

> Eine Option ist falsch.

# BEISPIELE

	dmesg | less

	dmesg -l warn,crit

	dmesg -x -f usb,drives

	dmesg > d:\boot.txt

# GRENZEN

Der Puffer behält die letzten 256 Meldungen.
Farben gibt es nur auf dem Bildschirm, nicht in Dateien und Pipes.
Die Adresse aus dem Netzwerk und die Uhrzeit von
[ntpdate](ntpdate.md)
stehen nicht im Puffer.

# SIEHE AUCH

[df](df.md),
[ipconfig](ipconfig.md),
[less](less.md),
[lspci](lspci.md),
[lsusb](lsusb.md)

Retro-DOS - 31. Dezember 2026
