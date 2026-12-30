# Server setup / Server einrichten

## English

### Install the release

Copy the Xmod PK3 and the server module matching your engine's operating system
and architecture into its `xmod` mod directory. Use the loose `server.cfg`,
`xmod.cfg`, `server-private.cfg` and `antirush/` files from the release ZIP.
The Antirush directory belongs on the server filesystem and is absent from the
PK3 so administrators can edit map rules directly.

The server's writable mod directory is `<fs_homepath>/<fs_game>`; with
`fs_game xmod`, this is `<fs_homepath>/xmod`. Install the configuration and
editable server data there. Keep the PK3/client files accessible through the
engine's normal mod search path. Preserve existing user/level databases,
custom Antirush rules and private settings when updating.

Start the dedicated engine with the mod and server configuration, for example:

```text
etlded64 +set fs_game xmod +exec server.cfg
```

Use your engine's actual executable name and set `fs_homepath` explicitly if
you keep the writable data outside its default directory. The chosen map must
be installed in the engine's search path.

### Tracker destinations

On Windows ET Legacy 2.83.2, pass a single destination at process startup
with `+set sv_tracker "host:port"`. Restart the process to change it.
With ET Legacy 2.86.2, separate destinations with spaces inside one quoted
value. Changes apply to subsequent events without restarting the server.

### Configuration order

| File | Purpose |
| --- | --- |
| `server.cfg` | Host, network, MOTD and map-rotation setup. Executes the next two files before starting the map. |
| `xmod.cfg` | Gameplay, administration, logging and other mod cvars. This is the file to edit for mod behavior. |
| `server-private.cfg` | Passwords and VPN provider keys. Loaded last so public defaults cannot overwrite private values. |

The seven credential fields in the supplied private template are empty:
`rconpassword`, `g_password`, `refereePassword`, `sv_privatePassword`,
`g_shoutcastpassword`, `g_vpnBlockerApiKey1` and `g_vpnBlockerApiKey2`.
Fill only the credentials needed by your server. Preserve this local file
when installing updates and keep it out of Git and client PK3s.

Keep `developer 0` on live servers. With `developer 1`, ET Legacy can
write the join or private slot password to `etconsole.log` in a
`clientCommand` line when a player changes their name. This happens
before Xmod processes the command. Use temporary credentials for debugging,
review logs before sharing them and rotate any exposed passwords.

The [registered server cvars](_generated/registered-cvars.md) show the defaults
compiled into the current source. The release templates also apply documented
starter settings, such as enabling the admin system. Personal client settings
(`cg_`, renderer settings and key bindings) belong to the client configuration.
Latched cvars take effect after the required map/server restart.

To enable **Esc → Server-Rules**, copy `server-rules.example.json` to
`xmod/server-rules.json` on the server and set `g_rulesFile "server-rules.json"`
in `xmod.cfg`. See [Server and clan rules](#server-and-clan-rules) for the JSON
format and access levels.

When using IRC with ET Legacy 2.83.2 or 2.86.0 on Windows, specify
`irc_port` with at most four digits and no leading zeros. The engine
can connect to a different port than the one in its log. For example,
`65535` reached `6553` and `09999` reached `999` in local tests.
Confirm the destination before relaying messages.

### Administration and logs

`!warn <slot|name> <reason>` sends the reason privately to one player and announces the warning. For a confidential reason, use RCON or enter the command in the game console with the `B/commandSilent` right. Commands typed in public chat are visible there. `!passvote` accepts the current public vote immediately. `!cancelvote` closes it without applying its action. The rights are independent. For example, `!levedit 5 -acl +c/warn` grants warnings to level 5. Use `!banlist -banner Alice -reason spam` to combine issuer and reason filters with the optional `-name` filter. All three match part of the text regardless of case.

Each warning adds one point to the authenticated account in SQLite. With `g_warnDecay 1`, the next warning first deducts one point per full hour elapsed. With `0`, the full balance carries over. `g_warnMuteLevel` defaults to 50 points and uses `g_muteTime`. `g_warnBanLevel` defaults to 100 and applies a temporary account ban for `g_kickTime`. Set either threshold to 0 to disable that action. A zero ban duration skips the ban. A ban takes precedence over a mute. Player admins also need the corresponding `C/mute` or `C/ban` right. If saving the warning fails, the player receives the message without an automatic penalty.

`set g_admin "1"` enables the admin system. Use `!help` for the commands available to
your account. Built-in commands are grouped by category, followed by custom
commands from `commands.db`. Use `!page next`, `!page prev` or `!page 3` to
navigate. Try `!help search ban` for a name search and `!help kick` for the
syntax and required privilege.

Open **ESC → Commands** in Classic or Modern, or enter `/ui_commands`.
`/ui_commands mod kick` opens a filtered list. `/ui_commands custom` selects
the custom tab when available. Search shows matches across categories in the
current tab. Scroll inside **Command Details** or use **Page Up** and **Page Down** to read longer help.
Use **Find** to filter players by name or slot. Choose a player if prompted
and enter only the remaining arguments. **Preview** shows the command and whether it will
appear in public chat. **Confirm** sends it once. Previews expire after 30
seconds. Changing an argument requires a new preview. The server checks
permissions and player selection again before execution.

Use **+ FAV** to save a command locally and **− FAV** to remove it.
`/ui_commands favorites` opens saved commands available on this server.
The panel saves only names and whether a command is built in or custom.
**ON** and **OFF** prepare a preview. **Confirm** applies the action.
The state comes from the server and is rechecked before execution.

The draft follows your inputs. Click an input to see its shortcuts. For bans,
choose a duration or explicitly select **Permanent**. **Reset** clears the inputs,
not the selected player. A checked preview lasts 30 seconds.

### Adding custom commands

The editor is disabled by default. In your server configuration, set
`g_commandEditorLevel` to an exact trusted owner level (for example
`set g_commandEditorLevel "999"`). Only that level with both `dbload` and
`dbsave` rights can use **+ NEW**. Use `0` to disable writes.
Choose a unique lowercase name, category, action, help text and a comma-separated
list of existing levels. **Review** checks the draft. **Save Command** adds it
without executing it. Players still need an allowed level to see the new command.

Allowed actions are a single `qsay`, `chat`, `cp`, `bp` or `cpm` message, or one
of `bot moveskill [1]`, `bot difficulty [1]`, `g_noReload [1]`, `g_noCharge [1]`,
`g_instantSpawn [1]`, `g_headshot [1]`, `g_laser [1]` and `g_dynamiteTime [1]`.
In messages, `[n]` is the sender,
`[d]` the target and `[1]` through `[9]` the arguments. Edit other templates
directly on the server. Xmod keeps the preceding file as `commands.db.bak`.
If another editor changed the file, reload with `!dbload` before trying again.

The **Laser** template accepts 0 or 1. Xmod also recognizes the existing
`g_debugBullets [1]` template. Laser trails are visual only and default to off.
The **Dynamite** template uses whole seconds (1–3600, default 30).
Existing `set n_dynamiteTimer [1]` entries keep millisecond input in steps of
1000, so `!dynamite 25000` still means 25 seconds. Only newly armed charges
use a changed fuse. Omit the argument to read either setting. The name and
allowed levels come from the original entry in `commands.db`.

Each `commands.db` record may include a line such as `category = map_match`.
Missing or unknown values use `custom`. Other supported keys are `info`,
`sanctions`, `admin_levels`, `map_match`, `fun_effects`, `players_gear`,
`xp_stats`, `game_modes`, `jxac`, `vpn_antirush`, `bots`, `sounds`, `server` and
`weapons`. Categories never grant permissions. Keep `levels` on each record.
See [commands.db.sample](../pkg/commands.db.sample) for examples of
`!botskill 0` through `4`, `!botdiff -1` through `6`, `!botspec`, `!botr` and `!botb`.

The server console/RCON is trusted. Player permissions use confirmed internal
Xmod GUIDs.

Use the dedicated guides for [Antirush](ANTIRUSH.md), the
[VPN blocker and persistent lists](VPN_BLOCKER.md) and [JXAC](JXAC.md).
These commands are part of the normal admin system, with individual `C/...`
privileges and admin logging.

The relative log defaults resolve inside the writable mod directory:

- `g_adminLog "admin.log"` writes `<fs_homepath>/<fs_game>/admin.log`.
- `jxac_logFile "jxac/jxac.log"` writes the JXAC log in its `jxac` subdirectory.

Existing explicit absolute log paths remain supported. Legacy paths beginning
with the current mod folder, such as `xmod/admin.log`, are normalized to avoid
an extra nested `xmod` directory.

`g_floodProtect 1` enables a shared limit for chat, private messages, admin chat, mail, voice, callvotes and fireteam requests. The Xmod default is on. `g_floodThreshold` allows six messages per one-second window by default. `g_floodWait` sets the minimum interval in milliseconds (default 1000). A value of zero or less disables the respective limit. Changes take effect during play. `B/censorImmunity` exempts an account. A personal `!nospam` restriction still applies.

Add imported script filenames, including the `.lua` extension, to `lua_nitmodModules` as well as `lua_modules` to enable N!tmod field checks. Read-only writes and invalid array indices raise Lua errors. Player `origin` accesses `ps.origin`. Other modules keep native Xmod field behavior. Both use Xmod weapon, entity and powerup IDs. Imported modules can return replacement obituary text, veto a skill change with `-1`, and load loose or PK3 helpers through the game filesystem. `lua_allowedModules` accepts complete SHA-1 digests and legacy Xmod IDs separated by spaces, commas or semicolons.

### Map voting and public votes

Set `g_gametype 6` before loading an Objective map. During intermission, players and spectators can open **Map Vote**, choose a map and change their ballot. The default offers six maps and excludes the current map and the last three rounds. The server stores history in the configured Xmod SQLite database. Keep a working `nextmap` for rounds with no valid winner.

| Setting | Effect |
| --- | --- |
| `g_maxMapsVotedFor` | Candidate limit, 0 to 64. Zero follows normal rotation. |
| `g_minMapAge` | Exclude maps with age at or below this value. The current map is age 0. Use -1 to allow repeats. |
| `g_excludedMaps` | Exclude map names, e.g. `:oasis:radar:`. |
| `g_mapVoteFlags` | Add 1 to prefer older maps on a tie, 2 to require ballot participation for early readiness, 4 for three ranked choices (3/2/1 points), 8 to keep filesystem order. Default 0. |

Xmod reads installed map names and arena metadata to build the list. When resolving a vote it checks the winning BSP and its worldspawn. A broken or incorrectly labelled map can appear in the list. If it wins, Xmod tries the next map with votes and then the configured rotation.

During play, use `/callvote poll <question>`, `antilag 0|1`, `surrender`, `nextcampaign`, `restartcampaign`, `shuffleteams`, `shuffleteams_norestart` or `swapteamsrestart`. Each has a matching `vote_allow_<name>` switch. Surrender only counts members of the initiating team. Campaign votes require campaign mode. Passing `swapteams` or `shuffleteams_norestart` keeps the round running. The existing `shuffleteamsxp` balances by XP.

Edit the loose `xmod/votes.db` text file to define custom votes. Each section starts with `**********`. Set `name`, `message` and a fixed server console command in `exec`. Optional fields are `help`, `passtext` and `levels` (exact authenticated admin levels, e.g. `0 2 4`). Use `!dbload` to reload. Players can use `/callvote maprecords ?` to see help for the supplied example.

### Team Deathmatch and Free-for-all

Set the game type before loading the map. For a team match to 30 frags on Oasis, run `g_gametype 7`, `g_TDMOptions 1`, `g_TDMScore 30`, `g_TDMObjBonus 0`, then `map oasis`. By default, teams compete to 500 points from skill XP. Completing a map-winning objective awards 100 extra points and play continues until a limit is reached. Players can use `/tdminfo`.

For Free-for-all, run `g_gametype 8`, `g_DMFragLimit 25`, then `map oasis`. Every other player is an opponent, including players in the same uniform. A kill scores one frag. Suicide and environmental deaths cost one. The scoreboard ranks by frags. A tie at the time limit ends in a draw. Players can use `/dminfo`.

| Setting | Values to add together |
| --- | --- |
| `g_TDMOptions` (default 0) | 1 score by frags, 2 disable `/kill`, 4 disable binocular artillery, 8 enable map voting, 16 use the map time limit. |
| `g_DMOptions` (default 0) | 1 restore up to 20 HP per kill, 2 enable regeneration, 4 disable `/kill`, 8 enable spectator overlays, 16 drop a grenade on death to an opponent, 32 disable binocular artillery, 64 remove health cabinets, 128 remove ammunition cabinets, 16384 enable map voting. |
| Additional `g_DMOptions` equipment | 256 allow landmines and Bouncing Betties, 512 poison mines, 1024 poison gas, 2048 tripmines, 4096 satchels, 8192 faction bombs. Existing class, skill and server equipment rules also apply. |

Set the score or frag limit to 0 to disable that limit. Cabinet changes take effect on map load. For a custom FFA layout, place `<map>_dm.script` in the configured `g_mapScriptDirectory` or in `maps/`. Without a DM script, Xmod uses the available spawn entities from the BSP and checks them against map geometry. Players can spawn in either faction’s starting area. Maps with no usable position keep the player in spectator mode.

The Xmod PK3 includes 20 N!tmod Deathmatch scripts under `maps/`. A script with the same name in `g_mapScriptDirectory` takes precedence. The map BSP must also be installed.

### Map triggers and bots

Use the brush entity `trigger_removeProtection` to end spawn protection when a player enters an area. It preserves the player's health. The trigger normally accepts one contact every 100 ms across all players. Add spawnflags `1` to start disabled, `16` for a one-second interval and `32` to disable the trigger after one contact. Using the entity toggles it. The optional `life` value removes it that many seconds after its most recent use.

Inside a map event, `spawnbot /name Scout /scriptName patrol /team axis /class engineer` requests an Axis engineer. Use `removebot patrol` to remove one bot with that script name or cancel a pending request. Bots requested during map startup join once Omni-bot is ready. A server with bots disabled can run the same script. `/spawnpoint` accepts named team starts for Objective play. Free-for-all uses its Deathmatch starts. `/character` selects a player character file and `/pow yes` sets prisoner status. `/skill` sets the userinfo value. The Omni-bot profile controls AI difficulty.

`bot_sniper_spot`, `bot_attractor` and `bot_landmine_area` mark sniping positions, defense positions and mine areas for Omni-bot. A mine area defaults to `count 2`. A value of zero disables the goal. Omni-bot chooses the placement within its navigation rules and does not guarantee a spread of the specified number of mines across the brush. Green Deathmatch starts use `team_CTF_greenspawn`. A map can create markers after a `wait` in the same way it creates them at startup. `bot_jump_source` and `bot_jump_dest` are navigation compiler inputs. A linked `bot_seek_cover_sequence` sends `cover_start` and `cover_end` to the bot script. The bot script controls how its team uses these cover positions. A mine-spotting marker stores its target position for the game. Omni-bot 0.93 has no dedicated mine-spotting goal.

### Classes, equipment and movement

| Setting | Default | Effect |
| --- | ---: | --- |
| `team_maxSoldiers` | `-1` | Soldier slots per team. Use `0` to disable, a positive number for a fixed limit, or `25%` for a percentage rounded up. Both the current class and a class reserved for the next spawn occupy a slot. The player selecting a class is excluded from their own count. |
| `team_airstrikeTime`, `team_artyTime` | `0` | Separate cooldowns in seconds for each team. Airstrike time starts when the plane is dispatched, including a later pilot abort. Artillery time starts when the strike is accepted. `team_maxArtillery` still limits shared support capacity. |
| `g_fieldOps` | `-1` | Charge after a rejected support request. `-1` retains Xmod’s existing rules, `0` spends the charge, bit `2` refunds the full cost and bit `4` refunds half. A full refund takes precedence if both bits are set. |
| `g_medPackSinkDelay`, `g_ammoPackSinkDelay` | `30000` | Time in milliseconds before a dropped pack starts sinking. Each accepts 5000–60000 inclusive. Values outside that range use 30000. |
| `g_packDistance` | `1` | Signed multiplier for thrown health and ammo packs. For example, `0.5` gives 37.5 game units/s before network rounding. Divide N!tmod’s `g_throwDistance` by 75. Invalid text and speeds outside ±32767 use 75. |
| `g_poisonCure` | `14` | Sum the healing sources that can clear one poison stack per heal: 1 own pack, 2 teammate, 4 enemy, 8 cabinet. Add 16 to exclude stacks inflicted by the pack provider. Own packs require bit 1 while poisoned. Unowned packs and normal medic pickup restrictions retain their existing rules. |
| `g_tripmineTimeout` | `-1` | On disconnect or team change, -1 inherits `g_landminetimeout`, 0 retains the mine for its team and removes player ownership, 1 removes the mine. Unarmed mines still expire on their normal timer. |
| `g_sniperWarOptions` | `-1` | In Sniper War, -1 keeps Xmod’s loadout and scoped headshot rules. A nonnegative mask gives the team rifle and scope (500 reserve, 10 loaded). Add 1 for binoculars, 2 for the scoped headshot damage override and 4 for the extra Axis scope. Loadouts change on spawn. |
| `g_rockets`, `g_missileSpeed`, `g_missileHealth` | `0`, `0`, `-1` | At launch, select normal Panzer flight (0), player view (1) or visible enemy players (2). Positive speed up to 32767 overrides the respective default of 2500, 300 or 750 game units/s. Negative HP inherits `g_damageweapons`, 0 makes the projectile indestructible and positive values set its HP. The missile camera follows the server trajectory. |
| `g_preciseLandmineTrigger` | `0` | `1` enables narrow horizontal contact for standing and crouching players. Prone, dead and playing-dead players use the classic contact test. The existing team and owner rules still apply. |
| `g_crouchStandDelay`, `g_standCrouchDelay` | `0` | Minimum time in milliseconds spent crouching before rising and standing after rising before crouching again. The client predicts these delays. |
| `g_tankMountDelay` | `0` | Seconds before the same player may use a tank MG again after voluntarily leaving it. |
| `g_rifleGrenadeWar` | `0` | `1` equips every class with a knife, the team rifle and its grenade launcher. In Limbo, Axis see the K43 (`WP_KAR98`) with the GPG40. Allies see the M1 Garand (`WP_CARBINE`) with the M7. |

On Windows with ET Legacy, put percentage limits in a server CFG (for example, `set team_maxSoldiers "50%"`) and load it with `exec classes.cfg` over RCON. Direct UDP RCON replaces the percent sign with a period even inside quotes.

In the `both` or `both_altweap` section of a custom weapon script, `minHeadshotDamage` sets the minimum headshot damage and `headshotRatio` multiplies the base damage. Xmod takes the larger result before applying distance or helmet adjustments. For example, a base hit of 20 with `minHeadshotDamage 50` and `headshotRatio 3.5` does 70 before adjustments. Omitted or zero values use 50 and 2 respectively. The existing `headshotWeapon` setting still controls eligibility.

### XP and skill progression

`g_xpSave 1` saves XP across campaigns. Use `g_xpSave 2` to save XP during a campaign and clear saved XP when a new campaign begins. The map-vote cycle below has its own setting.

| Setting | Default | Effect |
| --- | ---: | --- |
| `g_XPDecay` | `0` | Add `1` to enable decay. Add `2` to exclude time spent offline, `4` to protect the player's class skill, `8` to protect spectators, `16` to run only during active play, `32` to protect playing teams during active play, `64` to protect Battle Sense, or `128` to protect Light Weapons. LMS is always exempt. |
| `g_XPDecayRate`, `g_XPDecayFloor` | `0.0`, `0` | Every minute of map time, each eligible skill loses 60 times the rate, down to the floor. Skills below the floor stay there. A negative rate adds XP. A zero rate or negative floor disables the tick. |
| `g_maxLevelBattleSense`, `g_maxLevelEngineer`, `g_maxLevelMedic`, `g_maxLevelFieldOp`, `g_maxLevelLightWeapons`, `g_maxLevelSoldier`, `g_maxLevelCovertOp` | `6` | Counts available levels including zero. For example, `4` permits levels 0–3, `6` permits levels 0–5, and `0` or `1` disables upgrades. The existing `g_levels_*` thresholds still determine when a player earns each level. |
| `n_noSkillUpgrades` | `0` | Set `1` to suppress levels and rank across all seven skills. Players keep their XP. Lifting the restriction recalculates their levels from those points. |
| `g_maxXP` | `-1` | Compare the integer scoreboard XP before an accepted award plus the unrounded award with this limit. Reaching it clears personal XP, skill levels and rank. The team keeps its XP. Negative values disable the rule and `0` resets silently. The existing `g_xpMax` and `g_xpCap` rules determine whether the award is accepted first. |
| `g_resetXPMapCount` | `0` | Set a positive number of completed voting rounds per cycle. After the last round, the next map starts with fresh personal XP and weapon stats if the voting mode is still active. Game types 6, 7 with `g_TDMOptions` bit 8, and 8 with `g_DMOptions` bit 16384 qualify. SQLite stores progress across restarts. Add `4` to `g_xpSave` to preserve progress at the boundary, e.g. `5` for XP saving plus the exemption. |

With XP saving enabled, a reconnect also applies the rate once for elapsed offline seconds, subject to the floor and the existing save timeout. The online class and spectator exemptions apply during play. Bit `2` limits decay to online time. Map changes and repeated authentication preserve the elapsed time calculation. Skipping warmup leaves the round counter unchanged. A negative decay rate raises points independently of the total-XP threshold. The next normal award checks it.

For example, `g_XPDecay 79`, `g_XPDecayRate 0.125` and `g_XPDecayFloor 10` remove up to 7.5 XP per minute from each eligible skill. Spectators, the current class skill and Battle Sense are protected. The intermission ballot shows the map's position in an active reset cycle and warns before the next map clears XP. GUIDs, admin levels and map records survive the reset.

## Deutsch

### Installation

PK3 und das zur Server-Engine passende Modul in den Mod-Ordner kopieren.
`server.cfg`, `xmod.cfg`, `server-private.cfg` und `antirush/` kommen als lose
Dateien aus dem Release-ZIP auf den Server. `antirush/` liegt nicht in der PK3,
damit Map-Regeln direkt bearbeitet werden können.

Der beschreibbare Mod-Ordner ist `<fs_homepath>/<fs_game>`, normalerweise
`<fs_homepath>/xmod`. Dort Konfiguration und veränderliche Serverdaten ablegen.
Vorhandene Benutzer-/Level-Datenbanken, eigene Antirush-Regeln und private
Einstellungen bei Updates erhalten. Der Serverstart erfolgt beispielsweise
mit `etlded64 +set fs_game xmod +exec server.cfg`; den Dateinamen der Engine
und bei Bedarf `fs_homepath` an die eigene Installation anpassen.

### Tracker-Ziele

Unter Windows mit ET Legacy 2.83.2 beim Prozessstart ein einzelnes Ziel
mit `+set sv_tracker "host:port"` angeben. Ein Wechsel erfordert einen
Prozessneustart. In ET Legacy 2.86.2 mehrere Ziele innerhalb eines Paars
Anführungszeichen durch Leerzeichen trennen. Änderungen gelten ab dem
nächsten Ereignis ohne Serverneustart.

### Konfiguration und Verwaltung

`!warn <Slot|Name> <Grund>` sendet dem Spieler den Grund privat und kündigt die Warnung öffentlich an. Für einen vertraulichen Grund verwende RCON oder die Spielkonsole mit dem Recht `B/commandSilent`. Im öffentlichen Chat ist die eingegebene Befehlszeile sichtbar. `!passvote` nimmt die laufende öffentliche Abstimmung sofort an. `!cancelvote` beendet sie ohne Ausführung. Die Rechte lassen sich einzeln vergeben. Beispielsweise erlaubt `!levedit 5 -acl +c/warn` dem Level 5, Spieler zu verwarnen. Mit `!banlist -banner Alice -reason spam` lassen sich Ersteller und Grund kombinieren, optional auch mit `-name`. Alle drei Filter finden Teiltexte unabhängig von der Großschreibung.

Jede Warnung erhöht den Stand des angemeldeten Kontos in SQLite um einen Punkt. Bei `g_warnDecay 1` wird vor der nächsten Warnung pro voller Stunde ein Punkt abgezogen. Bei `0` bleibt der Stand erhalten. `g_warnMuteLevel` schaltet ab 50 Punkten für `g_muteTime` stumm. `g_warnBanLevel` sperrt das Konto ab 100 Punkten für `g_kickTime`. Die Schwellen sind konfigurierbar. Der Wert 0 deaktiviert die jeweilige Maßnahme. Bei einer Banndauer von null entfällt die Sperre. Ein Bann hat Vorrang vor der Stummschaltung. Spieler-Admins benötigen zusätzlich das jeweilige Recht `C/mute` oder `C/ban`. Schlägt das Speichern fehl, erhält der Spieler nur die Nachricht.

`server.cfg` enthält Host-, Netzwerk-, MOTD- und Maprotationseinstellungen.
Es lädt zuerst `xmod.cfg` für Mod-/Gameplay-/Admin-/Log-Einstellungen und danach
`server-private.cfg` für Passwörter und VPN-Keys. Erst anschließend startet die
Maprotation. Jede aktive Cvar hat in den Vorlagen einen zuständigen Ort.

Die private Vorlage enthält sieben leere Zugangsdatenfelder. Nur benötigte
Werte eintragen, die vorhandene Datei bei Updates erhalten und keine echten
Keys oder Passwörter in Git oder eine PK3 übernehmen. Die
[Cvar-Referenz](_generated/registered-cvars.md) zeigt die Quellcode-Defaults;
die Release-Vorlagen enthalten zusätzlich dokumentierte Starteinstellungen.

Für **Esc → Server-Rules** die Vorlage `server-rules.example.json` auf dem
Server als `xmod/server-rules.json` ablegen und in `xmod.cfg` die Zeile
`set g_rulesFile "server-rules.json"` eintragen. Die Datei bleibt außerhalb
der PK3. Alle Spieler sehen die automatisch nummerierten Regeln aus `rules`.
Bei `g_admin 1` sehen Spieler ab Adminlevel 7 zusätzlich die Einträge aus
`clan_rules`. Nach Änderungen an derselben Datei `!dbload` ausführen oder die
Karte wechseln. [JSON-Beispiel und Dateigrenzen](#server-and-clan-rules)

Auf öffentlichen Servern `developer 0` verwenden. Bei `developer 1` kann
ET Legacy beim Namenswechsel das Serverpasswort oder das Passwort für
reservierte Plätze in einer `clientCommand`-Zeile in `etconsole.log`
speichern. Das geschieht vor der Verarbeitung durch Xmod. Für Debugtests
temporäre Passwörter verwenden, Logs vor der Weitergabe prüfen und
offengelegte Passwörter ändern.

Bei IRC unter ET Legacy 2.83.2 oder 2.86.0 auf Windows für `irc_port`
höchstens vier Ziffern ohne führende Nullen verwenden. Der tatsächlich
verwendete Port kann von der Logausgabe abweichen. In lokalen Tests
führte `65535` zu `6553` und `09999` zu `999`. Vor der Weiterleitung
von Nachrichten das Verbindungsziel prüfen.

`g_admin 1` aktiviert das Adminsystem. `!help` zeigt alle für dein Konto verfügbaren
Befehle. Zuerst kommen die nach Kategorie sortierten Mod-Befehle, danach
die eigenen Befehle aus `commands.db`. Mit `!page next`, `!page prev` oder
`!page 3` blätterst du. `!help search ban` sucht nach Namen. `!help kick`
zeigt die Syntax und das benötigte Recht.

Öffne in Classic oder Modern **ESC → Commands** oder gib `/ui_commands` ein.
`/ui_commands mod kick` öffnet die gefilterte Liste. `/ui_commands custom`
wählt den Reiter für eigene Befehle, sofern verfügbar. Wähle bei Bedarf einen
Spieler und gib nur die weiteren Argumente ein. **Preview** zeigt den Befehl
und ob er im öffentlichen Chat erscheint. **Confirm** sendet ihn einmal.
Die Vorschau verfällt nach 30 Sekunden und bei geänderten Argumenten. Der
Server prüft vor der Ausführung erneut die Rechte und die Spielerauswahl.

Mit **+ FAV** speicherst du einen Befehl lokal, mit **− FAV** entfernst du ihn.
`/ui_commands favorites` zeigt die auf diesem Server erlaubten Favoriten.
Gespeichert werden nur Befehlsname und Herkunft (Mod oder Custom).
**ON** und **OFF** öffnen eine Vorschau. Erst **Confirm** führt den Befehl aus.
Der Status kommt vom Server und wird vor der Ausführung erneut geprüft.

Der Entwurf folgt deinen Eingaben. Klicke ein Feld für passende Schnellwerte an.
Bei einer Sperre wählst du die Dauer oder ausdrücklich **Permanent**. **Reset**
setzt die Eingaben zurück und behält die Spielerauswahl. Die geprüfte Vorschau
gilt 30 Sekunden.

### Eigene Befehle anlegen

Der Editor ist standardmäßig deaktiviert. Setze `g_commandEditorLevel` in
der Serverkonfiguration auf die genaue Stufe des Serverbetreibers, zum
Beispiel `set g_commandEditorLevel "999"`. Nur diese Stufe mit den Rechten
`dbload` und `dbsave` kann **+ NEW** nutzen. Mit `0` sperrst du den Schreibzugriff.
Wähle einen freien Namen in Kleinbuchstaben, Kategorie, Aktion, Hilfetext
und bestehende Level, getrennt durch Kommas. **Review** prüft den Entwurf.
**Save Command** fügt ihn hinzu, ohne ihn auszuführen. Sichtbar wird er für
die eingetragenen Level.

Erlaubt ist eine einzelne Nachricht über `qsay`, `chat`, `cp`, `bp` oder `cpm`
oder eine der Vorlagen `bot moveskill [1]`, `bot difficulty [1]`,
`g_noReload [1]`, `g_noCharge [1]`, `g_instantSpawn [1]`, `g_headshot [1]`,
`g_laser [1]` und `g_dynamiteTime [1]`.
In Nachrichten steht `[n]` für den Absender, `[d]` für das Ziel und `[1]` bis
`[9]` für Argumente. Andere Vorlagen bearbeitest du direkt auf dem Server.
Xmod bewahrt den vorherigen Stand als `commands.db.bak` auf. Bei einer
externen Änderung lade die Datei vor dem nächsten Versuch mit `!dbload` neu.

Die Vorlage **Laser** akzeptiert 0 oder 1. Xmod erkennt auch vorhandene
Einträge mit `g_debugBullets [1]`. Die Laserspuren sind rein optisch und
standardmäßig aus. Die Vorlage **Dynamite** verwendet ganze Sekunden (1–3600,
Standard 30). Bei `set n_dynamiteTimer [1]` bleibt die Eingabe in Millisekunden
in 1000er-Schritten erhalten. So bedeutet `!dynamite 25000` weiterhin
25 Sekunden. Eine Änderung gilt erst für neu scharf gestellte Ladungen.
Ohne Argument zeigen beide Befehle den aktuellen Wert. Name und zugelassene
Level stammen aus dem jeweiligen Eintrag in `commands.db`.

Jeder Eintrag in `commands.db` kann eine Zeile wie `category = map_match`
enthalten. Fehlende oder unbekannte Werte landen in `custom`. Weitere
Schlüssel sind `info`, `sanctions`, `admin_levels`, `map_match`, `fun_effects`,
`players_gear`, `xp_stats`, `game_modes`, `jxac`, `vpn_antirush`, `bots`,
`sounds`, `server` und `weapons`. Rechte vergibt weiterhin `levels`.
[commands.db.sample](../pkg/commands.db.sample) enthält Beispiele für
`!botskill 0` bis `4`, `!botdiff -1` bis `6`, `!botspec`, `!botr` und `!botb`.

Spieler benötigen eine bestätigte interne GUID. Serverkonsole und RCON sind
vertrauenswürdig. Antirush, VPN und JXAC sind
in den verlinkten Anleitungen beschrieben.

`admin.log` und `jxac/jxac.log` liegen relativ zu `<fs_homepath>/<fs_game>`.
Explizite absolute Pfade funktionieren weiterhin. Ein alter führender
Mod-Ordner wie `xmod/admin.log` erzeugt keinen zusätzlichen `xmod`-Unterordner.

`g_floodProtect 1` aktiviert ein gemeinsames Limit für Chat, Privatnachrichten, Adminchat und Sprachmeldungen. In Xmod ist es standardmäßig aus. `g_floodThreshold` erlaubt standardmäßig sechs Nachrichten pro 30-Sekunden-Fenster. `g_floodWait` setzt den Mindestabstand in Millisekunden (Standard 1000). Null oder ein negativer Wert deaktiviert das jeweilige Limit. Änderungen wirken im laufenden Spiel. `B/censorImmunity` nimmt ein Konto aus. Eine persönliche `!nospam`-Auflage gilt weiterhin.

Für importierte Skripte die Dateinamen mit `.lua` zusätzlich zu `lua_modules` in `lua_nitmodModules` eintragen. Im N!tmod-Modus lösen schreibgeschützte Felder und ungültige Arrayindizes Lua-Fehler aus. `origin` eines Spielers greift auf `ps.origin` zu. Andere Module behalten das native Xmod-Verhalten. Beide verwenden Xmods Waffen-, Entity- und Powerup-IDs. Importierte Module können Todesmeldungen ersetzen, mit `-1` gegen Skilländerungen stimmen und lose oder gepackte Hilfsdateien laden. `lua_allowedModules` erwartet vollständige SHA-1-Werte oder bisherige Xmod-Kennungen, getrennt durch Leerzeichen, Kommas oder Semikolons.

### Kartenwahl und öffentliche Abstimmungen

Vor dem Laden einer Objective-Karte `g_gametype 6` setzen. Spieler und Zuschauer können am Rundenende **Map Vote** öffnen und ihre Wahl ändern. Standardmäßig gibt es bis zu sechs Kandidaten. Die aktuelle Karte und die letzten drei Runden sind gesperrt. Der Verlauf steht in der konfigurierten SQLite-Datenbank. Ein gültiges `nextmap` dient als Rückfall, wenn keine Karte gewinnt.

| Einstellung | Wirkung |
| --- | --- |
| `g_maxMapsVotedFor` | Höchstens 0 bis 64 Kandidaten. Bei 0 läuft die normale Rotation. |
| `g_minMapAge` | Karten bis einschließlich dieses Alters auslassen. Die aktuelle Karte hat Alter 0. Mit -1 sind direkte Wiederholungen erlaubt. |
| `g_excludedMaps` | Kartennamen ausschließen, beispielsweise `:oasis:radar:`. |
| `g_mapVoteFlags` | Werte addieren. 1 bevorzugt ältere Karten bei Gleichstand, 2 verlangt Wahlbeteiligung für das vorzeitige Rundenende per Ready, 4 erlaubt drei Rangplätze (3/2/1 Punkte), 8 erhält die Dateisystemreihenfolge. Standard 0. |

Xmod ermittelt die Auswahl aus installierten Kartennamen und Arena-Metadaten. Bei der Auswertung prüft es BSP und Worldspawn der gewählten Karte. Eine beschädigte oder falsch deklarierte Karte kann in der Liste stehen. Gewinnt sie, versucht Xmod die nächste Karte mit Stimmen und anschließend die konfigurierte Rotation.

Während des Spiels stehen `/callvote poll <Frage>`, `antilag 0|1`, `surrender`, `nextcampaign`, `restartcampaign`, `shuffleteams`, `shuffleteams_norestart` und `swapteamsrestart` zur Verfügung. Jeder Befehl hat einen Schalter `vote_allow_<Name>`. Bei Aufgabe stimmen nur Mitglieder des aufgebenden Teams ab. Die Kampagnenbefehle setzen den Kampagnenmodus voraus. Bei `swapteams` und `shuffleteams_norestart` läuft die Runde weiter. Das bestehende `shuffleteamsxp` teilt nach XP ein.

Eigene Abstimmungen stehen in der losen Textdatei `xmod/votes.db`. Jeder Abschnitt beginnt mit `**********` und enthält `name`, `message` und unter `exec` einen festen Konsolenbefehl. Optional sind `help`, `passtext` und `levels` (exakt zugelassene authentifizierte Adminlevel, etwa `0 2 4`). `!dbload` lädt die Regeln neu. Die Hilfe zum mitgelieferten Beispiel zeigt `/callvote maprecords ?`.

### Team Deathmatch und Free-for-all

Den Spieltyp vor dem Laden der Karte setzen. Für ein Teamspiel bis 30 Frags auf Oasis nacheinander `g_gametype 7`, `g_TDMOptions 1`, `g_TDMScore 30`, `g_TDMObjBonus 0` und `map oasis` eingeben. Standardmäßig spielen die Teams bis 500 Punkte aus Skill-XP. Ein normalerweise siegbringendes Kartenziel gibt 100 Bonuspunkte. Die Runde läuft bis zum Erreichen eines Limits weiter. Spieler sehen die Regeln mit `/tdminfo`.

Für Free-for-all `g_gametype 8`, `g_DMFragLimit 25` und anschließend `map oasis` eingeben. Jeder andere Spieler ist ein Gegner, auch bei gleicher Uniform. Ein Abschuss zählt einen Frag. Suizide und Tode durch die Umgebung kosten einen Frag. Das Scoreboard sortiert nach Frags. Bei Gleichstand am Zeitlimit endet die Runde unentschieden. Die Regeln zeigt `/dminfo`.

| Einstellung | Werte zum Addieren |
| --- | --- |
| `g_TDMOptions` (Standard 0) | 1 nach Frags werten, 2 `/kill` sperren, 4 Fernglas-Artillerie sperren, 8 Kartenwahl aktivieren, 16 Zeitlimit der Karte verwenden. |
| `g_DMOptions` (Standard 0) | 1 bis zu 20 HP pro Abschuss heilen, 2 Regeneration aktivieren, 4 `/kill` sperren, 8 Zuschaueranzeigen aktivieren, 16 bei Tod durch einen Gegner eine Granate fallen lassen, 32 Fernglas-Artillerie sperren, 64 Gesundheitsschränke entfernen, 128 Munitionsschränke entfernen, 16384 Kartenwahl aktivieren. |
| Weitere Ausrüstung über `g_DMOptions` | 256 Landminen und Bouncing Betties erlauben, 512 Giftminen, 1024 Giftgas, 2048 Stolperminen, 4096 Sprengladungen, 8192 Teambomben. Die bestehenden Klassen-, Skill- und Serverregeln gelten weiterhin. |

Ein Punkt- oder Fraglimit von 0 schaltet das jeweilige Limit aus. Änderungen an Schränken gelten ab dem nächsten Kartenstart. Für eigene FFA-Spawns kann `<karte>_dm.script` im konfigurierten `g_mapScriptDirectory` oder unter `maps/` liegen. Ohne DM-Skript prüft Xmod die Spawnpunkte aus der BSP gegen die Kartengeometrie. Beide Uniformen können in beiden Startgebieten spawnen. Findet die Karte keinen benutzbaren Spawn, bleibt der Spieler Zuschauer.

Die Xmod-PK3 enthält 20 N!tmod-Kartenskripte für Deathmatch unter `maps/`. Ein gleichnamiges Skript in `g_mapScriptDirectory` hat Vorrang. Die BSP-Datei der jeweiligen Karte muss ebenfalls installiert sein.

### Kartentrigger und Bots

Die Brush-Entität `trigger_removeProtection` beendet den Spawnschutz, wenn ein Spieler den Bereich betritt. Seine Gesundheit bleibt dabei erhalten. Der Trigger reagiert standardmäßig alle 100 ms auf einen Kontakt. Dieses Intervall gilt für alle Spieler gemeinsam. Die Spawnflags lassen sich addieren. Mit `1` startet der Trigger ausgeschaltet, mit `16` beträgt das Intervall eine Sekunde, mit `32` schaltet er sich nach einem Kontakt ab. Eine Aktivierung per `use` schaltet ihn um. Der optionale Wert `life` gibt an, wie viele Sekunden nach der letzten Aktivierung der Trigger entfernt wird.

In einem Kartenereignis fordert `spawnbot /name Scout /scriptName patrol /team axis /class engineer` einen Axis-Pionier an. `removebot patrol` entfernt einen Bot mit diesem Skriptnamen oder storniert eine ausstehende Anforderung. Beim Kartenstart angeforderte Bots treten bei, sobald Omni-bot bereit ist. Dasselbe Skript läuft auch bei ausgeschalteten Bots. `/spawnpoint` akzeptiert benannte Team-Startpunkte im Objective-Modus. Free-for-all verwendet seine Deathmatch-Startpunkte. `/character` wählt eine Charakterdatei aus, `/pow yes` setzt den Gefangenenstatus. `/skill` setzt den Userinfo-Wert des Bots. Die KI-Spielstärke steuert das Omni-bot-Profil.

`bot_sniper_spot`, `bot_attractor` und `bot_landmine_area` kennzeichnen Scharfschützenpositionen, Verteidigungspositionen und Minenbereiche für Omni-bot. Ein Minenbereich hat standardmäßig `count 2`. Der Wert null deaktiviert das Ziel. Omni-bot bestimmt die Platzierung nach seinen Navigationsregeln. Die Verteilung einer bestimmten Minenzahl über die gesamte Brush ist nicht garantiert. Grüne Deathmatch-Startpunkte verwenden `team_CTF_greenspawn`. Karten können Marker auch nach einem `wait` erzeugen. `bot_jump_source` und `bot_jump_dest` dienen dem Navigationscompiler. Eine verknüpfte `bot_seek_cover_sequence` meldet `cover_start` und `cover_end` an das Botskript. Dieses steuert, wie das Team die Deckungspositionen nutzt. Ein Marker für die Minensuche speichert die Zielposition für das Spiel. Omni-bot 0.93 hat dafür kein eigenes Botziel.

### Klassen, Ausrüstung und Bewegung

| Einstellung | Standard | Wirkung |
| --- | ---: | --- |
| `team_maxSoldiers` | `-1` | Soldier-Plätze je Team. `0` sperrt die Klasse, eine positive Zahl legt die Obergrenze fest, `25%` erlaubt ein aufgerundetes Viertel des Teams. Die aktuelle und die für den nächsten Spawn vorgemerkte Klasse belegen jeweils einen Platz. Der auswählende Spieler zählt sich selbst nicht mit. |
| `team_airstrikeTime`, `team_artyTime` | `0` | Separate Wartezeiten in Sekunden je Team. Beim Luftangriff beginnt die Zeit mit der Flugfreigabe und läuft auch bei einem späteren Pilotenabbruch weiter. Bei Artillerie beginnt sie mit der Annahme des Auftrags. `team_maxArtillery` begrenzt weiterhin die gemeinsame Kapazität. |
| `g_fieldOps` | `-1` | Ladung bei abgelehnter Unterstützung. `-1` erhält die bisherigen Xmod-Regeln, `0` verbraucht die Ladung, Bit `2` erstattet die vollen Kosten und Bit `4` die Hälfte. Sind beide Bits gesetzt, gilt die volle Erstattung. |
| `g_medPackSinkDelay`, `g_ammoPackSinkDelay` | `30000` | Millisekunden, bis ein abgeworfenes Paket zu sinken beginnt. Gültig sind jeweils 5000 bis einschließlich 60000. Außerhalb dieses Bereichs gelten 30000. |
| `g_packDistance` | `1` | Multiplikator mit Vorzeichen für Heil- und Munitionspacks. Bei `0.5` sind es vor der Netzwerkrundung 37,5 Spieleinheiten/s. N!tmods `g_throwDistance` durch 75 teilen. Ungültiger Text und Geschwindigkeiten außerhalb ±32767 ergeben 75. |
| `g_poisonCure` | `14` | Heilquellen addieren, die pro Heilung eine Giftwirkung aufheben: 1 eigenes Pack, 2 Teammitglied, 4 Gegner, 8 Schrank. Mit 16 kann der Geber seine eigene Giftwirkung am Empfänger nicht aufheben. Vergiftete benötigen Bit 1 für eigene Packs. Für herrenlose Packs und Sanitäter gelten die bisherigen Aufnahmeregeln. |
| `g_tripmineTimeout` | `-1` | Bei Disconnect oder Teamwechsel übernimmt -1 den Wert von `g_landminetimeout`, 0 erhält die Mine für ihr Team ohne Spielerzuordnung, 1 entfernt sie. Unscharfe Minen behalten ihre bisherige Ablaufzeit. |
| `g_sniperWarOptions` | `-1` | Im Sniper-War erhält -1 die Xmod-Ausrüstung und die Regel für Scope-Kopftreffer. Eine nichtnegative Maske vergibt Teamgewehr und Zielfernrohr (500 Reserve, 10 geladen). Mit 1 kommt das Fernglas hinzu, 2 aktiviert den besonderen Kopftrefferschaden, 4 das zusätzliche Axis-Zielfernrohr. Ausrüstung gilt ab Spawn. |
| `g_rockets`, `g_missileSpeed`, `g_missileHealth` | `0`, `0`, `-1` | Beim Abschuss gilt normaler Panzerflug (0), Blickrichtung (1) oder Zielwahl unter sichtbaren Gegnern (2). Positive Geschwindigkeit bis 32767 überschreibt den jeweiligen Standard 2500, 300 oder 750 Spieleinheiten/s. Negative HP übernehmen `g_damageweapons`, bei 0 ist das Projektil unzerstörbar, positive Werte setzen seine HP. Die Projektilkamera folgt der Serverflugbahn. |
| `g_preciseLandmineTrigger` | `0` | `1` aktiviert den engeren horizontalen Kontakt für stehende und geduckte Spieler. Für liegende, tote und totgestellte Spieler gilt der bisherige Kontakttest. Die Team- und Besitzerregeln gelten weiterhin. |
| `g_crouchStandDelay`, `g_standCrouchDelay` | `0` | Mindestzeit in Millisekunden in der Hocke vor dem Aufstehen bzw. im Stand nach dem Aufstehen vor dem erneuten Ducken. Der Client berücksichtigt die Zeiten bei der Bewegungsvorhersage. |
| `g_tankMountDelay` | `0` | Sekunden, bis derselbe Spieler nach freiwilligem Absteigen wieder ein Tank-MG bedienen darf. |
| `g_rifleGrenadeWar` | `0` | `1` gibt jeder Klasse Messer, Teamgewehr und Gewehrgranatwerfer. Im Limbo sieht Axis das K43 (`WP_KAR98`) mit GPG40 und Allies das M1 Garand (`WP_CARBINE`) mit M7. |

Unter Windows mit ET Legacy Prozentwerte in einer Server-CFG setzen (z. B. `set team_maxSoldiers "50%"`) und per RCON mit `exec klassen.cfg` laden. Direktes UDP-RCON ersetzt das Prozentzeichen auch innerhalb von Anführungszeichen durch einen Punkt.

In `both` oder `both_altweap` eines eigenen Waffenskripts legt `minHeadshotDamage` den Mindestschaden eines Kopftreffers fest. `headshotRatio` multipliziert den Grundschaden. Xmod verwendet den größeren Wert und berücksichtigt danach Entfernung und Helm. Bei Grundschaden 20, `minHeadshotDamage 50` und `headshotRatio 3.5` ergibt das 70 vor Abzügen. Fehlende Werte oder `0` verwenden die Standardwerte 50 und 2. Die bestehende Einstellung `headshotWeapon` regelt weiterhin, welche Waffen Kopftreffer verursachen.


### XP und Skillstufen

`g_xpSave 1` speichert XP über Kampagnengrenzen hinweg. Mit `g_xpSave 2` bleiben XP innerhalb der Kampagne erhalten und werden zu Beginn einer neuen Kampagne gelöscht. Für den Kartenwahlzyklus gibt es eine eigene Einstellung.

| Einstellung | Standard | Wirkung |
| --- | ---: | --- |
| `g_XPDecay` | `0` | `1` aktiviert den Verfall. Dazu addierbar sind `2` für den Schutz der Offline-Zeit, `4` für den Schutz des aktuellen Klassenskills, `8` für Zuschauer, `16` für Verfall nur im laufenden Spiel, `32` für den Schutz der spielenden Teams während der Partie, `64` für Battle Sense und `128` für Light Weapons. LMS ist immer ausgenommen. |
| `g_XPDecayRate`, `g_XPDecayFloor` | `0.0`, `0` | Pro Minute Kartenzeit verliert jeder betroffene Skill das 60-Fache der Rate bis zur Untergrenze. Werte unter der Grenze bleiben erhalten. Eine negative Rate gibt XP. Bei Rate null oder negativer Untergrenze entfällt der Verfall. |
| `g_maxLevelBattleSense`, `g_maxLevelEngineer`, `g_maxLevelMedic`, `g_maxLevelFieldOp`, `g_maxLevelLightWeapons`, `g_maxLevelSoldier`, `g_maxLevelCovertOp` | `6` | Anzahl der verfügbaren Stufen einschließlich Stufe null. `4` erlaubt Stufen 0–3, `6` erlaubt 0–5, `0` oder `1` sperrt Aufstiege. Die vorhandenen `g_levels_*` regeln weiterhin die XP-Schwellen. |
| `n_noSkillUpgrades` | `0` | `1` setzt Skillstufen und Rang aller Spieler auf null. Die XP bleiben erhalten. Nach Aufheben der Sperre werden die Stufen aus den Punkten neu berechnet. |
| `g_maxXP` | `-1` | Für die Prüfung zählt der ganzzahlige Spielstand vor der Gutschrift plus die ungerundete, zugelassene Gutschrift. Ab der Schwelle werden persönliche XP, Skillstufen und Rang zurückgesetzt. Die Team-XP bleiben gutgeschrieben. Negative Werte deaktivieren die Regel, bei `0` erfolgt der Reset ohne Meldung. Die bisherigen Regeln `g_xpMax` und `g_xpCap` entscheiden zuerst, ob eine Gutschrift zugelassen ist. |
| `g_resetXPMapCount` | `0` | Anzahl gespielter Kartenwahl-Runden je Zyklus. Nach der letzten Runde startet die nächste Karte mit frischen persönlichen XP und Waffenstatistiken, sofern der Wahlmodus weiterhin aktiv ist. Das gilt für Spieltyp 6 sowie für 7 mit `g_TDMOptions`-Bit 8 und 8 mit `g_DMOptions`-Bit 16384. SQLite speichert den Stand über Neustarts. Bit `4` in `g_xpSave` bewahrt XP und Waffenstatistiken am Zyklusende, z. B. `5` für XP-Speicherung mit Ausnahme. |

Bei aktiver XP-Speicherung wird die Rate beim Reconnect einmal auf die verstrichenen Offline-Sekunden angewendet. Untergrenze und Gültigkeitsdauer des XP-Speicherstands gelten weiter. Klassen- und Zuschauerausnahmen gelten im Spiel. Bit `2` beschränkt den Verfall auf die Online-Zeit. Kartenwechsel und wiederholte Authentifizierung erzeugen keine zusätzliche Offline-Zeit. Beim Überspringen der Aufwärmphase bleibt der Rundenzähler stehen. Eine negative Rate erhöht die Punkte unabhängig von der Gesamt-XP-Schwelle. Die nächste reguläre Gutschrift prüft sie wieder.

Mit `g_XPDecay 79`, `g_XPDecayRate 0.125` und `g_XPDecayFloor 10` verliert jeder betroffene Skill je Minute höchstens 7,5 XP. Zuschauer, der aktuelle Klassenskill und Battle Sense sind geschützt. Die Kartenwahl zeigt die Position im aktiven Reset-Zyklus und kündigt den Reset für die nächste Karte an. GUIDs, Adminlevel und Kartenrekorde bleiben erhalten.

## Adminsuche und Einzelrechte

`!userlist name Jay level 4` kombiniert Namens- und Levelfilter. `ip` und `mac` durchsuchen die letzte authentifizierte Verbindung. Ältere Konten erhalten diese Angaben beim nächsten Login. Die MAC stammt vom Client und kann fehlen. Für die Suche nach Adressen die Serverkonsole oder einen stillen Adminaufruf verwenden. Ein mit `say` gesendeter Befehl erscheint im Chat.

`!banlist -banner Jay -reason spam` sucht aktive Bans. `!showbans` verwendet das Recht `C/banlist`. Eine vorangestellte Ban-ID begrenzt die absteigende Liste auf diese und ältere IDs. `-page N` springt in beiden Listen direkt auf die gewünschte Seite. `!page next` und `!page prev` behalten alle Filter bei.

| Recht | Wirkung |
|---|---|
| `B/noVoteLimit` | Hebt die persönliche Obergrenze für neue Votes auf. Die Freigabe der Vote-Art bleibt erforderlich. |
| `B/noVote` | Sperrt neue öffentliche Spielervotes. |
| `B/noPm` | Sperrt das Senden privater Nachrichten. |
| `B/pmSpec` | Sendet einem Zuschauer Kopien zugestellter Privatnachrichten. Das bisherige `B/specChat` regelt den Teamchat. |
| `B/incognito` | Öffentliche Spielerlisten, `!admintest -all` und die Begrüßung verwenden Level 0. Die Konsole sieht das echte Level. |
| `B/immunity` | Schützt vor Teamkillbeschwerden und dem automatischen Teamschaden-Kick. |

`noVote`, `noPm`, `pmSpec`, `incognito` und `immunity` werden einzeln vergeben, beispielsweise mit `!levedit 5 -acl +B/incognito`. `C/swap_restart` erlaubt den Teamtausch mit Neustart auch im Warmup.

## Server rules, announcements and moderation

| Setting | Default | Effect |
|---|---|---|
| `g_censorNames` | Empty | Comma- or space-separated terms. Connects and renames mask matching substrings after removing colors and folding case. Unmatched names keep their spelling and colors. Empty disables the filter. |
| `g_censorMuteTime` | `-1` | With `g_censorPenalty` bit 8, `-1` inherits `g_muteTime`. Positive seconds or a descending duration such as `1h30m` applies to the next language violation. Zero, invalid text or values above 2,147,483,647 seconds skip that mute. Existing sanctions keep their expiry. |
| `g_rulesFile` | Empty | Loose JSON filename in the server's `xmod/` directory or relative path to a legacy `.txt` file. Leave empty to disable rules. |
| `g_bannerFile` | Empty | File entries rotate through the existing banner display. Set `g_bannerTime` in seconds (minimum 5). `g_bannerLocation` selects chat (0), popup (1), center (2), console (3) or banner (4). Empty uses existing numbered banners. |

### Server and clan rules

Copy `server-rules.example.json` to `xmod/server-rules.json` on the server. Keep it outside the client PK3. Use a simple filename without a directory. Xmod looks in the server's mod folder under `fs_homepath` first, then under `fs_basepath` if the file is absent. Add this line to `xmod.cfg` and edit the example lists in your copy.

```text
set g_rulesFile "server-rules.json"
```

The release includes this example for `server-rules.json`.

```json
{
  "rules": {
    "title": "Server rules",
    "level": 0,
    "items": [
      "Treat other players with respect.",
      "^3Play the objective.^7 Help your team and avoid team damage."
    ]
  },
  "clan_rules": {
    "title": "Clan rules",
    "level": 7,
    "items": [
      "Welcome new players and help them learn the map.",
      "Include a reason when you issue a warning."
    ]
  }
}
```

Open **Esc → Server-Rules** to read the public rules. With `g_admin 1` and at least one clan rule, the server also provides **Clan-Rules** to players with an admin level of 7 or higher. Each request fetches at most 384 bytes of rule text and checks the current level. The menu fetches more only when needed as you scroll. Keep passwords and other secrets out of both sections. Recipients can save the text or record it in a demo.

- Use the required `rules` section for everyone and the optional `clan_rules` section for members. The server enforces fixed access levels. If included, `level` must be the integer `0` for `rules` and `7` for `clan_rules`.
- Put one nonblank string per rule in each `items` array. Xmod numbers the entries in order, starting at 1 in each section. ET color codes are supported.
- Keep the JSON file within 64 KiB. Each section allows up to 256 rules of up to 1,024 bytes each and an optional `title` of up to 64 bytes. Avoid control characters, including line breaks, inside strings.

`/rules` prints all public rules in the requesting player's console in small blocks. Use `/rules 2` for the second page of five rules. A new filename takes effect on the next request. To reload edits at the same path, run `!dbload` or change the map.

If the server reports `Invalid or unavailable rules JSON. No rules published.`, check the filename, permissions and JSON syntax in both sections. Unknown fields or an invalid section prevent the entire file from loading. A broken copy under `fs_homepath` also prevents fallback to `fs_basepath`.

### Plain text rules and announcements

For public rules only, you can still copy `server-rules.example.txt` to `xmod/server-rules.txt` and set `g_rulesFile "server-rules.txt"`. Use one line per rule. Keep any numbering and ET color codes you want in the console output. Blank lines separate groups. Xmod skips rules longer than 1,024 bytes and logs the file and line number.

Use `announcements.example.txt` as a starting point for `g_bannerFile`. Banners allow 240 bytes per entry and ignore blank lines. Both text files allow up to 256 entries and 64 KiB each. Lines starting with `#` or `//` are comments.

### N!tmod configuration migration

- A N!tmod `g_defaultMute 3600` corresponds to Xmod `g_muteTime 1h`. Xmod's default `0` means permanent for ordinary admin mutes. Set a separate language duration to avoid inheriting it.
- N!tmod exempts active players with inactivity protection when bit 4 is **clear**. Xmod exempts them when it is **set**. Configure that bit independently of spectator flags.
- With suicide assists enabled, N!tmod can deduct Battle Sense XP from the helper. Xmod awards positive XP and evaluates each helper's damage separately. Leave the suicide-assist bit off to avoid that difference.
- N!tmod `g_msgs` specifies seconds. Xmod `g_banners` specifies a count. Transfer the interval to `g_bannerTime` and the texts to the announcement file or `g_banner1` onward.
- Xmod applies `g_floodProtect`, `g_floodThreshold` (messages per second) and `g_floodWait` (milliseconds between messages) across public chat, PMs, mail and voice. `!nospam` is a separate per-account restriction.

## Local player mail

Set `g_userMail 1` to enable mail on this server (default 0). Players use their authenticated Xmod account. Account IDs remain stable across name changes. These are the N!tmod command names, with local Xmod accounts as recipients.

| Command | Action |
|---|---|
| `/mailto #23 See you on Radar` | Send to account 23, including when offline. An exact, unique stored account name is also accepted. Quote names containing spaces. |
| `/checkmails` | Read the newest five messages. Use the displayed cursor for older mail. |
| `/deletemail 17` | Delete message 17 from your own inbox. |

Mail persists in the server's SQLite database. Each inbox holds 100 messages of up to 480 bytes each. Mutes, private-message restrictions and the shared chat throttle apply to sending. Deleting an account clears its inbox.

## Combat statistics

Open the intermission player tab with the mouse or use `/roundStats [slot]`. It shows the selected player's head, arm, torso and leg hits against live opponents during the current round. An unused slot or an unanswered request cannot supply another player's figures. Older servers provide the existing weapon table.

- `!smgstats` lists connected players with MP40, Thompson, Sten or PPSH activity. Rows are ordered by kills, then hits and slot. `!stats [player]` still shows individual round totals.
- Enable **Round Combat Stats** in Xmod display settings or set `cg_drawRoundStats 1` for current kills, deaths, spree, head hits and combined non-head hits. Following spectators see the followed player's figures.
- Set `g_playerProfiles 1` to collect lifetime totals in the local server database after GUID authentication. Players read their own totals with `/profileStats`. The default is off. Writes are batched every ten seconds and flushed at orderly shutdown. These totals count events while collection is enabled, independently of XP or map records.

## Offline migration from N!tmod

Use Python 3.9 or later and the supplied `import_nitmod.py` from the Windows or Unix release. Start Xmod once to create its database. Stop both servers or use consistent offline SQLite backups. Keep the original databases and the active Xmod level file for rollback.

1. Prepare `ids.csv` with the header `nitmod_guid,xmod_guid`. Enter the verified full 32-digit N!tmod GUID and the 40-digit Xmod GUID exactly as stored by the authenticated client. The importer reports collisions between eight-digit IDs.
2. Review the active N!tmod level file (including the latest committed file under `levels.db.d` when applicable) and Xmod's `level.db`. Define the intended target roles in Xmod first. Create `roles.csv` with the header `nitmod_level,level_flags,user_flags,xmod_level`. One row maps one exact combination of inherited and personal flags. For example, `3,help listplayers,warn,57` assigns that profile to an existing Xmod level 57. Review its effective permissions, including group grants. Every distinct personal flag set needs an explicit row. The importer prints each selected level's ACL.
3. Preview the import. The tool stages a private SQLite copy and reports account updates, skipped records and active sanctions. Add `--update-existing` only to replace roles and supplied XP on existing accounts.

```text
python import_nitmod.py --source nitmod.sqlite --target users.sqlite --ids ids.csv --roles roles.csv --nitmod-levels levels.db --xmod-levels level.db --timezone Europe/Berlin
```

Add `--output migrated.sqlite` to publish a new database. The source and target remain available. On systems without the IANA timezone data, install the Python `tzdata` package or use a verified fixed offset such as `--utc-offset +0100` for saves using that offset. Issue times in a daylight-saving overlap require an explicit offset. Ban and mute expiry values are already Unix timestamps. Switch the stopped server's `g_userConfig` to the new database and start it with the reviewed `level.db`.

Existing XP is retained when the source has no XP payload. A permanent or longer existing mute takes precedence. Expired sanctions are counted. The importer binds sanctions to the mapped GUID and leaves IP/MAC-only cases for operator review. To publish a selected subset after reviewing the counts, add `--allow-unmapped`. Re-importing the same snapshot keeps later Xmod changes and lifted penalties. The migration journal stores the mapping and detects changed records on a retry. The import covers account name on new accounts, role, seven skills, last-seen time, GUID bans and mutes. Credentials, greeting overrides, IP and hardware identity remain outside its scope.

## Player tools

- In HUD options, click the crosshair preview to cycle through 16 designs. The six additional designs use the existing primary and secondary color controls.
- Use `/timerSet 30` to start a repeating 30-second estimate of enemy reinforcements. Periods from 1 to 60 seconds are supported. Press a key bound to `resetTimer` when you observe a spawn. Use `/timerSet` without arguments to hide it. The estimate appears beside the round timer.
- Use `/classmenu` in a playing team to select a class and primary weapon by number or mouse. `/class engineer 2` selects the engineer's second primary slot directly. Class caps, weapon restrictions and war-mode loadouts also apply here. Bind the menu under Xmod **Tweaks/Misc**.
- Under **Obituary Location**, choose the left popup, chat, console only, attacker first or victim first. Both graphical orders place the weapon icon between names. The obituary filter applies in each mode.
- Set **Load Profiles** in Xmod **Tweaks/Misc** or use `cg_autoexec`. Add 1 for map, 2 for class and 4 for team profiles. The default is 0. Put optional files in the local mod directory. A map loads `autoexec_<map>.cfg` or the fallback `autoexec_default.cfg`. On spawn, a changed class loads `autoexec_Soldier.cfg`, `autoexec_Medic.cfg`, `autoexec_Engineer.cfg`, `autoexec_Fieldops.cfg` or `autoexec_Covertops.cfg`. A changed team then loads `autoexec_axis.cfg`, `autoexec_allies.cfg` or `autoexec_spectator.cfg`. Revives and following another player skip these spawn profiles.


Xmod forces the engine setting `sv_floodProtect` to read-only `0`, including when the mod flood protection is disabled. Control player-message protection with `g_floodProtect`, `g_floodThreshold` and `g_floodWait`. NCS acknowledgements, authentication and JXAC replies bypass this player-message limit and keep their protocol-specific validation and bounds. Flood notices are limited to one per second. A positive threshold and a wait above 500 ms are recommended for public servers. Existing explicit `g_floodProtect 0` settings remain disabled until changed.

Xmod setzt den Engine-Wert `sv_floodProtect` schreibgeschützt auf `0`, auch bei ausgeschaltetem Mod-Floodschutz. Der Nachrichtenschutz wird über `g_floodProtect`, `g_floodThreshold` und `g_floodWait` gesteuert. NCS-Bestätigungen, Authentifizierung und JXAC-Antworten umgehen dieses Nachrichtenlimit und behalten ihre eigenen Protokollprüfungen und Grenzen. Flood-Hinweise erscheinen höchstens einmal pro Sekunde. Für öffentliche Server werden ein positives Nachrichtenlimit und ein Abstand über 500 ms empfohlen. Bereits ausdrücklich gesetztes `g_floodProtect 0` bleibt bis zur Änderung deaktiviert.
