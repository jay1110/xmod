# Prüfumfang, Originalmodule und Einzelinventare

Stand 4. Dezember 2026. Der Hauptvergleich verwendet den lokalen Xmod-2.0.5-Arbeitsbaum auf `master` bei `e52c1db6d5d4ef3c0494673b71c1340b6efec9d6`, einschließlich der vorhandenen uncommitteten Änderungen. Der separate UI-Worktree steht auf `feature/tce2-ui` bei `85e448fcc4f99cdf30a2deb12bbc94220fbd44ab`. Die N!tmod-Rekonstruktion steht auf `54cffb137c156b14ef329b0e9e8558ba2f000c22`. Die verwendete Originalausgabe ist N!tmod 2.3.5. Ein lokales Windows-Testpaket dient als zusätzlicher Nachweis für ausgelieferte Dateipfade.

## Einträge zum Filtern

| Inventar | Inhalt | Aussage beim Vergleich |
|---|---|---|
| [Cvars](cvars.csv) | 749 Originaleinträge mit Modul, Adresse, Default und Flags, Xmod-Fundstelle und gegebenenfalls anders benanntem Kandidaten | Ein Eintrag pro Registrierung. Die 266 Namen aus der archivierten Betreiberreferenz sind markiert. Zu diesen stehen die Dateinamen der Untersuchungen im N!tmod-Referenzbaum in der letzten Spalte. |
| [Paketpfade](paketpfade.csv) | 161 Originaldateien mit SHA-256, N!tmod-Port, Xmod-Quellpaket, Xmod-Testpaket, ET-Basis und alternativen bytegleichen Xmod-Pfaden | Ein Hashvergleich beantwortet, ob dieselbe Datei vorhanden ist. Die Fachkapitel untersuchen ihre Funktion. |
| [Originalsymbole](symbolindex.csv) | 6.526 benannte Originalsymbole mit Modul, Originaladresse, Zuordnungsstand im Referenzprojekt und erstem gleichnamigem Xmod-Codeverweis | Einstieg in den Code, einschließlich Bibliotheks- und Hilfsfunktionen. Gleiche Namen können Aufrufe verschiedener Implementierungen sein. |
| [Skript- und Clientregister](skript-und-clientregister.csv) | 353 benannte Einträge der vier Quellregister für Karten und Clientbefehle, jeweils mit Handler und Quellort | Das Inventar enthält alle 153 Spawnklassen, 96 Skriptaktionen, 18 Skriptereignisse und 86 lokalen Clientnamen des N!tmod-Ports. Ein gleichnamiger Handler kann sich im Verhalten unterscheiden. |
| [Administration und Lua](befehle.md) | Jeder der 78 Adminaufrufe und Vergleich der Lua-APIs, Entity-Felder und Spawnvariablen | Das Adminregister im Referenzprojekt hat daneben 16 Rechteeinträge. Die Summe 94 enthält also auch Rechte. |

### Cvars und Defaults

339 Zeilen gehören zu `qagame`, 200 zu `cgame`, 210 zu `ui`. Modulübergreifend ergeben sich 620 unterschiedliche nichtleere Namen ohne Beachtung der Großschreibung. Zwei anonyme Client-Tabelleneinträge haben jeweils den Default 30000 und keinen setzbaren Namen.

| Namensbefund am Xmod-Hauptstand | Registrierungszeilen |
|---|---:|
| Im selben Modul registriert | 528 |
| Nur in einem anderen Modul gleichnamig registriert | 10 |
| Anders benannter, fachlich zu prüfender Kandidat | 31 |
| Lediglich als Quelltextwort gefunden | 14 |
| Ohne gleichnamigen Quellfund oder zugeordneten Kandidaten | 164 |
| Anonyme VM-Tabelleneinträge | 2 |

Bei den 528 gleichnamigen Registrierungen stimmen 497 aufgelöste Defaulttexte überein, 27 unterscheiden sich und vier sind Build-Metadaten. Die CSV vergleicht Zeichenfolgen aus den Registrierungen. Zahlenformat, Parsing, Bitbelegung und endgültiger Wert nach Laden der Servercfg sind eigene Fragen. So ist `omnibot_enable` in Xmod mit 1 registriert, die mitgelieferte Startkonfiguration setzt 0. Noch deutlicher ist `g_censor`: N!tmod akzeptiert darüber eine Wortliste, Xmod aktiviert damit den Filter und liest `censor.db`. Ein blind kopierter Wert wäre hier fachlich falsch.

Ein Worttreffer kann eine funktionierende Einstellung sein, etwa `lua_modules` im aktiven Xmod-Lader. Er kann auch nur Teil eines Assetpfads oder eines Bibliothekstexts sein. Bei Engine-Einstellungen wie `sv_privateClients` reicht der Quellbestand des Mods allein für die Aussage „fehlt“ nicht aus. Groß-/Kleinschreibung wird bei den Cvar-Namen vereinheitlicht. Ein anders benannter Kandidat ist keine automatisch nutzbare Aliasdefinition.

### Dateien und Spieldaten

| Gleicher virtueller Pfad gegenüber dem Original | Bytegleich | Anderer Inhalt | Pfad fehlt |
|---|---:|---:|---:|
| N!tmod-Rekonstruktion, Verzeichnis `pak/` | 153 | 0 | 8 |
| Xmod-Hauptstand, Verzeichnis `pak/` | 26 | 18 | 117 |
| Lokale Windows-Test-PK3 von Xmod 2.0.5 | 26 | 20 | 115 |

- Die acht Originaldateien außerhalb des N!tmod-Quellpakets sind die Client- und UI-Binaries für vier Plattformvarianten. Die beiden Windows-x86-DLLs im Xmod-Testpaket erklären den Unterschied zwischen seinen Pfadzahlen und denen von Xmods `pak/`.
- Von den 117 fehlenden Xmod-Quellpfaden stehen neun unter demselben Namen in einem der drei ET-Basispakete. Alle neun Basisdateien haben anderen Inhalt als die N!tmod-Version. Die Tabelle berücksichtigt die Reihenfolge `pak0.pk3`, `pak1.pk3`, `pak2.pk3`. Weitere Serverpakete und die Suchreihenfolge auf dem Rechner eines Spielers können das geladene Ergebnis verändern.
- Elf Originaleinträge haben einen bytegleichen Inhalt auch an einem anderen Xmod-Quellpfad. Dazu gehören die Multikill-Sounds, ein Trefferton und ein Spielermodell. Für die Funktionsprüfung zählt die Verwendung durch Skript oder Code.
- Im Original liegen 20 kartenspezifische `*_dm.script` sowie eine eigene `maps/railgun.script`. Bei DM gehören die Kartenregeln, Spawnauswahl und entfallenden Objectives zusammen. Die separate Railgun-Datei ist kein 21. DM-Skript.
- Die acht `.weap`-Dateien betreffen Fernglas, Bombe, Messer, Giftmine, Giftspritze, Giftgas, Spritze und Stolpermine. Sechs haben in Xmods `pak/` unter gleichem Pfad abweichende Bytes. Die getrennten Xmod-Teambomben, ihre IDs und Waffenmodelle sind im Spielmechanik-Kapitel berücksichtigt.
- Weitere Unterschiede betreffen 18 Originalmenüs, eigene Shader, das Flaggenatlasbild und `gameinfo.txt`. Die Originaldatei kündigt die Spieltypen 6, 7 und 8 an. Zum Einführen der Modi gehören Serverregeln, Browser-Metadaten, Scoreboard und Kartenabstimmung.

### Quellsymbole und Laufzeitverhalten

3.980 Originalsymbole gehören zu `qagame`, 1.779 zu `cgame`, 767 zu `ui`. Für 5.471 findet die Suche einen gleichnamigen funktionsartigen Codeverweis. Für 1.055 fehlt diese direkte Zuordnung. Gesucht werden Aufrufe oder Deklarationen mit öffnender Klammer in C-, C++- und Include-Implementierungsdateien unter `src/`, einschließlich eingebetteter Lua-/SQLite-Quellen, ohne JsonCpp. Bei bestimmten Compiler-Suffixen wird der Basisname mitgeprüft. Klassenmethoden, anders benannte Implementierungen, Makros und in den Code eingefaltete Funktionen erfordern eine fachliche Zuordnung.

Das Referenzprojekt selbst unterscheidet zugeordneten Quelltext, begrenzte Verhaltensbelege und offene Zuordnungen. Eine Vollständigkeitsquote für alle Originalfunktionen lässt sich aus keiner dieser Zahlen ableiten. Die Fachkapitel benennen für bestätigte Lücken den fehlenden Spielablauf oder Bedienweg.

## Frische Dekompilierung

Ghidra 12.1.4 hat die drei lokalen i386-ELFs mit Autoanalyse geladen. Anschließend wurden 17 ausgewählte Funktionen erneut dekompiliert. Die Adressen unten sind Ghidra-Adressen dieser Sitzung. Der mitgelieferte ELF-Symbolindex verwendet hier um `0x10000` kleinere Adressen. Beide Spalten lassen sich über den Funktionsnamen verbinden.

| Originaldatei | SHA-256 |
|---|---|
| `qagame.mp.i386.so` | `84a7e7958952f804d65fbe6db6b4758ea0cf6b596b26a514a68de0ba3bd9ef49` |
| `cgame.mp.i386.so` | `45db79d57b58d3a530c6fc7abbc39613accdb8d1804a2e3cb15324cee5fece7f` |
| `ui.mp.i386.so` | `886fb9526ed7366261b94949f1a170c17d9d21140780f8bd557bd5540b2b006b` |
| Original-PK3 | `c93aafffa68e1fc1c5050868ac6c5f9123d015c5a9c7cd10ee90b2bb5df323fc` |
| Xmod-Windows-Test-PK3 | `c4d9d77e278da3bb4074db1f957d91dabf36a209f6d2b6faccc1067cd276578d` |

| Originalfunktion und Adresse | Direkt beobachteter Befund |
|---|---|
| `G_IntermissionMapVote` bei `0xfdd70` | Der Server prüft den Zeitpunkt der Wahl, verarbeitet Wahlargumente und weist doppelte Karten zurück. |
| `G_mapvoteinfo_write` bei `0x891d0` und `G_mapvoteinfo_read` bei `0x89400` | Das Spiel schreibt und liest `mapvoteinfo.cfg` mit Kartenname, Spielhäufigkeit, zuletzt gespielt, Gesamtstimmen und Wählbarkeit. |
| `CG_MapVote_MultiVoteButton_KeyDown` bei `0x46950`, `CG_MapVote_SetSelectedMap` bei `0x495e0`, `CG_parseMapVoteTally` bei `0x44310` | Auswahl, Abgabe der Karten-ID mit Wahlplatz sowie Empfang der Stimmzahlen sind getrennte Clientpfade. |
| `G_XPDecay` bei `0xdf330` | Die Berechnung verwendet Rate, Untergrenze und Zustandsfilter. Ein gespeicherter XP-Wert allein bildet die Regel nicht ab. |
| `nitrox_SQLite_UpdateMapReviveSpreeRecords` bei `0x1fb620` | Der Server schreibt Rekordhalter, Anzahl und Datum der Revive-Serie pro Karte in SQLite. |
| `nitrox_SQLite_InitMailsTable` bei `0x1fa3b0` | SQLite-Tabelle mit eigener Nachrichten-ID, Absender, Empfänger und Nachrichtentext. |
| `_et_G_GetSpawnVar` bei `0x1168b0` und `_et_G_SetSpawnVar` bei `0x117310` | Beide Original-Lua-Einstiege enthalten Feldverarbeitung. Der Xmod-Gegencheck ergab zwei Platzhalter. |
| `G_UpdateKillingSpreeForMapEnd` bei `0x762b0`, `CG_DrawTime` bei `0x53d40`, `nitmod_SpreePrint` bei `0x106c70` und `CG_DrawSpawnPointInfo` bei `0x3f100` | Zusätzliche Stichproben zu Rundenabschluss und Clientanzeige. Ein Treffer ist kein Nachweis für identische Counter, Anzeigezeiten oder Sichtbarkeitsregeln in Xmod. |
| `UI_DrawGametypeDescription` bei `0x2e900` und `UI_FeederCount` bei `0x28e60` | Das Original-UI besitzt Spieltypbeschreibung und Listenversorgung. Xmod besitzt ebenfalls allgemeine UI-Listen und Beschreibungen. Welcher Inhalt sichtbar ist, bestimmen zusätzlich Spieltyp, Daten und Menü. |

Alle 749 Registrierungen wurden zusätzlich direkt in den drei ELF-Dateien an den angegebenen Tabellenadressen nachgelesen. Name, Default und numerische Flags stimmen in jeder Zeile mit dem Referenzexport überein. Alle 6.526 Namens-/Adresspaare finden sich als definierte Funktionssymbole in den Symboltabellen der jeweiligen Originaldatei. Diese Prüfung ist im Inventarwerkzeug enthalten.

Die beiden aus der Original-PK3 entnommenen Linux-i386-Clientmodule haben dieselben SHA-256-Werte wie die separat analysierten Dateien. Der Gameserver liegt als separates Original-ELF vor. Weitere Nachweise in den Fachkapiteln stammen aus den vorhandenen Binäranalysen des Referenzprojekts oder aus dem ausdrücklich bezeichneten rekonstruierten C-Code. Historische Testergebnisse im Referenzprojekt sind nach ihrer jeweiligen Testgrenze zu lesen.

## Neu ausgeführte Funktionsproben

| Prüfprogramm | Ergebnis und Reichweite |
|---|---|
| Xmod `round_awards_test` | Im lokalen Windows-x64-Release-Build neu gebaut und erfolgreich ausgeführt. Prüft Auswahl und Serialisierung der Rundenauszeichnungen einschließlich Zuschauerbehandlung und Auswertung des Clientformats. |
| Xmod `map_records_test` | Im selben Build neu gebaut und erfolgreich ausgeführt. Prüft unter anderem die Migration einer alten SQLite-Testdatenbank, Fortbestand vorhandener Rekorde, Gleichstand, Rücknahme eines fehlgeschlagenen Schreibvorgangs und die beiden bestehenden Rekordarten. |
| N!tmod-Port `test_nitmod_mapvote_order.c` | Lokal aus dem Referenzquellstand kompiliert. Alle 1.152 Fälle des Vergleichs der Kartensortierschlüssel bestanden. Dieser Test prüft die Sortierung im Port. Die Aussagen zur Original-Stimmabgabe stammen aus der separaten ELF-Untersuchung. |

Die drei Prüfprogramme liefen ohne echte Spielclients. Für Bedienung, Rendering, Timing unter Last und gemischte Clientversionen gibt es damit keine neue Live-Abnahme.

## Inventare neu erzeugen

Vom Xmod-Projektverzeichnis aus, mit den beiden vorhandenen Checkouts und der lokalen ET-Testinstallation:

```powershell
python build-tools/compare_nitmod_inventories.py ../nitmod-master `
  ../nitmod-master/reference/crosshair-gasmine-recovery-20260907/nitmod_2.3.5.original.pk3 `
  release/windows-test-2.0.5/xmod-2.0.5.pk3 ETGAME/etmain docs/vergleich-nitmod
```

Der Inventarvergleich liest die Originaltabellen aus `nitmod-master/reference/current-status/`, die Mod-Quellen, die genannten Pakete und die drei Basis-PK3s. Die beiden N!tmod-Beispielkonfigurationen sind keine Registrierungsquelle. Das verhindert unter anderem, dass ein privater Serverwert mit einem Hersteller-Default verwechselt wird. Die spielbaren Abnahmeszenarien stehen im [Umsetzungsplan](umsetzungsplan.md).
