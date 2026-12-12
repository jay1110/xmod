#include <algorithm>
#include <bgame/impl.h>
#include "g_mapvote.h"
#include "g_mapvote_pool.h"
#include "xmod_globals.h"
#include <climits>

namespace mapvote {
namespace {
struct Voter {
    std::vector<int> choices;
    bool subscribed = false;
    bool needsOwn = false;
    int nextListTime = 0;
    int nextQueryTime = 0;
    int nextWarningTime = 0;
};

struct Election {
    int epoch = 0;
    int completedCycleMaps = -1;
    int flags = 0;
    int minAge = 0;
    float readyPercent = 0;
    bool closed = false;
    bool tallyChanged = false;
    int nextUpdate = 0;
    std::vector<Candidate> maps;
    std::vector<int> scores;
    Voter voters[MAX_CLIENTS];
};
Election poll;

bool enabled() {
    return g_gametype.integer == GT_WOLF_MAPVOTE ||
           (g_gametype.integer == GT_WOLF_TDM && (g_TDMOptions.integer & 8)) ||
           (g_gametype.integer == GT_WOLF_DM && (g_DMOptions.integer & 16384));
}

bool eligible(int slot) {
    return slot >= 0 && slot < level.maxclients && level.clients[slot].pers.connected == CON_CONNECTED &&
           !(g_entities[slot].r.svFlags & SVF_BOT);
}

int intArg(int index) {
    char arg[MAX_STRING_CHARS];
    trap_Argv(index, arg, sizeof(arg));
    if (!arg[0]) return -1;
    int value = 0;
    for (const char* p = arg; *p; ++p) {
        if (*p < '0' || *p > '9') return -1;
        const int digit = *p - '0';
        if (value > (INT_MAX - digit) / 10) return -1;
        value = value * 10 + digit;
    }
    return value;
}

void sendOwn(int slot) {
    Voter& voter = poll.voters[slot];
    std::string message = va("mvown %d", poll.epoch);
    for (int id : voter.choices) message += va(" %d", id);
    trap_SendServerCommand(slot, message.c_str());
    voter.needsOwn = false;
}

std::string tallyMessage() {
    std::string message = va("mvtally %d", poll.epoch);
    for (int score : poll.scores) message += va(" %d", score);
    return message;
}

void sendList(int slot, bool includeXpCycle) {
    Voter& voter = poll.voters[slot];
    if (level.time < voter.nextListTime) return;
    voter.nextListTime = level.time + 1000;
    voter.subscribed = true;
    std::string header = va("mvbegin %d %d %d %d %g", poll.epoch, poll.flags, poll.minAge,
                            static_cast<int>(poll.maps.size()), poll.readyPercent);
    if (includeXpCycle) {
        int position = 0, length = 0;
        if (poll.completedCycleMaps >= 0 && g_resetXPMapCount.integer > 0 &&
            !(g_xpSave.integer & XPSAVE_KEEP_MAPVOTE_XP) && enabled()) {
            length = g_resetXPMapCount.integer;
            position = poll.completedCycleMaps >= length ? length : poll.completedCycleMaps + 1;
        }
        header += va(" %d %d", position, length);
    }
    trap_SendServerCommand(slot, header.c_str());
    // Each reliable is below the ET command limit, even with 63-byte BSP names.
    // IDs are offsets in this immutable election, independent of client sorting.
    std::string message;
    for (size_t id = 0; id < poll.maps.size(); ++id) {
        const Candidate& candidate = poll.maps[id];
        const std::string item = va(" %s %d", candidate.name.c_str(), candidate.age);
        if (message.size() + item.size() >= 900) {
            trap_SendServerCommand(slot, message.c_str());
            message.clear();
        }
        if (message.empty()) message = va("mvitems %d %d", poll.epoch, static_cast<int>(id));
        message += item;
    }
    if (!message.empty()) trap_SendServerCommand(slot, message.c_str());
    trap_SendServerCommand(slot, tallyMessage().c_str());
    sendOwn(slot);
}

void adjustScores(const std::vector<int>& choices, int direction) {
    for (size_t rank = 0; rank < choices.size(); ++rank) {
        const int weight = (poll.flags & 4) ? 3 - static_cast<int>(rank) : 1;
        poll.scores[choices[rank]] += weight * direction;
    }
    poll.tallyChanged = true;
}

void warn(int slot, const char* text) {
    Voter& voter = poll.voters[slot];
    if (level.time < voter.nextWarningTime) return;
    voter.nextWarningTime = level.time + 1000;
    trap_SendServerCommand(slot, va("print \"^3Map vote: %s\n\"", text));
    voter.needsOwn = true;
}

void cast(int slot) {
    const int count = trap_Argc() - 2;
    const int limit = (poll.flags & 4) ? 3 : 1;
    if (count < 0 || count > limit) {
        warn(slot, "too many preferences for this election.");
        return;
    }
    std::vector<int> choices;
    for (int rank = 0; rank < count; ++rank) {
        const int id = intArg(rank + 2);
        if (id < 0 || static_cast<size_t>(id) >= poll.maps.size()) {
            warn(slot, "select an offered map.");
            return;
        }
        for (int previous : choices) if (previous == id) {
            warn(slot, "each preference must be a different map.");
            return;
        }
        choices.push_back(id);
    }
    Voter& voter = poll.voters[slot];
    if (voter.choices != choices) {
        adjustScores(voter.choices, -1);
        adjustScores(choices, 1);
        voter.choices.swap(choices);
    }
    voter.subscribed = true;
    voter.needsOwn = true;
}

bool better(int candidate, int current) {
    if (poll.scores[candidate] != poll.scores[current]) return poll.scores[candidate] > poll.scores[current];
    // Unplayed maps have no age in the DB and outrank all visited maps for "oldest".
    int a = poll.maps[candidate].age, b = poll.maps[current].age;
    if (a < 0) a = INT_MAX;
    if (b < 0) b = INT_MAX;
    return (poll.flags & 1) ? a > b : a < b; // equal ages keep the earlier offer
}
}

bool xpCycleActive() {
    return g_resetXPMapCount.integer > 0 && enabled();
}

void init() {
    poll = Election();
    const bool allowReset = enabled() && !(g_xpSave.integer & XPSAVE_KEEP_MAPVOTE_XP);
    bool reset;
    int completed;
    if (xmod::g_database && xmod::g_database->startXpCycleMap(g_resetXPMapCount.integer, allowReset, completed, reset)) {
        poll.completedCycleMaps = completed;
        if (reset) {
            // GAME_INIT precedes every ClientConnect, including same-map rematches.
            // Keep the separate identity/team session and clear only XP and weapon stats.
            for (int slot = 0; slot < MAX_CLIENTS; ++slot) {
                trap_Cvar_Set(va("sessionstats%d", slot), "");
                trap_Cvar_Set(va("wstats%d", slot), "");
            }
            G_LogPrintf("MapVote: XP cycle completed; cleared saved XP and weapon statistics.\n");
        }
    } else if (xpCycleActive()) {
        G_LogPrintf("MapVote: XP cycle state unavailable; preserving XP.\n");
    }
    char target[MAX_QPATH], rotation[MAX_STRING_CHARS], current[MAX_STRING_CHARS];
    trap_Cvar_VariableStringBuffer("xmod_mapvoteTarget", target, sizeof(target));
    if (!target[0]) return;
    // The engine replaces nextmap with "map_restart 0" when it loads a BSP.
    // Carry the operator's complete command as data, including quotes/semicolons.
    // Honor any new rotation already selected by the destination map.
    if (!Q_stricmp(target, level.rawmapname) && enabled()) {
        trap_Cvar_VariableStringBuffer("nextmap", current, sizeof(current));
        if (!Q_stricmp(current, "map_restart 0") || !current[0]) {
            trap_Cvar_VariableStringBuffer("xmod_mapvoteRotation", rotation, sizeof(rotation));
            trap_Cvar_Set("nextmap", rotation);
        }
    }
    trap_Cvar_Set("xmod_mapvoteTarget", "");
    trap_Cvar_Set("xmod_mapvoteRotation", "");
}

void begin() {
    if (!enabled() || poll.epoch) return;
    const int previous = trap_Cvar_VariableIntegerValue("xmod_mapvoteEpoch");
    const int clock = static_cast<int>(time(NULL) & INT_MAX);
    poll.epoch = previous >= clock && previous < INT_MAX ? previous + 1 : (clock ? clock : 1);
    trap_Cvar_Set("xmod_mapvoteEpoch", va("%d", poll.epoch));
    poll.maps = buildPool();
    poll.flags = g_mapVoteFlags.integer & 15;
    poll.minAge = g_minMapAge.integer >= -1 ? g_minMapAge.integer : -1;
    poll.readyPercent = Com_Clamp(0, 100, g_intermissionReadyPercent.value);
    poll.scores.assign(poll.maps.size(), 0);
    G_LogPrintf("MapVote: opened election %d with %d maps (flags %d)\n", poll.epoch,
                static_cast<int>(poll.maps.size()), poll.flags);
}

bool clientCommand(int slot, const char* command) {
    const bool list = !Q_stricmp(command, "immaplist");
    const bool tally = !Q_stricmp(command, "imvotetally");
    if (!list && !tally && Q_stricmp(command, "mapvote")) return false;
    if (cvars::gameState.ivalue != GS_INTERMISSION ||
        !poll.epoch || poll.closed || !eligible(slot)) return true;
    if (list) {
        if (trap_Argc() == 1) {
            sendList(slot, false);
        } else if (trap_Argc() == 2) {
            char option[16];
            trap_Argv(1, option, sizeof(option));
            if (!Q_stricmp(option, "xp")) sendList(slot, true);
        }
        return true;
    }
    if (intArg(1) != poll.epoch) {
        warn(slot, "this ballot has expired. Request the current map list.");
        return true;
    }
    if (tally) {
        Voter& voter = poll.voters[slot];
        if (trap_Argc() == 2 && level.time >= voter.nextQueryTime) {
            voter.nextQueryTime = level.time + 500;
            trap_SendServerCommand(slot, tallyMessage().c_str());
            sendOwn(slot);
        }
    } else cast(slot);
    return true;
}

void disconnect(int slot) {
    if (!poll.epoch || poll.closed || slot < 0 || slot >= MAX_CLIENTS) return;
    Voter& voter = poll.voters[slot];
    if (!voter.choices.empty()) adjustScores(voter.choices, -1);
    voter = Voter();
}

void update() {
    if (!poll.epoch || poll.closed || level.time < poll.nextUpdate) return;
    poll.nextUpdate = level.time + 250;
    const std::string tally = poll.tallyChanged ? tallyMessage() : "";
    for (int i = 0; i < level.maxclients; ++i) {
        Voter& voter = poll.voters[i];
        if (!voter.subscribed || !eligible(i)) continue;
        if (!tally.empty()) trap_SendServerCommand(i, tally.c_str());
        if (voter.needsOwn) sendOwn(i);
    }
    poll.tallyChanged = false;
}

bool readyToExit() {
    if (!poll.epoch || !(poll.flags & 2) || poll.maps.empty()) return true;
    int humans = 0, voted = 0;
    for (int i = 0; i < level.maxclients; ++i) {
        if (!eligible(i)) continue;
        ++humans;
        if (!poll.voters[i].choices.empty()) ++voted;
    }
    return voted * 100 >= humans * poll.readyPercent;
}

bool queueNextMap() {
    if (!poll.epoch && !enabled()) return false;
    if (poll.closed) return true; // ExitLevel already queued the transition this frame.
    poll.closed = true;
    if (poll.epoch && xpCycleActive() &&
        (poll.completedCycleMaps < 0 || !xmod::g_database || !xmod::g_database->finishXpCycleMap(g_resetXPMapCount.integer,
                                    !(g_xpSave.integer & XPSAVE_KEEP_MAPVOTE_XP)))) {
        G_LogPrintf("MapVote: failed to record the completed map for the XP cycle.\n");
    }
    if (poll.epoch) recordVotes(poll.maps, poll.scores);
    std::vector<int> ranked;
    for (size_t id = 0; id < poll.maps.size(); ++id) {
        if (poll.scores[id] > 0) ranked.push_back(static_cast<int>(id));
    }
    std::stable_sort(ranked.begin(), ranked.end(), better);
    int winner = -1;
    for (int id : ranked) {
        if (mapInstalled(poll.maps[id].name)) {
            winner = id;
            break;
        }
    }
    char rotation[MAX_STRING_CHARS];
    trap_Cvar_VariableStringBuffer("nextmap", rotation, sizeof(rotation));
    if (winner == -1) {
        G_LogPrintf("MapVote: no available map with votes, using %s\n", rotation[0] ? "nextmap" : "map_restart");
        trap_SendConsoleCommand(EXEC_APPEND, rotation[0] ? "vstr nextmap\n" : "map_restart 0\n");
        return true;
    }
    const char* name = poll.maps[winner].name.c_str();
    trap_Cvar_Set("xmod_mapvoteRotation", rotation);
    trap_Cvar_Set("xmod_mapvoteTarget", name);
    G_LogPrintf("MapVote: %s won with %d points\n", name, poll.scores[winner]);
    trap_SendServerCommand(-1, va("print \"^3Map vote winner: ^7%s (%d points)\n\"", name, poll.scores[winner]));
    trap_SendConsoleCommand(EXEC_APPEND, va("map %s\n", name));
    return true;
}
}
