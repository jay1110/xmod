#!/usr/bin/env python3
"""Generate and check the complete Xmod server-cvar template from registrations."""

import argparse
import ast
from dataclasses import dataclass
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
STRING = r'"(?:[^"\\]|\\.)*"'
LEGACY_SETTINGS = {"fraglimit": "g_DMFragLimit", "bot_enable": "omnibot_enable"}
INTERNAL = set(LEGACY_SETTINGS) | {
    "dedicated", "developer", "sv_cheats", "P", "g_currentRound",
    "g_nextTimeLimit", "z_serverflags", "cg_letterbox",
    "nextmap", "nextcampaign", "g_test", "server_autoconfig",
}
HOST_CVARS = {"sv_maxclients", "sv_fps", "sv_maxrate", "url"} | {
    "server_motd" + str(index) for index in range(6)
}
PRIVATE_CVARS = {
    "rconpassword", "g_password", "refereepassword", "sv_privatepassword",
    "g_shoutcastpassword", "g_vpnblockerapikey1", "g_vpnblockerapikey2",
}
# Preserve the previous starter's practical choices in the file owning each
# setting. Any difference from the registered default is explicitly annotated.
STARTER_OVERRIDES = {
    "g_admin": "1", "g_gametype": "2", "g_log": "games.log",
    "g_logOptions": "33", "g_mapScriptDirectory": "mapscripts",
    "g_teamForceBalance": "1", "omnibot_enable": "0",
}
NOTES = {
    "cg_downloadBoost": "Temporary FPS limit during HTTP downloads in the Xmod UI. 0 = off, 1 = 250 FPS, 2 = 500 FPS. Higher or uncapped settings are preserved.",
    "g_doWarmup": "0 starts the warmup countdown automatically. 1 waits for the required players to press F3 (Ready).",
    "g_warmup": "Warmup countdown in seconds. Values below 10, including 0, count down from 10.",
    "g_damageweapons": "Damageable items: 1 grenades, 2 satchels, 4 airstrike markers, 8 smoke,\n16 bombs, 32 tripmines, 64 poison gas, 128 Panzerfaust (if g_missileHealth < 0).",
    "g_friendlyFire": "Add the desired bits: 1 enables team damage, 2 halves damage to teammates, 4 reflects eligible damage to the attacker, 8 allows explosive damage to friendly vehicles, 16 enables knockback on friendly hits, 64 allows landmine damage to teammates. Bits 8 and 64 also work with bit 1 off. Example: 66 allows half landmine damage while friendly bullets cause no damage.",
    "g_reflectFriendlyFire": "Percentage of eligible team damage reflected to the attacker with g_friendlyFire bit 4. Reflection is calculated before bit 2 halves damage to the teammate. Example: with mask 7 and 50 percent, 20 incoming damage costs each player 10 HP.",
    **dict.fromkeys(("g_maxLevelBattleSense", "g_maxLevelEngineer", "g_maxLevelMedic",
                     "g_maxLevelFieldOp", "g_maxLevelLightWeapons", "g_maxLevelSoldier",
                     "g_maxLevelCovertOp"),
                    "Number of available levels including level zero. 0 or 1 disables upgrades for this skill, 4 permits level 3, 6 permits level 5. XP still accrues."),
    "g_XPDecay": "Add 1 to enable XP decay, 2 to exempt offline time, 4 to protect the current class skill, 8 to protect spectators, 16 for active play only, 32 to exempt playing teams during active play, 64 to protect Battle Sense, 128 to protect Light Weapons. LMS is exempt.",
    "g_XPDecayRate": "XP lost per second in each eligible skill, applied every 60 seconds online and once for eligible offline seconds upon reconnect. Zero disables decay; a negative rate adds XP.",
    "g_XPDecayFloor": "Minimum XP retained per skill during decay. Skills below the floor are skipped. A negative floor disables decay.",
    "n_noSkillUpgrades": "Set 1 to suppress all skill levels and rank while retaining XP. Set 0 to use normal thresholds and configured caps.",
    "g_maxXP": "At or above this total on an accepted XP award, reset personal XP, skill levels and rank. -1 disables, 0 resets silently. The credited team XP remains.",
    "g_resetXPMapCount": "Number of completed map-voting rounds per XP and weapon stats reset. 0 disables. Applies in gametype 6 and in TDM/DM with map voting enabled. Requires SQLite.",
    "g_xpSave": "1 enables XP saving. 2 enables saving and clears XP at a new campaign. Add 4 to preserve XP and weapon stats at a map-vote cycle boundary.",
    "team_maxSoldiers": "Soldier slots per team. -1 is unlimited, 0 disables the class, and e.g. 25% allows a quarter of the team (rounded up).",
    "g_rifleGrenadeWar": "Give all classes their team's rifle and rifle-grenade launcher on spawn. 0 = off, 1 = on.",
    "team_airstrikeTime": "Seconds a team waits after a plane is dispatched, including a later pilot abort. 0 uses only the existing support capacity.",
    "team_artyTime": "Seconds a team waits after a successful artillery call. 0 uses only the existing support capacity.",
    "g_fieldOps": "Rejected support requests: -1 keeps legacy Xmod charging, 0 spends the charge, bit 2 refunds all, bit 4 refunds half.",
    "g_medPackSinkDelay": "Milliseconds before a dropped health pack starts sinking (5000-60000, otherwise 30000).",
    "g_ammoPackSinkDelay": "Milliseconds before a dropped ammo pack starts sinking (5000-60000, otherwise 30000).",
    "g_preciseLandmineTrigger": "Use a narrower contact area for standing or crouching players. 0 keeps the classic radius.",
    "g_crouchStandDelay": "Minimum milliseconds spent crouching before the player may stand up. 0 disables the delay.",
    "g_standCrouchDelay": "Minimum milliseconds spent standing after rising before the player may crouch again. 0 disables the delay.",
    "g_tankMountDelay": "Seconds before the same player may remount a tank MG after voluntarily leaving it. 0 disables the delay.",
    "g_gametype": "2 = Objective, 3 = Stopwatch, 4 = Campaign, 5 = LMS, 6 = Objective with map voting, 7 = Team Deathmatch, 8 = Free-for-all Deathmatch.",
    "g_TDMScore": "Team score needed to win. Zero disables the score limit.",
    "g_TDMObjBonus": "Team points for completing a map objective that would normally end the round. Zero disables the bonus.",
    "g_TDMOptions": "Add 1 for frag scoring (default: skill points), 2 to block /kill, 4 to block binocular artillery, 8 for map voting, 16 for a timed round.",
    "g_DMFragLimit": "Individual frags needed to win. Zero disables the frag limit. The regular timelimit still applies.",
    "g_DMOptions": "Add 1 for health on kill, 2 for regeneration, 4 to block /kill, 8 for spectator overlays, 16 for a grenade on death, 32 to block binocular artillery, 64 to remove health cabinets, 128 to remove ammo cabinets, 256 for landmines, 512 for poison mines, 1024 for poison gas, 2048 for tripmines, 4096 for satchels, 8192 for faction bombs, 16384 for map voting.",
    "g_maxMapsVotedFor": "Maximum candidates per map vote (0 to 64). Set 0 to use normal rotation.",
    "g_minMapAge": "Exclude maps played this many map-voting rounds ago or more recently. -1 permits immediate repeats.",
    "g_mapVoteFlags": "Add bits: 1 = prefer older maps on ties, 2 = require ballot participation for early ready, 4 = rank up to three maps (3/2/1), 8 = keep VFS order.",
    "g_excludedMaps": "Map names omitted from intermission voting, for example :oasis:radar:.",
    "g_admin": "Admin command system; set to 1 to enable (!help, !levedit, etc.).",
    "g_commandEditorLevel": "Exact admin level for creating commands in the panel. Requires dbload and dbsave. 0 disables writing.",
    "g_dynamiteTime": "Fuse for newly armed dynamite in whole seconds (1 to 3600).",
    "g_laser": "Draw short laser trails for bullet impacts (0 off, 1 on).",
    "g_antirush": "0 = off; 1 = legacy name rules; 2 = native Antirush. See ANTIRUSH.md.",
    "g_antirushTime": "Protection seconds for legacy mode 1 only. Mode 2 uses antirush/antirush.cfg.",
    "g_censorMuteTime": "Chat penalty bit 8: -1 uses g_muteTime, 0 skips the mute, or specify positive seconds / 1h30m.",
    "g_censorNames": "Comma- or space-separated terms masked in player names on connect and rename. Empty disables.",
    "g_rulesFile": "Rules file in xmod/ (.json or .txt). JSON adds numbered rules and a clan tab for level 7+. Leave empty to disable.",
    "g_bannerFile": "Optional relative text file of rotating announcements. Uses g_bannerTime and g_bannerLocation.",
    "g_packDistance": "Fractional ammo/health pack throw multiplier. 1 = 75 game units/s.",
    "g_sniperWarOptions": "Sniper War loadout: -1 keeps Xmod, otherwise bits 1 binoculars, 2 lethal scoped headshots, 4 extra Axis scope.",
    "g_rockets": "Player Panzer flight mode at launch: 0 normal, 1 follow player view, 2 seek visible enemy players.",
    "g_missileSpeed": "Panzer speed in game units/s; 0 uses mode defaults (2500, 300, 750).",
    "g_damageweapons": ("Damageable items: 1 grenades, 2 satchels, 4 airstrike markers, 8 smoke,\n"
                        "16 bombs, 32 tripmines, 64 poison gas, 128 Panzerfaust (if g_missileHealth < 0)."),
    "g_missileHealth": "Panzer projectile HP: -1 follows g_damageweapons, 0 indestructible, positive HP shootable.",
    "g_tripmineTimeout": "When the owner leaves the team: -1 follows g_landminetimeout, 0 keeps the tripmine without an owner, 1 removes it.",
    "g_poisonCure": "Cure one poison stack per heal: 1 own pack, 2 teammate, 4 enemy, 8 cabinet, 16 exclude the poisoner. Default 14.",
    "g_userMail": "0 = off (default), 1 = local account mail via /mailto, /checkmails and /deletemail.",
    "g_playerProfiles": "0 = off (default), 1 = store authenticated lifetime combat totals locally. Players can use /profileStats.",
    "g_mapRecords": "0 = off, 1 = SQLite kill spree, frag and revive spree records. View with /records or !records. Admins can use !delrecords.",
    "g_logOptions": "Flags: 1 = date/time, 2 = weapon stats, 4 = reserved, 8 = bans, 16 = legacy date/time, 32 = objectives.",
    "g_vpnBlockerEnabled": "0 = off; 1 = asynchronous VPN/blacklist checks. See VPN_BLOCKER.md.",
    "g_vpnBlockerApiKey1": "VPN provider key. Leave empty here; put private keys in server-private.cfg.",
    "g_vpnBlockerApiKey2": "ipapi.is provider key. Leave empty here; put private keys in server-private.cfg.",
    "g_vpnBlockerMaxLevel": "Authenticated admin levels ABOVE this value bypass VPN checks.",
    "g_vpnBlockerDBPath": "Separate SQLite VPN database for IP allow/block lists and authenticated GUID exceptions; compatible with the old JAR schema.",
    "g_vpnBlockerBanMessageVPN": "Connection rejection message for detected VPN/proxy addresses.",
    "g_vpnBlockerBanMessageBlacklist": "Connection rejection message for manually blacklisted addresses; empty uses the built-in fallback.",
    "g_weaponScriptsDir": "Custom weapon script directory. Must be distributed to clients; restart the map after changing.",
    "g_userConfig": "SQLite user database filename. Keep the existing database when updating.",
    "g_oss": "Supported-client OS/architecture bitmask advertised to the server browser.",
    "omnibot_enable": "Enable native Omni-bot support. Set omnibot_path to the matching bot installation.",
    "omnibot_path": "Directory containing the architecture-matched Omni-bot library.",
    "g_mapConfigs": "Optional directory for per-map cfg files; empty disables per-map overrides.",
    "g_mapScriptDirectory": "Loose map-script directory; the starter selects the supplied mapscripts folder.",
    "g_killSpreeLevels": "Space-separated kill counts; empty uses built-in spree thresholds.",
    "g_loseSpreeLevels": "Space-separated death counts; empty uses built-in losing-spree thresholds.",
    "g_defaultSkills": "Optional starting skill levels; leave empty for the built-in defaults.",
    "jxac_cvarFile": "Optional numeric corrections (name,expected,tolerance) with jxac_checkCvars 1. Reload with !jxac_reload.",
    "jxac_forceCvarFile": "Forced client cvars; reload with !jxac_reload after editing.",
    "jxac_md5File": "Local MD5 denylist; GAMEHACK screenshot then kick or jxac_autoBan, no masterserver. Reload: !jxac_reload.",
    "jxac_autoBan": "Permanent SQLite admin ban after cheat screenshot completes or fails. 0: GAMEHACK still kicks; 1: ban. Requires authenticated identity and writable database.",
    "jxac_moduleScan": "Loaded-module hashes and Windows memory fingerprints. !jxac_status shows reported scan coverage; see JXAC.md.",
}


@dataclass
class Cvar:
    name: str
    default: str
    flags: str
    source: str
    line: int

    @property
    def writable(self):
        return not ("CVAR_ROM" in self.flags or "CVAR_CHEAT" in self.flags or self.name in INTERNAL)


def without_comments(text):
    # Preserve strings (URLs, message text) and line numbers while removing C++ comments.
    return re.sub(STRING + r"|//[^\n]*|/\*[\s\S]*?\*/",
                  lambda m: m[0] if m[0].startswith('"') else "\n" * m[0].count("\n"), text)


def registrations():
    result = {}
    macros = {}
    for source in ("src/bgame/bg_public.h", "src/game/g_xmod.h"):
        for name, value in re.findall(r'^#define\s+(\w+)\s+(' + STRING + ')',
                                      (ROOT / source).read_text(encoding="utf-8"), re.M):
            macros[name] = ast.literal_eval(value)

    def add(name, value, flags, source, line):
        if value.startswith('"'):
            default = ast.literal_eval(value)
        elif value in macros:
            default = macros[value]
        elif "CVAR_ROM" in flags:
            default = "<build-dependent>"
        else:
            raise ValueError(f"Unresolved default {value} for {name} in {source}:{line}")
        key = name.lower()
        entry = Cvar(name, default, flags.strip(), source, line)
        if key in result:
            if result[key].default != default:
                raise ValueError(f"Conflicting registered defaults for {name}")
            result[key].flags += " | " + entry.flags
        else:
            result[key] = entry

    source = "src/game/g_main.cpp"
    text = without_comments((ROOT / source).read_text(encoding="utf-8"))
    begin = text.index("gameCvarTable[] = {")
    end = text.index("\n};", begin)
    table = text[begin:end]
    pattern = r'\{\s*[^,]+,\s*("\w+")\s*,\s*(' + STRING + r'|\w+)\s*,\s*([^,}]+)'
    matches = list(re.finditer(pattern, table))
    if table.count("{") - 1 != len(matches):
        raise ValueError("A gameCvarTable entry was not understood")
    for match in matches:
        add(ast.literal_eval(match[1]), match[2], match[3], source,
            text.count("\n", 0, begin + match.start()) + 1)

    source = "src/game/static.cpp"
    text = without_comments((ROOT / source).read_text(encoding="utf-8"))
    pattern = r'\bCvar\s+\w+\s*\(\s*("\w+")\s*,\s*(' + STRING + r')\s*([^;]*?)\);'
    matches = list(re.finditer(pattern, text))
    if len(re.findall(r'\bCvar\s+\w+\s*\(', text)) != len(matches):
        raise ValueError("A static Cvar registration was not understood")
    for match in matches:
        tail = match[3].lstrip()
        flags = tail[1:].split(",", 1)[0].strip() if tail.startswith(",") else "0"
        add(ast.literal_eval(match[1]), match[2], flags, source, text.count("\n", 0, match.start()) + 1)

    # Registered by map-name lookup helpers rather than gameCvarTable.
    add("mapname", '""', "CVAR_ROM | CVAR_SERVERINFO", "src/game/g_cmds.cpp", 0)
    return sorted(result.values(), key=lambda item: item.name.lower())


def description(name, sources):
    if name in NOTES:
        return NOTES[name]
    source = sources.get(f"cvar.{name}.xml".casefold())
    if source is not None:
        match = re.search(r"<refpurpose>(.*?)</refpurpose>", source.read_text(encoding="utf-8"), re.S)
        if match:
            value = re.sub(r"<[^>]+>", "", match[1])
            value = re.sub(r"&([\w-]+);", r"\1", value)
            return " ".join(value.split()).rstrip(".") + "."
    return ""


def quote(value):
    if any(c in value for c in '\r\n"'):
        raise ValueError("Cvar default cannot be safely represented as an ET cfg string")
    return '"' + value + '"'


def generate():
    cvars = registrations()
    # Cvar names are case-insensitive; preserve each document's actual filename.
    sources = {source.name.casefold(): source for source in (ROOT / "doc/cvar").glob("cvar.*.xml")}
    lines = [
        "changequote(<<, >>)dnl", "include(<<project.m4>>)dnl", "dnl",
        "// __title - complete mod configuration",
        "// EN: Gameplay/admin settings belong here; host settings are in server.cfg.",
        "// DE: Spiel-/Admin-Einstellungen stehen hier; Host-Einstellungen in server.cfg.",
        "// Registered source defaults are used except explicitly marked starter choices.",
        "// Quellcode-Defaults gelten, ausser bei ausdruecklich markierten Startvorgaben.",
        "// server.cfg loads this file, then server-private.cfg, before starting the map.",
        "// Source template is generated with: python build-tools/generate_server_configs.py",
        "// This covers server/game cvars, not personal client (cg_ / r_) settings.",
        "// API keys/passwords belong only in server-private.cfg; never put real values in a PK3/ZIP.",
        "// CVAR_LATCH settings require a map/server restart. Restart after editing Antirush files.",
        "// See ANTIRUSH.md, VPN_BLOCKER.md and JXAC.md for commands and detailed setup.",
        "",
    ]
    groups = [
        ("Gameplay, administration and server defaults / Spiel, Verwaltung und Server", lambda c: c.writable and not c.name.lower().startswith(("jxac_", "g_vpn", "omnibot_", "vote_", "team_", "match_", "server_motd"))),
        ("Team, match and voting settings / Teams, Match und Abstimmungen", lambda c: c.writable and c.name.lower().startswith(("vote_", "team_", "match_", "server_motd"))),
        ("Omni-bot", lambda c: c.writable and c.name.lower().startswith("omnibot_")),
        ("JXAC", lambda c: c.writable and c.name.lower().startswith("jxac_")),
        ("VPN blocker / VPN-Blocker", lambda c: c.writable and c.name.lower().startswith("g_vpn")),
    ]
    owned_cvars = [c for c in cvars if c.name.lower() not in HOST_CVARS | PRIVATE_CVARS]
    for title, matches in groups:
        lines.extend(["// " + "=" * 74, "// " + title, "// " + "=" * 74, ""])
        for cvar in filter(matches, owned_cvars):
            note = description(cvar.name, sources)
            if note:
                lines.extend("// " + line for line in note.splitlines())
            if "CVAR_LATCH" in cvar.flags:
                lines.append("// Latched: takes effect after restart / Wirksam nach Neustart.")
            value = STARTER_OVERRIDES.get(cvar.name, cvar.default)
            if value != cvar.default:
                lines.append("// Starter choice / Startvorgabe; registered default / Quellcode-Default: " + quote(cvar.default))
            lines.extend([f"set {cvar.name} {quote(value)}", ""])
    lines.extend([
        "// " + "=" * 74,
        "// Lua extension cvars (read directly, not registered with a default)",
        "// Lua-Erweiterungen (direkt gelesen, ohne registrierten Default)",
        "// " + "=" * 74,
        '// Space-separated Lua scripts; native Antirush does not need a Lua module.',
        'set lua_modules ""',
        '// Optional module-signature allow-list; empty permits the configured modules.',
        'set lua_allowedModules ""',
        '// Loaded Lua filenames that use N!tmod field write protection and player origin.',
        'set lua_nitmodModules ""',
        "",
        "// Host and private settings are configured once in their owning files.",
        "// Host- und Zugangsdaten werden nur in ihrer eigenen Datei gesetzt.",
    ])
    for cvar in (c for c in cvars if c.name.lower() in HOST_CVARS | PRIVATE_CVARS):
        owner = "server-private.cfg" if cvar.name.lower() in PRIVATE_CVARS else "server.cfg"
        lines.append(f"// {cvar.name}: {owner}")
    lines.extend([
        "",
        "// " + "=" * 74,
        "// Legacy, read-only, engine/session state and development cvars (reference only)",
        "// Veraltet, nur lesbar, Engine-/Matchstatus und Entwicklung (nur Referenz)",
        "// Do not enable these lines in a production configuration.",
        "// Diese Zeilen in einer Produktionskonfiguration nicht aktivieren.",
        "// " + "=" * 74,
    ])
    for cvar in (c for c in cvars if not c.writable):
        reason = "read-only" if "CVAR_ROM" in cvar.flags else "cheat/development" if "CVAR_CHEAT" in cvar.flags else "engine/session state"
        if cvar.name in LEGACY_SETTINGS:
            reason = f"legacy, use / verwende {LEGACY_SETTINGS[cvar.name]}"
        lines.append(f"// {cvar.name} {quote(cvar.default)} ({reason})")
    lines.append("")
    return "\n".join(lines), cvars


def active_settings(text):
    result = {}
    for name, value in re.findall(r'^\s*set\s+(\w+)\s+"([^"\r\n]*)"\s*$', text, re.M):
        key = name.lower()
        if key in result:
            raise ValueError("Duplicate active setting: " + name)
        result[key] = value
    return result


def validate_templates():
    registry = registrations()
    all_values = {}
    owners = {}
    counts = {}
    for filename in ("server.cfg", "xmod.cfg", "server-private.cfg"):
        text = (ROOT / "pkg" / (filename + ".m4")).read_text(encoding="utf-8-sig")
        values = active_settings(text)
        counts[filename] = len(values)
        for name, value in values.items():
            if name in owners:
                raise ValueError(f"Duplicate {name}: {owners[name]} and {filename}")
            all_values[name] = value
            owners[name] = filename
        if filename == "server-private.cfg":
            if set(values) != PRIVATE_CVARS or any(values.values()):
                raise ValueError("Private release template must contain exactly the seven blank credentials")
    for cvar in registry:
        key = cvar.name.lower()
        if cvar.writable:
            expected_owner = "server-private.cfg" if key in PRIVATE_CVARS else "server.cfg" if key in HOST_CVARS else "xmod.cfg"
            if owners.get(key) != expected_owner:
                raise ValueError(f"Missing or misplaced {cvar.name}; expected {expected_owner}")
            if expected_owner == "xmod.cfg" and all_values[key] != STARTER_OVERRIDES.get(cvar.name, cvar.default):
                raise ValueError(f"Default/starter mismatch for {cvar.name}")
        elif key in owners:
            raise ValueError("Read-only/state/development setting must not be active: " + cvar.name)
    return counts


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="Fail if the tracked template is stale.")
    args = parser.parse_args()
    content, cvars = generate()
    target = ROOT / "pkg/xmod.cfg.m4"
    if args.check:
        if target.read_text(encoding="utf-8") != content:
            raise SystemExit("pkg/xmod.cfg.m4 is stale; run generate_server_configs.py")
    else:
        target.write_text(content, encoding="utf-8", newline="\n")
    counts = validate_templates()
    print(f"Verified {len(cvars)} unique registered cvars: {sum(c.writable for c in cvars)} configurable, "
          f"{sum(not c.writable for c in cvars)} documented as legacy/read-only/state/development; plus 3 Lua extension cvars.")
    print("No active duplicates; settings by file: " + ", ".join(f"{name}={count}" for name, count in counts.items()))


if __name__ == "__main__":
    main()
