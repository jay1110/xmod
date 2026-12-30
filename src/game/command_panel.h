// Private request/reply protocol for the ESC command browser. Included from
// g_cmds.cpp so the same command path is built by CMake and the platform Makefiles.
#include <game/command_catalog.h>
#include <game/vpn_globals.h>
#include <bgame/command_wire.h>

namespace commandPanel {
using namespace commandWire;

// Never expose an arbitrary server cvar or the contents of an exec template.
// The UI only needs the argument convention and the current boolean state.
enum SwitchMode { NoSwitch = 0, Numeric = 1, OnOff = 2, PresetOff = 4, PresetOn = 5 };
struct Switch {
    SwitchMode mode;
    int state; // 0 off, 1 on, 2 not applicable or in transition
    std::string fields() const {
        return " " + std::to_string(int(mode)) + " " + std::to_string(state);
    }
};

static Switch commandSwitch(const cmd::AbstractCommand& command) {
    const Switch none{NoSwitch, 2};
    const auto& name = command._name;
    if (command._privilege._type != Privilege::TYPE_CUSTOM) {
        if (name == "vpn") return {OnOff, vpnblocker::g_vpnBlockerEnabled.integer > 0};
        if (name == "antirush") return {OnOff, antirush::enabled()};
        if (name == "crazygravity") return {OnOff, level.crazyGravity != 0};
        if (name == "glow") return {OnOff, cvars::bg_glow.ivalue != 0};
        if (name == "panzerwar") return {OnOff, cvars::bg_panzerWar.ivalue != 0};
        if (name == "sniperwar") return {OnOff, cvars::bg_sniperWar.ivalue != 0};
        if (name == "pause" || name == "unpause")
            return {name == "pause" ? PresetOn : PresetOff,
                    level.match_pause == PAUSE_UNPAUSING ? 2 : int(level.match_pause != PAUSE_NONE)};
        return none;
    }

    // Match the server-defined action, never just a user-defined alias.
    // Only ignore a leading announcement in the fixed presets below.
    const auto& custom = static_cast<const cmd::CustomCommand&>(command);
    if (custom.weaponSetting() == cmd::CustomCommand::WeaponSetting::Laser)
        return {Numeric, custom.currentWeaponValue()};
    auto action = str::toLowerCopy(custom.panelTemplate());
    if (action.compare(0, 4, "set ") == 0) action.erase(0, 4);
    if (action == "g_noreload [1]") return {Numeric, trap_Cvar_VariableIntegerValue("g_noReload") != 0};
    if (action == "g_nocharge [1]") return {Numeric, trap_Cvar_VariableIntegerValue("g_noCharge") != 0};
    if (action == "g_instantspawn [1]") return {Numeric, trap_Cvar_VariableIntegerValue("g_instantSpawn") != 0};
    if (action.find('[') != std::string::npos) return none;
    if (action.compare(0, 3, "cp ") == 0) {
        const auto sep = action.find(';');
        if (sep == std::string::npos) return none;
        action.erase(0, action.find_first_not_of(" \t", sep + 1));
    }
    if (action == "g_friendlyfire \"416\"" || action == "g_friendlyfire \"417\"")
        return {action == "g_friendlyfire \"417\"" ? PresetOn : PresetOff, (g_friendlyFire.integer & FF_ENABLE) != 0};
    if (action == "g_voicechatsallowed 0" || action == "g_voicechatsallowed 1")
        return {action.back() == '1' ? PresetOn : PresetOff, g_voiceChatsAllowed.integer != 0};
    if (action == "g_medics 89" || action == "g_medics 88")
        return {action.back() == '8' ? PresetOn : PresetOff, !(g_medics.integer & MEDIC_NOSELFMEDPACK)};
    if (action == "g_knifeonly 0; g_riflegrenadewar 1; !splata")
        return {PresetOn, cvars::bg_rifleGrenadeWar.ivalue != 0};
    if (action == "g_riflegrenadewar 0; !splata")
        return {PresetOff, cvars::bg_rifleGrenadeWar.ivalue != 0};
    if (action == "g_riflegrenadewar 0; g_knifeonly 1; !splata")
        return {PresetOn, g_knifeonly.integer != 0};
    if (action == "g_knifeonly 0; !splata")
        return {PresetOff, g_knifeonly.integer != 0};
    return none;
}

// The only saved action is a short-lived preview. Never retain a command
// object across dbload, or trust a client-supplied level or execution string.
struct Player {
    int slot, connected;
    std::string name, guid;
    bool operator==(const Player& other) const {
        return slot == other.slot && connected == other.connected && name == other.name && guid == other.guid;
    }
};
struct Preview {
    std::string name, params;
    std::vector<Player> targets;
    int slot, revision, time, switchState;
    bool silent;
    CustomCommandDB::Draft draft;
};
static Preview pending[MAX_CLIENTS];
static int nextTicket;

static std::string arg(int i) {
    char value[MAX_STRING_CHARS];
    trap_Argv(i, value, sizeof(value));
    return value;
}

static void send(int slot, int id, const std::string& body) {
    if (body.size() > limit) return;
    trap_SendServerCommand(slot, va("xcmd %d \"%s\"", id, body.c_str()));
}

// Writing commands.db requires an explicit, exact owner level and both
// database privileges. Neither the menu nor the actor supplies the level.
static bool canCreate(Client* actor) {
    int owner;
    char config[MAX_CVAR_VALUE_STRING];
    trap_Cvar_VariableStringBuffer("g_commandEditorLevel", config, sizeof(config));
    if (!number(config, owner) || owner <= 0 ||
        xmod::getClientUser(actor->slot).authLevel != owner) return false;
    const auto load = cmd::commandForName("dbload");
    const auto save = cmd::commandForName("dbsave");
    return load && save && cmd::commandAllowed(actor, *load, {"dbload"}) &&
           cmd::commandAllowed(actor, *save, {"dbsave"});
}

// Change detector only. Access is checked again for every read and action.
static int revision(const std::vector<cmd::CatalogEntry>& entries, bool silent, Client* actor) {
    unsigned code = customCommandDB.generation() * 33u + (silent ? 1u : 0u);
    code = code * 33u + canCreate(actor);
    code = code * 33u + xmod::getClientUser(actor->slot).authLevel;
    for (const auto& entry : entries) {
        code = code * 33u + entry.category;
        for (unsigned char c : entry.command->_name) code = code * 33u + c;
        if (entry.command->_name == "aa")
            code = code * 33u + cmd::commandAllowed(actor, *entry.command, {"aa", "addguid"});
    }
    return int(code % 999999998u) + 1;
}

// 0 = argument field only, 1 = optional player, 2 = required first player.
static std::string customFormName(const cmd::AbstractCommand& c) {
    if (c._privilege._type != Privilege::TYPE_CUSTOM) return "-";
    const auto& custom = static_cast<const cmd::CustomCommand&>(c);
    using WeaponSetting = cmd::CustomCommand::WeaponSetting;
    switch (custom.weaponSetting()) {
        case WeaponSetting::Laser: return "laser";
        case WeaponSetting::DynamiteMs: return "dynamite";
        case WeaponSetting::DynamiteSeconds: return "dynamite_seconds";
        case WeaponSetting::Other: break;
    }
    const auto action = str::toLowerCopy(custom.panelTemplate());
    if (action == "bot moveskill [1]") return "botskill";
    if (action == "bot difficulty [1]") return "botdiff";
    if (action == "g_headshot [1]") return "headshot";
    return "-";
}

static int targetType(const cmd::AbstractCommand& c, SwitchMode mode) {
    const std::string& n = c._name;
    if (c._privilege._type == Privilege::TYPE_CUSTOM) {
        if (cmd::customUsesPlayer(n)) return 1;
        if (cmd::customParameterCount(n) == 0 || mode != NoSwitch || customFormName(c) != "-") return 0;
        static const char* const settings[] = {
            "minbots", "maxbots", "botskill", "botdiff", "addbot", "kickbot", "timelimit",
            "rcon", "map", "devmap", "setnextmap", "randomnextmap", "gravity", "dynamite",
            "headshot", "laser", "speed", "weapons"
        };
        for (const auto* setting : settings) if (n == setting) return 0;
        return 1;
    }
    static const char *const required[] = {
        "ban", "kick", "mute", "unmute", "warn", "setlevel", "putteam", "rename",
        "splat", "throw", "fling", "launch", "spec", "finger", "ss", "addxp",
        "freeze", "orient", "disorient", "pants", "chicken", "crybaby",
        "unfreeze", "setxp", "resetxp", "poison", "disguise", "give", "nospam", "unnospam"
    };
    for (const auto* key : required) if (n == key) return 2;
    static const char *const optional[] = {
        "burn", "smite", "blind", "unblind", "lol", "nade", "revive",
        "ammopack", "medpack", "stats", "pop", "shake", "slap", "pip", "jxac_status"
    };
    for (const auto* key : optional) if (n == key) return 1;
    return 0;
}

static bool connected(int slot) {
    return slot >= 0 && slot < level.maxclients && slot < MAX_CLIENTS &&
        g_entities[slot].inuse && g_entities[slot].client &&
        level.clients[slot].pers.connected == CON_CONNECTED;
}

// Reuse the command handlers' slot/name matching, including their distinction
// between a 1-2 digit slot and a longer numeric player name.
struct PlayerLookup : cmd::AbstractCommand {
    static bool resolve(Context& context, const std::string& value, std::vector<Client*>& matches) {
        return !lookupPLAYER(value, context, matches);
    }
};

static bool targets(const Preview& action, cmd::AbstractCommand::Context& context,
                    int kind, bool customCommand, std::vector<Player>& result, std::string& label) {
    const auto& args = context._args;
    const auto& name = action.name;
    const std::string first = args.size() > 1 ? str::toLowerCopy(args[1]) : "";
    const bool filter = name == "slap" || name == "shake" || name == "pip" || name == "pop" ||
                        name == "smite" || name == "lol";
    const bool needsTarget = name == "blind" || name == "unblind" || name == "nade";
    std::vector<Client*> matches;
    bool all = false;
    if (action.slot >= 0) {
        if (!connected(action.slot)) return false;
        matches.push_back(&g_clientObjects[action.slot]);
    } else if (customCommand) {
        // A custom argument may be a setting rather than a player slot.
        return true;
    } else if (name == "aa" && first == "addguid") {
        int slot;
        if (args.size() != 3 || !number(args[2], slot) || !antirush::authenticated(slot)) return false;
        matches.push_back(&g_clientObjects[slot]);
    } else if (name == "vpn" && first == "check") {
        if (args.size() != 3) return false;
        all = str::toLowerCopy(args[2]) == "all";
        if (!all && !PlayerLookup::resolve(context, args[2], matches)) return false;
    } else if (kind) {
        if (needsTarget && first.empty()) return false;
        all = (first.empty() && (filter || name == "burn" || name == "jxac_status")) ||
              (first == "-1" && (needsTarget || name == "burn" || name == "smite" || name == "lol"));
        if (!all && !first.empty() && !PlayerLookup::resolve(context, args[1], matches)) return false;
    } else {
        all = name == "flinga" || name == "launcha" || name == "throwa" ||
              name == "splata" || name == "jxac_screenshotall";
    }
    if (all) {
        for (int i = 0; i < level.maxclients; ++i)
            if (connected(i)) matches.push_back(&g_clientObjects[i]);
        label = "All eligible players";
    } else if (matches.size() > 1) {
        if (!filter) return false;
        label = std::to_string(matches.size()) + " matching players";
    }
    for (const Client* player : matches) {
        if (!connected(player->slot)) return false;
        const auto& pers = level.clients[player->slot].pers;
        result.push_back({player->slot, pers.connectTime, pers.netname, player->authGuid});
    }
    if (!all && result.size() == 1) label = result.front().name.substr(0, 32);
    return true;
}

static void handle(int slot) {
    if (!connected(slot) || (g_entities[slot].r.svFlags & SVF_BOT)) return;
    auto& pers = level.clients[slot].pers;
    int id, known;
    if (trap_Argc() < 4 || !number(arg(2), id) || !id || !number(arg(3), known)) return;
    if (pers.nextCommandPanelTime > level.time && pers.nextCommandPanelTime - level.time <= 120) return;
    pers.nextCommandPanelTime = level.time + 120;
    const std::string op = arg(1);
    const auto reply = [slot,id](const std::string& text) { send(slot, id, text); };
    Client* actor = &g_clientObjects[slot];
    auto& ent = g_entities[slot];
    if (!cvars::g_admin.ivalue || &xmod::getClientUser(slot) == &User::BAD) {
        pers.commandPanelTicket = 0;
        return reply("E unavailable");
    }
    const bool silent = cmd::entityHasPermission(&ent, priv::base::commandSilent);
    if (!silent && xmod::isClientMuted(slot)) {
        pers.commandPanelTicket = 0;
        return reply("E muted");
    }
    auto entries = cmd::availableCommands(actor);
    const int rev = revision(entries, silent, actor);
    if ((op != "list" || known) && rev != known) {
        pers.commandPanelTicket = 0;
        return reply("E changed");
    }
    if (op == "draft" || op == "save") {
        const int previous = pers.commandPanelTicket;
        pers.commandPanelTicket = 0;
        if (!canCreate(actor)) return reply("E denied");
        std::string error;
        if (op == "draft") {
            Preview action{};
            auto& data = action.draft;
            if (trap_Argc() != 9 || !decode(arg(4), data.name) || !decode(arg(5), data.category) ||
                !decode(arg(6), data.exec) || !decode(arg(7), data.desc) || !decode(arg(8), data.levels))
                return reply("E invalid");
            if (!customCommandDB.validate(data, error))
                return reply("V " + encode(error.substr(0, 130)));
            action.time = level.time;
            action.revision = rev;
            pending[slot] = std::move(action);
            if (++nextTicket >= 999999999) nextTicket = 1;
            pers.commandPanelTicket = nextTicket;
            return reply("T " + std::to_string(nextTicket));
        }
        int ticket;
        if (trap_Argc() != 5 || !number(arg(4), ticket) || !ticket || ticket != previous)
            return reply("E expired");
        Preview action = std::move(pending[slot]);
        if (action.draft.name.empty() || action.revision != rev ||
            level.time < action.time || level.time - action.time > 30000) return reply("E expired");
        if (!xmod::checkClientFlood(slot)) return reply("E wait");
        if (!customCommandDB.create(action.draft, error))
            return reply("V " + encode(error.substr(0, 130)));
        G_LogPrintf("Command panel: slot %d added !%s to commands.db\n", slot, action.draft.name.c_str());
        return reply("S");
    }
    if (op == "check") {
        if (trap_Argc() == 4) return reply("K");
        const auto name = arg(4);
        if (trap_Argc() != 5 || !validName(name)) return reply("E invalid");
        for (const auto& entry : entries)
            if (entry.command->_name == name) return reply("K" + commandSwitch(*entry.command).fields());
        return reply("E denied");
    }
    if (op == "list") {
        int start;
        if (trap_Argc() != 5 || !number(arg(4), start) || start > int(entries.size()) ||
            (start && !known) || entries.size() > maxEntries) return reply("E invalid");
        pers.commandPanelTicket = 0;
        std::string block;
        int i = start;
        for (; i < int(entries.size()); ++i) {
            const auto& item = entries[i];
            if (!validName(item.command->_name)) continue;
            const std::string word = " " + std::to_string(item.category) + ":" + item.command->_name;
            if (block.size() + word.size() > limit - 40) break;
            block += word;
        }
        return reply("L " + std::to_string(rev) + " " +
            std::to_string(i == int(entries.size()) ? 0 : i) + block);
    }
    const bool run = op == "run";
    Preview action{};
    if (run) {
        int ticket;
        if (trap_Argc() != 5 || !number(arg(4), ticket) || !ticket || ticket != pers.commandPanelTicket)
            return reply("E expired");
        pers.commandPanelTicket = 0; // Consume before executing. No replay.
        action = std::move(pending[slot]);
        if (!action.draft.name.empty() || action.revision != rev) return reply("E changed");
        if (action.silent != silent || level.time < action.time || level.time - action.time > 30000)
            return reply("E expired");
    } else {
        pers.commandPanelTicket = 0;
        if (op != "info" && op != "preview") return reply("E invalid");
        action.name = arg(4);
    }
    if (!validName(action.name)) return reply("E invalid");
    cmd::AbstractCommand* command = nullptr;
    for (const auto& entry : entries)
        if (entry.command->_name == action.name) { command = entry.command; break; }
    if (!command) return reply("E denied");
    const auto setting = commandSwitch(*command);
    const int kind = targetType(*command, setting.mode);
    if (op == "info") {
        // Continue long help on demand, rechecking permissions on every page.
        // Empty parts encode as '-', keeping both fields in the original order.
        const auto usage = cmd::commandSynopsis(actor, *command);
        const auto desc = cmd::commandDescription(actor, *command);
        const size_t total = usage.size() + desc.size();
        int offset = 0;
        if (trap_Argc() > 6 || (trap_Argc() == 6 && !number(arg(5), offset)) ||
            total > maxHelp || size_t(offset) > total) return reply("E invalid");
        const auto syntax = usage.substr((std::min)(size_t(offset), usage.size()), helpChunk);
        const auto body = desc.substr(size_t(offset) > usage.size() ? offset - usage.size() : 0,
                                      helpChunk - syntax.size());
        const size_t next = offset + syntax.size() + body.size();
        return reply("D " + std::to_string(kind) + " " + encode(syntax) + " " + encode(body) +
                     " " + std::to_string(next < total ? next : 0) + setting.fields() +
                     " " + std::to_string(canCreate(actor) ? xmod::getClientUser(slot).authLevel : 0) +
                     " " + customFormName(*command));
    }
    // Keep the fuse value server-side too. The UI switch protocol only has
    // on/off/pending states, but a timer preview must also expire on change.
    const auto* custom = command->_privilege._type == Privilege::TYPE_CUSTOM
        ? static_cast<const cmd::CustomCommand*>(command) : nullptr;
    const int state = custom && custom->weaponSetting() != cmd::CustomCommand::WeaponSetting::Other
        ? custom->currentWeaponValue() : setting.state;
    if (run && action.switchState != state) return reply("E changed");
    if (!run) {
        int selected;
        if (trap_Argc() != 7 || !number(arg(5), selected) || selected > MAX_CLIENTS ||
            !decode(arg(6), action.params) || !validArgs(action.params)) return reply("E invalid");
        action.slot = selected - 1;
        if (kind == 2 && !selected) return reply("E target");
        if (!kind && selected) return reply("E invalid");
        action.silent = silent;
        action.switchState = state;
        action.revision = rev;
        action.time = level.time;
    }
    std::string text = "!" + action.name;
    if (action.slot >= 0) text += " " + std::to_string(action.slot);
    if (!action.params.empty()) text += " " + action.params;
    if (text.size() >= MAX_SAY_TEXT) return reply("E length");
    cmd::AbstractCommand::Context context(actor, silent);
    Engine::args(context._args, text.substr(1));
    if (!cmd::commandAllowed(actor, *command, context._args)) return reply("E denied");
    int value;
    if (custom && custom->weaponInputError(context._args, value)) return reply("E invalid");
    // Chat expansion must not silently change the confirmed command.
    if (!silent) {
        std::string outgoing = text;
        if (g_censor.integer && !cmd::entityHasPermission(&ent, priv::base::censorImmunity))
            censorDB.filter(outgoing);
        G_ChatShortcuts(&ent, outgoing);
        if (outgoing != text) return reply("E invalid");
    }
    std::vector<Player> resolved;
    std::string targetLabel;
    if (!targets(action, context, kind, command->_privilege._type == Privilege::TYPE_CUSTOM, resolved, targetLabel) ||
        (run && action.targets != resolved)) return reply("E target");
    if (!run) {
        action.targets = std::move(resolved);
        pending[slot] = std::move(action);
        if (++nextTicket >= 999999999) nextTicket = 1;
        pers.commandPanelTicket = nextTicket;
        return reply("P " + std::to_string(nextTicket) + (silent ? " S " : " C ") +
            encode(text) + " " + encode(targetLabel));
    }
    // Preserve the admin log, target hierarchy, ordinary chat rules and
    // individual command handlers. Silent execution requires B/commandSilent.
    if (silent) {
        if (!xmod::checkClientFlood(slot)) return reply("E wait");
        const bool error = command->execute(context);
        if (connected(slot)) reply(error ? "E failed" : "R");
    } else {
        // G_Say records the message and checks nospam. Do not spend the
        // shared flood budget twice or report a blocked send as successful.
        if (xmod::clientIsFlooding(slot)) return reply("E wait");
        G_Say(&ent, nullptr, SAY_ALL, text.c_str());
        if (connected(slot)) reply("R");
    }
}
}
