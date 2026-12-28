#include <climits>
#include <bgame/impl.h>
#include <game/g_antirush.h>
#include <game/g_mapvote.h>
#include <omnibot/et/g_etbot_interface.h>
#include <game/g_lua.h>
#include <bgame/xm_auth_shared.h>
#include <bgame/xm_sha1.h>
#include <game/xmod_globals.h>
#include <game/g_geoip.h>
#include <game/jxac/jxac_server.h>
#include <game/vpn_globals.h>

#ifdef _WIN32
#include <windows.h>
#include <intrin.h>
#else
#include <sys/ioctl.h>
#include <net/if.h>
#include <unistd.h>
#ifdef __APPLE__
#include <ifaddrs.h>
#include <net/if_dl.h>
#endif
#endif

// g_client.c -- client functions that don't happen every frame

///////////////////////////////////////////////////////////////////////////////
// Collect the server machine's hardware ID (same logic as cgame client auth)
// Cached after first call so all bots share the same HWID
///////////////////////////////////////////////////////////////////////////////

static std::string g_serverHwid;

static std::string collectServerHwid() {
    if (!g_serverHwid.empty())
        return g_serverHwid;

    std::stringstream ss;

#ifdef _WIN32
    // Get processor info
    int cpuInfo[4] = {0, 0, 0, 0};
    __cpuid(cpuInfo, 0);
    ss << cpuInfo[1] << cpuInfo[3] << cpuInfo[2];

    // Get volume serial number
    DWORD volumeSerial = 0;
    if (GetVolumeInformationA("C:\\", NULL, 0, &volumeSerial, NULL, NULL, NULL, 0)) {
        ss << volumeSerial;
    }
#elif defined(__APPLE__)
    bool found = false;
    struct ifaddrs *ifap, *ifaptr;
    if (getifaddrs(&ifap) == 0) {
        for (ifaptr = ifap; ifaptr != NULL && !found; ifaptr = ifaptr->ifa_next) {
            if (ifaptr->ifa_addr != NULL && ifaptr->ifa_addr->sa_family == AF_LINK) {
                const char* name = ifaptr->ifa_name;
                if (strcmp(name, "en0") == 0 || strcmp(name, "en1") == 0 ||
                    strcmp(name, "eth0") == 0 || strcmp(name, "wlan0") == 0) {
                    struct sockaddr_dl* sdl = (struct sockaddr_dl*)(ifaptr->ifa_addr);
                    unsigned char* mac = (unsigned char*)LLADDR(sdl);
                    bool allZeros = true;
                    for (int i = 0; i < 6; i++) {
                        if (mac[i] != 0) { allZeros = false; break; }
                    }
                    if (!allZeros) {
                        for (int i = 0; i < 6; i++) ss << (int)mac[i];
                        found = true;
                    }
                }
            }
        }
        freeifaddrs(ifap);
    }
    if (!found) {
        char hostname[256];
        if (gethostname(hostname, sizeof(hostname)) == 0)
            ss << hostname;
        else
            ss << "xmod-server";
    }
#else
    // Linux: collect MAC address
    bool found = false;
    const char* interfaces[] = {"eth0", "enp0s3", "ens33", "wlan0", "wlp2s0", NULL};
    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock >= 0) {
        for (int idx = 0; interfaces[idx] != NULL && !found; idx++) {
            struct ifreq ifr;
            memset(&ifr, 0, sizeof(ifr));
            strncpy(ifr.ifr_name, interfaces[idx], IFNAMSIZ - 1);
            if (ioctl(sock, SIOCGIFHWADDR, &ifr) == 0) {
                unsigned char* mac = (unsigned char*)ifr.ifr_hwaddr.sa_data;
                bool allZeros = true;
                for (int i = 0; i < 6; i++) {
                    if (mac[i] != 0) { allZeros = false; break; }
                }
                if (!allZeros) {
                    for (int i = 0; i < 6; i++) ss << (int)mac[i];
                    found = true;
                }
            }
        }
        close(sock);
    }
    if (!found) {
        char hostname[256];
        if (gethostname(hostname, sizeof(hostname)) == 0)
            ss << hostname;
        else
            ss << "xmod-server";
    }
#endif

    g_serverHwid = xm_sha1::hashString(ss.str());
    return g_serverHwid;
}

// Ridah, new bounding box
//static vec3_t	playerMins = {-15, -15, -24};
//static vec3_t	playerMaxs = {15, 15, 32};
vec3_t	playerMins = {-18, -18, -24};
vec3_t	playerMaxs = {18, 18, 48};
// done.

static void SetPlayerStartDirection( gentity_t *ent ) {
	ent->enemy = G_PickTarget( ent->target );
	if ( ent->enemy ) {
		vec3_t dir;
		VectorSubtract( ent->enemy->s.origin, ent->s.origin, dir );
		vectoangles( dir, ent->s.angles );
	}
}

void G_ResolveDeathmatchStartTargets( void ) {
	for ( int i = MAX_CLIENTS; i < level.num_entities; ++i ) {
		gentity_t *ent = &g_entities[i];
		if ( !ent->inuse || !ent->target || ent->enemy || !ent->classname ) {
			continue;
		}
		// info_player_start is registered as info_player_deathmatch at spawn.
		if ( !Q_stricmp( ent->classname, "info_player_deathmatch" ) ||
		     !Q_stricmp( ent->classname, "info_player_checkpoint" ) ) {
			SetPlayerStartDirection( ent );
		}
	}
}

/*QUAKED info_player_deathmatch (1 0 1) (-18 -18 -24) (18 18 48)
potential spawning position for deathmatch games.
Targets will be fired when someone spawns in on them.
"nobots" will prevent bots from using this spot.
"nohumans" will prevent non-bots from using this spot.
If the start position is targeting an entity, the players camera will start out facing that ent (like an info_notnull)
*/
void SP_info_player_deathmatch( gentity_t *ent ) {
	int		i;

	G_SpawnInt( "nobots", "0", &i);
	if ( i ) {
		ent->flags |= FL_NO_BOTS;
	}
	G_SpawnInt( "nohumans", "0", &i );
	if ( i ) {
		ent->flags |= FL_NO_HUMANS;
	}

	// Retry a forward reference once the BSP and its DM script have spawned.
	if ( g_gametype.integer == GT_WOLF_DM && level.spawning && ent->target &&
	     !G_FindByTargetname( NULL, ent->target ) ) {
		ent->enemy = NULL;
		return;
	}
	SetPlayerStartDirection( ent );
}

//----(SA) added
/*QUAKED info_player_checkpoint (1 0 0) (-16 -16 -24) (16 16 32) a b c d
these are start points /after/ the level start
the letter (a b c d) designates the checkpoint that needs to be complete in order to use this start position
*/
void SP_info_player_checkpoint(gentity_t *ent) {
	ent->classname = "info_player_checkpoint";
	SP_info_player_deathmatch( ent );
}

//----(SA) end


/*QUAKED info_player_start (1 0 0) (-18 -18 -24) (18 18 48)
equivelant to info_player_deathmatch
*/
void SP_info_player_start(gentity_t *ent) {
	ent->classname = "info_player_deathmatch";
	SP_info_player_deathmatch( ent );
}

/*QUAKED info_player_intermission (1 0 1) (-16 -16 -24) (16 16 32) AXIS ALLIED
The intermission will be viewed from this point.  Target an info_notnull for the view direction.
*/
void SP_info_player_intermission( gentity_t *ent ) {

}

extern void BotSpeedBonus(int clientNum);


/*
=======================================================================

  SelectSpawnPoint

=======================================================================
*/

/*
================
SpotWouldTelefrag

================
*/
qboolean SpotWouldTelefrag( gentity_t *spot ) {
	int			i, num;
	int			touch[MAX_GENTITIES];
	gentity_t	*hit;
	vec3_t		mins, maxs;

	VectorAdd( spot->r.currentOrigin, playerMins, mins );
	VectorAdd( spot->r.currentOrigin, playerMaxs, maxs );
	num = trap_EntitiesInBox( mins, maxs, touch, MAX_GENTITIES );

	for (i=0 ; i<num ; i++) {
		hit = &g_entities[touch[i]];
		if ( hit->client && hit->client->ps.stats[STAT_HEALTH] > 0 ) {
			return qtrue;
		}

	}

	return qfalse;
}

/*
================
SelectNearestDeathmatchSpawnPoint

Find the spot that we DON'T want to use
================
*/
#define	MAX_SPAWN_POINTS	128
gentity_t *SelectNearestDeathmatchSpawnPoint( const vec3_t from ) {
	gentity_t	*spot;
	vec3_t		delta;
	float		dist, nearestDist;
	gentity_t	*nearestSpot;

	nearestDist = 999999;
	nearestSpot = NULL;
	spot = NULL;

	while ((spot = G_Find (spot, FOFS(classname), "info_player_deathmatch")) != NULL) {

		VectorSubtract( spot->r.currentOrigin, from, delta );
		dist = VectorLength( delta );
		if ( dist < nearestDist ) {
			nearestDist = dist;
			nearestSpot = spot;
		}
	}

	return nearestSpot;
}


/*
================
SelectRandomDeathmatchSpawnPoint

go to a random point that doesn't telefrag
================
*/
#define	MAX_SPAWN_POINTS	128
gentity_t *SelectRandomDeathmatchSpawnPoint( void ) {
	gentity_t	*spot;
	int			count;
	int			selection;
	gentity_t	*spots[MAX_SPAWN_POINTS];

	count = 0;
	spot = NULL;

	while ((spot = G_Find (spot, FOFS(classname), "info_player_deathmatch")) != NULL) {
		if ( SpotWouldTelefrag( spot ) ) {
			continue;
		}
		spots[ count ] = spot;
		count++;
	}

	if ( !count ) {	// no spots that won't telefrag
		return G_Find( NULL, FOFS(classname), "info_player_deathmatch");
	}

	selection = rand() % count;
	return spots[ selection ];
}


/*
===========
SelectSpawnPoint

Chooses a player start, deathmatch start, etc
============
*/
gentity_t *SelectSpawnPoint ( const vec3_t avoidPoint, vec3_t origin, vec3_t angles ) {
	gentity_t	*spot;
	gentity_t	*nearestSpot;

	nearestSpot = SelectNearestDeathmatchSpawnPoint( avoidPoint );

	spot = SelectRandomDeathmatchSpawnPoint ( );
	if ( spot == nearestSpot ) {
		// roll again if it would be real close to point of death
		spot = SelectRandomDeathmatchSpawnPoint ( );
		if ( spot == nearestSpot ) { 
			// last try
			spot = SelectRandomDeathmatchSpawnPoint ( );
		}		
	}

	// find a single player start spot
	if (!spot) {
		G_Printf( "WARNING: Couldn't find a spawn point\n" );
		return NULL;
	}

	VectorCopy (spot->r.currentOrigin, origin);
	origin[2] += 9;
	VectorCopy (spot->s.angles, angles);

	return spot;
}

/*
===========
SelectInitialSpawnPoint

Try to find a spawn point marked 'initial', otherwise
use normal spawn selection.
============
*/
/*gentity_t *SelectInitialSpawnPoint( vec3_t origin, vec3_t angles ) {
	gentity_t	*spot;

	spot = NULL;
	while ((spot = G_Find (spot, FOFS(classname), "info_player_deathmatch")) != NULL) {
		if ( spot->spawnflags & 1 ) {
			break;
		}
	}

	if ( !spot || SpotWouldTelefrag( spot ) ) {
		return SelectSpawnPoint( vec3_origin, origin, angles );
	}

	VectorCopy (spot->r.currentOrigin, origin);
	origin[2] += 9;
	VectorCopy (spot->s.angles, angles);

	return spot;
}*/

/*
===========
SelectSpectatorSpawnPoint

============
*/
gentity_t *SelectSpectatorSpawnPoint( vec3_t origin, vec3_t angles ) {
	FindIntermissionPoint();

	VectorCopy( level.intermission_origin, origin );
	VectorCopy( level.intermission_angle, angles );

	return NULL;
}

/*
=======================================================================

BODYQUE

=======================================================================
*/

/*
===============
InitBodyQue
===============
*/
void InitBodyQue (void) {
	int		i;
	gentity_t	*ent;

	level.bodyQueIndex = 0;
	for (i=0; i<BODY_QUEUE_SIZE ; i++) {
		ent = G_Spawn();
		ent->classname = "bodyque";
		ent->neverFree = qtrue;
		level.bodyQue[i] = ent;
	}
}

/*
=============
BodyUnlink
  
Called by BodySink
=============
*/
void BodyUnlink( gentity_t *ent ) {
	trap_UnlinkEntity( ent );
	ent->physicsObject = qfalse;
}
                
/*
=============
BodySink

After sitting around for five seconds, fall into the ground and dissapear 
=============
*/ 
void BodySink2( gentity_t *ent ) {
	ent->physicsObject = qfalse;
    ent->nextthink = level.time + BODY_TIME(BODY_TEAM(ent))+1500;
    ent->think = BodyUnlink;
    ent->s.pos.trType = TR_LINEAR;
    ent->s.pos.trTime = level.time;
    VectorCopy( ent->r.currentOrigin, ent->s.pos.trBase );
	VectorSet( ent->s.pos.trDelta, 0, 0, -8 );
}

/*
=============
BodySink

After sitting around for five seconds, fall into the ground and dissapear
=============
*/
void BodySink( gentity_t *ent ) {
	if( ent->activator ) {
		// see if parent is still disguised
		if( ent->activator->client->ps.powerups[PW_OPS_DISGUISED] ) {
			ent->nextthink = level.time + 100;
			return;
		} else {
			ent->activator = NULL;
		}
	}

	BodySink2( ent );
}


/*
=============
CopyToBodyQue

A player is respawning, so make an entity that looks
just like the existing corpse to leave behind.
=============
*/
void CopyToBodyQue( gentity_t *ent ) {
	gentity_t		*body;
	int			contents, i;

	trap_UnlinkEntity (ent);

	// if client is in a nodrop area, don't leave the body
  	contents = trap_PointContents( ent->client->ps.origin, -1 );
	if ( contents & CONTENTS_NODROP ) {
		return;
	}

	// grab a body que and cycle to the next one
	body = level.bodyQue[ level.bodyQueIndex ];
	level.bodyQueIndex = (level.bodyQueIndex + 1) % BODY_QUEUE_SIZE;

	// Gordon: um, what on earth was this here for?
//	trap_UnlinkEntity (body);

	body->s = ent->s;
	body->s.eFlags = EF_DEAD;		// clear EF_TALK, etc

	if( ent->client->ps.eFlags & EF_HEADSHOT ) {
		body->s.eFlags |= EF_HEADSHOT;			// make sure the dead body draws no head (if killed that way)
	}

	body->s.eType = ET_CORPSE;
	body->classname = "corpse";
	body->s.powerups = 0;	// clear powerups
	body->s.loopSound = 0;	// clear lava burning
	body->s.number = body - g_entities;
	body->timestamp = level.time;
	body->physicsObject = qtrue;
	body->physicsBounce = 0;		// don't bounce
	if ( body->s.groundEntityNum == ENTITYNUM_NONE ) {
		body->s.pos.trType = TR_GRAVITY;
		body->s.pos.trTime = level.time;
		VectorCopy( ent->client->ps.velocity, body->s.pos.trDelta );
	} else {
		body->s.pos.trType = TR_STATIONARY;
	}
	body->s.event = 0;

	// DHM - Clear out event system
	for( i=0; i<MAX_EVENTS; i++ )
		body->s.events[i] = 0;
	body->s.eventSequence = 0;

	// DHM - Nerve
	// change the animation to the last-frame only, so the sequence
	// doesn't repeat anew for the body
	switch ( body->s.legsAnim & ~ANIM_TOGGLEBIT ) 
	{
	case BOTH_DEATH1:	
	case BOTH_DEAD1:
	default:
		body->s.torsoAnim = body->s.legsAnim = BOTH_DEAD1;
		break;
	case BOTH_DEATH2:
	case BOTH_DEAD2:
		body->s.torsoAnim = body->s.legsAnim = BOTH_DEAD2;
		break;
	case BOTH_DEATH3:
	case BOTH_DEAD3:
		body->s.torsoAnim = body->s.legsAnim = BOTH_DEAD3;
		break;
	}

	body->r.svFlags = ent->r.svFlags & ~SVF_BOT;
	VectorCopy (ent->r.mins, body->r.mins);
	VectorCopy (ent->r.maxs, body->r.maxs);
	VectorCopy (ent->r.absmin, body->r.absmin);
	VectorCopy (ent->r.absmax, body->r.absmax);
	
	// ydnar: bodies have lower bounding box
	body->r.maxs[ 2 ] = 0;

	body->clipmask = CONTENTS_SOLID | CONTENTS_PLAYERCLIP;
	// DHM - Nerve :: allow bullets to pass through bbox
	// Gordon: need something to allow the hint for covert ops
	body->r.contents = CONTENTS_CORPSE;
	body->r.ownerNum = ent->r.ownerNum;

	BODY_TEAM(body) =		ent->client->sess.sessionTeam;
	BODY_CLASS(body) =		ent->client->sess.playerType;
	BODY_CHARACTER(body) =	ent->client->pers.characterIndex;
	BODY_VALUE(body) =		0;
	BODY_WEAPON(body) =		ent->client->sess.playerWeapon;

    if (ent->client->sess.playerWeapon == WP_MORTAR) {
        BODY_AMMO(body) = 0;
    } else {
        BODY_AMMO(body) =       ent->client->ps.ammo[ent->client->sess.playerWeapon];
    }

	body->s.time2 =			0;

	body->activator = NULL;

	body->nextthink = level.time + BODY_TIME(ent->client->sess.sessionTeam);

	body->think = BodySink;

	body->die = body_die;

	// Jaybird - if their uniform was stolen,
	// make sure that it is still lost.
	if( G_HasJayFlag( ent, 1, JF_LOSTPANTS )) {
		BODY_TEAM(body) += 4;
	}

	// don't take more damage if already gibbed
	if ( ent->health <= GIB_HEALTH ) {
		body->takedamage = qfalse;
	} else {
		body->takedamage = qtrue;
	}


	VectorCopy ( body->s.pos.trBase, body->r.currentOrigin );
	trap_LinkEntity (body);
}

//======================================================================


/*
==================
SetClientViewAngle

==================
*/
void SetClientViewAngle( gentity_t *ent, vec3_t angle ) {
	int			i;

	// set the delta angle
	for (i=0 ; i<3 ; i++) {
		int		cmdAngle;

		cmdAngle = ANGLE2SHORT(angle[i]);
		ent->client->ps.delta_angles[i] = cmdAngle - ent->client->pers.cmd.angles[i];
	}
	VectorCopy( angle, ent->s.angles );
	VectorCopy (ent->s.angles, ent->client->ps.viewangles);
}

void SetClientViewAnglePitch( gentity_t *ent, vec_t angle ) {
	int	cmdAngle;

	cmdAngle = ANGLE2SHORT(angle);
	ent->client->ps.delta_angles[PITCH] = cmdAngle - ent->client->pers.cmd.angles[PITCH];

	ent->s.angles[ PITCH ] = 0;
	VectorCopy( ent->s.angles, ent->client->ps.viewangles);
}

/* JPW NERVE
================
limbo
================
*/
void limbo( gentity_t *ent, qboolean makeCorpse ) 
{
	int i,contents;
	//int startclient = ent->client->sess.spectatorClient;
	int startclient = ent->client->ps.clientNum;

	if(ent->r.svFlags & SVF_POW) {
		return;
	}

	if (!(ent->client->ps.pm_flags & PMF_LIMBO)) {

		if( ent->client->ps.persistant[PERS_RESPAWNS_LEFT] == 0 ) {
			if( g_maxlivesRespawnPenalty.integer ) {
				ent->client->ps.persistant[PERS_RESPAWNS_PENALTY] = g_maxlivesRespawnPenalty.integer;
			} else {
				ent->client->ps.persistant[PERS_RESPAWNS_PENALTY] = -1;
			}
		}

		// DHM - Nerve :: First save off persistant info we'll need for respawn
		for( i = 0; i < MAX_PERSISTANT; i++) {
			ent->client->saved_persistant[i] = ent->client->ps.persistant[i];
		}

		ent->client->ps.pm_flags |= PMF_LIMBO;
		ent->client->ps.pm_flags |= PMF_FOLLOW;
		
		if( makeCorpse ) {
			CopyToBodyQue (ent); // make a nice looking corpse
		} else {
			trap_UnlinkEntity (ent);
		}

		// DHM - Nerve :: reset these values
		ent->client->ps.viewlocked = 0;
		ent->client->ps.viewlocked_entNum = 0;

		ent->r.maxs[2] = 0;
		ent->r.currentOrigin[2] += 8;
		contents = trap_PointContents( ent->r.currentOrigin, -1 ); // drop stuff
		ent->s.weapon = ent->client->limboDropWeapon; // stored in player_die()
		if ( makeCorpse && !( contents & CONTENTS_NODROP ) ) {
			TossClientItems( ent );
		}

		ent->client->sess.spectatorClient = startclient;
		Cmd_FollowCycle_f(ent,1); // get fresh spectatorClient

		if (ent->client->sess.spectatorClient == startclient) {
			// No one to follow, so just stay put
			ent->client->sess.spectatorState = SPECTATOR_FREE;
		}
		else
			ent->client->sess.spectatorState = SPECTATOR_FOLLOW;

//		ClientUserinfoChanged( ent->client - level.clients );		// NERVE - SMF - don't do this
		if (ent->client->sess.sessionTeam == TEAM_AXIS) {
			ent->client->deployQueueNumber = level.redNumWaiting;
			level.redNumWaiting++;
		}
		else if (ent->client->sess.sessionTeam == TEAM_ALLIES) {
			ent->client->deployQueueNumber = level.blueNumWaiting;
			level.blueNumWaiting++;
		}

		// Jaybird - g_spectator
		if (g_spectator.integer & SPEC_PERSIST)
			return;
			
		for( i = 0; i < level.numConnectedClients; i++ ) {
			gclient_t *cl = &level.clients[level.sortedClients[i]];

			// Active players can still have a previous follow target in this slot.
			if (cl->pers.connected != CON_CONNECTED || cl->sess.spectatorState != SPECTATOR_FOLLOW ||
			    (cl->sess.sessionTeam != TEAM_SPECTATOR && !(cl->ps.pm_flags & PMF_LIMBO)) ||
			    cl->sess.spectatorClient != ent - g_entities)
				continue;

			if (cl->ps.pm_flags & PMF_LIMBO) {
				Cmd_FollowCycle_f( &g_entities[level.sortedClients[i]], 1);
			} else {
				if (g_spectator.integer & SPEC_FREE) {
					StopFollowing(&g_entities[level.sortedClients[i]]);
				} else {
					Cmd_FollowCycle_f( &g_entities[level.sortedClients[i]], 1 );
				}
			}
		}
	}
}

/* JPW NERVE
================
reinforce 
================
// -- called when time expires for a team deployment cycle and there is at least one guy ready to go
*/
void reinforce(gentity_t *ent) {
	int p, team;// numDeployable=0, finished=0; // TTimo unused
	gclient_t *rclient;

	if (!(ent->client->ps.pm_flags & PMF_LIMBO)) {
		G_Printf("player already deployed, skipping\n");
		return;
	}

	if(ent->client->pers.mvCount > 0) {
		G_smvRemoveInvalidClients(ent, TEAM_AXIS);
		G_smvRemoveInvalidClients(ent, TEAM_ALLIES);
	}

	// get team to deploy from passed entity
	team = ent->client->sess.sessionTeam;
	(void)team;

	// DHM - Nerve :: restore persistant data now that we're out of Limbo
	rclient = ent->client;
	for (p=0; p<MAX_PERSISTANT; p++)
		rclient->ps.persistant[p] = rclient->saved_persistant[p];
	// dhm

	respawn(ent);
}
// jpw


/*
================
respawn
================
*/
void respawn( gentity_t *ent ) {

	ent->client->ps.pm_flags &= ~PMF_LIMBO; // JPW NERVE turns off limbo

	// DHM - Nerve :: Decrease the number of respawns left
	if( g_gametype.integer != GT_WOLF_LMS && g_gametype.integer != GT_WOLF_DM ) {
		if( ent->client->ps.persistant[PERS_RESPAWNS_LEFT] > 0 && cvars::gameState.ivalue == GS_PLAYING ) {
			if( g_maxlives.integer > 0 ) {
				ent->client->ps.persistant[PERS_RESPAWNS_LEFT]--;
			} else {
				if( g_alliedmaxlives.integer > 0 && ent->client->sess.sessionTeam == TEAM_ALLIES ) {
					ent->client->ps.persistant[PERS_RESPAWNS_LEFT]--;
				}
				if( g_axismaxlives.integer > 0 && ent->client->sess.sessionTeam == TEAM_AXIS ) {
					ent->client->ps.persistant[PERS_RESPAWNS_LEFT]--;
				}
			}
		}
	}

	G_DPrintf( "Respawning %s, %i lives left\n", ent->client->pers.netname, ent->client->ps.persistant[PERS_RESPAWNS_LEFT]);

	ClientSpawn(ent, qfalse);

	// DHM - Nerve :: Add back if we decide to have a spawn effect
	// add a teleportation effect
	//tent = G_TempEntity( ent->client->ps.origin, EV_PLAYER_TELEPORT_IN );
	//tent->s.clientNum = ent->s.clientNum;
}

// NERVE - SMF - merge from team arena
/*
================
TeamCount

Returns number of players on a team
================
*/
team_t TeamCount(int ignoreClientNum, int team)
{
	int i, ref, count = 0;

	for(i=0; i<level.numConnectedClients; i++) {
		if((ref = level.sortedClients[i]) == ignoreClientNum) continue;
		if(level.clients[ref].sess.sessionTeam == team) count++;
	}

	return (team_t)count;
}
// -NERVE - SMF

/*
================
PickTeam

================
*/
team_t PickTeam(int ignoreClientNum)
{
	int counts[TEAM_NUM_TEAMS] = { 0, 0, 0 };

	counts[TEAM_ALLIES] = TeamCount(ignoreClientNum, TEAM_ALLIES);
	counts[TEAM_AXIS] = TeamCount(ignoreClientNum, TEAM_AXIS);

	if(counts[TEAM_ALLIES] > counts[TEAM_AXIS]) return(TEAM_AXIS);
	if(counts[TEAM_AXIS] > counts[TEAM_ALLIES]) return(TEAM_ALLIES);

	// equal team count, so join the team with the lowest score
	return(((level.teamScores[TEAM_ALLIES] > level.teamScores[TEAM_AXIS]) ? TEAM_AXIS : TEAM_ALLIES));
}

/*
===========
AddExtraSpawnAmmo
===========
*/
static void AddExtraSpawnAmmo( gclient_t *client, weapon_t weaponNum)
{
	switch( weaponNum ) {
		//case WP_KNIFE:
		case WP_LUGER:
		case WP_COLT:
		case WP_STEN:
		case WP_SILENCER:
		case WP_CARBINE:
		case WP_KAR98:
		case WP_SILENCED_COLT:
			if( client->sess.skill[SK_LIGHT_WEAPONS] >= 1 )
				client->ps.ammo[BG_FindAmmoForWeapon(weaponNum)] += GetAmmoTableData(weaponNum)->maxclip;
			break;
		case WP_MP40:
		case WP_THOMPSON:
		case WP_PPSH:
		case WP_M97:
			if( (client->sess.skill[SK_FIRST_AID] >= 1 && client->sess.playerType == PC_MEDIC) || client->sess.skill[SK_LIGHT_WEAPONS] >= 1 ) {
				client->ps.ammo[BG_FindAmmoForWeapon(weaponNum)] += GetAmmoTableData(weaponNum)->maxclip;
			}
			break;
		case WP_M7:
		case WP_GPG40:
			if( client->sess.skill[SK_EXPLOSIVES_AND_CONSTRUCTION] >= 1 )
				client->ps.ammo[BG_FindAmmoForWeapon(weaponNum)] += 4;
			break;
		case WP_GRENADE_PINEAPPLE:
		case WP_GRENADE_LAUNCHER:
			switch (client->sess.playerType) {
				case PC_ENGINEER:
					if (client->sess.skill[SK_EXPLOSIVES_AND_CONSTRUCTION] >= 5 && cvars::bg_sk5_eng.ivalue & SK5_ENG_GRENADES)
						client->ps.ammoclip[BG_FindAmmoForWeapon(weaponNum)] += 6;
					else if (client->sess.skill[SK_EXPLOSIVES_AND_CONSTRUCTION] >= 1)
						client->ps.ammoclip[BG_FindAmmoForWeapon(weaponNum)] += 4;
					break;

				case PC_SOLDIER:
					if (client->sess.skill[SK_HEAVY_WEAPONS] >= 5 && cvars::bg_sk5_soldier.ivalue & SK5_SOL_GRENADES)
						client->ps.ammoclip[BG_FindAmmoForWeapon(weaponNum)] += 4;
					break;

				case PC_MEDIC:
					if (client->sess.skill[SK_FIRST_AID] >= 5 && cvars::bg_sk5_medic.ivalue & SK5_MED_GRENADES)
						client->ps.ammoclip[BG_FindAmmoForWeapon(weaponNum)] += 3;
					else if (client->sess.skill[SK_FIRST_AID] >= 1)
						client->ps.ammoclip[BG_FindAmmoForWeapon(weaponNum)] += 1;
					break;

				case PC_FIELDOPS:
					if (client->sess.skill[SK_SIGNALS] >= 5 && cvars::bg_sk5_fdops.ivalue & SK5_FDO_GRENADES)
						client->ps.ammoclip[BG_FindAmmoForWeapon(weaponNum)] += 1;
					break;

				case PC_COVERTOPS:
					if (client->sess.skill[SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS] >= 5 && cvars::bg_sk5_cvops.ivalue & SK5_CVO_GRENADES)
						client->ps.ammoclip[BG_FindAmmoForWeapon(weaponNum)] += 2;
					break;

			}
			break;
		/*case WP_MOBILE_MG42:
		case WP_PANZERFAUST:
		case WP_FLAMETHROWER:
			if( client->sess.skill[SK_HEAVY_WEAPONS] >= 1 )
				client->ps.ammo[BG_FindAmmoForWeapon(weaponNum)] += GetAmmoTableData(weaponNum)->maxclip;
			break;
		case WP_MORTAR:
		case WP_MORTAR_SET:
			if( client->sess.skill[SK_HEAVY_WEAPONS] >= 1 )
				client->ps.ammo[BG_FindAmmoForWeapon(weaponNum)] += 2;
			break;*/
		case WP_MEDIC_SYRINGE:
		case WP_MEDIC_ADRENALINE:
		case WP_ADRENALINE_SHARE:
		case WP_POISON_SYRINGE:
			if( client->sess.skill[SK_FIRST_AID] >= 2 )
 				client->ps.ammoclip[BG_FindAmmoForWeapon(weaponNum)] += 2;
			break;
		case WP_GARAND:
		case WP_K43:
		case WP_FG42:
			if( client->sess.skill[SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS] >= 1 || client->sess.skill[SK_LIGHT_WEAPONS] >= 1 )
				client->ps.ammo[BG_FindAmmoForWeapon(weaponNum)] += GetAmmoTableData(weaponNum)->maxclip;
			break;
		case WP_GARAND_SCOPE:
		case WP_K43_SCOPE:
		case WP_FG42SCOPE:
			if( client->sess.skill[SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS] >= 1 )
				client->ps.ammo[BG_FindAmmoForWeapon(weaponNum)] += GetAmmoTableData(weaponNum)->maxclip;
			break;
		default:
			break;
	}
}

qboolean AddWeaponToPlayer( gclient_t *client, weapon_t weapon, int ammo, int ammoclip, qboolean setcurrent ) {
	if (g_gametype.integer == GT_WOLF_DM) {
		int required = 0;
		switch (weapon) {
		case WP_DYNAMITE: case WP_MEDIC_SYRINGE: case WP_MEDKIT:
		case WP_AMMO: case WP_SMOKE_MARKER: case WP_SMOKE_BOMB:
			return qfalse;
		case WP_PLIERS: required = 256 | 512 | 2048; break;
		case WP_LANDMINE: case WP_LANDMINE_BBETTY: required = 256; break;
		case WP_LANDMINE_PGAS: required = 512; break;
		case WP_POISON_GAS: required = 1024; break;
		case WP_TRIPMINE: required = 2048; break;
		case WP_SATCHEL: case WP_SATCHEL_DET: required = 4096; break;
		case WP_BOMB: case WP_BOMB_ALLIES: required = 8192; break;
		default: break;
		}
		if (required && !(g_DMOptions.integer & required)) return qfalse;
	}
    if ((weapon == WP_BOMB && client->sess.sessionTeam != TEAM_AXIS) ||
        (weapon == WP_BOMB_ALLIES && client->sess.sessionTeam != TEAM_ALLIES)) {
        return qfalse;
    }
	COM_BitSet( client->ps.weapons, weapon );
	client->ps.ammoclip[BG_FindClipForWeapon(weapon)] = ammoclip;
	client->ps.ammo[BG_FindAmmoForWeapon(weapon)] = ammo;
	if( setcurrent )
		client->ps.weapon = weapon;

	// skill handling
	if (!cvars::bg_rifleGrenadeWar.ivalue) AddExtraSpawnAmmo( client, weapon );

	Bot_Event_AddWeapon(client->ps.clientNum, Bot_WeaponGameToBot(weapon));

	return qtrue;
}

void BotSetPOW(int entityNum, qboolean isPOW);

/*
 G_AddClassSpecificTools  //tjw
 This stuff was stripped out of SetWolfSpawnWeapons()  so it can
 be used for class stealing.  It needed cleaning up badly anyway.
 It still does.
 */
void G_AddClassSpecificTools(gclient_t *client) 
{
    // Class/team changes must not retain the other team's bomb.
    COM_BitClear(client->ps.weapons, WP_BOMB);
    COM_BitClear(client->ps.weapons, WP_BOMB_ALLIES);
    client->ps.ammo[WP_BOMB] = client->ps.ammoclip[WP_BOMB] = 0;
    client->ps.ammo[WP_BOMB_ALLIES] = client->ps.ammoclip[WP_BOMB_ALLIES] = 0;
	qboolean add_binocs = qfalse;
	if(client->sess.skill[SK_BATTLE_SENSE] >= 1)
		add_binocs = qtrue;

	switch(client->sess.playerType) {
		case PC_ENGINEER:
			AddWeaponToPlayer( client, WP_DYNAMITE, 0, 1, qfalse );
			AddWeaponToPlayer( client, WP_PLIERS, 0, 1, qfalse );
			AddWeaponToPlayer( client, WP_LANDMINE, GetAmmoTableData(WP_LANDMINE)->defaultStartingAmmo, GetAmmoTableData(WP_LANDMINE)->defaultStartingClip, qfalse );

            if ((cvars::bg_weaponsenable.ivalue & WPEN_MOLOTOV) && client->sess.skill[SK_LIGHT_WEAPONS] >= 2)
			    AddWeaponToPlayer(client, WP_MOLOTOV, GetAmmoTableData(WP_MOLOTOV)->defaultStartingAmmo, GetAmmoTableData(WP_MOLOTOV)->defaultStartingClip, qfalse);

            if ((cvars::bg_weaponsenable.ivalue & WPEN_TRIPMINE) && client->sess.skill[SK_EXPLOSIVES_AND_CONSTRUCTION] >= 3)
                AddWeaponToPlayer(client, WP_TRIPMINE, GetAmmoTableData(WP_TRIPMINE)->defaultStartingAmmo, GetAmmoTableData(WP_TRIPMINE)->defaultStartingClip, qfalse);

			if (client->sess.skill[SK_EXPLOSIVES_AND_CONSTRUCTION] >= 5) {
				if (cvars::bg_sk5_eng.ivalue & SK5_ENG_LM_BBETTY)
					AddWeaponToPlayer(client, WP_LANDMINE_BBETTY, GetAmmoTableData(WP_LANDMINE_BBETTY)->defaultStartingAmmo, GetAmmoTableData(WP_LANDMINE_BBETTY)->defaultStartingClip, qfalse );
				if ((cvars::bg_sk5_eng.ivalue & SK5_ENG_LM_PGAS) || (cvars::bg_weaponsenable.ivalue & WPEN_POISONMINE))
					AddWeaponToPlayer(client, WP_LANDMINE_PGAS, GetAmmoTableData(WP_LANDMINE_PGAS)->defaultStartingAmmo, GetAmmoTableData(WP_LANDMINE_PGAS)->defaultStartingClip, qfalse );
				if (cvars::bg_weapons.ivalue & SBW_ENG_BOMB) {
                    weapon_t bomb = client->sess.sessionTeam == TEAM_AXIS ? WP_BOMB : WP_BOMB_ALLIES;
                    AddWeaponToPlayer(client, bomb, GetAmmoTableData(bomb)->defaultStartingAmmo, GetAmmoTableData(bomb)->defaultStartingClip, qfalse);
                }
			}
			break;
		case PC_COVERTOPS:
			add_binocs = qtrue;

			// SniperWar hijacking
			if (cvars::bg_sniperWar.ivalue)
				break;

			AddWeaponToPlayer(client, WP_SMOKE_BOMB, GetAmmoTableData(WP_SMOKE_BOMB)->defaultStartingAmmo, GetAmmoTableData(WP_SMOKE_BOMB)->defaultStartingClip, qfalse);
			// See if we already have a satchel charge placed 
			// this needs to be here for class stealing
			if( G_FindSatchel( &g_entities[client->ps.clientNum] ) ) {
				AddWeaponToPlayer( client, WP_SATCHEL, 0, 0, qfalse );
				AddWeaponToPlayer( client, WP_SATCHEL_DET, 0, 1, qfalse );
			} else {
				AddWeaponToPlayer( client, WP_SATCHEL, 0, 1, qfalse );
				AddWeaponToPlayer( client, WP_SATCHEL_DET, 0, 0, qfalse );
			}

			if (client->sess.skill[SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS] >= 5) {
                if ((cvars::bg_sk5_cvops.ivalue & SK5_CVO_POISON) || (cvars::bg_weaponsenable.ivalue & WPEN_POISONGAS)) {
				    AddWeaponToPlayer(client, WP_POISON_GAS, GetAmmoTableData(WP_POISON_GAS)->defaultStartingAmmo, GetAmmoTableData(WP_POISON_GAS)->defaultStartingClip, qfalse);
                }
			}
			break;
		case PC_FIELDOPS:
			add_binocs = qtrue;
			if ( client->sess.skill[SK_BATTLE_SENSE] < 1 && (cvars::bg_weapons.ivalue & SBW_FOPS))
				add_binocs = qfalse;

			AddWeaponToPlayer(client, WP_AMMO, 0, 1, qfalse);
			AddWeaponToPlayer( client, WP_SMOKE_MARKER, GetAmmoTableData(WP_SMOKE_MARKER)->defaultStartingAmmo, GetAmmoTableData(WP_SMOKE_MARKER)->defaultStartingClip, qfalse);

            if ((cvars::bg_weaponsenable.ivalue & WPEN_MOLOTOV) && client->sess.skill[SK_LIGHT_WEAPONS] >= 2)
			    AddWeaponToPlayer(client, WP_MOLOTOV, GetAmmoTableData(WP_MOLOTOV)->defaultStartingAmmo, GetAmmoTableData(WP_MOLOTOV)->defaultStartingClip, qfalse);
			break;
		case PC_MEDIC:
			AddWeaponToPlayer(client, WP_MEDIC_SYRINGE, GetAmmoTableData(WP_MEDIC_SYRINGE)->defaultStartingAmmo, GetAmmoTableData(WP_MEDIC_SYRINGE)->defaultStartingClip, qfalse);
			AddWeaponToPlayer(client, WP_MEDKIT, GetAmmoTableData(WP_MEDKIT)->defaultStartingAmmo, GetAmmoTableData(WP_MEDKIT)->defaultStartingClip, qfalse);
			break;
		case PC_SOLDIER:
			if (client->sess.skill[SK_HEAVY_WEAPONS] >= 5) {
                if (cvars::bg_sk5_soldier.ivalue & SK5_SOL_POISON) {
				    AddWeaponToPlayer(client, WP_POISON_GAS, GetAmmoTableData(WP_POISON_GAS)->defaultStartingAmmo, GetAmmoTableData(WP_POISON_GAS)->defaultStartingClip, qfalse);
                }
			}

            if ((cvars::bg_weaponsenable.ivalue & WPEN_MOLOTOV) && client->sess.skill[SK_LIGHT_WEAPONS] >= 2)
			    AddWeaponToPlayer(client, WP_MOLOTOV, GetAmmoTableData(WP_MOLOTOV)->defaultStartingAmmo, GetAmmoTableData(WP_MOLOTOV)->defaultStartingClip, qfalse);
			break;
	}

    // Binoculars
	if (add_binocs) {
		if(AddWeaponToPlayer(client, WP_BINOCULARS, 1, 0, qfalse)) {
			client->ps.stats[STAT_KEYS] |= ( 1 << INV_BINOCS );
		}
	}

	// Adrenaline
    if (!(cvars::bg_weapons.ivalue & SBW_NOADRENALINE) &&
        client->sess.skill[SK_FIRST_AID] >= 4)
    {
        if (client->sess.playerType == PC_MEDIC || (cvars::bg_skills.ivalue & SBS_MEDI)) {
            AddWeaponToPlayer(
                client,
                WP_MEDIC_ADRENALINE,
                GetAmmoTableData( WP_MEDIC_ADRENALINE )->defaultStartingAmmo,
                GetAmmoTableData( WP_MEDIC_ADRENALINE )->defaultStartingClip,
                qfalse );
        }

        if (client->sess.playerType == PC_MEDIC && g_medics.integer & MEDIC_SHAREADRENALINE) {
            AddWeaponToPlayer(
                client,
                WP_ADRENALINE_SHARE,
                GetAmmoTableData( WP_ADRENALINE_SHARE )->defaultStartingAmmo,
                GetAmmoTableData( WP_ADRENALINE_SHARE )->defaultStartingClip,
                qfalse );
		}
    }

    // Poison Syringes
    if (cvars::bg_poisonSyringes.ivalue) {
        AddWeaponToPlayer(
            client,
            WP_POISON_SYRINGE,
            GetAmmoTableData( WP_POISON_SYRINGE )->defaultStartingAmmo,
            GetAmmoTableData( WP_POISON_SYRINGE )->defaultStartingClip,
            qfalse );
    }
}

static bool G_IsPrimaryWeapon(int classnum, team_t teamnum, weapon_t weapnum) {

	if (classnum != PC_COVERTOPS) {
		switch (weapnum) {
		case WP_MP40:
			return (teamnum == TEAM_AXIS);
		case WP_THOMPSON:
			return (teamnum == TEAM_ALLIES);
		case WP_PPSH:
			return true;
		default:
			break;
		}
	}

    switch (classnum) {
    case PC_SOLDIER:
        switch (weapnum) {
        case WP_PANZERFAUST:
        case WP_MORTAR:
        case WP_MOBILE_MG42:
        case WP_FLAMETHROWER:
        case WP_M97:
            return true;
        default:
            return false;
        }
    case PC_MEDIC:
        switch (weapnum) {
        case WP_M97:
            return true;
        // SBW_ENGI - Allow Medics to pick Sten (both teams)
        case WP_STEN:
            return (cvars::bg_weapons.ivalue & SBW_ENGI) != 0;
        default:
            return false;
        }
    case PC_FIELDOPS:
        switch (weapnum) {
        case WP_M97:
            return true;
        default:
            return false;
        }
    case PC_COVERTOPS:
        switch (weapnum) {
        case WP_STEN:
        case WP_FG42:
            return true;
        case WP_GARAND:
            return (teamnum == TEAM_ALLIES);
        case WP_K43:
            return (teamnum == TEAM_AXIS);
        default:
            return false;
        }
    case PC_ENGINEER:
        switch (weapnum) {
        case WP_M97:
            return true;
        case WP_CARBINE:
            return (teamnum == TEAM_ALLIES);
        case WP_KAR98:
            return (teamnum == TEAM_AXIS);
        // SBW_ENGI - Allow Engineers to pick Sten (both teams)
        case WP_STEN:
            return (cvars::bg_weapons.ivalue & SBW_ENGI) != 0;
        default:
            return false;
        }
    }

    // Something went really bad if they got here :)
    return false;
}

static weapon_t G_DefaultSecondaryWeapon(gclient_t* client) {
    int classnum = client->sess.playerType;
    team_t teamnum = client->sess.sessionTeam;

    if (classnum == PC_COVERTOPS) {
        if (client->sess.skill[SK_LIGHT_WEAPONS] >= 4) {
            return (teamnum == TEAM_AXIS) ? WP_AKIMBO_SILENCEDLUGER : WP_AKIMBO_SILENCEDCOLT;
        }
        return (teamnum == TEAM_AXIS) ? WP_SILENCER : WP_SILENCED_COLT;
    }

    if (client->sess.skill[SK_LIGHT_WEAPONS] >= 4) {
        return (teamnum == TEAM_AXIS) ? WP_AKIMBO_LUGER : WP_AKIMBO_COLT;
    }
    return (teamnum == TEAM_AXIS) ? WP_LUGER : WP_COLT;
}

static bool G_IsSecondaryWeapon(gclient_t* client, weapon_t weapnum) {
    int classnum = client->sess.playerType;
    team_t teamnum = client->sess.sessionTeam;

    // Soldier is somewhat special because it offers more than pistols
    if (classnum == PC_SOLDIER) {
        if (weapnum == WP_M97)
            return (client->sess.skill[SK_HEAVY_WEAPONS] >= 4);
        if (weapnum == WP_MP40)
            return (teamnum == TEAM_AXIS && client->sess.skill[SK_HEAVY_WEAPONS] >= 4);
        if (weapnum == WP_THOMPSON)
            return (teamnum == TEAM_ALLIES && client->sess.skill[SK_HEAVY_WEAPONS] >= 4);
    }

    if (classnum == PC_COVERTOPS) {
        // Allied weapons
        if (weapnum == WP_SILENCED_COLT) {
            // If player has akimbo skill, reject single pistol so default gives akimbo
            return (teamnum == TEAM_ALLIES && client->sess.skill[SK_LIGHT_WEAPONS] < 4);
        }
        else if (weapnum == WP_AKIMBO_SILENCEDCOLT) {
            return (client->sess.skill[SK_LIGHT_WEAPONS] >= 4 && teamnum == TEAM_ALLIES);
        }

        // Axis weapons
        if (weapnum == WP_SILENCER) {
            // If player has akimbo skill, reject single pistol so default gives akimbo
            return (teamnum == TEAM_AXIS && client->sess.skill[SK_LIGHT_WEAPONS] < 4);
        }
        else if (weapnum == WP_AKIMBO_SILENCEDLUGER) {
            return (client->sess.skill[SK_LIGHT_WEAPONS] >= 4 && teamnum == TEAM_AXIS);
        }
    } else {
        // Allied weapons
        if (weapnum == WP_COLT) {
            // If player has akimbo skill, reject single pistol so default gives akimbo
            return (teamnum == TEAM_ALLIES && client->sess.skill[SK_LIGHT_WEAPONS] < 4);
        }
        else if (weapnum == WP_AKIMBO_COLT) {
            return (client->sess.skill[SK_LIGHT_WEAPONS] >= 4 && teamnum == TEAM_ALLIES);
        }

        // Axis weapons
        if (weapnum == WP_LUGER) {
            // If player has akimbo skill, reject single pistol so default gives akimbo
            return (teamnum == TEAM_AXIS && client->sess.skill[SK_LIGHT_WEAPONS] < 4);
        }
        else if (weapnum == WP_AKIMBO_LUGER) {
            return (client->sess.skill[SK_LIGHT_WEAPONS] >= 4 && teamnum == TEAM_AXIS);
        }
    }

    return false;
}

qboolean _SetSoldierSpawnWeapons(gclient_t *client) 
{
    // Should be on a team
    if (client->sess.sessionTeam != TEAM_AXIS && client->sess.sessionTeam != TEAM_ALLIES)
        return qfalse;

    // Get Primary weapon
    weapon_t w = (weapon_t)client->sess.latchPlayerWeapon;

    // Make sure the class can use it
    if (!G_IsPrimaryWeapon(client->sess.playerType, client->sess.sessionTeam, w)) {
        w = (client->sess.sessionTeam == TEAM_AXIS) ? WP_MP40 : WP_THOMPSON;
    }

	// Jaybird - override weapon select in panzerwar
	if( cvars::bg_panzerWar.ivalue ) {
		w = WP_PANZERFAUST;
	}

    // Add the primary weapon
	AddWeaponToPlayer(client, w, GetAmmoTableData(w)->defaultStartingAmmo, GetAmmoTableData(w)->defaultStartingClip, qtrue);

    // Handle secondaries
	if( w == WP_MOBILE_MG42 ) {
		AddWeaponToPlayer(client, WP_MOBILE_MG42_SET, GetAmmoTableData(WP_MOBILE_MG42_SET)->defaultStartingAmmo, GetAmmoTableData(WP_MOBILE_MG42_SET)->defaultStartingClip, qfalse);
	}
	else if( w == WP_MORTAR ) {
		AddWeaponToPlayer(client, WP_MORTAR_SET, GetAmmoTableData(WP_MORTAR_SET)->defaultStartingAmmo, GetAmmoTableData(WP_MORTAR_SET)->defaultStartingClip, qfalse);
	}

    // g_dualSMG: Give SMGs if enabled
    if (g_dualSMG.integer & DUALSMG_ENABLE) {
        if (w == WP_MP40 || w == WP_THOMPSON) {
            // Primary is an SMG, give the other one
            weapon_t otherSMG = (w == WP_MP40) ? WP_THOMPSON : WP_MP40;
            AddWeaponToPlayer(client, otherSMG, GetAmmoTableData(otherSMG)->defaultStartingAmmo, GetAmmoTableData(otherSMG)->defaultStartingClip, qfalse);
        } else {
            // Primary is a heavy weapon, give team SMG as secondary
            weapon_t teamSMG = (client->sess.sessionTeam == TEAM_AXIS) ? WP_MP40 : WP_THOMPSON;
            AddWeaponToPlayer(client, teamSMG, GetAmmoTableData(teamSMG)->defaultStartingAmmo, GetAmmoTableData(teamSMG)->defaultStartingClip, qfalse);
        }
    }

    // Get secondary weapon if not panzerwar
    if (!cvars::bg_panzerWar.ivalue) {
        weapon_t w2 = (weapon_t)client->sess.latchPlayerWeapon2;

        // Make sure they can use it
        if (!G_IsSecondaryWeapon(client, w2)) {
            w2 = G_DefaultSecondaryWeapon(client);
        }

        // Add ammo for akimbos
	    if(w2 == WP_AKIMBO_LUGER || w2 == WP_AKIMBO_COLT) {
		    client->ps.ammoclip[BG_FindClipForWeapon((weapon_t)BG_AkimboSidearm(w2))] = GetAmmoTableData(w2)->defaultStartingClip;
	    }

        // Add secondary weapon
	    AddWeaponToPlayer(client, w2, GetAmmoTableData(w2)->defaultStartingAmmo, GetAmmoTableData(w2)->defaultStartingClip, qfalse);
    }

    // Grenades
	if( client->sess.sessionTeam == TEAM_AXIS ) {
		// Panzerwar get 100 grenades
		if( cvars::bg_panzerWar.ivalue )
            AddWeaponToPlayer( client, WP_GRENADE_LAUNCHER, 0, 100, qfalse );
		else
            AddWeaponToPlayer( client, WP_GRENADE_LAUNCHER, 0, 4, qfalse );
 	}
	else if( client->sess.sessionTeam == TEAM_ALLIES ) {
		// Panzerwar get 100 grenades
		if( cvars::bg_panzerWar.ivalue )
			AddWeaponToPlayer( client, WP_GRENADE_PINEAPPLE, 0, 100, qfalse );
		else
			AddWeaponToPlayer( client, WP_GRENADE_PINEAPPLE, 0, 4, qfalse );
	}

	return qtrue;
}

qboolean _SetMedicSpawnWeapons(gclient_t *client) 
{
    // Should be on a team
    if (client->sess.sessionTeam != TEAM_AXIS && client->sess.sessionTeam != TEAM_ALLIES)
        return qfalse;

    // Get Primary weapon
    weapon_t w = (weapon_t)client->sess.latchPlayerWeapon;

    // Make sure the class can use it
    if (!G_IsPrimaryWeapon(client->sess.playerType, client->sess.sessionTeam, w)) {
        w = (client->sess.sessionTeam == TEAM_AXIS) ? WP_MP40 : WP_THOMPSON;
    }

    // Add the primary weapon
	AddWeaponToPlayer(client, w, 0, GetAmmoTableData(w)->defaultStartingClip, qtrue);

    // g_dualSMG: Give SMGs if enabled
    if (g_dualSMG.integer & DUALSMG_ENABLE) {
        if (w == WP_MP40 || w == WP_THOMPSON) {
            // Primary is an SMG, give the other one
            weapon_t otherSMG = (w == WP_MP40) ? WP_THOMPSON : WP_MP40;
            AddWeaponToPlayer(client, otherSMG, 0, GetAmmoTableData(otherSMG)->defaultStartingClip, qfalse);
        } else {
            // Primary is not an SMG, give team SMG as secondary
            weapon_t teamSMG = (client->sess.sessionTeam == TEAM_AXIS) ? WP_MP40 : WP_THOMPSON;
            AddWeaponToPlayer(client, teamSMG, 0, GetAmmoTableData(teamSMG)->defaultStartingClip, qfalse);
        }
    }

    // Give another clip for M97
	if (w == WP_M97)
		client->ps.ammo[BG_FindClipForWeapon(WP_M97)] += GetAmmoTableData(w)->maxclip;
    // Get secondary weapon
    weapon_t w2 = (weapon_t)client->sess.latchPlayerWeapon2;

    // Make sure they can use it
    if (!G_IsSecondaryWeapon(client, w2)) {
        w2 = G_DefaultSecondaryWeapon(client);
    }

    // Add ammo for akimbos
	if(w2 == WP_AKIMBO_LUGER || w2 == WP_AKIMBO_COLT) {
		client->ps.ammoclip[BG_FindClipForWeapon((weapon_t)BG_AkimboSidearm(w2))] = GetAmmoTableData(w2)->defaultStartingClip;
	}

    // Add secondary weapon
	AddWeaponToPlayer(client, w2, GetAmmoTableData(w2)->defaultStartingAmmo, GetAmmoTableData(w2)->defaultStartingClip, qfalse);

    // Grenades
	if(client->sess.sessionTeam == TEAM_AXIS) {
		AddWeaponToPlayer(client, WP_GRENADE_LAUNCHER, 0, 1, qfalse);
	}
	else if(client->sess.sessionTeam == TEAM_ALLIES) {
		AddWeaponToPlayer(client, WP_GRENADE_PINEAPPLE, 0, 1, qfalse);
	}

	return qtrue;
}

qboolean _SetEngineerSpawnWeapons(gclient_t *client) 
{
    // Should be on a team
    if (client->sess.sessionTeam != TEAM_AXIS && client->sess.sessionTeam != TEAM_ALLIES)
        return qfalse;

    // Get Primary weapon
    weapon_t w = (weapon_t)client->sess.latchPlayerWeapon;

    // Make sure the class can use it
    if (!G_IsPrimaryWeapon(client->sess.playerType, client->sess.sessionTeam, w)) {
        w = (client->sess.sessionTeam == TEAM_AXIS) ? WP_MP40 : WP_THOMPSON;
    }

    // Add the primary weapon
	AddWeaponToPlayer(client, w, GetAmmoTableData(w)->defaultStartingAmmo, GetAmmoTableData(w)->defaultStartingClip, qtrue);

    // g_dualSMG: Give SMGs if enabled
    if (g_dualSMG.integer & DUALSMG_ENABLE) {
        if (w == WP_MP40 || w == WP_THOMPSON) {
            // Primary is an SMG, give the other one
            weapon_t otherSMG = (w == WP_MP40) ? WP_THOMPSON : WP_MP40;
            AddWeaponToPlayer(client, otherSMG, GetAmmoTableData(otherSMG)->defaultStartingAmmo, GetAmmoTableData(otherSMG)->defaultStartingClip, qfalse);
        } else {
            // Primary is not an SMG, give team SMG as secondary
            weapon_t teamSMG = (client->sess.sessionTeam == TEAM_AXIS) ? WP_MP40 : WP_THOMPSON;
            AddWeaponToPlayer(client, teamSMG, GetAmmoTableData(teamSMG)->defaultStartingAmmo, GetAmmoTableData(teamSMG)->defaultStartingClip, qfalse);
        }
    }

    // Add secondaries
	if(w == WP_KAR98) {
		AddWeaponToPlayer(client, WP_GPG40, GetAmmoTableData(WP_GPG40)->defaultStartingAmmo, GetAmmoTableData(WP_GPG40)->defaultStartingClip, qfalse);
	}
	else if(w == WP_CARBINE) {
		AddWeaponToPlayer(client, WP_M7, GetAmmoTableData(WP_M7)->defaultStartingAmmo, GetAmmoTableData(WP_M7)->defaultStartingClip, qfalse);
	}

    // Get secondary weapon
    weapon_t w2 = (weapon_t)client->sess.latchPlayerWeapon2;

    // Make sure they can use it
    if (!G_IsSecondaryWeapon(client, w2)) {
        w2 = G_DefaultSecondaryWeapon(client);
    }

    // Add ammo for akimbos
	if(w2 == WP_AKIMBO_LUGER || w2 == WP_AKIMBO_COLT) {
		client->ps.ammoclip[BG_FindClipForWeapon((weapon_t)BG_AkimboSidearm(w2))] = GetAmmoTableData(w2)->defaultStartingClip;
	}

    // Add secondary weapon
	AddWeaponToPlayer(client, w2, GetAmmoTableData(w2)->defaultStartingAmmo, GetAmmoTableData(w2)->defaultStartingClip, qfalse);

    // Grenades
	if(client->sess.sessionTeam == TEAM_AXIS) {
		AddWeaponToPlayer(client, WP_GRENADE_LAUNCHER, 0, 4, qfalse);
	}
	else if(client->sess.sessionTeam == TEAM_ALLIES) {
		AddWeaponToPlayer(client, WP_GRENADE_PINEAPPLE, 0, 4, qfalse);
	}

	return qtrue;
}

qboolean _SetFieldOpSpawnWeapons(gclient_t *client) 
{
    // Should be on a team
    if (client->sess.sessionTeam != TEAM_AXIS && client->sess.sessionTeam != TEAM_ALLIES)
        return qfalse;

    // Get Primary weapon
    weapon_t w = (weapon_t)client->sess.latchPlayerWeapon;

    // Make sure the class can use it
    if (!G_IsPrimaryWeapon(client->sess.playerType, client->sess.sessionTeam, w)) {
        w = (client->sess.sessionTeam == TEAM_AXIS) ? WP_MP40 : WP_THOMPSON;
    }

    // Add the primary weapon
	AddWeaponToPlayer(client, w, GetAmmoTableData(w)->defaultStartingAmmo, GetAmmoTableData(w)->defaultStartingClip, qtrue);

    // g_dualSMG: Give SMGs if enabled
    if (g_dualSMG.integer & DUALSMG_ENABLE) {
        if (w == WP_MP40 || w == WP_THOMPSON) {
            // Primary is an SMG, give the other one
            weapon_t otherSMG = (w == WP_MP40) ? WP_THOMPSON : WP_MP40;
            AddWeaponToPlayer(client, otherSMG, GetAmmoTableData(otherSMG)->defaultStartingAmmo, GetAmmoTableData(otherSMG)->defaultStartingClip, qfalse);
        } else {
            // Primary is not an SMG, give team SMG as secondary
            weapon_t teamSMG = (client->sess.sessionTeam == TEAM_AXIS) ? WP_MP40 : WP_THOMPSON;
            AddWeaponToPlayer(client, teamSMG, GetAmmoTableData(teamSMG)->defaultStartingAmmo, GetAmmoTableData(teamSMG)->defaultStartingClip, qfalse);
        }
    }

    // Get secondary weapon
    weapon_t w2 = (weapon_t)client->sess.latchPlayerWeapon2;

    // Make sure they can use it
    if (!G_IsSecondaryWeapon(client, w2)) {
        w2 = G_DefaultSecondaryWeapon(client);
    }

    // Add ammo for akimbos
	if(w2 == WP_AKIMBO_LUGER || w2 == WP_AKIMBO_COLT) {
		client->ps.ammoclip[BG_FindClipForWeapon((weapon_t)BG_AkimboSidearm(w2))] = GetAmmoTableData(w2)->defaultStartingClip;
	}

    // Add secondary weapon
	AddWeaponToPlayer(client, w2, GetAmmoTableData(w2)->defaultStartingAmmo, GetAmmoTableData(w2)->defaultStartingClip, qfalse);

    // Grenades
	if(client->sess.sessionTeam == TEAM_AXIS) {
		AddWeaponToPlayer(client, WP_GRENADE_LAUNCHER, 0, 1, qfalse);
	}
	else if(client->sess.sessionTeam == TEAM_ALLIES) {
		AddWeaponToPlayer(client, WP_GRENADE_PINEAPPLE, 0, 1, qfalse);
	}

	return qtrue;
}

qboolean _SetCovertSpawnWeapons(gclient_t *client) 
{
    // Should be on a team
    if (client->sess.sessionTeam != TEAM_AXIS && client->sess.sessionTeam != TEAM_ALLIES)
        return qfalse;

    // Get Primary weapon
    weapon_t w = (weapon_t)client->sess.latchPlayerWeapon;

    // Make sure the class can use it
    if (!G_IsPrimaryWeapon(client->sess.playerType, client->sess.sessionTeam, w)) {
        w = WP_STEN;
    }

    // Add the primary weapon
    if (cvars::bg_sniperWar.ivalue) {
        if (client->sess.sessionTeam == TEAM_AXIS) {
            w = WP_K43;
        } else {
            w = WP_GARAND;
        }
        AddWeaponToPlayer(client, w, 400, GetAmmoTableData(w)->defaultStartingClip, qtrue);
    } else {
		AddWeaponToPlayer(client, w, GetAmmoTableData(w)->defaultStartingAmmo, GetAmmoTableData(w)->defaultStartingClip, qtrue);
    }
	
    // Add secondaries
	if (w == WP_K43) {
        if (cvars::bg_sniperWar.ivalue) {
            AddWeaponToPlayer(client, WP_K43_SCOPE, 400, GetAmmoTableData(WP_K43_SCOPE)->defaultStartingClip, qfalse);
        } else {
            AddWeaponToPlayer(client, WP_K43_SCOPE, GetAmmoTableData(WP_K43_SCOPE)->defaultStartingAmmo, GetAmmoTableData(WP_K43_SCOPE)->defaultStartingClip, qfalse);
        }
    }
	else if(w == WP_GARAND) {
        if (cvars::bg_sniperWar.ivalue) {
            AddWeaponToPlayer(client, WP_GARAND_SCOPE, 400, GetAmmoTableData(WP_GARAND_SCOPE)->defaultStartingClip, qfalse);
        } else {
            AddWeaponToPlayer(client, WP_GARAND_SCOPE, GetAmmoTableData(WP_GARAND_SCOPE)->defaultStartingAmmo, GetAmmoTableData(WP_GARAND_SCOPE)->defaultStartingClip, qfalse);
        }
	}
	else if(w == WP_FG42) {
        AddWeaponToPlayer(client, WP_FG42SCOPE, GetAmmoTableData(WP_FG42SCOPE)->defaultStartingAmmo, GetAmmoTableData(WP_FG42SCOPE)->defaultStartingClip, qfalse);
    }

	// For sniperwar, we're done
	if (cvars::bg_sniperWar.ivalue)
		return qtrue;

    // Get secondary weapon
    weapon_t w2 = (weapon_t)client->sess.latchPlayerWeapon2;
    weapon_t w3 = WP_NONE;

        // Make sure they can use it
    if (!G_IsSecondaryWeapon(client, w2)) {
        w2 = G_DefaultSecondaryWeapon(client);
        if (!BG_IsAkimboWeapon(w2))
            w3 = (client->sess.sessionTeam == TEAM_AXIS) ? WP_LUGER : WP_COLT;
    }


    // Add ammo for akimbos
	if(BG_IsAkimboWeapon(w2)) {
		client->ps.ammoclip[BG_FindClipForWeapon((weapon_t)BG_AkimboSidearm(w2))] = GetAmmoTableData(w2)->defaultStartingClip;
    } else {
        w3 = (client->sess.sessionTeam == TEAM_AXIS) ? WP_LUGER : WP_COLT;
    }

    // Add secondary weapon
	AddWeaponToPlayer(client, w2, GetAmmoTableData(w2)->defaultStartingAmmo, GetAmmoTableData(w2)->defaultStartingClip, qfalse);
    if (w3 != WP_NONE)
	    AddWeaponToPlayer(client, w3, GetAmmoTableData(w2)->defaultStartingAmmo, GetAmmoTableData(w2)->defaultStartingClip, qfalse);

    // Covert Ops have a silence sidearm
	client->pmext.silencedSideArm = 1;

    // Grenades
    if(client->sess.sessionTeam== TEAM_AXIS) {
		AddWeaponToPlayer(client, WP_GRENADE_LAUNCHER, 0, 2, qfalse);
	}
	else if(client->sess.sessionTeam == TEAM_ALLIES) {
		AddWeaponToPlayer(client, WP_GRENADE_PINEAPPLE, 0, 2, qfalse);
	}

    return qtrue;
}

/*
===========
SetWolfSpawnWeapons
===========
*/
void SetWolfSpawnWeapons( gclient_t *client ) 
{
	int		pc = client->sess.playerType;
	//qboolean	isPOW = (g_entities[client->ps.clientNum].r.svFlags & SVF_POW) ? qtrue : qfalse;

	if ( client->sess.sessionTeam == TEAM_SPECTATOR ) 
		return;

	Bot_Event_ResetWeapons(client->ps.clientNum);

	// Reset special weapon time
	// Modified to support g_slashKill
	if (client->pers.slashKillTime && g_slashKill.integer == KILL_NOBAR)
		client->ps.classWeaponTime = level.time;
	else if (client->pers.slashKillTime && g_slashKill.integer == KILL_HALFBAR) {
		switch(client->sess.playerType) {
			case PC_MEDIC:
                client->ps.classWeaponTime = level.time - (level.medicChargeTime[client->sess.sessionTeam-1] / 2);
				break;
			case PC_ENGINEER:
                client->ps.classWeaponTime = level.time - (level.engineerChargeTime[client->sess.sessionTeam-1] / 2);
				break;
			case PC_FIELDOPS:
                client->ps.classWeaponTime = level.time - (level.lieutenantChargeTime[client->sess.sessionTeam-1] / 2);
				break;
			case PC_COVERTOPS:
                client->ps.classWeaponTime = level.time - (level.covertopsChargeTime[client->sess.sessionTeam-1] / 2);
				break;
			default:
				client->ps.classWeaponTime = level.time - (level.soldierChargeTime[client->sess.sessionTeam-1] / 2);
		}
	}
	else if (client->pers.slashKillTime && g_slashKill.integer == KILL_SAMEBAR)
		client->ps.classWeaponTime = client->pers.slashKillTime;
	else
		client->ps.classWeaponTime = -999999;
		
	// Reset slashKillTime
	client->pers.slashKillTime = 0;

	// Communicate it to cgame
	client->ps.stats[STAT_PLAYER_CLASS] = pc;

	// Abuse teamNum to store player class as well (can't see stats 
	// for all clients in cgame)
	client->ps.teamNum = pc;

	// JPW NERVE -- zero out all ammo counts
	memset(client->ps.ammo, 0, MAX_WEAPONS * sizeof(int));

	// All players start with a knife (not OR-ing so that it clears 
	// previous weapons)
	client->ps.weapons[0] = 0;
	client->ps.weapons[1] = 0;

	// Jaybird - throwing knives
	AddWeaponToPlayer( client, WP_KNIFE, GetAmmoTableData(WP_KNIFE)->defaultStartingAmmo, GetAmmoTableData(WP_KNIFE)->defaultStartingClip, qtrue );

	client->ps.weaponstate = WEAPON_READY;

    if (cvars::bg_rifleGrenadeWar.ivalue) {
        const weapon_t rifle = BG_RifleWarWeapon(client->sess.sessionTeam, false);
        const weapon_t launcher = BG_RifleWarWeapon(client->sess.sessionTeam, true);
        AddWeaponToPlayer(client, rifle, 500, 10, qtrue);
        AddWeaponToPlayer(client, launcher, 500, GetAmmoTableData(launcher)->defaultStartingClip, qfalse);
        return;
    }
    if (cvars::bg_sniperWar.ivalue && g_sniperWarOptions.integer >= 0) {
        const int options = g_sniperWarOptions.integer;
        const bool axis = client->sess.sessionTeam == TEAM_AXIS;
        if (options & 1) {
            AddWeaponToPlayer(client, WP_BINOCULARS, 1, 0, qfalse);
            client->ps.stats[STAT_KEYS] |= 1 << INV_BINOCS;
        }
        if ((options & 4) && !axis) AddWeaponToPlayer(client, WP_K43_SCOPE, 0, 0, qfalse);
        AddWeaponToPlayer(client, axis ? WP_K43 : WP_GARAND, 500, 10, qtrue);
        AddWeaponToPlayer(client, axis ? WP_K43_SCOPE : WP_GARAND_SCOPE, 500, 10, qfalse);
        return;
    }
	if( g_knifeonly.integer ) {
		switch(pc) {
		case PC_MEDIC:
			AddWeaponToPlayer( client, WP_MEDIC_SYRINGE, 0, 20, qfalse );
			if( !(cvars::bg_weapons.ivalue & SBW_NOADRENALINE) && client->sess.skill[SK_FIRST_AID] >= 4 ) {
				AddWeaponToPlayer( client, WP_MEDIC_ADRENALINE, 0, 10, qfalse );
 			}
			break;
		case PC_ENGINEER:
			AddWeaponToPlayer( client, WP_DYNAMITE, 0, 1, qfalse );
			AddWeaponToPlayer( client, WP_PLIERS, 0, 1, qfalse );
			break;
 		}
		return;
	}
	switch( pc ) {
		case PC_SOLDIER:
			_SetSoldierSpawnWeapons( client );
			break;
		case PC_MEDIC:
			_SetMedicSpawnWeapons( client );
			break;
		case PC_ENGINEER:
			_SetEngineerSpawnWeapons( client );
			break;
		case PC_FIELDOPS:
			_SetFieldOpSpawnWeapons( client );
			break;
		case PC_COVERTOPS:
			_SetCovertSpawnWeapons( client );
			break;
 	}

	G_AddClassSpecificTools( client );
 }

 int G_CountTeamMedics( team_t team, qboolean alivecheck ) {
	int numMedics = 0;
	int i, j;

	for( i = 0; i < level.numConnectedClients; i++ ) {
		j = level.sortedClients[i];

		if( level.clients[j].sess.sessionTeam != team ) {
			continue;
		}

		if( level.clients[j].sess.playerType != PC_MEDIC ) {
			continue;
		}

		if( alivecheck ) {
			if( g_entities[j].health <= 0 ) {
				continue;
			}

			if( level.clients[j].ps.pm_type == PM_DEAD || level.clients[j].ps.pm_flags & PMF_LIMBO ) {
				continue;
			}
		}

		numMedics++;
	}

	return numMedics;
}

//
// AddMedicTeamBonus
//
void AddMedicTeamBonus( gclient_t *client ) {
	int numMedics = G_CountTeamMedics( client->sess.sessionTeam, qfalse );

	// compute health mod
	client->pers.maxHealth = 100 + 10 * numMedics;

	if( client->pers.maxHealth > 125 ) {
		client->pers.maxHealth = 125;
	}

	if( client->sess.skill[SK_BATTLE_SENSE] >= 3 ) {
		client->pers.maxHealth += 15;
	}

	// g_classesMaxHP override: "Soldier Medic Engineer FieldOps CovertOps"
	if ( g_classesMaxHP.string[0] ) {
		int classHP[NUM_PLAYER_CLASSES] = {0};
		int numScanned = sscanf( g_classesMaxHP.string, "%i %i %i %i %i",
			&classHP[PC_SOLDIER],
			&classHP[PC_MEDIC],
			&classHP[PC_ENGINEER],
			&classHP[PC_FIELDOPS],
			&classHP[PC_COVERTOPS] );

		if ( numScanned == NUM_PLAYER_CLASSES
		     && client->sess.playerType >= 0
		     && client->sess.playerType < NUM_PLAYER_CLASSES
		     && classHP[client->sess.playerType] > 0 )
		{
			client->pers.maxHealth = classHP[client->sess.playerType];
		}
	}

	client->ps.stats[STAT_MAX_HEALTH] = client->pers.maxHealth;
}

// Info_Validate rejects missing and empty names. Return true when a nonempty
// name needs the fallback because it contains no visible characters.
static bool ClientCleanName( const char *in, char *out, int outSize )
{
	int		len;
	bool	hasVisibleChar = false;
	char	ch;
	char	*p;
	int		spaces;

	//save room for trailing null byte
	outSize--;

	len = 0;
	p = out;
	*p = 0;
	spaces = 0;

	while( 1 ) {
		ch = *in++;
		if( !ch ) {
			break;
		}

		// don't allow leading spaces
		if( !*p && ch == ' ' ) {
			continue;
		}

		// check colors
		if( ch == Q_COLOR_ESCAPE ) {
			// solo trailing carat is not a color prefix
			if( !*in ) {
				break;
			}

			// don't allow black in a name, period
/*			if( ColorIndex(*in) == 0 ) {
				in++;
				continue;
			}
*/
			// make sure room in dest for both chars
			if( len > outSize - 2 ) {
				break;
			}

			*out++ = ch;
			*out++ = *in++;
			len += 2;
			continue;
		}

		// don't allow too many consecutive spaces
		if( ch == ' ' ) {
			spaces++;
			if( spaces > 3 ) {
				continue;
			}
		}
		else {
			spaces = 0;
		}

		if( len > outSize - 1 ) {
			break;
		}

		*out++ = ch;
		if ( ch != ' ' && Q_isprint( ch ) ) {
			hasVisibleChar = true;
		}
		len++;
	}
	*out = 0;

	if ( !hasVisibleChar ) {
		Q_strncpyz( p, "UnnamedPlayer", outSize + 1 );
	}
	return !hasVisibleChar;
}

void G_StartPlayerAppropriateSound(gentity_t *ent, char *soundType) {
}

static const char namePenaltyReason[] = "Please choose a name without prohibited words.";

/*
===========
ClientUserInfoChanged

Called from ClientConnect when the player first connects and
directly by the server system when the player updates a userinfo variable.

The game can override any of the settings and call trap_SetUserinfo
if desired.
============
*/
void ClientUserinfoChanged( int clientNum ) {
    gentity_t *ent;
    char    *s;
    char    oldname[MAX_STRING_CHARS];
    char    userinfo[MAX_INFO_STRING];
    char    csStr[MAX_INFO_STRING];
    gclient_t   *client;
    int     i;
    char    skillStr[16] = "";
    char    medalStr[16] = "";
    string  mac;

    // No need to unindex/reindex - SQLite database is the source of truth
    User& user = *connectedUsers[clientNum];

    ent = g_entities + clientNum;
    client = ent->client;

    client->ps.clientNum = clientNum;

    client->medals = 0;
    for( i = 0; i < SK_NUM_SKILLS; i++ ) {
        client->medals += client->sess.medals[ i ];
    }

    trap_GetUserinfo( clientNum, userinfo, sizeof( userinfo ) );

    // If their info is invalid, drop the client
    if (!Info_Validate(userinfo)) {
        trap_DropClient(clientNum, "Your client is providing invalid user information.", 0);
        return;
    }

#ifndef DEBUG_STATS
    if( g_developer.integer || *g_log.string || g_dedicated.integer ) 
#endif
    {
        G_LogPrintf("Userinfo: client %d rate %d snaps %d\n", clientNum,
                    atoi(Info_ValueForKey(userinfo, "rate")), atoi(Info_ValueForKey(userinfo, "snaps")));
    }

    // check for local client
    s = Info_ValueForKey( userinfo, "ip" );
    if ( *s && !strcmp( s, "localhost" ) ) {
        client->pers.localClient = qtrue;
        level.fLocalHost = qtrue;
        client->sess.referee = RL_REFEREE;
    }

    // Jaybird - check for MAC
    mac = Info_ValueForKey(userinfo, "cl_mac");
    str::toLower( mac );

	// Don't put up with bullshit - but skip for bots (they don't have MACs)
	if (!user.mac.empty() && mac.empty() && !(ent->r.svFlags & SVF_BOT)) {
		ClientDisconnect(clientNum);
	}

    if (!mac.empty() && user.mac != mac) {
        user.mac = mac;

        // Since new information has arrived, check MAC (and GUID just in case it did happen to change).
        // Check ban using SQLite database
        if (xmod::g_database && xmod::g_database->isOpened()) {
            xmod::BanData banData;
            if (xmod::g_database->isBanned(user.guid, user.mac, banData)) {
                G_LogPrintf( "BAN enforced: %s (client %d)\n", banData.reason.c_str(), clientNum );
                if (g_logOptions.integer & LOGOPTS_BAN)
                    AP( va( "cpm \"BAN enforced: %s (client %d)\"", banData.name.c_str(), clientNum ));

                const string remain = banData.expires
                   ? str::toStringSecondsRemaining( banData.expires )
                   : "PERMANENT";

                using namespace text;
                Buffer msg;

                msg << '\n' << "player: " << xvalue( banData.name )
                    << '\n'
                    << '\n' << "remaining:"
                    << '\n' << xvalue( remain );

                if (!banData.reason.empty()) {
                    msg << '\n'
                        << '\n' << "reason:"
                        << '\n' << xvalue( banData.reason );
                }

                SEngine::dropClient( clientNum, msg, "You are banned from this server." );
            }
        }
    }

	s = Info_ValueForKey(userinfo, "pmove_fixed");
	if (!atoi(s)) {
		client->pers.pmoveFixed = qfalse;
	}
	else {
		client->pers.pmoveFixed = (qboolean)atoi(s);
	}

//unlagged - client options
    // see if the player has opted out
    s = Info_ValueForKey( userinfo, "cg_delag" );
    // Older clients without the key keep the server's default behaviour.
    client->pers.antilag = !*s || atoi(s) != 0;
//unlagged - client options

    // OSP - extra client info settings
    //       FIXME: move other userinfo flag settings in here
    if(ent->r.svFlags & SVF_BOT) {
        client->pers.autoActivate = PICKUP_TOUCH;
        client->pers.bAutoReloadAux = qtrue;
        client->pmext.bAutoReload = qtrue;
        client->pers.predictItemPickup = qfalse;
    } else {
        s = Info_ValueForKey(userinfo, "cg_uinfo");
        sscanf(s, "%i %i %i",
            &client->pers.clientFlags,
            &client->pers.clientTimeNudge,
            &client->pers.clientMaxPackets);

        client->pers.autoActivate = (client->pers.clientFlags & CGF_AUTOACTIVATE) ? PICKUP_TOUCH : PICKUP_ACTIVATE;
        client->pers.predictItemPickup = (qboolean)((client->pers.clientFlags & CGF_PREDICTITEMS) != 0);

        if(client->pers.clientFlags & CGF_AUTORELOAD) {
            client->pers.bAutoReloadAux = qtrue;
            client->pmext.bAutoReload = qtrue;
        } else {
            client->pers.bAutoReloadAux = qfalse;
            client->pmext.bAutoReload = qfalse;
        }
    }

    // Set up jaymiscflags
    s = Info_ValueForKey(userinfo, "cg_jaymiscflags");
    if (s) {
        // Get values
        int flags = atoi(s);
        client->pers.pmblock = (flags & JAYFLAGS_PMBLOCK) ? 1 : 0;
    }
    else {
        // Set defaults
        client->pers.pmblock = 0;
    }

    // set name
    Q_strncpyz( oldname, client->pers.netname, sizeof( oldname ) );
    s = Info_ValueForKey (userinfo, "name");
    const bool fallbackName = ClientCleanName( s, client->pers.netname, sizeof(client->pers.netname) );
    // Keep the engine's status and disconnect messages in sync, too. Never
    // remove a valid name if the longer replacement won't fit in userinfo.
    if (fallbackName && strlen(userinfo) - strlen(s) + strlen(client->pers.netname) < sizeof(userinfo)) {
        Info_SetValueForKey(userinfo, "name", client->pers.netname);
        trap_SetUserinfo(clientNum, userinfo);
    }
    if (*g_censorNames.string) {
        string filtered = client->pers.netname;
        if (CensorDB::filterName(filtered, g_censorNames.string)) {
            if ((g_censorPenalty.integer & CNSRPNLTY_KICK) &&
                client->pers.connected == CON_CONNECTED && !(ent->r.svFlags & SVF_BOT)) {
                Q_strncpyz(client->pers.netname, oldname, sizeof(client->pers.netname));
                // The engine uses its userinfo name in the public disconnect notice.
                Info_SetValueForKey(userinfo, "name", oldname);
                trap_SetUserinfo(clientNum, userinfo);
                trap_DropClient(clientNum, namePenaltyReason, 0);
                return;
            }
            Q_strncpyz(client->pers.netname, filtered.c_str(), sizeof(client->pers.netname));
            Info_SetValueForKey(userinfo, "name", client->pers.netname);
            trap_SetUserinfo(clientNum, userinfo);
        }
    }

    // Jaybird - also updated UserDB
    {
        user.namex = client->pers.netname;
        user.name = user.namex;
        str::etDecolorize( user.name );
    }

    if ( client->pers.connected == CON_CONNECTED ) {
        if ( strcmp( oldname, client->pers.netname ) ) {
            g_clientObjects[clientNum].notifyNameChanged();
            trap_SendServerCommand( -1, va("print \"[lof]%s" S_COLOR_WHITE " [lon]renamed to[lof] %s\n\"", oldname, 
                client->pers.netname) );
        }
    }

    for( i = 0; i < SK_NUM_SKILLS; i++ ) {
        Q_strcat( skillStr, sizeof(skillStr), va("%i",client->sess.skill[i]) );
        Q_strcat( medalStr, sizeof(medalStr), va("%i",client->sess.medals[i]) );
        // FIXME: Gordon: wont this break if medals > 9 arnout? JK: Medal count is tied to skill count :() Gordon: er, it's based on >> skill per map, so for a huuuuuuge campaign it could break...
    }

    client->ps.stats[STAT_MAX_HEALTH] = client->pers.maxHealth;

    // To communicate it to cgame
    client->ps.stats[ STAT_PLAYER_CLASS ] = client->sess.playerType;
    // Gordon: Not needed any more as it's in clientinfo?

    // send over a subset of the userinfo keys so other clients can
    // print scoreboards, display models, and play custom sounds
    // Compressed: only non-zero/non-default keys are included to reduce gamestate size
    // and help against MAX_GAMESTATE_CHARS exceeded errors
    {
        // SK_NUM_SKILLS zeros - default medal/skill string when all skills/medals are 0
        static const char defaultSkillMedalStr[] = "0000000";
        int len, maxLen = (int)sizeof(csStr);

        // Always include: name, team, class, rank (required fields)
        len = snprintf( csStr, maxLen, "n\\%s\\t\\%i\\c\\%i\\r\\%i",
            client->pers.netname,
            client->sess.sessionTeam,
            client->sess.playerType,
            client->sess.rank );
        if (len >= maxLen) len = maxLen - 1;

        if (client->sess.latchPlayerType != client->sess.playerType) {
            len += snprintf(csStr + len, maxLen - len, "\\lc\\%i", client->sess.latchPlayerType);
            if (len >= maxLen) len = maxLen - 1;
        }
        if (IsBot(ent) && client->pers.botScriptName[0] && *Info_ValueForKey(userinfo, "ch") && client->pers.characterIndex >= 0) {
            len += snprintf(csStr + len, maxLen - len, "\\ch\\%i", client->pers.characterIndex);
            if (len >= maxLen) len = maxLen - 1;
        }

        // Medals: only include if not all zeros
        if (Q_stricmp( medalStr, defaultSkillMedalStr )) {
            len += snprintf( csStr + len, maxLen - len, "\\m\\%s", medalStr );
            if (len >= maxLen) len = maxLen - 1;
        }

        // Skills: only include if not all zeros
        if (Q_stricmp( skillStr, defaultSkillMedalStr )) {
            len += snprintf( csStr + len, maxLen - len, "\\s\\%s", skillStr );
            if (len >= maxLen) len = maxLen - 1;
        }

        // Disguise name: only include if not empty
        if (client->disguiseNetname[0]) {
            len += snprintf( csStr + len, maxLen - len, "\\dn\\%s", client->disguiseNetname );
            if (len >= maxLen) len = maxLen - 1;
        }

        // Remaining fields: only include if non-zero
        if (client->disguiseRank) {
            len += snprintf( csStr + len, maxLen - len, "\\dr\\%i", client->disguiseRank );
            if (len >= maxLen) len = maxLen - 1;
        }
        if (client->sess.playerWeapon) {
            len += snprintf( csStr + len, maxLen - len, "\\w\\%i", client->sess.playerWeapon );
            if (len >= maxLen) len = maxLen - 1;
        }
        if (client->sess.latchPlayerWeapon) {
            len += snprintf( csStr + len, maxLen - len, "\\lw\\%i", client->sess.latchPlayerWeapon );
            if (len >= maxLen) len = maxLen - 1;
        }
        if (client->sess.latchPlayerWeapon2) {
            len += snprintf( csStr + len, maxLen - len, "\\sw\\%i", client->sess.latchPlayerWeapon2 );
            if (len >= maxLen) len = maxLen - 1;
        }
        if (::xmod::isClientMuted(clientNum)) {
            len += snprintf( csStr + len, maxLen - len, "\\mu\\1" );
            if (len >= maxLen) len = maxLen - 1;
        }
        if (client->sess.referee) {
            len += snprintf( csStr + len, maxLen - len, "\\ref\\%i", client->sess.referee );
            if (len >= maxLen) len = maxLen - 1;
        }
        if (G_HasShoutcasterView(client)) {
            len += snprintf( csStr + len, maxLen - len, "\\sc\\%i", client->sess.shoutcaster ? client->sess.shoutcaster : 1 );
            if (len >= maxLen) len = maxLen - 1;
        }
        if (client->sess.uci) {
            len += snprintf( csStr + len, maxLen - len, "\\u\\%i", client->sess.uci );
            if (len >= maxLen) len = maxLen - 1;
        }

        // "skill" key: 1 = bot (allows clients to identify bots)
        // Used by CG_DrawDisconnect() to skip "Connection Interrupted" display when spectating bots.
        if (ent->r.svFlags & SVF_BOT) {
            snprintf( csStr + len, maxLen - len, "\\skill\\1" );
        }

        s = csStr;
    }

    // Store CS_PLAYERS data and mark dirty for deferred sending
    // During map_restart, 64 clients all call ClientBegin in one frame.
    // Direct trap_SetConfigstring broadcasts to ALL clients, exceeding the 128-slot
    // reliable command buffer. Dirty flags + throttled processing prevents this.
    {
        if (level.csPlayersDirty[clientNum])
            Q_strncpyz(oldname, level.csPlayersData[clientNum], sizeof(oldname));
        else
            trap_GetConfigstring(CS_PLAYERS + clientNum, oldname, sizeof(oldname));
        Q_strncpyz( level.csPlayersData[clientNum], s, sizeof(level.csPlayersData[clientNum]) );
        level.csPlayersDirty[clientNum] = qtrue;
    }

    const bool playerInfoChanged = Q_stricmp(oldname, s) != 0;
    if (playerInfoChanged) {
        G_LogPrintf( "ClientUserinfoChanged: %i %s\n", clientNum, s );
        G_DPrintf( "ClientUserinfoChanged: %i :: %s\n", clientNum, s );
    }

    // No need to index - SQLite database is the source of truth

    // Re-sync session data to User object to ensure authenticated state takes precedence
    // This prevents userinfo updates from overwriting authoritative authentication data
    if (::xmod::g_sessions[clientNum] && ::xmod::g_sessions[clientNum]->isAuthenticated()) {
        if (connectedUsers[clientNum] && connectedUsers[clientNum] != &User::BAD) {
            // Ensure authenticated user's critical data is preserved
            connectedUsers[clientNum]->notes = ::xmod::g_sessions[clientNum]->getNotes();
            connectedUsers[clientNum]->greetingAudio = ::xmod::g_sessions[clientNum]->getGreetingAudio();
            connectedUsers[clientNum]->greetingText = ::xmod::g_sessions[clientNum]->getGreetingText();
            connectedUsers[clientNum]->authLevel = ::xmod::g_sessions[clientNum]->getUserLevel();
            connectedUsers[clientNum]->fakeguid = ::xmod::g_sessions[clientNum]->isFakeGuid();
            
            // Update User object with current userinfo data (name, mac)
            connectedUsers[clientNum]->namex = client->pers.netname;
            connectedUsers[clientNum]->name = user.name;  // Already cleaned by line 1773
            
            // CGame can publish cl_mac after authentication. user.mac was
            // already updated above, so compare against the session instead.
            auto& session = ::xmod::g_sessions[clientNum];
            if (!mac.empty() && session->isInitialized() && session->getMac() != mac &&
                !(ent->r.svFlags & SVF_BOT) && xmod::g_database && xmod::g_database->isOpened()) {
                if (xmod::g_database->saveConnectionAddress(session->getUserId(), session->getIp(), mac))
                    session->setMac(mac);
                else
                    G_Printf("Could not save connection address for account %d\n", session->getUserId());
            }
        }
    }

    // Call Lua et_ClientUserinfoChanged callback
    G_LuaHook_ClientUserinfoChanged(clientNum, playerInfoChanged);
}

// A warmup restart can reload qagame while the first GUID challenge is pending.
static time_t G_XPConnectionTime(int slot, bool firstTime, bool identityRestored) {
    char name[32], saved[32];
    Com_sprintf(name, sizeof(name), "sessionxparrival%d", slot);
    trap_Cvar_Register(NULL, name, "", CVAR_ROM | CVAR_TEMP);
    if (firstTime) {
        const time_t now = time(NULL);
        trap_Cvar_Set(name, va("%lld", static_cast<long long>(now)));
        return now;
    }
    if (identityRestored) return 0;
    trap_Cvar_VariableStringBuffer(name, saved, sizeof(saved));
    time_t arrival = 0;
    std::istringstream input(saved);
    return (input >> arrival) && arrival > 0 ? arrival : 0;
}


/*
===========
ClientConnect

Called when a player begins connecting to the server.
Called again for every map change or tournement restart.

The session information will be valid after exit.

Return false if the client should be allowed, otherwise return true and
a string with the reason for denial.

Otherwise, the client will be sent the current gamestate
and will eventually get to ClientBegin.

firstTime will be qtrue the very first time a client connects
to the server machine, but qfalse on map changes and tournement
restarts.
============
*/
bool
ClientConnect( string& outmsg, int clientNum, qboolean firstTime, qboolean isBot ) {
    SEngine::clearClientDrop(clientNum);
    string deferredRejection;
    antirush::clientReset(clientNum);
    outmsg.clear();
    vpnblocker::clientDisconnect(clientNum);

	gclient_t	*client;
	char		userinfo[MAX_INFO_STRING];
	char		userinfo2[MAX_INFO_STRING];
	gentity_t	*ent;
	int			i;
	int			clientNum2;

	string		guid;
	string		value;

	ent = &g_entities[ clientNum ];

	// Gordon: porting q3f flag bug fix
	// If a player reconnects quickly after a disconnect, the client disconnect
	// may never be called, thus flag can get lost in the ether
	if( ent->inuse ) {
		ostringstream msg;
		msg	<< "Reconnection happened too soon, cleaning data: client " << clientNum << "\n";
		G_LogPrintf( "%s", msg.str().c_str() );
        ClientDisconnect( clientNum );
	}

	// Set alarm to check client version.
	//
	// Important to give time for cgame to load, otherwise we experience
	// a problem where drop message is not displayed on client properly.
	// Also sometimes it takes a while for Userinfo to be populated by
	// cgame as opposed to what ui offers.
	if( !isBot && !( ent->r.svFlags & SVF_BOT ))
		ent->clientCheckAlarm = trap_Milliseconds() + 60000;

	// Get Userinfo (typically not complete)
	trap_GetUserinfo( clientNum, userinfo, sizeof( userinfo ) );

	if (!Info_Validate(userinfo)) {
		outmsg = "Your client is providing invalidate user information.";
		return true;
	}
    // Reject before creating a session. Dropping during ClientConnect would
    // let the rest of the connection setup run on a disconnected slot.
    if (!isBot && (g_censorPenalty.integer & CNSRPNLTY_KICK) && *g_censorNames.string) {
        char cleaned[MAX_NETNAME];
        ClientCleanName(Info_ValueForKey(userinfo, "name"), cleaned, sizeof(cleaned));
        string name = cleaned;
        if (CensorDB::filterName(name, g_censorNames.string)) {
            outmsg = namePenaltyReason;
            return true;
        }
    }

	// A bot summoned by a map belongs to that instance of the map. The next
	// script (including a warmup restart) issues its own spawn requests.
	const bool mapScriptBot = isBot && !Q_stricmp(Info_ValueForKey(userinfo, "xmodMapBot"), "1");
	if (isBot && !firstTime && !g_OmniBotEnable.integer) {
		outmsg = "Omni-bot disabled";
		return true;
	}
	if (mapScriptBot && !firstTime) {
		outmsg = "Map script bot finished";
		return true;
	}

	// IP flood fill check
	{
		char* ip = Info_ValueForKey(userinfo, "ip");
		if (!G_IPFloodCheck(clientNum, ip)) {
			stringstream msg;
			msg << "Only 3 connections per IP are allowed on this server.";
			outmsg = msg.str();
			return true;
		}
	}

	// Reset the slot before binding its User. Only an engine-carried connection
	// may restore a previously confirmed identity; levels are reloaded from SQLite.
	ent->client = level.clients + clientNum;
	client = ent->client;
	Client& clientObject = g_clientObjects[clientNum];
	clientObject.reset();
	clientObject.xpSessionLoaded = false;
	clientObject.xpLoadedGuid.clear();
	if (!xmod::restoreClientAuthentication(clientNum, userinfo,
		firstTime || isBot || (ent->r.svFlags & SVF_BOT))) {
		outmsg = "Authentication failed";
		return true;
	}
	clientObject.xpConnectedAt = G_XPConnectionTime(clientNum, firstTime, clientObject.authenticated || isBot);

	// A userinfo cl_guid is not a confirmed Xmod identity. Fresh connections
	// remain PENDING until authenticate succeeds, even when a cached User exists.
	if (clientObject.authenticated) {
		guid = clientObject.authGuid;
	}

	// Check GUID
    bool fakeguid = false;

    // For bots, generate a proper 40-char bot GUID
    // Format: 32 zeros + BOT + 5-digit slot number = 40 chars
    // This gives us: 00000000000000000000000000000000BOT00XXX
    // Using clientNum (0-63) ensures only up to 64 bot entries in xmod.db
    // Note: fakeguid is NOT set for bots so they get saved to xmod.db
    if (isBot || (ent->r.svFlags & SVF_BOT)) {
        stringstream botguid;
        botguid << string(32, '0')  // 32 zeros prefix
                << "BOT"
                << setw(5) << setfill('0') << clientNum;  // 5-digit slot number (0-63)
        guid = botguid.str().c_str();
        // fakeguid = false - bots get saved to xmod.db with their fixed GUID
    }
    else if (guid.length() != 40) {
		// Generate a fake local GUID (must be exactly 40 characters)
		// PENDING(7) + clientNum(2) + padding(31) = 40 chars
		stringstream newguid;
		newguid << "PENDING" << setw(2) << setfill('0') << clientNum 
		        << string(31, '0');  // Add 31 zeros for padding
		guid = newguid.str().c_str();
		fakeguid = true;
	}

    // Get user object from UserManager (no database file I/O)
    string err;
    connectedUsers[clientNum] = &userManager.fetchByKey( guid, err, true );
    User& user = *connectedUsers[clientNum];

    // Track fake GUIDs
    // Also, be sure to clear previous used records
    if (fakeguid) {
        user.reset();
        user.fakeguid = true;
    }

    // Real player checks.
	if ( !isBot && !( ent->r.svFlags & SVF_BOT )) {
        // Enforce legacy-IP-bans.
        value = Info_ValueForKey( userinfo, "ip" );
        if (G_FilterIPBanPacket( value.c_str() )) {
            G_LogPrintf( "BAN enforced: LEGACY IP %s (client %d)\n", value.c_str(), clientNum );
            if (g_logOptions.integer & LOGOPTS_BAN)
                AP( va( "cpm \"BAN enforced: LEGACY IP %s (client %d)\"", value.c_str(), clientNum ));

            using namespace text;
            Buffer msg;

            msg << '\n' << "IP: " << xvalue( value )
                << '\n'
                << '\n' << "reason:"
                << '\n' << xvalue( "Your IP is filter-banned." );

            str::toDropMessage( outmsg, true, msg, "Your are banned from this server." );
            return true;
        }

        // Enforce SQLite bans.
        {
            string mac = Info_ValueForKey( userinfo, "cl_mac" );
            str::toLower( mac );

            string ip = Info_ValueForKey( userinfo, "ip" );
            G_StripIPPort( ip );

            // Check ban using SQLite database
            if (xmod::g_database && xmod::g_database->isOpened()) {
                xmod::BanData banData;
                if (xmod::g_database->isBanned(guid, mac, banData)) {
                    G_LogPrintf( "BAN enforced: %s (client %d)\n", banData.reason.c_str(), clientNum );
                    if (g_logOptions.integer & LOGOPTS_BAN)
                        AP( va( "cpm \"BAN enforced: %s (client %d)\"", banData.name.c_str(), clientNum ));

                    const string remain = banData.expires
                       ? str::toStringSecondsRemaining( banData.expires )
                       : "PERMANENT";

                    using namespace text;
                    Buffer msg;

                    msg << '\n' << "player: " << xvalue( banData.name )
                        << '\n'
                        << '\n' << "remaining:"
                        << '\n' << xvalue( remain );

                    if (!banData.reason.empty()) {
                        msg << '\n'
                            << '\n' << "reason:"
                            << '\n' << xvalue( banData.reason );
                    }

                    str::toDropMessage( outmsg, true, msg, "You are banned from this server." );
                    return true;
                }
            }
        }

		// Fresh connections need the authenticate exchange before this decision.
		// Restored connections already have their current SQLite level.
		if( (cvars::bg_misc.ivalue & MISC_ADMINSONLY) && clientObject.authenticated ) {
			if (cmd::levelForEntity( ent ) == 0) {
				outmsg = "Only administrators can connect to this server at the moment.\n";
                if (firstTime || isBot) return true;
                deferredRejection = outmsg;
                outmsg.clear();
			}
		}

		// Check for server password
		if ( *g_password.string && strcmp(Info_ValueForKey ( userinfo, "ip" ), "localhost") ) {
			value = Info_ValueForKey (userinfo, "password");
			if ( Q_stricmp( g_password.string, "none" ) && strcmp( g_password.string, value.c_str()) != 0) {
				if( !sv_privatepassword.string[ 0 ] || strcmp( sv_privatepassword.string, value.c_str() ) ) {
					outmsg = "Invalid password.";
					return true;
				}
			}
		}
	}

	// Max lives check
	if(!isBot && g_gametype.integer != GT_WOLF_LMS && g_gametype.integer != GT_WOLF_DM ) {
		if( g_enforcemaxlives.integer && (g_maxlives.integer > 0 || g_axismaxlives.integer > 0 || g_alliedmaxlives.integer > 0) ) {

			// Check by GUID
			if (!fakeguid && guid.length() == 40 && G_FilterMaxLivesPacket( guid.c_str() )) {
				outmsg = "Max Lives Enforcement Temp Ban. You will be able to reconnect when the next round starts. This ban is enforced to ensure you don't reconnect to get additional lives.";
                if (firstTime) return true;
                deferredRejection = outmsg;
                outmsg.clear();
			}
            // Fresh Xmod identities are checked after authenticate. An IP is
            // shared by NAT peers and is not a substitute for that identity.
		}
	}

	// Jaybird - Prevent duplicate GUID players
	if ( !isBot && !( ent->r.svFlags & SVF_BOT )) {
		if( !user.fakeguid && firstTime && !trap_Cvar_VariableIntegerValue( "sv_wwwDlDisconnected" )) {
			for( i = 0; i < level.numConnectedClients; i++ ) {
				clientNum2 = level.sortedClients[i];

				// Jaybird - don't check ourselves
				if( clientNum == clientNum2 )
					continue;

				// Use xmod session GUID if available (40 chars), otherwise fall back to cl_guid
				std::string otherGuid;
				if (xmod::g_sessions[clientNum2] && xmod::g_sessions[clientNum2]->isInitialized()) {
					otherGuid = xmod::g_sessions[clientNum2]->getGuid();
				} else {
					trap_GetUserinfo( clientNum2, userinfo2, sizeof( userinfo2 ));
					otherGuid = Info_ValueForKey( userinfo2, "cl_guid" );
				}

				// Do not compare if no guid here
				if( !otherGuid.length() )
					continue;

				// Drop client if using duplicate GUID.
				if( !Q_stricmp( guid.c_str(), otherGuid.c_str() )) { 
	            	ostringstream msg;
					msg	<< "Duplicate GUID already in use by client " << clientNum2
						<< ", disconnecting: client " << clientNum << "\n";
					G_LogPrintf( "%s", msg.str().c_str() );
					outmsg = "Duplicate GUID detected.";
					return true;
				}
			}
		}
	}

	client->pers.connected = CON_CONNECTING;
	client->pers.connectTime = level.time;			// DHM - Nerve

	if( firstTime )
		client->pers.initialSpawn = qtrue;				// DHM - Nerve

    // No need to unindex/reindex - SQLite database is the source of truth

	// IP Address
    user.ip = Info_ValueForKey( userinfo, "ip" );
    G_StripIPPort( user.ip );

    // GeoIP country lookup for country flags
    if (gidb != NULL && g_countryflags.integer) {
        // Check if this is a bot
        if (isBot || (ent->r.svFlags & SVF_BOT)) {
            if (g_countryflags.integer == 2) {
                // Mode 2: Random country for each bot (1-253 are valid country codes)
                client->sess.uci = 1 + (rand() % 253);
            } else {
                // Mode 1: Bots use server's location (based on net_ip cvar)
                char net_ip[MAX_STRING_CHARS];
                trap_Cvar_VariableStringBuffer("net_ip", net_ip, sizeof(net_ip));
                if (net_ip[0] && Q_stricmp(net_ip, "localhost") != 0) {
                    unsigned long ipnum = GeoIP_addr_to_num(net_ip);
                    client->sess.uci = GeoIP_seek_record(gidb, ipnum);
                } else {
                    client->sess.uci = 254; // Localhost for server
                }
            }
        } else if (!Q_stricmp(user.ip.c_str(), "localhost")) {
            client->sess.uci = 254; // Localhost
        } else {
            unsigned long ipnum = GeoIP_addr_to_num(user.ip.c_str());
            client->sess.uci = GeoIP_seek_record(gidb, ipnum);
        }
    } else {
        client->sess.uci = 255; // Unknown
    }

    // MAC
    // Bots get a fixed MAC address of 00-00-00-00-00-00
    if (isBot || (ent->r.svFlags & SVF_BOT)) {
        user.mac = "00-00-00-00-00-00";
    } else {
        user.mac = Info_ValueForKey(userinfo, "cl_mac");
        str::toLower( user.mac );
    }

    // No need to index - SQLite database is the source of truth

	// Read or initialize the session data
	if( firstTime ) {
		G_InitSessionData( client, userinfo );
		client->pers.enterTime = level.time;
		client->ps.persistant[PERS_SCORE] = 0;
	} else {
		G_ReadSessionData( client );
	}
	
	// Initialize lastkilledby_client for g_revenge feature ALWAYS on connect
	// -1 means "no one killed me yet"
	// This must be done outside the firstTime block because:
	// 1. The global g_clients array is zero-initialized (not -1)
	// 2. On map change, firstTime may be false but we need a clean slate
	// 3. Bots might have different firstTime behavior
	client->lastkilledby_client = -1;
	client->pers.lastAmmoClient = client->pers.lastHealthClient = client->pers.lastReviverClient = -1;
	client->pers.lastVictimClient = client->pers.lastKillerClient = -1;

	// Jaybird - by this point they should have already hit
	// the minimums (if they have them), unless it was changed in their absence.
	G_ApplyCustomRanks(client);

	if( g_gametype.integer == GT_WOLF_CAMPAIGN ) {
		if( g_campaigns[level.currentCampaign].current == 0 || level.newCampaign ) {
			client->pers.enterTime = level.time;
		}
	} else {
		client->pers.enterTime = level.time;
	}

	if( isBot ) {
		ent->s.number = clientNum;
		ent->r.svFlags |= SVF_BOT;
		ent->inuse = qtrue;
		Q_strncpyz(client->pers.botScriptName, mapScriptBot ? Info_ValueForKey(userinfo, "scriptName") : "",
		           sizeof(client->pers.botScriptName));
		if (client->pers.botScriptName[0]) {
			ent->scriptName = client->pers.botScriptName;
			ent->aiName = ent->scriptName;
			if (!Q_stricmp(Info_ValueForKey(userinfo, "pow"), "yes")) ent->r.svFlags |= SVF_POW;
		}

		// Auto-authenticate bots since they can't respond to guid_request
		// This prevents authentication timeouts and related issues
		Client& clientObject = g_clientObjects[clientNum];
		clientObject.authenticated = true;
		clientObject.authWarningShown = false;
	} else if( firstTime ) {
		// force into spectator
		client->sess.sessionTeam = TEAM_SPECTATOR;
		client->sess.spectatorState = SPECTATOR_FREE;
		client->sess.spectatorClient = 0;

		// unlink the entity - just in case they were already connected
		trap_UnlinkEntity( ent );
	}

	// get and distribute relevant parameters
	G_LogPrintf( "ClientConnect: %i\n", clientNum );
	G_UpdateCharacter( client );
	Bot_Event_ClientConnected(clientNum, isBot);
	ClientUserinfoChanged( clientNum );

	// don't do the "xxx connected" messages if they were carried over from previous level
	//		TAT 12/10/2002 - Don't display connected messages in single player
	if ( firstTime && !isBot )
	{
		trap_SendServerCommand( -1, va("cpm \"%s" S_COLOR_WHITE " connected\n\"", client->pers.netname) );
	}

	// Jaybird - announce admin level entry.
	clientObject.notifyConnecting( firstTime );

	// Human sessions were initialized/restored before binding the User above.
	// Bots obtain their server-generated identity once their name is available.
	if (xmod::g_database && xmod::g_database->isOpened() && xmod::g_sessions[clientNum]) {
		// For bots: store them in the database immediately since they can't authenticate via cgame
		if (isBot || (ent->r.svFlags & SVF_BOT)) {
			// Generate a unique bot GUID using SHA1 hash of bot name + identifier
			// This ensures each bot has a consistent, unique GUID
			std::string botIdentifier = "XMOD_BOT_" + std::string(client->pers.netname);
			std::string botGuid = xm_sha1::hashString(botIdentifier);
			
			// Use the server's hardware ID for bots instead of generating a unique one per slot
			std::string botHwid = collectServerHwid();
			
			G_Printf("[SQLite] Registering bot %d (%s) with GUID: %.8s...\n", 
			         clientNum, client->pers.netname, botGuid.c_str());
			
			// Check if bot exists in database, if not create entry
			xmod::UserData userData;
			if (!xmod::g_database->getUserData(botGuid, userData)) {
				// Create new bot entry
				if (xmod::g_database->addUser(botGuid, botHwid, client->pers.netname)) {
					G_Printf("[SQLite] Bot %d (%s) stored in database as NEW user\n", 
					         clientNum, client->pers.netname);
				} else {
					G_Printf("[SQLite] Failed to store bot %d (%s) in database\n", 
					         clientNum, client->pers.netname);
				}
			} else {
				// Bot already exists, update last seen
				xmod::g_database->updateLastSeen(userData.id, time(NULL));
				xmod::g_database->updateName(userData.id, client->pers.netname);
				G_Printf("[SQLite] Bot %d (%s) exists in database (ID=%d)\n", 
				         clientNum, client->pers.netname, userData.id);
			}
			
			// Store the SHA1 GUID/HWID in clientObject
			// This ensures ClientBegin can restore the session correctly
			// Note: authenticated flag was already set earlier (lines 2202/2209)
			clientObject.authGuid = botGuid;
			clientObject.authHwid = botHwid;
			
			// Update connectedUsers to use the SHA1 bot GUID that matches the database
			// This is critical for xpBackup/xpRestore which look up user.guid in xmod.db
			std::string err;
			User& botUser = userManager.fetchByKey(botGuid, err, true);
			if (&botUser != &User::BAD) {
				botUser.fakeguid = false;
				botUser.name = client->pers.netname;
				botUser.namex = client->pers.netname;
				connectedUsers[clientNum] = &botUser;
			}
			
			// Authenticate the bot session with the database
			xmod::g_sessions[clientNum]->onGuidReceived(botGuid, botHwid);
			G_Printf("[SQLite] Bot %d (%s) authenticated with session\n", 
			         clientNum, client->pers.netname);

			// Restore XP for bot now that we have the correct SHA1 GUID
			// G_InitSessionData() was called earlier (line ~2452) with the initial
			// BOT GUID before the SHA1 GUID was set up, so xpRestore() failed.
			// This mirrors the regular player flow in xm_main_ext.cpp where
			// xpRestore() is called again after authentication provides the real GUID.
			if (G_XpSaveEnabled()) {
				g_clientObjects[clientNum].xpRestore();
			}
		}
	}

	// Call Lua et_ClientConnect callback
	{
		char reason[MAX_STRING_CHARS] = "";
		if (G_LuaHook_ClientConnect(clientNum, firstTime, isBot, reason)) {
			outmsg = reason;
			return true;
		}
	}

    if (!deferredRejection.empty()) {
        SEngine::queueClientDrop(clientNum, deferredRejection, 0);
        return false;
    }
	jxac::Server::clientConnect(clientNum);
	vpnblocker::clientConnect(clientNum, userinfo, isBot != qfalse);
	return false;
}

int G_ComputeMaxLives(gclient_t *cl, int maxRespawns)
{
	if (maxRespawns == 0) {
		return -1;
	}
	if (g_timelimit.value == 0.0f) {
		return maxRespawns - 1;
	}

	float scaled = (float)(maxRespawns - 1) * (1.0f - ((float)(level.time - level.startTime) / (g_timelimit.value * 60000.0f)));
	int val = (int)scaled;

	val += ((scaled - (float)val) < 0.5f) ? 0 : 1;
	return(val);
}

/*
===========
ClientBegin

Called when a client has finished connecting, and is ready
to be placed into the level. This will happen every level load,
and on transition between teams, but doesn't happen on respawns
============
*/
void ClientBegin( int clientNum )
{
	gentity_t	*ent;
	gclient_t	*client;
	int			flags;
	int			spawn_count, lives_left;		// DHM - Nerve

	ent = g_entities + clientNum;

	client = level.clients + clientNum;
	// ClientConnect marks map loads/restarts as CON_CONNECTING. Team changes
	// call ClientBegin directly while the client is already CON_CONNECTED.
	const bool enteringMap = client->pers.connected == CON_CONNECTING;
	if (enteringMap) level.statusFlow[clientNum] = {};
	// A new viewer or a team switch needs both rosters with the current
	// team's spawn suffixes, even if nobody else moved.
	level.statusFlow[clientNum].pendingTeams = 3;
	if (client->sess.sessionTeam != level.voteInfo.surrenderTeam) G_SurrenderRemoveClient(clientNum);

	if ( ent->r.linked ) {
		trap_UnlinkEntity( ent );
	}

	G_InitGentity( ent );
	ent->touch = 0;
	ent->pain = 0;
	ent->client = client;

	client->pers.connected = CON_CONNECTED;
	client->pers.teamState.state = TEAM_BEGIN;
    if (SEngine::clientDropPending(clientNum)) {
        // A map-restart rejection must deliver the notice through the new
        // gamestate, without ever putting the rejected client into play.
        memset(&client->ps, 0, sizeof(client->ps));
        client->ps.clientNum = clientNum;
        client->sess.sessionTeam = TEAM_SPECTATOR;
        client->ps.persistant[PERS_TEAM] = TEAM_SPECTATOR;
        client->ps.pm_type = PM_SPECTATOR;
        return;
    }
	jxac::Server::clientBegin(clientNum);

	// save eflags around this, because changing teams will
	// cause this to happen with a valid entity, and we
	// want to make sure the teleport bit is set right
	// so the viewpoint doesn't interpolate through the
	// world to the new position
	// DHM - Nerve :: Also save PERS_SPAWN_COUNT, so that CG_Respawn happens
	spawn_count = client->ps.persistant[PERS_SPAWN_COUNT];
	//bani - proper fix for #328
	if( client->ps.persistant[PERS_RESPAWNS_LEFT] > 0 ) {
		lives_left = client->ps.persistant[PERS_RESPAWNS_LEFT] - 1;
	} else {
		lives_left = client->ps.persistant[PERS_RESPAWNS_LEFT];
	}
	flags = client->ps.eFlags;
	memset( &client->ps, 0, sizeof( client->ps ) );
	client->ps.eFlags = flags;
	client->ps.persistant[PERS_SPAWN_COUNT] = spawn_count;
	client->ps.persistant[PERS_RESPAWNS_LEFT] = g_gametype.integer == GT_WOLF_DM ? -1 : lives_left;
	// The session can already hold restored XP when entering a team or a map.
	if (g_gametype.integer != GT_WOLF_LMS) {
		G_SetPlayerScore(client);
		BG_SetSnapshotXP(&client->ps, client->ps.persistant[PERS_SCORE]);
	}


	client->pers.complaintClient = -1;
	client->pers.complaintEndTime = -1;

	//Omni-bot
	client->sess.botSuicide = qfalse;
	client->sess.botPush = (ent->r.svFlags & SVF_BOT) ? qtrue : qfalse;

	// Jaybird - shrubbot shortcuts
	Q_strncpyz(client->pers.lastammo, "nobody", sizeof(client->pers.lastammo));
	Q_strncpyz(client->pers.lastkilled, "nobody", sizeof(client->pers.lastkilled));
	Q_strncpyz(client->pers.lasthealth, "nobody", sizeof(client->pers.lasthealth));
	Q_strncpyz(client->pers.lastkill, "nobody", sizeof(client->pers.lastkill));
	Q_strncpyz(client->pers.lastrevive, "nobody", sizeof(client->pers.lastrevive));
	client->pers.lastAmmoClient = client->pers.lastHealthClient = client->pers.lastReviverClient = -1;
	client->pers.lastVictimClient = client->pers.lastKillerClient = -1;

	// locate ent at a spawn point
	ClientSpawn( ent, qfalse, qtrue );

	// Xian -- Changed below for team independant maxlives
	if( g_gametype.integer != GT_WOLF_LMS && g_gametype.integer != GT_WOLF_DM ) {
		if( ( client->sess.sessionTeam == TEAM_AXIS || client->sess.sessionTeam == TEAM_ALLIES ) ) {

			if( !client->maxlivescalced ) {
				if(g_maxlives.integer > 0) {
					client->ps.persistant[PERS_RESPAWNS_LEFT] = G_ComputeMaxLives(client, g_maxlives.integer);
				} else {
					client->ps.persistant[PERS_RESPAWNS_LEFT] = -1;
				}

				if( g_axismaxlives.integer > 0 || g_alliedmaxlives.integer > 0 ) {
					if(client->sess.sessionTeam == TEAM_AXIS) {
						client->ps.persistant[PERS_RESPAWNS_LEFT] = G_ComputeMaxLives(client, g_axismaxlives.integer);
					} else if(client->sess.sessionTeam == TEAM_ALLIES) {
						client->ps.persistant[PERS_RESPAWNS_LEFT] = G_ComputeMaxLives(client, g_alliedmaxlives.integer);
					} else {
						client->ps.persistant[PERS_RESPAWNS_LEFT] = -1;
					}
				}

				client->maxlivescalced = qtrue;
			} else {
				if( g_axismaxlives.integer > 0 || g_alliedmaxlives.integer > 0 ) {
					if( client->sess.sessionTeam == TEAM_AXIS ) {
						if( client->ps.persistant[ PERS_RESPAWNS_LEFT ] > g_axismaxlives.integer ) {
							client->ps.persistant[ PERS_RESPAWNS_LEFT ] = g_axismaxlives.integer;
						}
					} else if( client->sess.sessionTeam == TEAM_ALLIES ) {
						if( client->ps.persistant[ PERS_RESPAWNS_LEFT ] > g_alliedmaxlives.integer ) {
							client->ps.persistant[ PERS_RESPAWNS_LEFT ] = g_alliedmaxlives.integer;
						}
					}
				}
			}
		}
	}


	// Team changes wait for a reinforcement wave. The first spawn after a map
	// load/restart must stay alive, even if loading took longer than the engine's
	// initial frames. Omni-bot continues to manage its own initial spawns.
	if(!enteringMap && g_gametype.integer != GT_WOLF_DM && !(ent->r.svFlags & SVF_BOT) && client->sess.sessionTeam != TEAM_SPECTATOR && (level.time - level.startTime > FRAMETIME * GAME_INIT_FRAMES) ) {
		ent->health = 0;
		ent->r.contents = CONTENTS_CORPSE;

		client->ps.pm_type = PM_DEAD;
		client->ps.stats[STAT_HEALTH] = 0;

		if( g_gametype.integer != GT_WOLF_LMS && g_gametype.integer != GT_WOLF_DM ) {
			if( client->ps.persistant[PERS_RESPAWNS_LEFT] >= 0 ) {
				client->ps.persistant[PERS_RESPAWNS_LEFT]++;
			}
		}

		limbo(ent, qfalse);
	}

	// Suppress "entered the game" broadcast during map_restart to prevent reliable
	// command buffer overflow. During map_restart, all clients call ClientBegin in one frame,
	// generating N broadcasts (one per player). Combined with configstring broadcasts from
	// CalculateRanks and init, this can exceed MAX_RELIABLE_COMMANDS (128) per client.
	// Use the connection state as well as the initial-frame guard: map loads can
	// finish after that guard, and should still avoid the broadcast storm.
	if(!enteringMap && client->sess.sessionTeam != TEAM_SPECTATOR && !(ent->r.svFlags & SVF_BOT)
	   && (level.time - level.startTime > FRAMETIME * GAME_INIT_FRAMES)) {
		trap_SendServerCommand( -1, va("print \"[lof]%s" S_COLOR_WHITE " [lon]entered the game\n\"", client->pers.netname) );
	}

	G_LogPrintf( "ClientBegin: %i\n", clientNum );

	// AntiRush: notify connecting player about antirush
	G_AntiRushNotify( clientNum );
    antirush::notify(clientNum);

	// Send RPCS (xmod configstring) data to the connecting client
	// This data is no longer in the gamestate to avoid MAX_GAMESTATE_CHARS exceeded
	G_SendXmodCS( clientNum );

	// Send guid_request to client for xmod authentication
	// Skip for bots - they don't have the xmod client module to respond
	// Only send if client is NOT already authenticated - prevents re-auth on team change,
	// respawn, or when spectated player disconnects
	if (!(ent->r.svFlags & SVF_BOT) && !g_clientObjects[clientNum].authenticated) {
		G_LogPrintf("Sending guid_request to client %d (%s)\n", clientNum, client->pers.netname);
		trap_SendServerCommand(clientNum, "guid_request");
	}

	// Xian - Check for maxlives enforcement
	if( g_gametype.integer != GT_WOLF_LMS && g_gametype.integer != GT_WOLF_DM ) {
		if (!(ent->r.svFlags & SVF_BOT) && g_clientObjects[clientNum].authenticated &&
            g_enforcemaxlives.integer == 1 && (g_maxlives.integer > 0 || g_axismaxlives.integer > 0 || g_alliedmaxlives.integer > 0)) {
			const char* guidForMaxLives = g_clientObjects[clientNum].authGuid.c_str();
			G_LogPrintf( "EnforceMaxLives-GUID: %s\n", guidForMaxLives );
			AddMaxLivesGUID( guidForMaxLives );

		}
	}
	// End Xian

	// count current clients and rank for scoreboard
	CalculateRanks();

	// No surface determined yet.
	ent->surfaceFlags = 0;

	// OSP
	G_smvUpdateClientCSList(ent);
	// OSP

	g_clientObjects[clientNum].notifyBegin();

	// Call Lua et_ClientBegin callback
	G_LuaHook_ClientBegin(clientNum, enteringMap && !(ent->r.svFlags & SVF_BOT));
}

gentity_t *SelectSpawnPointFromList( char *list, vec3_t spawn_origin, vec3_t spawn_angles )
{
	char *pStr, *token;
	gentity_t	*spawnPoint=NULL, *trav;
	#define	MAX_SPAWNPOINTFROMLIST_POINTS	16
	int	valid[MAX_SPAWNPOINTFROMLIST_POINTS];
	int numValid;

	memset( valid, 0, sizeof(valid) );
	numValid = 0;

	pStr = list;
	while(numValid < MAX_SPAWNPOINTFROMLIST_POINTS && (token = COM_Parse( &pStr )) != NULL && token[0]) {
		trav = NULL;
		while((trav = G_FindByTargetname(trav, token)) != NULL) {
			if (!SpotWouldTelefrag( trav )) {
				valid[numValid++] = trav->s.number;
				if (numValid >= MAX_SPAWNPOINTFROMLIST_POINTS) {
					break;
				}
			}
		}
	}

	if (numValid)
	{
		spawnPoint = &g_entities[valid[rand()%numValid]];

		// Set the origin of where the bot will spawn
		VectorCopy (spawnPoint->r.currentOrigin, spawn_origin);
		spawn_origin[2] += 9;

		// Set the angle we'll spawn in to
		VectorCopy (spawnPoint->s.angles, spawn_angles);
	}

	return spawnPoint;
}


// TAT 1/14/2003 - init the bot's movement autonomy pos to it's current position
void BotInitMovementAutonomyPos(gentity_t *bot);

#if 0 // rain - not used
static char *G_CheckVersion( gentity_t *ent )
{
	// Prevent nasty version mismatches (or people sticking in Q3Aimbot cgames)

	char userinfo[MAX_INFO_STRING];
	char *s;

	trap_GetUserinfo( ent->s.number, userinfo, sizeof( userinfo ) );
	s = Info_ValueForKey( userinfo, "cg_etVersion" );
	if( !s || strcmp( s, GAME_VERSION_DATED ) )
		return( s );
	return( NULL );
}
#endif

/*
===========
ClientSpawn

Called every time a client is placed fresh in the world:
after the first ClientBegin, and after each respawn
Initializes all non-persistant parts of playerState
============
*/
void ClientSpawn( gentity_t *ent, qboolean revived, qboolean fromClientBegin )
{
	vec3_t		spawn_origin, spawn_angles;
	int			i;
	clientPersistant_t	saved;
	clientSession_t		savedSess;
	int			persistant[MAX_PERSISTANT];
	gentity_t	*spawnPoint;
	int			flags;
	int			savedPing;
	int			savedTeam;
	int			savedSlotNumber;

	const int index = ent - g_entities;
	gclient_t* const client = ent->client;
    const int requestedClass = client->sess.latchPlayerType;
    if (!cvars::bg_rifleGrenadeWar.ivalue && cvars::bg_sniperWar.ivalue && cvars::bg_panzerWar.ivalue)
        trap_Cvar_Set("g_panzerWar", "0");
    if (!revived && (client->sess.sessionTeam == TEAM_AXIS || client->sess.sessionTeam == TEAM_ALLIES)) {
        const int chosen = G_AvailableClass(ent, client->sess.sessionTeam, client->sess.latchPlayerType);
        if (chosen < 0) {
            trap_SendServerCommand(index, "cp \"All classes on this team are full or disabled.\"");
            SetTeam(ent, "spectator", qtrue, WP_NONE, WP_NONE, qfalse);
            return;
        }
        client->sess.latchPlayerType = chosen;
    }
    antirush::clientReset(index);

	G_UpdateSpawnCounts();

	// Jaybird - reset kill spree counter
	ent->client->pers.killspreekills = 0;

	client->pers.lastSpawnTime = level.time;
	client->pers.lastBattleSenseBonusTime = level.timeCurrent;
	client->pers.lastHQMineReportTime = level.timeCurrent;

	// find a spawn point
	// do it before setting health back up, so farthest
	// ranging doesn't count this client
	if( revived ) {
		spawnPoint = ent;
		VectorCopy( ent->r.currentOrigin, spawn_origin );
		spawn_origin[2] += 9;	// spawns seem to be sunk into ground?
		VectorCopy( ent->s.angles, spawn_angles );
	} else {
		// Arnout: let's just be sure it does the right thing at all times. (well maybe not the right thing, but at least not the bad thing!)
		//if( client->sess.sessionTeam == TEAM_SPECTATOR || client->sess.sessionTeam == TEAM_FREE ) {
		if( client->sess.sessionTeam != TEAM_AXIS && client->sess.sessionTeam != TEAM_ALLIES ) {
			spawnPoint = SelectSpectatorSpawnPoint( spawn_origin, spawn_angles );
		} else if (g_gametype.integer == GT_WOLF_DM) {
			spawnPoint = SelectFreeForAllSpawnPoint(ent, spawn_origin, spawn_angles);
			if (!spawnPoint) {
				trap_SendServerCommand(index, "print \"No usable Deathmatch spawn on this map.\\n\"");
				SetTeam(ent, "spectator", qtrue, WP_NONE, WP_NONE, qfalse);
				return;
			}
		} else {
			spawnPoint = NULL;
			if (IsBot(ent) && client->pers.botScriptName[0]) {
				char userinfo[MAX_INFO_STRING];
				trap_GetUserinfo(index, userinfo, sizeof(userinfo));
				char *points = Info_ValueForKey(userinfo, "spawnPoint");
				if (*points) spawnPoint = SelectSpawnPointFromList(points, spawn_origin, spawn_angles);
			}
			if (!spawnPoint) {
				spawnPoint = SelectCTFSpawnPoint( client->sess.sessionTeam, client->pers.teamState.state, spawn_origin, spawn_angles, client->sess.spawnObjectiveIndex );
			}
		}
	}

	if(!revived){
        const int id=spawnPoint?spawnPoint->hudSpawnId:0;
        client->ps.persistant[PERS_HUD_MINOR_SPAWN]=id>0&&id<=32767?id:0;
    }
    client->pers.teamState.state = TEAM_ACTIVE;

	// toggle the teleport bit so the client knows to not lerp
	flags = ent->client->ps.eFlags & EF_TELEPORT_BIT;
	flags ^= EF_TELEPORT_BIT;
	flags |= (client->ps.eFlags & EF_VOTED);
	// clear everything but the persistant data

	ent->s.eFlags &= ~EF_MOUNTEDTANK;

	saved			= client->pers;
	savedSess		= client->sess;
	savedPing		= client->ps.ping;
	savedTeam		= client->ps.teamNum;
	// START	xkan, 8/27/2002
	savedSlotNumber	= client->botSlotNumber;
	// END		xkan, 8/27/2002

	for( i = 0 ; i < MAX_PERSISTANT ; i++ ) {
		persistant[i] = client->ps.persistant[i];
	}

    Client& clientObject = g_clientObjects[index];
	
	// Save authentication state before reset - authentication should persist across spawns
	// This prevents re-authentication on every team change, respawn, or spec target disconnect
	bool savedAuthenticated = clientObject.authenticated;
	bool savedAuthWarningShown = clientObject.authWarningShown;
	string savedAuthGuid = clientObject.authGuid;
	string savedAuthHwid = clientObject.authHwid;
	
	// Save revenge tracking - must persist across spawns for g_revenge feature
	int savedLastKilledByClient = client->lastkilledby_client;
	
	clientObject.reset();
	
	// Restore authentication state
	clientObject.authenticated = savedAuthenticated;
	clientObject.authWarningShown = savedAuthWarningShown;
	clientObject.authGuid = savedAuthGuid;
	clientObject.authHwid = savedAuthHwid;
	
	// Restore revenge tracking - player should remember who killed them even after respawn
	client->lastkilledby_client = savedLastKilledByClient;

	client->maxlivescalced = client->maxlivescalced;

	client->pers			= saved;
	client->sess			= savedSess;
	client->ps.ping			= savedPing;
	client->ps.teamNum		= savedTeam;
	// START	xkan, 8/27/2002
	client->botSlotNumber	= savedSlotNumber;
	// END		xkan, 8/27/2002

	for( i = 0 ; i < MAX_PERSISTANT ; i++ ) {
		client->ps.persistant[i] = persistant[i];
	}

	// increment the spawncount so the client will detect the respawn
	client->ps.persistant[PERS_SPAWN_COUNT]++;
	if( revived ) {
		client->ps.persistant[PERS_REVIVE_COUNT]++;
	}
	client->ps.persistant[PERS_TEAM] = client->sess.sessionTeam;
	client->ps.persistant[PERS_HWEAPON_USE] = 0;

	client->airOutTime = level.time + HOLDBREATHTIME;

	// clear entity values
	client->ps.stats[STAT_MAX_HEALTH] = client->pers.maxHealth;
	client->ps.eFlags = flags;
	// MrE: use capsules for AI and player
	//client->ps.eFlags |= EF_CAPSULE;

	ent->s.groundEntityNum = ENTITYNUM_NONE;
	ent->client = &level.clients[index];
	ent->takedamage = qtrue;
	ent->inuse = qtrue;
	ent->classname = "player";
	ent->r.contents = CONTENTS_BODY;

	ent->clipmask = MASK_PLAYERSOLID;

	// DHM - Nerve :: Init to -1 on first spawn;
	if ( !revived )
		ent->props_frame_state = -1;

	ent->die = player_die;
	ent->waterlevel = 0;
	ent->watertype = 0;
	ent->flags = 0;
	
	VectorCopy( playerMins, ent->r.mins );
	VectorCopy( playerMaxs, ent->r.maxs );

	// Ridah, setup the bounding boxes and viewheights for prediction
	VectorCopy( ent->r.mins, client->ps.mins );
	VectorCopy( ent->r.maxs, client->ps.maxs );
	
	client->ps.crouchViewHeight = CROUCH_VIEWHEIGHT;
	client->ps.standViewHeight = DEFAULT_VIEWHEIGHT;
	client->ps.deadViewHeight = DEAD_VIEWHEIGHT;
	
	client->ps.crouchMaxZ = client->ps.maxs[2] - (client->ps.standViewHeight - client->ps.crouchViewHeight);

	client->ps.runSpeedScale = 0.8;
	client->ps.sprintSpeedScale = 1.1;
	client->ps.crouchSpeedScale = 0.25;
	client->ps.weaponstate = WEAPON_READY;

	// Rafael
	client->pmext.sprintTime = int( SPRINTTIME );
	client->ps.sprintExertTime = 0;

	client->ps.friction = 1.0;
	// done.

	// TTimo
	// retrieve from the persistant storage (we use this in pmoveExt_t beause we need it in bg_*)
	client->pmext.bAutoReload = client->pers.bAutoReloadAux;
	// done

	client->ps.clientNum = index;

	trap_GetUsercmd( client - level.clients, &ent->client->pers.cmd );	// NERVE - SMF - moved this up here

	// DHM - Nerve :: Add appropriate weapons
	if ( !revived ) {
        qboolean update = (requestedClass != client->sess.latchPlayerType ||
            client->sess.playerType != client->sess.latchPlayerType) ? qtrue : qfalse;
        client->sess.playerType = client->sess.latchPlayerType;

        if (cvars::bg_rifleGrenadeWar.ivalue && client->sess.sessionTeam != TEAM_SPECTATOR) {
            const weapon_t rifle = BG_RifleWarWeapon(client->sess.sessionTeam, false);
            const weapon_t launcher = BG_RifleWarWeapon(client->sess.sessionTeam, true);
            if (client->sess.playerWeapon != rifle || client->sess.playerWeapon2 != launcher) update = qtrue;
            client->sess.playerWeapon = rifle;
            client->sess.playerWeapon2 = launcher;
        } else {
			if( G_IsWeaponDisabled( ent, (weapon_t)client->sess.latchPlayerWeapon, qtrue ) ) {
	            bg_playerclass_t* classInfo = BG_PlayerClassForPlayerState( &ent->client->ps );
				client->sess.latchPlayerWeapon = classInfo->classWeapons[0];
				update = qtrue;
			}

			if( client->sess.playerWeapon != client->sess.latchPlayerWeapon ) {
				client->sess.playerWeapon = client->sess.latchPlayerWeapon;
				update = qtrue;
			}

			if( G_IsWeaponDisabled( ent, (weapon_t)client->sess.playerWeapon, qtrue ) ) {
	            bg_playerclass_t* classInfo = BG_PlayerClassForPlayerState( &ent->client->ps );
				client->sess.playerWeapon = classInfo->classWeapons[0];
				update = qtrue;
			}

			client->sess.playerWeapon2 = client->sess.latchPlayerWeapon2;
        }

		if( update ) {
			ClientUserinfoChanged( index );
		}
	}

	// TTimo keep it isolated from spectator to be safe still
	if( client->sess.sessionTeam != TEAM_SPECTATOR ) {
		// Xian - Moved the invul. stuff out of SetWolfSpawnWeapons and put it here for clarity
		if (revived) {
			const int duration = g_fastres.integer == 1 ? g_fastResMsec.integer : 3000;
			client->ps.powerups[PW_INVULNERABLE] = duration <= 0 ? 0 :
				(level.time > INT_MAX - duration ? INT_MAX : level.time + duration);
		}
		else
			client->ps.powerups[PW_INVULNERABLE] = level.time + (g_spawnInvul.integer * 1000);

		// Reset damage tracking on fresh spawn (not revive)
		if (!revived) {
			G_ResetDamageTracking(ent);
			client->dropObjCount = 0;
		}
	}
	// End Xian

	G_UpdateCharacter( client );

	// important to do this before weapons are added to the bot
	//if (ent->r.svFlags & SVF_BOT)
	//{
	//	// Send the respawn event.
	//	if(!revived)
	//		Bot_Event_Spawn(client->ps.clientNum);
	//}

	SetWolfSpawnWeapons( client ); 
	
	// START	Mad Doctor I changes, 8/17/2002

	// JPW NERVE -- increases stats[STAT_MAX_HEALTH] based on # of medics in game
	AddMedicTeamBonus( client );

	// END		Mad Doctor I changes, 8/17/2002

	if( !revived ) {
		client->pers.cmd.weapon = ent->client->ps.weapon;
	}
// dhm - end

	// JPW NERVE ***NOTE*** the following line is order-dependent and must *FOLLOW* SetWolfSpawnWeapons() in multiplayer
	// AddMedicTeamBonus() now adds medic team bonus and stores in ps.stats[STAT_MAX_HEALTH].

	// Check if g_classesMaxHP provides a custom max HP for this class
	qboolean hasCustomMaxHP = qfalse;
	if ( g_classesMaxHP.string[0] ) {
		int classHP[NUM_PLAYER_CLASSES] = {0};
		int numScanned = sscanf( g_classesMaxHP.string, "%i %i %i %i %i",
			&classHP[PC_SOLDIER],
			&classHP[PC_MEDIC],
			&classHP[PC_ENGINEER],
			&classHP[PC_FIELDOPS],
			&classHP[PC_COVERTOPS] );
		if ( numScanned == NUM_PLAYER_CLASSES
		     && client->sess.playerType >= 0
		     && client->sess.playerType < NUM_PLAYER_CLASSES
		     && classHP[client->sess.playerType] > 0 )
		{
			hasCustomMaxHP = qtrue;
		}
	}

	if( !hasCustomMaxHP && client->sess.skill[SK_BATTLE_SENSE] >= 3 )
		// We get some extra max health, but don't spawn with that much
		ent->health = client->ps.stats[STAT_HEALTH] = client->ps.stats[STAT_MAX_HEALTH] - 15;
	else
		ent->health = client->ps.stats[STAT_HEALTH] = client->ps.stats[STAT_MAX_HEALTH];

	G_SetOrigin( ent, spawn_origin );
	VectorCopy( spawn_origin, client->ps.origin );

	// the respawned flag will be cleared after the attack and jump keys come up
	client->ps.pm_flags |= PMF_RESPAWNED;

	if( !revived ) {
		SetClientViewAngle( ent, spawn_angles );
	} else {
		//bani - #245 - we try to orient them in the freelook direction when revived
		vec3_t	newangle;

		newangle[YAW] = SHORT2ANGLE( ent->client->pers.cmd.angles[YAW] + ent->client->ps.delta_angles[YAW] );
		newangle[PITCH] = 0;
		newangle[ROLL] = 0;

		SetClientViewAngle( ent, newangle );
	}

	if( ent->client->sess.sessionTeam != TEAM_SPECTATOR ) {
		//G_KillBox( ent );
		trap_LinkEntity (ent);
	}

	client->respawnTime = level.timeCurrent;
	if (client->sess.sessionTeam == TEAM_SPECTATOR)
		client->inactivityTime = level.time + g_spectatorInactivity.integer * 1000;
	else
		client->inactivityTime = level.time + g_inactivity.integer * 1000;
	client->latched_buttons = 0;
	client->latched_wbuttons = 0;	//----(SA)	added

	// xkan, 1/13/2003 - reset death time
	client->deathTime = 0;

	if ( level.intermissiontime ) {
		MoveClientToIntermission( ent );
	} else {
		// fire the targets of the spawn point
		if ( !revived )
			G_UseTargets( spawnPoint, ent );
	}

	// run a client frame to drop exactly to the floor,
	// initialize animations and other things
	client->ps.commandTime = level.time - 100;
	ent->client->pers.cmd.serverTime = level.time;
	clientObject.think();

	// positively link the client, even if the command times are weird
	if ( ent->client->sess.sessionTeam != TEAM_SPECTATOR ) {
		BG_PlayerStateToEntityState( &client->ps, &ent->s, level.time, qtrue );
		VectorCopy( ent->client->ps.origin, ent->r.currentOrigin );
		trap_LinkEntity( ent );
	}

	// run the presend to set anything else
	ClientEndFrame( ent );

	// set idle animation on weapon
	ent->client->ps.weapAnim = ( ( ent->client->ps.weapAnim & ANIM_TOGGLEBIT ) ^ ANIM_TOGGLEBIT ) | PM_IdleAnimForWeapon( ent->client->ps.weapon );

	// clear entity state values
	BG_PlayerStateToEntityState( &client->ps, &ent->s, level.time, qtrue );

	// RF, start the scripting system
	if (!revived && client->sess.sessionTeam != TEAM_SPECTATOR) {
		// RF, call entity scripting event
		G_Script_ScriptEvent( ent, "playerstart", "" );
	}

	// Jaybird - reset shakeTime
	client->pers.shakeTime = level.time;

	// Jaybird - clear abused effect1Time >;]
	ent->s.effect1Time = 0;
	ent->s.effect2Time = 0;
	ent->s.effect3Time = 0;

	// Jaybird - clear PERS_JAYFLAGS
	ent->client->ps.persistant[PERS_JAYFLAGS1] = 0;
	ent->client->ps.persistant[PERS_JAYFLAGS2] = 0;

	// Jaybird - clear stealTime
	ent->stealTime = 0;
	ent->stealProgress = 0;

	// Jaybird - Reset (init) poison events
	G_ResetPoisonEvents(ent);

	// Note: We do NOT reset lastkilledby_client here on respawn.
	// The revenge feature requires remembering who killed you across respawns.
	// It's only reset when: 1) Player gets revenge (g_combat.cpp), 2) Player first connects (uninitialized)

	// Call Lua et_ClientSpawn callback
	G_LuaHook_ClientSpawn(ent - g_entities, revived, fromClientBegin, qtrue);
}


/*
===========
ClientDisconnect

Called when a player drops from the server.
Will not be called between levels.

This should NOT be called directly by any game logic,
call trap_DropClient(), which will call this and do
server system housekeeping.
============
*/
void ClientDisconnect( int clientNum ) {
    SEngine::clearClientDrop(clientNum);
    G_SurrenderRemoveClient(clientNum);
    mapvote::disconnect(clientNum);
    antirush::clientReset(clientNum);

	gentity_t	*ent;
	gentity_t	*flag=NULL;
	gitem_t		*item=NULL;
	vec3_t		launchvel;
	int			i;

	jxac::Server::clientDisconnect(clientNum);
	vpnblocker::clientDisconnect(clientNum);
	ent = g_entities + clientNum;
	if ( !ent->client ) {
		xmod::clearClientAuthentication(clientNum);
		return;
	}

	//////////////////////////////////////////////////////////////////////////
	// Notify omnibot that the entity is being deleted to properly invalidate
	// entity handles. This must be done before Bot_Event_ClientDisConnected
	// to prevent crashes when the bot library tries to access stale entity data.
	Bot_Event_EntityDeleted(ent);
	Bot_Event_ClientDisConnected(clientNum);
	//////////////////////////////////////////////////////////////////////////

	// Update client User record
    connectedUsers[clientNum]->timestamp = time( NULL );
    g_clientObjects[clientNum].xpBackup();

    connectedUsers[clientNum] = &User::BAD;

	G_RemoveClientFromFireteams( clientNum, qtrue, qfalse );
	G_RemoveFromAllIgnoreLists( clientNum );
	G_LeaveTank( ent, qfalse );

	// stop any following clients
	for ( i = 0 ; i < level.numConnectedClients ; i++ ) {
		flag = g_entities + level.sortedClients[i];
		if ( flag->client->sess.sessionTeam == TEAM_SPECTATOR
			&& flag->client->sess.spectatorState == SPECTATOR_FOLLOW
			&& flag->client->sess.spectatorClient == clientNum ) {
			StopFollowing( flag );
		}
		if ( flag->client->ps.pm_flags & PMF_LIMBO
			&& flag->client->sess.spectatorClient == clientNum ) {
			Cmd_FollowCycle_f( flag, 1 );
		}
	}

	// NERVE - SMF - remove complaint client
	for ( i = 0 ; i < level.numConnectedClients ; i++ ) {
		if ( flag->client->pers.complaintEndTime > level.time && flag->client->pers.complaintClient == clientNum ) {
			flag->client->pers.complaintClient = -1;
			flag->client->pers.complaintEndTime = -1;

			CPx( level.sortedClients[i], "complaint -2" );
			break;
		}
	}

	G_LeaveTeamMines(ent);
	G_FadeItems(ent, MOD_SATCHEL);

	// remove ourself from teamlists
	{
		mapEntityData_t	*mEnt;
		mapEntityData_Team_t *teamList;

		for( i = 0; i < 2; i++ ) {
			teamList = &mapEntityData[i];

			if((mEnt = G_FindMapEntityData(&mapEntityData[0], ent-g_entities)) != NULL) {
				G_FreeMapEntityData( teamList, mEnt );
			}

			mEnt = G_FindMapEntityDataSingleClient( teamList, NULL, ent->s.number, -1 );
			
			while( mEnt ) {
				mapEntityData_t	*mEntFree = mEnt;

				mEnt = G_FindMapEntityDataSingleClient( teamList, mEnt, ent->s.number, -1 );

				G_FreeMapEntityData( teamList, mEntFree );
			}
		}
	}

	// send effect if they were completely connected
	if ( ent->client->pers.connected == CON_CONNECTED 
		&& ent->client->sess.sessionTeam != TEAM_SPECTATOR
		&& !(ent->client->ps.pm_flags & PMF_LIMBO) ) {

		// They don't get to take powerups with them!
		// Especially important for stuff like CTF flags
		TossClientItems( ent );

		// New code for tossing flags
			if (ent->client->ps.powerups[PW_REDFLAG]) {
				item = BG_FindItem("Red Flag");
				if (!item)
					item = BG_FindItem("Objective");

				ent->client->ps.powerups[PW_REDFLAG] = 0;
			}
			if (ent->client->ps.powerups[PW_BLUEFLAG]) {
				item = BG_FindItem("Blue Flag");
				if (!item)
					item = BG_FindItem("Objective");

				ent->client->ps.powerups[PW_BLUEFLAG] = 0;
			}

			if( item ) {
				// OSP - fix for suicide drop exploit through walls/gates
				launchvel[0] = 0;//crandom()*20;
				launchvel[1] = 0;//crandom()*20;
				launchvel[2] = 0;//10+random()*10;

				flag = LaunchItem(item,ent->r.currentOrigin,launchvel,ent-g_entities);
				flag->s.modelindex2 = ent->s.otherEntityNum2;// JPW NERVE FIXME set player->otherentitynum2 with old modelindex2 from flag and restore here
				flag->message = ent->message;	// DHM - Nerve :: also restore item name
				// Clear out player's temp copies
				ent->s.otherEntityNum2 = 0;
				ent->message = NULL;
			}

		// OSP - Log stats too
		G_LogPrintf("WeaponStats: %s\n", G_createStats(ent, true));
	}

	G_LogPrintf( "ClientDisconnect: %i\n", clientNum );

	// Call Lua et_ClientDisconnect callback
	G_LuaHook_ClientDisconnect(clientNum);
	if (IsBot(ent) && ent->client->pers.botScriptName[0]) {
		ent->scriptName = NULL;
		ent->aiName = NULL;
		ent->r.svFlags &= ~SVF_POW;
	}

    // Jaybird - moved this here as the rest of this
    // function relies on client structure being sane.
    g_clientObjects[clientNum].reset();
	xmod::clearClientAuthentication(clientNum);

	trap_UnlinkEntity (ent);
	ent->s.modelindex = 0;
	ent->inuse = qfalse;
	ent->classname = "disconnected";
	ent->client->pers.connected = CON_DISCONNECTED;
	ent->client->ps.persistant[PERS_TEAM] = TEAM_FREE;
	i = ent->client->sess.sessionTeam;
	ent->client->sess.sessionTeam = TEAM_FREE;
	ent->active = qfalse;
	ent->r.svFlags &= ~SVF_BOT;
	trap_SetConfigstring( CS_PLAYERS + clientNum, "");
	level.csPlayersData[clientNum][0] = '\0';
	level.csPlayersDirty[clientNum] = qfalse;
	level.statusFlow[clientNum] = {};


	CalculateRanks();

	// OSP
	G_verifyMatchState(i);
	G_smvAllRemoveSingleClient(ent - g_entities);
	// OSP
}

// In just the GAME DLL, we want to store the groundtrace surface stuff,
// so we don't have to keep tracing.
void ClientStoreSurfaceFlags
( 
	int clientNum, 
	int surfaceFlags
)
{
	// Store the surface flags
	g_entities[clientNum].surfaceFlags = surfaceFlags;

}

bool G_IPFloodCheck(int clientNum, string left)
{
	int count = 0;
	int max = 3;
	char userinfo[MAX_INFO_STRING];

	for (int i = 0; i < level.numConnectedClients; i++) {
		if (i == clientNum) {
			continue;
		}

		trap_GetUserinfo(i, userinfo, sizeof(userinfo ));
		string right = Info_ValueForKey(userinfo, "ip");

		if (right == "localhost") {
			continue;
		}

		if (left == right) {
			if (++count > max) {
				return false;
			}
		}
	}

	return true;
}

