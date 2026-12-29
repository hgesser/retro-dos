# NC

Das ist NCN 0.8 (Network Commander for DOS), ein Dateimanager im Stil des
Norton Commander 5.5, angepasst für Retro-DOS. Copyright 2026 Kopf2k.

Quelle: https://sourceforge.net/projects/dos-smb-commander/, Commit b598c4d
vom 15. November 2026.

**Lizenz:** Mozilla Public License 2.0, siehe `LICENSE`. Sie gilt für alles
in diesem Ordner, auch für die Änderungen und die neuen Dateien.

## Änderungen für Retro-DOS (Dezember 2026)

Es fehlen: Netzwerk (SMB und FTP), Archive (ZIP, 7z, RAR), Maus, Grafikmodi und
der Disassembler für x86-Programme. Geänderte Dateien haben am Anfang einen
Vermerk, die übrigen sind unverändert.

- `retrodos.c`, `retrodos.h`: Bildschirm und Tastatur, statt `kbd.c` und
  `gfx.c`. Dazu Platzhalter für das, was es hier nicht gibt
- `vfs.c`: Zugriff auf die Laufwerke, neu geschrieben für das BDOS. Prüfung der
  Pfade und Fehlertexte stammen aus dem Original
- `dialogs.c`: Laufwerk wählen, Systeminformation, Konfiguration (aus `net.c`)
- `hexview.c`: neue Hex-Ansicht statt `hiew.c`
- `+`, `-` und `*` wählen Gruppen auch ohne Ziffernblock
- Versteckte Dateien erscheinen erst, wenn die Konfiguration es sagt

## Weitere Dateien

- `lang_en.inc`: englische Texte, im Original mit
  `python3 tools/sprache.py bauen lang_en.inc` aus `nc/lang_en.txt` erzeugt.
  Neue Texte stehen in `lang_en_retrodos.inc`
- `ncn.mnu`, `ncn.ext`, `tools.mnu`: Benutzermenü (F2), Zuordnung von Endungen
  zu Programmen und das Menü "Tools". Sie liegen auf dem Laufwerk neben `nc.com`,
  dort entsteht beim Beenden auch `NCN.INI`
