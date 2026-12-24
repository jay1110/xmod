# Projektregeln

- Bei Änderungen an Xmod die `CHANGELOG.md` im selben Arbeitsschritt pflegen.
- Einträge kurz und bündig auf Englisch und Deutsch formulieren; GitHub-kompatibles Markdown verwenden. Pro Version zuerst einen Abschnitt `English`, danach `Deutsch` mit inhaltlich gleichen Einträgen pflegen.
- Änderungen unter der passenden Version in `Fixed`, `Modified`, `Added` oder `Removed` einordnen. Aktuell: Xmod 2.1.0 (unveröffentlicht).
- Nur tatsächlich umgesetzte Änderungen dokumentieren; bestehende Einträge ergänzen statt doppeln.
- Lokale Screenshots, Logs, Testdateien und Build-Ausgaben nicht einchecken. Bereits versionierte Tests beibehalten.
- Solange der N!tmod-Umsetzungsplan läuft, alle Planblöcke im Worktree von `feature/tce2-ui` weiterentwickeln. UI-Änderungen in Classic und Modern prüfen. Nach Abschluss des gesamten Plans den gemeinsam getesteten Stand in `master` zusammenführen.
- Die 1.711 ETGAME-Prüfungen als gemeinsamen Gesamtlauf bündeln. Windows x86/x64 und unabhängige Testgruppen parallel ausführen, kompatible Fälle im laufenden Spiel testen und den Gesamtstand mit vollständigen, ungetesteten und klärungsbedürftigen Einträgen aus der Matrix ausweisen.

- Offene Prüfungen zügig in möglichst großen parallelen Gruppen abarbeiten und den Matrixstand nach jedem Bündel melden. Keine weiteren Prüfungen auf italyfp3 ausführen.

- Build- und Testverzeichnisse wiederverwenden und temporaere Ausgaben nach Abschluss bereinigen. Nur die aktuelle Testumgebung und kompakte Pruefberichte behalten; keine verstreuten Build-Kopien auf weiteren Laufwerken ansammeln.
- Nach abgeschlossenen Xmod-Arbeiten die ETGAME-Umgebung mit Bots und einem sichtbaren Spielclient starten, die Verbindung und Botzahl prüfen und das Spiel zum Testen geöffnet lassen. Bereits laufende passende Instanzen weiterverwenden, sofern der Nutzer nichts anderes vorgibt.
- ETGAME-Server immer mit sichtbarer, bedienbarer Serverkonsole starten und offen lassen. Für Server und Clients nur freie Ports ab 27970 verwenden. 27960 bis 27969 sind für den Nutzer reserviert. Vor Übergabe den laufenden Spielbetrieb anhand mehrerer Zeitstände und aktiver Bots prüfen.
