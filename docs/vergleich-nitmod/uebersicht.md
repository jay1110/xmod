# Xmod 2.0.5 und N!tmod 2.3.5 im Vergleich

**Beim ursprünglichen Vergleich fehlten Xmod die Kartenwahl am Rundenende, Team Deathmatch und Free-for-all Deathmatch.** Xmod 2.0.5 enthält inzwischen alle drei Spielabläufe mit eigenen Serverregeln, Clientanzeigen und Rundenergebnissen. Der Umsetzungsplan nennt die geprüften Karten und Windows-Binaries. [Abnahme der Spielmodi](umsetzungsplan.md#3-spielmodi-mapper-und-bots)

**Umsetzung nach dem Vergleich, 4. Dezember 2026.** In Xmod 2.0.5 migriert `!levdelete` bestehende Konten. Zehn Menüoptionen steuern nun die zugehörigen Anzeige- und Soundfunktionen. JXAC verwendet die konfigurierten Prüfzeiten und Warngrenzen. Neben Frags und Killserien speichert SQLite die beste Revive-Serie pro Karte. Die Fachmatrizen und CSV-Inventare dokumentieren den ursprünglichen Vergleichsstand. [Umsetzung und Abnahme](umsetzungsplan.md)

Verglichen wurden der lokale Xmod-Hauptstand einschließlich offener Änderungen, der separate TCE2-UI-Zweig, die Original-PK3 und die Linux-i386-Originalmodule von N!tmod sowie dessen lokale C-Rekonstruktion. Zwei Originalfunktionen wurden unabhängig bestätigt: Das Original schreibt einen dritten Kartenrekord für Revive-Serien in SQLite und implementiert eine Intermission-Wahl samt gespeicherter Kartenhistorie. Die zugehörigen Funktionen wurden für diesen Bericht in Ghidra neu dekompiliert. [Prüfstand, Versionen, Adressen und Hashes](inventar.md)

## Fachkapitel

| Gesuchte Information | Nachweis |
|---|---|
| Was zuerst in Xmod ändern, welche Arbeiten hängen zusammen, wie abnehmen? | [Priorisierter Umsetzungsplan](umsetzungsplan.md) |
| Spieltypen, Siegbedingungen, Votes, Waffen, Klassen, XP, Spawns, Mapper und Bots | [Spielmechanik und Spielbefehle](spielmechanik.md) |
| ETTV, Antiwarp, Inaktivität, Gegenstände, Beschwerden und seltene Grenzfälle | [Weitere Spiel- und Engine-Regeln](randfaelle.md) |
| HUD, Limbo, Connectscreen, Scoreboard, Chat und Debrief in beiden Xmod-Zweigen | [Client, Menüs und Spielerstatistik](client-ui.md) |
| Alle 78 Adminaufrufe, Lua-API, Entity-Felder und Spawnvariablen | [Befehle und Lua-Felder einzeln](befehle.md) |
| Rechte, Konten, Datenmigration, Statistiken und Lua-Verhalten | [Administration und Serverdaten](admin-server.md) |
| Defaultwerte, Maßeinheiten, Bau-XP, Nachrichtenlimit, Zensur, MOTD | [Übernahme einer Betreiberkonfiguration](konfiguration.md) |
| Weitere Betreiberoptionen, Meldungen und Serverdaten | [Zusätzliche Serverfunktionen](serverextras.md) |
| NxAC/JXAC, Forcecvar, Regeln, Reports, Logs, Fähigkeiten und Plattformen | [Serverbetrieb und Anticheat](betrieb.md) |
| Was die abweichenden Waffen-, Animations- und Grafikdateien im Spiel bewirken | [Wirkung der Paketunterschiede](paketwirkung.md) |
| Jede Original-Cvar, jedes benannte Originalsymbol, jeder Original-Paketpfad und die vier Skript-/Clientregister | [Einzelinventare mit Methodik und Ghidra-Befunden](inventar.md) |

## Befunde von A bis Z

**Fehlt** bezeichnet einen benannten, im untersuchten Xmod-Stand nicht gefundenen Bedien- oder Funktionsweg. **Teilweise** benennt den bereits funktionierenden Teil. **Vorhanden** gilt für den jeweils beschriebenen Umfang. **Entscheidung** kennzeichnet Unterschiede, die eine fachliche Wahl verdienen. Die Quellorte und feineren Ausnahmen stehen in der jeweiligen Fachmatrix. Bei einer schrittweisen Übernahme sind auch die abweichenden Standardfristen für Mute und das XP-Vorzeichen für Abschusshilfen nach einem Selbstkill relevant.

| Bereich | Ergebnis in Xmod | Was fehlt oder anders läuft |
|---|---|---|
| Adminlevel und ACL | **Teilweise** | Level, individuelle Rechte, Offline-Nutzer und erzwingbare Befehlsrechte sind vorhanden. `!levdelete` erreicht die DB-Migration nicht. Sammelrechte, verdeckte Level und einzelne Verhaltensrechte unterscheiden sich. Der Löschfehler erklärt für sich keinen Rechteverlust durch einen gewöhnlichen Mapwechsel. |
| Ankündigungen und Awards | **Teilweise** | Zwölf Auszeichnungen mit Spielernamen, Teamflaggen und Werten sind vorhanden. In Xmod fehlt das Popup für die aus Gesamtzählern ermittelten Spieler-Awards. Belegt sind elf nutzbare Originaleinträge und eine Awardmaske. Einzelne Sounds liegen bereits bytegleich unter Xmod-Pfaden. |
| Bots und Map-Scripting | **Teilweise** | Omni-bot ist integriert. In den festen Mapper-Tabellen fehlen zwölf Spawnklassennamen und die zwei Aktionen `spawnbot`, `removebot`. Alle 18 Skriptereignisnamen sind gemeinsam. Zu den zehn AI-Markern ist zusätzlich die tatsächliche Bot-Anbindung zu prüfen. |
| Chat, Moderation und PM | **Teilweise** | Team-/Adminchat, PM, Mute und gezieltes `!nospam` sind vorhanden. Für Offline-Post fehlen Speicher und Spielereinstiege. Die generelle Floodregel von N!tmod, Namenszensur und ihre Ausnahmen weichen ab. |
| Clientmenü und Effekte | **Teilweise** | Zehn sichtbare Clientoptionen haben in Xmod keinen passenden Quellverbraucher. Das Speedometer bietet mehr Menüwerte als sein Zeichner interpretiert. Ein weiterer Menüname für Zuschauernamen ist gesondert vom serverseitigen Recht zu betrachten. |
| Datenbank und Benutzer | **Teilweise** | Beide Mods speichern dauerhaft in SQLite. N!tmod-Kennung, Xmod-GUID, Kurz-ID, Tabellen, Ban-/Mute-Ablauf und individuelle Rechte unterscheiden sich. Ein unveränderter Import würde Konten oder Berechtigungen falsch zuordnen können. |
| Deathmatch | **Fehlt** | Free-for-all benötigt Spielerwertung, Fraglimit, DM-Spawns, geänderte Kartenobjekte und eine nach Kills sortierte Ergebnisliste. Im Originalpaket liegen für diesen Modus 20 Kartenskripte. |
| Engineer, Field Ops und Nachschub | **Teilweise** | Gemeinsame Bau-XP existieren in Xmod über eine Maske, die Auszahlung erfolgt beim Abschluss. Unterschiede betreffen außerdem getrennte Team-Cooldowns für Artillerie/Luftangriff sowie einstellbare Pack-Lebensdauern. Schrankregeneration und Klassen-HP sind schon anders benannt vorhanden. |
| ETTV, Engine und Browser | **Teilweise / offen** | Shoutcaster und Serverbrowser sind vorhanden. Eigene ETTV-Flags, zusätzliche Filter und der siebte MOTD-Platz sind separat zu betrachten. Der Mod-Quellstand allein beweist die Fähigkeiten eines bestimmten Engine-Forks oder TV-Relays nicht. |
| Forcecvar und Integrität | **Teilweise / Entscheidung** | Normale Cvar-Korrektur, Hinweise, lokale Regeln, Screenshots und Sanktionen sind vorhanden. Original-N!tmod kennt mehr Regeloperatoren. Vier veröffentlichte JXAC-Scanparameter haben keinen laufenden Leser. Die gewünschte lokale Architektur bleibt maßgeblich. |
| Gameplay, Treffer und Bewegung | **Teilweise** | Xmod hat eigene Treffer-, Minen-, Schub-, Antiwarp- und Physikpfade. Unterschiede betreffen etwa Schadensparameter je Waffe, präzisen Minenkontakt, Haltungszeiten und die Zählgrundlage von Team-Damage-Mindesttreffern. |
| HUD, Limbo und Intermission | **Teilweise** | Die freie Gestaltung des UI-Zweigs deckt Layout und Bedienung ab. Der wählbare Gegner-Spawntimer, die spezielle kleine Klassenwahl, getrennte Killfeed-Optionen und Trefferzonen für den im Debrief ausgewählten Spieler haben zusätzliche funktionale Voraussetzungen. |
| Inaktivität | **Abweichend** | Dasselbe Bit 4 in `g_inactivityOptions` wirkt bei aktiven Admins in beiden Mods entgegengesetzt. Das ist bei einer Migration bestehender Serverkonfigurationen unmittelbar relevant. |
| Kartenrekorde | **Teilweise** | Frags und Killserie werden bereits dauerhaft gespeichert und angezeigt. Die Revive-Serie zählt Xmod für die Runde. Für sie fehlen Speicherung und Anzeige als Kartenrekord. Zusätzlich fehlt der Adminbefehl zum Löschen von Kartenrekorden. |
| Klassen und Fähigkeiten | **Teilweise** | Fünf Klassen und zahlreiche Waffen-/Klassenlimits sind vorhanden. Eigenes Soldier-Limit, individuelle Maximalstufen je Skill und einige War-Varianten fehlen. Eine gesperrte Klasse muss sowohl im Limbo als auch bei der tatsächlichen Ausgabe berücksichtigt werden. |
| Lua-Kompatibilität | **Teilweise** | 52 der 56 N!tmod-API-Namen sind in der Xmod-Registrierung enthalten. Zwei davon sind Platzhalter für Spawnvariablen. Von 184 Feldnamen haben 20 einen Lese- und Schreibzweig und zehn nur einen Lesezweig in den geprüften Xmod-Entity-Funktionen. Andere Xmod-APIs können einzelne Daten separat zugänglich machen. |
| Map Voting | **Fehlt** | Eigener Typ, Angebot, Kartenwählbarkeit und -alter, gewichtete Stimmen, Tally, Ergebnisübernahme und dauerhafte Historie. Xmods normales `callvote` sowie die Voting-Tabs des UI-Zweigs sind schon vorhanden. |
| Namen, Nachrichten und Offline-Konten | **Teilweise** | Xmod kennt lokale, authentifizierte Identitäten und Online-Nachrichten. Das N!tmod-Postfach und die zusätzliche optionale Admin-Sitzungsanmeldung haben eigene Bedienverträge. Im Original wird das Postfach über `/mails` abgefragt, der Port verwendet dafür `/checkmails`. |
| Öffentliche Votes und Referee | **Teilweise** | Von 28 Vote-Typen des Originals stehen 20 unter gleichem Namen in Xmod. Acht Namen fehlen. Einige haben Teilentsprechungen wie `generic` für eine Umfrage. Alle 15 festen Referee-Unterbefehle kommen in beiden vor. |
| Paket, Modelle und Sounds | **Abweichend** | Andere Dateipfade oder Bytes können gleiche Spielinhalte liefern. Ausgelieferte Originalmenüs, 20 DM-Skripte, acht Waffenskripte, Basispaket-Überschreibungen und acht Plattformmodule sind einzeln erfasst. |
| Profile und Statistiken | **Teilweise** | Xmod hat Rundenstatistiken und `!stats [Spieler]`. N!tmods gleichnamiger Befehl vergleicht SMG-Statistiken mehrerer Spieler. Ein Spielerprofil mit Gesamtzählern und zugehörigen Awards fehlt als durchgehender Daten- und Anzeigepfad. |
| Rechte, Suche und Sanktionen | **Teilweise** | Von 78 Adminbefehlen haben 60 einen gleichnamigen Xmod-Handler. Unter den restlichen 18 sind alternative Xmod-Bedienwege und tatsächliche Lücken. Ban-/Nutzersuche, Warnung, zusätzliche Abstimmungsrechte und Datenmigration sind einzeln aufgeschlüsselt. |
| Spawns, Schutz und Sondermodi | **Teilweise** | Spawn-Unverwundbarkeit, mehrere Wars und gewöhnliche Gewehrgranaten existieren. Der spezielle Rifle-Grenade-War-Loadoutpfad, der Mapper-Trigger für Schutzentzug und DM-Spawns fehlen als solche. |
| Team Deathmatch | **Fehlt** | Teamziel, Punkteregeln, optionale Objective-Boni, Modusinfo und Rundenentscheidung müssen auf Server und Client zusammenkommen. XP der Spieler und Team-Fragwertung haben getrennte Bedeutungen. |
| Votes, UI-Stile und Plattformen | **Vorhandene Xmod-Eigenheiten** | Klassische und moderne UI, neue Voting-Tabs und Layoutvarianten gehören zum getrennten UI-Zweig. SQLite-Konten, JXAC, native Antirush- und VPN-Verwaltung sind eigenständige Xmod-Systeme. Eine N!tmod-Erweiterung muss diese Pfade mitprüfen. |
| Waffen und Projektile | **Teilweise** | Beide Mods besitzen unter anderem Bomben, Giftwaffen und Stolperminen. Xmod hat eigene Waffen-IDs, zwei Teambomben und zusätzliche Waffen. Differenzen in Waffenskripten, Spielregeln und kosmetischen Assets sind getrennt dokumentiert. |
| XP, Zeit und Zustandswechsel | **Teilweise** | XP-Speicherung und Ablauf beim Reconnect sind vorhanden. Periodischer Verfall mit Untergrenze und Ausnahmen, optionale Gesamtgrenze und zyklischer Mapvote-Reset sind eigene fehlende Regeln. |

## Nachweisgrenze

Die Zahlen decken die beigefügten Inventare vollständig ab. 6.526 Symbolnamen stehen nicht für 6.526 unabhängig geprüfte Spielregeln. 17 ausgewählte Originalfunktionen wurden in dieser Untersuchung neu dekompiliert. Hinzu kommen Quellenvergleich, vorhandene Originalanalysen und neu ausgeführte, begrenzte Modultests. Ein vollständiger Zweiserver-Livevergleich aller Regeln, Plattformen und Konfigurationen steht aus. Die konkreten Abnahmeschritte im [Plan](umsetzungsplan.md) machen diese offenen Punkte einzeln überprüfbar.
