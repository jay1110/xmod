#include <bgame/impl.h>
#include <cerrno>
#include <cctype>
#include <climits>
#include <cstdlib>

/************************************************************
*                                                           *
*   File: g_killingspree.c                                  *
*   Description: Functions that facilitate killing sprees   *
*   Author: Jaybird                                         *
*                                                           *
************************************************************/

/*
================================
Notes on the new 'ksmsg' command
--------------------------------
Usage: ksmsg "player name" "kills" "message"

This sends the command to client, and displays
the pulsing killing spree counter.  If it is
a losing spree, kills must be a negative number.
================================
*/

// Jaybird - Custom killing sprees
int killspreeLevels[6];
int losespreeLevels[6];

/*
===============
G_SendKillSpree
===============
*/
static void G_SendKillSpree( gentity_t *client, ks_t ksLevel, int kills ) {
	gentity_t* tent = G_TempEntity( vec3_origin, EV_KILLSPREE );
	tent->s.density = ksLevel;
	tent->s.eventParms[0] = client - g_entities;
	tent->s.eventParms[1] = kills;
	tent->r.svFlags = SVF_BROADCAST;
}

/*
===============
G_SendLoseSpree
===============
*/
static void G_SendLoseSpree( gentity_t *client, ks_t ksLevel, int kills ) {
	gentity_t* tent = G_TempEntity( vec3_origin, EV_LOSESPREE );
	tent->s.density = ksLevel;
	tent->s.eventParms[0] = client - g_entities;
	tent->s.eventParms[1] = kills;
	tent->r.svFlags = SVF_BROADCAST;
}

/*
=====================
G_InitKillSpreeLevels
Called on server load, so you cannot
change this mid-map
=====================
*/
static void LoadSpreeLevels(const char *text, const int (&defaults)[6], int (&levels)[6], bool allowThree = false) {
    memcpy(levels, defaults, sizeof(levels));
    int parsed[6] = {};
    int previous = 0;
    for (int i = 0; i < 6; ++i) {
        // Older server configs specify just three death-spree thresholds.
        while (isspace(static_cast<unsigned char>(*text))) ++text;
        if (allowThree && i == 3 && !*text) break;
        char *end;
        errno = 0;
        long threshold = strtol(text, &end, 0);
        if (end == text || errno == ERANGE || threshold < 0 || threshold > INT_MAX ||
            (*end && !isspace(static_cast<unsigned char>(*end)))) return;
        if (threshold && threshold < previous) return;
        parsed[i] = static_cast<int>(threshold);
        if (parsed[i]) previous = parsed[i];
        text = end;
    }
    while (isspace(static_cast<unsigned char>(*text))) ++text;
    if (!*text) memcpy(levels, parsed, sizeof(parsed));
}

void G_InitKillSpreeLevels() {
    static const int killDefaults[6] = {5, 10, 15, 20, 25, 30};
    static const int loseDefaults[6] = {10, 20, 30, 0, 0, 0};
    LoadSpreeLevels(g_killSpreeLevels.string, killDefaults, killspreeLevels);
    G_DPrintf("g_killSpreeLevels = %d %d %d %d %d %d\n",
              killspreeLevels[0], killspreeLevels[1], killspreeLevels[2], killspreeLevels[3], killspreeLevels[4], killspreeLevels[5]);
    LoadSpreeLevels(g_loseSpreeLevels.string, loseDefaults, losespreeLevels, true);
    G_DPrintf("g_loseSpreeLevels = %d %d %d %d %d %d\n",
              losespreeLevels[0], losespreeLevels[1], losespreeLevels[2], losespreeLevels[3], losespreeLevels[4], losespreeLevels[5]);
}

/*
============
G_FirstBlood
============
*/
void G_FirstBlood( gentity_t *ent ) {
	gentity_t *tent;

	if ( *level.firstBloodPlayer )
		return;

	Q_strncpyz(level.firstBloodPlayer,ent->client->pers.netname, sizeof(level.firstBloodPlayer));

	if( g_killingSpree.integer ) {
		AP(va("cp \"%s ^fhad ^ffirst ^fblood!\n\" 2", ent->client->pers.netname));

		// Send sound
		tent = G_TempEntity( vec3_origin, EV_FIRSTBLOOD );
		tent->r.svFlags = SVF_BROADCAST;
	}
}

/*
================
G_UpdateLastKill
================
*/
void G_UpdateLastKill(gentity_t *ent) {
	Q_strncpyz(level.lastBloodPlayer,ent->client->pers.netname, sizeof(level.lastBloodPlayer));
}

/*
=================
G_DisplayLastKill
=================
*/
void G_DisplayLastKill() {
	// Enabled?
	if( !g_killingSpree.integer )
		return;

	// Exists?
	if( !*level.lastBloodPlayer )
		return;

	AP( va( "chat \"^3*** ^fLast kill of the match goes to ^7%s^f!\"\n", level.lastBloodPlayer ));
}

/*
==============
G_AddLoseSpree
==============
*/
void G_AddLoseSpree(gentity_t *ent) {
	int kills, i;

	if(!( ent && ent->client ))
		return;

	kills = ++ent->client->pers.losespreekills;

	// Check exit now, so that the spree still gets recorded
	if( !g_killingSpree.integer )
		return;

	// See if an announcement needs to be made
	for (i = 0; i < KS_NUMLEVELS; i++) {
		if (kills == losespreeLevels[i]) {
			G_SendLoseSpree(ent, (ks_t)i, kills);
		}
	}
}

// Keep both counters positive for events and records. Only the displayed
// current streak goes negative, including before the first announcement.
int G_CurrentSpree(const gclient_t &client) {
    return client.pers.losespreekills ? -client.pers.losespreekills : client.pers.killspreekills;
}

static bool ShouldAnnounceSpreeEnd(int count, const int (&levels)[6]) {
    if (!g_killingSpree.integer || count <= 0) return false;
    for (int threshold : levels) {
        if (threshold > 0 && count >= threshold) return true;
    }
    return false;
}

void G_EndLoseSpree(gentity_t *self) {
    if (!self || !self->client) return;

    const int deaths = self->client->pers.losespreekills;
    self->client->pers.losespreekills = 0;
    if (ShouldAnnounceSpreeEnd(deaths, losespreeLevels)) {
        AP(va("chat \"%s^g's death spree ended after ^1%d ^g%s!\" -2",
              self->client->pers.netname, deaths, deaths == 1 ? "death" : "deaths"));
    }
}

/*
==============
G_AddKillSpree
==============
*/
void G_AddKillSpree(gentity_t *ent) {
	int kills, i;

	// Not a player
	if (!ent || !ent->client)
		return;

	// Increment kills
	kills = ++ent->client->pers.killspreekills;
    G_RecordProfileEvent(ent, ProfileEvent::Spree);
    if (cvars::gameState.ivalue == GS_PLAYING && kills > ent->client->pers.roundAwards.bestSpree)
        ent->client->pers.roundAwards.bestSpree = kills;
    G_TrackMapRecords(ent);

	// Also update the map's longest spree
	if( kills > level.longestSpree ) {
		level.longestSpree = kills;
        Q_strncpyz(level.longestSpreeName, ent->client->pers.netname, sizeof(level.longestSpreeName));
	}

	// Not in use
	if( !g_killingSpree.integer )
		return;

	// See if an announcement needs to be made
	for (i = 0; i < KS_NUMLEVELS; i++) {
		if (kills == killspreeLevels[i]) {
			G_SendKillSpree(ent, (ks_t)i, kills);
		}
	}
}

void G_EndKillSpree(gentity_t *victim, gentity_t *attacker, int meansOfDeath) {
    if (!victim || !victim->client)
        return;

    // A delayed mine or grenade kill must not extend the spree after death.
    const int kills = victim->client->pers.killspreekills;
    victim->client->pers.killspreekills = 0;
    if (meansOfDeath == MOD_SWITCHTEAM || meansOfDeath == MOD_SWAP_PLACES ||
        !ShouldAnnounceSpreeEnd(kills, killspreeLevels)) return;

    const char *name = victim->client->pers.netname;
    if (attacker && attacker->client && attacker != victim) {
        const char *prefix = OnSameTeam(victim, attacker) ? "^1TEAMMATE ^7" : "^7";
        AP(va("chat \"%s^g's killing spree ended by %s%s ^gafter ^2%d ^gkills!\" -2",
              name, prefix, attacker->client->pers.netname, kills));
    } else {
        AP(va("chat \"%s ^gended his own killing spree after ^2%d ^gkills!\" -2", name, kills));
    }
}

void G_LSFinalizeMap( void ) {
    G_SaveMapRecords(qtrue);
}

void G_AddMultiKill( gentity_t *ent ) {
	gentity_t* tent;

	if (!g_killingSpree.integer)
		return;

	if (ent->client->pers.multikilltime < level.time - 3000) {
		ent->client->pers.multikills = 0;
	}

	ent->client->pers.multikills++;
	ent->client->pers.multikilltime = level.time;

	if (ent->client->pers.multikills > MK_NUMLEVELS + 1 || ent->client->pers.multikills < 2)
		return;

	tent = G_TempEntity( vec3_origin, EV_MULTIKILL );
	tent->r.singleClient = ent - g_entities;
	tent->s.density = ent->client->pers.multikills - 2;
	tent->s.eventParm = ent - g_entities;
	tent->r.svFlags = SVF_SINGLECLIENT | SVF_BROADCAST;
}

/*
====================
G_ResetDamageTracking
Reset damage tracking for a player (called on spawn)
====================
*/
void G_ResetDamageTracking( gentity_t *ent ) {
	if (!ent || !ent->client)
		return;

	memset(ent->client->damageReceivedFrom, 0, sizeof(ent->client->damageReceivedFrom));
}

/*
====================
G_ProcessKillAssistance
Process kill assistances when a player dies
Awards XP and sends notification to assistants
====================
*/
void G_ProcessKillAssistance( gentity_t *victim, gentity_t *killer, int meansOfDeath ) {
	int i;
	int killerSlot = -1;
	qboolean isSuicide = qfalse;
	qboolean isTeamKill = qfalse;

	if (!victim || !victim->client)
		return;

	// Check if kill assistance is enabled
	if (!g_killAssistances.integer)
		goto cleanup;

	// Not during warmup
	if (cvars::gameState.ivalue != GS_PLAYING)
		goto cleanup;

	// Determine kill type
	if (killer && killer->client) {
		killerSlot = killer->s.number;
		if (killer == victim) {
			isSuicide = qtrue;
		} else if (OnSameTeam(victim, killer)) {
			isTeamKill = qtrue;
		}
	}

	// Check if the appropriate bitflag is set
	if (isSuicide && !(g_killAssistances.integer & KILLASSIST_SUICIDE))
		goto cleanup;
	if (isTeamKill && !(g_killAssistances.integer & KILLASSIST_TEAMKILL))
		goto cleanup;
	if (!isSuicide && !isTeamKill && !(g_killAssistances.integer & KILLASSIST_ENABLE))
		goto cleanup;

	// Process each client's damage contribution
	for (i = 0; i < MAX_CLIENTS; i++) {
		int damage = victim->client->damageReceivedFrom[i];
		gentity_t *assistant;
		float xpAward;

		// Skip if no damage
		if (damage <= 0)
			continue;

		// Skip if this is the killer
		if (i == killerSlot)
			continue;

		// Get assistant entity
		assistant = &g_entities[i];
		if (!assistant->client || !assistant->inuse)
			continue;

		// For normal kills (not teamkill, not suicide), only award assists to enemies
		// Skip if assistant is on the same team as the victim
		if (!isTeamKill && !isSuicide && OnSameTeam(victim, assistant))
			continue;

		// Calculate XP award: +1 for <50 damage, +2 for >=50 damage
		if (damage < 50) {
			xpAward = 1.0f;
		} else {
			xpAward = 2.0f;
		}

		// For teamkill assistances, XP is lost instead of gained
		if (isTeamKill) {
			// Only award negative XP to assistants on the same team as killer
			if (killer && killer->client && OnSameTeam(assistant, killer)) {
				xpAward = -xpAward;
			} else {
				continue;  // Skip non-teamkill assistants
			}
		}

		// Award XP (use battle sense skill)
		xpAward = G_AddSkillPoints(assistant, SK_BATTLE_SENSE, xpAward);
		if (xpAward == 0) continue;

		// Send notification to the assistant (using xassist command for top notification area)
		if (xpAward > 0) {
			trap_SendServerCommand(i, va("xassist \"^2Kill Assist! ^7(+%.0fXP)\"", xpAward));
		} else {
			trap_SendServerCommand(i, va("xassist \"^1TK Assist! ^7(%.0fXP)\"", xpAward));
		}

	}

cleanup:
	// Reset damage tracking
	G_ResetDamageTracking(victim);
}

/*
====================
G_ProcessRevive
Process revive for multi-revive tracking and announcements
====================
*/
void G_ProcessRevive( gentity_t *medic, gentity_t *patient ) {
	int multiReviveLevel;
	char *soundPath = NULL;

	if (!medic || !medic->client || !patient || !patient->client)
		return;

	// Check if revive spree options are enabled
	if (!(g_reviveSpreeOptions.integer & REVIVESPREE_ENABLE))
		return;

	// Check for multi-revive timing
	if (level.time - medic->client->lastReviveTime <= g_multiReviveTime.integer) {
		medic->client->multiReviveCount++;
	} else {
		// Announce spree end if enabled and count was high (2+ revives in quick succession)
		if ((g_reviveSpreeOptions.integer & REVIVESPREE_ANNOUNCE_END) && medic->client->multiReviveCount >= 1) {
			// Display the actual count (multiReviveCount represents consecutive revives after the first)
			trap_SendServerCommand(medic - g_entities, va("cp \"Revive spree ended! (%d revives)\" 2", medic->client->multiReviveCount + 1));
		}
		medic->client->multiReviveCount = 0;
	}

	medic->client->lastReviveTime = level.time;

	// multiReviveCount is the number of consecutive revives after the first one
	// So 1 = double revive, 2 = triple revive, etc.
	multiReviveLevel = medic->client->multiReviveCount;

	// Cap at 4 levels (mr1.wav through mr4.wav)
	if (multiReviveLevel > 4)
		multiReviveLevel = 4;

	// Announce revives if enabled (1 = double, 2 = triple, 3 = multi, 4+ = monster)
	// Use ksmsg command to display in the same location/style as killing sprees
	if ((g_reviveSpreeOptions.integer & REVIVESPREE_ANNOUNCE) && multiReviveLevel >= 1) {
		const char *multiNames[] = { "^2DOUBLE REVIVE!", "^2TRIPLE REVIVE!", "^2MULTI REVIVE!", "^2MONSTER REVIVE!" };
		int nameIndex = multiReviveLevel - 1;
		if (nameIndex > 3) nameIndex = 3;
		// Send ksmsg command to all clients (broadcasts to everyone)
		// Format: ksmsg "player name" "revive count" "message"
		// The revive count is passed as positive to display on right side (kill spree style)
		trap_SendServerCommand(-1, va("ksmsg \"%s\" \"%i\" \"%s\"", 
			medic->client->pers.netname, multiReviveLevel + 1, multiNames[nameIndex]));
	}

	// Play sound - paths: sound/multirevive/mr1.wav through mr4.wav
	// These sounds are included in the xmod pk3
	if (multiReviveLevel >= 1) {
		switch (multiReviveLevel) {
			case 1: soundPath = "sound/multirevive/mr1.wav"; break;
			case 2: soundPath = "sound/multirevive/mr2.wav"; break;
			case 3: soundPath = "sound/multirevive/mr3.wav"; break;
			default: soundPath = "sound/multirevive/mr4.wav"; break;
		}

		// Send sound event to medic's team
		G_ClientSound(medic, soundPath);
	}
}
