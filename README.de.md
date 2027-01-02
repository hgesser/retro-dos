# Retro-DOS

Retro DOS for the Raspberry Pi family

*[English version](README.md)*

Retro-DOS ist ein kleines Betriebssystem im Stil von MS-DOS, das ohne Linux
direkt auf dem Raspberry Pi läuft. 
Kernel und Programme sind in C geschrieben und laufen als 64-Bit-Code (AArch64),
es können aber auch alte MS-DOS-Programme (x86) über eine Emulationsschicht
ausgeführt werden.

Getestet wird auf einem **Raspberry Pi 400**, einem **Raspberry Pi 500** und in
QEMU (`raspi4b`). Der Raspberry Pi 5 nutzt denselben Code wie der Pi 500, ist aber
noch nicht getestet, siehe [unten](#raspberry-pi-5-und-500). Andere Modelle sind
geplant.

## Einfach auf dem Pi ausprobieren

Du musst nichts selbst übersetzen. Das fertige Image enthält das ganze System und ist
für den Raspberry Pi 4B, 400, 5 und 500 gedacht:

1. **[retro-dos.img.zip herunterladen](https://github.com/hgesser/retro-dos/raw/main/dist/retro-dos.img.zip)**
2. Mit dem [Raspberry Pi Imager](https://www.raspberrypi.com/software/) auf eine
   SD-Karte oder einen USB-Stick schreiben: unter „OS“ das eigene Image wählen („Use
   custom“) und dann die `.zip`-Datei. **Alles auf der Karte oder dem Stick geht
   verloren.**
3. In den Pi stecken, Monitor und USB-Tastatur anschließen und einschalten.

Mit einem Netzwerkkabel ist Retro-DOS sofort online. Für WLAN braucht es
[Name und Passwort](#wlan) von deinem.

Danach zeigt `man` alle Programme und Befehle, nach `set LANG=de` auf Deutsch. Mehr
zum Image steht in [`dist`](dist/README.md) (englisch). Wer Retro-DOS selbst bauen
will, liest bei [Übersetzen und starten](#übersetzen-und-starten) weiter.

## Aufbau

Wie bei CP/M und MS-DOS gibt es drei Schichten:

| Schicht | Aufgabe |
|---|---|
| **BIOS** (`kernel/bios.h`, `kernel/bios_pi4.c`, `kernel/bios_pi5.c`) | alles, was vom Pi-Modell abhängt |
| **BDOS** (`kernel/bdos.c`) | Dateien, Laufwerke, Ein- und Ausgabe, Programme starten |
| **Programme** (`tools/`) | COMMAND.COM und alle anderen |

Programme rufen das BDOS mit dem Befehl `SVC` auf. Die Nummern der Funktionen
sind die von MS-DOS (`int 21h`), ab 100h folgen eigene. Alle stehen in einer
[Tabelle](docs/bdos/README.de.md), die auch MS-DOS und CP/M umfasst.

## Was es schon kann

### Hardware

- Bildschirm: 80 x 30 Zeichen in 16 Farben, Codepage 437, ANSI-Folgen für
  Farben und Cursor. Programme können auf Grafik umschalten: 640 x 480
  Pixel in 256 Farben oder alle Pixel des Monitors in Echtfarben
- USB-Tastaturen, mit amerikanischer, britischer, deutscher oder französischer Belegung,
  jede Tastatur mit ihrer eigenen, siehe `man keyb`
- USB-Mäuse mit Rad, auch Funkmäuse, die sich den Empfänger mit einer Tastatur
  teilen
- Serielle Schnittstelle zur Ein- und Ausgabe, mit Umlauten in UTF-8
- Netzwerk über Ethernet und WLAN
- SD-Karte, USB-Sticks und Kartenleser, zum Lesen und Schreiben
- PCI-Express und USB 2 und 3, auch über Hubs
- Datenträger, Hubs, Tastaturen und Mäuse lassen sich im laufenden Betrieb einstecken
  und abziehen
- Liste aller PCI- und USB-Geräte mit Namen beim Start

### Laufwerke und Dateien

- FAT32 mit langen Dateinamen (VFAT)
- Partitionen nach MBR (auch logische) und GPT, dazu Datenträger ohne Partitionen
- Alle FAT32-Partitionen bekommen automatisch einen Buchstaben:

| Laufwerk | Datenträger |
|---|---|
| A: | RAM-Disk aus `disk.img`, Änderungen gehen beim Ausschalten verloren |
| C: | SD-Karte |
| ab D: | USB-Datenträger und weitere Partitionen |

### COMMAND.COM

- Dateien: `copy`, `del`, `dir`, `move`, `ren`, `type`
- Verzeichnisse: `cd`, `md`, `rd`
- Batch-Dateien: `call`, `echo`, `goto`, `if`, `pause`, `rem`, `shift`, dazu
  `autoexec.bat` beim Start
- Sonstiges: `cls`, `color`, `date`, `exit`, `path`, `prompt`, `set`, `time`, `ver`
- Umleitungen und Pipes: `<`, `>`, `>>` und `|`
- Zeileneditor mit früheren Befehlen (Pfeiltasten) und Ergänzen mit Tab: Dateien,
  Programme aus `PATH` und Hilfeseiten nach `man`
- Umgebungsvariablen, Abbruch mit Strg-C

### Sprachen

Die Meldungen sind englisch. Nach `set LANG=de` sind sie deutsch, und auch Datum,
Zahlen und die Tasten für Ja und Nein richten sich danach. Damit das so bleibt,
in `autoexec.bat` das `rem` vor dieser Zeile entfernen.

COMMAND.COM sucht `autoexec.bat` beim Start auf C:, dann auf D: und so weiter und führt
die erste aus, die es findet, sonst die auf A:. Laufwerk A: vergisst Änderungen, deine
eigene gehört also auf ein anderes: `copy a:\autoexec.bat d:\`, dann
`edit d:\autoexec.bat`. Welche gelaufen ist, zeigt `dmesg -f system`.

COMMAND.COM, `nc` und unsere eigenen Programme können beide Sprachen. Meldungen
beim Start, `edit`, `gwbasic` und `file` sind immer englisch. Der Kernel zeigt
seine Meldungen, bevor eine Sprache eingestellt ist.

### Programme

Hilfe zeigt `man`: `man` allein listet alle Seiten auf, `man wget` erklärt `wget`.
Zu jedem Programm und Befehl gibt es eine Seite, auch
[hier auf GitHub](docs/man/de/README.md).

| Programm | Aufgabe |
|---|---|
| `man` | Hilfeseiten auf Englisch und Deutsch, mit Farben und Suche |
| `edit` | Texteditor, FreeDOS EDIT |
| `bash` | die Shell von Linux, für Skripte und die Kommandozeile, mit Verlauf und Tab-Ergänzung, in `\dos\unix`, siehe `man bash` |
| `busybox` | `ls`, `grep`, `sed`, `awk`, `diff` und etwa 70 andere Kommandos aus Unix, in `\dos\unix`, siehe `man busybox` |
| `vim`, `vi` | Texteditor Vim, mit Farben für C, BASIC, Batch-Dateien und Makefiles, siehe `man vim` |
| `nc` | Dateimanager im Stil des Norton Commander |
| `netcat` | sendet und empfängt Daten übers Netzwerk, als Client (`-target`) oder Server (`-listen`), siehe [hier](tools/netcat/README.md) |
| `httpserv` | Webserver, zeigt Browsern ein Verzeichnis: `httpserv -doc_root d:\www -dir_indexes`, siehe [hier](tools/httpserv/README.md) |
| `service` | startet einen Server, wenn sich jemand verbindet, auf einem zweiten Prozessorkern: `service 80 httpserv -doc_root d:\www`. `service` zeigt alle, `service 80 off` entfernt einen |
| `ircjr` | Chat über IRC: `ircjr -nick Anna irc.libera.chat #retro`, unverschlüsselt, siehe [hier](tools/ircjr/README.md) |
| `gwbasic` | GW-BASIC mit Grafik (`SCREEN 1` und `2`), noch ohne Ton |
| `gzip`, `bzip2`, `xz` | einzelne Dateien packen und entpacken |
| `tar`, `zip`, `unzip` | Archive, `tar` kennt gzip, bzip2 und xz |
| `file` | erkennt am Inhalt, was in einer Datei steckt |
| `df` | Größe und freier Platz der Laufwerke |
| `pifetch` | die wichtigsten Daten des Computers neben einem Logo: Modell, Prozessor, Speicher, Netzwerk, Laufwerke |
| `lspci`, `lsusb` | Geräte am PCI-Bus und am USB |
| `dmesg` | Meldungen des Kernels, zum Beispiel vom Start: `dmesg \| less`, nur Probleme mit `dmesg -l warn,crit` |
| `reboot` | startet den Computer neu, `reboot 2` einmalig von einer anderen Partition, zum Beispiel mit Linux, `reboot tryboot` einmalig mit `tryboot.txt` statt `config.txt` |
| `ipconfig` | Netzwerkadapter mit Adressen und Verbindung |
| `iwlist` | WLANs in der Umgebung mit Kanal, Signal und Verschlüsselung |
| `wpa_cli` | `wpa_cli reconfigure` liest Namen und Passwörter von WLANs neu ein und verbindet |
| `arp` | zeigt, welche Netzwerkadapter zu IP-Adressen gehören, `arp 192.168.1.1` fragt nach einer |
| `host` | zeigt die Adressen zu einem Namen, zum Beispiel `host example.org` |
| `ntpdate` | stellt die Uhr nach einem Zeitserver im Netz |
| `wget` | lädt eine Datei von einem Webserver, zum Beispiel `wget https://example.org/datei.zip` |
| `ping` | prüft, ob ein Gerät antwortet, zum Beispiel `ping 192.168.1.1` oder `ping example.org`, Optionen `-n` Anzahl und `-l` Größe |
| `ssh` | auf einem anderen Rechner arbeiten, verschlüsselt: `ssh pi@192.168.1.10`, siehe [unten](#ssh) |
| `scp` | Dateien von und zu einem anderen Rechner kopieren, verschlüsselt: `scp brief.txt pi@raspberry:`, `scp pi@raspberry:datei d:\` |
| `ssh-keygen` | erzeugt einen Schlüssel, um sich ohne Passwort anzumelden |
| `sshd` | lässt dich von einem anderen Rechner aus in der laufenden Sitzung arbeiten und Dateien kopieren: `service 22 sshd`, siehe [unten](#ssh) |
| `netsurf` | grafischer Webbrowser: `netsurf example.com`, `netsurf seite.htm`, siehe [unten](#webbrowser) |
| `paint` | mit der Maus malen, zum Testen von Grafik und Maus |
| `sniffer` | zeigt die Pakete im Netzwerk und schreibt Dateien für Wireshark, zum Beispiel `sniffer -run ping example.org`, siehe [hier](tools/sniffer/README.md) |
| `keyb` | Tastaturbelegung: `keyb gr` für alle Tastaturen, `keyb fr 2` nur für die zweite, `keyb` zeigt sie an. Damit es nach jedem Start gilt, in `autoexec.bat` eintragen |
| `less` | zeigt eine Textdatei, vor und zurück und mit Suche, auch `dir \| less` |
| `find`, `more`, `sort` | Text durchsuchen, seitenweise zeigen, sortieren |
| `touch` | Zeit einer Datei setzen |
| `tcc` | übersetzt C-Programme direkt auf dem Pi, `devel d:` bereitet ein Laufwerk dafür vor, siehe [unten](#für-eigene-programme) |
| `make` | baut Programme aus mehreren Dateien, und nur, was sich geändert hat, siehe [unten](#für-eigene-programme) |
| `x86` | führt Programme für MS-DOS aus, siehe unten |
| `hello`, `ctest` | Beispiel und Test der C-Bibliothek |

### Programme für MS-DOS

COMMAND.COM startet auch `.com`- und `.exe`-Dateien für MS-DOS. Ist ein Programm
nicht für Retro-DOS gemacht, gibt es dieses an `x86` weiter. Der Emulator führt
die Befehle eines 80386 nacheinander aus und reicht Aufrufe von DOS
(`int 21h`) an unser eigenes BDOS weiter. Es gibt also keinen nachgebildeten PC,
und die Programme arbeiten mit denselben Laufwerken und Dateien wie alle anderen.

Das reicht für Programme im Textmodus, auch wenn sie direkt in den
Bildschirmspeicher (`B800h`) schreiben, und sogar für das COMMAND.COM von
MS-DOS 6.22. Es fehlen noch: Grafik, Dateien über File Control Blocks wie in
DOS 1, residente Programme und ein Koprozessor. Programme mit einem DOS-Extender
finden einen DPMI-Host und bis zu 64 MB Speicher vor. Mehr dazu steht in
[`tools/x86`](tools/x86/README.md) (englisch).

### Programme aus Unix

Programme, die klar aus der Unix-Welt kommen wie eine Shell, bekommen das eigene Verzeichnis
`a:\dos\unix`. Dort liegen die Shell `bash` und die Kommandos von BusyBox wie `ls`, `grep` und `sed`. Das
Verzeichnis steht im Suchpfad. Wer eine eigene `autoexec.bat` benutzt, ergänzt es dort:

    path a:\dos;a:\dos\unix;a:\dos\devel

Alle Kommandos von BusyBox stecken in einem einzigen Programm. `ls.com` ist nur ein Verweis darauf, eine
Textdatei mit der Zeile `#!link busybox.com`. Solche Verweise kann man auch selbst schreiben, auf jedes
Programm.

### Für eigene Programme

Programme in C entstehen direkt auf dem Pi, mit dem Compiler TCC in `a:\dos\devel`:

    devel d:
    cd d:\local\src
    copy a:\dos\devel\examples\*.*
    tcc hello.c

Bei den Beispielen sind auch ein Snake, ein Zeichenprogramm für die Maus und ein Programm für
das Netzwerk. `make` baut alle, die auch auf dem Mac laufen, und nach einer Änderung nur das
Nötige. Dasselbe `makefile` funktioniert dort. TCC kann sich auf dem Pi sogar selbst übersetzen.

Stürzt so ein Programm ab, nennt Retro-DOS Funktion und Zeile:

    *** crash.com crashed: reading from address 0x0, a null pointer
        in boss_of(), crash.c line 15
        called from main(), crash.c line 36

Derselbe Compiler läuft auch auf dem Mac (`devel/mac/tcc`), und mit `devel/mac/cc` werden
aus denselben Quelltexten Programme für den Mac, sogar mit Farben und Tasten. Wie derselbe Quelltext für
mehrere Systeme funktioniert und wie eigene Bibliotheken entstehen, steht in
[`devel`](devel/README.md) (englisch).

Das Entwicklerhandbuch erklärt alles Schritt für Schritt, mit Dateien, Bildschirm, Grafik,
Netzwerk und allen Funktionen des Systems. `make -C manuals developer` erzeugt es als PDF, siehe
[`manuals`](manuals/README.md).

- C-Bibliothek in `libc/` mit `stdio`, `stdlib`, `string`, `math`, `time`,
  regulären Ausdrücken und Funktionen für Bildschirm, Tastatur, Grafik
  und Maus (`video.h`)
- Jeder Ordner in `tools/` mit C-Dateien wird von selbst zu einem Programm
- Bibliotheken zum Packen in `libs/`, mit gemeinsamer Schnittstelle (`pack.h`),
  und zum Erkennen von Dateitypen (`magic.h`)
- Ein Programm ist eine `.com`-Datei mit kleinem Kopf (`kernel/program.h`). Der Kernel
  prüft ihn vor dem Start
- Meldungen in mehreren Sprachen mit `gettext` (`libintl.h`): im Programm
  `_("text")` schreiben und die Übersetzung in `po/de.po` eintragen. `make po`
  sammelt neue Texte ein
- 2 MB Platz je Programm, mehr gibt es über `malloc`. Größere Programme bekommen einen
  eigenen Platz im freien Speicher
- MMU und Daten-Cache an, der Prozessor läuft mit vollem Takt
- Bis zu acht Programme können sich gegenseitig aufrufen. Es läuft immer nur
  das zuletzt gestartete

### Was noch fehlt

Unter anderem Ton und die Unterstützung für andere Pi-Modelle.

### Webbrowser

Eine Portierung des Browsers [NetSurf](https://www.netsurf-browser.org/), in Stufen:

| Stufe | Inhalt | Stand |
|---|---|---|
| 1 | Grafik mit allen Pixeln des Monitors, Maus (`paint`) | läuft auf dem Pi 500 |
| 2 | NetSurf zeigt eine lokale Seite mit CSS und Tabellen | läuft auf dem Pi 500 |
| 3 | Bilder: PNG, JPEG, GIF, WebP, BMP, ICO, einfache SVG | läuft auf dem Pi 500 |
| 4 | Seiten aus dem Netz mit HTTP und HTTPS, Links, Formulare, Cookies | läuft auf dem Pi 500 |
| 5 | glatte Schriften, Zoom, Lesezeichen, Downloads | läuft auf dem Pi |

`netsurf example.com` öffnet eine Webseite, `netsurf` allein eine Startseite mit Links zu
Testseiten, `netsurf seite.htm` eine Datei, `netsurf foto.jpg` ein Bild, `netsurf a:\` ein
Verzeichnis. All das geht auch in der Adresszeile. Namen ohne `http://` oder `https://`
bekommen `https://`, IP-Adressen, Namen ohne Punkt und solche mit Port aber `http://`.
Tasten: Strg-Q beendet, Strg-L springt in die
Adresszeile, F5 lädt die Seite neu, Esc bricht das Laden ab, Alt-Links und Alt-Rechts
blättern zurück und vorwärts, F3 und F4 machen die Seite kleiner und größer, F2 stellt die
normale Größe wieder her. Mit `set LANG=de` spricht er Deutsch. Er benutzt den ganzen
Bildschirm, `-w 800 -h 600` macht ihn kleiner.

Nach anderen Wörtern in der Adresszeile, etwa `ms-dos befehle`, sucht er mit DuckDuckGo,
auf der Kommandozeile geht das mit `netsurf ? ms-dos befehle`. Eine andere Suchmaschine
kann in `\dos\etc\netsurf.conf` stehen, die Ergebnisse von Google brauchen aber
JavaScript. Ein Gerät zu Hause, dessen Name keinen Punkt hat, findet er, wenn es in
`\dos\etc\hosts` steht, oder mit einem Schrägstrich: `nas/`.

Strg-D setzt ein Lesezeichen für die Seite oder entfernt es, Strg-B zeigt sie an. Sie
stehen in `\dos\etc\netsurf\bookmarks.htm`. Dateien, die der Browser nicht anzeigen kann,
etwa Archive, speichert er im aktuellen Verzeichnis. Strg-S speichert auch die Seite oder
das Bild auf dem Schirm, Esc bricht ab. Weil Laufwerk A: beim Ausschalten alles vergisst,
nimm besser ein anderes, zum Beispiel in der `autoexec.bat`:

    set BOOKMARKS=d:\bookmarks.htm
    set DOWNLOADS=d:\dateien

JavaScript gibt es nicht, manche
Seiten bleiben deshalb leer oder unvollständig. Cookies und Anmeldungen sind nach dem
Beenden vergessen. HTTPS braucht die Zufallszahlen des Pi, geht also nicht in QEMU, und
für die Prüfung der Zertifikate das richtige Datum (`ntpdate`). Seine übrigen
Dateien liegen in `\dos\netsurf`, Einstellungen können in `\dos\etc\netsurf\Choices`
stehen.

### Netzwerk

Retro-DOS verbindet sich über Ethernet oder [WLAN](#wlan), ein Kabel hat Vorrang.
Beim Start holt es sich per DHCP eine IP-Adresse und
zeigt sie am Prompt an. Interrupts gibt es nicht: Der Kernel sieht nach Paketen,
während er auf eine Taste wartet und bei den meisten Aufrufen des BDOS. Rechnet ein
Programm, ohne es aufzurufen, warten die Pakete, bis zu 512 Stück
auf dem Pi 5 und 500 und 256 auf dem Pi 4 und 400.

Das Netzwerk kam in Stufen dazu:

| Stufe | Inhalt | Stand |
|---|---|---|
| 1 | Pi 5 und 500: Ethernet-Adapter finden, Kabel und Tempo erkennen (`ipconfig`) | läuft auf dem Pi 500 |
| 2 | Pi 5 und 500: Pakete senden und empfangen (`arp`) | läuft auf dem Pi 500 |
| 3 | TCP/IP, DHCP und `ping` | läuft auf dem Pi 500 |
| 4 | Ethernet auf dem Pi 4 und 400 | läuft auf dem Pi 400 |
| 5 | UDP und DNS (`host`), Uhrzeit aus dem Netz (`ntpdate`) | läuft auf dem Pi 400, DNS auch auf dem Pi 500 |
| 6 | TCP für Programme, Download über HTTP (`wget`) | läuft auf dem Pi 400 und 500 |
| 7 | Verschlüsselung, Download über HTTPS (`wget`) | läuft auf dem Pi 400 und 500 |
| 8 | WLAN: Netze finden (`iwlist`), mit offenen und mit WPA2 verbinden, Einstellungen neu einlesen (`wpa_cli`) | läuft auf dem Pi 400 und 500 |

Der Pi 4B und der Pi 5 haben denselben WLAN-Chip wie der Pi 500, aber auch dort ist das
WLAN noch nicht getestet.

#### WLAN

Namen und Passwörter liest Retro-DOS aus `\dos\etc\wpa_supplicant.conf`, einer Datei wie
unter Linux:

    country=DE
    network={
        ssid="Name des Netzes"
        psk="Passwort"
    }

Lege sie auf der SD-Karte oder dem USB-Stick an, entweder an einem anderen Computer oder in
Retro-DOS, hier auf Laufwerk D:

    md d:\dos
    md d:\dos\etc
    copy a:\dos\etc\wpa_supplicant.conf d:\dos\etc
    edit d:\dos\etc\wpa_supplicant.conf
    wpa_cli reconfigure

Von da an verbindet sich Retro-DOS bei jedem Start. `iwlist` zeigt die Netze in der Nähe,
`ipconfig` die Verbindung und `dmesg -f wlan`, was passiert ist. Offene Netze und WPA2
gehen, Netze, die nur WPA3 erlauben, nicht. Mehr steht bei [`iwlist`](docs/man/de/iwlist.md).

#### Einstellungen

Die Konfiguration steht in Textdateien in `\dos\etc`. Namen und Inhalt sind wie in
`/etc` unter Linux:

| Datei | Inhalt |
|---|---|
| `hosts` | Adressen und Namen von Geräten, hier wird zuerst nachgesehen |
| `resolv.conf` | DNS-Server (`nameserver`) und Endungen für Namen ohne Punkt (`search`). Ohne Server gilt der von DHCP |
| `ntp.conf` | Zeitserver (`server` oder `pool`), anfangs `pool.ntp.org` |
| `netsurf.conf` | Suchmaschine des Webbrowsers (`search`), zuerst DuckDuckGo |
| `wpa_supplicant.conf` | Namen und Passwörter von WLANs, siehe [oben](#wlan). Retro-DOS sucht sie auf allen Laufwerken ab `C:` und erst dann auf `A:`, damit die Passwörter nicht in dieses Repository geraten |
| `TZ` | Zeitzone für `ntpdate` und `httpserv`, anfangs die von Deutschland. Die Variable `TZ` hat Vorrang |
| `ssl\cert.pem` | Zertifikate der Stellen, denen `wget` bei `https` vertraut |
| `httpserv.conf` | Einstellungen des Webservers `httpserv`, den es unter Linux nicht gibt |
| `ircjr.conf` | Einstellungen des IRC-Clients `ircjr`, zum Beispiel dein Name im Chat |

`make disk` kopiert diese Dateien aus `etc` in diesem Repository, also dort ändern:
Laufwerk A: vergisst Änderungen beim Ausschalten. Beim Start ruft `autoexec.bat`
`ntpdate` auf, das einen Zeitserver im Internet fragt. Nur wenn das nicht klappt,
fragt Retro-DOS nach Datum und Uhrzeit. Sommerzeit beginnt und endet erst mit dem
nächsten Aufruf von `ntpdate`.

Bei `https` prüft `wget`, ob es wirklich mit dem richtigen Server spricht. Dafür
muss das Datum stimmen, denn Zertifikate gelten nur eine Zeit lang. Hat ein Gerät
ein selbst erstelltes Zertifikat, kommt es zusätzlich in `cert.pem`, oder du nimmst
`--no-check-certificate`. Dann sind die Daten zwar verschlüsselt, aber niemand weiß,
wer am anderen Ende sitzt.

### SSH

`ssh benutzer@rechner` öffnet eine verschlüsselte Verbindung zu einem Rechner mit Linux,
macOS oder einem anderen System, auf dem ein SSH-Server läuft. Das kam in Stufen:

| Stufe | Inhalt | Stand |
|---|---|---|
| 1 | `ssh`: Anmeldung mit Passwort, Prüfung des Serverschlüssels, Terminal für Programme wie `vim` und `htop` | läuft auf dem Pi |
| 2 | Anmeldung mit eigenem Schlüssel (`ssh-keygen`), Dateien kopieren (`scp`) | läuft auf dem Pi |
| 3 | ein zweiter Prozessorkern für Server: Der Befehl `service` startet dort ein Programm, wenn sich jemand verbindet, zum Beispiel `httpserv` | läuft auf dem Pi |
| 4 | Server: von einem anderen Rechner aus in der laufenden Sitzung von Retro-DOS arbeiten (`sshd`) | läuft auf dem Pi |
| 5 | Dateien kopieren mit `scp` und `sftp` des anderen Rechners | läuft auf dem Pi |

Bei der ersten Verbindung zeigt `ssh` den Fingerabdruck des Serverschlüssels, fragt, ob er
stimmt, und merkt ihn sich in `\dos\etc\ssh\known_hosts`. Hat ein Server später einen
anderen Schlüssel, lehnt `ssh` die Verbindung ab. Laufwerk A: vergisst diese Datei beim
Ausschalten. Mit `HOME` liegt sie im Verzeichnis `.ssh` auf einem anderen Laufwerk, zum
Beispiel in `autoexec.bat`:

    set HOME=d:\

`ssh-keygen` erzeugt einen eigenen Schlüssel. Kennt der Server dessen öffentlichen Teil,
fragen `ssh` und `scp` nicht mehr nach einem Passwort. So kommt er dorthin:

    type d:\.ssh\id_ed25519.pub | ssh benutzer@rechner "mkdir -p .ssh; cat >> .ssh/authorized_keys"

Was der andere Rechner ausgibt, hat einen schwarzen Hintergrund. `~.` am Anfang einer Zeile
beendet eine Verbindung, die nicht mehr antwortet. Die Verschlüsselung braucht
Zufallszahlen von der Hardware, deshalb funktioniert `ssh` nicht in QEMU. Hilfe: `man ssh`,
`man scp`, `man ssh-keygen`.

`sshd` ist die Gegenrichtung: Mit `ssh pi@ADRESSE` siehst du von einem anderen Rechner aus
den Bildschirm des Pi und arbeitest in der Sitzung, die dort läuft. Anmelden geht nur mit
Schlüssel, nicht mit Passwort. `sshd` zeigt den Schlüssel des Pi und sagt, wohin die
öffentlichen Schlüssel der anderen gehören, dann kann der Dienst starten:

    set HOME=d:\
    sshd
    scp benutzer@rechner:.ssh/id_ed25519.pub d:\.ssh\authorized_keys
    service 22 sshd

Enter, dann `~.` verlässt die Sitzung. Der andere Rechner kann auch Dateien kopieren, mit
dem Laufwerk im Pfad. Solange eine Sitzung offen ist, geht das nur über dieselbe
Verbindung, `man sshd` zeigt, wie:

    scp brief.txt pi@ADRESSE:d:/texte/

## Übersetzen und starten

Entwickelt wird auf macOS. Nötig sind `aarch64-elf-gcc` (benutzt wird Version
16.2, wegen `#embed` mindestens 15), die passenden Binutils, `make`, GNU gettext und QEMU.
Mit `make LANGUAGES=` geht es ohne gettext, dann gibt es nur Englisch.

Das Image für Laufwerk A: liegt nicht im Repository. Einmal anlegen:

```bash
hdiutil create -size 64m -layout MBRSPUD -fs "MS-DOS FAT32" -volname RETRODOS -o disk.dmg
```

```bash
mv disk.dmg disk.img
```

Danach:

| Befehl | Wirkung |
|---|---|
| `make` | alles übersetzen, was sich geändert hat |
| `make disk` | Programme, `etc` und `autoexec.bat` in `disk.img` kopieren, braucht `mtools` (`brew install mtools`) |
| `make run` | in QEMU mit Netzwerk starten, Strg-Q beendet |
| `make dist` | Image für SD-Karten und USB-Sticks bauen, siehe [`dist`](dist/README.md) |
| `make firmware` | die Firmware des Raspberry Pi dafür holen, und die des WLAN-Chips |
| `make docs` | die [Hilfeseiten](man/README.md) und die [Tabelle der BDOS-Funktionen](docs/bdos/README.de.md) in Markdown für GitHub umwandeln |
| `make po` | neue Texte in die Übersetzungen in `po/` übernehmen |
| `make clean` | alles Übersetzte löschen, die Images bleiben |

In QEMU kommt die Eingabe über das Terminal oder das Fenster. Ein Klick in das Fenster gibt
die Maus an Retro-DOS, Strg-Option-G gibt sie zurück. Den USB-Controller und den
Netzwerkadapter des Pi 4 bildet QEMU nicht nach. Stattdessen schließt `make run` einen
Netzwerkadapter, eine Tastatur und eine Maus an einen anderen Controller an
(`kernel/qemuusb.c`). Damit erreicht Retro-DOS das Internet und unter
10.0.2.2 den eigenen Rechner. Umgekehrt geht es für einzelne Ports: Mit
`make run FORWARD=8080:80` ist `httpserv` unter `http://localhost:8080` zu sehen. `https`
geht in QEMU nicht, weil dort die Zufallszahlen der Hardware fehlen.

### Auf dem Pi

Am einfachsten geht es mit dem fertigen Image, siehe
[oben](#einfach-auf-dem-pi-ausprobieren). Wer Retro-DOS selbst baut, braucht
auf einer FAT32-Partition:

- `pi4_firmware/config.txt`, `kernel8.img` und `disk.img` aus diesem Projekt
- nur für den Pi 4B und 400: `start4.elf`, `fixup4.dat` und die `.dtb`-Datei des
  Modells aus der Firmware von Raspberry Pi (Link unten). Für den Pi 400 ist das
  `bcm2711-rpi-400.dtb`, für den Pi 4B `bcm2711-rpi-4-b.dtb`

`start4.elf` und `fixup4.dat` müssen aus derselben Version der Firmware stammen.
Die `.dtb`-Datei beschreibt die Hardware. Retro-DOS sucht darin nur die Adresse
des WLAN-Chips, aber ohne sie startet der Pi 400 nicht.

`ksync.sh` kopiert die drei Dateien aus diesem Projekt auf einen Stick mit dem
Namen `RDOSBOOT`.

### Raspberry Pi 5 und 500

`kernel8.img` ist für alle Modelle gleich. Es erkennt den Prozessor und wählt das
passende BIOS. Der Pi 5 hat seine Firmware in einem Chip auf der Platine und
braucht deshalb nur die drei Dateien aus diesem Projekt, also weder `start4.elf`
und `fixup4.dat` noch eine `.dtb`-Datei. Die Prüfung darauf schaltet `os_check=0`
in `config.txt` ab. Derselbe Stick kann einen Pi 4 und einen Pi 5 starten.

Alle Stufen sind auf einem Pi 500 getestet. Auf einem Pi 5 wurde noch nichts
ausprobiert, und QEMU bildet ihn nicht nach.

| Stufe | Inhalt | Stand |
|---|---|---|
| 1 | Start, serielle Anschlüsse, RAM-Disk A:, COMMAND.COM | läuft auf dem Pi 500 |
| 2 | Bildschirm | läuft auf dem Pi 500 |
| 3 | SD-Karte als C: | läuft auf dem Pi 500 |
| 4 | USB-Tastaturen am RP1 | läuft auf dem Pi 500 |
| 5 | USB-Datenträger ab D: | läuft auf dem Pi 500 |

Die Auflösung bestimmt die Firmware. Retro-DOS vergrößert seine 640 x 480 Pixel
so weit, wie es ganzzahlig passt, und zeigt sie in der Mitte. Der Monitor muss
beim Start angeschlossen und eingeschaltet sein.

Bedienen kannst du ihn auch über einen seriellen Anschluss mit 115200 Baud.
Diese beiden funktionieren gleichzeitig:

- der kleine Anschluss mit der Aufschrift UART zwischen den HDMI-Buchsen des Pi 5
- GPIO 14 und 15 an der 40-poligen Leiste, wie beim Pi 4

Beim Pi 500 nimm den zweiten. Der Kernel meldet jeden Schritt über die
seriellen Anschlüsse. Die Ziffern 123 am Anfang sind seine ersten Lebenszeichen.
`lsusb` zeigt vier USB-Busse, denn der RP1 hat zwei Controller.

## Quellen

### Übernommener Code und Daten

| Was | Quelle | Lizenz | Hier in |
|---|---|---|---|
| FreeDOS EDIT 0.9c, beruht auf D-Flat | [boeckmann/edit](https://github.com/boeckmann/edit) | GPL 2 | [`tools/edit`](tools/edit/README.md) |
| GW-BASIC 2026 von Eremey Valetov | [evvaletov/gw-basic-2026](https://github.com/evvaletov/gw-basic-2026) | MIT | [`tools/gwbasic`](tools/gwbasic/README.md) |
| NCN 0.8 (Network Commander for DOS) von Kopf2k | [dos-smb-commander](https://sourceforge.net/projects/dos-smb-commander/) | MPL 2.0 | [`tools/nc`](tools/nc/README.md) |
| Netcat, HTTPServ und IRCjr aus mTCP von Michael B. Brutman | [mbbrutman/mTCP](https://github.com/mbbrutman/mTCP) | GPL ab 3 | [`tools/netcat`](tools/netcat/README.md), [`tools/httpserv`](tools/httpserv/README.md), [`tools/ircjr`](tools/ircjr/README.md) |
| Mathematische Funktionen aus musl 1.1.21, ursprünglich FreeBSD und Sun | [musl.libc.org](https://musl.libc.org) | MIT und Sun-Lizenz | [`libc/math`](libc/math/README.md) |
| TCP/IP: lwIP 2.2.1 von Adam Dunkels und anderen | [lwip-tcpip/lwip](https://github.com/lwip-tcpip/lwip) | BSD, 3 Klauseln | [`kernel/lwip`](kernel/lwip/README.md) |
| Verschlüsselung: Mbed TLS 4.1.2 mit TF-PSA-Crypto von den Mbed-TLS-Entwicklern | [Mbed-TLS/mbedtls](https://github.com/Mbed-TLS/mbedtls) | GPL ab 2 oder Apache 2.0 | [`libs/mbedtls`](libs/README.md) |
| Zertifikate der Stellen, denen Mozilla vertraut | [curl.se](https://curl.se/docs/caextract.html) | MPL 2.0 | [`etc/ssl`](etc/ssl/cert.pem) |
| C-Compiler: TinyCC 0.9.28rc von Fabrice Bellard und anderen | [repo.or.cz/tinycc](https://repo.or.cz/tinycc.git), [TinyCC/tinycc](https://github.com/TinyCC/tinycc) | LGPL ab 2 | [`libs/tinycc`](libs/README.md#tinycc) |
| Shell: GNU Bash 5.3.20 | [gnu.org/software/bash](https://www.gnu.org/software/bash/) | GPL 3 oder neuer | [`libs/bash`](libs/README.md#bash) |
| Kommandos aus Unix: BusyBox 1.36.1 | [busybox.net](https://busybox.net) | nur GPL 2 | [`libs/busybox`](libs/README.md#busybox) |
| Texteditor: Vim 9.2.1653 von Bram Moolenaar und anderen | [vim/vim](https://github.com/vim/vim) | Vim-Lizenz, verträgt sich mit der GPL | [`libs/vim`](libs/README.md#vim) |
| `make`: pdpmake 2.0.4 von Ron Yorston | [rmyorston/pdpmake](https://github.com/rmyorston/pdpmake) | gemeinfrei | [`tools/make`](tools/make/README.md) |
| Reguläre Ausdrücke: TRE von Ville Laurikari, aus musl 1.1.21 | [musl.libc.org](https://musl.libc.org) | BSD, 2 Klauseln, und MIT | [`libc/regex`](libc/regex/README.md) |
| SSH: Dropbear 2026.95 von Matt Johnston und anderen, mit LibTomCrypt und LibTomMath von Tom St Denis und anderen | [matt.ucc.asn.au/dropbear](https://matt.ucc.asn.au/dropbear/dropbear.html) | MIT und ähnliche, gemeinfrei | [`libs/dropbear`](libs/README.md) |
| Webbrowser: NetSurf 3.13 von den NetSurf-Entwicklern | [netsurf-browser.org](https://www.netsurf-browser.org/) | nur GPL 2, seine Bibliotheken MIT | [`libs/netsurf`](libs/README.md) |
| Bilder: libpng 1.6.59 von Cosmin Truta, Glenn Randers-Pehrson und anderen | [libpng.org](http://www.libpng.org/pub/png/libpng.html) | libpng-Lizenz | [`libs/png`](libs/README.md) |
| Bilder: libjpeg-turbo 3.2.2 von der Independent JPEG Group, D. R. Commander und anderen | [libjpeg-turbo.org](https://libjpeg-turbo.org) | IJG-Lizenz, 3-Klausel-BSD | [`libs/jpeg`](libs/README.md) |
| Schriften: FreeType 2.15.0 von David Turner, Robert Wilhelm, Werner Lemberg und anderen | [freetype.org](https://freetype.org/) | GPL ab 2 oder FreeType-Lizenz | [`libs/freetype`](libs/README.md) |
| Schriften: DejaVu 2.37 von Bitstream, Tavmjong Bah und den DejaVu-Entwicklern | [dejavu-fonts.github.io](https://dejavu-fonts.github.io/) | Bitstream-Vera-Lizenz, Änderungen gemeinfrei | [`libs/netsurf/res/fonts`](libs/netsurf/res/fonts/license.txt) |
| Bilder: libwebp 1.6.0 von Google | [developers.google.com/speed/webp](https://developers.google.com/speed/webp) | 3-Klausel-BSD | [`libs/webp`](libs/README.md) |
| Kompression: zlib 1.4 von Jean-loup Gailly und Mark Adler | [zlib.net](https://zlib.net) | zlib-Lizenz | [`libs/zlib`](libs/README.md) |
| Kompression: bzip2 1.0.8 von Julian Seward | [sourceware.org/bzip2](https://sourceware.org/bzip2/) | nach Art von BSD | [`libs/bzip2`](libs/README.md) |
| Kompression: liblzma aus den XZ Utils 5.8.5 | [tukaani.org/xz](https://tukaani.org/xz/) | 0BSD | [`libs/xz`](libs/README.md) |
| Dateitypen: file und libmagic 5.48 von Ian Darwin, Christos Zoulas und anderen | [astron.com](https://astron.com/pub/file/), [file/file](https://github.com/file/file) | BSD, 2 Klauseln | [`libs/magic`](libs/README.md) |
| Schrift Spleen 8x16 von Frederic Cambus | [fcambus/spleen](https://github.com/fcambus/spleen) | BSD, 2 Klauseln | [`fonts`](fonts/LICENSE.spleen) |
| Schrift font8x8 von Daniel Hepper | [dhepper/font8x8](https://github.com/dhepper/font8x8) | Public Domain | [`fonts`](fonts/README.font8x8) |
| Namen der PCI-Geräte | [pci-ids.ucw.cz](https://pci-ids.ucw.cz/) | GPL ab 2 oder BSD, 3 Klauseln | [`ids`](ids/README.md) |
| Namen der USB-Geräte | [linux-usb.org](http://www.linux-usb.org/usb-ids.html) | GPL ab 2 oder BSD, 3 Klauseln | [`ids`](ids/README.md) |

Was an den Programmen geändert wurde, steht jeweils in der README ihres Ordners.
GW-BASIC 2026 beruht seinerseits auf den Assembler-Quellen, die
[Microsoft veröffentlicht hat](https://github.com/microsoft/GW-BASIC).

### Nötig, aber nicht im Quelltext

- Firmware des Raspberry Pi: [raspberrypi/firmware](https://github.com/raspberrypi/firmware/tree/master/boot).
  `make firmware` holt die Dateien für den Pi 4B und 400. Sie stecken nur im
  fertigen Image in `dist` und behalten ihre eigenen Lizenzen, siehe
  [`dist/licenses`](dist/licenses/readme.txt)
- Firmware des WLAN-Chips: [RPi-Distro/firmware-nonfree](https://github.com/RPi-Distro/firmware-nonfree).
  `make firmware` holt auch sie, und `make disk` kopiert sie nach `\dos\firmware`. Ohne
  sie läuft alles andere, nur WLAN nicht. Der Treiber beruht auf `bwfm` aus
  [OpenBSD](https://github.com/openbsd/src/tree/master/sys/dev/ic)

### Zum Nachschlagen

Adressen, Register und Abläufe des Pi 4 und 5, die für die Treiber nötig waren,
sind hier nachgelesen:

- [Circle](https://github.com/rsta2/circle) von Rene Stange:
  [SD-Karte](https://github.com/rsta2/circle/blob/master/addon/SDCard/emmc.cpp)
  und [PCI-Express](https://github.com/rsta2/circle/blob/master/lib/bcmpciehostbridge.cpp)
- Linux für den Raspberry Pi:
  [SD-Controller](https://github.com/raspberrypi/linux/blob/rpi-6.6.y/drivers/mmc/host/sdhci-iproc.c)
  und [PCI-Express](https://github.com/raspberrypi/linux/blob/rpi-5.10.y/drivers/pci/controller/pcie-brcmstb.c)
- Netzwerk-Controller des Pi 4: [U-Boot](https://github.com/u-boot/u-boot/blob/v2024.10/drivers/net/bcmgenet.c)
  und [Linux](https://github.com/raspberrypi/linux/blob/rpi-6.12.y/drivers/net/ethernet/broadcom/genet/bcmgenet.c)
- USB-Controller von `make run`: [Linux](https://github.com/raspberrypi/linux/blob/rpi-6.12.y/drivers/usb/dwc2/hw.h)
- Zufallszahlen: [Linux](https://github.com/raspberrypi/linux/blob/rpi-6.12.y/drivers/char/hw_random/iproc-rng200.c)
- Pi 5: [Device-Tree](https://github.com/raspberrypi/linux/blob/rpi-6.12.y/arch/arm64/boot/dts/broadcom/bcm2712.dtsi)
  und [USB-Controller des RP1](https://github.com/raspberrypi/linux/blob/rpi-6.12.y/arch/arm64/boot/dts/broadcom/rp1.dtsi),
  [PCI-Express](https://github.com/raspberrypi/linux/blob/rpi-6.12.y/drivers/pci/controller/pcie-brcmstb.c),
  [Pins des RP1](https://github.com/raspberrypi/linux/blob/rpi-6.12.y/drivers/pinctrl/pinctrl-rp1.c)
  und [Netzwerk-Controller](https://github.com/raspberrypi/linux/blob/rpi-6.12.y/drivers/net/ethernet/cadence/macb_main.c)
  in Linux, [Arm Trusted Firmware](https://github.com/ARM-software/arm-trusted-firmware/tree/master/plat/rpi/rpi5)
  und die [Dokumentation zu config.txt](https://www.raspberrypi.com/documentation/computers/config_txt.html)

## Lizenz

Copyright (C) 2026-2027 Hans-Georg Eßer

Retro-DOS ist freie Software. Du darfst es weitergeben und verändern, unter den
Bedingungen der GNU General Public License, Version 2 oder (nach deiner Wahl)
jeder späteren Version, siehe [`LICENSE`](LICENSE). Es gibt keinerlei Garantie.

Das gilt für alles in diesem Repository außer den übernommenen Teilen. Diese
behalten die Lizenzen aus der Tabelle oben. In ihren Ordnern (`tools/edit`,
`tools/gwbasic`, `tools/make`, `tools/nc`, `tools/netcat`, `tools/httpserv`, `tools/ircjr`,
`libc/math`, `libc/regex`, `libs/zlib`, `libs/bzip2`, `libs/xz`, `libs/magic`, `libs/png`, `libs/jpeg`, `libs/webp`, `libs/freetype`, `libs/tinycc`, `libs/dropbear`, `libs/vim/patches`, `libs/bash/patches`, `libs/busybox/patches` und den Bibliotheken in `libs/netsurf`) stehen auch unsere Änderungen und
Ergänzungen unter der Lizenz des Ordners. Die Schriften, die Listen in `ids`
und die Zertifikate in `etc/ssl` behalten ebenfalls ihre eigenen Lizenzen.
`libs/mtcp` ist von uns, steht aber wie die Programme aus mTCP, die es benutzen,
unter GPL ab 3.

Weil `edit` unter Version 2 der GPL steht und Teile unserer C-Bibliothek enthält,
muss Code für `libc`, `tools/crt0.S` und die Hilfsfunktionen zu Version 2 passen.
