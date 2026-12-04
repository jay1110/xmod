# Betrieb, Regeldateien, JXAC und NxAC

**Stand nach A3 in Xmod 2.0.5.** Der Server wendet Wartezeit, Regelabstand, Wiederholungsintervall und Warnzahl pro Verbindung an. Numerische Vorgaben und der ältere Signaturpfad werden eingelesen. Manuelle und automatische Screenshotanforderungen verwenden die konfigurierte Qualität. Die folgenden Vergleichstabellen dokumentieren den ursprünglichen Befund vor A3. Die gültigen Befehle und Betriebswerte stehen im [JXAC-Handbuch](../JXAC.md#other-configuration-files).

Der Vergleich beruht auf Xmod-Code und Paketvorlagen, Nitmods Originalregistrierungen und den unten genannten, funktionsbezogenen Original-ELF-Befunden sowie dem rekonstruierten Quellstand unter `../nitmod-master/src_2.60/` (im Folgenden **N**). Angaben zur Plattformmatrix stammen aus Workflowdefinitionen. Für die Plattform- und Anticheat-Aussagen in diesem Kapitel wurde kein neuer Live- oder Plattformtest ausgeführt.

## Betriebswirksame Cvars

| Nitmod | Xmod | Befund für Betreiber |
|---|---|---|
| `n_NxAC`, registrierter Standard 2 | `jxac_enable` 1, `jxac_autoBan` 0, `jxac_autoKick` 1 | Andere Bedeutung. NxAC unterscheidet beim geprüften Erkennungspfad Modus 1 für den automatischen Ban und Modus 2 für die Meldung. Die Browserinformation `sv_NxAC` signalisiert Aktivierung. Xmod trennt Aktivierung, Reaktion und Status. Eine mechanische Übernahme von „2“ würde die beabsichtigte Sanktionspolitik verfehlen. |
| `n_NxAC_CvarScan` 0 | `jxac_cvarScan` 0 | Beide aktivieren optional den Scanner. Bei Xmod wird eine lokale Liste verbotener Cvar-Namen mit Aktionen gelesen. Normale Rendererwerte haben einen separaten Korrekturpfad. |
| `n_NxAC_CvarScanWait` 10000 ms | `jxac_cvarScanWait` 10000 ms | Nitmod terminiert den ersten Lauf pro Spieler nach dem Eintritt. Xmod registriert den Wert und nennt ihn im Paket. Der geprüfte Scheduler benutzt den Wert nicht. |
| `n_NxAC_CvarScanDelay` 750 ms | `jxac_cvarScanDelay` 750 ms | Nitmod terminiert die nächste einzelne Regel nach der Antwort. Xmods Handler verschickt die Regelliste für den betreffenden Spieler in einer Schleife. Der konfigurierte Abstand wird nicht angewendet. |
| `n_NxAC_CvarScanInterval` 300000 ms | `jxac_cvarScanInterval` 300000 ms | Originalregistrierung und Rekonstruktion geben 300000 an. Nitmods separates Textdokument `nitmod-config-complete.cfg:2397` nennt abweichend 30000. In Xmod bestimmt eine feste Konstante von 120000 ms den periodischen Lauf. |
| `n_NxAC_CvarScanMaxWarnings` 1 | `jxac_cvarScanMaxWarnings` 1 | Nitmod verwaltet die Warnzahl pro Verbindung und wertet sie vor der nachfolgenden Maßnahme aus. Xmod behandelt die konfigurierte Aktion der passenden Signatur direkt. Vorwarnungen lassen sich auf diesem Pfad mit der angebotenen Cvar aktuell nicht einstellen. |
| Separater Original-Sollwertpfad und `sv_cvar` | `jxac_checkCvars` 1, `jxac_forceCvarFile` | Xmod unterscheidet eingebaute Standardregeln und explizite Serverregeln. Schaltet der Betreiber die Standardprüfung ab, werden bereits verteilte Regeln erneuert. Explizite Regeln bleiben bei aktivem JXAC wirksam. |
| Optionaler Abgleich regulärer Clientbinaries | `jxac_md5File`, `jxac_moduleScan`, `jxac_antiTamper` | Nitmods `n_NxAC_CheckClientBinary` ist standardmäßig 0 und prüft gemeldete Clientbinaries gegen eine Zulassungsliste. Xmods konfigurierbare MD5-Liste enthält bekannte unerwünschte Module. Aufgabe und Auswirkung eines unbekannten Hashs sind verschieden. |

**Nachweise für Zeitsteuerung und Werte.** Xmods Registrierungen stehen in [static.cpp](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/static.cpp), Zeilen 107–135, und die wirksame Serverlogik in jxac_server.cpp (`src/game/jxac/jxac_server.cpp`, lokaler Stand), insbesondere `Server::frame`, `requestCheatCvarScan` und `handleCheatCvarResponse`. In `N/game/g_nitmod_cvarscan.c:113,173,228–229` werden die vier Werte gelesen. Die Originalabläufe für reguläre Scans und Warnungen sind getrennt in `reference/nxac-cvarscan-lifecycle-next-20260919/review.md` und `reference/nxac-warning-progression-audit-20260920/review.md` belegt. Die Original-Registrierung des Intervalls ist im [Cvar-Inventar](cvars.csv) aufgeführt. Für Modus und Zulassungsliste siehe `reference/nxac-flags-recovery-20260907T222739870192Z/README.md` und `reference/active-nxac-checksums.md`.

## Welche Regeldatei macht was?

| Xmod-Einstellung | Aktueller Pfad | Wirkung |
|---|---|---|
| `jxac_forceCvarFile` | `jxac/jxac_forcecvar.cfg` | Der Server liest `forcecvar NAME WERT`, `sv_cvar NAME EQ WERT` und `sv_cvar NAME IN MIN MAX`. Der aktualisierte Client prüft den Wert weiter und meldet die erste erforderliche Korrektur mit altem und neuem Wert. Ein geänderter Rendererwert kann erst mit dem nächsten `vid_restart` sichtbar werden. Normale Werte außerhalb des Bereichs lösen in diesem Korrekturpfad keinen Kick aus. |
| `jxac_cheatCvarFile` | `jxac/jxac_cvarscan.cfg` | Getrennte Liste mit Namen und Maßnahmen für erkannte Cheat-Cvars. Im Handler entscheiden `kick`, `ban`, `none` bzw. Protokollierung über die Folge. Die explizite Maßnahme pro Regel ist von der globalen GAMEHACK-Entscheidung zu unterscheiden. |
| `jxac_cheatDbFile` | `jxac/jxac_cheats.cfg` | Aktiver Loader für das ältere Modul-/Namenssignaturformat. Der ebenfalls registrierte Name `jxac_cheatFile` hat zwar denselben Standardpfad, aber bei der Quellsuche keinen vergleichbaren Leseaufruf. Wer ausschließlich diesen Namen auf einen anderen Pfad setzt, konfiguriert damit den geprüften Loader nicht. |
| `jxac_md5File` | `jxac/jxac_md5.cfg` | Lokale Hash-Sperrliste. Über `!jxac_reload` werden die Regeln neu geladen. Fehler beim Einlesen der MD5-Liste lassen die vorherige gültige Liste erhalten. Eine neue Erkennung kann die vorhandene lokale Beweissicherung und Sanktion auslösen. |
| `jxac_cvarFile` | `jxac/jxac_cvars.cfg` | Der Legacy-Loader wird aufgerufen, meldet aber selbst „using defaults“. Der Funktionskörper liest keine Datei. Für normale explizite Serverregeln ist `jxac_forceCvarFile` die wirksame Einstellung. |

**Nitmods Konsolenregeln unterscheiden sich vom Xmod-Dateiformat.** Die Nitmod-Rekonstruktion führt `forcecvar`, `sv_cvarempty` und `sv_cvar` als Serverbefehle. Für `sv_cvar` sind neun Vergleiche vorhanden, einschließlich kleiner/größer, außerhalb, Teilstring enthalten/ausgeschlossen und der Langnamen. Der optionale NxAC-Scanner hat wiederum seinen eigenen Regeltyp für fehlende Werte. Eine Nitmod-Konfig mit solchen Zeilen sollte im Xmod-Format einzeln übersetzt werden. Sie unverändert als `jxac_forcecvar.cfg` einzulesen kann zu ignorierten Regeln führen. Bei mehreren gültigen Xmod-Einträgen für denselben Namen überschreibt der spätere den vorherigen. Wenn eine bestehende Forcecvar-Datei fehlerhafte Einzelzeilen enthält, können die restlichen gültigen Regeln dennoch übernommen werden. Das unterscheidet sich vom Beibehalten der letzten Liste bei einer nicht lesbaren Forcecvar-Datei. Xmod-Parser (`src/game/jxac/jxac_server.cpp`, lokaler Stand) · Client-Korrektur (`src/cgame/forced_cvars.cpp`, lokaler Stand) · [Paketvorlage](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/pkg/jxac/jxac_forcecvar.cfg)

Der Nitmod-Bezug zu diesen Operatoren liegt in `N/game/g_nitmod_server_cvars.c`, Funktionen `ServerCvarMode` und `G_NITMOD_SendForcedCvars`, sowie `reference/server-cvars-integration-20260908/README.md`. Zum Original-Client existiert ein gesonderter Befund über das Lesen des aktuellen Werts in `reference/forcecvar-readback-20260913/README.md`. In Xmod zeigen `src/cgame/cg_servercmds.cpp:2471`, `src/cgame/cg_main.cpp:732` und `src/cgame/forced_cvars.cpp:12` den Weg bis zur tatsächlichen Korrektur.

### Spezifikation für weitere Forcecvar-Operatoren

Xmod 2.0.5 unterstützt in der Regeldatei `EQ` und `IN`. Für eine spätere Erweiterung gelten die folgenden vorgeschlagenen Bedingungen. Im aktuellen Paket werden die zusätzlichen Operatoren noch nicht eingelesen.

| Nitmod-Kurz-/Langname | Zulässiger Wert | Vorgesehene Korrektur in Xmod |
|---|---|---|
| `G` / `GREATER` | Zahl > Grenze | Einen explizit konfigurierten, strikt größeren Ersatzwert setzen. |
| `GE` / `GREATEREQUAL` | Zahl ≥ Grenze | Den Grenzwert setzen. |
| `L` / `LOWER` | Zahl < Grenze | Einen explizit konfigurierten, strikt kleineren Ersatzwert setzen. |
| `LE` / `LOWEREQUAL` | Zahl ≤ Grenze | Den Grenzwert setzen. |
| `OUT` / `OUTSIDE` | Zahl < Minimum oder Zahl > Maximum | Einen explizit konfigurierten Ersatzwert außerhalb des geschlossenen Intervalls setzen. |
| `INC` / `INCLUDE` | Zeichenfolge enthält den nichtleeren Suchtext bytegenau | Einen explizit konfigurierten vollständigen Ersatztext mit passendem Inhalt setzen. |
| `EXC` / `EXCLUDE` | Zeichenfolge enthält den nichtleeren Suchtext an keiner Stelle | Einen explizit konfigurierten vollständigen Ersatztext ohne den Suchtext setzen. |

Ein späterer Parser soll endliche Zahlen, die Reihenfolge der Grenzen und die Eignung des Ersatzwerts beim Einlesen prüfen. Für dieselbe Erweiterung sollen `EQUAL` und `INSIDE` als Aliasse der bestehenden Kurzformen gelten. Jede tatsächlich nötige Korrektur zeigt dem Spieler alten und neuen Wert und löst keine Sanktion aus.

## Nachweise, Sanktionen und Moderation

| Fall | Aktuelles Xmod-Verhalten | Betreiberrelevanter Unterschied |
|---|---|---|
| Bestätigter GAMEHACK-Treffer | Erst Screenshot anfordern, dann nach Abschluss bzw. fristgerechtem Ende des Versuchs die vorgemerkte Maßnahme anwenden. Mit `jxac_autoBan 1` permanenter Ban über das normale Adminsystem, sonst Kick. In diesem speziellen Pfad verhindert `jxac_autoKick 0` den Kick nicht. | Lokaler Vorfall und lokale Sanktion. Ein erfolgreich gespeichertes Bild ist keine Voraussetzung dafür, einen bereits bestätigten Treffer abzuschließen. |
| Fehlender Heartbeat | Der konfigurierbare Timeout ist aktiv. Ein überfälliger Heartbeat kann bei aktiver Durchsetzung zum Verbindungsabbruch führen. Der geprüfte Zweig erstellt allein deswegen keinen permanenten Ban. Eine vorgemerkte Beweissicherung wird nicht ersetzt. | Ein Log mit „Heartbeat timeout“ belegt weder einen Forcecvar-Verstoß noch einen erkannten Wallhack. |
| Status und Bildanforderung | Aktive eingebaute Namen sind `!ss`, `!jxac_screenshotall`, `!jxac_status`, `!jxac_reload`. Sie gehören zu Xmods Adminbefehlen. Manuelle Sperren verwenden das normale Adminsystem. | `docs/JXAC.md` nennt für das Einzelbild `!jxac_screenshot`. In der geprüften Builtin-Registrierung heißt es `ss`. Ein installationsspezifischer Alias ist möglich. |
| Bildqualität | `jxac_screenshotQuality` ist auf 85 registriert. Die beiden Adminhandler und der automatische Beweispfad verwenden die gleichlautende Konstante als Standard. Ein explizites Qualitätsargument bei manueller Anforderung wird ausgewertet. | Der numerische Startwert kaschiert den Unterschied. Ein veränderter Cvar-Wert hat in den geprüften Anforderungspfaden keinen Leser. |
| Weitere angekündigte Prüfungen | `jxac_checkSpeedhack` wird mit Standard 0 registriert und zum Client gespiegelt. Im untersuchten Quellbaum endet der Datenpfad beim clientseitigen Cvar-Wert. | Kein eigenständiger, wirksamer Geschwindigkeitsdetektor durch diesen Schalter belegt. Die ältere `docs/JXAC_IMPLEMENTATION.md` führt den Standard an dieser Stelle als 1 auf. |
| Zentrale Dienste | Original-NxAC besitzt zentralen Meldeverkehr. Xmod wertet die lokalen Regeln aus und speichert Beweise bzw. Bans beim Gameserver. | Die vom Projekt gewünschte lokale Architektur erfüllt eine andere Betriebsanforderung. Ein Masterserver ist für diese Aufgaben kein fehlender Implementierungsschritt. Über die heutige Erreichbarkeit historischer Nitmod-Dienste liegen keine Laufzeitergebnisse vor. |

Der serverseitige Ablauf steht in `Server::handleViolation`, `reportGamehack`, `beginEvidence`, `finishEvidence` und `checkHeartbeats`. Die echten Befehlsnamen stehen in den Konstruktoren der vier [JXAC-Adminbefehle](https://github.com/jay1110/xmod/tree/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd). Der Originalbefund für Auswertung, Screenshot und Sperre ist in `reference/admin-nxac-ghidra-audit-20260923/review.md` mit exportierten Ghidra-Funktionen hinterlegt, der Befund zum historischen Dienst in `reference/nxac-master-20260919/review.md`. Xmod-Servercode (`src/game/jxac/jxac_server.cpp`, lokaler Stand) · [Aktuelles Xmod-Betriebshandbuch](../JXAC.md)

## Logs und tatsächlich geladene Standardwerte

| Log | Xmod ohne Paket-Konfig | Mit mitgelieferter Konfig | Entscheidung bei Migration |
|---|---|---|---|
| Allgemeines Spielprotokoll | `g_logOptions` wird mit 0 registriert. | `pkg/xmod.cfg.m4` setzt **33**. Das aktiviert Echtzeitstempel (1) und Objective-Einträge (32). | Bit 2 ist für erweiterte Waffenstatistik, Bit 4 reserviert, Bit 8 für Bans, Bit 16 der ältere Echtzeit-Schalter. Ein nackter Modulstart und ein Start über `server.cfg` haben verschiedene Logausgaben. |
| Adminprotokoll | `g_adminLog` steht auf `admin.log`. | Ebenfalls `admin.log`, im Modverzeichnis. | Original-Nitmods registrierter Name lautet `g_logAdmin`, der Original-Standard ist leer. Ein bloßes Übernehmen des alten Cvar-Namens konfiguriert den Xmod-Logger nicht. |
| JXAC und Screenshots | `jxac_logFile` steht auf `jxac/jxac.log`, `jxac_screenshotPath` auf `jxac/screenshots/`. | Dieselben relativen Pfade. | Beide liegen unter `fs_homepath/fs_game`. Die Admin-Befehlsprotokollierung und das Anticheat-Protokoll sind unterschiedliche Dateien. |

Die Paketvorlage lädt erst `xmod.cfg`, anschließend `server-private.cfg`. Für die Reproduktion ist die tatsächlich ausgeführte Startdatei maßgeblich. Als Quellen dienen server.cfg-Vorlage (`pkg/server.cfg.m4`, lokaler Stand), xmod.cfg-Vorlage (`pkg/xmod.cfg.m4`, lokaler Stand), [Logbits](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/g_xmod.h), Spielprotokoll (`src/game/g_main.cpp`, lokaler Stand) und [Adminlog](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/AdminLog.cpp).

## Plattformen

Der Server kann die lokalen Regeln für Spieler verschiedener Plattformen verwalten. Welchen Nachweis der einzelne Client liefern kann, hängt von seiner Laufzeit ab. Eine Windows-DLL, eine Linux-Bibliothek und ein Browser-Client besitzen unterschiedliche Möglichkeiten.

| Ziel | Im Xmod-Workflow bzw. Quellbaum nachweisbar | Aussage zur Anticheat-Abdeckung |
|---|---|---|
| Windows x86 / x64 | MSVC baut beide Architekturen und prüft DLL-Exporte und Ladbarkeit. | Native Modulerfassung und die zusätzliche Windows-Speicherprüfung sind implementiert. Die Buildprüfung ist kein Live-Nachweis für jeden Renderer und jeden Detektor. |
| Linux x86 / x86_64 / ARM64 | Unix-Matrix umfasst diese drei Ziele. Für musl x86_64 enthält der Alpine-Job eigene Spiel-, Client- und UI-Module. | Linux-Modulerfassung ist implementiert. Die zusätzliche Windows-Speicherprüfung ist plattformspezifisch. |
| macOS Intel / Apple Silicon | Getrennte Architekturjobs und eigener Universal-Paketjob für beide Slices. | Modulerfassung über den nativen Mac-Loader. Es ist kein neuer Test des Universal-Pakets für diesen Bericht erfolgt. |
| Android | Vier ABIs, je Game/Cgame/UI. | Native Quellen enthalten einen Linux/Android-Zweig. Ob alle Dateien auf jedem Gerät mit seiner Sandbox lesbar sind, bedarf eines Gerätetests. |
| Browser / WASM | Getrennte Builds für Game, Cgame und UI. | Die Browser-Laufzeit kann native OS-Module nicht auflisten. Entsprechend muss der Status eingeschränkte oder nicht verfügbare Prüfungen kenntlich machen. |
| FreeBSD / NetBSD | Der Clientcode hat einen Zweig für den dynamischen Loader. | In den beiden verglichenen Buildmatrizen ist kein BSD-Releasejob ausgewiesen. Ein Codezweig allein belegt kein ausgeliefertes oder getestetes Binärpaket. |

Die Plattformauswahl für Server und Client ist in [build-multiplatform.yml](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/.github/workflows/build-multiplatform.yml) und build-native-unix.yml (`.github/workflows/build-native-unix.yml`, lokaler Stand) beschrieben. Zuständigkeiten der Clientmodule zeigen [Modulerfassung](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/cgame/jxac/jxac_modules.cpp) und [plattformabhängiger Speicherstatus](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/cgame/jxac/jxac_memory.cpp). Der VPN-Blocker ist ein getrennter Serverdienst. Windows nutzt WinHTTP, Linux/macOS libcurl. Android- und Browser-Server führen laut eigener Plattformmatrix keine VPN-Abfragen durch. Ein nativer Gameserver kann Spieler mit diesen Clients normal überprüfen. [VPN-Betrieb](../VPN_BLOCKER.md)

## Abnahme vor einer Portierung

1. **Einstellungen wirksam machen.** Mit zwei einzeln beitretenden Testclients und einer harmlosen Testregel prüfen, dass alle vier Zeit-/Warn-Cvars einzeln messbar sind. Große Regeldateien und hohe Spielerzahl mit normalem Chat, Maprotation und Reconnect kombinieren. Die Lösung soll den regulären Spielfluss erhalten.
2. **Korrektur, Signatur und Verbindungsfehler trennen.** Am Beispiel einer normalen Grafik-Cvar mit absichtlich abweichendem Wert müssen Korrektur und verständliche Meldung erfolgen. Der Fall darf keinen Cheat-Ban erzeugen. Einen getrennten, vorgegebenen Testbefund zur Prüfung der Screenshot-/Sanktionsreihenfolge verwenden. Wiederholte Events dürfen keine doppelte Sperre erzeugen.
3. **Regeldateien und Handbuch abgleichen.** Aktive Namen, Aliasse, Pfade, unterstützte Operatoren, Cvar-Startwerte und tatsächlich verwendete Defaults aus der laufenden Version prüfen. Mit und ohne Paket-Konfiguration die Logbits und Dateipfade kontrollieren.
4. **Plattformnachweise getrennt erfassen.** Für jeden bereitgestellten Client Build, Spielbeitritt, Status, Status nach `vid_restart`, manuelle Bildanforderung und unterstützte Prüfarten protokollieren. Für Betriebssysteme ohne einzelne Prüffähigkeiten muss das Ergebnis unterscheidbar bleiben. Modulerfassung und Beweissicherung sollen lokal beim jeweiligen Serverbetreiber bleiben.
