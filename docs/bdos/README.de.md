<!-- Generated from functions.txt and intro.de.md by "make docs", do not edit -->

# BDOS-Funktionen

[English](README.md)

Alle Funktionsnummern von Retro-DOS, MS-DOS 6.22 (`int 21h`) und CP/M (`CALL 5`). MS-DOS hat
die ersten Nummern von CP/M übernommen, und Retro-DOS benutzt die von MS-DOS. Unsere eigenen
Funktionen beginnen bei 0x100.

X = enthalten, – = nicht enthalten. Retro-DOS hat 93 Funktionen, MS-DOS 103 und CP/M 74.

- **Retro-DOS** meint den Kernel (`kernel/bdos.c`). Programme für MS-DOS laufen im Emulator
  [`x86`](../../tools/x86/README.md), der viele weitere Funktionen von MS-DOS anbietet.
- **CP/M** meint CP/M 2.2, CP/M 3 (CP/M Plus) und CP/M-86. Hat nur eines davon die Funktion,
  steht das in der Erklärung. Funktionen, die es nur in MP/M und anderen Verwandten gibt,
  fehlen. Die Handbücher von CP/M zählen dezimal, Funktion 44 ist hier also 0x2C.
- Bedeutet eine Nummer in CP/M etwas anderes als in MS-DOS, hat sie zwei Zeilen.
- Funktionen, die es nur in den ROM-Versionen von MS-DOS (0x6D bis 0x6F) oder erst ab
  Windows 95 (0x70 bis 0x73) gibt, fehlen, bis auf 0x7143, das auch Retro-DOS benutzt.

## Unterschiede bei allen Funktionen

| | Retro-DOS | MS-DOS |
|---|---|---|
| Aufruf | `SVC #0`, Nummer in `x8` | `INT 21h`, Nummer in `AH` |
| Parameter | `x0` bis `x2`, Adressen mit 64 Bit | 16-Bit-Register, Adressen aus Segment und Offset |
| Ergebnis | `x0`, Fehler sind negativ (`ERR_...` in [`bdos.h`](../../kernel/bdos.h)) | Register, Fehler meistens mit Carry-Flag und einer Nummer in `AX` |
| Dateinamen | lange Namen, ein Pfad hat bis zu 259 Zeichen | 8.3 |
| Unbekannte Nummer | -1 | 0 in `AL` |

In der letzten Spalte der Tabelle steht nur, was darüber hinausgeht.

## Tabelle

| Nummer | Kurzname | Retro-DOS | MS-DOS 6.22 | CP/M | Zweck | Abweichungen von MS-DOS |
|---|---|:-:|:-:|:-:|---|---|
| 0x00 | Terminate Program | – | X | X | Programm beenden |  |
| 0x01 | Read Keyboard with Echo | X | X | X | Ein Zeichen lesen und anzeigen | Sondertasten wie die Pfeile kommen als ESC-Sequenzen, nicht als 0 und ein zweiter Code. Strg-Z am Ende einer umgeleiteten Eingabe |
| 0x02 | Display Character | X | X | X | Ein Zeichen ausgeben |  |
| 0x03 | Auxiliary Input | – | X | X | Ein Zeichen vom Hilfsgerät lesen (serielle Schnittstelle, bei CP/M anfangs der Lochstreifenleser) |  |
| 0x04 | Auxiliary Output | – | X | X | Ein Zeichen an das Hilfsgerät senden |  |
| 0x05 | Print Character | – | X | X | Ein Zeichen an den Drucker senden |  |
| 0x06 | Direct Console I/O | – | X | X | Ein Zeichen ohne Sonderbehandlung von Strg-C usw. lesen oder ausgeben, ohne zu warten |  |
| 0x07 | Direct Console Input | – | X | – | Auf ein Zeichen warten, ohne Anzeige und ohne Prüfung auf Strg-C |  |
| 0x07 | Get I/O Byte / Aux Input Status | – | – | X | CP/M 2: Zuordnung der Geräte lesen (I/O-Byte). CP/M 3: Wartet ein Zeichen am Hilfsgerät? |  |
| 0x08 | Read Keyboard Without Echo | X | X | – | Ein Zeichen lesen, ohne es anzuzeigen | Wie bei 0x01 |
| 0x08 | Set I/O Byte / Aux Output Status | – | – | X | CP/M 2: Zuordnung der Geräte setzen. CP/M 3: Kann das Hilfsgerät ein Zeichen annehmen? |  |
| 0x09 | Display String | X | X | X | Einen Text ausgeben | Der Text endet mit einem Nullbyte statt mit `$` |
| 0x0A | Buffered Keyboard Input | X | X | X | Eine Zeile in einen Puffer lesen | Der Text endet mit einem Nullbyte statt mit CR. Liefert 0, nach Strg-C und am Ende einer umgeleiteten Eingabe einen Fehler. COMMAND.COM bekommt zusätzlich frühere Zeilen und Ergänzung mit Tab |
| 0x0B | Check Keyboard Status | X | X | X | Wartet ein Zeichen? | 1 = ja statt FFh. Eine umgeleitete Eingabe gilt immer als bereit |
| 0x0C | Flush Buffer, Read Keyboard | – | X | – | Vorab getippte Tasten verwerfen, dann eine Eingabefunktion aufrufen |  |
| 0x0C | Return Version Number | – | – | X | Version von CP/M (MS-DOS: 0x30) |  |
| 0x0D | Reset Drive | – | X | X | MS-DOS: alle Puffer auf die Datenträger schreiben. CP/M: außerdem Laufwerk A: zum aktuellen machen |  |
| 0x0E | Set Default Drive | X | X | X | Aktuelles Laufwerk wechseln, 0 = A: | Liefert 0 oder einen Fehler statt der Anzahl der Laufwerke |
| 0x0F | Open File with FCB | – | X | X | Datei über einen Dateisteuerblock (FCB) öffnen |  |
| 0x10 | Close File with FCB | – | X | X | Datei über einen FCB schließen |  |
| 0x11 | Find First File with FCB | – | X | X | Erste passende Datei über einen FCB suchen |  |
| 0x12 | Find Next File with FCB | – | X | X | Nächste passende Datei über einen FCB suchen |  |
| 0x13 | Delete File with FCB | – | X | X | Dateien über einen FCB löschen |  |
| 0x14 | Sequential Read | – | X | X | Nächsten Datensatz über einen FCB lesen |  |
| 0x15 | Sequential Write | – | X | X | Nächsten Datensatz über einen FCB schreiben |  |
| 0x16 | Create File with FCB | – | X | X | Datei über einen FCB anlegen |  |
| 0x17 | Rename File with FCB | – | X | X | Dateien über einen FCB umbenennen |  |
| 0x18 | Return Login Vector | – | – | X | Welche Laufwerke sind angemeldet? Je ein Bit. In MS-DOS eine leere Funktion, die nur 0 liefert |  |
| 0x19 | Get Default Drive | X | X | X | Nummer des aktuellen Laufwerks, 0 = A: |  |
| 0x1A | Set Disk Transfer Address | – | X | X | Puffer (DTA, in CP/M DMA-Adresse) für Suche und FCB-Funktionen festlegen |  |
| 0x1B | Get Default Drive Data | – | X | – | Größe und Anzahl der Cluster und Medientyp des aktuellen Laufwerks |  |
| 0x1B | Get Allocation Vector Address | – | – | X | Adresse der Bitmap der belegten Blöcke |  |
| 0x1C | Get Drive Data | – | X | – | Wie 0x1B von MS-DOS, für ein beliebiges Laufwerk |  |
| 0x1C | Write Protect Disk | – | – | X | Aktuelles Laufwerk bis zum nächsten Zurücksetzen gegen Schreiben schützen |  |
| 0x1D | Get Read-Only Vector | – | – | X | Welche Laufwerke sind schreibgeschützt? In MS-DOS eine leere Funktion, die nur 0 liefert |  |
| 0x1E | Set File Attributes | – | – | X | Attribute einer Datei über einen FCB setzen. In MS-DOS eine leere Funktion, die nur 0 liefert, siehe 0x43 |  |
| 0x1F | Get Default DPB | – | X | X | Adresse des Parameterblocks (DPB) des aktuellen Laufwerks |  |
| 0x20 | Set/Get User Code | – | – | X | Benutzernummer (0 bis 15) abfragen oder wechseln. In MS-DOS eine leere Funktion, die nur 0 liefert |  |
| 0x21 | Random Read | – | X | X | Beliebigen Datensatz über einen FCB lesen |  |
| 0x22 | Random Write | – | X | X | Beliebigen Datensatz über einen FCB schreiben |  |
| 0x23 | Get File Size | – | X | X | Größe einer Datei in Datensätzen, über einen FCB |  |
| 0x24 | Set Random Record Number | – | X | X | Datensatznummer für den wahlfreien Zugriff aus der aktuellen Position berechnen |  |
| 0x25 | Set Interrupt Vector | – | X | – | Behandlungsroutine eines Interrupts setzen |  |
| 0x25 | Reset Drive | – | – | X | Bestimmte Laufwerke zurücksetzen, etwa nach einem Diskettenwechsel |  |
| 0x26 | Create New PSP | – | X | – | Programmvorspann (PSP) für ein neues Programm anlegen |  |
| 0x27 | Random Block Read | – | X | – | Mehrere Datensätze über einen FCB lesen |  |
| 0x28 | Random Block Write | – | X | – | Mehrere Datensätze über einen FCB schreiben |  |
| 0x28 | Write Random with Zero Fill | – | – | X | Wie 0x22, füllt aber neu belegte Blöcke mit Nullen |  |
| 0x29 | Parse Filename | – | X | – | Dateinamen aus einem Text in einen FCB umwandeln (CP/M 3: 0x98) |  |
| 0x2A | Get Date | X | X | – | Datum abfragen | Füllt eine Struktur mit Datum und Uhrzeit, genau wie 0x2C |
| 0x2A | Lock Record | – | – | X | CP/M 3: Datensatz sperren. Nur für Programme von MP/M da, immer erfolgreich |  |
| 0x2B | Set Date | X | X | – | Datum setzen | Zeiger auf eine Struktur. Ein ungültiges Datum liefert einen negativen Fehler statt FFh |
| 0x2B | Unlock Record | – | – | X | CP/M 3: Datensatz freigeben. Nur für Programme von MP/M da, immer erfolgreich |  |
| 0x2C | Get Time | X | X | – | Uhrzeit abfragen | Füllt eine Struktur mit Datum und Uhrzeit, genau wie 0x2A |
| 0x2C | Set Multi-Sector Count | – | – | X | CP/M 3: Anzahl der Datensätze, die Lese- und Schreibfunktionen auf einmal übertragen |  |
| 0x2D | Set Time | X | X | – | Uhrzeit setzen | Wie bei 0x2B |
| 0x2D | Set BDOS Error Mode | – | – | X | CP/M 3: Programm bei Fehlern beenden oder ihm den Fehler melden |  |
| 0x2E | Set/Reset Verify Flag | – | X | – | Prüfen nach dem Schreiben ein- oder ausschalten |  |
| 0x2E | Get Disk Free Space | – | – | X | CP/M 3: freier Platz eines Laufwerks |  |
| 0x2F | Get Disk Transfer Address | – | X | – | Die mit 0x1A gesetzte Adresse abfragen |  |
| 0x2F | Chain to Program | – | – | X | CP/M 3: beenden und ein anderes Programm starten |  |
| 0x30 | Get Version Number | – | X | – | Version von MS-DOS |  |
| 0x30 | Flush Buffers | – | – | X | CP/M 3: alle Puffer auf die Datenträger schreiben |  |
| 0x31 | Keep Program | – | X | – | Programm beenden, aber im Speicher behalten (TSR) |  |
| 0x31 | Get/Set System Control Block | – | – | X | CP/M 3: Variablen des Systems lesen oder ändern |  |
| 0x32 | Get DPB | – | X | – | Adresse des Parameterblocks (DPB) eines beliebigen Laufwerks |  |
| 0x32 | Direct BIOS Call | – | – | X | CP/M 3 und CP/M-86: Funktion des BIOS aufrufen |  |
| 0x33 | Ctrl-C Check | X | X | – | Retro-DOS: Wurde Strg-C gedrückt? MS-DOS: abfragen oder setzen, wann auf Strg-C geprüft wird (00h, 01h), Startlaufwerk (05h), Version (06h) | **Andere Bedeutung.** 0 = wurde es gedrückt, 1 = das Programm behandelt Strg-C ab jetzt selbst, 2 = erledigt, 3 = Strg-C beendet das Programm wieder, 4 = doch nicht erledigt, das Programm darüber soll es sehen. Die Unterfunktionen von MS-DOS gibt es nicht |
| 0x33 | Set DMA Base | – | – | X | CP/M-86: Segment der mit 0x1A gesetzten Adresse |  |
| 0x34 | Get InDOS Flag Address | – | X | – | Adresse der Anzeige, ob MS-DOS gerade beschäftigt ist |  |
| 0x34 | Get DMA Address | – | – | X | CP/M-86: Segment und Offset des Puffers abfragen |  |
| 0x35 | Get Interrupt Vector | – | X | – | Behandlungsroutine eines Interrupts abfragen |  |
| 0x35 | Get Maximum Memory | – | – | X | CP/M-86: größten freien Speicherbereich belegen |  |
| 0x36 | Get Disk Free Space | X | X | – | Größe und freier Platz eines Laufwerks | Füllt eine Struktur mit dem Namen des Datenträgers und beiden Größen in Byte (64 Bit) statt in Clustern und Sektoren |
| 0x36 | Get Absolute Maximum Memory | – | – | X | CP/M-86: größtmöglicher Bereich ab einer bestimmten Adresse |  |
| 0x37 | Get/Set Switch Character | – | X | – | Zeichen, das Optionen einleitet, normalerweise `/` (undokumentiert) |  |
| 0x37 | Allocate Memory | – | – | X | CP/M-86: Speicher belegen |  |
| 0x38 | Get/Set Country Information | – | X | – | Schreibweise von Datum, Uhrzeit, Zahlen und Währung |  |
| 0x38 | Allocate Absolute Memory | – | – | X | CP/M-86: Speicher ab einer bestimmten Adresse belegen |  |
| 0x39 | Create Directory | X | X | – | Verzeichnis anlegen |  |
| 0x39 | Free Memory | – | – | X | CP/M-86: Speicher zurückgeben |  |
| 0x3A | Remove Directory | X | X | – | Leeres Verzeichnis löschen |  |
| 0x3A | Free All Memory | – | – | X | CP/M-86: allen Speicher zurückgeben |  |
| 0x3B | Change Current Directory | X | X | – | Aktuelles Verzeichnis eines Laufwerks wechseln |  |
| 0x3B | Load Overlay / Program Load | – | – | X | CP/M 3: Teil eines Programms nachladen. CP/M-86: Programm laden |  |
| 0x3C | Create File with Handle | X | X | – | Datei anlegen oder eine vorhandene leeren, liefert ein Handle | Nur die Attribute Schreibgeschützt und Versteckt. An Geräten gibt es nur `CON` und `NUL` |
| 0x3C | Call RSX | – | – | X | CP/M 3: residente Systemerweiterung aufrufen |  |
| 0x3D | Open File with Handle | X | X | – | Vorhandene Datei öffnen, liefert ein Handle | Nur die Modi 0 bis 2, ohne Bits für gemeinsamen Zugriff und Vererbung. Lesen dürfen mehrere, zum Schreiben muss die Datei frei sein. Geräte wie bei 0x3C |
| 0x3E | Close File with Handle | X | X | – | Datei schließen | Die Handles 0 bis 2 lassen sich nicht schließen, der Aufruf bewirkt nichts |
| 0x3F | Read File or Device | X | X | – | Aus einer Datei oder von einem Gerät lesen | Anzahl der Bytes mit 64 Bit. Von Anfang an offen sind nur die Handles 0 bis 2, nicht 3 (`AUX`) und 4 (`PRN`) |
| 0x40 | Write File or Device | X | X | – | In eine Datei oder auf ein Gerät schreiben | Wie bei 0x3F. 0 Bytes zu schreiben schneidet die Datei nicht an der aktuellen Position ab |
| 0x41 | Delete File | X | X | – | Datei löschen |  |
| 0x42 | Move File Pointer | X | X | – | Position in einer Datei ändern | Abstand mit 64 Bit in einem Register. Eine Position vor dem Anfang ist ein Fehler |
| 0x43 | Get/Set File Attributes | X | X | – | Attribute einer Datei abfragen (00h) oder setzen (01h) | Fragt nur ab, ohne Unterfunktion. Zum Setzen gibt es 0x7143 |
| 0x44 | IOCTL | X | X | – | Retro-DOS: Ist ein Handle die Konsole? MS-DOS: 18 Unterfunktionen (00h bis 11h) für Geräte und Laufwerke | Nur ein kleiner Teil von Unterfunktion 00h: 1 = Konsole, 0 = Datei oder `NUL`, statt der Bits zum Gerät |
| 0x45 | Duplicate File Handle | X | X | – | Zweites Handle für eine offene Datei bekommen | Liefert das erste freie Handle ab `from`, aber nie 0 bis 2. Beide teilen sich die Position in der Datei, und jedes muss geschlossen werden |
| 0x46 | Force Duplicate File Handle | X | X | – | Ein Handle auf eine andere Datei zeigen lassen, für Umleitungen | Geht für alle Handles von 0 bis 63. Liefert die alte Zuordnung von `which`, die sich als `handle` zurückgeben lässt, 0x45 ist dafür also nicht nötig. Als `handle` bedeuten 0 bis 2 immer die Konsole, und -1 ändert nichts und liefert nur die Zuordnung |
| 0x47 | Get Current Directory | X | X | – | Aktuelles Verzeichnis eines Laufwerks, ohne Laufwerk und führenden `\` | Der Puffer braucht 260 statt 64 Bytes |
| 0x48 | Allocate Memory | X | X | – | Speicher belegen | Größe in Byte statt in Paragrafen zu 16 Byte. Liefert die Adresse oder 0, wenn der Platz nicht reicht, und nicht die Größe des größten freien Blocks |
| 0x49 | Free Allocated Memory | X | X | – | Speicher zurückgeben | Adresse statt Segment |
| 0x4A | Set Memory Block Size | – | X | – | Belegten Speicher vergrößern oder verkleinern |  |
| 0x4B | Load and Execute Program | X | X | – | Programm starten und auf sein Ende warten. MS-DOS kann es auch nur laden (01h) oder ein Overlay laden (03h) | Nur Starten. Parameter und Umgebung sind direkte Zeiger, es gibt keinen Parameterblock. Programme für MS-DOS werden erkannt und mit einem eigenen Fehler abgelehnt, COMMAND.COM ruft dann `x86` auf. Eine Textdatei mit der Zeile `#!link anderes.com` steht für dieses Programm, das den Namen des Verweises als seinen eigenen sieht |
| 0x4C | End Program | X | X | – | Programm mit einem Rückgabewert beenden | Rückgabewert mit 64 statt 8 Bit |
| 0x4D | Get Child-Program Return Value | X | X | – | Rückgabewert des zuletzt gestarteten Programms | Lässt sich mehrmals lesen. Sagt nicht, wie das Programm endete, nach Strg-C ist der Wert 255 |
| 0x4E | Find First File | X | X | – | Erste passende Datei suchen | Das Ergebnis landet in einer übergebenen Struktur statt in der DTA, mit langem und kurzem Namen. Findet alle Dateien, eine Auswahl nach Attributen gibt es nicht |
| 0x4F | Find Next File | X | X | – | Nächste passende Datei suchen | Braucht die Struktur von 0x4E |
| 0x50 | Set PSP Address | – | X | – | PSP des laufenden Programms setzen |  |
| 0x51 | Get PSP Address | – | X | – | PSP des laufenden Programms abfragen, wie 0x62 |  |
| 0x52 | Get List of Lists | – | X | – | Adresse interner Tabellen (undokumentiert) |  |
| 0x53 | Translate BPB to DPB | – | X | – | Laufwerksparameterblock aus den Angaben im Bootsektor berechnen (undokumentiert) |  |
| 0x54 | Get Verify State | – | X | – | Einstellung von 0x2E abfragen |  |
| 0x55 | Create Child PSP | – | X | – | PSP für ein Kindprogramm anlegen (undokumentiert) |  |
| 0x56 | Rename File | X | X | – | Datei oder Verzeichnis umbenennen oder auf demselben Laufwerk verschieben |  |
| 0x57 | Get/Set File Date and Time | X | X | – | Datum und Uhrzeit einer offenen Datei abfragen (00h) oder setzen (01h) | Setzt nur, ohne Unterfunktion, und die Datei muss zum Schreiben offen sein. Zum Abfragen dient 0x4E |
| 0x58 | Allocation Strategy | – | X | – | Wie 0x48 nach Speicher sucht und ob der obere Speicher (UMB) dazugehört |  |
| 0x59 | Get Extended Error | – | X | – | Einzelheiten zum letzten Fehler |  |
| 0x5A | Create Temporary File | – | X | – | Datei mit einem noch freien Namen anlegen |  |
| 0x5B | Create New File | – | X | – | Datei anlegen, aber nur, wenn es sie noch nicht gibt |  |
| 0x5C | Lock/Unlock File | – | X | – | Teil einer Datei für andere sperren oder freigeben |  |
| 0x5D | Server Functions | – | X | – | Interne Funktionen für Netzwerke, unter anderem 0Ah: erweiterten Fehler setzen |  |
| 0x5E | Network Machine Name and Printer | – | X | – | Name des Computers im Netzwerk (00h), Einstellungen für Netzwerkdrucker (02h, 03h) |  |
| 0x5F | Network Connections | – | X | – | Verbindungen zu Netzlaufwerken und -druckern auflisten (02h), herstellen (03h) und trennen (04h) |  |
| 0x60 | Get Full Path | X | X | – | Aus einem Namen den vollständigen Pfad bilden (in MS-DOS undokumentiert, bekannt als TRUENAME) | Der Puffer braucht 260 statt 128 Bytes |
| 0x62 | Get PSP Address | – | X | – | PSP des laufenden Programms abfragen |  |
| 0x62 | Free Blocks | – | – | X | CP/M 3: Blöcke nie geschlossener Dateien freigeben |  |
| 0x63 | Get DBCS Lead Byte Table | – | X | – | Tabelle für Zeichen aus zwei Bytes in ostasiatischen Versionen. Laut Microsoft veraltet |  |
| 0x63 | Truncate File | – | – | X | CP/M 3: Datei nach einem Datensatz abschneiden |  |
| 0x64 | Set Device Driver Lookahead | – | X | – | Interne Einstellung zum Lesen von der Tastatur, von PRINT benutzt (undokumentiert) |  |
| 0x64 | Set Directory Label | – | – | X | CP/M 3: Namen eines Laufwerks und Optionen für Passwörter und Zeitstempel setzen |  |
| 0x65 | Get Extended Country Information | – | X | – | Tabellen für Großbuchstaben, Sortierung und Dateinamen, Zeichen in Großbuchstaben umwandeln |  |
| 0x65 | Return Directory Label Data | – | – | X | CP/M 3: Optionen von 0x64 abfragen |  |
| 0x66 | Get/Set Global Code Page | – | X | – | Zeichensatz (Codepage) abfragen oder wechseln |  |
| 0x66 | Read File Date Stamps | – | – | X | CP/M 3: Zeitstempel und Passwortschutz einer Datei lesen |  |
| 0x67 | Set Maximum Handle Count | – | X | – | Wie viele Dateien das Programm öffnen darf |  |
| 0x67 | Write File XFCB | – | – | X | CP/M 3: Passwort einer Datei setzen |  |
| 0x68 | Commit File | X | X | – | Puffer einer Datei auf den Datenträger schreiben | Sonst bekommt eine Datei ihre neue Größe erst beim Schließen |
| 0x68 | Set Date and Time | – | – | X | CP/M 3: Datum und Uhrzeit setzen |  |
| 0x69 | Get/Set Disk Serial Number | – | X | – | Seriennummer und Name eines Datenträgers (undokumentiert) |  |
| 0x69 | Get Date and Time | – | – | X | CP/M 3: Datum und Uhrzeit abfragen |  |
| 0x6A | Commit File | – | X | – | Wie 0x68 (undokumentiert) |  |
| 0x6A | Set Default Password | – | – | X | CP/M 3: Passwort, das bei geschützten Dateien probiert wird |  |
| 0x6B | Return Serial Number | – | – | X | CP/M 3: Seriennummer des Systems. In MS-DOS ab Version 5 eine leere Funktion, die nur 0 liefert |  |
| 0x6C | Extended Open/Create | – | X | – | Vereint 0x3C, 0x3D und 0x5B: legt fest, was passiert, wenn es die Datei gibt oder nicht gibt |  |
| 0x6C | Get/Set Program Return Code | – | – | X | CP/M 3: Rückgabewert für das nächste Programm |  |
| 0x6D | Get/Set Console Mode | – | – | X | CP/M 3: wie Ein- und Ausgabe mit Strg-C, Strg-S, Tabulatoren usw. umgehen |  |
| 0x6E | Get/Set Output Delimiter | – | – | X | CP/M 3: Zeichen, das einen Text für 0x09 beendet, anfangs `$` |  |
| 0x6F | Print Block | – | – | X | CP/M 3: Text mit angegebener Länge ausgeben |  |
| 0x70 | List Block | – | – | X | CP/M 3: Text mit angegebener Länge an den Drucker senden |  |
| 0x98 | Parse Filename | – | – | X | CP/M 3: Dateinamen aus einem Text in einen FCB umwandeln (MS-DOS: 0x29) |  |
| 0x100 | Graphics Mode | X | – | – | Grafik mit 640 x 480 Pixeln ein- oder ausschalten, liefert den alten Zustand |  |
| 0x101 | Draw Image | X | – | – | Im Grafikmodus ein Bild zeichnen |  |
| 0x102 | Read Screen Text | X | – | – | Zeichen und Farben des Textbildschirms abholen |  |
| 0x103 | Check Devices | X | – | – | Sofort nach angeschlossenen und entfernten Geräten sehen |  |
| 0x104 | Get PCI Device | X | – | – | Angaben zu einem PCI-Gerät |  |
| 0x105 | Get USB Device | X | – | – | Angaben zu einem USB-Gerät |  |
| 0x106 | Get Drive Place | X | – | – | Auf welchem Gerät und welcher Partition liegt ein Laufwerk? |  |
| 0x107 | Set Glyphs | X | – | – | Bilder von Zeichen ändern oder die normalen zurückholen |  |
| 0x108 | Get Glyphs | X | – | – | Bilder aller 256 Zeichen abholen |  |
| 0x109 | Print Symbol | X | – | – | Das Symbol eines Zeichens ausgeben, auch von Steuerzeichen |  |
| 0x10A | Get Network Adapter | X | – | – | Zustand, Adressen und Zähler eines Netzwerkadapters |  |
| 0x10B | Get ARP Entry | X | – | – | Bekannte Hardwareadressen im Netzwerk |  |
| 0x10C | ARP Request | X | – | – | Welche Hardwareadresse gehört zu einer IP-Adresse? |  |
| 0x10D | Ping | X | – | – | Paket an eine IP-Adresse senden und auf die Antwort warten |  |
| 0x10E | UDP Open | X | – | – | UDP-Socket öffnen |  |
| 0x10F | UDP Send | X | – | – | UDP-Paket senden |  |
| 0x110 | UDP Receive | X | – | – | Auf ein UDP-Paket warten |  |
| 0x111 | UDP Close | X | – | – | UDP-Socket schließen |  |
| 0x112 | TCP Connect | X | – | – | TCP-Verbindung aufbauen |  |
| 0x113 | TCP Send | X | – | – | Daten über eine TCP-Verbindung senden |  |
| 0x114 | TCP Receive | X | – | – | Daten aus einer TCP-Verbindung empfangen |  |
| 0x115 | TCP Close | X | – | – | TCP-Socket schließen |  |
| 0x116 | Random Bytes | X | – | – | Zufallszahlen von der Hardware, für Verschlüsselung |  |
| 0x117 | TCP Listen | X | – | – | An einem Port auf TCP-Verbindungen warten |  |
| 0x118 | TCP Accept | X | – | – | Nächste Verbindung an diesem Port abholen |  |
| 0x119 | TCP Info | X | – | – | Zustand einer TCP-Verbindung |  |
| 0x11A | TCP Finish | X | – | – | Nichts mehr senden, aber weiter empfangen |  |
| 0x11B | Start Capture | X | – | – | Kopien aller Netzwerkpakete aufheben oder damit aufhören |  |
| 0x11C | Get Captured Packet | X | – | – | Nächste Kopie abholen |  |
| 0x11D | Large Screen | X | – | – | Grafik in Echtfarben mit den Pixeln des Monitors |  |
| 0x11E | Draw Picture | X | – | – | Auf dem großen Bildschirm zeichnen |  |
| 0x11F | Get Mouse | X | – | – | Bewegungen, Tasten und Rad der Maus |  |
| 0x120 | Read Kernel Message | X | – | – | Meldungen des Kernels, für `dmesg` |  |
| 0x121 | Get Keyboard | X | – | – | Name und Belegung einer Tastatur |  |
| 0x122 | Set Keyboard Layout | X | – | – | Belegung einer oder aller Tastaturen ändern |  |
| 0x123 | Run on Core | X | – | – | Programm auf dem zweiten Kern starten, ohne darauf zu warten |  |
| 0x124 | Get Core | X | – | – | Was tut der zweite Kern? |  |
| 0x125 | Stop Core | X | – | – | Programm auf dem zweiten Kern beenden |  |
| 0x126 | Set Service | X | – | – | Programm starten, sobald sich jemand mit einem Port verbindet, oder diesen Dienst entfernen |  |
| 0x127 | Get Service | X | – | – | Angaben zu einem Dienst |  |
| 0x128 | Get Service Port | X | – | – | Für welchen Port wurde dieses Programm als Dienst gestartet? |  |
| 0x129 | Look at Session | X | – | – | Was zeigt der Bildschirm? Für `sshd` |  |
| 0x12A | Type into Session | X | – | – | Zeichen eingeben, als kämen sie von der Tastatur, für `sshd` |  |
| 0x12B | Write Kernel Message | X | – | – | Meldung für `dmesg` hinzufügen |  |
| 0x12C | Get System Information | X | – | – | Angaben zum Computer, etwa Speicher und Zeit seit dem Einschalten |  |
| 0x12D | WLAN Scan | X | – | – | Nach WLANs in der Nähe suchen |  |
| 0x12E | Get WLAN State | X | – | – | Zustand der WLAN-Verbindung |  |
| 0x12F | WLAN Reconfigure | X | – | – | `wpa_supplicant.conf` neu lesen und verbinden |  |
| 0x130 | Restart | X | – | – | Den Rechner neu starten, auf Wunsch von einer anderen Partition oder einmalig mit `tryboot.txt` |  |
| 0x131 | Protect Memory | X | – | – | Den Zugriff auf einen Teil des eigenen Speichers verbieten. Die C-Bibliothek legt ihn ans Ende des Stacks |  |
| 0x132 | Fork Program | X | – | – | Das Programm zweimal fortsetzen wie `fork()` in Unix, aber nacheinander: Das Kind bekommt 0 und läuft zuerst. Endet es, bekommt sein Elternteil Speicher, Register, Umleitungen und aktuelle Verzeichnisse zurück und macht mit der Nummer des Kindes weiter. In x1 steht dann der Rückgabewert des Kindes, im Kind dessen eigene Nummer. Bis zu 15 Kopien ineinander |  |
| 0x133 | Create Pipe | X | – | – | Eine Pipe im Speicher anlegen: Was nach `handles[1]` geschrieben wird, lässt sich aus `handles[0]` lesen. Lesen wartet nie, eine leere Pipe ist zu Ende. Bis zu 64 MB können darin warten |  |
| 0x7143 | Set File Attributes | X | – | – | Attribute einer Datei setzen. Die Nummer stammt aus Windows 95, dort fragt 7143h Attribute von Dateien mit langen Namen ab und setzt sie | Nicht in MS-DOS 6.22, dort erledigt das 0x43 mit Unterfunktion 01h. Ohne die Unterfunktionen von Windows 95 |

## Aufruf der Funktionen von Retro-DOS

Programme in C benutzen `bdos_call()`, `bdos_call2()` und `bdos_call3()` aus
[`bdos.h`](../../kernel/bdos.h) oder die C-Bibliothek. Die Strukturen stehen dort und in
[`devices.h`](../../kernel/devices.h), [`image.h`](../../kernel/image.h),
[`log.h`](../../kernel/log.h) und [`reboot.h`](../../kernel/reboot.h). „error“ ist eine der
negativen Zahlen `ERR_...`. Bei Laufwerken bedeutet 0 das aktuelle, 1 = A: und so weiter, nur
0x0E und 0x19 zählen ab 0 = A:.

| Nummer | Kurzname | `x0`, `x1`, `x2` | Ergebnis in `x0` |
|---|---|---|---|
| 0x01 | Read Keyboard with Echo |  | character |
| 0x02 | Display Character | `char c` |  |
| 0x08 | Read Keyboard Without Echo |  | character |
| 0x09 | Display String | `const char *text` |  |
| 0x0A | Buffered Keyboard Input | `uint8_t *buf` | 0 or error |
| 0x0B | Check Keyboard Status |  | 1 or 0 |
| 0x0E | Set Default Drive | `int drive` | 0 or error |
| 0x19 | Get Default Drive |  | drive |
| 0x2A | Get Date | `struct date_time *` |  |
| 0x2B | Set Date | `const struct date_time *` | 0 or error |
| 0x2C | Get Time | `struct date_time *` |  |
| 0x2D | Set Time | `const struct date_time *` | 0 or error |
| 0x33 | Ctrl-C Check | `BREAK_...` | 1 = pressed, 0 |
| 0x36 | Get Disk Free Space | `int drive, struct drive_info *` | 0 or error |
| 0x39 | Create Directory | `const char *path` | 0 or error |
| 0x3A | Remove Directory | `const char *path` | 0 or error |
| 0x3B | Change Current Directory | `const char *path` | 0 or error |
| 0x3C | Create File with Handle | `const char *path, int attributes` | handle or error |
| 0x3D | Open File with Handle | `const char *path, OPEN_...` | handle or error |
| 0x3E | Close File with Handle | `int handle` | 0 or error |
| 0x3F | Read File or Device | `int handle, void *buf, uint64_t size` | bytes or error |
| 0x40 | Write File or Device | `int handle, const void *buf, uint64_t size` | bytes or error |
| 0x41 | Delete File | `const char *path` | 0 or error |
| 0x42 | Move File Pointer | `int handle, int64_t offset, SEEK_FROM_...` | position or error |
| 0x43 | Get/Set File Attributes | `const char *path` | FILE_... or error |
| 0x44 | IOCTL | `int handle` | 1 or 0 |
| 0x45 | Duplicate File Handle | `int handle, int from` | new handle or error |
| 0x46 | Force Duplicate File Handle | `int handle, int which` | old assignment or error |
| 0x47 | Get Current Directory | `int drive, char *buf` | 0 or error |
| 0x48 | Allocate Memory | `uint64_t size` | address or 0 |
| 0x49 | Free Allocated Memory | `uint64_t address` | 0 or error |
| 0x4B | Load and Execute Program | `const char *path, const char *args, const char *env` | 0 or error |
| 0x4C | End Program | `int64_t code` | does not return |
| 0x4D | Get Child-Program Return Value |  | exit code |
| 0x4E | Find First File | `const char *pattern, struct find_data *` | 0 or error |
| 0x4F | Find Next File | `struct find_data *` | 0 or error |
| 0x56 | Rename File | `const char *from, const char *to` | 0 or error |
| 0x57 | Get/Set File Date and Time | `int handle, uint16_t date, uint16_t time` | 0 or error |
| 0x60 | Get Full Path | `const char *name, char *buf` | 0 or error |
| 0x68 | Commit File | `int handle` | 0 or error |
| 0x100 | Graphics Mode | `int on` | old state |
| 0x101 | Draw Image | `const struct image *` |  |
| 0x102 | Read Screen Text | `uint16_t cells[30 * 80]` | row * 256 + column |
| 0x103 | Check Devices |  | 0 |
| 0x104 | Get PCI Device | `int number, struct pci_info *` | 0 or error |
| 0x105 | Get USB Device | `int number, struct usb_info *` | 0 or error |
| 0x106 | Get Drive Place | `int drive, struct drive_place *` | 0 or error |
| 0x107 | Set Glyphs | `int first, int count, const uint8_t *images` | 0 |
| 0x108 | Get Glyphs | `uint8_t images[256 * 16]` | 0 |
| 0x109 | Print Symbol | `char c` | 0 |
| 0x10A | Get Network Adapter | `int number, struct net_info *` | 0 or error |
| 0x10B | Get ARP Entry | `int number, struct arp_entry *` | 0 or error |
| 0x10C | ARP Request | `struct arp_entry *` | 0 or error |
| 0x10D | Ping | `struct ping *` | 0 or error |
| 0x10E | UDP Open | `int port` | socket or error |
| 0x10F | UDP Send | `const struct udp_packet *` | 0 or error |
| 0x110 | UDP Receive | `struct udp_packet *` | 0 or error |
| 0x111 | UDP Close | `int socket` | 0 or error |
| 0x112 | TCP Connect | `const struct tcp_connect *` | socket or error |
| 0x113 | TCP Send | `const struct tcp_data *` | 0 or error |
| 0x114 | TCP Receive | `struct tcp_data *` | 0 or error |
| 0x115 | TCP Close | `int socket` | 0 or error |
| 0x116 | Random Bytes | `void *buf, uint64_t size` | 0 or error |
| 0x117 | TCP Listen | `int port` | socket or error |
| 0x118 | TCP Accept | `const struct tcp_accept *` | socket or error |
| 0x119 | TCP Info | `struct tcp_info *` | 0 or error |
| 0x11A | TCP Finish | `int socket` | 0 or error |
| 0x11B | Start Capture | `int bytes` | 0 or error |
| 0x11C | Get Captured Packet | `struct net_capture *` | 0 or error |
| 0x11D | Large Screen | `struct screen_size *` | 0 or error |
| 0x11E | Draw Picture | `const struct picture *` | 0 |
| 0x11F | Get Mouse | `struct mouse_event * or 0` | 1, 0 or error |
| 0x120 | Read Kernel Message | `uint64_t number, struct log_entry *` | next number or error |
| 0x121 | Get Keyboard | `int number, struct keyboard_info *` | 0 or error |
| 0x122 | Set Keyboard Layout | `const char *layout, uint32_t keyboards` | 0 or error |
| 0x123 | Run on Core | `const char *path, const char *args, const char *env` | 0 or error |
| 0x124 | Get Core | `int core, struct core_info *` | 0 or error |
| 0x125 | Stop Core | `int core` | 0 or error |
| 0x126 | Set Service | `const struct service *` | 0 or error |
| 0x127 | Get Service | `int number, struct service_info *` | 0 or error |
| 0x128 | Get Service Port |  | port or 0 |
| 0x129 | Look at Session | `struct session_screen *` | 0 |
| 0x12A | Type into Session | `const char *keys, uint64_t count` | count or error |
| 0x12B | Write Kernel Message | `const char *subsystem, const char *text` | 0 |
| 0x12C | Get System Information | `struct system_info *` | 0 |
| 0x12D | WLAN Scan | `struct wlan_network *, int count` | count or error |
| 0x12E | Get WLAN State | `struct wlan_state *` | 0 or error |
| 0x12F | WLAN Reconfigure |  | 0 or error |
| 0x130 | Restart | `int partition, RESTART_...` | error |
| 0x131 | Protect Memory | `void *start, uint64_t size` | 0 or error |
| 0x132 | Fork Program |  | 0 or number of the child, or error |
| 0x133 | Create Pipe | `int *handles` | 0 or error |
| 0x7143 | Set File Attributes | `const char *path, int attributes` | 0 or error |

## Quellen

Die Spalten zu MS-DOS und CP/M beruhen auf diesen Dokumenten:

- **MS-DOS, dokumentierte Funktionen:** Microsoft,
  [*MS-DOS Programmer's Reference*, Version 5, 1991](https://ftp.mirrorservice.org/sites/www.bitsavers.org/pdf/microsoft/msdos_5/Microsoft_-_MS-DOS_Programmers_Reference_1991.pdf),
  Kapitel 8. Abschnitt 8.4 nennt die veralteten Funktionen 18h, 1Dh, 1Eh, 20h, 61h und 63h.
- **MS-DOS, alle Nummern bis 6Ch:** Microsoft,
  [Quelltext von MS-DOS 4.0, `MS_TABLE.ASM`](https://github.com/microsoft/MS-DOS/blob/main/v4.0/src/DOS/MS_TABLE.ASM),
  die Tabelle der Systemaufrufe.
- **MS-DOS, undokumentierte Funktionen und Versionen:** Ralf Brown's Interrupt List,
  [`INT 21h`](http://www.ctyme.com/intr/int-21.htm), unter anderem
  [37h](http://www.ctyme.com/intr/rb-2752.htm), [52h](http://www.ctyme.com/intr/rb-2983.htm),
  [53h](http://www.ctyme.com/intr/rb-2985.htm), [55h](http://www.ctyme.com/intr/rb-2989.htm),
  [60h](http://www.ctyme.com/intr/rb-3137.htm), [61h](http://www.ctyme.com/intr/rb-3138.htm),
  [63h](http://www.ctyme.com/intr/rb-3143.htm), [64h](http://www.ctyme.com/intr/rb-3148.htm),
  [69h](http://www.ctyme.com/intr/rb-3171.htm), [6Ah](http://www.ctyme.com/intr/rb-3176.htm),
  [6Bh](http://www.ctyme.com/intr/rb-3178.htm), [6Dh](http://www.ctyme.com/intr/rb-3181.htm) und
  [71h](http://www.ctyme.com/intr/rb-3194.htm).
- **CP/M 2.2:** Digital Research, *CP/M Operating System Manual*,
  [Abschnitt 5, „CP/M 2 System Interface“](http://www.gaby.de/cpm/manuals/archive/cpm22htm/ch5.htm).
- **CP/M 3:** Digital Research,
  [*CP/M Plus Programmer's Guide*, April 1983](https://ftp.mirrorservice.org/sites/www.bitsavers.org/pdf/digitalResearch/cpm_plus/CPM_Plus_Programmers_Guide_Apr83.pdf),
  Abschnitt 3. Danach sind 38, 39 und 41 Funktionen von MP/M, die CP/M 3 nicht unterstützt.
- **CP/M-86:** Digital Research,
  [*CP/M-86 System Guide*, Juni 1983](https://ftp.mirrorservice.org/sites/www.bitsavers.org/pdf/digitalResearch/cpm-86/CPM-86_System_Guide_Jun83.pdf),
  Funktionen 50 bis 59.
- **Vergleich aller Versionen von CP/M:** John Elliott,
  [*BDOS system calls*](https://www.seasip.info/Cpm/bdos.html).

Eine Liste von Microsoft für genau die Version 6.22 lag nicht vor. Die Spalte stützt sich auf
das Handbuch zu Version 5 und die Versionsangaben der Interrupt List („DOS 4.0+“ und ähnlich).

## Aktuell halten

Diese Seite wird erzeugt, bitte nicht bearbeiten. Eine neue Funktion des Kernels braucht einen
Block in [`functions.txt`](functions.txt), danach `make docs` aufrufen. Das meldet Funktionen,
die in `kernel/bdos.c` stehen, aber nicht in der Tabelle, und umgekehrt.
