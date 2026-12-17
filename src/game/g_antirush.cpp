#include <bgame/impl.h>
#include <bgame/numeric_text.h>
#include <game/g_antirush.h>
#include <cmath>
#include <climits>

namespace antirush {
namespace {
struct CarrierHold {
    bool pending = false;
    int team = TEAM_FREE;
    int powerup = PW_NONE;
    vec3_t pickupOrigin = {0, 0, 0};
};
CarrierHold carriers[MAX_CLIENTS];
struct DrainSchedule {
    int playerClass = -1;
    long long due = 0;
};
DrainSchedule drains[MAX_CLIENTS];
struct ProtectedFlag {
    int slot;
    int spawnCount;
    int originalDensity;
    Point identity;
};
std::vector<ProtectedFlag> protectedFlags;

bool matchesFlag(const Point& point, const gentity_t& ent) {
    if (!ent.inuse || !ent.classname || (ent.flags & FL_DROPPED_ITEM) ||
        strcmp(ent.classname, point.objectiveType == 1 ? "team_CTF_redflag" : "team_CTF_blueflag")) return false;
    // ET moves map items to the floor after parsing the BSP. Saved v5
    // coordinates can identify either the authored or the settled position.
    const auto atPoint = [&](const vec3_t origin) {
        for (int i = 0; i < 3; ++i)
            if (std::round(origin[i] * 1000.0) != std::round(point.origin[i] * 1000.0)) return false;
        return true;
    };
    return atPoint(ent.s.origin) || atPoint(ent.r.currentOrigin);
}

void restoreFlags() {
    for (const ProtectedFlag& flag : protectedFlags) {
        gentity_t& ent = g_entities[flag.slot];
        if (ent.spawnCount == flag.spawnCount && matchesFlag(flag.identity, ent))
            ent.s.density = flag.originalDensity;
    }
    protectedFlags.clear();
}

void protectFlags() {
    for (Point& point : state.points) {
        if (point.objectiveType != 1 && point.objectiveType != 2) continue;
        bool bound = false;
        for (const ProtectedFlag& flag : protectedFlags) {
            const gentity_t& ent = g_entities[flag.slot];
            if (ent.spawnCount == flag.spawnCount && matchesFlag(point, ent)) {
                point.value = flag.originalDensity;
                bound = true;
                break;
            }
        }
        if (bound) continue;
        int slot = -1;
        for (int i = MAX_CLIENTS; i < level.num_entities; ++i) {
            if (!matchesFlag(point, g_entities[i])) continue;
            if (slot >= 0) { slot = -1; break; }
            slot = i;
        }
        if (slot < 0 || g_entities[slot].s.density < 0) continue;
        point.value = g_entities[slot].s.density;
        protectedFlags.push_back({slot, g_entities[slot].spawnCount, point.value, point});
        g_entities[slot].s.density = 0;
    }
}

struct ObjectiveTrigger {
    int slot, generation, type, solid;
    std::string model, target, targetname;
    bool matches() const {
        const gentity_t& ent = g_entities[slot];
        return ent.inuse && ent.spawnCount == generation && ent.classname && !strcmp(ent.classname, "trigger_objective_info") &&
            model == (ent.model ? ent.model : "") && target == (ent.target ? ent.target : "") &&
            targetname == (ent.targetname ? ent.targetname : "");
    }
};
std::map<int, ObjectiveTrigger> protectedTriggers;
std::set<std::string> boundExplosives;

struct ProtectedButton {
    int slot, generation, originalBits, mask;
    std::string classname;
    std::string model;
    bool matches() const {
        const gentity_t& ent = g_entities[slot];
        return ent.inuse && ent.spawnCount == generation && ent.classname &&
            classname == ent.classname && ent.model && model == ent.model;
    }
};
std::map<std::pair<int, std::string>, ProtectedButton> protectedButtons;
std::vector<EventRecord> history;
std::set<std::string> observedEvents;

using ButtonKey = std::pair<int, std::string>;
std::map<ButtonKey, std::set<std::string>> pendingBlockNotices;
std::string durationText(int milliseconds);

void announceBlockedButton(const ButtonKey& key) {
    auto pending = pendingBlockNotices.find(key);
    if (pending == pendingBlockNotices.end()) return;
    const auto remaining = durationText(remainingMs());
    for (const auto& name : pending->second)
        announce("TRIGGER_BLOCK", {{"objective", name}, {"remaining", remaining}});
    pendingBlockNotices.erase(pending);
}

void protectButton(const Point& point) {
    if (point.value) {
        const auto event = state.events.find(point.value);
        if (event == state.events.end() || !observedEvents.count(event->second)) return;
    }
    const auto key = std::make_pair(point.objectiveType, point.brushModel);
    const char* classname = point.objectiveType == 5 ? "func_invisible_user" : "trigger_multiple";
    const int mask = point.objectiveType == 5 ? 1 : 12;
    auto found = protectedButtons.find(key);
    if (found != protectedButtons.end() && found->second.matches()) {
        g_entities[found->second.slot].spawnflags |= mask;
        announceBlockedButton(key);
        return;
    }
    int slot = -1;
    for (int i = MAX_CLIENTS; i < level.num_entities; ++i) {
        const gentity_t& ent = g_entities[i];
        if (!ent.inuse || !ent.classname || strcmp(ent.classname, classname) ||
            !ent.model || point.brushModel != ent.model) continue;
        if (slot >= 0) return;
        slot = i;
    }
    if (slot < 0) return;
    auto& ent = g_entities[slot];
    protectedButtons[key] = {slot, ent.spawnCount, ent.spawnflags & mask, mask, classname, point.brushModel};
    ent.spawnflags |= mask;
    announceBlockedButton(key);
}

void restoreObjectives() {
    pendingBlockNotices.clear();
    for (const auto& pair : protectedButtons) {
        const ProtectedButton& button = pair.second;
        if (!button.matches()) continue;
        auto& flags = g_entities[button.slot].spawnflags;
        flags = (flags & ~button.mask) | button.originalBits;
    }
    protectedButtons.clear();
    restoreFlags();
    for (const auto& pair : protectedTriggers) {
        const ObjectiveTrigger& binding = pair.second;
        if (!binding.matches()) continue;
        g_entities[binding.slot].s.eType = static_cast<entityType_t>(binding.type);
        g_entities[binding.slot].s.solid = binding.solid;
    }
    protectedTriggers.clear();
    boundExplosives.clear();
}

void protectObjectives() {
    protectFlags();
    for (const Point& point : state.points) {
        if (point.objectiveType == 5 || point.objectiveType == 6) protectButton(point);
        if (point.objectiveType != 3 || boundExplosives.count(point.brushModel)) continue;
        const gentity_t* explosive = nullptr;
        for (int i = MAX_CLIENTS; i < level.num_entities; ++i) {
            const gentity_t& ent = g_entities[i];
            if (!ent.inuse || !ent.classname || strcmp(ent.classname, "func_explosive") ||
                !ent.model || point.brushModel != ent.model) continue;
            if (explosive) { explosive = nullptr; break; }
            explosive = &ent;
        }
        if (!explosive || !explosive->targetname || !*explosive->targetname) continue;
        for (int i = MAX_CLIENTS; i < level.num_entities; ++i) {
            const gentity_t& ent = g_entities[i];
            if (!ent.inuse || !ent.classname || strcmp(ent.classname, "trigger_objective_info") ||
                !ent.target || Q_stricmp(ent.target, explosive->targetname)) continue;
            protectedTriggers.emplace(i, ObjectiveTrigger{i, ent.spawnCount, ent.s.eType, ent.s.solid,
                ent.model ? ent.model : "", ent.target, ent.targetname ? ent.targetname : ""});
            boundExplosives.insert(point.brushModel);
        }
    }
    for (const auto& pair : protectedTriggers) {
        const ObjectiveTrigger& binding = pair.second;
        if (!binding.matches()) continue;
        g_entities[binding.slot].s.solid = 0;
        g_entities[binding.slot].s.eType = ET_INVISIBLE;
    }
}

bool roundSeen = false;
bool startAnnounced = false;
bool endAnnounced = false;
int roundStart = 0;
int roundDuration = -1;
long long nextCountdown = 0;
int countdownPeriod = 0;
int countdownDuration = 0;

int now() { return level.timeCurrent < level.startTime ? level.startTime : level.timeCurrent; }
bool playing() {
    return cvars::gameState.ivalue == GS_PLAYING && !level.intermissionQueued && !level.intermissiontime;
}
int duration() {
    if (roundDuration >= 0) return roundDuration;
    // Parse the original cvar text before arithmetic: native release builds use
    // fast-math, which can optimize away floating-point isfinite checks.
    double minutes;
    if (!XmodParseFiniteDecimal(g_timelimit.string, minutes) || minutes <= 0) return 0;
    if (minutes > INT_MAX / 60000.0) minutes = INT_MAX / 60000.0;
    const double ms = minutes * state.settings.protectFraction * 60000.0;
    if (ms <= 0) return 0;
    return ms >= INT_MAX ? INT_MAX : static_cast<int>(ms);
}
void clockRound() {
    if (!roundSeen && playing()) {
        roundSeen = true;
        roundStart = now();
        startAnnounced = endAnnounced = false;
        nextCountdown = 0;
    }
    if (roundSeen && playing() && roundDuration < 0 && static_cast<long long>(now()) - roundStart >= 1000)
        roundDuration = duration();
}
bool alive(const gentity_t* ent) {
    return ent && ent->inuse && ent->client && ent->client->pers.connected == CON_CONNECTED &&
        ent->health > 0 && ent->client->ps.stats[STAT_HEALTH] > 0 &&
        !(ent->client->ps.pm_flags & PMF_LIMBO) &&
        (ent->client->sess.sessionTeam == TEAM_AXIS || ent->client->sess.sessionTeam == TEAM_ALLIES);
}
bool inside(const vec3_t location, const Point& point, float radius) {
    if (!std::isfinite(radius) || radius <= 0) return false;
    double squared = 0;
    for (int i = 0; i < 3; ++i) {
        const double delta = static_cast<double>(location[i]) - point.origin[i];
        squared += delta * delta;
    }
    return squared <= static_cast<double>(radius) * radius;
}
const Point* protectionAt(const vec3_t position) {
    for (const Point& point : state.points)
        if (!point.trickplant && inside(position, point, point.radius)) return &point;
    return nullptr;
}
std::string durationText(int milliseconds) {
    const int seconds = milliseconds / 1000 + (milliseconds % 1000 != 0);
    return seconds >= 60 ? std::to_string(seconds / 60) + "m " +
        std::to_string(seconds % 60) + "s" : std::to_string(seconds) + "s";
}
std::string objectiveNames() {
    std::string names;
    for (const Point& point : state.points) {
        if (point.trickplant) continue;
        if (!names.empty()) names += ", ";
        names += point.name;
        if (names.size() > 500) { names.resize(500); names += "..."; break; }
    }
    return names;
}
// A quoted server command must fit the engine's reliable command limit.
std::string networkText(const std::string& input) {
    std::string output;
    for (char value : input) {
        if (output.size() >= 850) break;
        const unsigned char c = static_cast<unsigned char>(value);
        output += c < 32 || c == 127 ? ' ' : c == '"' ? '\'' : c == '\\' ? '/' : value;
    }
    return output;
}
void send(int recipient, const std::string& channel, const std::string& text) {
    if (channel != "chat" && channel != "cp" && channel != "cpm" && channel != "print") return;
    const std::string command = channel + " \"" + networkText(text) +
        (channel == "print" ? "\n\"" : "\"");
    trap_SendServerCommand(recipient, command.c_str());
}
void punish(gentity_t* player) {
    if (!alive(player) || !playing()) return;
    // This is a rules penalty, not weapon damage. Spawn protection cannot bypass it.
    player->client->ps.stats[STAT_HEALTH] = player->health = 0;
    player->client->ps.persistant[PERS_HWEAPON_USE] = 0;
    player_die(player, &g_entities[ENTITYNUM_WORLD], &g_entities[ENTITYNUM_WORLD], 400, MOD_UNKNOWN);
}
int offensiveTeam() {
    char info[MAX_INFO_STRING];
    trap_GetConfigstring(CS_MULTI_INFO, info, sizeof(info));
    const char* defender = Info_ValueForKey(info, "d");
    if (!strcmp(defender, "0")) return TEAM_ALLIES;
    if (!strcmp(defender, "1")) return TEAM_AXIS;
    return TEAM_FREE;
}
void drainCharge() {
    const int offensive = offensiveTeam();
    for (int slot = 0; slot < level.maxclients; ++slot) {
        gentity_t* player = &g_entities[slot];
        DrainSchedule& schedule = drains[slot];
        if (!alive(player) || player->client->sess.sessionTeam != offensive) {
            schedule = DrainSchedule();
            continue;
        }
        const int playerClass = player->client->ps.stats[STAT_PLAYER_CLASS];
        bool inArea = false;
        if (playerClass == PC_COVERTOPS || playerClass == PC_ENGINEER) {
            for (const Point& point : state.points) {
                const float radius = playerClass == PC_COVERTOPS ? point.covertRadius : point.engineerRadius;
                if (!point.trickplant && inside(player->client->ps.origin, point, radius)) {
                    inArea = true;
                    break;
                }
            }
        }
        if (!inArea) {
            schedule = DrainSchedule();
        } else if (schedule.playerClass != playerClass || level.time >= schedule.due) {
            player->client->ps.classWeaponTime = level.time;
            schedule.playerClass = playerClass;
            schedule.due = static_cast<long long>(level.time) +
                (playerClass == PC_COVERTOPS ? state.settings.covertDrainMs : state.settings.engineerDrainMs);
        }
    }
}
}

const std::vector<EventRecord>& eventHistory() { return history; }
void observeEvent(const char* line) {
    if (!line || (strncmp(line, "xmod ", 5) && strncmp(line, "nitmod ", 7))) return;
    const char* category = strchr(line, ' ') + 1;
    if (strncmp(category, "announce:", 9) && strncmp(category, "popup:", 6)) return;
    const char* colon = strchr(category, ':');
    std::string body(colon + 1);
    for (char& ch : body) if (static_cast<unsigned char>(ch) < 32 || ch == 127) ch = ' ';
    const auto start = body.find_first_not_of(' ');
    if (start == std::string::npos) return;
    const std::string message = "nitmod " + std::string(category, colon + 1) + " " +
        body.substr(start, body.find_last_not_of(' ') - start + 1);
    const bool inMatch = playing();
    if (inMatch) observedEvents.insert(message);
    if (inMatch && active()) {
        for (const auto& point : state.points) {
            if (point.objectiveType != 5 && point.objectiveType != 6) continue;
            const auto event = state.events.find(point.value);
            if (event != state.events.end() && event->second == message)
                pendingBlockNotices[{point.objectiveType, point.brushModel}].insert(point.name);
        }
    }
    for (auto& event : history) {
        if (event.message != message) continue;
        if (inMatch && !event.inMatch) { event.inMatch = true; event.time = level.time; }
        return;
    }
    history.push_back({message, level.time, inMatch});
}
void init() {
    history.clear();
    observedEvents.clear();
    resetCommands(-1); // include the console's GUID-removal snapshot
    for (int slot = 0; slot < MAX_CLIENTS; ++slot) clientReset(slot);
    load();
    roundSeen = playing();
    roundStart = now();
    roundDuration = -1;
    startAnnounced = endAnnounced = false;
    nextCountdown = 0;
    countdownPeriod = 0;
    countdownDuration = 0;
}
void shutdown() {
    restoreObjectives();
    resetCommands(-1);
    for (int slot = 0; slot < MAX_CLIENTS; ++slot) clientReset(slot);
    roundSeen = false;
}
void clientReset(int slot) {
    if (slot < 0 || slot >= MAX_CLIENTS) return;
    drains[slot] = DrainSchedule();
    carriers[slot] = CarrierHold();
    resetCommands(slot);
}
bool enabled() { return g_antirush.integer == 2 && state.mode; }
int remainingMs() {
    clockRound();
    if (!roundSeen) return 0;
    const long long remaining = static_cast<long long>(roundStart) + duration() - now();
    return remaining <= 0 ? 0 : remaining >= INT_MAX ? INT_MAX : static_cast<int>(remaining);
}
bool active() {
    if (!enabled() || !playing() || state.settings.protectFraction <= 0) return false;
    const int remaining = remainingMs();
    return roundDuration < 0 || remaining > 0;
}
bool held(int slot) {
    if (slot < 0 || slot >= MAX_CLIENTS || !carriers[slot].pending) return false;
    const gentity_t* player = &g_entities[slot];
    if (!active() || !alive(player) || !(player->r.svFlags & SVF_BOT) ||
        player->client->sess.sessionTeam != carriers[slot].team ||
        !player->client->ps.powerups[carriers[slot].powerup] ||
        !protectionAt(carriers[slot].pickupOrigin)) {
        carriers[slot] = CarrierHold();
        return false;
    }
    return true;
}
void changed() {
    restoreObjectives();
    if (active()) protectObjectives();
    for (DrainSchedule& schedule : drains) schedule = DrainSchedule();
    for (int slot = 0; slot < MAX_CLIENTS; ++slot) held(slot);
    nextCountdown = 0;
}
void announce(const std::string& key, const std::map<std::string, std::string>& values, bool setup) {
    if (!state.settings.messagesEnabled || (!setup && !enabled())) return;
    const auto message = state.settings.messages.find(key);
    if (message == state.settings.messages.end()) return;
    std::string text = message->second.text;
    for (const auto& value : values) {
        const std::string token = "{" + value.first + "}";
        size_t offset = 0;
        while ((offset = text.find(token, offset)) != std::string::npos) {
            text.replace(offset, token.size(), value.second);
            offset += value.second.size();
        }
    }
    send(-1, message->second.channel, text);
}
void notify(int slot) {
    if (!active() || !state.settings.messagesEnabled || objectiveNames().empty()) return;
    send(slot, "cp", "^3AntiRush:^7 objectives protected for " + durationText(remainingMs()));
}
void frame() {
    pumpReplies();
    clockRound();
    for (int slot = 0; slot < MAX_CLIENTS; ++slot) held(slot);
    if (!enabled() || !playing()) { restoreObjectives(); return; }
    const std::string names = objectiveNames();
    const int remaining = remainingMs();
    if (active()) {
        endAnnounced = false;
        protectObjectives();
        drainCharge();
        if (roundDuration < 0) return;
        if (!startAnnounced && static_cast<long long>(now()) - roundStart >= state.settings.startMessageDelayMs) {
            if (!names.empty()) announce("START", {{"duration", durationText(duration())}, {"objectives", names}});
            startAnnounced = true;
        }
        const int interval = state.settings.countdownMs;
        if (interval > 0) {
            const long long ending = static_cast<long long>(roundStart) + duration();
            if (!nextCountdown || interval != countdownPeriod || duration() != countdownDuration) {
                // Align announcements with the expiry (whole minutes remaining).
                nextCountdown = ending - static_cast<long long>((remaining - 1) / interval) * interval;
                countdownPeriod = interval;
                countdownDuration = duration();
            }
            if (now() >= nextCountdown) {
                const long long skipped = (static_cast<long long>(now()) - nextCountdown) / interval;
                const long long boundary = nextCountdown + skipped * interval;
                const int remainingAtBoundary = static_cast<int>(ending - boundary);
                const int seconds = remainingAtBoundary / 1000 + (remainingAtBoundary % 1000 != 0);
                nextCountdown = boundary + interval;
                if (!names.empty()) announce("COUNTDOWN", {{"remaining", durationText(remainingAtBoundary)},
                    {"minutes", std::to_string(seconds / 60)}, {"seconds", std::to_string(seconds % 60)}});
            }
        } else nextCountdown = 0;
    } else if (!endAnnounced) {
        restoreObjectives();
        if (duration() > 0 && !names.empty()) announce("END", {{"objectives", names}});
        endAnnounced = true;
    }
}
bool objectivePickup(gentity_t* objective, gentity_t* player) {
    if (!active() || !objective || !alive(player)) return true;
    for (const Point& point : state.points) {
        if ((point.objectiveType == 1 || point.objectiveType == 2) && matchesFlag(point, *objective)) {
            for (const ProtectedFlag& flag : protectedFlags)
                if (&g_entities[flag.slot] == objective && flag.spawnCount == objective->spawnCount) return false;
        }
    }
    const Point* point = protectionAt(player->client->ps.origin);
    if (!point) return true;
    const std::map<std::string, std::string> values = {
        {"player", player->client->pers.netname}, {"objective", point->name}};
    if (player->r.svFlags & SVF_BOT) {
        const int slot = static_cast<int>(player - g_entities);
        if (!carriers[slot].pending) announce("BOT", values);
        carriers[slot].pending = true;
        carriers[slot].team = player->client->sess.sessionTeam;
        carriers[slot].powerup = objective->classname && !strcmp(objective->classname, "team_CTF_redflag")
            ? PW_REDFLAG : PW_BLUEFLAG;
        VectorCopy(player->client->ps.origin, carriers[slot].pickupOrigin);
        VectorClear(player->client->ps.velocity);
        return true;
    }
    announce("RUSH", values);
    punish(player);
    return false;
}
bool dynamiteArmed(gentity_t* dynamite, gentity_t* armer) {
    if (!enabled() || !playing() || !dynamite || !dynamite->inuse) return true;
    const Point* point = active() ? protectionAt(dynamite->r.currentOrigin) : nullptr;
    if (point) {
        announce("RUSH", {{"player", armer && armer->client ? armer->client->pers.netname : "unknown"},
            {"objective", point->name}});
        punish(armer);
        return false;
    }
    for (const Point& trick : state.points) {
        if (!trick.trickplant || !inside(dynamite->r.currentOrigin, trick, trick.radius)) continue;
        if (armer && armer->client) announce("TRICKPLANT", {{"player", armer->client->pers.netname}});
        else announce("TRICKPLANT_UNKNOWN", {});
        return false;
    }
    return true;
}
bool entityPosition(const gentity_t* ent, vec3_t position, bool objective) {
    if (!ent || !ent->inuse) return false;
    VectorCopy(ent->r.currentOrigin, position);
    if (objective && (ent->r.bmodel || (ent->classname && !strcmp(ent->classname, "func_explosive")))) {
        bool valid = true, extent = false;
        for (int i = 0; i < 3; ++i) {
            valid = valid && std::isfinite(ent->r.absmin[i]) && std::isfinite(ent->r.absmax[i]) &&
                ent->r.absmax[i] >= ent->r.absmin[i];
            extent = extent || ent->r.absmax[i] > ent->r.absmin[i];
        }
        if (valid && extent) for (int i = 0; i < 3; ++i)
            position[i] = ent->r.absmin[i] * 0.5f + ent->r.absmax[i] * 0.5f;
    }
    for (int i = 0; i < 3; ++i) if (!std::isfinite(position[i])) return false;
    return true;
}
std::string entityName(const gentity_t* ent) {
    if (!ent) return "unknown";
    if (ent->message && *ent->message) return sanitizeText(ent->message);
    if (ent->track && *ent->track) return sanitizeText(ent->track);
    if (ent->targetname && *ent->targetname) return sanitizeText(ent->targetname);
    if (ent->scriptName && *ent->scriptName) return sanitizeText(ent->scriptName);
    return "unknown";
}
}
