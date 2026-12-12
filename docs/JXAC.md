# JXAC - Jays XMod AntiCheat

JXAC 1.2.1 is included in Xmod 2.0.5. It uses local server rules and the updated
Xmod client module. File, memory and renderer checks do not contact a masterserver
or a third-party service.

## Local MD5 denylist

Place the supplied file at `xmod/jxac/jxac_md5.cfg`, **outside the PK3**. It is
included as a loose file in the release ZIP. Each entry contains an MD5 checksum
and an optional description:

```text
# MD5                              Description
23491cb48e0382a788ebbfe072b661f4 n7et20.dll
1b2bdf641d0f357884b2bc0de89c42bf ETnCHook.dll
```

A native client enumerates modules loaded into the game process and hashes their
files. The server compares the MD5 against its own list. Renaming a DLL does not
avoid a match: its filename is informational. Ordinary files elsewhere on the
computer and unrelated processes are not scanned. Only hashes and the module's
basename are reported, never the complete local path.

A match is logged as `GAMEHACK` in `xmod/jxac/jxac.log` and notifies admins.
The server first requests a screenshot, then permanently bans the player when
`jxac_autoBan 1` is set, or kicks when it is `0`. Disabling `jxac_autoKick` does
not suppress this confirmed-cheat response. See [Confirmed cheat responses](#confirmed-cheat-responses).

Enable the feature in `xmod.cfg`:

```cfg
set jxac_enable "1"
set jxac_moduleScan "1"
set jxac_md5File "jxac/jxac_md5.cfg"
```

The supplied list contains fingerprints from the supplied `CHEAT DLL` records
and the two locally provided samples. Player names, GUIDs and IP addresses are
not included. These are exact file fingerprints, not a claim that every version
of a named cheat is covered.

### Editing and reloading

- Use one 32-digit hexadecimal MD5 per line. Uppercase and lowercase both work.
- Descriptions are optional (up to 127 bytes). `#` and `//` start comments.
- UTF-8 BOM, Windows line endings, blank lines and duplicate hashes are accepted.
- Limits: 1 MiB, 8192 distinct hashes and 512 bytes per line.
- A malformed or missing file preserves the previous active list and reports the
  error in the server console. A valid empty file clears the list.

After editing, run `!jxac_reload` in admin chat, the server console or through
`/rcon !jxac_reload`. It also reloads forced cvars, cheat cvar rules and legacy
signatures. Cached MD5 reports from currently connected clients are rechecked
immediately; new modules are checked during subsequent client scans. Errors in
other rule files are reported separately in the server console.

The command uses the normal admin permission `jxac_reload`, help and audit log.
For example, an owner can grant it to level 10:

```text
!levedit 10 -acl +jxac_reload
```

### Scan timing and compatibility

Both **qagame and cgame must be updated**. Replacing only the server DLL/SO does
not add MD5 reporting to older clients. Use `!jxac_status` to see active rules and
whether a client has supplied MD5 reports; no reports is not proof of a clean
client.

Scans start after connection and repeat after approximately 30 seconds. Hashing
is incremental, with a byte/time budget per frame. Files that change during a
scan, cannot be read or are only partly read produce no usable fingerprint.
Module reports and screenshot fallback share the existing limit of two reliable
commands per 125 ms, so a busy scan does not flood chat's command queue.

Map changes, disconnects, `vid_restart` and feature toggles reset stale scan state.
No penalties are imposed merely because a platform cannot enumerate native
modules.

| Client platform | Loaded file scanning |
| --- | --- |
| Windows x86 / x64 | Native module enumeration and Unicode file paths |
| Linux | Executable file mappings in `/proc/self/maps` |
| macOS | Native dyld image enumeration |
| FreeBSD / NetBSD | Loaded images from the native dynamic loader |
| Browser / WASM | Unavailable: the browser cannot enumerate native OS modules |

The server can evaluate MD5 reports independently of its own operating system.
A Windows cheat fingerprint has no effect on a different Linux or macOS binary
unless its file MD5 also matches a listed entry.

The file scanner hashes loaded files. Changed cheat builds and memory-only
injections are outside the guarantee of an exact MD5 list; the separate Windows
memory check below addresses one specific family. Neither check provides trusted
attestation of a client that can modify the anticheat itself. This is not a
complete copy of Nitmod's anticheat service.

## Windows memory fingerprints

With `jxac_enable 1` and `jxac_moduleScan 1`, updated Windows x86/x64 clients
also inspect committed, readable memory in allocations containing executable
pages in **their own game process**. This includes eligible allocations absent
from the normal loaded-DLL list and does not depend on PE headers or filenames.
For 32-bit games where Windows confirms that DEP is disabled, private read-only
code pages are also eligible when the same allocation has read/write data pages.
Ordinary read/write buffers do not qualify as code. Unknown DEP state, enabled
DEP and 64-bit clients retain the executable-page requirement. The scanner does
not change DEP or any page permissions.
No other process, arbitrary disk folder or masterserver is accessed. Only a
fixed rule identifier and scan state reach the connected server; no memory
contents, addresses or local paths are uploaded.

The initial rule, `cchook_tables_v1`, requires **two complete, distinct engine
offset tables and a specific executable instruction sequence in the same
allocation**. It is derived from CCHookReloaded commit
[`a353dc19`](https://github.com/Ch40zz/CCHookReloaded/tree/a353dc19aaac8edca4e3381c6e16dda7d2bc3971),
specifically `CCHookReloaded/offsets.h` and `CCHookReloaded/RetSpoof.asm`.
The same three patterns were verified in the supplied 1.4.0 x86 DLL (MD5
`9564691ac5d9f99e19619dfbe95e2cbd`) and its loaded allocation in a running ET
process. This does not guarantee coverage of every compiled or modified build.
The rule has no generic keyword,
process-name, jump-opcode or unknown-overlay trigger. Its evidence is re-read
before reporting; unreadable or disappearing memory never counts as a hit.

Scanning uses at most 256 KiB and 64 memory queries per frame, with a soft
two-millisecond time budget. Passes repeat 30 seconds after completion. Windows
memory calls can themselves take longer than the soft budget. Guard pages are
skipped, no pattern is assembled across protection-region boundaries, and an
allocation with more than 256 readable regions is skipped with a partial result.
The scanner excludes its own module and scratch buffer. Map/client restarts and
feature toggles clear stale matches and pending reports. Memory reports share
the existing reliable-command budget with module reports and screenshots.

`!jxac_status` displays the client's reported state:

| State | Meaning |
| --- | --- |
| `not reported` | No current memory-scanner report received |
| `scanning` | A supported scan is running |
| `complete` | The eligible readable regions were examined |
| `partial` | A read, enumeration, allocation or range-limit failure prevented a full pass |
| `unsupported` | This client platform does not implement this memory scanner |

Linux, macOS and WASM clients currently report `unsupported` for **memory**
scanning; their other supported checks remain available. Servers on any platform
can evaluate the fixed rule IDs. A heartbeat or a completed scan is never shown
as proof of a clean client, and unsupported/partial scans alone never cause kicks.
A recognized memory hit follows the same screenshot-first `GAMEHACK` response
and local log path as MD5: permanent ban with `jxac_autoBan 1`, otherwise kick.

Memory rules are compiled into the client, not remotely supplied memory-search
instructions. Changing them requires an updated cgame and a server that knows
the rule ID; `!jxac_reload` only reloads the existing local configuration files.
File hashes remain editable in `jxac_md5.cfg` without rebuilding.

Validation includes harmless fingerprint fixtures, negative comparisons and the
supplied 1.4.0 DLL read as data. Read-only inspection of the user's running x86
game confirmed that DEP was off and the matching code page was read-only; the
previous executable-page filter skipped it. The automated fixtures do not execute
loader or cheat code. In a separate x86 test process with OS-confirmed DEP disabled, the
updated scanner detected the actual DLL's sections stored on read-only/read-write
pages and queued exactly one `jxac_memory_hit cchook_tables_v1` report.

A local live test on 2026-10-01 then used the user's already-running CCHookReloaded
1.4.0 in ET 2.60b for Windows x86 against an isolated dedicated server. With the
updated cgame loaded, enabling scanning produced an actual `GAMEHACK` disconnect
and a server log naming `cchook_tables_v1`. The ordinary control client completed
its scan without a violation. This validates the tested sample and environment,
not every modified cheat or client platform.

If `!jxac_status` still displays `CLEAN`, the old server status implementation is
running: it marked connected clients clean without performing these checks.
Replace the server's matching `qagame` module and restart the server as well as
updating the client PK3. The old server does not handle the new memory reports;
replacing the PK3 or running `!jxac_reload` alone cannot update its code.

## Renderer checks derived from Nitmod

With `jxac_enable`, `jxac_antiTamper` and `jxac_checkWallhack` enabled, the client
checks whether renderer submission changes a player entity's flags or introduces
an unexpected depth-hack flag on a player's head. Legitimate first-person weapon
rendering and powerup effects are excluded; checks are suppressed during demo
playback and loading. Detection queues one `GAMEHACK` report for the next client
frame rather than sending commands from inside the renderer.

```cfg
set jxac_antiTamper "1"
set jxac_checkWallhack "1"
```

These checks also reset after client restarts. The old dormant debugger and
global process-name probes are removed. An ordinary export jump, overlay or
running developer tool alone is not classified as a cheat. Nitmod's external
masterserver, ban service and generic process/memory keyword heuristics are not
included.

## Windows screenshots

JXAC 1.2.1 copies the displayed framebuffer into a temporary OpenGL texture and
reads that texture back. It does not call `glReadPixels` on Windows: the supplied
CCHookReloaded 1.4.0 hooks that function to redraw five frames with its overlays
hidden. This avoids that specific screenshot-cleaning path without modifying
hooks or capturing other applications. The capture restores the renderer's GL
state, checks dimensions, and limits the temporary RGB buffer to 64 MiB.

If rendering reenters JXAC during capture, the image is discarded. The updated
server logs `Screenshot unavailable: reentrant capture (unverified)` and informs
admins; that condition alone does not cause a violation, kick or later screenshot
timeout. Confirmed memory hits take priority over screenshot uploads within the
same reliable-command budget. An apparently normal screenshot is not proof of a
clean client: modified clients can still manipulate their own capture/reporting.
The same local live test received screenshots that retained the visible CCHook
overlay. The captured image confirms that this sample's screenshot-cleaning path
did not remove that overlay; it does not guarantee detection of every wallhack.

## Confirmed cheat responses

Confirmed MD5, memory and renderer `GAMEHACK` detections start a screenshot
attempt immediately, or reuse an upload already in progress. The server waits
until the screenshot is saved or capture/transfer
fails before applying the sanction. Waiting is limited to 30 seconds without
progress and 180 seconds overall; withholding an upload cannot postpone the
sanction indefinitely.

| Setting | Response after the screenshot attempt |
| --- | --- |
| `jxac_autoBan 1` | Permanent ban through the normal SQLite admin ban system, then disconnect |
| `jxac_autoBan 0` (default) | GAMEHACK kick, including when `jxac_autoKick 0` |

For permanent bans, enable:

```cfg
set jxac_autoBan "1"
```

The pending response records the player's identity at detection time. A
disconnect or map change during the upload does not cancel a pending ban, and
a reused client slot cannot transfer that sanction to another player.
Screenshots use the configured `jxac_screenshotPath`; the default is
`jxac/screenshots/`.

Saving a permanent ban requires an authenticated player identity and a writable
SQLite database. If either is unavailable or saving fails, JXAC explicitly logs
that the ban was not saved and kicks the connected player instead.

A failed, missing or unverified screenshot is **not a cheat finding**. It also
does not invalidate an already confirmed detection: the pending sanction still
applies. A normal-looking image is not proof that a client is clean.

Legacy SHA1 signatures and cheat-cvar rules retain their explicit `kick`, `ban`,
`log` or `none` action. Their kick/ban actions also attempt a screenshot before
enforcement; `jxac_autoBan` does not turn an explicit log/none rule into a ban.

Other tamper, wallhack and checksum violations also attempt a screenshot
before a configured automatic kick or ban. With both `jxac_autoBan 0` and
`jxac_autoKick 0`, those violations remain log-only; GAMEHACK is the exception
described above. Heartbeat and screenshot-transport failures alone never create
permanent cheat bans. They may still cause a kick when automatic enforcement is
enabled. A transport failure does not cancel an already pending sanction for a
separate confirmed cheat detection.

## Other configuration files

| Setting | Default file | Purpose |
| --- | --- | --- |
| `jxac_forceCvarFile` | `jxac/jxac_forcecvar.cfg` | Forced values or allowed ranges |
| `jxac_cvarFile` | `jxac/jxac_cvars.cfg` | Optional numeric fallback corrections, one `name,expected,tolerance` per line |
| `jxac_cheatCvarFile` | `jxac/jxac_cvarscan.cfg` | Known cheat cvar rules |
| `jxac_cheatDbFile` | `jxac/jxac_cheats.cfg` | Legacy module/name signature rules |
| `jxac_cheatFile` | `jxac/jxac_cheats.cfg` | Older name for the signature path, used while `jxac_cheatDbFile` has its default value |
| `jxac_md5File` | `jxac/jxac_md5.cfg` | MD5 denylist with screenshot-first GAMEHACK responses |

Forced rules use `forcecvar name value`, `sv_cvar name EQ value`, or
`sv_cvar name IN minimum maximum`. Updated clients enforce them continuously
and restore them after `vid_restart`. Corrections display the cvar name and its
old/new values to the player; a settings mismatch does not trigger a kick or ban.
Latched renderer settings take effect at the next `vid_restart`.

Built-in cvar monitoring tolerates empty replies for engine cvars unavailable in
some ET Legacy builds. Explicit forced-cvar rules take precedence over built-in
defaults and still correct missing or invalid values. Fallback numeric rules use
`r_znear 3`, `cg_shadows` in 0–1, `r_picmip` in 0–2,
`r_mapoverbrightbits` in 2–3 and `r_intensity` in 0.5–1.5. With `jxac_checkCvars 1`,
out-of-range, non-finite or malformed values are corrected using the same client
rules instead of being treated as cheat evidence. This also applies to built-in
restrictions such as `r_fullbright 0`. Known cheat-cvar signatures in
`jxac/jxac_cvarscan.cfg` retain their configured actions. ET's near-plane value
is documented in the [original renderer source](https://github.com/id-Software/Enemy-Territory/blob/master/src/renderer/tr_init.c#L940).

An entry such as `cg_fov,100,10` accepts 90 through 110 inclusive. Explicit
forcecvar rules take precedence over numeric fallback entries. Fallback entries
override the built-in range of the same name. Disabling `jxac_checkCvars`
clears distributed fallback restrictions and keeps explicit forcecvar rules active.

Legacy signatures keep their existing SHA1 representation and configured
`log`, `none`, `kick` or `ban` action. MD5 belongs in `jxac_md5.cfg`; do not paste it into
the legacy SHA1 field. The legacy representation is retained for compatibility
and is not interchangeable with a standard external SHA1 utility.

### Optional cvar presence scan

Set `jxac_cvarScan 1` and add a line such as `example_marker,log` to
`jxac_cheatCvarFile`. Run `!jxac_reload` after editing. The updated cgame
reports whether the requested cvar has a nonempty value. A client without
this capability can stay connected. After ten seconds without a matching
response, the server schedules a new cycle.

| Setting | Default | Effect per player |
| --- | ---: | --- |
| `jxac_cvarScanWait` | 10000 ms | Wait before the first rule after entering the game, enabling the scan or reloading a valid rule list |
| `jxac_cvarScanDelay` | 750 ms | Wait after a reply before requesting the next rule |
| `jxac_cvarScanInterval` | 300000 ms | Wait after the end of a cycle before starting the next one |
| `jxac_cvarScanMaxWarnings` | 1 | Warnings shared by all explicit kick/ban rules during one connection. At 1, the first match warns and the next match triggers the configured action. At 0, the first match triggers it. |

Rules with action `log` record the match immediately. Rules with action
`none` ignore it. Reloading retains the connection's warning count and discards
pending replies from the previous rules. Names covered by a forced or numeric
correction rule are excluded from presence sanctions.

`jxac_checkSpeedhack` is reserved for compatibility. Xmod currently ships
no speed detector controlled by this switch.

## Admin commands and logs

| Command | Purpose |
| --- | --- |
| `!jxac_reload` | Reload local rules and recheck cached MD5 reports |
| `!jxac_status [player]` | Display JXAC activity, active MD5 rules, modules and reported memory scan state |
| `!ss <player> [quality]` | Request a player's screenshot |
| `!jxac_screenshotall [quality]` | Request screenshots from connected players |

Each command uses its own normal admin permission. Standard `!kick` and `!ban`
remain available for manual moderation. Relative log paths are resolved below
`fs_homepath/fs_game`; the default is `jxac/jxac.log`. Screenshot storage defaults
to `jxac/screenshots/`. `jxac_screenshotQuality` sets the default quality
for manual and automatic evidence requests (1–100, default 85). An explicit
quality in an admin command overrides it for that request.

Screenshot requests, heartbeats and reports communicate with the game server.
Screenshot transport can use the server TCP endpoint, with reliable-command
fallback. Fallback chunks are at most 127 bytes (254 hexadecimal characters),
within the engine's individual-argument limit, and share the bulk traffic budget
with module reports.

## Deutsch: MD5-Liste verwalten

Die Liste liegt als lose Datei unter `xmod/jxac/jxac_md5.cfg`, außerhalb der PK3.
Pro Zeile eine MD5-Summe und optional eine Bezeichnung eintragen. Ein Treffer
gegen ein geladenes Spielmodul wird als **GAMEHACK** protokolliert. Zuerst wird
ein Screenshot angefordert, danach folgt bei `jxac_autoBan 1` ein permanenter
Bann, sonst ein Kick. `jxac_autoKick 0` unterdrückt diese Reaktion nicht.
Der Dateiname ist für den Treffer unerheblich.

`jxac_enable 1` und `jxac_moduleScan 1` aktivieren die Prüfung.
Mit `!jxac_reload` werden die Regeln ohne Mapwechsel neu geladen und bereits
vorliegende Modulmeldungen erneut geprüft. Der Befehl benötigt das gleichnamige
Adminrecht und funktioniert auch in der Serverkonsole oder per Rcon.
Fehlerhafte oder fehlende Dateien behalten die vorherige Liste bei; eine gültige
leere Datei leert sie. Fehler stehen in der Serverkonsole.

Server- **und** Clientmodul müssen aktualisiert sein. `!jxac_status` zeigt, ob
MD5-Meldungen eingegangen sind. Browser-/WASM-Clients können keine nativen DLLs
auslesen; fehlende Meldungen gelten deshalb weder als Cheatnachweis noch als
Bestätigung eines sauberen Clients. Es gibt keine Masterserver-Abfrage.

Die ergänzten Renderprüfungen nach Nitmod-Vorbild erkennen bestimmte Änderungen
an Spieler-Renderflags. Eine exakte MD5-Liste deckt nur die enthaltenen
Dateiversionen ab; sie ersetzt keine vollständige Prüfung des Prozessspeichers
und kann falsche Angaben eines manipulierten Clients nicht ausschließen.

## Deutsch: Speicherprüfung

Windows-Clients mit 32 oder 64 Bit prüfen zusätzlich passende Speicherbereiche
des eigenen Spielprozesses. Die Regel `cchook_tables_v1` verlangt zwei vollständige
CCHook-Offsettabellen und eine bestimmte ausführbare Befehlsfolge im selben
Speicherblock. Dadurch können auch passende, nicht in der DLL-Liste registrierte
Abbilder erkannt werden. Ein unbekannter Hook, ein Overlay oder ein einzelnes
Merkmal reicht nicht aus. Treffer werden nochmals gelesen und führen zu einem
GAMEHACK-Logeintrag mit Screenshotversuch vor der Sanktion: permanenter Bann bei
`jxac_autoBan 1`, andernfalls Kick.

Bestätigt Windows bei einem 32-Bit-Spiel, dass DEP deaktiviert ist, werden auch
private Nur-Lese-Codebereiche mit einem Schreib-/Lesebereich im selben
Speicherblock geprüft. Normale Schreib-/Lesepuffer zählen nicht als Code. Bei
aktivem oder unbekanntem DEP sowie bei 64-Bit-Clients bleibt die Anforderung an
ausführbare Speicherseiten bestehen. DEP und Seitenschutz werden nicht verändert.

Aktivierung: `jxac_enable 1` und `jxac_moduleScan 1`. Es werden nur feste
Regelkennungen und der Prüfstatus übertragen, keine Speicherinhalte, Adressen
oder vollständigen Dateipfade. Die Prüfung läuft in begrenzten Schritten pro
Frame und wird bei Neustarts oder Abschalten zurückgesetzt. Sie benötigt keine
Administratorrechte und keinen Masterserver.

`!jxac_status` zeigt `not reported`, `scanning`, `complete`, `partial` oder
`unsupported`. Linux, macOS und WASM unterstützen diese zusätzliche
Speicherprüfung derzeit nicht; ihre übrigen verfügbaren Prüfungen bleiben aktiv.
Der Server kann die Meldungen unabhängig von seinem Betriebssystem verarbeiten.
Fehlende oder unvollständige Prüfungen gelten weder als Cheatnachweis noch als
Bestätigung eines sauberen Clients.

Alle drei Merkmale wurden zusätzlich in der bereitgestellten x86-DLL von
CCHookReloaded 1.4.0 und ihrem Speicherblock im laufenden Spiel bestätigt.
Die rein lesende Prüfung zeigte deaktiviertes DEP und Nur-Lese-Code; daran
scheiterte der bisherige Filter. Tests lesen die DLL nur als Daten, ohne Loader
oder Cheatcode auszuführen. In einem separaten x86-Testprozess mit vom System
bestätigtem deaktiviertem DEP erkannte der Scanner die echten DLL-Sektionen auf
Nur-Lese-/Schreib-Lese-Seiten und erzeugte genau eine passende Treffermeldung.
Der lokale Live-Test am 01.10.2026 mit dem bereits laufenden CCHookReloaded 1.4.0
unter ET 2.60b für Windows x86 bestätigte anschließend den tatsächlichen
GAMEHACK-Kick samt Serverlog für `cchook_tables_v1`. Der normale Kontrollclient
blieb ohne Verstoß. Das bestätigt dieses Sample und diese Testumgebung;
veränderte Varianten und manipulierte Clientmeldungen bleiben Grenzen der Prüfung.

Zeigt `!jxac_status` noch `CLEAN`, läuft die alte Serverimplementierung, die
Clients ohne diese Prüfung als sauber markierte. Neben der Client-PK3 muss auch
das passende `qagame`-Servermodul ersetzt und der Server neu gestartet werden.
Die alte Version verarbeitet die neuen Speichermeldungen nicht; eine neue PK3
oder `!jxac_reload` allein aktualisiert den Servercode nicht.

## Deutsch: Windows-Screenshots

JXAC 1.2.1 kopiert das angezeigte Bild zunächst in eine temporäre OpenGL-Textur
und liest diese aus. Der Windows-Pfad verwendet kein `glReadPixels`, das die
bereitgestellte CCHookReloaded-Version 1.4.0 zum Bereinigen von Screenshots
manipuliert. Andere Anwendungen werden nicht aufgenommen, Hooks nicht verändert.
Der Renderzustand wird wiederhergestellt; Größenprüfungen begrenzen den
temporären RGB-Puffer auf 64 MiB.

Wird JXAC während einer Aufnahme durch erneutes Rendern aufgerufen, wird das Bild
verworfen und auf dem aktualisierten Server ausdrücklich als ungeprüft gemeldet.
Allein daraus entsteht weder ein Verstoß noch ein Kick oder späterer
Screenshot-Timeout. Bestätigte Speichertreffer haben innerhalb des bestehenden
Sendebudgets Vorrang vor Bilduploads. Ein unauffälliger Screenshot beweist keinen
sauberen Client; manipulierte Clients können weiterhin Bilder und Meldungen
beeinflussen.
Im selben lokalen Live-Test blieb das sichtbare CCHook-Overlay auf den
übertragenen Screenshots erhalten. Die Bereinigung dieses Samples entfernte es
also nicht mehr; daraus folgt keine Garantie für sämtliche Wallhacks.

## Deutsch: Reaktion auf bestätigte Cheatfunde

Bestätigte `GAMEHACK`-Treffer aus MD5-, Speicher- oder Renderprüfungen starten
sofort einen Screenshotversuch oder verwenden einen bereits laufenden Upload.
Die Sanktion folgt, sobald das Bild gespeichert
wurde oder Aufnahme beziehungsweise Übertragung scheitern. Nach 30 Sekunden
ohne Fortschritt oder spätestens 180 Sekunden insgesamt endet das Warten.
Ein verweigerter Upload kann die Sanktion daher nicht unbegrenzt verzögern.

| Einstellung | Reaktion nach dem Screenshotversuch |
| --- | --- |
| `jxac_autoBan 1` | Permanenter Bann im normalen SQLite-Adminsystem, danach Verbindung trennen |
| `jxac_autoBan 0` (Standard) | GAMEHACK-Kick, auch bei `jxac_autoKick 0` |

Permanente Sperren aktivieren:

```cfg
set jxac_autoBan "1"
```

Die ausstehende Sanktion verwendet die beim Treffer festgehaltene
Spieleridentität. Ein Disconnect oder Mapwechsel während des Uploads hebt einen
ausstehenden Bann nicht auf; ein neu belegter Clientslot überträgt die Sanktion
nicht auf einen anderen Spieler. Bilder werden unter `jxac_screenshotPath`
gespeichert, standardmäßig `jxac/screenshots/`.

Ein permanenter Bann benötigt eine authentifizierte Spieleridentität und eine
beschreibbare SQLite-Datenbank. Fehlt eine Voraussetzung oder scheitert das
Speichern, protokolliert JXAC ausdrücklich, dass kein Bann gespeichert wurde,
und kickt stattdessen den verbundenen Spieler.

Ein fehlgeschlagener, fehlender oder ungeprüfter Screenshot ist **kein
Cheatnachweis**. Ein bereits bestätigter Fund bleibt trotzdem gültig und wird
sanktioniert. Auch ein unauffälliges Bild beweist keinen sauberen Client.

Alte SHA1-Signaturen und Cheat-Cvar-Regeln behalten ihre ausdrücklich
konfigurierte Aktion `kick`, `ban`, `log` oder `none`. Vor ihren Kick-/Ban-Aktionen
wird ebenfalls ein Screenshot versucht; `jxac_autoBan` macht aus einer
Log-/None-Regel keinen Bann.

Auch bei anderen Manipulations-, Wallhack- und Prüfsummenverstößen wird
vor einem konfigurierten automatischen Kick oder Bann ein Screenshot versucht.
Mit `jxac_autoBan 0` und `jxac_autoKick 0` werden diese Verstöße nur protokolliert;
GAMEHACK ist die oben beschriebene Ausnahme. Heartbeat- und
Screenshot-Übertragungsfehler allein erzeugen niemals permanente Cheatsperren.
Bei aktivierter automatischer Durchsetzung können sie weiterhin einen Kick
auslösen. Ein Übertragungsfehler hebt eine bereits ausstehende Sanktion für
einen getrennten bestätigten Cheatfund nicht auf.

Forcecvar-Abweichungen und eingebaute Cvar-Grenzen werden automatisch korrigiert,
ohne Kick oder Bann. Der Spieler sieht Cvar sowie alten und neuen Wert;
vorgemerkte Rendererwerte werden beim nächsten `vid_restart` wirksam.
`jxac_checkCvars 0` entfernt bereits übertragene Standardgrenzen, während
ausdrückliche Regeln aus der Forcecvar-Konfiguration aktiv bleiben.

`jxac_cvarFile` liest zusätzliche numerische Grenzen aus `jxac/jxac_cvars.cfg`.
Eine Zeile wie `cg_fov,100,10` erlaubt 90 bis 110 einschließlich. Explizite
Forcecvar-Regeln haben Vorrang. `jxac_cheatFile` dient als älterer Name für die
Signaturdatei, solange `jxac_cheatDbFile` auf dem Standardpfad steht.

Bei aktivem `jxac_cvarScan` steuert `jxac_cvarScanWait` die Wartezeit bis zur
ersten Abfrage (10000 ms), `jxac_cvarScanDelay` den Abstand nach einer Antwort
(750 ms) und `jxac_cvarScanInterval` die Pause zwischen Durchläufen (300000 ms).
Der aktualisierte Client meldet nur, ob die angefragte Cvar einen Wert hat.
Fehlt die Antwort, endet der Durchlauf nach zehn Sekunden ohne Sanktion.
`jxac_cvarScanMaxWarnings 1` warnt beim ersten Treffer einer Kick-/Bann-Regel
und führt beim nächsten Treffer die zugehörige Aktion aus. 0 wirkt sofort.
Der Zähler gilt pro Verbindung, auch nach `!jxac_reload`. Regeln mit `log`
oder `none` verbrauchen keine Warnung. Normale Korrekturregeln haben Vorrang.

`!ss <Spieler> [Qualität]` und `!jxac_screenshotall [Qualität]` verwenden wie
automatische Beweisbilder `jxac_screenshotQuality` (1–100, Standard 85).
Ein Qualitätsargument gilt nur für die jeweilige Anforderung.
