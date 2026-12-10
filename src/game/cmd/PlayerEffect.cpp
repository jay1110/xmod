#include <bgame/impl.h>

namespace cmd {

PlayerEffect::PlayerEffect(const char* name, Effect effect)
    : AbstractBuiltin(name), _effect(effect)
{
    __usage << xvalue("!" + _name);
    if (effect == POISON) __usage << ' ' << xvalue("PLAYER");
    if (effect == HEALTH_PACK || effect == AMMO_PACK) __usage << ' ' << _ovalue("PLAYER");
    switch (effect) {
        case HEALTH_PACK: __descr << "Drop a health pack at the player."; break;
        case AMMO_PACK: __descr << "Drop an ammo pack at the player."; break;
        case POISON: __descr << "Poison a player."; break;
        case GIB_SELF: __descr << "Gib yourself."; break;
    }
}

AbstractCommand::PostAction PlayerEffect::doExecute(Context& txt)
{
    if (txt._args.size() > 2 || (_effect == GIB_SELF && txt._args.size() != 1) ||
        (_effect == POISON && txt._args.size() != 2)) return PA_USAGE;

    Client* target = txt._client;
    if (txt._args.size() == 2 && lookupPLAYER(txt._args[1], txt, target)) return PA_ERROR;
    if (!target) {
        txt._ebuf << "This command needs a player.";
        return PA_ERROR;
    }
    if (isHigherLevelError(*target, txt) || isNotOnTeamError(*target, txt) || isDeadError(*target, txt))
        return PA_ERROR;

    gentity_t* ent = &target->gentity;
    if (_effect == POISON) {
        G_AddPoisonEvent(ent, ent);
    } else if (_effect == GIB_SELF) {
        if (level.match_pause != PAUSE_NONE || g_slashKill.integer == KILL_DISABLE ||
            (g_gametype.integer == GT_WOLF_TDM && (g_TDMOptions.integer & 2)) ||
            (g_gametype.integer == GT_WOLF_DM && (g_DMOptions.integer & 4)) || G_IsPoisoned(ent)) {
            txt._ebuf << "Self-kill is currently disabled.";
            return PA_ERROR;
        }
        ent->flags &= ~FL_GODMODE;
        ent->health = ent->client->ps.stats[STAT_HEALTH] = GIB_HEALTH - 1;
        ent->client->ps.persistant[PERS_HWEAPON_USE] = 0;
        ent->client->pers.slashKillTime = ent->client->ps.classWeaponTime;
        player_die(ent, ent, ent, 100000, MOD_SUICIDE);
        ent->client->sess.deaths++;
    } else {
        const bool ammo = _effect == AMMO_PACK;
        gitem_t* item = ammo ? BG_FindItem("Ammo Pack") : BG_FindItemForClassName("item_health");
        if (!item || G_AvailableEntitySlots() <= MAX_CLIENTS) {
            txt._ebuf << "Cannot spawn a pack.";
            return PA_ERROR;
        }
        vec3_t velocity = { static_cast<float>(crandom()) * 100.f, static_cast<float>(crandom()) * 100.f, 75.f };
        gentity_t* pack = LaunchItem(item, ent->r.currentOrigin, velocity, target->slot);
        pack->parent = ent;
        if (ammo) pack->count = pack->s.density = 1;
        G_SchedulePackSink(pack, ammo ? g_ammoPackSinkDelay.integer : g_medPackSinkDelay.integer);
    }
    Buffer message;
    message << _name << ": " << xvalue(getPlayerNamex(target->slot));
    printCpm(txt._client, message);
    return PA_NONE;
}

} // namespace cmd
