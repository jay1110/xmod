#include <algorithm>
#include <bgame/impl.h>

namespace cmd {
Stats::Stats() : AbstractBuiltin("stats", true) {
    __usage << xvalue("!stats") << " [" << xvalue("PLAYER") << ']';
    __descr << "Show current round statistics for yourself or a player (name/slot).";
}

AbstractCommand::PostAction Stats::doExecute(Context& txt) {
    if (txt._args.size() > 2) return PA_USAGE;
    Client* target = txt._client;
    if (txt._args.size() == 2 && lookupPLAYER(txt._args[1], txt, target)) return PA_ERROR;
    if (!target) return PA_USAGE;

    const gclient_t& cl = target->gclient;
    int hits = 0, shots = 0;
    for (int i = 0; i < WS_MAX; ++i) {
        hits += cl.sess.aWeaponStats[i].hits;
        shots += cl.sess.aWeaponStats[i].subshots ? cl.sess.aWeaponStats[i].subshots : cl.sess.aWeaponStats[i].atts;
    }
    const int accuracy = shots > 0 ? (int)(100.0 * hits / shots) : 0;
    Buffer buf;
    buf << xheader("-ROUND STATISTICS") << '\n' << xvalue(cl.pers.netname)
        << '\n' << "Kills: " << xvalue(cl.sess.kills) << "  Deaths: " << xvalue(cl.sess.deaths)
        << "  Headshots: " << xvalue(cl.sess.headshots)
        << '\n' << "Spree: " << xvalue(cl.pers.killspreekills)
        << "  Best spree: " << xvalue(cl.pers.roundAwards.bestSpree)
        << '\n' << "Damage given: " << xvalue(cl.sess.damage_given)
        << "  Received: " << xvalue(cl.sess.damage_received)
        << '\n' << "Accuracy: " << xvalue(accuracy) << "% (" << xvalue(hits) << '/' << xvalue(shots) << ')'
        << '\n' << "Revives: " << xvalue(cl.sess.aWeaponStats[WS_SYRINGE].hits)
        << "  Best revive spree: " << xvalue(cl.pers.roundAwards.bestReviveSpree);
    print(txt._client, buf);
    return PA_NONE;
}

SmgStats::SmgStats() : AbstractBuiltin("smgstats", true) {
    __usage << xvalue("!smgstats");
    __descr << "Compare SMG accuracy, hits, shots and kills for connected players this round.";
}

AbstractCommand::PostAction SmgStats::doExecute(Context& txt) {
    if (txt._args.size() != 1) return PA_USAGE;
    struct Row { int slot, kills, hits, shots; };
    std::vector<Row> rows;
    for (int i = 0; i < level.numConnectedClients; ++i) {
        const int slot = level.sortedClients[i];
        const gclient_t &cl = level.clients[slot];
        if (cl.pers.connected != CON_CONNECTED) continue;
        Row row = {slot, 0, 0, 0};
        const int weapons[] = {WS_MP40, WS_THOMPSON, WS_STEN, WS_PPSH};
        for (int weapon : weapons) {
            const weapon_stat_t &s = cl.sess.aWeaponStats[weapon];
            row.kills += s.kills;
            row.shots += s.atts;
            row.hits += s.hits;
        }
        if (row.shots || row.hits || row.kills) rows.push_back(row);
    }
    std::sort(rows.begin(), rows.end(), [](const Row &a, const Row &b) {
        if (a.kills != b.kills) return a.kills > b.kills;
        if (a.hits != b.hits) return a.hits > b.hits;
        return a.slot < b.slot;
    });
    Buffer buf;
    buf << xheader("-ROUND SMG STATISTICS") << '\n';
    if (rows.empty()) buf << "No SMG activity this round.";
    for (const Row &row : rows) {
        buf << xvalue(level.clients[row.slot].pers.netname) << "  Kills " << row.kills
            << "  Hits/shots " << row.hits << '/' << row.shots << "  ";
        if (row.shots) buf << int(100.0 * row.hits / row.shots) << '%';
        else buf << '-';
        buf << '\n';
    }
    print(txt._client, buf);
    return PA_NONE;
}
}
