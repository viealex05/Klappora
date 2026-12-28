<p align="center"><img src="bilder/logo.png" width="112" alt=""></p>
<h1 align="center">Klappora</h1>
<p align="center">Ein modernes Menü für den Nintendo DS Lite mit SuperCard DSONEi.<br><a href="README.md">English</a> · <b>Deutsch</b></p>

![Startseite, Spiele, Cheats, Dateien und das helle Design](bilder/uebersicht-de.png)

<p align="center"><a href="video/klappora-de.mp4"><img src="video/vorschau-de.jpg" width="720" alt="Klappora-Video ansehen"></a><br><a href="video/klappora-de.mp4">▶ Video ansehen (32 Sekunden, mit Ton)</a></p>

Klappora ersetzt die alte Oberfläche der SuperCard DSONE**i** (und DSONE SDHC) durch ein schnelles, aufgeräumtes System für beide Bildschirme. Du bedienst es mit Tasten oder Stift. Das Original-System bleibt auf der Karte und ist jederzeit einen Knopfdruck entfernt.

## Was es kann

- **Weiterspielen:** Startseite mit Uhr, zuletzt gespieltem Spiel, Favoriten und Verlauf
- **Bibliothek:** findet alle Spiele auf der Karte, mit Symbolen, Suche, Filtern und Covern
- **WLAN-Übertragung:** Dateien mit Handy oder Computer im Browser auf die Karte schieben, ohne App
- **Cheats:** 761.663 Cheats für 4.305 Spielfassungen, durchsuchbar
- **Sichere Spielstände:** vier Speicherplätze je Spiel, automatische Sicherung vor jedem Start
- **Dateien:** Kopieren, Verschieben, Umbenennen, Mehrfachauswahl und Papierkorb
- **Dein Stil:** hell, dunkel oder nach Uhrzeit, acht Farben, eigenes Hintergrundbild
- **Fünf Sprachen:** Deutsch, Englisch, Französisch, Spanisch, Italienisch
- **Dazu:** Anleitungen beim Spiel, PIN-Sperre, Stromsparen, Start anderer Programme

> **Stand:** Version 1.2.0, damals noch unter dem Namen LumenOS, läuft auf einem echten DS Lite mit DSONEi. 1.3.0 bringt vor allem den neuen Namen und ist bisher nur im Emulator geprüft. Andere Karten als DSONEi und DSONE SDHC werden nicht unterstützt.

## Installation

Du brauchst einen DS Lite, eine SuperCard DSONEi oder DSONE SDHC und eine Speicherkarte mit FAT32. Klappora schreibt nichts in den Speicher der SuperCard selbst.

1. Die Speicherkarte am Computer komplett sichern.
2. Die vorhandene `SCFW.SC` an einen sicheren Ort legen und eine Kopie davon nach `/_klappora/eos/SCFW.SC`. Den Ordner `_dsone` unverändert lassen.
3. Das Paket von der Seite **Releases** ins Hauptverzeichnis der Karte entpacken. Die neue `SCFW.SC` ersetzt die alte.
4. Für DS-Spiele mit Cheats: [nds-bootstrap](https://github.com/DS-Homebrew/nds-bootstrap/releases) laden und `nds-bootstrap-release.nds` nach `/_nds/` kopieren. Ohne nds-bootstrap starten DS-Spiele über das Original-System.
5. Für GBA-Dateien: `GBARunner2_arm7dldi_ds.nds` nach `/_nds/` kopieren.

Klappora enthält weder diese Programme noch Spiele oder das Original-System.

**Beim Einschalten:** B halten startet das Original, START halten springt ins zuletzt gestartete Spiel.

**Zurück zum Original:** die alte `SCFW.SC` wieder ins Hauptverzeichnis kopieren.

**Aktualisieren:** `_klappora/usrcheat.dat` und `_klappora/programme.ini` sichern, wenn du sie geändert hast. In `usrcheat.dat` steht auch, welche Cheats eingeschaltet sind. Dann das neue Paket über das alte entpacken.

**Von LumenOS umsteigen:** Das Paket genauso entpacken. Beim ersten Start übernimmt Klappora alles aus `/_lumen`: Einstellungen, PIN, Favoriten, Sicherungen, Cover, Papierkorb und deine Cheats.

## Cheats

**Spiele → X → Cheats** zeigt die Einträge des Spiels. X sucht darin, A schaltet um, Y schaltet alle aus. Die Namen sind meist englisch, die Datenbank belegt 60 MB.

- Cheats wirken nur mit nds-bootstrap. Das Original-System hat eine eigene Cheat-Funktion und liest die Datenbank aus `/_dsone/usrcheat.dat`.
- nds-bootstrap nimmt auf dem DS Lite höchstens 7 KB Cheats je Spiel. Die Prozentzahl oben rechts zeigt, wie viel davon belegt ist.
- Die Datenbank erkennt ein Spiel an Spielcode und Prüfsumme. Übersetzte oder veränderte Fassungen werden deshalb oft nicht gefunden.
- Ein Cheat kann ein Spiel zum Absturz bringen oder den Spielstand beschädigen. Vorher über **Spielstand sichern** eine Kopie anlegen.
- Neuere Ausgaben der [Datenbank](https://gbatemp.net/threads/deadskullzjrs-nds-i-cheat-databases.488711/) einfach als `/_klappora/usrcheat.dat` auf die Karte kopieren.
- Codes zum Umgehen von Kopierschutz sind entfernt.

## Dateien per WLAN übertragen

![Übertragung auf dem DS und im Browser](bilder/wlan-de.png)

**Extras → WLAN-Übertragung**, Netz wählen, dann mit dem Handy den QR-Code auf dem oberen Bildschirm scannen oder am Computer die angezeigte Adresse öffnen und den Code eingeben. Im Browser kannst du Dateien in beide Richtungen übertragen, Ordner anlegen, umbenennen und löschen. Eine App ist nicht nötig. Bricht die Verbindung ab, geht es an derselben Stelle weiter, solange die Seite offen und die Übertragung auf dem DS nicht beendet ist.

**Der DS Lite kann kein WPA, WPA2 oder WPA3.** Das ist eine Grenze der Hardware. Er braucht ein Netz ohne Passwort oder mit WEP, auf 2,4 GHz:

- **Android:** Hotspot mit Sicherheit „Keine“ und 2,4-GHz-Band einschalten. Das Handy selbst öffnet dann die Seite.
- **Router:** ein offener Gastzugang, in dem Geräte miteinander sprechen dürfen. Oft ist das ab Werk gesperrt.
- **iPhone:** Der eigene Hotspot ist immer mit WPA gesichert und geht nicht. Handy und DS können aber zusammen in ein offenes Netz.

In einem offenen Netz ist die Übertragung unverschlüsselt. Der sechsstellige Code hält Fremde von der Karte fern, aber nicht vom Mitlesen. Schalte das offene Netz danach wieder aus. Der Server läuft nur, solange die Seite auf dem DS geöffnet ist. `BOOT.NDS`, `SCFW.SC` und `/_klappora` lassen sich über den Browser nicht ändern, Gelöschtes und Ersetztes landet im Papierkorb.

## Wo sind die Funktionen des Originals?

| Evolution OS | Klappora |
|---|---|
| Dateiliste, Kopieren, Ausschneiden, Einfügen, Löschen | Seite **Dateien**, zusätzlich Mehrfachauswahl, Umbenennen, neuer Ordner, Papierkorb |
| Speicherplätze 0–3 (Multi-Saver) | Spielmenü (X) → Speicherplatz |
| Speichergröße / Save-Typ | Spielmenü → Speichergröße, sonst automatisch erkannt |
| Cheats an/aus | Spielmenü → Cheats (`/_klappora/usrcheat.dat`), wirkt mit nds-bootstrap |
| Anleitungstext | Spielmenü → Anleitung lesen (`Spiel.txt` neben `Spiel.nds`), merkt sich die Stelle |
| Menü im Spiel, Hotkey | Menü von nds-bootstrap, Tasten einstellbar |
| Karteninfo | Extras → Speicherkarte |
| Sprache, Helligkeit, Skins | Optionen: 5 Sprachen, 4 Stufen, hell/dunkel, 8 Farben, eigenes Bild |
| GBA-Modul starten | Extras → GBA-Modul starten |
| TXT, BMP | eingebaut |
| DPG-Video, PLG | über ein Programm deiner Wahl in `/_klappora/programme.ini` |

**Nur über das Original-System** (ein Knopfdruck im Spielmenü oder unter Extras): Echtzeit-Speichern und -Laden, Zeitlupe, GBA-Link und -Rumble, Patch für Download-Spiel, SD-Geschwindigkeit und Clean/Patch-Modus. Diese Funktionen stecken im geschlossenen Spielkern des Originals und lassen sich nicht übernehmen. Das Original öffnet sich im Ordner des Spiels, dort musst du es noch einmal auswählen.

**Nicht enthalten:** chinesische, japanische und koreanische Oberfläche sowie das Umgehen von Kopierschutz.

## Selbst bauen

`./build.sh` nutzt ein installiertes [BlocksDS](https://blocksds.skylyrac.net) oder dessen Docker-Abbild und erzeugt `build/Klappora-<Version>.zip`.

| Ordner | Inhalt |
|---|---|
| `starter/` | kleine `SCFW.SC`, lädt das Menü oder das Original |
| `source/`, `arm7/` | das Menü (`BOOT.NDS`) |
| `web/` | die Webseite der WLAN-Übertragung |
| `loader/`, `common/` | Laden anderer NDS-Programme mit DLDI-Treiber |
| `tools/daten.py` | erzeugt Schriften, Symbole, Logo und Speichertabelle in `daten/` |
| `tools/cheatdb.py` | führt Cheat-Datenbanken zu `daten/usrcheat.dat.xz` zusammen, Quellen in `daten/usrcheat.txt` |
| `test/` | fensterloser melonDS-Tester (`emu/`), Testkarte (`inhalt.py`) und Prüfung der WLAN-Übertragung (`wlan.py`) |

Fehler und Wünsche gehören in die **Issues**. Hilfreich sind Kartenmodell, Version (Extras → Über Klappora) und was du zuletzt getan hast. Bitte keine Spiele, Spielstände anderer oder Links dorthin.

## Rechtliches

Klappora ist ein unabhängiges Hobbyprojekt. Es ist weder mit Nintendo noch mit dem Hersteller der SuperCard oder anderen genannten Firmen verbunden und wird von ihnen nicht unterstützt. Nintendo DS, Game Boy Advance, SuperCard und alle übrigen Marken gehören ihren Inhabern und stehen hier nur, um die Kompatibilität zu beschreiben.

Das Projekt enthält keine Spiele, keine Firmware und keine Codes zum Umgehen von Kopierschutz. Verwende nur Programme und Spiele, an denen du die nötigen Rechte hast. Benutzung auf eigene Gefahr, ohne jede Gewähr. Die Spiele auf den Bildern sind erfunden.

**Lizenz:** GPL-3.0-or-later, siehe [LICENSE](LICENSE). Verwendete Bausteine und die Cheat-Datenbank haben eigene Lizenzen: [LIZENZEN.md](LIZENZEN.md).
