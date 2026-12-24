#include <game/xp_score.h>
#include <bgame/impl.h>
#include <bgame/numeric_text.h>
#include <game/g_lua.h>
#include <game/xmod_globals.h>
#include <map>
#include <cfloat>
#include <climits>

namespace {
std::map<int, xmod::PlayerTotals> pendingTotals;
}

void G_RecordProfileEvent(gentity_t *ent, ProfileEvent event) {
    if (!g_playerProfiles.integer || cvars::gameState.ivalue != GS_PLAYING) return;
    const int id = xmod::authenticatedAccountId(ent - g_entities);
    if (id < 0) return;
    auto &delta = pendingTotals[id];
    switch (event) {
    case ProfileEvent::Kill: ++delta.kills; break;
    case ProfileEvent::Death: ++delta.deaths; break;
    case ProfileEvent::HeadHit: ++delta.headHits; break;
    case ProfileEvent::OtherHit: ++delta.otherHits; break;
    case ProfileEvent::Spree:
        if (ent->client->pers.killspreekills > delta.bestSpree) delta.bestSpree = ent->client->pers.killspreekills;
        break;
    }
}

void G_FlushPlayerProfiles(bool force) {
    static int lastFlush = 0;
    if (pendingTotals.empty() || !xmod::g_database || !xmod::g_database->isOpened()) return;
    if (!force && level.time >= lastFlush && level.time - lastFlush < 10000) return;
    lastFlush = level.time;
    for (auto it = pendingTotals.begin(); it != pendingTotals.end();) {
        if (xmod::g_database->addPlayerTotals(it->first, it->second)) it = pendingTotals.erase(it);
        else { G_Printf("[Profile] Could not save totals for account %d\n", it->first); ++it; }
    }
}

void G_PrintPlayerProfile(gentity_t *ent) {
    const int slot = ent - g_entities, id = xmod::authenticatedAccountId(slot);
    const char *text;
    xmod::PlayerTotals total;
    if (!g_playerProfiles.integer) text = "Local lifetime profiles are disabled.";
    else if (id < 0) text = "A confirmed Xmod account is required.";
    else {
        G_FlushPlayerProfiles(true);
        if (!xmod::g_database || !xmod::g_database->readPlayerTotals(id, total) || pendingTotals.count(id))
            text = "Local lifetime profile unavailable.";
        else text = va("Local lifetime: kills %lld  deaths %lld  head hits %lld  other hits %lld  best spree %lld",
                       total.kills, total.deaths, total.headHits, total.otherHits, total.bestSpree);
    }
    trap_SendServerCommand(slot, va("print \"%s\n\"", text));
}

void G_LogDeath( gentity_t* ent, weapon_t weap ) {
	weap = BG_DuplicateWeapon(weap);

	if(!ent->client) {
		return;
	}

	ent->client->pers.playerStats.weaponStats[weap].killedby++;

	trap_PbStat ( ent - g_entities , "death" , 
		va ( "%d %d %d" , ent->client->sess.sessionTeam , ent->client->sess.playerType , weap ) ) ;
}

void G_LogKill( gentity_t* ent, weapon_t weap ) {
	weap = BG_DuplicateWeapon(weap);

	if(!ent->client) {
		return;
	}

	ent->client->pers.playerStats.weaponStats[weap].kills++;

	trap_PbStat ( ent - g_entities , "kill" , 
		va ( "%d %d %d" , ent->client->sess.sessionTeam , ent->client->sess.playerType , weap ) ) ;
}

void G_LogTeamKill( gentity_t* ent, weapon_t weap ) {
	weap = BG_DuplicateWeapon(weap);

	if(!ent->client) {
		return;
	}

	ent->client->pers.playerStats.weaponStats[weap].teamkills++;

	trap_PbStat ( ent - g_entities , "tk" , 
		va ( "%d %d %d" , ent->client->sess.sessionTeam , ent->client->sess.playerType , weap ) ) ;
}

void G_LogRegionHit( gentity_t* ent, hitRegion_t hr ) {
	if(!ent->client) {
		return;
	}
	ent->client->pers.playerStats.hitRegions[hr]++;

	trap_PbStat ( ent - g_entities , "hr" , 
		va ( "%d %d %d" , ent->client->sess.sessionTeam , ent->client->sess.playerType , hr ) ) ;
}

void G_PrintAccuracyLog( gentity_t *ent ) {
	int i;
	char buffer[2048];

	Q_strncpyz(buffer, "WeaponStats", 2048);

	for( i = 0; i < WP_NUM_WEAPONS; i++ ) {
		if(!BG_ValidStatWeapon( (weapon_t)i )) {
			continue;
		}

		Q_strcat(buffer, 2048, va(" %i %i %i", 
			ent->client->pers.playerStats.weaponStats[i].kills, 
			ent->client->pers.playerStats.weaponStats[i].killedby,
			ent->client->pers.playerStats.weaponStats[i].teamkills ));
	}

	Q_strcat( buffer, 2048, va(" %i", ent->client->pers.playerStats.suicides));

	for( i = 0; i < HR_NUM_HITREGIONS; i++ ) {
		Q_strcat( buffer, 2048, va(" %i", ent->client->pers.playerStats.hitRegions[i]));
	}

	Q_strcat( buffer, 2048, va(" %i", 6/*level.numOidTriggers*/ ));

	for( i = 0; i < 6/*level.numOidTriggers*/; i++ ) {
		Q_strcat( buffer, 2048, va(" %i", ent->client->pers.playerStats.objectiveStats[i]));
		Q_strcat( buffer, 2048, va(" %i", ent->client->sess.sessionTeam == TEAM_AXIS ? level.objectiveStatsAxis[i] : level.objectiveStatsAllies[i]));
	}

	trap_SendServerCommand( ent-g_entities, buffer );
}

int G_TotalSkillXP(const gclient_t *client) {
	return xpScore::total(client->sess.skillpoints);
}

void G_SetPlayerScore( gclient_t *client ) {
	client->ps.persistant[PERS_SCORE] = G_TotalSkillXP(client);
}

static const vmCvar_t *const skillLevelCaps[SK_NUM_SKILLS] = {
	&g_maxLevelBattleSense, &g_maxLevelEngineer, &g_maxLevelMedic, &g_maxLevelFieldOp,
	&g_maxLevelLightWeapons, &g_maxLevelSoldier, &g_maxLevelCovertOp
};

bool G_IsSkillPolicyCvar(const vmCvar_t *cv) {
	if (cv == &n_noSkillUpgrades) return true;
	for (const vmCvar_t *cap : skillLevelCaps) {
		if (cv == cap) return true;
	}
	return false;
}

void G_SetPlayerSkill( gclient_t *client, skillType_t skill ) {
	if (!client || static_cast<unsigned>(skill) >= SK_NUM_SKILLS) return;
	int nextLevel = 0;
	if (!n_noSkillUpgrades.integer) {
		// The cap counts levels including level zero (six permits level five).
		const int cap = skillLevelCaps[skill]->integer;
		const int count = cap < NUM_SKILL_LEVELS ? cap : NUM_SKILL_LEVELS;
		for (int i = count; i > 1; --i) {
			const int threshold = skillLevels[skill][i - 1];
			if (threshold >= 0 && client->sess.skillpoints[skill] >= threshold) {
				nextLevel = i - 1;
				break;
			}
		}
	}

	if (!level.clients || !G_LuaHook_SetPlayerSkill(static_cast<int>(client - level.clients), skill, nextLevel)) {
		client->sess.skill[skill] = nextLevel;
	}

	// LMS uses this field for kills rather than experience.
	if (g_gametype.integer != GT_WOLF_LMS)
		G_SetPlayerScore(client);
}

void G_RefreshSkillPolicy() {
	if (!level.clients) return;
	for (int slot = 0; slot < level.maxclients; ++slot) {
		gclient_t *client = &level.clients[slot];
		if (client->pers.connected != CON_CONNECTED) continue;
		int oldSkills[SK_NUM_SKILLS];
		memcpy(oldSkills, client->sess.skill, sizeof(oldSkills));
		const int oldRank = client->sess.rank;
		G_CalcRank(client);
		if (oldRank != client->sess.rank || memcmp(oldSkills, client->sess.skill, sizeof(oldSkills)))
			ClientUserinfoChanged(slot);
	}
}

extern qboolean AddWeaponToPlayer( gclient_t *client, weapon_t weapon, int ammo, int ammoclip, qboolean setcurrent );

// TAT 11/6/2002
//		Local func to actual do skill upgrade, used by both MP skill system, and SP scripted skill system
static void G_UpgradeSkill( gentity_t *ent, skillType_t skill ) {
	if (G_LuaHook_UpgradeSkill(static_cast<int>(ent - g_entities), skill)) return;
	G_DebugAddSkillLevel( ent, skill );
	// A single award can cross multiple thresholds. Use the same rank as a reconnect.
	G_CalcRank(ent->client);
	ClientUserinfoChanged( ent-g_entities );

    if (cvars::bg_rifleGrenadeWar.ivalue) return;

	// Give em rightaway
	// Jaybird - Upgrade some skills IMMEDIATELY
	// Added akimbo upgrades immediately, and level 4 soldier thompson
	if( skill == SK_BATTLE_SENSE && ent->client->sess.skill[skill] == 1 ) {
		if( AddWeaponToPlayer( ent->client, WP_BINOCULARS, 1, 0, qfalse ) ) {
			ent->client->ps.stats[STAT_KEYS] |= ( 1 << INV_BINOCS );
		}
	} else if( skill == SK_FIRST_AID && !(cvars::bg_weapons.ivalue & SBW_NOADRENALINE) && ent->client->sess.playerType == PC_MEDIC && ent->client->sess.skill[skill] == 4 ) {
		AddWeaponToPlayer( ent->client, WP_MEDIC_ADRENALINE, ent->client->ps.ammo[BG_FindAmmoForWeapon(WP_MEDIC_ADRENALINE)], ent->client->ps.ammoclip[BG_FindClipForWeapon(WP_MEDIC_ADRENALINE)], qfalse );
		if (g_medics.integer & MEDIC_SHAREADRENALINE) {
			AddWeaponToPlayer( ent->client, WP_ADRENALINE_SHARE, ent->client->ps.ammo[BG_FindAmmoForWeapon(WP_ADRENALINE_SHARE)], ent->client->ps.ammoclip[BG_FindClipForWeapon(WP_ADRENALINE_SHARE)], qfalse );
		}
	} else if( skill == SK_LIGHT_WEAPONS && ent->client->sess.skill[skill] == 4 && !cvars::bg_panzerWar.ivalue && !cvars::bg_sniperWar.ivalue) {
		if(ent->client->sess.playerType == PC_COVERTOPS) {
			if(ent->client->sess.sessionTeam == TEAM_AXIS) {
				COM_BitClear(ent->client->ps.weapons, WP_LUGER);
				AddWeaponToPlayer( ent->client, WP_AKIMBO_SILENCEDLUGER, GetAmmoTableData(WP_AKIMBO_SILENCEDLUGER)->defaultStartingAmmo, GetAmmoTableData(WP_AKIMBO_SILENCEDLUGER)->defaultStartingClip, qfalse );
				ent->client->sess.latchPlayerWeapon2 = WP_AKIMBO_SILENCEDLUGER;
			}
			if(ent->client->sess.sessionTeam == TEAM_ALLIES) {
				COM_BitClear(ent->client->ps.weapons, WP_COLT);
				AddWeaponToPlayer( ent->client, WP_AKIMBO_SILENCEDCOLT, GetAmmoTableData(WP_AKIMBO_SILENCEDCOLT)->defaultStartingAmmo, GetAmmoTableData(WP_AKIMBO_SILENCEDCOLT)->defaultStartingClip, qfalse );
				ent->client->sess.latchPlayerWeapon2 = WP_AKIMBO_SILENCEDCOLT;
			}
		}
		else {
			if(ent->client->sess.sessionTeam == TEAM_AXIS) {
				COM_BitClear(ent->client->ps.weapons, WP_LUGER);
				AddWeaponToPlayer( ent->client, WP_AKIMBO_LUGER, GetAmmoTableData(WP_AKIMBO_LUGER)->defaultStartingAmmo, GetAmmoTableData(WP_AKIMBO_LUGER)->defaultStartingClip, qfalse );
				ent->client->sess.latchPlayerWeapon2 = WP_AKIMBO_LUGER;
			}
			if(ent->client->sess.sessionTeam == TEAM_ALLIES) {
				COM_BitClear(ent->client->ps.weapons, WP_COLT);
				AddWeaponToPlayer( ent->client, WP_AKIMBO_COLT, GetAmmoTableData(WP_AKIMBO_COLT)->defaultStartingAmmo, GetAmmoTableData(WP_AKIMBO_COLT)->defaultStartingClip, qfalse );
				ent->client->sess.latchPlayerWeapon2 = WP_AKIMBO_COLT;
 			}
 		}
		ClientUserinfoChanged(ent-g_entities);
	} else if( skill == SK_HEAVY_WEAPONS && ent->client->sess.playerType == PC_SOLDIER && ent->client->sess.skill[skill] == 4 && !cvars::bg_panzerWar.ivalue && !cvars::bg_sniperWar.ivalue) {
		if (ent->client->sess.sessionTeam == TEAM_AXIS) {
			COM_BitClear(ent->client->ps.weapons, WP_LUGER);
			COM_BitClear(ent->client->ps.weapons, WP_AKIMBO_LUGER);
			AddWeaponToPlayer( ent->client, WP_MP40, GetAmmoTableData(WP_MP40)->defaultStartingAmmo, GetAmmoTableData(WP_MP40)->defaultStartingClip, qfalse );
			ent->client->sess.latchPlayerWeapon2 = WP_MP40;
		}
		if (ent->client->sess.sessionTeam == TEAM_ALLIES) {
			COM_BitClear(ent->client->ps.weapons, WP_COLT);
			COM_BitClear(ent->client->ps.weapons, WP_AKIMBO_COLT);
			AddWeaponToPlayer( ent->client, WP_THOMPSON, GetAmmoTableData(WP_THOMPSON)->defaultStartingAmmo, GetAmmoTableData(WP_THOMPSON)->defaultStartingClip, qfalse );
			ent->client->sess.latchPlayerWeapon2 = WP_THOMPSON;
		}
		ClientUserinfoChanged(ent-g_entities);
	}
}

static bool G_CalculateDecayedXP(const float *points, float *next, int options, int protectedSkill, double loss, float floor) {
    double total = 0.0;
    bool eligible = false;
    for (int i = 0; i < SK_NUM_SKILLS; ++i) {
        const float old = points[i];
        next[i] = old;
        if (old >= floor && i != protectedSkill && !(i == SK_BATTLE_SENSE && (options & 64)) &&
            !(i == SK_LIGHT_WEAPONS && (options & 128))) {
            const double value = static_cast<double>(old) - loss;
            // XP and its sum must fit in the integer score sent to ET clients.
            if (value > INT_MAX) return false;
            next[i] = static_cast<float>(value < floor ? floor : value);
            eligible = true;
        }
        if (static_cast<double>(next[i]) < INT_MIN || static_cast<double>(next[i]) > INT_MAX) return false;
        total += next[i];
    }
    if (!eligible || total < INT_MIN || total > INT_MAX) return false;

    return true;
}

static bool G_ReadXPDecay(double &rate, float &floor) {
    double parsedRate, parsedFloor;
    if (!XmodParseFiniteDecimal(g_XPDecayRate.string, parsedRate) || parsedRate < -FLT_MAX || parsedRate > FLT_MAX ||
        !XmodParseFiniteDecimal(g_XPDecayFloor.string, parsedFloor) || parsedFloor < 0.0 || parsedFloor > FLT_MAX) return false;
    rate = static_cast<float>(parsedRate);
    floor = static_cast<float>(parsedFloor);
    return rate != 0.0;
}

bool G_DecayOfflineXP(float *points, double seconds) {
    double rate;
    float floor, next[SK_NUM_SKILLS];
    if ((g_XPDecay.integer & 3) != 1 || g_gametype.integer == GT_WOLF_LMS || seconds <= 0 ||
        !G_ReadXPDecay(rate, floor) || !G_CalculateDecayedXP(points, next, 0, -1, seconds * rate, floor) ||
        !memcmp(next, points, sizeof(next))) return false;
    memcpy(points, next, sizeof(next));
    return true;
}

static void G_DecayClientXP(gentity_t *ent, int options, double loss, float floor) {
    gclient_t *client = ent->client;
    const team_t team = client->sess.sessionTeam;
    const bool playingTeam = team == TEAM_AXIS || team == TEAM_ALLIES;
    if (((options & 8) && team == TEAM_SPECTATOR) ||
        ((options & 32) && playingTeam && cvars::gameState.ivalue == GS_PLAYING)) return;

    const int playerClass = client->sess.playerType;
    const int protectedSkill = (options & 4) && playerClass >= 0 && playerClass < NUM_PLAYER_CLASSES
        ? BG_ClassSkillForClass(playerClass) : -1;
    float next[SK_NUM_SKILLS];
    if (!G_CalculateDecayedXP(client->sess.skillpoints, next, options, protectedSkill, loss, floor)) return;
    int oldLevels[SK_NUM_SKILLS];
    memcpy(oldLevels, client->sess.skill, sizeof(oldLevels));
    for (int i = 0; i < SK_NUM_SKILLS; ++i) {
        const double delta = static_cast<double>(next[i]) - client->sess.skillpoints[i];
        client->sess.skillpoints[i] = next[i];
        if (!playingTeam || delta == 0.0) continue;
        float &teamXP = level.teamXP[i][team - TEAM_AXIS];
        teamXP = static_cast<float>(teamXP + delta);
        if (g_gametype.integer == GT_WOLF_TDM) {
            if (!(g_TDMOptions.integer & 1)) G_AddTDMScore(team, delta);
        } else {
            const double score = level.teamScores[team] + delta;
            level.teamScores[team] = score >= INT_MAX ? INT_MAX : score <= INT_MIN ? INT_MIN : static_cast<int>(score);
        }
    }

    // Unlike the penalty for a teamkill, passive decay can cross a skill threshold.
    const int oldRank = client->sess.rank;
    G_CalcRank(client);
    if (oldRank != client->sess.rank || memcmp(oldLevels, client->sess.skill, sizeof(oldLevels))) {
        // A negative decay rate can also unlock equipment during an active life.
        bool notified = false;
        if (loss < 0 && playingTeam && ent->health > 0) {
            for (int i = 0; i < SK_NUM_SKILLS; ++i) {
                if (client->sess.skill[i] > oldLevels[i]) {
                    G_UpgradeSkill(ent, static_cast<skillType_t>(i));
                    notified = true;
                }
            }
        }
        if (!notified) ClientUserinfoChanged(ent - g_entities);
    }
}

void G_RunXPDecay() {
    const int options = g_XPDecay.integer;
    if (!(options & 1) || g_gametype.integer == GT_WOLF_LMS ||
        ((options & 16) && cvars::gameState.ivalue != GS_PLAYING)) return;

    // Frame times need not be multiples of 60000 (e.g. sv_fps 30).
    const long long now = static_cast<long long>(level.time) - level.startTime;
    const long long before = static_cast<long long>(level.previousTime) - level.startTime;
    const long long minutes = now / 60000 - before / 60000;
    if (minutes <= 0 || before < 0) return;

    double rate;
    float floor;
    if (!G_ReadXPDecay(rate, floor)) return;
    const double loss = rate * (60.0 * minutes);
    for (int i = 0; i < level.maxclients; ++i) {
        if (level.clients[i].pers.connected == CON_CONNECTED)
            G_DecayClientXP(&g_entities[i], options, loss, floor);
    }
}

void G_LoseSkillPoints( gentity_t *ent, skillType_t skill, float points ) {
	int oldskill;
	float oldskillpoints;
	
	if (!ent || !ent->client || static_cast<unsigned>(skill) >= SK_NUM_SKILLS || !xpScore::finite(points)) {
		return;
	}

	// no skill loss during warmup
	if( cvars::gameState.ivalue != GS_PLAYING ) {
		return;
	}

	if( ent->client->sess.sessionTeam != TEAM_AXIS && ent->client->sess.sessionTeam != TEAM_ALLIES ) {
		return;
	}

	if( g_gametype.integer == GT_WOLF_LMS ) {
		return; // Gordon: no xp in LMS
	}

	oldskillpoints = ent->client->sess.skillpoints[skill];
	if (!xpScore::finite(oldskillpoints)) oldskillpoints = 0;
	ent->client->sess.skillpoints[skill] = xpScore::add(oldskillpoints, -static_cast<double>(points));

	// see if player increased in skill
	oldskill = ent->client->sess.skill[skill];
	G_SetPlayerSkill( ent->client, skill );
	// Jaybird - Custom levels
	if( skillLevels[skill][oldskill] != -1 && oldskill != ent->client->sess.skill[skill] ) {
		ent->client->sess.skill[skill] = oldskill;
		ent->client->sess.skillpoints[skill] = skillLevels[skill][oldskill];
		G_SetPlayerScore(ent->client);
	}

	// CHRUKER: b013 - Was printing this with many many decimals
	G_Printf( "%s just lost %.0f skill points for skill %s\n", ent->client->pers.netname, oldskillpoints - ent->client->sess.skillpoints[skill], skillNames[skill] );

	trap_PbStat ( ent - g_entities , "loseskill" , 
		va ( "%d %d %d %f" , ent->client->sess.sessionTeam , ent->client->sess.playerType , 
			skill , oldskillpoints - ent->client->sess.skillpoints[skill] ) ) ;

	const double delta = static_cast<double>(ent->client->sess.skillpoints[skill]) - oldskillpoints;
	if (g_gametype.integer == GT_WOLF_TDM) {
		if (!(g_TDMOptions.integer & 1))
			G_AddTDMScore(ent->client->sess.sessionTeam, delta);
	} else {
		int &score = level.teamScores[ent->client->ps.persistant[PERS_TEAM]];
		score = xpScore::bounded(score + std::trunc(delta));
	}
	float &teamXP = level.teamXP[skill][ent->client->sess.sessionTeam - TEAM_AXIS];
	teamXP = xpScore::add(teamXP, delta);
}

// Only personal progression is reset. The caller has already credited the
// per-skill team XP; medals, round statistics and authentication are independent.
static bool G_ResetAtMaxXP(gentity_t *ent, float award) {
	if (g_maxXP.integer < 0) return false;

	gclient_t *client = ent->client;
	// Use the scoreboard total plus the unrounded award. Scripts can also
	// assign skill points directly, so the cached score can be out of date.
	G_SetPlayerScore(client);
	if (static_cast<double>(client->ps.persistant[PERS_SCORE]) + award < g_maxXP.integer)
		return false;

	// At a limit of zero, avoid database writes and userinfo updates on every award.
	bool hadXP = client->sess.rank != 0 || client->sess.startxptotal != 0;
	for (int i = 0; i < SK_NUM_SKILLS; ++i) {
		if (client->sess.skillpoints[i] != 0 || client->sess.skill[i] != 0)
			hadXP = true;
	}
	if (hadXP) {
		memset(client->sess.skillpoints, 0, sizeof(client->sess.skillpoints));
		memset(client->sess.skill, 0, sizeof(client->sess.skill));
		memset(client->sess.startskillpoints, 0, sizeof(client->sess.startskillpoints));
		client->sess.startxptotal = 0;
		client->sess.rank = 0;
		client->ps.persistant[PERS_SCORE] = 0;
		BG_SetSnapshotXP(&client->ps, 0);
		const int slot = ent - g_entities;
		ClientUserinfoChanged(slot);
		if (G_XpSaveEnabled() && connectedUsers[slot])
			g_clientObjects[slot].xpBackup();
	}
	if (g_maxXP.integer > 0) {
		trap_SendServerCommand(ent - g_entities, "cp \"Maximum XP reached. Your XP has been reset.\"");
	}
	return true;
}

float G_AddSkillPoints( gentity_t *ent, skillType_t skill, float points ) {
	int oldskill;
	float totalXP = 0;
	int i;

	if (!ent || !ent->client || static_cast<unsigned>(skill) >= SK_NUM_SKILLS || !xpScore::finite(points)) {
		return 0;
	}

    // no skill gaining during warmup
	if( cvars::gameState.ivalue != GS_PLAYING ) {
		return 0;
	}

	if( ent->client->sess.sessionTeam != TEAM_AXIS && ent->client->sess.sessionTeam != TEAM_ALLIES ) {
		return 0;
	}

	if( g_gametype.integer == GT_WOLF_LMS ) {
		return 0; // Gordon: no xp in LMS
	}

	// Jaybird - capped XP
	if( g_xpMax.integer > 0 ) {
		for( i = 0; i < SK_NUM_SKILLS; i++ ) {
			totalXP += ent->client->sess.skillpoints[i];
		}

		if( totalXP > g_xpMax.integer ) {
			if( g_xpCap.integer == XPCAP_ALLOWGAIN ) {
				if( ent->client->sess.skill[skill] >= NUM_SKILL_LEVELS - 1 ) {
					return 0;
				}
			}
			else if( g_xpCap.integer == XPCAP_STOPGAIN ) {
				return 0;
			}
			else if( g_xpCap.integer == XPCAP_RESETXP ) {
                g_clientObjects[ ent->s.number ].xpReset();
			}
		}
	}

	float &teamXP = level.teamXP[skill][ent->client->sess.sessionTeam - TEAM_AXIS];
	teamXP = xpScore::add(teamXP, points);

	if (G_ResetAtMaxXP(ent, points)) return 0;

	const int beforeAward = G_TotalSkillXP(ent->client);
    const float previous = ent->client->sess.skillpoints[skill];
	ent->client->sess.skillpoints[skill] = xpScore::add(previous, points);
	const float awarded = ent->client->sess.skillpoints[skill] - previous;
    const long long gain = static_cast<long long>(G_TotalSkillXP(ent->client)) - beforeAward;
    if (gain > 0) {
        auto &stats = ent->client->ps.stats;
        int &seq = stats[STAT_HUD_XP_SEQUENCE];
        seq = (seq + 1) & 32767;
        stats[STAT_HUD_XP_FIRST + (seq & 3)] = gain <= 4095 ? (int(gain) << 3) | int(skill) : 0;
    }

	if (g_gametype.integer == GT_WOLF_TDM) {
		if (!(g_TDMOptions.integer & 1))
			G_AddTDMScore(ent->client->sess.sessionTeam, points);
	} else {
		int &score = level.teamScores[ent->client->ps.persistant[PERS_TEAM]];
		score = xpScore::bounded(score + std::trunc(static_cast<double>(points)));
	}

	// CHRUKER: b013 - Was printing this with many many decimals
//	G_Printf( "%s just got %.0f skill points for skill %s\n", ent->client->pers.netname, points, skillNames[skill] );

	trap_PbStat ( ent - g_entities , "addskill" , 
		va ( "%d %d %d %f" , ent->client->sess.sessionTeam , ent->client->sess.playerType , 
			skill , points ) ) ;

	// see if player increased in skill
	oldskill = ent->client->sess.skill[skill];
	G_SetPlayerSkill( ent->client, skill );
	if( oldskill != ent->client->sess.skill[skill] ) {
		// TAT - call the new func that encapsulates the skill giving behavior
		G_UpgradeSkill( ent, skill );
	}
	return awarded;
}

void G_LoseKillSkillPoints( gentity_t *tker, meansOfDeath_t mod, hitRegion_t hr, qboolean splash ) {
	// for evil tkers :E

	if( !tker->client ) {
		return;
	}

	switch( mod ) {
		// light weapons
		case MOD_KNIFE:
		case MOD_THROWING_KNIFE:
		case MOD_LUGER:
		case MOD_COLT:
		case MOD_MP40:
		case MOD_THOMPSON:
		case MOD_STEN:
		case MOD_GARAND:
		case MOD_SILENCER:
		case MOD_FG42:
//		case MOD_FG42SCOPE:
		case MOD_CARBINE:
		case MOD_KAR98:
		case MOD_SILENCED_COLT:
		case MOD_K43:
//bani - akimbo weapons lose score now as well
		case MOD_AKIMBO_COLT:
		case MOD_AKIMBO_LUGER:
		case MOD_AKIMBO_SILENCEDCOLT:
		case MOD_AKIMBO_SILENCEDLUGER:
		case MOD_GRENADE_LAUNCHER:
		case MOD_GRENADE_PINEAPPLE:
//bani - airstrike marker kills
		case MOD_SMOKEGRENADE:
			G_LoseSkillPoints( tker, SK_LIGHT_WEAPONS, 3.f ); 
//			G_DebugAddSkillPoints( attacker, SK_LIGHT_WEAPONS, 2.f, "kill" );
			break;

		// scoped weapons
		case MOD_GARAND_SCOPE:
		case MOD_K43_SCOPE:
		case MOD_FG42SCOPE:
		case MOD_SATCHEL:
			G_LoseSkillPoints( tker, SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS, 3.f );
//			G_DebugAddSkillPoints( attacker, SK_LIGHT_WEAPONS, 2.f, "legshot kill" );
			break;

		case MOD_MOBILE_MG42:
		case MOD_MACHINEGUN:
		case MOD_BROWNING:
		case MOD_MG42:
		case MOD_PANZERFAUST:
		case MOD_FLAMETHROWER:
		case MOD_MORTAR:
			G_LoseSkillPoints( tker, SK_HEAVY_WEAPONS, 3.f );
//			G_DebugAddSkillPoints( attacker, SK_HEAVY_WEAPONS, 3.f, "emplaced mg42 kill" );
			break;

		case MOD_DYNAMITE:
		case MOD_LANDMINE:
		case MOD_GPG40:
		case MOD_M7:
			G_LoseSkillPoints( tker, SK_EXPLOSIVES_AND_CONSTRUCTION, 3.f );
//			G_DebugAddSkillPoints( attacker, SK_EXPLOSIVES_AND_CONSTRUCTION, 4.f, "dynamite or landmine kill" );
			break;

		case MOD_ARTY:
		case MOD_AIRSTRIKE:
			G_LoseSkillPoints( tker, SK_SIGNALS, 3.f );
//			G_DebugAddSkillPoints( attacker, SK_SIGNALS, 4.f, "artillery kill" );
			break;

		case MOD_POISON_SYRINGE:
			G_LoseSkillPoints( tker, SK_FIRST_AID, 3.f);
			break;

		case MOD_POISON_GAS:
			G_LoseSkillPoints( tker, SK_FIRST_AID, 3.f);
			break;

		// no skills for anything else
		default:
			break;
	}
}

void G_AddKillSkillPoints( gentity_t *attacker, meansOfDeath_t mod, hitRegion_t hr, qboolean splash ) {
	qboolean damagexp = (qboolean)g_damagexp.integer;

	if( !attacker->client )
		return;

	switch( mod ) {
		// light weapons
		case MOD_KNIFE:
		case MOD_THROWING_KNIFE:
			G_AddSkillPoints( attacker, SK_LIGHT_WEAPONS, damagexp ? 1.f : 3.f ); G_DebugAddSkillPoints( attacker, SK_LIGHT_WEAPONS, 3.f, "knife kill" ); 
			break;

		case MOD_LUGER:
		case MOD_COLT:
		case MOD_MP40:
		case MOD_THOMPSON:
		case MOD_STEN:
		case MOD_GARAND:
		case MOD_SILENCER:
		case MOD_FG42:
//		case MOD_FG42SCOPE:
		case MOD_CARBINE:
		case MOD_KAR98:
		case MOD_SILENCED_COLT:
		case MOD_K43:
		case MOD_AKIMBO_COLT:
		case MOD_AKIMBO_LUGER:
		case MOD_AKIMBO_SILENCEDCOLT:
		case MOD_AKIMBO_SILENCEDLUGER:
		case MOD_PPSH:
		case MOD_M97:
			switch( hr ) {
				case HR_HEAD:	G_AddSkillPoints( attacker, SK_LIGHT_WEAPONS, damagexp ? 1.f : 5.f ); G_DebugAddSkillPoints( attacker, SK_LIGHT_WEAPONS, damagexp ? 1.f : 5.f, "headshot kill" ); break;
				case HR_ARMS:	G_AddSkillPoints( attacker, SK_LIGHT_WEAPONS, damagexp ? 1.f : 3.f ); G_DebugAddSkillPoints( attacker, SK_LIGHT_WEAPONS, damagexp ? 1.f : 3.f, "armshot kill" ); break;
				case HR_BODY:	G_AddSkillPoints( attacker, SK_LIGHT_WEAPONS, damagexp ? 1.f : 3.f ); G_DebugAddSkillPoints( attacker, SK_LIGHT_WEAPONS, damagexp ? 1.f : 3.f, "bodyshot kill" ); break;
				case HR_LEGS:	G_AddSkillPoints( attacker, SK_LIGHT_WEAPONS, damagexp ? 1.f : 3.f ); G_DebugAddSkillPoints( attacker, SK_LIGHT_WEAPONS, damagexp ? 1.f : 3.f, "legshot kill" );  break;
				default:		G_AddSkillPoints( attacker, SK_LIGHT_WEAPONS, damagexp ? 1.f : 3.f ); G_DebugAddSkillPoints( attacker, SK_LIGHT_WEAPONS, damagexp ? 1.f : 3.f, "kill" ); break;	// for weapons that don't have localized damage
			}
			break;

		// heavy weapons
		case MOD_MOBILE_MG42:
			G_AddSkillPoints( attacker, SK_HEAVY_WEAPONS, damagexp ? 1.f : 3.f );
			G_DebugAddSkillPoints( attacker, SK_HEAVY_WEAPONS, damagexp ? 1.f : 3.f, "mobile mg42 kill" ); 
			break;

		// scoped weapons
		case MOD_GARAND_SCOPE:
		case MOD_K43_SCOPE:
		case MOD_FG42SCOPE:
			switch( hr ) {
				case HR_HEAD:	G_AddSkillPoints( attacker, SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS, damagexp ? 1.f : 5.f ); G_DebugAddSkillPoints( attacker, SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS, damagexp ? 1.f : 5.f, "headshot kill" ); break;
				case HR_ARMS:	G_AddSkillPoints( attacker, SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS, damagexp ? 1.f : 3.f ); G_DebugAddSkillPoints( attacker, SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS, damagexp ? 1.f : 2.f, "armshot kill" ); break;
				case HR_BODY:	G_AddSkillPoints( attacker, SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS, damagexp ? 1.f : 3.f ); G_DebugAddSkillPoints( attacker, SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS, damagexp ? 1.f : 3.f, "bodyshot kill" ); break;
				case HR_LEGS:	G_AddSkillPoints( attacker, SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS, damagexp ? 1.f : 3.f ); G_DebugAddSkillPoints( attacker, SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS, damagexp ? 1.f : 2.f, "legshot kill" ); break;
				default:		G_AddSkillPoints( attacker, SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS, damagexp ? 1.f : 3.f ); G_DebugAddSkillPoints( attacker, SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS, damagexp ? 1.f : 3.f, "kill" ); break;	// for weapons that don't have localized damage
			}
			break;

		// misc weapons (individual handling)
		case MOD_SATCHEL:
			G_AddSkillPoints( attacker, SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS, damagexp ? 1.f : 5.f );
			G_DebugAddSkillPoints( attacker, SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS, damagexp ? 1.f : 5.f, "satchel charge kill" );
			break;

		case MOD_MACHINEGUN:
		case MOD_BROWNING:
		case MOD_MG42:
			G_AddSkillPoints( attacker, SK_HEAVY_WEAPONS, damagexp ? 1.f : 3.f );
			G_DebugAddSkillPoints( attacker, SK_HEAVY_WEAPONS, damagexp ? 1.f : 3.f, "emplaced machinegun kill" );
			break;

		case MOD_PANZERFAUST:
			if( splash ) {
				G_AddSkillPoints( attacker, SK_HEAVY_WEAPONS, damagexp ? 1.f : 3.f );
				G_DebugAddSkillPoints( attacker, SK_HEAVY_WEAPONS, damagexp ? 1.f : 3.f, "panzerfaust splash damage kill" );
			} else {
				G_AddSkillPoints( attacker, SK_HEAVY_WEAPONS, damagexp ? 1.f : 3.f );
				G_DebugAddSkillPoints( attacker, SK_HEAVY_WEAPONS, damagexp ? 1.f : 3.f, "panzerfaust direct hit kill" );
			}
			break;
		case MOD_FLAMETHROWER:
			G_AddSkillPoints( attacker, SK_HEAVY_WEAPONS, damagexp ? 1.f : 3.f );
			G_DebugAddSkillPoints( attacker, SK_HEAVY_WEAPONS, damagexp ? 1.f : 3.f, "flamethrower kill" );
			break;
		case MOD_MORTAR:
			if( splash ) {
				G_AddSkillPoints( attacker, SK_HEAVY_WEAPONS, damagexp ? 1.f : 3.f );
				G_DebugAddSkillPoints( attacker, SK_HEAVY_WEAPONS, damagexp ? 1.f : 3.f, "mortar splash damage kill" );
			} else {
				G_AddSkillPoints( attacker, SK_HEAVY_WEAPONS, damagexp ? 1.f : 3.f );
				G_DebugAddSkillPoints( attacker, SK_HEAVY_WEAPONS, damagexp ? 1.f : 3.f, "mortar direct hit kill" );
			}
			break;
		case MOD_GRENADE_LAUNCHER:
		case MOD_GRENADE_PINEAPPLE:
//bani - airstrike marker kills
		case MOD_SMOKEGRENADE:
			G_AddSkillPoints( attacker, SK_LIGHT_WEAPONS, damagexp ? 1.f : 3.f );
			G_DebugAddSkillPoints( attacker, SK_LIGHT_WEAPONS, damagexp ? 1.f : 3.f, "hand grenade kill" );
			break;
		case MOD_DYNAMITE:
		case MOD_LANDMINE:
			G_AddSkillPoints( attacker, SK_EXPLOSIVES_AND_CONSTRUCTION, damagexp ? 1.f : 4.f );
			G_DebugAddSkillPoints( attacker, SK_EXPLOSIVES_AND_CONSTRUCTION, damagexp ? 1.f : 4.f, "dynamite or landmine kill" );
			break;
		case MOD_ARTY:
			G_AddSkillPoints( attacker, SK_SIGNALS, damagexp ? 1.f : 4.f );
			G_DebugAddSkillPoints( attacker, SK_SIGNALS, damagexp ? 1.f : 4.f, "artillery kill" );
			break;
		case MOD_AIRSTRIKE:
			G_AddSkillPoints( attacker, SK_SIGNALS, damagexp ? 1.f : 3.f );
			G_DebugAddSkillPoints( attacker, SK_SIGNALS, damagexp ? 1.f : 3.f, "airstrike kill" );
			break;
		case MOD_GPG40:
		case MOD_M7:
			G_AddSkillPoints( attacker, SK_EXPLOSIVES_AND_CONSTRUCTION, damagexp ? 1.f : 3.f );
			G_DebugAddSkillPoints( attacker, SK_EXPLOSIVES_AND_CONSTRUCTION, damagexp ? 1.f : 3.f, "rifle grenade kill" );
			break;

		case MOD_POISON_SYRINGE:
			G_AddSkillPoints( attacker, SK_BATTLE_SENSE, damagexp ? 1.f : 3.f );
			G_DebugAddSkillPoints( attacker, SK_BATTLE_SENSE, damagexp ? 1.f : 3.f, "poison syringe kill" );
			break;

		case MOD_POISON_GAS:
			G_AddSkillPoints( attacker, SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS, damagexp ? 1.f : 3.f );
			G_DebugAddSkillPoints( attacker, SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS, damagexp ? 1.f : 3.f, "poison gas kill" );
			break;

		// no skills for anything else
		default:
			break;
	}
}

void G_AddKillSkillPointsForDestruction( gentity_t *attacker, meansOfDeath_t mod, g_constructible_stats_t *constructibleStats )
{
	if (attacker && attacker->client && cvars::gameState.ivalue == GS_PLAYING) {
        if (mod == MOD_DYNAMITE) attacker->client->pers.roundAwards.engineerObjectives++;
        else if (mod == MOD_AIRSTRIKE || mod == MOD_ARTY) attacker->client->pers.roundAwards.ammo++;
    }
    switch( mod ) {
		case MOD_GRENADE_LAUNCHER:
		case MOD_GRENADE_PINEAPPLE:
			G_AddSkillPoints( attacker, SK_LIGHT_WEAPONS, constructibleStats->destructxpbonus );
			G_DebugAddSkillPoints( attacker, SK_LIGHT_WEAPONS, constructibleStats->destructxpbonus, "destroying a constructible/explosive" ); 
			break;
		case MOD_GPG40:
		case MOD_M7:
		case MOD_DYNAMITE:
		case MOD_LANDMINE:
			G_AddSkillPoints( attacker, SK_EXPLOSIVES_AND_CONSTRUCTION, constructibleStats->destructxpbonus );
			G_DebugAddSkillPoints( attacker, SK_EXPLOSIVES_AND_CONSTRUCTION, constructibleStats->destructxpbonus, "destroying a constructible/explosive" ); 
			break;
		case MOD_PANZERFAUST:
		case MOD_MORTAR:
			G_AddSkillPoints( attacker, SK_HEAVY_WEAPONS, constructibleStats->destructxpbonus );
			G_DebugAddSkillPoints( attacker, SK_HEAVY_WEAPONS, constructibleStats->destructxpbonus, "destroying a constructible/explosive" ); 
			break;
		case MOD_ARTY:
		case MOD_AIRSTRIKE:
			G_AddSkillPoints( attacker, SK_SIGNALS, constructibleStats->destructxpbonus );
			G_DebugAddSkillPoints( attacker, SK_SIGNALS, constructibleStats->destructxpbonus, "destroying a constructible/explosive" ); 
			break;
		case MOD_SATCHEL:
			G_AddSkillPoints( attacker, SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS, constructibleStats->destructxpbonus );
			G_DebugAddSkillPoints( attacker, SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS, constructibleStats->destructxpbonus, "destroying a constructible/explosive" ); 
			break;
		default:
			break;
	}
}

/////// SKILL DEBUGGING ///////
static fileHandle_t skillDebugLog = -1;

void G_DebugOpenSkillLog( void )
{
	vmCvar_t	mapname;
	qtime_t		ct;
	char		*s;

	if( g_debugSkills.integer < 2 || skillDebugLog != -1 )
		return;

	trap_Cvar_Register( &mapname, "mapname", "", CVAR_SERVERINFO | CVAR_ROM );

	trap_RealTime( &ct );

	if( trap_FS_FOpenFile( va( "skills-%d-%02d-%02d-%02d%02d%02d-%s.log",
								1900+ct.tm_year, ct.tm_mon+1,ct.tm_mday,
								ct.tm_hour, ct.tm_min, ct.tm_sec,
								mapname.string ), &skillDebugLog, FS_APPEND_SYNC ) < 0 ) {
		skillDebugLog = -1;
		return;
	}

	s = va( "%02d:%02d:%02d : Logfile opened.\n", ct.tm_hour, ct.tm_min, ct.tm_sec );

	trap_FS_Write( s, strlen( s ), skillDebugLog );
}

void G_DebugCloseSkillLog( void )
{
	qtime_t		ct;
	char		*s;

	if( skillDebugLog == -1 )
		return;

	trap_RealTime( &ct );

	s = va( "%02d:%02d:%02d : Logfile closed.\n", ct.tm_hour, ct.tm_min, ct.tm_sec );

	trap_FS_Write( s, strlen( s ), skillDebugLog );

	trap_FS_FCloseFile( skillDebugLog );
	skillDebugLog = -1;
}

void G_DebugAddSkillLevel( gentity_t *ent, skillType_t skill )
{
	qtime_t		ct;

	if( !g_debugSkills.integer )
		return;
	// CHRUKER: b013 - Was printing the float with 6.2 as max. numbers
	trap_SendServerCommand( ent-g_entities, va( "sdbg \"^%c(SK: %2i XP: %.0f) %s: You raised your skill level to %i.\"\n",
								COLOR_RED + skill, ent->client->sess.skill[skill], ent->client->sess.skillpoints[skill], skillNames[skill], ent->client->sess.skill[skill] ) );

	trap_RealTime( &ct );

	if( g_debugSkills.integer >= 2 && skillDebugLog != -1 ) {
		// CHRUKER: b013 - Was printing the float with 6.2 as max. numbers
		char *s = va( "%02d:%02d:%02d : ^%c(SK: %2i XP: %.0f) %s: %s raised in skill level to %i.\n",
			ct.tm_hour, ct.tm_min, ct.tm_sec,
			COLOR_RED + skill, ent->client->sess.skill[skill], ent->client->sess.skillpoints[skill], skillNames[skill], ent->client->pers.netname, ent->client->sess.skill[skill] );
		trap_FS_Write( s, strlen( s ), skillDebugLog );
	}
}

void G_DebugAddSkillPoints( gentity_t *ent, skillType_t skill, float points, const char *reason )
{
	qtime_t		ct;

	if( !g_debugSkills.integer )
		return;

	// CHRUKER: b013 - Was printing the float with 6.2 as max. numbers
	trap_SendServerCommand( ent-g_entities, va( "sdbg \"^%c(SK: %2i XP: %.0f) %s: You gained %.0fXP, reason: %s.\"\n",
								COLOR_RED + skill, ent->client->sess.skill[skill], ent->client->sess.skillpoints[skill], skillNames[skill], points, reason ) );

	trap_RealTime( &ct );

	if( g_debugSkills.integer >= 2 && skillDebugLog != -1 ) {
		// CHRUKER: b013 - Was printing the float with 6.2 as max. numbers
		char *s = va( "%02d:%02d:%02d : ^%c(SK: %2i XP: %.0f) %s: %s gained %.0fXP, reason: %s.\n",
			ct.tm_hour, ct.tm_min, ct.tm_sec,
			COLOR_RED + skill, ent->client->sess.skill[skill], ent->client->sess.skillpoints[skill], skillNames[skill], ent->client->pers.netname, points, reason );
		trap_FS_Write( s, strlen( s ), skillDebugLog );
	}
}

// CHRUKER: b017 - Added a check to make sure that the best result is larger than 0
#define CHECKSTAT1( XX )														\
	best = NULL;																\
	for( i = 0; i < level.numConnectedClients; i++ ) {							\
		gclient_t* cl = &level.clients[ level.sortedClients[ i ] ];				\
		if( cl->sess.sessionTeam == TEAM_SPECTATOR ) {							\
			continue;															\
		}																		\
		if( cl->XX <= 0 ) {														\
			continue;															\
		}																		\
		if( !best || cl->XX > best->XX ) {										\
			best = cl;															\
		}																		\
	}																			\
	if( best ) { best->hasaward = qtrue; }										\
	Q_strcat( buffer, 1024, va( ";%s; %i ", best ? best->pers.netname : "", best ? best->sess.sessionTeam : -1 ) )

#define CHECKSTATMIN( XX, YY )													\
	best = NULL;																\
	for( i = 0; i < level.numConnectedClients; i++ ) {							\
		gclient_t* cl = &level.clients[ level.sortedClients[ i ] ];				\
		if( cl->sess.sessionTeam == TEAM_SPECTATOR ) {							\
			continue;															\
		}																		\
		if( !best || cl->XX > best->XX ) {										\
			best = cl;															\
		}																		\
	}																			\
	if( best ) { best->hasaward = qtrue; }										\
	Q_strcat( buffer, 1024, va( ";%s; %i ", best && best->XX >= YY ? best->pers.netname : "", best && best->XX >= YY ? best->sess.sessionTeam : -1 ) )

// CHRUKER: b017 - Moved the minimum skill requirement into a seperate if sentence
// Added a check to make sure only people who have increased their skills are considered
#define CHECKSTATSKILL( XX )															\
	best = NULL;																\
	for( i = 0; i < level.numConnectedClients; i++ ) {							\
		gclient_t* cl = &level.clients[ level.sortedClients[ i ] ];				\
		if( cl->sess.sessionTeam == TEAM_SPECTATOR ) {							\
			continue;															\
		}																		\
		if ((cl->sess.skillpoints[XX] - cl->sess.startskillpoints[XX]) <= 0) {	\
			continue;															\
		}																		\
		if( cl->sess.skill[XX] < 1 ) {											\
			continue;															\
		}																		\
		if( !best || (cl->sess.skillpoints[XX] - cl->sess.startskillpoints[XX]) > (best->sess.skillpoints[XX] - best->sess.startskillpoints[XX]) ) { \
			best = cl;															\
		}																		\
	}																			\
	if( best ) { best->hasaward = qtrue; }										\
	Q_strcat( buffer, 1024, va( ";%s; %i ", best ? best->pers.netname : "", best ? best->sess.sessionTeam : -1 ) )

#define CHECKSTAT3( XX, YY, ZZ )												\
	best = NULL;																\
	for( i = 0; i < level.numConnectedClients; i++ ) {							\
		gclient_t* cl = &level.clients[ level.sortedClients[ i ] ];				\
		if( cl->sess.sessionTeam == TEAM_SPECTATOR ) {							\
			continue;															\
		}																		\
		if( !best || cl->XX > best->XX ) {										\
			best = cl;															\
		} else if( cl->XX == best->XX && cl->YY > best->YY) {					\
			best = cl;															\
		} else if( cl->XX == best->XX && cl->YY == best->YY && cl->ZZ > best->ZZ) { \
			best = cl;															\
		}																		\
	}																			\
	if( best ) { best->hasaward = qtrue; }										\
	Q_strcat( buffer, 1024, va( ";%s; %i ", best ? best->pers.netname : "", best ? best->sess.sessionTeam : -1 ) )

#define CHECKSTATTIME( XX, YY )													\
	best = NULL;																\
	for( i = 0; i < level.numConnectedClients; i++ ) {							\
		gclient_t* cl = &level.clients[ level.sortedClients[ i ] ];				\
		if( cl->sess.sessionTeam == TEAM_SPECTATOR ) {							\
			continue;															\
		}																		\
		if( !best || (cl->XX/(float)(level.time - cl->YY)) > (best->XX/(float)(level.time - best->YY)) ) { \
			best = cl;															\
		}																		\
	}																			\
	if( best ) {																\
		if( (best->sess.startxptotal - best->ps.persistant[PERS_SCORE]) >= 100 || best->medals || best->hasaward) {	\
			best = NULL;														\
		}																		\
	}																			\
	Q_strcat( buffer, 1024, va( ";%s; %i ", best ? best->pers.netname : "", best ? best->sess.sessionTeam : -1 ) )

// Jaybird - save as above w/o restrictions
#define CHECKSTATTIME2( XX, YY )												\
	best = NULL;																\
	for( i = 0; i < level.numConnectedClients; i++ ) {							\
		gclient_t* cl = &level.clients[ level.sortedClients[ i ] ];				\
		if( cl->sess.sessionTeam == TEAM_SPECTATOR ) {							\
			continue;															\
		}																		\
		if( !best || (cl->XX/(float)(level.time - cl->YY)) > (best->XX/(float)(level.time - best->YY)) ) { \
			best = cl;															\
		}																		\
	}																			\
	if( best ) { best->hasaward = qtrue; }										\
	Q_strcat( buffer, 1024, va( ";%s; %i ", best ? best->pers.netname : "", best ? best->sess.sessionTeam : -1 ) )

// Nitmod-style presentation, using xmod's round statistics and objective events.
static double G_RoundAwardValue(const gclient_t* cl, int award) {
    const roundAwardCounters_t& a = cl->pers.roundAwards;
    switch (award) {
    case 0: return cl->sess.kills;
    case 1: return cl->ps.persistant[PERS_SCORE];
    case 2: return a.bestSpree;
    case 3: return cl->sess.headshots;
    case 4: return cl->sess.damage_given;
    case 5: return cl->acc;
    case 6: return cl->sess.aWeaponStats[WS_SYRINGE].hits;
    case 7: return a.heals;
    case 8: return a.bestReviveSpree;
    case 9: return a.engineerObjectives;
    case 10: return a.uniforms;
    case 11: return a.ammo;
    }
    return 0;
}

void G_BuildRoundAwards() {
    char* buffer = level.rpcsRoundAwards;
    buffer[0] = 0;
    for (int award = 0; award < XMOD_ROUND_AWARDS; ++award) {
        gclient_t* best = NULL;
        double value = 0;
        for (int i = 0; i < level.numConnectedClients; ++i) {
            gclient_t* cl = &level.clients[level.sortedClients[i]];
            if (cl->pers.connected != CON_CONNECTED ||
                (cl->sess.sessionTeam != TEAM_AXIS && cl->sess.sessionTeam != TEAM_ALLIES)) continue;
            double candidate = G_RoundAwardValue(cl, award);
            if (!best || candidate > value || (award == 0 && candidate == value && cl->sess.deaths < best->sess.deaths)) {
                best = cl; value = candidate;
            }
        }
        // Nitmod omits empty awards and sprees shorter than five kills.
        if (!best || (award != 1 && value <= (award == 2 ? 4 : award == 4 ? 5 : 0))) {
            Q_strcat(buffer, sizeof(level.rpcsRoundAwards), ";; 0 ");
            continue;
        }
        char name[MAX_NETNAME];
        Q_strncpyz(name, best->pers.netname, sizeof(name));
        for (char* p = name; *p; ++p) {
            if (*p == ';' || *p == '"' || *p == '\\' || (unsigned char)*p < 32) *p = ' ';
        }
        if (award == 1) Q_strcat(buffer, sizeof(level.rpcsRoundAwards), va(";%s; %i ", name, best->sess.sessionTeam));
        else if (award == 5) Q_strcat(buffer, sizeof(level.rpcsRoundAwards), va(";%s ^7(%.1f); %i ", name, value, best->sess.sessionTeam));
        else Q_strcat(buffer, sizeof(level.rpcsRoundAwards), va(";%s ^7(%i); %i ", name, (int)value, best->sess.sessionTeam));
    }
    trap_SendServerCommand(-1, va("xcs awards \"%s\"", buffer));
}

void G_BuildEndgameStats( void ) {
	char buffer[1024];
	int i;
	gclient_t* best;

	G_CalcClientAccuracies();
    G_BuildRoundAwards();

	for( i = 0; i < level.numConnectedClients; i++ ) {
		level.clients[ i ].hasaward = qfalse;
	}

	*buffer = '\0';

	CHECKSTAT1( sess.kills );
	CHECKSTAT1( ps.persistant[PERS_SCORE] );
	CHECKSTAT3( sess.rank, medals, ps.persistant[PERS_SCORE] );
	CHECKSTAT1( medals );
	CHECKSTAT1( sess.revives );
	CHECKSTAT1( sess.headshots );
	CHECKSTATSKILL( SK_FIRST_AID );
	CHECKSTATSKILL( SK_SIGNALS );
	CHECKSTATSKILL( SK_LIGHT_WEAPONS );
	CHECKSTATSKILL( SK_HEAVY_WEAPONS );
	CHECKSTATTIME2( ps.persistant[PERS_SCORE], pers.enterTime );
	CHECKSTAT1( acc );
	CHECKSTATMIN( sess.team_kills, 5 );
	CHECKSTATTIME( ps.persistant[PERS_SCORE], pers.enterTime );

	Q_strncpyz( level.rpcsEndgameStats, buffer, sizeof(level.rpcsEndgameStats) );
	trap_SendServerCommand( -1, va("xcs e \"%s\"", buffer) );
}
