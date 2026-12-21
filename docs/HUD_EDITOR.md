# HUD editor

## English

Run `edithud` during a game or demo, or use **Xmod Options → HUD Editor**.
The adjacent **HUD Editor Key** page assigns an optional binding. Existing
bindings, including ALT for statistics, are retained.

Classic uses Courier; Modern uses Barlow. `cg_althud` selects the underlying
layout independently of `cg_uiStyle`. Built-in layouts remain protected.

- Select a component in the list or preview. Filter the list by its stable ID.
- Drag the interior to move or an edge or corner to resize. Hold Shift to preserve proportions. Right-click clears selection.
- Insert centers, Home/End and Page Up/Down move via the center to the edges.
- C toggles the grid, D cycles spacing, O toggles subdivisions and A toggles snapping independently. L toggles outlines, V visibility, N samples and T the list filter.
- Enter exact position, size, scale, gap or color values in the fields.
  Enter confirms a field; Escape cancels its pending input. Tab advances fields.
  Outside a field, Enter edits X; F2 edits the profile name, F3 the filter.
  Ctrl+Tab switches tabs; Ctrl+Enter applies the layout.
- Arrow keys move one unit; Shift moves five; Ctrl moves 0.1. Alt+arrows resize.
  The wheel resizes around the center. Alt+wheel changes scale. The wheel scrolls the profile list.
- Ctrl+Z/Ctrl+Y undo/redo up to 32 changes. A completed drag is one change.
- F switches between the editor and an unscaled preview; F1 shows controls.
  An assigned editor-toggle key takes precedence over these shortcuts.
- **Apply** keeps the working layout for this client session, including
  renderer/map restarts. Session data uses bounded, non-archived local cvars. **Save** verifies a named
  profile on disk. **Cancel/X/Escape** offers save, keep session or discard when
  changes remain. Discard restores the last applied/saved layout.
- **Reset** restores the built-in layout in the working copy. Save under a new
  name to retain it. Names contain 1–32 ASCII letters, digits, `_` or `-`.

Moving killfeed or chat keeps its left edge and newest-row baseline fixed as messages change. Right-side meters retain their right edge. The editor owns its cursor independently of Multiview. Drag release is committed after the final mouse movement of the frame.

Select a component in the bottom grid. V toggles visibility. H shows help.
**Color** has RGBA sliders and numeric fields (0-255) for main, secondary,
background and border colors. **Font** and **Style** control appearance.
**Bar** adds circular gauges. **Feed** adjusts message timing.
In **Profiles**, choose a parent and save under a separate name. Overrides
apply to whole components. Missing parents fall back to saved snapshots.

The editor supports screen/component anchors, fixed/content sizes and
optional stacks. Choose a positioned parent before enabling stacking; hidden
rows collapse. Freely moving a component detaches it from its parent. Cycles,
cross-layer parents, invalid dimensions and non-finite numbers are rejected.
Overlaps are advisory; deliberate overlaps are allowed.

Style controls cover uniform scale, tint/RGBA, backgrounds, borders, shadows and
alignment. Bars expose bar options; kill/pickup feeds expose show/stay/fade
times. A feed value of zero retains its existing setting. These controls do not
change XP, health, cooldowns or permissions. Existing visibility cvars still
apply. A hidden component can be arranged using **Samples** without revealing
restricted information during normal play.

Samples show currently visible components and the selected hidden component. Example geometry is kept separate from live measurements. Samples use isolated example data, including long names, full skills and 999
statistics. They do not modify snapshots, real messages or gameplay buffers.
The editor adds no server commands or HUD synchronization traffic. Meter update
intervals remain unchanged.

Original engines handle Escape specially during demos: it ends playback. Save
or close with X first; unsaved working changes are discarded on demo shutdown.

### Component options and frame rate

Click the HUD name or arrow to open profiles. The 64 controls include 13 optional
widgets. Enable sprint, breath and charge percentages, magazine bar, rank, reinforcement,
XP gain, interaction bar, warmup title, portrait, spawn timer, interaction percentage and spectator status with **Visible**.
Some require a matching game state. Moving the reinforcement timer to its own widget
removes its duplicate from the round clock. **Style** offers suffixes, low-ammo and
health colors, two-digit respawn times, clock format, maximum speed, FPS suffix, ping prefix and a last-second warning where applicable.
Run `hudedit perf` twice to measure frames and elapsed milliseconds between commands.
For comparisons use the same camera, map, resolution and frame cap.

### Legacy exchange

Use **Profiles** and enter a short file name, e.g. `Match`. The exchange file is
`profiles/<profile>/huds/legacy_Match.dat` in Xmod. **Import ETL** reads a
collection (versions 5-9). Select the zero-based HUD ID with +/- before importing.
Use Save to keep the result. **Export ETL** writes one HUD and refuses to replace
an existing exchange file. Select v8 for Legacy 2.86.0 or v9 for newer readers.
The native Xmod profile remains separate. Back up the Legacy collection before
using a separate test profile to load the export as `huds/hud_v8.dat` or `huds/hud_v9.dat`.

Outside the editor use `hudprofile import Match 0` or `hudprofile export Match 8`.
Imports resolve parents within the file. Unmapped components, game-specific style
bits and dynamic stacking do not transfer exactly. The console reports the number
of mapped components. For the shipped v5 file, the last duplicate field wins.
**Font** cycles normal, shadow, blink, pulse, outline, outlined shadow and heavy
shadow. **Bar** offers fill direction, spacing, opacity, gradient and circular mode.
`hudedit bounds` prints current editor rectangles in virtual HUD units.

### Profiles

`cg_hudProfile` selects a saved profile; empty means the built-in layout.
Profile commands are local:

```text
hudprofile list
hudprofile save MyHUD
hudprofile load MyHUD
hudprofile copy MyHUD OtherHUD
hudprofile rename OtherHUD NewHUD
hudprofile delete NewHUD
hudprofile reset
```

Use the editor's HUD dropdown while it is open. Loading restores the profile's
saved base layout. Copy/rename preserve that base layout too.

Files live below `profiles/<safe cl_profile or default>/huds/` in the mod's home
directory. `name.a.dat` and `name.b.dat` contain versioned JSON, limited to
256 KiB. `.dat` permits reading through the original engine filesystem on Pure
servers. Files are parsed as data and are never executed as configuration.

Each save writes the older/inactive generation, reads it back and validates it;
the previous valid generation remains. There is no claim of an atomic rename.
Invalid files are preserved before replacement; future schemas are refused.
An invalid selected profile falls back to the built-in layout with a notice.
The two `profiles-index-*.dat` generations retain up to 32 names even when a
Pure server hides loose-directory listings. Failed new saves may reserve a name;
retry that name after correcting the write problem.

Share both profile generation files. After copying files manually while a Pure
server hides directory listings, load the known profile name explicitly. The
editor does not import ETLegacy HUD formats.

### Fixed views

World-projected objective/wounded-player labels, multiview/3D cameras,
shoutcaster labels and developer windows keep their existing controls.
The crosshair meter can be moved independently of the name. Scoreboards,
intermission, limbo, connect screens, menus and scope/zoom overlays remain
separate views. World indicators cannot be moved in front of the HUD.

## Deutsch

`edithud` öffnet den Editor im Spiel oder in einer Demo. Alternativ:
**Xmod Options → HUD Editor**. **HUD Editor Key** weist eine optionale Taste zu.
Bestehende Bindings einschließlich ALT für Statistiken bleiben erhalten.

Classic verwendet Courier, Modern Barlow. `cg_althud` wählt das Basislayout
unabhängig von `cg_uiStyle`. Die eingebauten Standardlayouts bleiben geschützt.

- Komponenten über Liste oder Vorschau auswählen; die Liste nach ID filtern.
- Innen ziehen verschiebt, Kanten und Ecken ändern die Größe. Shift erhält die Proportionen. Rechtsklick hebt die Auswahl auf.
- Einfügen zentriert. Pos1/Ende und Bild auf/ab bewegen über die Mitte zu den Rändern.
- C schaltet das Raster, D die Rasterweite, O das Feinraster und A das Einrasten. L zeigt Umrisse, V schaltet die Sichtbarkeit, N die Beispiele und T den Listenfilter um.
- Zahlenfelder ändern Position, Größe, Skalierung, Abstand und Farben.
  Enter bestätigt, Escape verwirft die aktuelle Feldeingabe.
- Pfeiltasten verschieben um 1, mit Shift um 5 und mit Ctrl um 0,1 Einheiten.
  Alt+Pfeiltasten ändert die Größe. Das Mausrad ändert die Größe um die Mitte, mit Alt die Skalierung. Es
  scrollt in der Profilliste.
- Ctrl+Z/Ctrl+Y macht bis zu 32 Änderungen rückgängig/wiederholt sie.
  Ein abgeschlossener Ziehvorgang zählt als eine Änderung.
- F wechselt zur unskalierten Vorschau, F1 zeigt die Bedienung.
  Eine zugewiesene Editortaste hat Vorrang vor diesen Kürzeln.
- **Apply** übernimmt für die Sitzung, **Save** speichert und prüft das Profil.
  **Cancel/X/Escape** bietet bei offenen Änderungen Speichern, Sitzung behalten
  oder Verwerfen. Verwerfen stellt den zuletzt übernommenen/gespeicherten Stand her.
- **Reset** stellt das Standardlayout in der Arbeitskopie wieder her.
  Profilnamen bestehen aus 1–32 ASCII-Buchstaben, Ziffern, `_` oder `-`.

Verschieben verankert Killfeed und Chat links an der untersten Zeile. Wechselnde Textbreiten und Zeilenzahlen verschieben diese Bezugskanten nicht. Rechte Anzeigen bleiben rechts verankert. Der Editor führt seinen Cursor unabhängig von Multiview. Ein Ziehvorgang wird nach der letzten Mausbewegung des Frames übernommen.

Unten eine Komponente auswählen. V schaltet die Sichtbarkeit um, H zeigt die Hilfe.
**Color** bietet RGBA-Regler und Zahlenfelder (0-255) für Hauptfarbe, Zweitfarbe,
Hintergrund und Rahmen. **Font** und **Style** steuern die Darstellung.
**Bar** bietet Kreisanzeigen, **Feed** die Anzeigedauer von Meldungen.
Unter **Profiles** ein Elternprofil wählen und unter eigenem Namen speichern.
Eigene Anpassungen ersetzen jeweils die ganze Komponente. Fehlt das Elternprofil,
gilt der gespeicherte Stand.

Der Editor unterstützt Bildschirm-/Komponentenanker, feste/inhaltsabhängige Größen
und Stapel. Zuerst eine positionierte Elternkomponente wählen; ausgeblendete
Stapelzeilen fallen zusammen. Freies Verschieben löst die Elternbindung.
Zyklen, gruppenübergreifende Eltern, ungültige Größen und nicht endliche Zahlen
werden abgelehnt. Überschneidungen sind Hinweise und bleiben erlaubt.

Style steuert gleichmäßige Skalierung, RGBA, Hintergrund, Rahmen, Schatten und
Ausrichtung. Balken haben Balkenoptionen; Kill-/Pickup-Feeds haben Anzeige-,
Halte- und Ausblendzeiten. Null behält die vorhandene Einstellung bei.
Spielberechnung und Berechtigungen bleiben erhalten. Bestehende Sichtbarkeits-
Cvars gelten weiterhin. **Samples** zeigt aktuell sichtbare Komponenten und die
ausgewählte unsichtbare Komponente. Beispielgeometrie bleibt von Live-Messungen
getrennt. Die getrennten Beispieldaten enthalten
langer Namen, voller Skills und 999er-Statistiken, ohne echte Snapshots,
Meldungen oder Spielpuffer zu ändern. Es entstehen keine zusätzlichen
Serverbefehle; die Aktualisierungsintervalle der Infoboxen bleiben erhalten.

Die Original-Engines beenden Demos bei Escape selbst. Vorher speichern oder
über X schließen; ungesicherte Arbeitsänderungen werden beim Demo-Ende verworfen.

`cg_hudProfile` wählt ein gespeichertes Profil; leer bedeutet Standardlayout.
Die oben aufgeführten lokalen `hudprofile`-Befehle laden, speichern, kopieren,
benennen um, löschen und setzen zurück. Im geöffneten Editor das HUD-Auswahlmenü
verwenden. Laden, Kopieren und Umbenennen erhalten den gespeicherten Basis-HUD.

Die Dateien liegen im Mod-Home unter
`profiles/<sicheres cl_profile oder default>/huds/`. `name.a.dat` und
`name.b.dat` enthalten versioniertes JSON mit maximal 256 KiB. `.dat` erlaubt
das Lesen auf Pure-Servern über das Original-Engine-Dateisystem. Die Daten
werden niemals als Config ausgeführt.

Speichern schreibt die ältere/inaktive Generation, liest sie zurück und prüft
sie; die letzte gültige Fassung bleibt erhalten. Es gibt keine zugesicherte
atomare Umbenennung. Ungültige Dateien werden vor Ersatz gesichert, zukünftige
Formate nicht überschrieben. Ungültige ausgewählte Profile fallen mit Hinweis
auf das Standardlayout zurück. Zwei lokale Indexgenerationen verwalten bis zu
32 Namen auch bei gesperrter Pure-Verzeichnisliste. Fehlgeschlagene neue
Speicherungen können einen Namen reservieren; nach Beheben des Schreibfehlers
denselben Namen erneut verwenden.

Zum Teilen beide Profilgenerationen kopieren. Manuell kopierte Profile bei
gesperrter Verzeichnisliste ausdrücklich mit ihrem Namen laden. ETLegacy-
HUD-Formate werden nicht importiert.

Weltbezogene Objective-/Verwundetenanzeigen, Multiview/3D-Kameras,
Shoutcaster-Anzeigen und Entwicklerfenster behalten ihre eigene Steuerung.
Der Crosshair-Balken ist unabhängig vom Namen verschiebbar. Scoreboard,
Intermission, Limbo, Connectscreen, Menüs und Zoom-/Zielfernrohr-Overlays bleiben
eigene Ansichten. Weltindikatoren lassen sich nicht vor das HUD verschieben.


### Komponenten und Bildrate

Ein Klick auf den HUD-Namen oder den Pfeil öffnet die Profile. Von 64 Elementen
sind dreizehn neue Anzeigen optional. **Visible** aktiviert Sprint-, Atem- und Ladezustand,
Magazinbalken, Rang, Verstärkung, XP-Gewinn, Interaktionsbalken, Aufwärmtitel,
Porträt, Spawntimer, Interaktionsprozent und Zuschauerstatus. Einige erscheinen nur im passenden Spielzustand.
Ein separat aktivierter Verstärkungstimer ersetzt den Wert in der Rundenuhr.
**Style** bietet je nach Anzeige Einheiten, Gesundheits- und Munitionsfarben,
zweistellige Zeiten, Uhrformat, Maximalgeschwindigkeit, FPS-Einheit, Ping-Präfix und eine Warnung kurz vor dem Respawn.
`hudedit perf` startet und beendet eine Messung der Frames und Millisekunden.
Für Vergleiche Kamera, Karte, Auflösung und FPS-Limit beibehalten.

### Legacy-Austausch

Unter **Profiles** einen Dateinamen wie `Match` eingeben. Die Austauschdatei
liegt in Xmod unter `profiles/<Profil>/huds/legacy_Match.dat`. **Import ETL**
liest Sammlungen der Versionen 5 bis 9. Die HUD-ID beginnt bei 0 und wird mit
+/- eingestellt. Das Ergebnis mit Save sichern. **Export ETL** schreibt ein
einzelnes HUD und schützt vorhandene Austauschdateien vor dem Überschreiben.
Für Legacy 2.86.0 v8 wählen, für neuere Leser v9. Die Xmod-Profile bleiben
getrennt. Vorhandene Legacy-Sammlungen sichern und den Export in einem eigenen
Testprofil als `huds/hud_v8.dat` oder `huds/hud_v9.dat` laden.

Außerhalb des Editors funktionieren `hudprofile import Match 0` und
`hudprofile export Match 8`. Elternprofile werden innerhalb der Datei aufgelöst.
Fehlende Komponenten, modabhängige Stilbits und dynamische Stapel lassen sich
nur teilweise übertragen. Die Konsole meldet die Anzahl zugeordneter Komponenten.
Bei doppelten Feldern der v5-Vorlage gilt der letzte Wert.
**Font** bietet Normal, Schatten, Blinken, Pulsieren, Kontur, Kontur mit Schatten
und starken Schatten. **Bar** steuert Richtung, Abstand, Deckkraft, Farbverlauf und
Kreisanzeige. `hudedit bounds` listet die Rechtecke in virtuellen HUD-Einheiten.

## Offline HUD Studio (English)

Open tools/hud-editor/index.html or HUD-Studio.html from the Windows package.
Select a component, drag to move, use the lower right corner to resize.
The preview uses sample values and approximate dimensions. Background images
stay local. Moving an anchored component gives it an independent screen anchor.

1. Outside the in-game editor, run `/hudprofile webexport Match`.
2. Import `xmod/profiles/<profile>/huds/web_Match.dat` in the browser.
3. Choose a new name, export and copy the file to the same folder.
4. Run `/hudprofile webimport NewName`, then `/hudprofile save NewName` to keep it.

Exchanges contain flattened Xmod snapshots. Existing exchange files are protected
from in-game overwrite. Legacy v8/v9 conversion is available in-game.
Optional popup_2, popup_3 and popup_4 show deaths, objectives/other events and
team/messages respectively. They share the original queue and timing. icon_feed
shows the icons. Caster lists require spectator and shoutcaster status.

## Offline HUD Studio (Deutsch)

Öffne tools/hud-editor/index.html oder HUD-Studio.html aus dem Windows-Paket.
Ziehe Komponenten zum Verschieben und die rechte untere Ecke zum Skalieren.
Die Vorschau nutzt Beispielwerte und angenäherte Maße. Hintergrundbilder
bleiben lokal. Verschieben ersetzt eine Elternbindung durch einen Bildschirmanker.

1. Im Spiel den Editor schließen und `/hudprofile webexport Match` eingeben.
2. Im Browser `xmod/profiles/<Profil>/huds/web_Match.dat` importieren.
3. Neuen Namen wählen, exportieren und die Datei in denselben Ordner kopieren.
4. Mit `/hudprofile webimport Neu` laden und mit `/hudprofile save Neu` behalten.

Der Austausch enthält eine Momentaufnahme ohne Elternprofil. Der Export im Spiel
überschreibt keine Austauschdatei. Legacy v8/v9 lässt sich im Spiel umwandeln.
popup_2 zeigt Todesmeldungen, popup_3 Ziele und sonstige Ereignisse, popup_4
Team- und Textmeldungen. Alle drei nutzen den Verlauf und die Zeiten der
ursprünglichen Meldungen. icon_feed zeigt Symbole. Die Teamlisten erfordern
Zuschauer- und Shoutcaster-Status.

### Browser controls / Browser-Steuerung

- F toggles preview, N simulates messages, L cycles outlines, C switches grids,
  D changes spacing, O toggles fine spacing and A toggles snapping.
- F wechselt die Vorschau, N simuliert Meldungen, L wechselt Umrisse, C das
  Raster und D die Teilung. O aktiviert das Feinraster, A das Einrasten.
- Local profiles are browser-specific. Export a file for backups or transfers.
- Lokale Profile sind browsergebunden. Für Sicherungen oder Transfers eine Datei exportieren.

### ETGAME preview / ETGAME-Vorschau

- Choose Classic or Modern independently of HUD 0/1. The UI selection is preview-only.
  Press R to compare with the original screenshot and F for full screen.
  Gold Rush supports four aspect ratios. Oasis and the spectator scene use 16:9.
  The offline HTML includes the rendered HUD layers. The source page uses a local
  etgame.js asset pack and falls back to placeholders without it. Captured values
  are static. Use Situation or Einzeln zeigen to inspect all 74 layers without editing visibility.
  Conditional samples use staged game states on a 16:9 canvas and adapt to other widths.
  Warmup uses the active game-state graphic and Banner uses the normal BPrint message.
  The original screenshot is a reference for the base scene, not a live simulation.
- Classic oder Modern unabhängig von HUD 0/1 wählen. Die UI-Auswahl gilt nur für die Vorschau.
  R zeigt die Originalaufnahme, F das Vollbild. Gold Rush bietet vier Seitenverhältnisse.
  Oasis und die Zuschaueransicht verwenden 16:9. Die Offline-HTML enthält die gerenderten
  HUD-Ebenen. Die Quellseite verwendet die lokale etgame.js und ohne sie Platzhalter.
  Aufgenommene Werte sind statisch. Situation und Einzeln zeigen bieten alle 74 Ebenen, ohne die Sichtbarkeit im Profil zu ändern.
  Die Zusatzanzeigen wurden in 16:9 mit gesetzten Spielzuständen aufgenommen und an andere Breiten angepasst.
  Warmup verwendet die aktive Spielstatusgrafik und Banner die normale BPrint-Meldung.
  Die Originalaufnahme zeigt die Grundszene.

### Round stats / Statistikbox

Select `round_stats` and choose **Individuell gestalten** in HUD Studio or **Stats** in the game.
Enable rows, edit labels (up to 12 printable ASCII characters excluding `^`), change the order
and select one to five columns. Labels use the main color and numbers use the secondary color.
Sample values only affect the preview. Use Xmod web profiles to preserve these settings.
To rebuild the font tables after changing fonts, run `python tools/hud-editor/pack_stats.py`.

Wähle `round_stats` und dann **Individuell gestalten** im HUD-Studio oder **Stats** im Spiel.
Im Spiel schaltet die linke Schaltfläche einen Wert ein oder aus. Das mittlere Feld ändert
den Text (bis zu 12 druckbare ASCII-Zeichen außer `^`). **UP** verschiebt den Wert nach vorne.
Eine bis fünf Spalten sind möglich. Die Hauptfarbe gilt für Beschriftungen, die Sekundärfarbe
für Zahlen. Testwerte bleiben im Browser. Für den Austausch das Xmod-Webprofil verwenden.

### Health, stamina and charge / Leben, Ausdauer und Ladung

Choose `health_bar`, `stamina_bar` or `charge_bar`. Activate **Bar → Customize Bar**
in the game or **Balken gestalten** in HUD Studio. Choose a direction or ring, segment
count, spacing, warning percentage (0 disables), icon and percentage position. Blend
interpolates between the secondary and main colors as the bar fills. The web preview
percentage is local. The game uses current player values. Use Xmod web profiles for exchange.

Wähle `health_bar`, `stamina_bar` oder `charge_bar`. Im Spiel öffnet **Bar → Customize Bar**
die Gestaltung, im HUD-Studio **Balken gestalten**. Wähle Richtung oder Ring, Segmente,
Abstände, Warnschwelle (0 deaktiviert), Symbol und Prozentposition. Der Farbverlauf
wechselt je nach Füllstand von der Sekundärfarbe zur Hauptfarbe. Der Vorschauwert
bleibt im Browser. Das Spiel verwendet die aktuellen Spielerwerte.

### Visibility / Sichtbarkeit

HUD Studio exports the visibility of all 74 editable components. A sparse web file
without visibility fields keeps the current switches. The game reads client settings
on first launch and applies the switches of a loaded profile. Console changes update
the editor and Apply keeps the session across renderer restarts. Save writes a named
profile. Cancel restores the last applied or saved state. Global HUD switches and
gameplay conditions remain independent.

Das HUD-Studio exportiert die Sichtbarkeit aller 74 bearbeitbaren Komponenten.
Fehlende Sichtbarkeitswerte in älteren Webdateien behalten beim Import die aktuelle
Einstellung. Ohne Profil übernimmt das Spiel die Client-Einstellungen. Beim Laden
gelten die Schalter des Profils. Konsolenänderungen erscheinen im Editor. Apply gilt
für die Sitzung, auch nach einem Renderer-Neustart. Save speichert ein Profil.
Cancel stellt den zuletzt übernommenen oder gespeicherten Stand wieder her.

Shared switches stay enabled while any member is visible. Turning a group off and
on in the console restores its previous selection. Crosshair index 0 is valid,
-1 hides it. Components without a listed switch use the profile directly.

Bei gemeinsamen Schaltern bleibt die Cvar aktiv, solange mindestens ein zugehöriges
Element sichtbar ist. Aus- und Einschalten per Konsole stellt die letzte Auswahl
wieder her. Beim Fadenkreuz ist 0 gültig, -1 blendet es aus. Nicht aufgeführte
Elemente werden direkt im Profil gesteuert. Globale Schalter wie `cg_draw2D` und
Spielbedingungen wie der aktive Spawn-Schutz gelten weiterhin.

| Client Cvar | Components / Komponenten |
| --- | --- |
| `cg_drawCompass` | `compass` |
| `cg_drawFireteamOverlay` | `fireteam` |
| `cg_drawRoundTimer` | `timer` |
| `cg_drawClock` | `clock` |
| `cg_drawSpeed` | `speed` |
| `cg_drawFPS` | `fps` |
| `cg_drawSnapshot` | `snapshot` |
| `cg_drawPing` | `ping` |
| `cg_drawSpawnShieldTimer` | `spawn_shield` |
| `cg_lagometer` | `lagometer` |
| `cg_drawRoundStats` | `round_stats` |
| `cg_teamChatHeight` | `chat` |
| `cg_drawNotifyText` | `notify` |
| `cg_numPopups` | `killfeed`, `popup_2`, `popup_3`, `popup_4`, `icon_feed` |
| `cg_drawKillNotifications` | `kill_notification` |
| `cg_drawCrosshair` | `crosshair` |
| `cg_drawCrosshairNames` | `crosshair_name`, `crosshair_bar` |
| `cg_cursorHints` | `cursor_hint`, `cursor_bar`, `cursor_text` |
| `cg_drawSpreadScale` | `weapon_stability` |
| `cg_artilleryHints` | `artillery_hint` |
| `cg_drawCam` | `missile_camera` |
| `cg_drawReinforcementTime` | `reinforcement` |


## Studio tools · English

- Ctrl-click components, then group, stack or align them. The first selection is the parent. Move the parent to move the group. Detach removes those links. Locks protect positions in this editing session. Hold Alt to bypass edge snapping.
- The ping stack links ping, spawn protection, lagometer and round statistics. A hidden row takes no space. The profile stores the links, not the selection or locks.
- Copy style leaves position and visibility unchanged. The reset menu restores one property. An arc starting at 45° with a 180° sweep ends at 225°.
- In game, **Font** also contains the four state switches. **Style** controls equipment layout, compass marker size and weapon height. **Feed** sets the message limit, icon size, newest line and flag or color options. The client chat buffer still limits the number of lines.
- State filters only hide existing content. They never enable unavailable game data. Studio simulations and format examples stay local. Use the native profile for full fidelity. Check the console for options lost in Legacy exports.

## Werkzeuge · Deutsch

- Mit Strg + Klick mehrere Komponenten auswählen und gruppieren, stapeln oder ausrichten. Die erste Auswahl ist der Anker. Bewege ihn, um die Gruppe zu verschieben. „Lösen“ trennt die Verknüpfungen. Positionssperren gelten für die Sitzung. Alt unterbricht das Einrasten an Kanten.
- Der Ping-Stapel verbindet Ping, Spawn-Schutz, Lagometer und Statistik. Ausgeblendete Zeilen lassen keine Lücke. Das Profil speichert die Verknüpfungen. Auswahl und Sperren bleiben lokal.
- Beim Kopieren des Stils bleiben Position und Sichtbarkeit erhalten. Einzelne Eigenschaften lassen sich zurücksetzen. Ein Bogen mit Start 45° und Länge 180° endet bei 225°.
- Im Spiel stehen unter **Font** auch die vier Spielzustände. Unter **Style** findest du Ausrüstung, Kompassmarker und Waffenhöhe. Unter **Feed** stellst du Zeilenlimit, Symbolgröße, Reihenfolge und Flaggen oder Teamfarben ein. Der Chatpuffer begrenzt die Zeilenzahl weiterhin.
- Zustandsfilter blenden nur vorhandene Inhalte aus. Testwerte und Formatbeispiele bleiben im Studio. Das native Profil behält alle Einstellungen. Die Konsole meldet beim Legacy-Export, welche Optionen entfallen.

## In-game tools · English

Select a component and open **Tools**. Ctrl-click additional entries in the list or canvas. The first entry anchors the group. Group keeps relative positions, Stack links each row to its predecessor and Detach removes those links. Use the alignment buttons or Distribute Y for equal gaps. Ping stack links ping, spawn shield, lagometer and statistics. Lock protects the position during editing. Edges snaps to neighboring elements unless Alt is held. Copy style and Paste style leave the destination position intact. Cycle the field next to Paste style and use Reset field to restore that property. Clear group clears the selection without detaching components.

Select **Compass** to toggle the ring, rotating dial and outer markers separately. Size 0 uses distance scaling. Radius covers 40–100% and Zoom scales the usual minimap zoom by 50–200%. Hold Shift when clicking radius or zoom to decrease it. The expanded command map retains its own settings. The Web Studio shows a captured reference for the dynamic map.

## Werkzeuge im Spiel · Deutsch

Komponente auswählen und **Tools** öffnen. Mit Strg + Klick weitere Einträge auf der Fläche oder in der Liste auswählen. Die erste Auswahl ist der Anker. Group erhält relative Positionen, Stack verbindet aufeinanderfolgende Zeilen und Detach löst die Verknüpfungen. Distribute Y stellt gleiche vertikale Abstände her. Ping stack verbindet Ping, Spawn-Schutz, Lagometer und Statistik. Lock sperrt die Position während der Bearbeitung. Edges rastet an benachbarten Kanten ein, Alt unterbricht das Einrasten. Copy style und Paste style lassen die Zielposition unverändert. Neben Paste style die Eigenschaft wählen und mit Reset field zurücksetzen. Clear group leert nur die Auswahl.

Unter **Compass** lassen sich Ring, Drehscheibe und äußere Marker einzeln schalten. Größe 0 skaliert nach Entfernung. Radius reicht von 40 bis 100 %, Zoom von 50 bis 200 % des üblichen Minikartenzooms. Mit Umschalt + Klick sinken die Werte. Die große Commandmap behält ihre Einstellungen. Das Web-Studio zeigt für die dynamische Karte eine Referenzaufnahme.

## Component reference / Komponentenübersicht

All 74 editable components store visibility, state filters, position, anchors, scale, colors and alignment. The renderer determines which elements exist in each game state. Entries marked Capture use ETGAME reference images. Format samples illustrate options separately.

Alle 74 Komponenten speichern Sichtbarkeit, Zustandsfilter, Position, Anker, Skalierung, Farben und Ausrichtung. Das Spiel entscheidet, wann eine Anzeige verfügbar ist. Capture bezeichnet eine ETGAME-Aufnahme. Formatbeispiele zeigen einzelne Optionen separat.

| ID | Type / Typ | Additional options / Zusatzoptionen | Web |
|---|---|---|---|
| `ammo` | Text | Text style, Style flags | Capture + sample |
| `artillery_hint` | Text | Text style | Capture |
| `banner` | Text | Text style | Capture |
| `breath_bar` | Bar | Bar flags, arc | Capture |
| `breath_text` | Text | Text style, Style flags | Capture + sample |
| `center` | Text | Text style | Capture |
| `charge_bar` | Bar | Bar flags, arc, Segments, gap, threshold, direction, value, icon | Gauge |
| `charge_text` | Text | Text style, Style flags | Capture + sample |
| `chat` | Feed | Text style, Lines, order, icon size, team indicators | Capture + sample |
| `clip_bar` | Bar | Bar flags, arc, Style flags | Capture + sample |
| `clock` | Text | Text style, Style flags | Capture + sample |
| `compass` | Panel | Marker size, radius, ring, dial, markers, zoom | Capture |
| `crosshair` | Icon | — | Capture |
| `crosshair_bar` | Bar | Bar flags, arc | Capture |
| `crosshair_name` | Text | Text style | Capture |
| `cursor_bar` | Bar | Bar flags, arc | Capture |
| `cursor_hint` | Panel | Text style | Capture |
| `cursor_text` | Text | Text style, Style flags | Capture + sample |
| `deathmatch` | Panel | Text style | Capture |
| `demo` | Panel | Text style | Capture |
| `disconnect` | Icon | — | Capture |
| `equipment` | Icon | Symbol size, Gap, vertical, reverse | Slots |
| `fireteam` | Panel | Text style | Capture |
| `follow` | Text | Text style | Capture |
| `fps` | Text | Text style, Style flags | Capture + sample |
| `health` | Text | Text style, Style flags | Capture + sample |
| `health_bar` | Bar | Bar flags, arc, Segments, gap, threshold, direction, value, icon | Gauge |
| `hud_head` | Icon | — | Capture |
| `icon_feed` | Feed | Text style | Capture |
| `kill_notification` | Feed | Text style | Capture |
| `killfeed` | Feed | Text style, Lines, order, icon size, team indicators, Duration, hold, fade | Capture + sample |
| `lagometer` | Panel | Text style | Capture |
| `limbo_hint` | Text | Text style | Capture |
| `lives` | Icon | — | Capture |
| `missile_camera` | Panel | Text style | Capture |
| `no_shoot` | Icon | — | Capture |
| `notify` | Feed | Text style | Capture |
| `objective_status` | Icon | — | Capture |
| `objective_text` | Text | Text style | Capture |
| `pickup_feed` | Feed | Text style, Duration, hold, fade | Capture |
| `ping` | Text | Text style, Style flags | Capture + sample |
| `player_stats` | Text | Text style | Capture |
| `popup_2` | Feed | Text style, Lines, order, icon size, team indicators | Capture + sample |
| `popup_3` | Feed | Text style, Lines, order, icon size, team indicators | Capture + sample |
| `popup_4` | Feed | Text style, Lines, order, icon size, team indicators | Capture + sample |
| `powerups` | Icon | — | Capture |
| `priority_center` | Text | Text style | Capture |
| `rank_text` | Text | Text style | Capture |
| `reinforcement` | Text | Text style, Style flags | Capture + sample |
| `round_stats` | Panel | Text style, Fields, labels, order, columns, spacing, font | Grid |
| `sc_allies` | Panel | Text style | Capture |
| `sc_allies_name` | Text | Text style | Capture |
| `sc_axis` | Panel | Text style | Capture |
| `sc_axis_name` | Text | Text style | Capture |
| `skills` | Panel | Text style | Capture |
| `snapshot` | Text | Text style | Capture |
| `spawn_shield` | Panel | Text style | Capture |
| `spawn_timer` | Text | Text style, Style flags | Capture + sample |
| `spectator` | Text | Text style | Capture |
| `spectator_hint` | Text | Text style | Capture |
| `spectator_status` | Text | Text style | Capture |
| `speed` | Text | Text style, Style flags | Capture + sample |
| `spree` | Feed | Text style | Capture |
| `sprint_text` | Text | Text style, Style flags | Capture + sample |
| `stamina_bar` | Bar | Bar flags, arc, Segments, gap, threshold, direction, value, icon | Gauge |
| `timer` | Text | Text style | Capture |
| `vote` | Text | Text style | Capture |
| `warmup` | Text | Text style | Capture |
| `warmup_title` | Text | Text style | Capture |
| `weapon_heat` | Bar | Bar flags, arc | Capture |
| `weapon_icon` | Icon | Symbol size | Capture |
| `weapon_stability` | Bar | Bar flags, arc | Capture |
| `xp` | Text | Text style, Style flags | Capture + sample |
| `xp_gain` | Text | Text style | Capture |
