# Fremdanteile und Herkunft

GrooveDeck FM-1: Copyright (c) 2026 acidstefan, weitergegeben unter GNU GPL Version 3 mit der Linking-Ausnahme aus
[LICENSE.md](LICENSE.md). `LICENSE.md` und `THIRD_PARTY.md` sind unverändert aus FM1 Open übernommen (Commit
`4c7496daac04a95ff10d1afdcc8f9ead2dbabc41`); der dort genannte Urheber M-VAVE bezieht sich auf die Anteile aus FM1 Open.

- **FM1 Open** (https://github.com/m-vave/fm1_open, Copyright (c) 2026 珠海笙科智能科技有限公司 (M-VAVE), GPLv3 mit
  Linking-Ausnahme): Grundlage der Geräte-Firmware. Geänderte Dateien liegen in `fm1open/overlay/` und sind im
  Dateikopf mit Datum gekennzeichnet; `fm1open/install.ps1` zeigt, welche Dateien entfallen. Der Rest wird beim Bauen
  aus dem genannten Commit geholt. Die Installationsseite ist M-VAVEs Workbench mit eingebetteter GrooveDeck-Firmware.
- **Klangerzeugung, Sequencer, Arpeggiator, Presets:** portiert aus dem eigenen Projekt GrooveDeck (acidstefan/GrooveDeck).
- **Pixelfont** (`core/gd_font.c`, `tools/gen_font.py`): eigene Zeichnung.
- **Tastenmatrix-Tabelle** (`core/gd_input.c`, `k_cells`): Belegung der Werks-Firmware FM-1_010, wie sie fm1-nes dokumentiert (Keitark/fm1-nes, `firmware/nes/src/fm1_stock_keys.c`, Apache-2.0). Die Drehgeber-Kontakte sind aus der Board-Beschreibung des fm1-emulator abgeleitet (Fakten, kein Code übernommen).
- **Hardware-Treiber auf dem FM-1** (Display, Tastenmatrix, MASTER-Poti, Start-Code): werden beim Bauen aus einem fm1-nes-Klon eingebunden (Apache-2.0, Copyright der fm1-nes-Autoren) und nicht in dieses Repository kopiert. Wer ein gebautes Firmware-Image weitergibt, muss den Apache-2.0-Lizenztext und die Hinweise von fm1-nes beilegen.
- **Start-Bruecke** (`target/gd_boot_compat.c`): eigene Umsetzung nach dem Vorbild von fm1-nes `boot_compat.c` (Apache-2.0); die Ersatzwerte fuer den Emulator-Start sind die SDK-Standardwerte des Flash-Kopfs und die vom fm1-emulator dokumentierte Uebergabe-Belegung.
- **JieLi AC79-SDK und Toolchain:** werden beim Bauen eingebunden (Repository-Lizenz Apache-2.0, enthält vorkompilierte Bibliotheken von JieLi). Nicht in diesem Repository.
- **fm1-emulator** (GPL-2.0): nur als Werkzeug zum Testen benutzt, kein Code übernommen.
