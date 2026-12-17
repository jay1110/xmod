#include <bgame/impl.h>
#include <game/xmod_globals.h>

extern vmCvar_t g_warnDecay, g_warnMuteLevel, g_warnBanLevel;

namespace cmd {

Warn::Warn() : AbstractBuiltin("warn") {
    __usage << xvalue("!" + _name) << ' ' << xvalue("PLAYER") << ' ' << xvalue("REASON");
    __descr << "Send a private warning (+1 point). Thresholds can mute or temporarily ban players.";
}

AbstractCommand::PostAction Warn::doExecute(Context& txt) {
    if (txt._args.size() < 3) return PA_USAGE;
    Client* target;
    if (lookupPLAYER(txt._args[1], txt, target) || isHigherLevelError(*target, txt))
        return PA_ERROR;
    string reason;
    str::concatArgs(txt._args, reason, 2);
    if (reason.empty()) return PA_USAGE;

    const int slot = target->slot;
    if (txt._client && (txt._client == target ||
            (!getPlayerGuid(slot).empty() && getPlayerGuid(slot) == getPlayerGuid(txt._client->slot)))) {
        txt._ebuf << "You cannot warn yourself.";
        return PA_ERROR;
    }

    int points = 0;
    const time_t now = time(nullptr);
    auto session = ::xmod::g_sessions[slot];
    const bool saved = session && session->isAuthenticated() && ::xmod::g_database &&
        ::xmod::g_database->addWarning(session->getUserId(), now, 1, g_warnDecay.integer ? 3600 : 0, points);
    Buffer msg;
    msg << "Warning from " << xvalue(txt._client ? getPlayerNamex(txt._client->slot) : "console") << ": " << xvalue(reason);
    if (saved) msg << " (level " << points << ")";
    printPm(target, msg, true);
    msg.reset();
    msg << _name << ": " << xvalue(getPlayerNamex(target->slot)) << " was warned.";
    if (!saved) {
        msg << " Warning level not saved. No automatic penalty.";
    } else {
        msg << " Level " << points << ".";
        const bool ban = g_warnBanLevel.integer > 0 && points >= g_warnBanLevel.integer;
        const bool mute = g_warnMuteLevel.integer > 0 && points >= g_warnMuteLevel.integer;
        const auto permitted = [&](const char* command) {
            auto it = registry.find(command);
            return !txt._client || (it != registry.end() && it->second->hasPermission(txt));
        };
        bool banned = false;
        if (ban && cache::kickTime > 0 && permitted("ban") && !getPlayerGuid(slot).empty()) {
            // A warning applies to this account only, never to a shared address.
            banned = ::xmod::g_database->banUser(getPlayerGuid(slot), "", "", getPlayerName(slot),
                txt._user.name, reason, now + cache::kickTime);
            if (banned) {
                msg << " Banned for " << cache::kickTime << " seconds.";
                Buffer drop;
                drop << "Warning limit reached. Temporary ban for " << cache::kickTime << " seconds.";
                SEngine::dropClient(slot, drop, "Warning limit reached.");
            }
        }
        if (ban && !banned) msg << " Ban not applied.";
        if (!banned && mute && !isPlayerMuted(slot)) {
            if (permitted("mute") && G_MutePlayer(&target->gentity, txt._user.namex.c_str(), reason)) {
                msg << " Muted.";
                trap_SendServerCommand(slot, "cp \"Warning limit reached. You have been muted.\"");
            } else {
                msg << " Mute not applied.";
            }
        }
    }
    printCpm(txt._client, msg, true);
    return PA_NONE;
}

} // namespace cmd
