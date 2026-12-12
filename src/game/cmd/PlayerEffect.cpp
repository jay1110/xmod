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
        G_RecordProfileEvent(ent, ProfileEvent::Death);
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

Give::Give() : AbstractBuiltin("give")
{
    __usage << xvalue("!give PLAYER ITEM") << ' ' << _ovalue("AMOUNT");
    __descr << "Give an item or supplies to a player.";
}

AbstractCommand::PostAction Give::doExecute(Context& txt)
{
    if (txt._args.size() < 3) return PA_USAGE;
    Client* target;
    if (lookupPLAYER(txt._args[1], txt, target) || isHigherLevelError(*target, txt) ||
        isNotOnTeamError(*target, txt) || isDeadError(*target, txt)) return PA_ERROR;
    if (cvars::bg_panzerWar.ivalue || cvars::bg_sniperWar.ivalue || cvars::bg_rifleGrenadeWar.ivalue) {
        txt._ebuf << "Equipment grants are disabled during weapon wars.";
        return PA_ERROR;
    }
    const string key = str::toLowerCopy(txt._args[2]);
    gentity_t* ent = &target->gentity;
    int amount = 0;
    if (key == "skill" && txt._args.size() == 5) {
        int cls;
        if (!Page::number(txt._args[3], cls) || cls >= SK_NUM_SKILLS || !Page::number(txt._args[4], amount))
            return PA_USAGE;
        G_AddSkillPoints(ent, static_cast<skillType_t>(cls), amount);
        return PA_NONE;
    }
    if (txt._args.size() == 3 || (txt._args.size() == 4 && Page::number(txt._args[3], amount))) {
        if ((key == "ammo" || key == "allammo" || key == "all") && amount > 9999) return PA_USAGE;
        if (G_GivePlayer(ent, key, amount, txt._args.size() == 4)) return PA_NONE;
        if (key == "charge" && txt._args.size() == 3) {
            ent->client->ps.classWeaponTime = -999999;
            return PA_NONE;
        }
    }
    string name;
    str::concatArgs(txt._args, name, 2);
    gitem_t* item = BG_FindItem(name.c_str());
    if (!item) item = BG_FindItemForClassName(name.c_str());
    if (!item || G_AvailableEntitySlots() <= MAX_CLIENTS) {
        txt._ebuf << "Unknown item, invalid amount or no free entity slots.";
        return PA_ERROR;
    }
    Drop_Item(ent, item, 0, qfalse);
    return PA_NONE;
}

Disguise::Disguise() : AbstractBuiltin("disguise")
{
    __usage << xvalue("!disguise PLAYER s|m|e|f|c|0-4|-1");
    __descr << "Set or remove a player's disguise.";
}

AbstractCommand::PostAction Disguise::doExecute(Context& txt)
{
    if (txt._args.size() < 3) return PA_USAGE;
    Client* target;
    if (lookupPLAYER(txt._args[1], txt, target) || isHigherLevelError(*target, txt) ||
        isNotOnTeamError(*target, txt) || isDeadError(*target, txt)) return PA_ERROR;
    string name;
    str::concatArgs(txt._args, name, 2);
    const bool remove = name == "-1";
    int cls = 0;
    for (; !remove && cls < NUM_PLAYER_CLASSES; ++cls) {
        if (!Q_stricmp(name.c_str(), BG_ClassLetterForNumber(cls)) ||
            !Q_stricmp(name.c_str(), BG_ClassnameForNumber(cls)) || name == std::to_string(cls)) break;
    }
    if (cls == NUM_PLAYER_CLASSES) return PA_USAGE;
    gclient_t& cl = target->gclient;
    cl.ps.powerups[PW_OPS_DISGUISED] = !remove;
    cl.ps.powerups[PW_OPS_CLASS_1] = cls & 1;
    cl.ps.powerups[PW_OPS_CLASS_2] = cls & 2;
    cl.ps.powerups[PW_OPS_CLASS_3] = cls & 4;
    Q_strncpyz(cl.disguiseNetname, remove ? "" : cl.pers.netname, sizeof(cl.disguiseNetname));
    cl.disguiseRank = remove ? 0 : cl.sess.rank;
    ClientUserinfoChanged(target->slot);
    return PA_NONE;
}

Blind::Blind(bool enable) : AbstractBuiltin(enable ? "blind" : "unblind"), _enable(enable)
{
    __usage << xvalue("!" + _name + " PLAYER|-1");
    __descr << (_enable ? "Black out a player's view." : "Restore a player's view.");
}

AbstractCommand::PostAction Blind::doExecute(Context& txt)
{
    if (txt._args.size() != 2) return PA_USAGE;
    int changed = 0;
    if (txt._args[1] == "-1") {
        for (int i = 0; i < level.numConnectedClients; ++i) {
            Client& c = g_clientObjects[level.sortedClients[i]];
            if ((_enable && c.gclient.sess.sessionTeam == TEAM_SPECTATOR) ||
                isHigherLevel(c, txt._client) || c.gclient.pers.adminBlinded == _enable) continue;
            c.gclient.pers.adminBlinded = _enable;
            ++changed;
        }
    } else {
        Client* target;
        if (lookupPLAYER(txt._args[1], txt, target) || isHigherLevelError(*target, txt) ||
            (_enable && isNotOnTeamError(*target, txt))) return PA_ERROR;
        if (target->gclient.pers.adminBlinded == _enable) {
            txt._ebuf << (_enable ? "Player is already blind." : "Player is not blind.");
            return PA_ERROR;
        }
        target->gclient.pers.adminBlinded = _enable;
        ++changed;
    }
    Buffer msg;
    msg << _name << ": " << xvalue(changed) << " player(s) affected.";
    printCpm(txt._client, msg, true);
    return PA_NONE;
}

} // namespace cmd
