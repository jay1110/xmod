#include <bgame/impl.h>
#include <climits>

namespace {
bool participant(const gclient_t &client) {
    return client.pers.connected == CON_CONNECTED &&
           (client.sess.sessionTeam == TEAM_AXIS || client.sess.sessionTeam == TEAM_ALLIES);
}

int leader(int &score) {
    int best = -1;
    score = INT_MIN;
    for (int i = 0; i < level.maxclients; ++i) {
        const auto &client = level.clients[i];
        if (!participant(client)) continue;
        if (client.pers.dmFrags > score) {
            score = client.pers.dmFrags;
            best = i;
        } else if (client.pers.dmFrags == score) {
            best = -1;
        }
    }
    return best;
}
}

void G_UpdateDMInfo(bool newRound) {
    if (g_gametype.integer != GT_WOLF_DM) return;
    static int limit, flags;
    if (!newRound && limit == g_DMFragLimit.integer && flags == g_DMOptions.integer) return;
    const bool spectatorViewChanged = !newRound && ((flags ^ g_DMOptions.integer) & 8);
    limit = g_DMFragLimit.integer;
    flags = g_DMOptions.integer;
    char info[MAX_INFO_STRING];
    trap_GetConfigstring(CS_MULTI_INFO, info, sizeof(info));
    Info_SetValueForKey(info, "dmLimit", va("%d", limit));
    Info_SetValueForKey(info, "dmFlags", va("%d", flags));
    if (newRound) {
        Info_SetValueForKey(info, "dmWinner", "-1");
        Info_SetValueForKey(info, "dmWinnerName", "");
        Info_SetValueForKey(info, "dmWinnerFrags", "0");
    }
    trap_SetConfigstring(CS_MULTI_INFO, info);
    if (spectatorViewChanged) {
        for (int i = 0; i < level.maxclients; ++i) {
            if (level.clients[i].pers.connected == CON_CONNECTED && level.clients[i].sess.sessionTeam == TEAM_SPECTATOR)
                ClientUserinfoChanged(i);
        }
    }
}

bool G_HasShoutcasterView(const gclient_t *client) {
    return client->sess.shoutcaster ||
           (g_gametype.integer == GT_WOLF_DM && (g_DMOptions.integer & 8) && client->sess.sessionTeam == TEAM_SPECTATOR);
}

void G_DMRecordDeath(gentity_t *victim, gentity_t *attacker, int meansOfDeath) {
    if (cvars::gameState.ivalue != GS_PLAYING || level.intermissionQueued || meansOfDeath == MOD_SWITCHTEAM ||
        !participant(*victim->client)) return;
    const bool enemyKill = attacker != victim && attacker && attacker->client && participant(*attacker->client);
    auto &score = (enemyKill ? attacker : victim)->client->pers.dmFrags;
    if (enemyKill) {
        if (score < INT_MAX) ++score;
        if ((g_DMOptions.integer & 1) && attacker->health > 0) {
            const int room = attacker->client->ps.stats[STAT_MAX_HEALTH] - attacker->health;
            if (room > 0) attacker->health += room < 20 ? room : 20;
        }
    } else if (score > -INT_MAX) {
        --score;
    }
}

void G_CheckDMEnd() {
    if (cvars::gameState.ivalue != GS_PLAYING || level.intermissionQueued) return;
    int bestScore;
    if (g_DMFragLimit.integer > 0 && leader(bestScore) >= 0 && bestScore >= g_DMFragLimit.integer) {
        LogExit("DM frag limit.");
    } else if (g_timelimit.value > 0 && !level.warmupEndTime &&
               level.timeCurrent - level.startTime >= g_timelimit.value * 60000.f) {
        LogExit("DM timelimit.");
    }
}

void G_PublishDMResult() {
    int score;
    const int winner = leader(score);
    if (score == INT_MIN) score = 0;
    std::string name;
    if (winner >= 0) {
        for (const unsigned char *p = reinterpret_cast<const unsigned char *>(level.clients[winner].pers.netname); *p; ++p) {
            if (*p >= 32 && *p != 127 && *p != '"' && *p != '\\' && *p != ';') name += static_cast<char>(*p);
        }
        if (name.empty()) name = va("Player %d", winner);
    }
    char info[MAX_INFO_STRING];
    trap_GetConfigstring(CS_MULTI_INFO, info, sizeof(info));
    Info_SetValueForKey(info, "dmWinner", va("%d", winner));
    Info_SetValueForKey(info, "dmWinnerName", name.c_str());
    Info_SetValueForKey(info, "dmWinnerFrags", va("%d", score));
    trap_SetConfigstring(CS_MULTI_INFO, info);
    trap_SendServerCommand(-1, va("print \"Deathmatch: %s^7 (%d %s).\n\"", winner < 0 ? "Draw" : name.c_str(),
                                  score, score == 1 || score == -1 ? "frag" : "frags"));
    G_LogPrintf("DM result: winner %d, frags %d, %s\n", winner, score, name.c_str());
}
