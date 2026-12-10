# Adminbefehle und Lua-Schnittstelle im Einzelvergleich

## Alle 78 N!tmod-Adminbefehle

Die Namen und Aufrufargumente stammen aus der am Originalmodul abgeglichenen Befehlstabelle. Die Xmod-Verweise führen zu den jeweiligen Implementierungen. **Gleicher Name** bedeutet, dass ein C++-Handler existiert. Eine Gleichheit aller Parameter, Texte, Rechte und Nebenwirkungen erfordert Laufzeitproben. [Originaltabelle](https://github.com/jay1110/nitmod-master/blob/54cffb137c156b14ef329b0e9e8558ba2f000c22/src_2.60/game/nitmod_admin_commands.h#L1) · [N!tmod-Dispatcher](https://github.com/jay1110/nitmod-master/blob/54cffb137c156b14ef329b0e9e8558ba2f000c22/src_2.60/game/g_nitmod_admin.c#L1430) · [Xmod-Builtins](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/static.cpp#L235)

| N!tmod | N!tmod-Argumente | Xmod | Befund |
|---|---|---|---|
| `!about` | – | [`!about`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/About.cpp#L8) | Gleicher Name. |
| `!admintest` | – | [`!admintest`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/AdminTest.cpp#L8) | Gleicher Name. |
| `!ammopack` | `[name\|slot#]` | `!ammopack` | Legt bei einem Spieler ein Munitionspack ab. Ohne Ziel wird beim Ausführenden abgelegt. |
| `!ban` | `[name\|slot#] (time) (reason)` | [`!ban`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Ban.cpp#L9) | Sperren mit Grund und Dauer. Xmod verwendet sein eigenes GUID-/HWID-/IP-Datenmodell. |
| `!banguid` | `[UserID]` | [`!banuser`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/BanUser.cpp#L8) | Offline-Ban mit Xmod-Benutzerkennung. Die letzten acht Zeichen einer NGUID sind ein anderes Schlüsselformat. |
| `!blind` | `[name\|slot#\|-1]` | `!blind` | Verdunkelt die Ansicht eines Teamspielers oder aller zulässigen Teamspieler (-1). |
| `!burn` | `[name\|slot#]` | `!burn` | Eigenes Befehlsrecht. Ein eindeutiger Spielername oder Slot wählt eine Person, -1 alle aktiven Spieler bis zum eigenen Adminlevel. |
| `!cancelvote` | – | [`!cancelvote`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/CancelVote.cpp#L8) | Gleicher Name. |
| `!crazygravity` | `[0\|1]` | [`!crazygravity`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/CrazyGravity.cpp#L8) | Gleicher Name. |
| `!dbsave` | – | [`!dbsave`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/DbSave.cpp#L9) | Xmod speichert den Zustand seines Adminsystems, SQLite schreibt Benutzerdaten laufend. Die Originalhilfe nennt MySQL, der rekonstruierte N!tmod-Handler speichert den Zustand der Sanktionen über das Datenbanksystem. |
| `!delrecords` | `[map_name\|DELETEALL]` | `!delrecords` | Löscht die drei Rekordarten einer Karte oder aller Karten über ein eigenes Recht. |
| `!disguise` | `[name\|slot#] (class letter/number)` | `!disguise` | Vergibt eine Klassenverkleidung nach Buchstabe oder Nummer. -1 entfernt sie. |
| `!disorient` | `[name\|slot#]` | [`!disorient`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Disorient.cpp#L8) | Gleicher Name. |
| `!finger` | `[name\|slot#]` | [`!finger`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Finger.cpp#L9) | Detaillierte Spieleranzeige auf Basis der mod-eigenen Identität. |
| `!fling` | `(name\|slot#)` | [`!fling`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Fling.cpp#L8) | Xmod führt die Gruppenvariante über !flinga aus. |
| `!freeze` | `[name\|slot#\|-1]` | [`!freeze`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Freeze.cpp#L8) | Xmod fordert einen Einzelspieler und unterstützt eine Dauer. N!tmod dokumentiert zusätzlich -1 für alle. |
| `!gibme` | – | `!gibme` | Gibt dem Ausführenden den sofortigen Selbsttod. Die Sperren für Selbstkills gelten weiterhin. |
| `!give` | `[name\|slot#] [item/thing]` | `!give` | Gezielte Vergabe von Gegenständen, Gesundheit, Munition, Schlüsseln, Ladung und Skills. Das eigene /give erfordert weiterhin Cheats. |
| `!glow` | `[name\|slot#\|-1]` | [`!glow`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Glow.cpp#L8) | Xmod schaltet einen globalen Effekt bzw. zeigt dessen Status. N!tmod nimmt einzelne Ziele oder -1 an. |
| `!help` | `(command)` | [`!help`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Help.cpp#L8) | Gleicher Name. |
| `!kick` | `[name\|slot#] (reason)` | [`!kick`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Kick.cpp#L8) | Gleicher Name. |
| `!launch` | `(name\|slot#)` | [`!launch`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Launch.cpp#L8) | Xmod führt die Gruppenvariante über !launcha aus. |
| `!levadd` | `[level#]` | [`!levadd`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/LevAdd.cpp#L8) | Gleicher Name. |
| `!levdelete` | `[level#] (MigrateUsersToLevel#)` | [`!levdelete`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/LevDelete.cpp#L8) | Migriert Online- und Offlinekonten und entfernt die alte Leveldefinition. |
| `!levedit` | `([level] [grant\|revoke\|name\|gtext\|gsound] [arguments]` | [`!levedit`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/LevEdit.cpp#L8) | Beide bearbeiten Rechte und Begrüßungen. Xmod verwendet -acl, -name, -gtext und -gaudio. |
| `!levinfo` | `[level]` | [`!levinfo`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/LevInfo.cpp#L8) | Gleicher Name. |
| `!levlist` | – | [`!levlist`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/LevList.cpp#L8) | Gleicher Name. |
| `!listplayers` | – | [`!listplayers`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/ListPlayers.cpp#L78) | Gleicher Name. |
| `!lock` | `[r\|b\|s\|all]` | [`!lock`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Lock.cpp#L8) | Gleicher Name. |
| `!medpack` | `[name\|slot#]` | `!medpack` | Legt ein Gesundheitspack beim Ziel oder beim Ausführenden ab. |
| `!mute` | `[name\|slot#]` | [`!mute`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Mute.cpp#L8) | Beide sperren den Chat. Ziel, Dauer und Ablauf gehören in den Persistenztest. |
| `!nade` | `[name\|slot#\|-1] (grenades)` | `!nade` | Wirft die gewählte Anzahl Spielgranaten an der Position des Ziels. -1 wählt alle Teamspieler. |
| `!news` | `(mapname)` | [`!news`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/News.cpp#L8) | Gleicher Name. |
| `!nextmap` | – | [`!nextmap`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/NextMap.cpp#L8) | Gleicher Name. |
| `!orient` | `[name\|slot#]` | [`!orient`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Orient.cpp#L8) | Gleicher Name. |
| `!pants` | `(name\|slot#)` | [`!pants`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Pants.cpp#L8) | Gleicher Name. |
| `!panzerwar` | `(1\|on\|0\|off)` | [`!panzerwar`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/PanzerWar.cpp#L8) | Gleicher Name. |
| `!passvote` | – | `!passvote` | Seit D1 eigenes Adminrecht für die sofortige Annahme der laufenden öffentlichen Abstimmung. |
| `!pause` | – | [`!pause`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Pause.cpp#L8) | Gleicher Name. |
| `!pip` | `[name\|slot#\|-1]` | [`!pip`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Pip.cpp#L8) | Xmod verwendet einen Spielerfilter. Das N!tmod-Zielformat -1 ist separat zu testen. |
| `!poison` | `[name\|slot#]` | `!poison` | Ein eindeutiger Name oder Slot wählt einen lebenden Spieler. Das Ziel erhält den Xmod-Gifteffekt. |
| `!pop` | `[name\|slot#\|-1]` | [`!pop`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Pop.cpp#L8) | Xmod verwendet einen Spielerfilter. Das N!tmod-Zielformat -1 ist separat zu testen. |
| `!put` | `[name\|slot#] [r\|b\|s]` | [`!putteam`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/PutTeam.cpp#L8) | Die eindeutige Kurzform !put erreicht !putteam im Standardregister. Ein gleich beginnender Custom-Befehl kann die Kurzform mehrdeutig machen. |
| `!readconfig` | – | [`!dbload`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/DbLoad.cpp#L10) | Lädt Level- und Kommandodateien neu. Xmod lädt u. a. zusätzlich Karten und Zensurliste. N!tmod lädt auch eigene Votings. |
| `!records` | – | [`!records`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Records.cpp#L5) | Zeigt Frag-, Killserien- und Wiederbelebungsrekord. |
| `!rename` | `[name\|slot#] [new name]` | [`!rename`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Rename.cpp#L8) | Gleicher Name. |
| `!reset` | – | [`!reset`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Reset.cpp#L8) | Gleicher Name. |
| `!resetmyxp` | – | [`!resetmyxp`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/ResetmyXp.cpp#L8) | Gleicher Name. |
| `!resetxp` | `[name\|slot#] (reason)` | [`!resetxp`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/ResetXp.cpp#L8) | Gleicher Name. |
| `!restart` | – | [`!restart`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Restart.cpp#L8) | Gleicher Name. |
| `!revive` | `[name\|slot#]` | [`!revive`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Revive.cpp#L8) | Gleicher Name. |
| `!seen` | `[UserID]` | [`!seen`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Seen.cpp#L9) | Letzte Sichtung anhand der jeweiligen Benutzerkennung. |
| `!setlevel` | `[name\|slot#] [level]` | [`!setlevel`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/SetLevel.cpp#L10) | Gleicher Name. |
| `!showbans` | `(start at ban#) ((banner) (banner's name)) ((find) (banned player)) ((reason) (reason for ban))` | [`!banlist`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/BanList.cpp#L9) | Aktive Bans. Seit D1 kombiniert Xmod Name, Ersteller und Grund. `!showbans` verwendet dasselbe Recht. Eine vorangestellte Xmod-Ban-ID startet die absteigende Liste ab dieser ID. `-page N` und `!page next/prev` blättern im Filterergebnis. |
| `!shuffle` | – | [`!shuffle`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Shuffle.cpp#L8) | Gleicher Name. |
| `!slap` | `[name\|slot#] (damage)` | [`!slap`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Slap.cpp#L8) | Gleicher Name. |
| `!sniperwar` | `(1\|on\|0\|off)` | [`!sniperwar`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/SniperWar.cpp#L8) | Gleicher Name. |
| `!spec` | `[name\|slot#]` | [`!spec`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Spec.cpp#L8) | Gleicher Name. |
| `!spec999` | – | [`!spec999`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Spec999.cpp#L8) | Gleicher Name. |
| `!splat` | `[name\|slot#]` | [`!splat`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Splat.cpp#L8) | Gleicher Name. |
| `!splata` | – | [`!splata`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Splata.cpp#L8) | Gleicher Name. |
| `!stats` | – | [`!stats`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Stats.cpp#L4) | N!tmod vergleicht SMG-Statistiken verbundener Spieler. Xmod zeigt die laufende Runde eines bestimmten Spielers. |
| `!swap` | – | [`!swap`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Swap.cpp#L8) | Gleicher Name. |
| `!swap_restart` | – | [`!swap`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Swap.cpp#L8) | !swap ruft Svcmd_SwapTeams_f auf. Im laufenden Spiel löst dieser Pfad einen Matchreset aus, in der Aufwärmphase nur den Teamtausch. `!swap_restart` besitzt ein eigenes Recht und startet auch im Warmup die Partie neu. |
| `!throw` | `(name\|slot#)` | [`!throw`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Throw.cpp#L8) | Xmod führt die Gruppenvariante über !throwa aus. |
| `!time` | – | [`!time`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Time.cpp#L8) | Gleicher Name. |
| `!unban` | `[ban#]` | [`!unban`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Unban.cpp#L9) | Beide heben Sperren auf. IDs sind an die jeweilige Datenbank gebunden. |
| `!unblind` | `[name\|slot#\|-1]` | `!unblind` | Gibt die Sicht eines Spielers oder aller zulässigen Betroffenen wieder frei. |
| `!unfreeze` | `[name\|slot#\|-1]` | [`!unfreeze`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Unfreeze.cpp#L8) | Xmod löst die Sperre eines Einzelspielers. N!tmod dokumentiert zusätzlich -1. |
| `!unlock` | `[r\|b\|s\|all]` | [`!unlock`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Unlock.cpp#L8) | Gleicher Name. |
| `!unmute` | `[name\|slot#]` | [`!unmute`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Unmute.cpp#L8) | Gleicher Name. |
| `!unpause` | – | [`!unpause`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Unpause.cpp#L8) | Gleicher Name. |
| `!uptime` | – | [`!uptime`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/Uptime.cpp#L8) | Gleicher Name. |
| `!userdelete` | `[UserID]` | [`!userdelete`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/UserDelete.cpp#L9) | Gleicher Name. |
| `!useredit` | `[UserID] [grant\|revoke\|level\|gtext\|gsound] [arguments]` | [`!useredit`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/UserEdit.cpp#L8) | Xmod verwendet -acl, -level, -gtext und -gaudio und verwaltet zusätzlich Notizen. |
| `!userinfo` | `[UserID]` | [`!userinfo`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/UserInfo.cpp#L8) | Xmod-Benutzerkennung und Datenbankschema gelten auch beim Offline-Nachschlagen. |
| `!userlist` | `[name\|level\|ip\|mac] [argument] (page) oder [page]` | [`!userlist`](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/UserList.cpp#L9) | Name, Level, IP und MAC sind kombinierbar, etwa `!userlist level 4 name Jay 2`. IP und MAC stammen aus der letzten authentifizierten Verbindung seit dem Update. `!page next`, `!page prev` und `!page N` verwenden dieselben Filter und prüfen das Recht erneut. |
| `!warn` | `[name\|slot#] [reason]` | `!warn` | Seit D1 als eigenes Adminrecht verfügbar. |

## OSP-Kommandos für Spieler und Schiedsrichter

Die originale OSP-Tabelle enthält **37** Namen. Die aktive Xmod-Tabelle enthält **31** davon. Einige Einträge registrieren die Hilfe für Clientfunktionen. [N!tmod](https://github.com/jay1110/nitmod-master/blob/54cffb137c156b14ef329b0e9e8558ba2f000c22/src_2.60/game/g_cmds_ext.c#L50) · [Xmod](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/g_cmds_ext.cpp#L26)

`+stats`, `+topshots`, `?`, `autorecord`, `autoscreenshot`, `bottomshots`, `callvote`, `commands`, `currenttime`, `follow`, `lock`, `notready`, `pause`, `players`, `ready`, `readyteam`, `ref`, `say_teamnl`, `scores`, `specinvite`, `speclock`, `specunlock`, `statsall`, `statsdump`, `stoprecord`, `team`, `topshots`, `unlock`, `unpause`, `unready`, `weaponstats`.

Weitere Originaleinträge sind `cheaters`, `sclogin`, `sclogout`, `setclass`, `sslogin`, `sslogout`. Xmod verarbeitet `sclogin` und `sclogout` direkt im Spieler-Dispatcher. `setclass` ist in der Xmod-OSP-Tabelle auskommentiert. `sslogin` und `sslogout` gehören zu SecureShrub. `cheaters` listet Meldungen in N!tmod. Xmod-Administratoren haben `!jxac_status` mit abweichender Reichweite. Beide Mods unterstützen die Pausenaliase `timein` und `timeout`. [Xmod-Spielerkommandos](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/g_cmds.cpp#L3845) · [Xmod-Status](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/cmd/JxacStatus.cpp)

## Lua-Namen im globalen Objekt `et`

**56** Funktionen in der rekonstruierten N!tmod-Registrierung, seit D2 alle **56** identisch geschriebenen Namen in Xmods `etlib`. Lua unterscheidet Groß- und Kleinschreibung. [N!tmod](https://github.com/jay1110/nitmod-master/blob/54cffb137c156b14ef329b0e9e8558ba2f000c22/src_2.60/game/g_nitmod_lua.c#L512) · [Xmod](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/g_lua.cpp#L3661)

**Gleicher öffentlicher Name**

`ClientNumberFromString`, `ClientUserinfoChanged`, `ConcatArgs`, `FindMod`, `FindSelf`, `G_AddEvent`, `G_AddSkillPoints`, `G_ClientSound`, `G_Damage`, `G_EntitiesFree`, `G_FreeEntity`, `G_GetSpawnVar`, `G_globalSound`, `G_LogPrint`, `G_LoseSkillPoints`, `G_ModelIndex`, `G_Print`, `G_Say`, `G_SetSpawnVar`, `G_shrubbot_level`, `G_Sound`, `G_SoundIndex`, `G_Spawn`, `G_TempEntity`, `G_XP_Set`, `gentity_get`, `gentity_set`, `Info_RemoveKey`, `Info_SetValueForKey`, `Info_ValueForKey`, `IPCSend`, `Q_CleanStr`, `RegisterModname`, `trap_Argc`, `trap_Argv`, `trap_Cvar_Get`, `trap_Cvar_Set`, `trap_DropClient`, `trap_FS_FCloseFile`, `trap_FS_FOpenFile`, `trap_FS_Read`, `trap_FS_Rename`, `trap_FS_Write`, `trap_GetConfigstring`, `trap_GetUserinfo`, `trap_LinkEntity`, `trap_Milliseconds`, `trap_SendConsoleCommand`, `trap_SendServerCommand`, `trap_SetConfigstring`, `trap_SetUserinfo`, `trap_UnlinkEntity`.

**In D2 ergänzte N!tmod-Namen**

`ClientIsFlooding`, `G_AdminLevelName`, `G_PlayerCount`, `G_shrubbot_permission`.

**Xmod-spezifische Registrierungen gegenüber dieser Tabelle**

`abs`, `acos`, `AddWeaponToPlayer`, `AngleVectors`, `asin`, `atan`, `atan2`, `ceil`, `cos`, `CrossProduct`, `Distance`, `DotProduct`, `floor`, `G_Activate`, `G_ClientHasWeapon`, `G_ClientIsBot`, `G_ClientKill`, `G_ClientSetGodmode`, `G_ClientSetNoclip`, `G_CreateEntity`, `G_DeathsGet`, `G_DeathsSet`, `G_DeleteEntity`, `G_EndRound`, `G_Find`, `G_FindByTargetname`, `G_FireTeamCount`, `G_GetAmmo`, `G_GetAngles`, `G_GetBotEntity`, `G_GetBoundingBox`, `G_GetClientClass`, `G_GetClientGuid`, `G_GetClientLevel`, `G_GetClientName`, `G_GetClientPing`, `G_GetClientTeam`, `G_GetEntHealth`, `G_GetEntInuse`, `G_GetEntityClassname`, `G_GetEntityContents`, `G_GetEntityFlag`, `G_GetEntityModel`, `G_GetEntitySvFlags`, `G_GetEntityTargetname`, `G_GetGametype`, `G_GetGravity`, `G_GetMapName`, `G_GetOrigin`, `G_GetPlayerIP`, `G_GetPlayerMaxPackets`, `G_GetPlayerRate`, `G_GetPlayerRespawnTime`, `G_GetPlayerSnaps`, `G_GetPlayerStat`, `G_GetPlayerTimeRun`, `G_GetPowerup`, `G_GetRealTime`, `G_GetServerTime`, `G_GetSpeed`, `G_Gib`, `G_HeadshotsGet`, `G_HeadshotsSet`, `G_HistoricalTrace`, `G_IsClientAlive`, `G_IsClientConnected`, `G_IsClientDead`, `G_IsClientSpectator`, `G_IsPlayerMuted`, `G_IsVotingEnabled`, `G_IterateEntities`, `G_KillsGet`, `G_KillsSet`, `G_MatchIsIntermission`, `G_MatchIsPaused`, `G_MatchIsWarmup`, `G_NextMap`, `G_PopupMessage`, `G_PrintBanner`, `G_PrintCenter`, `G_PushDyno`, `G_Random`, `G_RandomInt`, `G_ResetXP`, `G_RestartMap`, `G_RevivesGet`, `G_RevivesSet`, `G_ScoreGet`, `G_ScoreSet`, `G_SetAmmo`, `G_SetAngles`, `G_SetBoundingBox`, `G_SetClientTeam`, `G_SetClipAmmo`, `G_SetEntHealth`, `G_SetEntityClassname`, `G_SetEntityContents`, `G_SetEntityFlag`, `G_SetEntityModel`, `G_SetEntitySvFlags`, `G_SetEntityTargetname`, `G_SetEntityThink`, `G_SetEntState`, `G_SetGlobalFog`, `G_SetGravity`, `G_SetNextThinkTime`, `G_SetOrigin`, `G_SetPlayerRespawnTime`, `G_SetPlayerStat`, `G_SetPowerup`, `G_SetSpeed`, `G_SetTimeLimit`, `G_SetWinner`, `G_ShaderRemap`, `G_ShaderRemapFlush`, `G_SpawnInfo`, `G_TeamDamageGet`, `G_TeamDamageSet`, `G_TeamKillsGet`, `G_TeamKillsSet`, `G_TimeLimit`, `G_UseEntity`, `GetCurrentWeapon`, `GetLevelTime`, `GetMaxClients`, `GetNumAliveAllies`, `GetNumAliveAxis`, `GetNumAlivePlayers`, `GetNumClients`, `GetNumPlayingClients`, `GetPlayerSkill`, `GetPlayerXP`, `InPVS`, `isBitSet`, `MutePlayer`, `playerstate_get`, `playerstate_set`, `pow`, `RemoveWeaponFromPlayer`, `sin`, `sqrt`, `tan`, `trap_FS_GetFileList`, `trap_PointContents`, `trap_Trace`, `UnmutePlayer`, `VectorAdd`, `VectorLength`, `VectorMA`, `VectorNormalize`, `VectorScale`, `VectorSubtract`.

## Genaue Feldabdeckung für bestehende Lua-Skripte

Der Stand vor D2 ist unten als Vergleichsbasis festgehalten. Der aktuelle Server unterstützt alle **184** Einträge der [Feldtabelle](../../src/game/g_lua_entityfields.h), einschließlich beider Bedeutungen von `origin`. Verglichen wurde jedes Feld mit den expliziten Feldzweigen in Xmods `et.gentity_get` und `et.gentity_set`, ohne Beachtung der Großschreibung. Die untenstehenden Zugriffsrichtungen gelten für Xmod. Auf N!tmod-Seite legen Typ und Schreibschutz pro Feld weitere Grenzen fest. Andere Xmod-APIs wie `playerstate_get` können Daten separat zugänglich machen. [N!tmod-Feldtabelle](https://github.com/jay1110/nitmod-master/blob/54cffb137c156b14ef329b0e9e8558ba2f000c22/src_2.60/game/nitmod_lua_fields.h#L1) · [Xmod-Leser](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/g_lua.cpp#L657) · [Xmod-Schreiber](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/g_lua.cpp#L790)

**Lesen und schreiben (20)**

`clipmask`, `count`, `damage`, `flags`, `health`, `origin`, `origin`, `ps.ammo`, `ps.ammoclip`, `ps.origin`, `ps.persistant`, `ps.powerups`, `ps.stats`, `s.eFlags`, `s.eType`, `s.modelindex`, `s.modelindex2`, `s.teamNum`, `s.weapon`, `spawnflags`.

**Nur lesen (10)**

`classname`, `inuse`, `pers.netname`, `s.clientNum`, `s.number`, `sess.playerType`, `sess.playerWeapon`, `sess.sessionTeam`, `target`, `targetname`.

**Nur schreiben (0)**

–.

**Kein gleichnamiger Feldzweig (154)**

`activator`, `chain`, `client.inactivityTime`, `client.inactivityWarning`, `closespeed`, `count2`, `deathType`, `delay`, `dl_atten`, `dl_color`, `dl_shader`, `dl_stylestring`, `duration`, `end_size`, `enemy`, `harc`, `inactivityTime`, `inactivityWarning`, `isProp`, `item`, `key`, `message`, `methodOfDeath`, `mg42BaseEnt`, `missionLevel`, `model`, `model2`, `nextTrain`, `noise_index`, `pers.applicationClient`, `pers.applicationEndTime`, `pers.autofireteamCreateEndTime`, `pers.autofireteamEndTime`, `pers.autofireteamJoinEndTime`, `pers.complaintClient`, `pers.complaintEndTime`, `pers.complaints`, `pers.connected`, `pers.connectTime`, `pers.enterTime`, `pers.initialSpawn`, `pers.invitationClient`, `pers.invitationEndTime`, `pers.lastammo_client`, `pers.lasthealth_client`, `pers.lastkilled_client`, `pers.lastkiller_client`, `pers.lastReinforceTime`, `pers.lastrevive_client`, `pers.lastSpawnTime`, `pers.localClient`, `pers.propositionClient`, `pers.propositionClient2`, `pers.propositionEndTime`, `pers.ready`, `pers.teamState.state`, `pers.teamVoteCount`, `pers.voteCount`, `prevTrain`, `props_frame_state`, `ps.ping`, `r.absmax`, `r.absmin`, `r.bmodel`, `r.contents`, `r.currentAngles`, `r.currentOrigin`, `r.eventTime`, `r.linkcount`, `r.linked`, `r.maxs`, `r.mins`, `r.ownerNum`, `r.singleClient`, `r.svFlags`, `r.worldflags`, `radius`, `random`, `rotate`, `s.angles`, `s.angles2`, `s.apos`, `s.constantLight`, `s.density`, `s.dl_intensity`, `s.dmgFlags`, `s.effect1Time`, `s.effect2Time`, `s.effect3Time`, `s.eventParm`, `s.frame`, `s.groundEntityNum`, `s.loopSound`, `s.onFireEnd`, `s.onFireStart`, `s.origin`, `s.origin2`, `s.pos`, `s.powerups`, `s.solid`, `s.time`, `s.time2`, `scriptName`, `sess.aWeaponStats`, `sess.damage_given`, `sess.damage_received`, `sess.deaths`, `sess.game_points`, `sess.ignoreClients`, `sess.killingSpree`, `sess.kills`, `sess.latchPlayerType`, `sess.latchPlayerWeapon`, `sess.latchPlayerWeapon2`, `sess.medals`, `sess.muted`, `sess.newton`, `sess.playerWeapon2`, `sess.rank`, `sess.referee`, `sess.rifleNade`, `sess.rounds`, `sess.shoutcaster`, `sess.skill`, `sess.skillpoints`, `sess.spawnObjectiveIndex`, `sess.spec_invite`, `sess.spec_team`, `sess.spectatorClient`, `sess.spectatorState`, `sess.spectatorTime`, `sess.suicides`, `sess.team_damage`, `sess.team_kills`, `sess.uci`, `spawnitem`, `speed`, `splashDamage`, `splashMethodOfDeath`, `splashRadius`, `start_size`, `tagName`, `tagParent`, `takedamage`, `tankLink`, `TargetAngles`, `TargetFlag`, `teamchain`, `teammaster`, `track`, `varc`, `wait`, `waterlevel`, `watertype`.

### Spawnfelder

N!tmods Spawnfeldtabelle enthält **66** Schlüssel. `light` ist als ignoriert markiert. Xmods gleichnamiger Getter liefert immer `nil`, der Setter führt keine Änderung aus. Ein Lua-Skript kann daher beide Funktionen finden und trotzdem wirkungslos bleiben. [N!tmod-Spawnfelder](https://github.com/jay1110/nitmod-master/blob/54cffb137c156b14ef329b0e9e8558ba2f000c22/src_2.60/game/nitmod_lua_spawn_fields.h#L1) · [Xmod-Implementierung](https://github.com/jay1110/xmod/blob/e52c1db6d5d4ef3c0494673b71c1340b6efec9d6/src/game/g_lua.cpp#L2427)

`_color`, `_etxmap_autogeneratedName`, `_etxmap_fixedDuplicatedName`, `allowteams`, `angle`, `angles`, `apos_trDelta`, `apos_trType`, `baseAngle`, `baseOrigin`, `book`, `classname`, `clipmask`, `closespeed`, `color`, `constages`, `contents`, `count`, `count2`, `damageparent`, `degrees`, `delay`, `desstages`, `dmg`, `duration`, `eflags`, `end_size`, `harc`, `health`, `key`, `light`, `maxs`, `message`, `mins`, `missionlevel`, `model`, `model2`, `name`, `numPlayers`, `origin`, `override`, `partofstage`, `popup`, `pos_trDelta`, `pos_trType`, `radius`, `random`, `rotate`, `scriptName`, `shader`, `shard`, `shortname`, `skin`, `spawnflags`, `spawnitem`, `speed`, `start_size`, `stylestring`, `svflags`, `target`, `targetname`, `team`, `time`, `track`, `varc`, `wait`.
