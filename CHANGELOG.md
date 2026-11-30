# Xmod 2.0.5

## English

Updated: 2026-11-30 · Unreleased

- **Fixed:**
  - Restored authenticated admin levels from SQLite across map changes and module reloads; new connections cannot inherit another player's session.
  - Saved final session data and XP before closing SQLite during map shutdown.
  - Prevented delayed first spawns after warmup or map restarts from forcing players into another respawn wave.
  - Fixed macOS architecture checks and Universal packaging in GitHub Actions; added missing Alpine Linux headers.
  - Fixed configuration documentation lookup on case-sensitive filesystems to unblock Linux documentation builds.
  - Kept heartbeat and screenshot transport failures out of permanent cheat bans.
  - Detected CCHookReloaded 1.4.0 with DEP disabled on Windows x86; confirmed a GAMEHACK kick in a local live test.
  - Windows screenshots copy the displayed image before readback; interrupted captures are marked unverified, and confirmed cheat reports precede image uploads.
  - Stopped labelling connected JXAC clients as clean without evidence; restored in-game status output with reported memory scan coverage.
  - Bounded native module scanning, synchronized live JXAC toggles and preserved legacy signature log/kick/ban actions.
  - JXAC corrects built-in cvar limits instead of kicking or banning; explicit rules take precedence, disabled checks clear their limits and unavailable cvars are tolerated.
  - Removed a duplicate cvar reference that broke Read the Docs builds on Linux.
  - Store relative admin and JXAC logs in the mod directory; default JXAC logs use `jxac/jxac.log`.
  - Prevented duplicate archive members when rebuilding WASM libraries.
  - Moved VPN API checks off the game thread; cancelled stale decisions after disconnects and map changes.
  - Isolated Unix VPN socket signals and kept DNS resolver code loaded across map changes; preserved musl crash logs.
  - Preserved pointer-sized native engine arguments, including macOS ARM64; corrected musl bot compilation.
  - Prevented repeated Daybreak countdown completion and separated bomb and secret-room counters.
  - Protected `level.db` against overwrites after load errors; atomic saves with a backup.
  - Corrected bomb models, textures and weapon icons.
  - Fixed loading issues caused by oversized MD3 surfaces.
  - Both bombs can be thrown on either team after `/give all`.
  - Fixed Limbo and intermission panels drifting after map changes.
  - Close an open Limbo menu when the match ends so the intermission accepts input immediately.
  - Fireteam data is correctly reset and reloaded after `vid_restart`.
  - Corrected the PPSH weapon card and centered weapon previews at their original proportions.
  - Limbo locks unavailable weapons and respects reserved class slots and percentage limits.
  - Restored the selected primary and sidearm after a video restart, including the optional Sten and akimbo pistols.
  - Applied custom weapon settings consistently on the server and client, including zero values and disabled flags.
  - Reapplied forced cvars continuously and after client restarts, with a visible notice showing corrected values.
  - Preserved chat text and special characters; limited JXAC bulk traffic and adapted UDP screenshot chunks to engine limits.
  - Fixed false JXAC heartbeat timeouts after connecting, map changes and client restarts; cleared stale client state.
  - Persisted timed and permanent `!nospam` restrictions, sharing one cooldown across text and voice channels.

- **Modified:**
  - Separated the levelshot and campaign map on the loading screen. Grouped server rules beside a shorter progress bar and widened the mission briefing.
  - Fit the command map, objectives and loadout on one Limbo screen. The pause menu has two rows. Settings tabs retain pending changes when switching pages.
  - Restyled server browsing, radio menus and match reports. Standings, mission and player stats have direct tabs.
  - Show all 64 players on one scoreboard, including spectators. Restyled the fireteam roster and weapon stats. The HUD uses continuous gauges and the original ammo readout over the game world.
  - JXAC attempts a screenshot before confirmed cheat sanctions; `jxac_autoBan 1` saves permanent admin bans, including across disconnects and map changes.
  - Separate host, mod and private settings across three configs without duplicate assignments.
  - Ship editable Antirush rules beside the server modules, outside the PK3.
  - Updated mod version, build metadata (including macOS bundles) and PK3/release names to 2.0.5.
  - Separate Axis and Allies bombs with dedicated models and weapon scripts.
  - Nitmod-style intermission with twelve awards, icons and result values.
  - The game world remains visible behind the intermission menu.
  - Logged objective names for planting, defusing, dropping, returning, capturing and destruction.
  - `g_logOptions`: flag 1 adds local date/time, flag 4 stays unused; flag 32 enables objective logs.

- **Added:**
  - Switch between Classic Xmod and Modern from the main or pause menu. The game remembers the choice.
  - Five Modern Limbo layouts with larger command maps and compact loadouts. Voting has tabs for maps, players and other settings.
  - Local MD5 cheat denylist with filename-independent GAMEHACK detection and `!jxac_reload`, without a masterserver.
  - Bounded Windows memory checks for a compound, source-derived CCHookReloaded fingerprint, including eligible unlisted allocations.
  - Nitmod-style renderer tamper checks with restart-safe, single-report handling.
  - Complete `server.cfg`, `xmod.cfg` and a blank `server-private.cfg` template in release archives.
  - Sphinx documentation and Read the Docs configuration with searchable command and cvar references.
  - Built-in Antirush and VPN admin commands with permissions, help and audit logs.
  - Persistent VPN IP/range lists and authenticated Xmod GUID exemptions, compatible with the old Java database.
  - Native Antirush with 30 map presets, objective/trickplant protection, bot holds, class charge drain and an authenticated GUID editor.
  - Integrated PR #192 VPN providers with bundled JsonCpp and native Windows, Linux and macOS support.
  - Extended VPN release builds to Linux x86/x64/ARM64, macOS Intel/Apple Silicon and separate Alpine/musl modules.
  - `weaponcard03.tga` for the PPSH in the Limbo menu.
  - Round counters for sprees, healing, revives and class achievements.
  - Local Linux 32/64-bit builds on Windows without WSL.
  - Updated Windows, Linux 32/64-bit and WASM32 builds; rebuilt Windows x86/x64 test DLLs and matching PK3 for 2.0.5.
  - Gitignore rules for the test environment, local tests, screenshots, logs and cheat samples.
  - `/records`, `!records` and `!stats`, with SQLite map records controlled by `g_mapRecords` (default: 1).

- **Removed:**
  - Obsolete bomb models replaced by the new models.

## Deutsch

Stand: 30.11.2026 · Noch nicht veröffentlicht

- **Fixed:**
  - Bestätigte Adminlevel nach Mapwechseln und Modulneuladungen aus SQLite wiederhergestellt; neue Verbindungen übernehmen keine fremde Sitzung.
  - Abschließende Sitzungsdaten und XP beim Mapende vor dem Schließen von SQLite gespeichert.
  - Verspätete erste Spawns nach Warmup oder Map-Restarts schicken Spieler nicht mehr in eine zusätzliche Respawn-Welle.
  - macOS-Architekturprüfung und Universal-Pakete in GitHub Actions korrigiert; fehlende Alpine-Linux-Header ergänzt.
  - Config-Dokumentation auch auf Dateisystemen mit Groß-/Kleinschreibung korrekt gefunden; Linux-Dokumentationsbuilds repariert.
  - Heartbeat- und Screenshot-Übertragungsfehler von permanenten Cheatsperren ausgenommen.
  - CCHookReloaded 1.4.0 unter Windows x86 mit deaktiviertem DEP erkannt; GAMEHACK-Kick im lokalen Live-Test bestätigt.
  - Windows-Screenshots kopieren das angezeigte Bild vor dem Auslesen; unterbrochene Aufnahmen gelten als ungeprüft, bestätigte Cheatmeldungen haben Vorrang vor Bilduploads.
  - Verbundene JXAC-Clients nicht mehr unbelegt als sauber markiert; Statusausgabe im Spiel samt gemeldeter Speicherprüfung wiederhergestellt.
  - Native Modulprüfung begrenzt, laufende JXAC-Umschaltungen synchronisiert und Log-/Kick-/Ban-Aktionen alter Signaturen getrennt.
  - JXAC korrigiert eingebaute Cvar-Grenzen statt zu kicken oder zu bannen; ausdrückliche Regeln haben Vorrang, deaktivierte Prüfungen entfernen ihre Grenzen und fehlende Cvars werden toleriert.
  - Doppelte Cvar-Referenz entfernt, die Read-the-Docs-Builds unter Linux verhinderte.
  - Relative Admin- und JXAC-Logs im Mod-Verzeichnis abgelegt; JXAC verwendet standardmäßig `jxac/jxac.log`.
  - Doppelte Archiveinträge beim erneuten Bauen der WASM-Bibliotheken verhindert.
  - VPN-API-Prüfungen in den Hintergrund verlegt; veraltete Ergebnisse nach Disconnects und Mapwechseln verworfen.
  - Unix-VPN-Socketsignale getrennt und DNS-Code bei Mapwechseln geladen gehalten; musl-Crashlogs erhalten.
  - Pointerbreite native Engine-Argumente erhalten, auch unter macOS ARM64; musl-Botkompilierung korrigiert.
  - Erneuten Daybreak-Countdown-Abschluss verhindert; Bomben- und Geheimraumzähler getrennt.
  - `level.db` gegen Überschreiben nach Ladefehlern geschützt; atomisches Speichern mit Backup.
  - Bombenmodelle, Texturen und Waffenicons korrigiert.
  - Ladeprobleme durch zu große MD3-Modellflächen behoben.
  - Beide Bomben nach `/give all` unabhängig vom Team verwendbar.
  - Verschieben von Limbo- und Intermission-Panels bei Mapwechseln behoben.
  - Ein offenes Limbo-Menü schließt sich am Matchende, damit der Abschlussbildschirm sofort Eingaben annimmt.
  - Fireteam-Daten nach `vid_restart` korrekt zurückgesetzt und neu geladen.
  - PPSH-Waffenkarte korrigiert und Waffenvorschauen mit ihren ursprünglichen Proportionen zentriert.
  - Limbo sperrt nicht verfügbare Waffen und berücksichtigt reservierte Klassenplätze sowie prozentuale Limits.
  - Primärwaffe und Seitenwaffe nach einem Grafikneustart wiederhergestellt, einschließlich optionaler Sten und Akimbo-Pistolen.
  - Eigene Waffeneinstellungen auf Server und Client durchgängig angewendet, einschließlich Nullwerten und deaktivierten Flags.
  - Erzwungene Cvars laufend und nach Client-Neustarts durchgesetzt, mit sichtbarer Meldung der korrigierten Werte.
  - Chattext und Sonderzeichen erhalten; JXAC-Massendaten gedrosselt und UDP-Screenshot-Blöcke an Engine-Grenzen angepasst.
  - Falsche JXAC-Heartbeat-Timeouts nach Verbindung, Mapwechseln und Client-Neustarts behoben; veraltete Clientzustände bereinigt.
  - Zeitliche und dauerhafte `!nospam`-Sperren gespeichert; gemeinsame Wartezeit für Text- und Sprachkanäle.

- **Modified:**
  - Ladebildschirm mit getrenntem Mapbild und Kampagnenkarte, mehr Platz fürs Briefing und Serverregeln neben dem kürzeren Ladebalken.
  - Kommandokarte, Ziele und Ausrüstung auf einer Limbo-Seite. Das ESC-Menü hat zwei Reihen. Beim Reiterwechsel bleiben ausstehende Einstellungen erhalten.
  - Serverbrowser, Funkmenüs und Spielauswertung überarbeitet. Tabelle, Mission und Spielerstatistik sind direkt per Reiter erreichbar.
  - Alle 64 Spieler einschließlich Zuschauer auf einem Scoreboard sichtbar. Fireteam-Liste und Waffenstatistik überarbeitet. Das HUD zeigt durchgehende Balken und die ursprüngliche Munitionsanzeige direkt über der Spielwelt.
  - JXAC versucht vor bestätigten Cheat-Sanktionen einen Screenshot; `jxac_autoBan 1` speichert permanente Adminsperren, auch bei Disconnects und Mapwechseln.
  - Server-, Mod- und private Einstellungen ohne doppelte Zuweisungen auf drei Configs verteilt.
  - Bearbeitbare Antirush-Regeln neben den Servermodulen statt in der PK3 ausgeliefert.
  - Modversion, Build-Metadaten (einschließlich macOS-Bundles) und PK3-/Release-Namen auf 2.0.5 angehoben.
  - Eigene Bomben für Axis und Allies mit getrennten Modellen und Waffenskripten.
  - Intermission mit zwölf Auszeichnungen, Icons und Ergebniswerten im Nitmod-Stil.
  - Spielwelt bleibt hinter dem Intermission-Menü sichtbar.
  - Objective-Namen beim Legen, Entschärfen, Fallenlassen, Zurückbringen, Erobern und Zerstören protokolliert.
  - `g_logOptions`: Flag 1 ergänzt Datum/Uhrzeit, Flag 4 bleibt unbenutzt; Flag 32 aktiviert Objective-Logs.

- **Added:**
  - Im Haupt- oder Pausenmenü zwischen klassischem Xmod und moderner Ansicht wechseln. Das Spiel merkt sich die Auswahl.
  - Fünf moderne Limbo-Layouts mit größerer Kommandokarte und kompakter Ausrüstungsauswahl. Das Voting hat Reiter für Karten, Spieler und weitere Einstellungen.
  - Lokale MD5-Cheatliste mit dateinamenunabhängiger GAMEHACK-Erkennung und `!jxac_reload`, ohne Masterserver.
  - Begrenzte Windows-Speicherprüfung für einen kombinierten, aus dem Quellcode abgeleiteten CCHookReloaded-Fingerabdruck ergänzt, auch in passenden nicht gelisteten Speicherblöcken.
  - Render-Manipulationsprüfung nach Nitmod-Vorbild mit sauberem Neustart und einmaliger Meldung.
  - Vollständige `server.cfg`, `xmod.cfg` und leere Vorlage `server-private.cfg` in Release-Archiven.
  - Sphinx-Dokumentation und Read-the-Docs-Konfiguration mit durchsuchbarer Befehls- und Cvar-Referenz.
  - Antirush- und VPN-Befehle im Adminsystem mit Rechten, Hilfe und Protokollierung.
  - Gespeicherte VPN-IP-/Bereichslisten und authentifizierte Xmod-GUID-Ausnahmen, kompatibel mit der alten Java-Datenbank.
  - Natives Antirush mit 30 Map-Vorgaben, Objective-/Trickplant-Schutz, Bot-Sperren, Klassenladungsentzug und Editor mit authentifizierten GUID-Rechten.
  - VPN-Anbieter aus PR #192 mit gebündeltem JsonCpp und nativer Windows-, Linux- und macOS-Unterstützung übernommen.
  - VPN-Release-Builds um Linux x86/x64/ARM64, macOS Intel/Apple Silicon und getrennte Alpine-/musl-Module erweitert.
  - `weaponcard03.tga` für die PPSH im Limbo-Menü.
  - Rundenzähler für Spree-, Heilungs-, Wiederbelebungs- und Klassenleistungen.
  - Lokale Linux-32-/64-Bit-Builds unter Windows ohne WSL.
  - Aktualisierte Windows-, Linux-32-/64-Bit- und WASM32-Builds; Windows-x86/x64-Test-DLLs und passende PK3 für 2.0.5 neu gebaut.
  - Gitignore-Regeln für Testumgebung, lokale Tests, Screenshots, Logs und Cheat-Dateien.
  - `/records`, `!records` und `!stats` mit SQLite-Maprekorden über `g_mapRecords` (Standard: 1).

- **Removed:**
  - Alte, ersetzte Bombenmodelle.
