// cg_servercmds.c -- reliably sequenced text commands sent by the server
// these are processed at snapshot transition time, so there will definately
// be a valid snapshot this frame

#include <bgame/impl.h>
#include <bgame/command_wire.h>
#include <bgame/dynamite_fuse.h>
#include "cg_map_pool.h"
#include <cgame/client_command_transport.h>
#include <bgame/ncs_transport.h>
#include <cgame/jxac/jxac_client.h>
#include <cgame/xm_client_auth.h>
#include <cgame/xm_server_commands_handler.h>

#define SCOREPARSE_COUNT	9

void CG_LimboMenu_f();


static void CG_PrivateMessage( const char *from, const char *to, int sent, const char *message, qboolean sound ) {
	char header[2 * 64 + 32], body[MAX_STRING_CHARS + 3];
	Com_sprintf(header, sizeof(header), "%s^7 -> %s^7 (^5%d^7):", from, to, sent);
	Com_sprintf(body, sizeof(body), "^3%s", message);
	CG_AddToTeamChat(header, -1, -1);
	CG_AddToTeamChat(body, -1, -1);
	CG_Printf("%s\n", header);
	CG_Printf("%s\n", body);

	if (sound && cg_pmsounds.integer)
		trap_S_StartLocalSound(cgs.media.pmsound, CHAN_AUTO);
}

/*
=================
CG_ParseScores

=================
*/
// Gordon: NOTE: team doesnt actually signify team, think i was on drugs that day.....
static void CG_ParseScore( team_t team ) {
	int		i, j, k, powerups;
	int		numScores;
	int		offset;

	if( team == TEAM_AXIS ) {
		cg.numScores = 0;
		// A server-initiated update also makes the displayed scores current.
		cg.scoresRequestTime = cg.time;
		
		if (cgs.gametype != GT_WOLF_TDM) {
			cg.teamScores[0] = atoi( CG_Argv( 1 ) );
			cg.teamScores[1] = atoi( CG_Argv( 2 ) );
		}
		
		offset = 4;
	} else {
		offset = 2;
	}


	numScores = atoi( CG_Argv( offset - 1 ) );

	for(j = 0; j < numScores; j++) {
		i = cg.numScores;

		int clientNum = atoi( CG_Argv( offset + 0 + (j*9)) );
		if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
			clientNum = 0;
		}

		// Deduplicate: skip if this client is already in the scores list
		qboolean duplicate = qfalse;
		for ( k = 0; k < cg.numScores; k++ ) {
			if ( cg.scores[k].client == clientNum ) {
				duplicate = qtrue;
				break;
			}
		}
		if ( duplicate ) {
			continue;
		}

		cg.scores[i].client = clientNum;
		cg.scores[i].score = atoi(			CG_Argv( offset + 1 + (j*9)));
		cg.scores[i].ping = atoi(			CG_Argv( offset + 2 + (j*9)));
		cg.scores[i].time = atoi(			CG_Argv( offset + 3 + (j*9)));
		powerups = atoi(					CG_Argv( offset + 4 + (j*9)));
		cg.scores[i].playerClass = atoi(	CG_Argv( offset + 5 + (j*9)));
		cg.scores[i].respawnsLeft = atoi(	CG_Argv( offset + 6 + (j*9)));

		cgs.clientinfo[ cg.scores[i].client ].score = cg.scores[i].score;
		cgs.clientinfo[ cg.scores[i].client ].powerups = powerups;
		cgs.clientinfo[ cg.scores[i].client ].kills = atoi( CG_Argv( offset + 7 + (j*9)));
		cgs.clientinfo[ cg.scores[i].client ].deaths = atoi( CG_Argv( offset + 8 + (j*9)));

		cg.scores[i].team = cgs.clientinfo[cg.scores[i].client].team;

		cg.numScores++;
	}
}

/*
=================
CG_ParseTeamInfo

=================
*/
#define NUMARGS 6
static void CG_ParseTeamInfo( void ) {
	int		i;
	int		client;
	int		numSortedTeamPlayers;

	numSortedTeamPlayers = atoi( CG_Argv( 1 ) );
    if(numSortedTeamPlayers<0||numSortedTeamPlayers>MAX_CLIENTS)return;
    const int end=2+numSortedTeamPlayers*NUMARGS;
    if(trap_Argc()<end)return;
    char points[MAX_CLIENTS+4]={};
    if(trap_Argc()>end)Q_strncpyz(points,CG_Argv(end),sizeof(points));
    char minor[4*MAX_CLIENTS+4]={};
    if(trap_Argc()==end+2)Q_strncpyz(minor,CG_Argv(end+1),sizeof(minor));
    const bool hasMinor=!strncmp(minor,"ms:",3)&&strlen(minor+3)==size_t(4*numSortedTeamPlayers);
    const bool extended=!strncmp(points,"sp:",3)&&strlen(points+3)==size_t(numSortedTeamPlayers);

	for ( i = 0 ; i < numSortedTeamPlayers ; i++ ) {
		client = atoi( CG_Argv( i * NUMARGS + 2 ) );
        if(client<0||client>=MAX_CLIENTS)continue;
        char digits[5]={};
        if(hasMinor)memcpy(digits,minor+3+i*4,4);
        cgs.clientinfo[client].hudMinorSpawn=int(strtol(digits,nullptr,16))&32767;
        int spawn=extended?points[3+i]-'A':-1;
        // Zero is Auto Pick on older servers. Manual or resolved targets
        // are one-based, including the final slot on a sixteen-target map.
        cgs.clientinfo[client].hudSpawn=spawn>=0&&spawn<=MAX_MULTI_SPAWNTARGETS?spawn+1:0;

		cgs.clientinfo[	client ].location[0] =			atoi( CG_Argv( i * NUMARGS + 3 ) ) * 64;
		cgs.clientinfo[	client ].location[1] =			atoi( CG_Argv( i * NUMARGS + 4 ) ) * 64;
		cgs.clientinfo[	client ].location[2] =			atoi( CG_Argv( i * NUMARGS + 5 ) ) * 64;
		cgs.clientinfo[	client ].health =				atoi( CG_Argv( i * NUMARGS + 6 ) );
		cgs.clientinfo[	client ].powerups =				atoi( CG_Argv( i * NUMARGS + 7 ) );
	}
}

const char *CG_DisabledVoteMask(const char *info) {
	const char *disabledVotes = Info_ValueForKey(info, "voteFlags");
	if (!*disabledVotes) disabledVotes = Info_ValueForKey(info, "g_voteFlags");
	return va("%d", atoi(disabledVotes) & VOTING_DISABLED);
}

/*
================
CG_ParseServerinfo

This is called explicitly when the gamestate is first received,
and whenever the server updates any serverinfo flagged cvars
================
*/
void CG_ParseServerinfo( void ) {
	const char	*info;
	char	*mapname;

	info = CG_ConfigString( CS_SERVERINFO );
	cg_gameType.integer = cgs.gametype = (gametype_t)atoi( Info_ValueForKey( info, "g_gametype" ) );
	cgs.xpCycleLimit = atoi(Info_ValueForKey(info, "g_resetXPMapCount"));
	cg_antilag.integer = cgs.antilag = atoi( Info_ValueForKey( info, "g_antilag" ) );
	if ( !cgs.localServer ) {
		trap_Cvar_Set("g_gametype", va("%i", cgs.gametype));
		trap_Cvar_Set("g_antilag", va("%i", cgs.antilag));
		trap_Cvar_Update( &cg_antilag );
		trap_Cvar_Update( &cg_gameType );
	}
	cgs.timelimit = atof( Info_ValueForKey( info, "timelimit" ) );
	cgs.maxclients = atoi( Info_ValueForKey( info, "sv_maxclients" ) );
	mapname = Info_ValueForKey( info, "mapname" );
	Q_strncpyz( cgs.rawmapname, mapname, sizeof(cgs.rawmapname) );
	Com_sprintf( cgs.mapname, sizeof( cgs.mapname ), "maps/%s.bsp", mapname );

// prolly should parse all CS_SERVERINFO keys automagically, but I don't want to break anything that might be improperly set for wolf SP, so I'm just parsing MP relevant stuff here
	trap_Cvar_Set("g_redlimbotime",Info_ValueForKey(info,"g_redlimbotime"));
	cg_redlimbotime.integer = atoi( Info_ValueForKey(info,"g_redlimbotime") );
	trap_Cvar_Set("g_bluelimbotime",Info_ValueForKey(info,"g_bluelimbotime"));
	cg_bluelimbotime.integer = atoi( Info_ValueForKey(info,"g_bluelimbotime") );
	cgs.weaponRestrictions = atoi( Info_ValueForKey( info, "g_heavyWeaponRestriction" ) ) * 0.01f;


	cgs.minclients = atoi( Info_ValueForKey( info, "g_minGameClients" ) );		// NERVE - SMF -- OSP: overloaded for ready counts

	// TTimo - make this available for ingame_callvote	
	const char *mask = CG_DisabledVoteMask(info);
	if (!cgs.localServer) trap_Cvar_Set("g_voteFlags", mask);
	trap_Cvar_Set("cg_ui_voteFlags", authLevel.integer == RL_NONE ? mask : "0");
	
	// Parse custom weapon scripts directory for client-side weapon media loading
	Q_strncpyz( cgs.weaponScriptsDir, Info_ValueForKey( info, "g_weaponScriptsDir" ), sizeof(cgs.weaponScriptsDir) );
	
	// Parse g_spectatorNames for spectator name display like shoutcaster
	cgs.spectatorNames = atoi( Info_ValueForKey( info, "g_spectatorNames" ) );
}

/*
==================
CG_ParseWarmup
==================
*/
static void CG_ParseWarmup( void ) {
    const char* info = CG_ConfigString( CS_WARMUP );
    cg.warmupEndTime = atoi( info );
}

/*
==================
CG_ParseOIDInfo
==================
*/

oidInfo_t* CG_OIDInfoForEntityNum( int num ) {
	int i;
	
	for( i = 0; i < MAX_OID_TRIGGERS; i++ ) {
		if( cgs.oidInfo[ i ].entityNum == num ) {
			return &cgs.oidInfo[ i ];
		}
	}

	return NULL;
}

void CG_ParseOIDInfo( int num ) {
	const char* info;
	const char* cs;
	int index = num - CS_OID_DATA;

	info = CG_ConfigString( num );

	memset( &cgs.oidInfo[ index ], 0, sizeof( cgs.oidInfo[ 0 ] ) );

	if( !info || !*info ) {
		return;
	}

	cs = Info_ValueForKey( info, "s" );
	if( cs && *cs ) {
		cgs.oidInfo[ index ].spawnflags = atoi( cs );
	}

	cs = Info_ValueForKey( info, "cia" );
	if( cs && *cs ) {
		cgs.oidInfo[ index ].customimageidxallies = atoi( cs );
	}

	cs = Info_ValueForKey( info, "cix" );
	if( cs && *cs ) {
		cgs.oidInfo[ index ].customimageidxaxis = atoi( cs );
	}

	cs = Info_ValueForKey( info, "o" );
	if( cs && *cs ) {
		cgs.oidInfo[ index ].objflags = atoi( cs );
	}

	cs = Info_ValueForKey( info, "e" );
	if( cs && *cs ) {
		cgs.oidInfo[ index ].entityNum = atoi( cs );
	}

	cs = Info_ValueForKey( info, "n" );
	if( cs && *cs ) {
		Q_strncpyz( cgs.oidInfo[ index ].name, cs, sizeof( cgs.oidInfo[ 0 ].name ) );
	}

	cs = Info_ValueForKey( info, "K" );
	if( cs && *cs ) {
		Q_strncpyz( cgs.oidInfo[ index ].name, cs, sizeof( cgs.oidInfo[ 0 ].name ) );
	}

	cs = Info_ValueForKey( info, "x" );
	if( cs && *cs ) {
		cgs.oidInfo[ index ].origin[0] = atoi( cs );
	}

	cs = Info_ValueForKey( info, "y" );
	if( cs && *cs ) {
		cgs.oidInfo[ index ].origin[1] = atoi( cs );
	}

	cs = Info_ValueForKey( info, "z" );
	if( cs && *cs ) {
		cgs.oidInfo[ index ].origin[2] = atoi( cs );
	}
}

void CG_ParseOIDInfos( void ) {
	int i;

	for( i = 0; i < MAX_OID_TRIGGERS; i++ ) {
		CG_ParseOIDInfo( CS_OID_DATA + i );
	}
}

/*
==================
CG_ParseXmodinfo
Jaybird
==================
*/
static void CG_ReadTeamLimit(Cvar &limit, const char *wire, bool percent = false) {
	const size_t length = strlen(wire);
	if (!length) limit.set("-1");
	else if (percent || wire[length - 1] == 'p') limit.set(va("%d%%", atoi(wire)));
	else limit.set(wire);
}

void CG_ParseXmodinfo( void) {
    const char* const info = cgs.rpcsXmodinfo;

    // Version check (deferred from init since data arrives via RPCS)
    const char* jver = Info_ValueForKey( info, "jver" );
    if ( *jver && Q_stricmp( jver, XMOD_title )) {
        CG_Error( XMOD_namex " ^3Version Mismatch\n^xClient: ^1%s\n^xServer: ^2%s\n\n^3Usually ^3shutting ^3down ^3and ^3restarting ^3your ^3game ^3will ^3fix ^3this ^3problem. ^3If ^3it ^3persists, ^3contact ^3the ^3server ^3administrator ^3regarding ^3a ^3possible ^3server ^3misconfiguration.", XMOD_title, jver );
    }

    cvars::bg_bulletmode.set ( Info_ValueForKey( info, "0" ));
    cvars::bg_hitmode.set    ( Info_ValueForKey( info, "1" ));

    cvars::bg_ammoUnlimited.set      ( Info_ValueForKey( info, "2" ));
    cvars::bg_ammoFireDelayNudge.set ( Info_ValueForKey( info, "3" ));
    cvars::bg_ammoNextDelayNudge.set ( Info_ValueForKey( info, "4" ));

    const int fuseSeconds = dynamite::seconds(Info_ValueForKey(info, "5"));
    cvars::bg_dynamiteTime.set(fuseSeconds);
    cg.dynamiteTime = fuseSeconds * 1000;
    cvars::bg_glow.set           ( Info_ValueForKey( info, "6" ));
    // Older servers and demos have no laser flag. Clear any previous session.
    cvars::bg_laser.set(!strcmp(Info_ValueForKey(info, "lsr"), "1") ? 1 : 0);
    cvars::bg_misc.set           ( Info_ValueForKey( info, "7" ));
    cvars::bg_panzerWar.set      ( Info_ValueForKey( info, "8" ));
    cvars::bg_poisonSyringes.set ( Info_ValueForKey( info, "9" ));
    cvars::bg_skills.set         ( Info_ValueForKey( info, "a" ));
    cvars::bg_sniperWar.set      ( Info_ValueForKey( info, "b" ));
    cvars::bg_weapons.set        ( Info_ValueForKey( info, "c" ));
    cvars::bg_wolfrof.set        ( Info_ValueForKey( info, "d" ));

    cvars::bg_rifleGrenadeWar.set(Info_ValueForKey(info, "rgw"));
    cvar::Cvar *const limits[] = { &cvars::bg_maxSoldiers, &cvars::bg_maxMedics,
        &cvars::bg_maxEngineers, &cvars::bg_maxFieldOps, &cvars::bg_maxCovertOps };
    const char *const keys[] = { "sl", "f", "e", "g", "h" };
    const int percentMask = atoi(Info_ValueForKey(info, "cpct"));
    for (int c = 0; c < NUM_PLAYER_CLASSES; ++c) {
        CG_ReadTeamLimit(*limits[c], Info_ValueForKey(info, keys[c]), (percentMask & (1 << c)) != 0);
    }

	// Max weapons
	CG_ReadTeamLimit(cvars::bg_maxPanzers, Info_ValueForKey( info, "i" ));
	CG_ReadTeamLimit(cvars::bg_maxMG42s, Info_ValueForKey( info, "j" ));
	const char *mortarLimit = Info_ValueForKey(info, "mt");
	CG_ReadTeamLimit(cvars::bg_maxMortars, *mortarLimit ? mortarLimit : Info_ValueForKey(info, "k"));
	CG_ReadTeamLimit(cvars::bg_maxGrenLaunchers, Info_ValueForKey( info, "l" ));
	CG_ReadTeamLimit(cvars::bg_maxFlamers, Info_ValueForKey( info, "m" ));
	CG_ReadTeamLimit(cvars::bg_maxM97s, Info_ValueForKey( info, "n" ));
	CG_ReadTeamLimit(cvars::bg_maxPPSHs, Info_ValueForKey( info, "K" ));

    // Skill-5 cvar propagation.
    cvars::bg_sk5_battle.set    ( Info_ValueForKey( info, "o" ));
    cvars::bg_sk5_lightweap.set ( Info_ValueForKey( info, "p" ));
    cvars::bg_sk5_cvops.set     ( Info_ValueForKey( info, "q" ));
    cvars::bg_sk5_eng.set       ( Info_ValueForKey( info, "r" ));
    cvars::bg_sk5_fdops.set     ( Info_ValueForKey( info, "s" ));
    cvars::bg_sk5_medic.set     ( Info_ValueForKey( info, "t" ));
    cvars::bg_sk5_soldier.set   ( Info_ValueForKey( info, "u" ));

    // Keep the UI's read-only mirrors in sync with the parsed game settings.
    CG_UpdateUIRules(false);

    // Class Specific
    cvars::bg_covertops.set( Info_ValueForKey( info, "v" ));

    cvars::bg_fixedphysics.set    ( Info_ValueForKey( info, "w" ));
    cvars::bg_fixedphysicsfps.set ( Info_ValueForKey( info, "x" ));

    cvars::bg_proneDelay.set      ( Info_ValueForKey( info, "z" ));

    ammoTableNeedsUpdate = true;
    BG_updateAmmoTable();
}

/*
==================
CG_ParseXmodinfo2
Parse newer CVARs from CS_XMODINFO2 (overflow from CS_XMODINFO)
==================
*/
void CG_ParseXmodinfo2( void) {
    const char* const info = cgs.rpcsXmodinfo2;

    cvars::bg_doubleJump.set      ( Info_ValueForKey( info, "A" ));
    cvars::bg_djHeight.set        ( Info_ValueForKey( info, "B" ));
    const int crouchStand = atoi(Info_ValueForKey(info, "csd"));
    const int standCrouch = atoi(Info_ValueForKey(info, "scd"));
    if (crouchStand != cvars::bg_crouchStandDelay.ivalue || standCrouch != cvars::bg_standCrouchDelay.ivalue) {
        cvars::bg_crouchStandDelay.set(crouchStand);
        cvars::bg_standCrouchDelay.set(standCrouch);
        cg.lastPredictedCommand = 0;
        cg.backupStateTail = cg.backupStateTop;
        cg.lastPhysicsTime = -1;
    }
    cvars::bg_weaponsenable.set   ( Info_ValueForKey( info, "C" ));
    cgs.knifeOnly = atoi(Info_ValueForKey(info, "knife")) != 0;

    // g_noReload and g_noCharge synced for bgame
    cvars::g_noReload.set         ( Info_ValueForKey( info, "D" ));
    cvars::g_noCharge.set         ( Info_ValueForKey( info, "E" ));

    // g_spawnInvulNoClip for client-side prediction
    cvars::bg_spawnInvulNoClip.set( Info_ValueForKey( info, "F" ));

    // JXAC enabled status from server
    cvars::bg_jxacEnabled.set     ( Info_ValueForKey( info, "G" ));
    
    // JXAC feature flags - client checks these before sending data
    cvars::bg_jxacModuleScan.set  ( Info_ValueForKey( info, "H" ));
    cvars::bg_jxacAntiTamper.set  ( Info_ValueForKey( info, "I" ));

	// "K" is taken

    // Missile Cameras
    cgs.sv_missileCams = atoi( Info_ValueForKey( info, "L" ) );

    // Custom class max HP
    cgs.sv_customClassMaxHP = atoi( Info_ValueForKey( info, "M" ) );

}

/*
==================
CG_ParseWeaponScript
Parse weapon script data from an info string (received via RPCS server command)
==================
*/
static void CG_ParseWeaponScript( int weapon, const char* info ) {
    const char* val;

    if ( weapon < 0 || weapon >= WP_NUM_WEAPONS ) {
        return;
    }

    if (!BG_ParseWeaponScriptInfo(weapon, info)) return;

    // Parse display name
    val = Info_ValueForKey( info, "n" );
    if ( val[0] ) {
        Q_strncpyz( cgs.weaponScripts[weapon].name, val, sizeof(cgs.weaponScripts[weapon].name) );
    } else {
        cgs.weaponScripts[weapon].name[0] = '\0';
    }

    // Parse killMessage
    val = Info_ValueForKey( info, "k" );
    if ( val[0] ) {
        Q_strncpyz( cgs.weaponScripts[weapon].killMessage, val, sizeof(cgs.weaponScripts[weapon].killMessage) );
    } else {
        cgs.weaponScripts[weapon].killMessage[0] = '\0';
    }

    // Parse killMessage2
    val = Info_ValueForKey( info, "l" );
    if ( val[0] ) {
        Q_strncpyz( cgs.weaponScripts[weapon].killMessage2, val, sizeof(cgs.weaponScripts[weapon].killMessage2) );
    } else {
        cgs.weaponScripts[weapon].killMessage2[0] = '\0';
    }

    // Parse selfKillMessage
    val = Info_ValueForKey( info, "s" );
    if ( val[0] ) {
        Q_strncpyz( cgs.weaponScripts[weapon].selfKillMessage, val, sizeof(cgs.weaponScripts[weapon].selfKillMessage) );
    } else {
        cgs.weaponScripts[weapon].selfKillMessage[0] = '\0';
    }
}

/*
==================
CG_ParseWeaponScripts
Initialize weapon scripts (actual data arrives via "xcs w" server commands)
==================
*/
void CG_ParseWeaponScripts( void ) {
    int i;
    for ( i = 0; i < WP_NUM_WEAPONS; i++ ) {
        // Clear weapon script data - will be populated by "xcs w" server commands
        cgs.weaponScripts[i].name[0] = '\0';
        cgs.weaponScripts[i].killMessage[0] = '\0';
        cgs.weaponScripts[i].killMessage2[0] = '\0';
        cgs.weaponScripts[i].selfKillMessage[0] = '\0';
    }
}

/*
==================
CG_ParseSkillLevels
Jaybird
==================
*/
void CG_ParseSkillLevels( void ) {
	const char *info;
	char *str;
	int i;

	info = cgs.rpcsSkillLevels;
	if (!*info)
		return;

	for (i = 0; i < SK_NUM_SKILLS; i++) {
		str = Info_ValueForKey(info, va("skill_%i", i));

		sscanf(str, "%i %i %i %i %i",
			&skillLevels[i][1],
			&skillLevels[i][2],
			&skillLevels[i][3],
			&skillLevels[i][4],
            &skillLevels[i][5]);
	}
}

/*
==================
CG_ParseWolfinfo

NERVE - SMF
==================
*/
void CG_ParseWolfinfo( void ) {
	const char* info = CG_ConfigString( CS_WOLFINFO );

	cgs.currentRound = atoi( Info_ValueForKey( info, "g_currentRound" ) );
	cgs.nextTimeLimit = atof( Info_ValueForKey( info, "g_nextTimeLimit" ) );
	cgs.gamestate = (gamestate_t)atoi( Info_ValueForKey( info, "gamestate" ) );
	cgs.currentCampaign = Info_ValueForKey( info, "g_currentCampaign" );
	cgs.currentCampaignMap = atoi( Info_ValueForKey( info, "g_currentCampaignMap" ) );

	if (!cgs.localServer)
		cvars::gameState.set( cgs.gamestate );
}

/*
==================
CG_ParseSpawns
==================
*/
void CG_ParseSpawns( void ) {
	const char *info;
	const char *s;
	int i;
	int newteam;

	info = CG_ConfigString( CS_MULTI_INFO );
	s = Info_ValueForKey( info, "numspawntargets" );

	if ( !s || !strlen( s ) )
		return;

	// first index is for autopicking
	Q_strncpyz( cg.spawnPoints[0], CG_TranslateString( "Auto Pick" ), MAX_SPAWNDESC );

	cg.spawnCount = atoi( s ) + 1;

	for ( i = 1; i < cg.spawnCount; i++ ) {
		info = CG_ConfigString( CS_MULTI_SPAWNTARGETS + i - 1 );

		s = Info_ValueForKey( info, "spawn_targ" );

		if ( !s || !strlen( s ) )
			return;

		Q_strncpyz( cg.spawnPoints[i], CG_TranslateString( s ), MAX_SPAWNDESC );

		s = Info_ValueForKey( info, "x" );
		if ( !s || !strlen( s ) )
			return;
		cg.spawnCoordsUntransformed[i][0] = cg.spawnCoords[i][0] = atof( s );

		s = Info_ValueForKey( info, "y" );
		if ( !s || !strlen( s ) )
			return;
		cg.spawnCoordsUntransformed[i][1] =cg.spawnCoords[i][1] = atof( s );

		if( cgs.ccLayers ) {
			s = Info_ValueForKey( info, "z" );
			if ( !s || !strlen( s ) )
			return;
			cg.spawnCoordsUntransformed[i][2] = cg.spawnCoords[i][2] = atof( s );
		}

		CG_TransformToCommandMapCoord( &cg.spawnCoords[i][0], &cg.spawnCoords[i][1] );

		s = Info_ValueForKey( info, "t" );

		newteam = atoi(s);
		if(cg.spawnTeams[i] != newteam) {
			cg.spawnTeams_old[i] = cg.spawnTeams[i];
			cg.spawnTeams_changeTime[i] = cg.time;
			cg.spawnTeams[i] = (team_t)newteam;
		}

		s = Info_ValueForKey( info, "c" );
		cg.spawnPlayerCounts[i] = atoi(s);
	}
}

/*
=====================
CG_ParseScreenFade
=====================
*/
static void CG_ParseScreenFade( void ) {
	const char	*info;
	char *token;

	info = CG_ConfigString( CS_SCREENFADE );

	token = COM_Parse( (char **)&info );
	cgs.fadeAlpha = atof( token );

	token = COM_Parse( (char **)&info );
	cgs.fadeStartTime = atoi( token );
	token = COM_Parse( (char **)&info );
	cgs.fadeDuration = atoi( token );

	if (cgs.fadeStartTime + cgs.fadeDuration < cg.time) {
		cgs.fadeAlphaCurrent = cgs.fadeAlpha;
	}
}


/*
==============
CG_ParseFog
	float near dist
	float far dist
	float density
	float[3] r,g,b
	int		time
==============
*/
static void CG_ParseFog( void ) {
	const char	*info;
	char *token;
	float	ne, fa, r, g, b, density;
	int		time;

	info = CG_ConfigString( CS_FOGVARS );

	token = COM_Parse( (char **)&info );	ne = atof(token);
	token = COM_Parse( (char **)&info );	fa = atof(token);
	token = COM_Parse( (char **)&info );	density = atof(token);
	token = COM_Parse( (char **)&info );	r = atof(token);
	token = COM_Parse( (char **)&info );	g = atof(token);
	token = COM_Parse( (char **)&info );	b = atof(token);
	token = COM_Parse( (char **)&info );	time = atoi(token);

	if(fa) {	// far of '0' from a target_fog means "return to map fog"
		trap_R_SetFog(FOG_SERVER, (int)ne, (int)fa, r, g, b, density+.1);
		trap_R_SetFog(FOG_CMD_SWITCHFOG, FOG_SERVER, time, 0, 0, 0, 0);
	}
	else
		trap_R_SetFog(FOG_CMD_SWITCHFOG, FOG_MAP, time, 0, 0, 0, 0);
}

static void CG_ParseGlobalFog( void ) {
	const char	*info;
	char		*token;
	qboolean	restore;
	float		r, g, b, depthForOpaque;
	int			duration;

	info = CG_ConfigString( CS_GLOBALFOGVARS );

	token = COM_Parse( (char **)&info );	restore = (qboolean)atoi(token);
	token = COM_Parse( (char **)&info );	duration = atoi(token);

	if( restore ) {
		trap_R_SetGlobalFog( qtrue, duration, 0.f, 0.f, 0.f, 0 );
	} else {
    	token = COM_Parse( (char **)&info );	r = atof(token);
		token = COM_Parse( (char **)&info );	g = atof(token);
		token = COM_Parse( (char **)&info );	b = atof(token);
		token = COM_Parse( (char **)&info );	depthForOpaque = atof(token);

		trap_R_SetGlobalFog( qfalse, duration, r, g, b, depthForOpaque );
	}
}

// Parse server version info (for demo playback compatibility)
void CG_ParseServerVersionInfo(const char *pszVersionInfo)
{
	// This will expand to a tokenized string, eventually but for
	// now we only need to worry about 1 number :)
	cgs.game_versioninfo = atoi(pszVersionInfo);
}

// Parse reinforcement offsets
void CG_ParseReinforcementTimes(const char *pszReinfSeedString)
{
	const char *tmp = pszReinfSeedString, *tmp2;
	unsigned int i, j, dwOffset[TEAM_NUM_TEAMS];

#define GETVAL(x,y) if((tmp = strchr(tmp, ' ')) == NULL) return; x = atoi(++tmp)/y;

	dwOffset[TEAM_ALLIES] = atoi(pszReinfSeedString) >> REINF_BLUEDELT;
	GETVAL(dwOffset[TEAM_AXIS], (1 << REINF_REDDELT));
	tmp2 = tmp;

	for(i=TEAM_AXIS; i<=TEAM_ALLIES; i++) {
		tmp = tmp2;
		for(j=0; j<MAX_REINFSEEDS; j++) {
			if(j == dwOffset[i]) {
				GETVAL(cgs.aReinfOffset[i], aReinfSeeds[j]);
				cgs.aReinfOffset[i] *= 1000;
				break;
			}
			{ unsigned int dwDummy; GETVAL(dwDummy, 1); (void)dwDummy; }
		}
	}
}


/*
================
CG_SetConfigValues

Called on load to set the initial values from configure strings
================
*/
void CG_SetConfigValues( void ) {
	CG_ParseDeathmatchInfo(CG_ConfigString(CS_MULTI_INFO));
	cgs.levelStartTime = atoi( CG_ConfigString( CS_LEVEL_START_TIME ) );
	cgs.intermissionStartTime = atoi( CG_ConfigString( CS_INTERMISSION_START_TIME ) );		
	cg.warmupEndTime = atoi( CG_ConfigString( CS_WARMUP ) );

	// rain - set all of this crap in cgs - it won't be set if it doesn't
	// change, otherwise.  consider:
	// vote was called 5 minutes ago for 'Match Reset'.  you connect.
	// you're sent that value for CS_VOTE_STRING, but ignore it, so
	// you have nothing to use if another 'Match Reset' vote is called
	// (no update will be sent because the string will be the same.)

	cgs.voteTime = atoi(CG_ConfigString(CS_VOTE_TIME));
	cgs.voteYes = atoi(CG_ConfigString(CS_VOTE_YES));
	cgs.voteNo = atoi(CG_ConfigString(CS_VOTE_NO));
	Q_strncpyz(cgs.voteString, CG_ConfigString(CS_VOTE_STRING), sizeof(cgs.voteString));

	cg.teamFirstBlood = atoi(CG_ConfigString(CS_FIRSTBLOOD));
	// rain - yes, the order is this way on purpose. not my fault!
	cg.teamWonRounds[1] = atoi(CG_ConfigString(CS_ROUNDSCORES1));
	cg.teamWonRounds[0] = atoi(CG_ConfigString(CS_ROUNDSCORES2));

	// OSP
	CG_ParseServerVersionInfo(CG_ConfigString(CS_VERSIONINFO));
	CG_ParseReinforcementTimes(CG_ConfigString(CS_REINFSEEDS));
	// OSP
}

/*
=====================
CG_NcsResourceRegister
Register a model/sound/shader/skin/character from NCS data.
Called when an NCS entry is updated via server command.
=====================
*/
static void CG_NcsResourceRegister( int ncsIndex ) {
	const char *data = CG_NcsConfigString( ncsIndex );
	// Empty entries also remove a fireteam. Rebuild client membership pointers
	// before the resource-only empty-string guard below.
	if ( ncsIndex >= NCS_FIRETEAMS && ncsIndex < NCS_FIRETEAMS + MAX_FIRETEAMS ) {
		CG_ParseFireteams();
		return;
	}
	if ( !data[0] ) {
		return;
	}

	if ( ncsIndex >= NCS_MODELS && ncsIndex < NCS_MODELS + MAX_MODELS ) {
		cgs.gameModels[ ncsIndex - NCS_MODELS ] = trap_R_RegisterModel( data );
		return;
	}
	if ( ncsIndex >= NCS_SOUNDS && ncsIndex < NCS_SOUNDS + MAX_SOUNDS ) {
		if ( data[0] != '*' ) {
			if ( !strstr( data, ".wav" ) )
				CG_SoundScriptPrecache( data );
			else
				cgs.gameSounds[ ncsIndex - NCS_SOUNDS ] = trap_S_RegisterSound( data, qfalse );
		}
		return;
	}
	if ( ncsIndex >= NCS_SHADERS && ncsIndex < NCS_SHADERS + MAX_CS_SHADERS ) {
		int si = ncsIndex - NCS_SHADERS;
		cgs.gameShaders[si] = (data[0] == '*')
			? trap_R_RegisterShader( data + 1 )
			: trap_R_RegisterShaderNoMip( data );
		Q_strncpyz( cgs.gameShaderNames[si], data[0] == '*' ? data + 1 : data, MAX_QPATH );
		return;
	}
	if ( ncsIndex == NCS_SHADERSTATE ) {
		CG_ShaderStateChanged();
		return;
	}
	if ( ncsIndex >= NCS_SKINS && ncsIndex < NCS_SKINS + MAX_CS_SKINS ) {
		cgs.gameModelSkins[ ncsIndex - NCS_SKINS ] = trap_R_RegisterSkin( data );
		return;
	}
	if ( ncsIndex >= NCS_CHARACTERS && ncsIndex < NCS_CHARACTERS + MAX_CHARACTERS ) {
		if ( !BG_FindCharacter( data ) ) {
			int ci = ncsIndex - NCS_CHARACTERS;
			cgs.gameCharacters[ci] = BG_FindFreeCharacter( data );
			Q_strncpyz( cgs.gameCharacters[ci]->characterFile, data, sizeof(cgs.gameCharacters[ci]->characterFile) );
			if ( !CG_RegisterCharacter( data, cgs.gameCharacters[ci] ) ) {
				CG_Printf( "^1ERROR: CG_NcsResourceRegister: failed to load character '%s'\n", data );
			}
		}
		return;
	}
	if ( ncsIndex >= NCS_MULTI_SPAWNTARGETS && ncsIndex < NCS_MULTI_SPAWNTARGETS + MAX_MULTI_SPAWNTARGETS ) {
		CG_ParseSpawns();
		return;
	}
	if ( ncsIndex >= NCS_OID_DATA && ncsIndex < NCS_OID_DATA + MAX_OID_TRIGGERS ) {
		CG_ParseOIDInfo( CS_OID_DATA + (ncsIndex - NCS_OID_DATA) );
		return;
	}
}

/*
=====================
CG_ShaderStateChanged
=====================
*/
void CG_ShaderStateChanged(void) {
	char originalShader[MAX_QPATH];
	char newShader[MAX_QPATH];
	char timeOffset[16];
	const char *o;
	char *n;
    char *t;

	o = CG_ConfigString( CS_SHADERSTATE );
	while (o && *o) {
		n = (char*)strstr(o, "=");
		if (n && *n) {
			strncpy(originalShader, o, n-o);
			originalShader[n-o] = 0;
			n++;
			t = strstr(n, ":");
			if (t && *t) {
				strncpy(newShader, n, t-n);
				newShader[t-n] = 0;
			} else {
				break;
			}
			t++;
			o = strstr(t, "@");
			if (o) {
				strncpy(timeOffset, t, o-t);
				timeOffset[o-t] = 0;
				o++;
				trap_R_RemapShader( cgs.gameShaderNames[atoi(originalShader)], 
									cgs.gameShaderNames[atoi(newShader)], 
									timeOffset );
			}
		} else {
			break;
		}
	}
}

/*
===============
CG_ChargeTimesChanged
===============
*/
void CG_ChargeTimesChanged( void ) {
	const char *info;

	// RPCS: Read charge times from RPCS buffer instead of configstring
	info = cgs.rpcsChargeTimes;

	cg.soldierChargeTime[0] = atoi(Info_ValueForKey( info, "axs_sld" ));
	cg.soldierChargeTime[1] = atoi(Info_ValueForKey( info, "ald_sld" ));
	cg.medicChargeTime[0] = atoi(Info_ValueForKey( info, "axs_mdc" ));
	cg.medicChargeTime[1] = atoi(Info_ValueForKey( info, "ald_mdc" ));
	cg.engineerChargeTime[0] = atoi(Info_ValueForKey( info, "axs_eng" ));
	cg.engineerChargeTime[1] = atoi(Info_ValueForKey( info, "ald_eng" ));
	cg.ltChargeTime[0] = atoi(Info_ValueForKey( info, "axs_lnt" ));
	cg.ltChargeTime[1] = atoi(Info_ValueForKey( info, "ald_lnt" ));
	cg.covertopsChargeTime[0] = atoi(Info_ValueForKey( info, "axs_cvo" ));
	cg.covertopsChargeTime[1] = atoi(Info_ValueForKey( info, "ald_cvo" ));
}

/*
================
CG_ConfigStringModified

================
*/
static
void CG_ConfigStringModified( void )
{
    string sindex;
    Engine::argv( 1, sindex );
    const int index = atoi( sindex.c_str() );

    // get the gamestate from the client system, which will have the
    // new configstring already integrated
    trap_GetGameState( &cgs.gameState );

    // look up the individual string that was modified
    const char* const csval = CG_ConfigString( index );

    // do something with it if necessary
    switch (index) {
        case CS_MUSIC:
            CG_StartMusic();
            return;

        case CS_MUSIC_QUEUE:
            CG_QueueMusic();
            return;

        case CS_SYSTEMINFO:
            CG_ReadSnapshotRate();
            break;
        case CS_SERVERINFO:
            CG_ParseServerinfo();
            return;

        case CS_WARMUP:
            CG_ParseWarmup();
            return;

        case CS_WOLFINFO:
            CG_ParseWolfinfo();
            return;

        case CS_MULTI_INFO:
            CG_ParseDeathmatchInfo(csval);
            return;

        case CS_FIRSTBLOOD:
            cg.teamFirstBlood = atoi( csval );
            return;

        case CS_ROUNDSCORES1:
            cg.teamWonRounds[1] = atoi( csval );
            return;

        case CS_ROUNDSCORES2:
            cg.teamWonRounds[0] = atoi( csval );
            return;

        case CS_VERSIONINFO:
            CG_ParseServerVersionInfo( csval ); // OSP - set versioning info for older demo playback
            return;

        case CS_REINFSEEDS:
            CG_ParseReinforcementTimes( csval ); // OSP - set reinforcement times for each team
            return;

        case CS_LEVEL_START_TIME:
            cgs.levelStartTime = atoi( csval );
            return;

        case CS_INTERMISSION_START_TIME:
            cgs.intermissionStartTime = atoi( csval );
            return;

        case CS_VOTE_TIME:
            cgs.voteTime = atoi( csval );
            cgs.voteModified = qtrue;
            return;

        case CS_VOTE_YES:
            cgs.voteYes = atoi( csval );
            cgs.voteModified = qtrue;
            return;

        case CS_VOTE_NO:
            cgs.voteNo = atoi( csval );
            cgs.voteModified = qtrue;
            return;

        case CS_VOTE_STRING:
            Q_strncpyz( cgs.voteString, csval, sizeof( cgs.voteString ) );
            return;

        case CS_INTERMISSION:
            cg.intermissionStarted = (qboolean)atoi( csval );
            return;

        case CS_SCREENFADE:
            CG_ParseScreenFade();
            return;

        case CS_FOGVARS:
            CG_ParseFog();
            return;

        case CS_SERVERTOGGLES:
            cg.server_settings = atoi( csval );
            return;

        case CS_GLOBALFOGVARS:
            CG_ParseGlobalFog();
            return;

        // CS_SHADERSTATE is NCS-managed (sent via "ncs" commands)
        // CS_CHARGETIMES and CS_FILTERCAMS moved to RPCS ("xcs c" and "xcs f")

        case CS_SKYBOXORG:
            CG_ParseSkyBox();
            return;

        default:
            break;
    }

    // CS_MULTI_SPAWNTARGETS, CS_OID_DATA, CS_FIRETEAMS are NCS-managed
    // (sent via "ncs" commands, handled in CG_NcsResourceRegister)

    // CS_MODELS, CS_SOUNDS, CS_SHADERS, CS_SHADERSTATE, CS_SKINS, CS_CHARACTERS
    // are NCS-managed (sent via "ncs" commands, not engine configstrings)

    if (index >= CS_PLAYERS && index < CS_PLAYERS+MAX_CLIENTS) {
        CG_NewClientInfo( index - CS_PLAYERS );
        return;
    }

    if (index >= CS_DLIGHTS && index < CS_DLIGHTS+MAX_DLIGHT_CONFIGSTRINGS) {
        // FIXME - dlight changes ignored!
        return;
    }

    if (index >= CS_TAGCONNECTS && index < CS_TAGCONNECTS + MAX_TAGCONNECTS) {
        CG_ParseTagConnect( index );
        return;
    }

    // CS_AXIS_MAPS_XP and CS_ALLIED_MAPS_XP moved to RPCS ("xcs a/b")
}

// Jaybird - icons support
static qhandle_t CG_ChatIcon(int index) {
    switch (index) {
    case TEAM_AXIS:
        return cgs.media.axisFlag;
    case TEAM_ALLIES:
         return cgs.media.alliedFlag;
    case TEAM_SPECTATOR: // Overloaded for death icon support
        return cgs.media.limboTeamButtonSpec;
    case 4: // Overloaded for information
        return cgs.media.pmImages[PM_MESSAGE];
    case 5: // Overloaded for death icon
        return cgs.media.scoreEliminatedShader;
    default:
        break;
    }
    return -1;
}

/*
=======================
CG_AddToTeamChat
Jaybird - made it public
=======================
*/
void CG_AddToTeamChat( const char *str, int clientnum, int teamnum ) {
    if (cg_teamChatHeight.integer <= 0 || cg_teamChatTime.integer <= 0) {
        cgs.teamChatPos = cgs.teamLastChatPos = 0;
        return;
    }

    // One slot per message. Only the renderer knows the active font and HUD width.
    const int slot = cgs.teamChatPos % TEAMCHAT_HEIGHT;
    Q_strncpyz(cgs.teamChatMsgs[slot], str, sizeof(cgs.teamChatMsgs[slot]));
    cgs.teamChatMsgTimes[slot] = cg.time;
    cgs.teamChatMsgTeams[slot] = clientnum >= 0 && clientnum < MAX_CLIENTS
        ? cgs.clientinfo[clientnum].team : TEAM_FREE;
    cgs.teamChatMsgIcons[slot] = CG_ChatIcon(teamnum);

    ++cgs.teamChatPos;
    cgs.teamLastChatPos = max(cgs.teamLastChatPos, cgs.teamChatPos - TEAMCHAT_HEIGHT);
}

/*
=======================
CG_AddToNotify

=======================
*/
void CG_AddToNotify( const char *str ) {
	int len;
	char *p, *ls;
	int lastcolor;
	int chatHeight;
	float	notifytime;
	char var[MAX_TOKEN_CHARS];

	trap_Cvar_VariableStringBuffer( "con_notifytime", var, sizeof( var ) );
	notifytime = atof( var ) * 1000;

	chatHeight = NOTIFY_HEIGHT;

	if (chatHeight <= 0 || notifytime <= 0) {
		// team chat disabled, dump into normal chat
		cgs.notifyPos = cgs.notifyLastPos = 0;
		return;
	}

	len = 0;

	p = cgs.notifyMsgs[cgs.notifyPos % chatHeight];
	*p = 0;

	lastcolor = '7';

	ls = NULL;
	while (*str) {
		if (len > NOTIFY_WIDTH - 1 || p - cgs.notifyMsgs[cgs.notifyPos % chatHeight] >= (int)sizeof(cgs.notifyMsgs[0]) - 3 || (*str == '\n' && (*(str + 1) != 0)) ) {
			if (ls) {
				str -= (p - ls);
				str++;
				p -= (p - ls);
			}
			*p = 0;

			cgs.notifyMsgTimes[cgs.notifyPos % chatHeight] = cg.time;

			cgs.notifyPos++;
			p = cgs.notifyMsgs[cgs.notifyPos % chatHeight];
			*p = 0;
			*p++ = Q_COLOR_ESCAPE;
			*p++ = lastcolor;
			len = 0;
			ls = NULL;
		}

		if ( Q_IsColorString( str ) ) {
			*p++ = *str++;
			lastcolor = *str;
			*p++ = *str++;
			continue;
		}
		if (*str == ' ') {
			ls = p;
		}
		while (*str == '\n') {
      // TTimo gcc warning: value computed is not used
      // was *str++;
			str++;
		}

		if ( *str ) {
			*p++ = *str++;
			len++;
		}
	}
	*p = 0;

	cgs.notifyMsgTimes[cgs.notifyPos % chatHeight] = cg.time;
	cgs.notifyPos++;

	if (cgs.notifyPos - cgs.notifyLastPos > chatHeight)
		cgs.notifyLastPos = cgs.notifyPos - chatHeight;
}

/*
===============
CG_MapRestart

The server has issued a map_restart, so the next snapshot
is completely new and should not be interpolated to.

A tournement restart will clear everything, but doesn't
require a reload of all the media
===============
*/
static void CG_MapRestart( void ) {
	trap_Cvar_Set("ui_cmdReset", va("%d", trap_Milliseconds()));
    trap_Cvar_Set("cg_spawnTimer_set", "-1");
	if ( cg_showmiss.integer ) {
		CG_Printf( "CG_MapRestart\n" );
	}

	memset(&cg.lastWeapSelInBank[0], 0, MAX_WEAP_BANKS_MP * sizeof(int));	// clear weapon bank selections

	cg.numbufferedSoundScripts = 0;
	cg.clientInfoReceived = qfalse;	// reset so first CS_PLAYERS update doesn't trigger skill announcements
	cg.numScores = 0;
	cg.scoresRequestTime = 0;
	for ( auto &ci : cgs.clientinfo ) {
		ci.score = ci.kills = ci.deaths = 0;
	}
    // map_restart keeps the module loaded; clear removed script overrides
    // before the server resends the current weapon definitions.
    BG_InitWeaponScriptState();
    CG_ParseWeaponScripts();
    BG_updateAmmoTable();

	// Jaybird - bp
	cg.bPrintTime = 0;
	cg.centerPrintTime = 0;	// reset centerprint counter so previous messages don't re-appear
	cg.itemPickupTime = 0;	// reset item pickup counter so previous messages don't re-appear
	cg.cursorHintFade = 0;	// reset cursor hint timer

	// DHM - Nerve :: Reset complaint system
	cgs.complaintClient = -1;
	cgs.complaintEndTime = 0;

	CG_LimboPanel_RequestObjective();

	// (SA) clear zoom (so no warpies)
	cg.zoomedBinoc = qfalse;
	cg.zoomedScope = qfalse;
	cg.zoomTime = 0;
	cg.zoomval = 0;

	cgs.complaintEndTime = 0;
	cgs.invitationEndTime = 0;
	cgs.applicationEndTime = 0;
	cgs.propositionEndTime = 0;
	cgs.autoFireteamEndTime = 0;
	cgs.autoFireteamCreateEndTime = 0;

	// reset fog to world fog (if present)
	trap_R_SetFog(FOG_CMD_SWITCHFOG, FOG_MAP,20,0,0,0,0);

	// clear pmext
	memset( &cg.pmext, 0, sizeof(cg.pmext) );

	cg.pmext.bAutoReload = (cg_autoReload.integer > 0) ? qtrue : qfalse;

	numSplinePaths = 0;
	numPathCorners = 0;
	cg.numOIDtriggers2 = 0;

	cgs.fadeStartTime = 0;
	cgs.fadeAlpha = 0;
	trap_Cvar_Set( "cg_letterbox", "0" );

	CG_ParseWolfinfo();

	CG_ParseEntitiesFromString();

	CG_LoadObjectiveData();

	CG_InitLocalEntities();
	CG_InitMarkPolys();

	cg.editingSpeakers = qfalse;

	BG_BuildSplinePaths();

	InitSmokeSprites();

	//Rafael particles
	CG_ClearParticles ();

	// Ridah, trails
//	CG_ClearTrails ();
	// done.

	// Ridah
	CG_ClearFlameChunks ();
	CG_SoundInit ();
	// done.

	cg.intermissionStarted = qfalse;
	cg.lightstylesInited = qfalse;
	cg.mapRestart = qtrue;
    cgs.rpcsRoundAwards[0] = 0;
	cg.timelimitWarnings = 0;
	cgs.voteTime = 0;
	cgs.dumpStatsTime = 0;

	CG_StartMusic();

	trap_S_ClearLoopingSounds();
	trap_S_ClearSounds( qfalse );
	
	// ydnar
	trap_R_ClearDecals();
	
	cg.latchAutoActions = qfalse;
	cg.latchVictorySound = qfalse;			// NERVE - SMF
// JPW NERVE -- reset render flags
	cg_fxflags = 0;
// jpw
	
	// we really should clear more parts of cg here and stop sounds
	cg.v_dmg_time = 0;
	cg.v_noFireTime = 0;
	cg.v_fireTime = 0;

	cg.filtercams = cgs.rpcsFilterCams[0] ? (atoi( cgs.rpcsFilterCams ) ? qtrue : qfalse) : qfalse;

	if ( cgs.rpcsChargeTimes[0] ) {
		CG_ChargeTimesChanged();
	}

	CG_ParseFireteams();

	CG_ParseOIDInfos();

	CG_InitPM();

	CG_ParseSpawns();

	CG_ParseTagConnects();

	trap_Cvar_Set("cg_thirdPerson", "0");

    molotov::restart();
}
// NERVE - SMF


#define MAX_VOICEFILES		8

// TAT - 10/28/2002 we've got some really big VO files now
#define MAX_VOICEFILESIZE	32768
#define MAX_VOICECHATS		272
// TAT - NOTE: If we're worried about space - do we really need 96 possible sounds for any one chat?
//			I think this is used to allow multiple sound clips for one command, so do we need 96 available selection sounds?
#define MAX_VOICESOUNDS		32

#define MAX_CHATSIZE		64
#define MAX_HEADMODELS		64

typedef struct voiceChat_s
{
	char id[64];
	int numSounds;
	sfxHandle_t sounds[MAX_VOICESOUNDS];
	char chats[MAX_VOICESOUNDS][MAX_CHATSIZE];
	qhandle_t	sprite[MAX_VOICESOUNDS];		// DHM - Nerve
} voiceChat_t;

typedef struct voiceChatList_s
{
	char name[64];
	int gender;
	int numVoiceChats;
	voiceChat_t voiceChats[MAX_VOICECHATS];
} voiceChatList_t;

typedef struct headModelVoiceChat_s
{
	char headmodel[64];
	int voiceChatNum;
} headModelVoiceChat_t;

static CGameMapPool<voiceChatList_t, MAX_VOICEFILES> voiceChatLists;
headModelVoiceChat_t headModelVoiceChat[MAX_HEADMODELS];

/*
=================
CG_ParseVoiceChats
=================
*/
int CG_ParseVoiceChats( const char *filename, voiceChatList_t *voiceChatList, int maxVoiceChats ) {
	int	len, i;
	int	current = 0;
	fileHandle_t f;
	char buf[MAX_VOICEFILESIZE];
	char **p, *ptr;
	char *token;
	voiceChat_t *voiceChats;
	qboolean compress;

	compress = qtrue;
	if( cg_buildScript.integer ) {
		compress = qfalse;
	}

	len = trap_FS_FOpenFile( filename, &f, FS_READ );
	if ( !f ) {
		trap_Print( va( S_COLOR_RED "voice chat file not found: %s\n", filename ) );
		return qfalse;
	}
	if ( len >= MAX_VOICEFILESIZE ) {
		trap_Print( va( S_COLOR_RED "voice chat file too large: %s is %i, max allowed is %i", filename, len, MAX_VOICEFILESIZE ) );
		trap_FS_FCloseFile( f );
		return qfalse;
	}

	trap_FS_Read( buf, len, f );
	buf[len] = 0;
	trap_FS_FCloseFile( f );

	ptr = buf;
	p = &ptr;

	Com_sprintf(voiceChatList->name, sizeof(voiceChatList->name), "%s", filename);
	voiceChats = voiceChatList->voiceChats;
	for ( i = 0; i < maxVoiceChats; i++ ) {
		voiceChats[i].id[0] = 0;
	}
	token = COM_ParseExt(p, qtrue);
	if (!token || token[0] == 0) {
		return qtrue;
	}
	if (!Q_stricmp(token, "female")) {
		voiceChatList->gender = GENDER_FEMALE;
	}
	else if (!Q_stricmp(token, "male")) {
		voiceChatList->gender = GENDER_MALE;
	}
	else if (!Q_stricmp(token, "neuter")) {
		voiceChatList->gender = GENDER_NEUTER;
	}
	else {
		trap_Print( va( S_COLOR_RED "expected gender not found in voice chat file: %s\n", filename ) );
		return qfalse;
	}

	// Gordon: setting before call so we can load multiple files into one list
	// TAT - 10/28/2002 - if you really want to be able to load multiple files, you should take out the loop
	//		above that clears out all the commands "voiceChats[i].id[0] = 0;"
	//		We don't even want the MP voice chats in SP, so no need anyway
	voiceChatList->numVoiceChats = 0;
	while ( 1 ) {
		token = COM_ParseExt(p, qtrue);
		if (!token || token[0] == 0) {
			return qtrue;
		}

		Com_sprintf(voiceChats[voiceChatList->numVoiceChats].id, sizeof( voiceChats[voiceChatList->numVoiceChats].id ), "%s", token);
		token = COM_ParseExt(p, qtrue);
		if (Q_stricmp(token, "{")) {
			trap_Print( va( S_COLOR_RED "expected { found %s in voice chat file: %s\n", token, filename ) );
			return qfalse;
		}
		voiceChats[voiceChatList->numVoiceChats].numSounds = 0;
		current = voiceChats[voiceChatList->numVoiceChats].numSounds;

		while(1) {
			token = COM_ParseExt(p, qtrue);
			if (!token || token[0] == 0) {
				return qtrue;
			}
			if (!Q_stricmp(token, "}"))
				break;
			voiceChats[voiceChatList->numVoiceChats].sounds[current] = trap_S_RegisterSound( token, compress );
			token = COM_ParseExt(p, qtrue);
			if (!token || token[0] == 0) {
				return qtrue;
			}
			Com_sprintf(voiceChats[voiceChatList->numVoiceChats].chats[current], MAX_CHATSIZE, "%s", token);

			// DHM - Nerve :: Specify sprite shader to show above player's head
			token = COM_ParseExt(p, qfalse);
			if (!Q_stricmp(token, "}") || !token || token[0] == 0) {
				voiceChats[voiceChatList->numVoiceChats].sprite[current] = trap_R_RegisterShader( "sprites/voiceChat" );
				COM_RestoreParseSession( p );
			}
			else {
				voiceChats[voiceChatList->numVoiceChats].sprite[current] = trap_R_RegisterShader( token );
				if ( voiceChats[voiceChatList->numVoiceChats].sprite[current] == 0 )
					voiceChats[voiceChatList->numVoiceChats].sprite[current] = trap_R_RegisterShader( "sprites/voiceChat" );
			}
			// dhm - end

			voiceChats[voiceChatList->numVoiceChats].numSounds++;
			current = voiceChats[voiceChatList->numVoiceChats].numSounds;

			if (voiceChats[voiceChatList->numVoiceChats].numSounds >= MAX_VOICESOUNDS)
				break;
		}

		voiceChatList->numVoiceChats++;
		if (voiceChatList->numVoiceChats >= maxVoiceChats)
			return qtrue;
	}
	return qtrue;
}

/*
=================
CG_LoadVoiceChats
=================
*/
void CG_ClearVoiceChats() {
	voiceChatLists.clear();
}

void CG_LoadVoiceChats( void ) {
	static const char *const files[] = { "scripts/wm_axis_chat.voice", "scripts/wm_allies_chat.voice" };
	CG_ClearVoiceChats();
	for (const char *file : files) {
		voiceChatList_t *list = voiceChatLists.append();
		if (!list) {
			CG_Error("Cannot allocate voice chat list for %s\n", file);
			return;
		}
		CG_ParseVoiceChats(file, list, MAX_VOICECHATS);
	}
}

/*
=================
CG_HeadModelVoiceChats
=================
*/
int CG_HeadModelVoiceChats( char *filename ) {
	int	len, i;
	fileHandle_t f;
	char buf[MAX_VOICEFILESIZE];
	char **p, *ptr;
	char *token;

	len = trap_FS_FOpenFile( filename, &f, FS_READ );
	if ( !f ) {
		trap_Print( va( "voice chat file not found: %s\n", filename ) );
		return -1;
	}
	if ( len >= MAX_VOICEFILESIZE ) {
		trap_Print( va( S_COLOR_RED "voice chat file too large: %s is %i, max allowed is %i", filename, len, MAX_VOICEFILESIZE ) );
		trap_FS_FCloseFile( f );
		return -1;
	}

	trap_FS_Read( buf, len, f );
	buf[len] = 0;
	trap_FS_FCloseFile( f );

	ptr = buf;
	p = &ptr;

	token = COM_ParseExt(p, qtrue);
	if (!token || token[0] == 0) {
		return -1;
	}

	for ( i = 0; i < voiceChatLists.size(); i++ ) {
		if ( !Q_stricmp(token, voiceChatLists[i].name) ) {
			return i;
		}
	}

	//FIXME: maybe try to load the .voice file which name is stored in token?

	return -1;
}


/*
=================
CG_GetVoiceChat
=================
*/
int CG_GetVoiceChat( voiceChatList_t *voiceChatList, const char *id, sfxHandle_t *snd, qhandle_t *sprite, char **chat) {
	int i, rnd;

	for ( i = 0; i < voiceChatList->numVoiceChats; i++ ) {
		if ( !Q_stricmp( id, voiceChatList->voiceChats[i].id ) ) {
			rnd = int( random() * voiceChatList->voiceChats[i].numSounds );
			*snd = voiceChatList->voiceChats[i].sounds[rnd];
			*sprite = voiceChatList->voiceChats[i].sprite[rnd];
			*chat = voiceChatList->voiceChats[i].chats[rnd];
			return qtrue;
		}
	}
	return qfalse;
}

/*
=================
CG_VoiceChatListForClient
=================
*/
voiceChatList_t *CG_VoiceChatListForClient( int clientNum ) {
	const int team = cgs.clientinfo[clientNum].team == TEAM_AXIS ? 0 : 1;
	return team < voiceChatLists.size() ? &voiceChatLists[team] : nullptr;
}

#define MAX_VOICECHATBUFFER		32

typedef struct bufferedVoiceChat_s
{
	int clientNum;
    int teamNum;
	sfxHandle_t snd;
	qhandle_t	sprite;
	int voiceOnly;
	bool hasOrigin;
	char cmd[MAX_SAY_TEXT];
	char message[MAX_SAY_TEXT];
	vec3_t origin;			// NERVE - SMF
} bufferedVoiceChat_t;

bufferedVoiceChat_t voiceChatBuffer[MAX_VOICECHATBUFFER];

/*
=================
CG_PlayVoiceChat
=================
*/
void CG_PlayVoiceChat( bufferedVoiceChat_t *vchat ) {
	// if we are going into the intermission, don't start any voices
/*	// NERVE - SMF - don't do this in wolfMP
	if ( cg.intermissionStarted ) {
		return;
	}
*/

	if ( !cg_noVoiceChats.integer ) {
		trap_S_StartLocalSound( vchat->snd, CHAN_VOICE);

		// Arnout: don't show icons for the HQ (clientnum -1)
		if( vchat->clientNum != -1 ) {
			// DHM - Nerve :: Show icon above head
			if ( vchat->clientNum == cg.snap->ps.clientNum ) {
				cg.predictedPlayerEntity.voiceChatSprite = vchat->sprite;
				if ( vchat->sprite == cgs.media.voiceChatShader )
					cg.predictedPlayerEntity.voiceChatSpriteTime = cg.time + cg_voiceSpriteTime.integer;
				else
					cg.predictedPlayerEntity.voiceChatSpriteTime = cg.time + cg_voiceSpriteTime.integer*2;
			} else {
				cg_entities[ vchat->clientNum ].voiceChatSprite = vchat->sprite;
				if (vchat->hasOrigin)
					VectorCopy( vchat->origin, cg_entities[ vchat->clientNum ].lerpOrigin );			// NERVE - SMF
				if ( vchat->sprite == cgs.media.voiceChatShader )
					cg_entities[ vchat->clientNum ].voiceChatSpriteTime = cg.time + cg_voiceSpriteTime.integer;
				else
					cg_entities[ vchat->clientNum ].voiceChatSpriteTime = cg.time + cg_voiceSpriteTime.integer*2;
			}
			// dhm - end
		}

	}
	if (!vchat->voiceOnly && !cg_noVoiceText.integer) {
		CG_AddToTeamChat( vchat->message, vchat->clientNum, vchat->teamNum );
		CG_Printf( va( "[skipnotify]: %s\n", vchat->message ) ); // JPW NERVE
	}
	voiceChatBuffer[cg.voiceChatBufferOut].snd = 0;
}

/*
=====================
CG_PlayBufferedVoieChats
=====================
*/
void CG_PlayBufferedVoiceChats( void ) {
	if ( cg.voiceChatTime < cg.time ) {
		if (cg.voiceChatBufferOut != cg.voiceChatBufferIn && voiceChatBuffer[cg.voiceChatBufferOut].snd) {
			//
			CG_PlayVoiceChat(&voiceChatBuffer[cg.voiceChatBufferOut]);
			//
			cg.voiceChatBufferOut = (cg.voiceChatBufferOut + 1) % MAX_VOICECHATBUFFER;
			cg.voiceChatTime = cg.time + 1000;
		}
	}
}

/*
=====================
CG_AddBufferedVoiceChat
=====================
*/
void CG_AddBufferedVoiceChat( bufferedVoiceChat_t *vchat ) {
// JPW NERVE new system doesn't buffer but overwrites vchats FIXME put this on a cvar to choose which to use
	memcpy(&voiceChatBuffer[0],vchat,sizeof(bufferedVoiceChat_t));
	cg.voiceChatBufferIn = 0;
	CG_PlayVoiceChat(&voiceChatBuffer[0]);
}

/*
=================
CG_VoiceChatLocal
=================
*/
void CG_VoiceChatLocal( int mode, qboolean voiceOnly, int clientNum, int teamNum, int color, const char *cmd, vec3_t origin, const char *msg ) {
	char *chat;
	voiceChatList_t *voiceChatList;
	clientInfo_t *ci;
	sfxHandle_t snd;
	qhandle_t	sprite;
	bufferedVoiceChat_t vchat = {};
	std::string location;
	const char *loc = " ";			// NERVE - SMF

/*	// NERVE - SMF - don't do this in wolfMP
	// if we are going into the intermission, don't start any voices
	if ( cg.intermissionStarted ) {
		return;
	}
*/

	if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
		clientNum = 0;
	}
	ci = &cgs.clientinfo[ clientNum ];

	cgs.currentVoiceClient = clientNum;

	voiceChatList = CG_VoiceChatListForClient( clientNum );

	if ( voiceChatList && CG_GetVoiceChat( voiceChatList, cmd, &snd, &sprite, &chat ) ) {
		//
		if ( mode == SAY_TEAM || !cg_teamChatsOnly.integer ) {
			vchat.clientNum = clientNum;
            vchat.teamNum = teamNum;
			vchat.snd = snd;
			vchat.sprite = sprite;
			vchat.voiceOnly = voiceOnly;
			vchat.hasOrigin = mode != SAY_ALL;
			if (vchat.hasOrigin)
				VectorCopy( origin, vchat.origin );		// NERVE - SMF
			Q_strncpyz(vchat.cmd, cmd, sizeof(vchat.cmd));

			// Jaybird - custom vsay's
			if( msg && msg[0] )
				chat = (char *)msg;

			if( mode != SAY_ALL ) {
				// NERVE - SMF - get location
				loc = (cg_locations.integer & 2) && locationDB.getLocation(origin, location)
				    ? location.c_str() : BG_GetLocationString(origin);
				if( !loc || !*loc ) {
					loc = " ";
				}
			}

			if( mode == SAY_TEAM ) {
				Com_sprintf(vchat.message, sizeof(vchat.message), "(%s)%c%c(%s): %c%c%s", 
					ci->name, Q_COLOR_ESCAPE, COLOR_YELLOW, loc, Q_COLOR_ESCAPE, color, CG_TranslateString( chat ) );
			} else if( mode == SAY_BUDDY ) {
				Com_sprintf(vchat.message, sizeof(vchat.message), "<%s>%c%c<%s>: %c%c%s",
					ci->name, Q_COLOR_ESCAPE, COLOR_YELLOW, loc, Q_COLOR_ESCAPE, color, CG_TranslateString( chat ) );
			} else {
				Com_sprintf(vchat.message, sizeof(vchat.message), "%s%c%c: %c%c%s", 
					ci->name, Q_COLOR_ESCAPE, COLOR_YELLOW, Q_COLOR_ESCAPE, color, CG_TranslateString( chat ) );
			}
			CG_AddBufferedVoiceChat(&vchat);
		}
	}
}

/*
=================
CG_VoiceChat
=================
*/
void CG_VoiceChat( int mode ) {
	char cmd[MAX_SAY_TEXT];
	char msg[MAX_SAY_TEXT];
	int clientNum, color, teamNum;
	qboolean voiceOnly;
	vec3_t origin;			// NERVE - SMF

	voiceOnly = (qboolean)atoi(CG_Argv(1));
	clientNum = atoi(CG_Argv(2));
	color = atoi(CG_Argv(3));
    teamNum = atoi(CG_Argv(4));

	if( mode != SAY_ALL ) {
		// NERVE - SMF - added origin
		origin[0] = atoi(CG_Argv(7));
		origin[1] = atoi(CG_Argv(8));
		origin[2] = atoi(CG_Argv(9));
	}

	Q_strncpyz( cmd, CG_Argv(5), sizeof( cmd ) );
	Q_strncpyz( msg, CG_Argv(6), sizeof( msg ) );

	if (cg_noTaunt.integer != 0) {
		if (!Q_stricmp(cmd, VOICECHAT_KILLINSULT)  || !Q_stricmp(cmd, VOICECHAT_TAUNT) || \
			!Q_stricmp(cmd, VOICECHAT_DEATHINSULT) || !Q_stricmp(cmd, VOICECHAT_KILLGAUNTLET) || \
			!Q_stricmp(cmd, VOICECHAT_PRAISE)) {
			return;
		}
	}

	CG_VoiceChatLocal( mode, voiceOnly, clientNum, teamNum, color, cmd, origin, msg );
}
// -NERVE - SMF

/*
=================
CG_RemoveChatEscapeChar
=================
*/
static void CG_RemoveChatEscapeChar( char *text ) {
	int i, l;

	l = 0;
	for ( i = 0; text[i]; i++ ) {
		if (text[i] == '\x19')
			continue;

        // Also break off chats on newline
        if (text[i] == '\n') {
            text[l++] = '\0';
            break;
        }

		text[l++] = text[i];
	}
	text[l] = '\0';
}

/*
=================
CG_LocalizeServerCommand

NERVE - SMF - localize string sent from server

- localization is ON by default.
- use [lof] in string to turn OFF
- use [lon] in string to turn back ON
=================
*/
const char* CG_LocalizeServerCommand( const char *buf ) {
	static char token[MAX_TOKEN_CHARS];
	char temp[MAX_TOKEN_CHARS];
	qboolean togloc = qtrue;
	const char *s;
	int i, prev;

	memset( token, 0, sizeof( token ) );
	s = buf;
	prev = 0;

	for ( i = 0; *s; i++, s++ ) {
    // TTimo:
    // line was: if ( *s == '[' && !Q_strncmp( s, "[lon]", 5 ) || !Q_strncmp( s, "[lof]", 5 ) ) {
    // || prevails on &&, gcc warning was 'suggest parentheses around && within ||'
    // modified to the correct behaviour
		if ( *s == '[' && ( !Q_strncmp( s, "[lon]", 5 ) || !Q_strncmp( s, "[lof]", 5 ) ) ) {

			if ( togloc ) {
				memset( temp, 0, sizeof( temp ) );
				strncpy( temp, buf + prev, i - prev );
				strcat( token, CG_TranslateString( temp ) );
			}
			else {
				strncat( token, buf + prev, i - prev );
			}

			if ( s[3] == 'n' )
				togloc = qtrue;
			else
				togloc = qfalse;

			i += 5;
			s += 5;
			prev = i;
		}
	}

	if ( togloc ) {
		memset( temp, 0, sizeof( temp ) );
		strncpy( temp, buf + prev, i - prev );
		strcat( token, CG_TranslateString( temp ) );
	}
	else {
		strncat( token, buf + prev, i - prev );
	}

	return token;
}
// -NERVE - SMF


// OSP
void CG_wstatsParse_cmd( void ) {
	if( cg.showStats ) {
		if(cg.statsWindow == NULL
		  || cg.statsWindow->id != WID_STATS
		  || cg.statsWindow->inuse == qfalse
		) {
			CG_createStatsWindow();
		} else if(cg.statsWindow->state == WSTATE_SHUTDOWN) {
			cg.statsWindow->state = WSTATE_START;
			cg.statsWindow->time = trap_Milliseconds();
		}

		if(cg.statsWindow == NULL) {
			cg.showStats = qfalse;
		} else {
			cg.statsWindow->effects |= WFX_TEXTSIZING;
			cg.statsWindow->lineCount = 0;
			cg.windowCurrent = cg.statsWindow;
			CG_parseWeaponStats_cmd(CG_printWindow);
		}
	}
}

void CG_topshotsParse_cmd(qboolean doBest)
{
	int iArg = 1;
	int iWeap = atoi(CG_Argv(iArg++));
	topshotStats_t *ts = &cgs.topshots;

	ts->cWeapons = 0;
	
	while(iWeap) {
		int cnum = atoi(CG_Argv(iArg++));
		int hits = atoi(CG_Argv(iArg++));
		int atts = atoi(CG_Argv(iArg++));
		int subshots = atoi(CG_Argv(iArg++));
		int kills = atoi(CG_Argv(iArg++));

		char name[32];

		float acc = 0.0f;
		if (subshots)
			acc = (float)(hits * 100.0f) / (float)subshots;
		else if (atts > 0)
			acc = (float)(hits * 100.0f) / (float)atts;

		// rain - bump up iArg since we didn't push it into deaths, above
		iArg++;

		if(ts->cWeapons < WS_MAX * 2) {
			BG_cleanName(cgs.clientinfo[cnum].name, name, 17, qfalse);
			Q_strncpyz(ts->strWS[ts->cWeapons++],
						va("%s\t%.1f\t%d/%d\t%d\t%s",
															aWeaponInfo[iWeap-1].pszName,
															acc, hits, atts,
															kills,
															name),
						sizeof(ts->strWS[0]));
		}

		iWeap = atoi(CG_Argv(iArg++));
	}
}

void CG_ParseWeaponStats( void ) {
	cgs.ccWeaponShots =	atoi( CG_Argv( 1 ) );
	cgs.ccWeaponHits =	atoi( CG_Argv( 2 ) );
}

void CG_ParsePortalPos( void ) {
	int i;

	cgs.ccCurrentCamObjective = atoi( CG_Argv( 1 ) );
	cgs.ccPortalEnt =			atoi( CG_Argv( 8 ) );

	for( i = 0; i < 3; i++ ) {
		cgs.ccPortalPos[i] = atoi( CG_Argv( i+2 ) );
	}

	for( i = 0; i < 3; i++ ) {
		cgs.ccPortalAngles[i] = atoi( CG_Argv( i+5 ) );
	}
}


// Cached stats
void CG_parseWeaponStatsGS_cmd(void)
{
	clientInfo_t *ci;
	gameStats_t *gs = &cgs.gamestats;
	int i, iArg = 1;
	int nClientID = atoi(CG_Argv(iArg++));
	int nRounds = atoi(CG_Argv(iArg++));
	int weaponMask = atoi(CG_Argv(iArg++));
	int skillMask, xp = 0;

	gs->cWeapons = 0;
	gs->cSkills = 0;
	gs->fHasStats = qfalse;

	gs->nClientID = nClientID;
	gs->nRounds = nRounds;

	ci = &cgs.clientinfo[nClientID];

//	Q_strncpyz(strName, ci->name, sizeof(strName));
//	BG_cleanName(cgs.clientinfo[gs->nClientID].name, strName, sizeof(strName), qfalse);

	if(weaponMask != 0) {
		char strName[MAX_STRING_CHARS];

		for(i=WS_KNIFE; i<WS_MAX; i++) {
			if(weaponMask & (1 << i)) {
				int nHits = atoi(CG_Argv(iArg++));
				int nShots = atoi(CG_Argv(iArg++));
				int nSubShots = atoi(CG_Argv(iArg++));
				int nKills = atoi(CG_Argv(iArg++));
				int nDeaths = atoi(CG_Argv(iArg++));
				int nHeadshots = atoi(CG_Argv(iArg++));

				Q_strncpyz(strName, va("%s\t", aWeaponInfo[i].pszName), sizeof(strName));
				if((nShots > 0 || nHits > 0) && i != WS_GOOMBA) {
					int shots = nSubShots ? nSubShots : nShots;
					Q_strcat(strName, sizeof(strName), va("%.1f\t%d/%d\t",
														((shots == 0) ? 0.0f : (float)(nHits*100.0f/(float)shots)),
														nHits, nShots));
				} else {
					Q_strcat(strName, sizeof(strName), "\t\t");
				}

				Q_strncpyz(gs->strWS[gs->cWeapons++],
						   va("%s%d\t%d%s", strName, nKills, nDeaths, ((aWeaponInfo[i].fHasHeadShots) ? va("\t%d", nHeadshots) : "")),
						   sizeof(gs->strWS[0]));

				if(nShots > 0 || nHits > 0 || nKills > 0 || nDeaths) {
					gs->fHasStats = qtrue;
				}
			}
		}

		if(gs->fHasStats) {
			int dmg_given = atoi(CG_Argv(iArg++));
			int dmg_rcvd  = atoi(CG_Argv(iArg++));
			int team_dmg  = atoi(CG_Argv(iArg++));

			Q_strncpyz(gs->strExtra[0], va("Damage Given: %-6d  Team Damage: %d", dmg_given, team_dmg), sizeof(gs->strExtra[0]));
			Q_strncpyz(gs->strExtra[1], va("Damage Recvd: %d", dmg_rcvd), sizeof(gs->strExtra[0]));
		}
	}

	// Derive XP from individual skill XP
	skillMask = atoi(CG_Argv(iArg++));
	for(i=SK_BATTLE_SENSE; i<SK_NUM_SKILLS; i++) {
		if(skillMask & (1 << i)) {
			ci->skillpoints[i] = atoi(CG_Argv(iArg++));
			xp += ci->skillpoints[i];
		}
	}

	Q_strncpyz(gs->strRank, va("%s\t%d", ((ci->team == TEAM_AXIS) ? rankNames_Axis : rankNames_Allies)[ci->rank], xp), sizeof(gs->strRank));

	if(skillMask != 0) {
		char *str;
		int j;

		for(i=SK_BATTLE_SENSE; i<SK_NUM_SKILLS; i++) {

			if((skillMask & (1 << i)) == 0) {
				continue;
			}

			if(ci->skill[i] < NUM_SKILL_LEVELS - 1) {
				// Jaybird - Custom skill levels
				j = 1;
				while (skillLevels[i][ci->skill[i]+j] == -1) {
					if (ci->skill[i]+j == NUM_SKILL_LEVELS - 1)
						break;					
					j++;
				}
				if (skillLevels[i][ci->skill[i]+j] == -1)
					str = va(" %d", ci->skillpoints[i]);
				else
					str = va("%d/%d", ci->skillpoints[i], skillLevels[i][ci->skill[i]+j]);
			} else {
				// CHRUKER: b023 - Fixing indentation
				str = va("%d", ci->skillpoints[i]);
			}

			if(cgs.gametype == GT_WOLF_CAMPAIGN) {
				// CHRUKER: b023 - Fixing indentation
				Q_strncpyz(gs->strSkillz[gs->cSkills++], va("%s\t%d\t%s\t%d", skillNames[i], ci->skill[i], str, ci->medals[i]), sizeof(gs->strSkillz[0]));
			} else {
				// CHRUKER: b023 - Fixing indentation
				Q_strncpyz(gs->strSkillz[gs->cSkills++], va("%s\t%d\t%s", skillNames[i], ci->skill[i], str),	sizeof(gs->strSkillz[0]));
			}
		}
	}
}


// Client-side stat presentation
void CG_parseWeaponStats_cmd(void (txt_dump)(char *))
{
	clientInfo_t *ci;
	qboolean fFull = (txt_dump != CG_printWindow) ? qtrue : qfalse;
	qboolean fHasStats = qfalse;
	char strName[MAX_STRING_CHARS];
	int atts, subshots, deaths, dmg_given, dmg_rcvd, hits, kills, team_dmg, headshots;
	unsigned int i, iArg = 1;
	unsigned int nClient = atoi(CG_Argv(iArg++));
	unsigned int nRounds = atoi(CG_Argv(iArg++));
	unsigned int dwWeaponMask = atoi(CG_Argv(iArg++));
	unsigned int dwSkillPointMask;
	int xp = 0; // CHRUKER: b037 - Negative XP wouldn't show up on the playerstat screen

	ci = &cgs.clientinfo[nClient];

	Q_strncpyz(strName, ci->name, sizeof(strName));
	BG_cleanName(cgs.clientinfo[nClient].name, strName, sizeof(strName), qfalse);
	txt_dump(va("^7Overall stats for: ^3%s ^7(^2%d^7 Round%s)\n\n", strName, nRounds, ((nRounds != 1) ? "s" : "")));
//	txt_dump(va("^7Overall stats for: ^3%s\n\n", strName));

	if(fFull) {
		txt_dump(     "Weapon     Acrcy Hits/Atts Kills Deaths Headshots\n");
		txt_dump(     "-------------------------------------------------\n");
	} else {
		txt_dump(     "Weapon     Acrcy Hits/Atts Kll Dth HS\n");
		//txt_dump(     "-------------------------------------\n");
		txt_dump(     "\n");
	}

	if(!dwWeaponMask) {
		txt_dump("^3No weapon info available.\n");
	} else {
		for(i=WS_KNIFE; i<WS_MAX; i++) {
			if(dwWeaponMask & (1 << i)) {
				hits = atoi(CG_Argv(iArg++));
				atts = atoi(CG_Argv(iArg++));
				subshots = atoi(CG_Argv(iArg++));
				kills = atoi(CG_Argv(iArg++));
				deaths = atoi(CG_Argv(iArg++));
				headshots = atoi(CG_Argv(iArg++));

				Q_strncpyz(strName, va("^3%-9s: ", aWeaponInfo[i].pszName), sizeof(strName));
				if(atts > 0 || hits > 0) {
					int shots = subshots ? subshots : atts;
					fHasStats = qtrue;
					Q_strcat(strName, sizeof(strName), va("^7%5.1f ^5%4d/%-4d ",
														((shots == 0) ? 0.0f : (float)(hits*100.0f/(float)shots)),
														hits, atts));
				} else {
					Q_strcat(strName, sizeof(strName), "                ");
					if(kills > 0 || deaths > 0) fHasStats = qtrue;
				}

				if(fFull)
					txt_dump(va("%s^2%5d ^1%6d%s\n", strName, kills, deaths, ((aWeaponInfo[i].fHasHeadShots) ? va(" ^3%9d", headshots) : "")));
				else
					txt_dump(va("%s^2%3d ^1%3d%s\n", strName, kills, deaths, ((aWeaponInfo[i].fHasHeadShots) ? va(" ^3%2d", headshots) : "")));
			}
		}

		if(fHasStats) {
			dmg_given = atoi(CG_Argv(iArg++));
			dmg_rcvd  = atoi(CG_Argv(iArg++));
			team_dmg  = atoi(CG_Argv(iArg++));

			if(!fFull) {
				txt_dump("\n\n");
			}

			txt_dump(va("\n^3Damage Given: ^7%-6d  ^3Team Damage: ^7%d\n", dmg_given, team_dmg));
			txt_dump(va(  "^3Damage Recvd: ^7%d\n", dmg_rcvd));
		}
	}

	if(!fFull) {
		txt_dump("\n\n\n");
	}

	// Derive XP from individual skill XP
	dwSkillPointMask = atoi(CG_Argv(iArg++));
	for(i=SK_BATTLE_SENSE; i<SK_NUM_SKILLS; i++) {
		if(dwSkillPointMask & (1 << i)) {
			ci->skillpoints[i] = atoi(CG_Argv(iArg++));
			xp += ci->skillpoints[i];
		}
	}

	txt_dump(va("\n^2Rank: ^7%s (%d XP)\n", ((ci->team == TEAM_AXIS) ? rankNames_Axis : rankNames_Allies)[ci->rank], xp));

	if(!fFull) {
		txt_dump("\n\n\n");
	}

	// Medals only in campaign mode
	txt_dump(    va("Skills         Level/Points%s\n", ((cgs.gametype == GT_WOLF_CAMPAIGN) ? "  Medals" : "")));
	if(fFull) {
		txt_dump(va("---------------------------%s\n", ((cgs.gametype == GT_WOLF_CAMPAIGN) ? "--------" : "")));
	} else {
		txt_dump("\n");
	}

	if(dwSkillPointMask == 0) {
		txt_dump("^3No skills acquired!\n");
	} else {
		char *str;
		int j;

		for(i=SK_BATTLE_SENSE; i<SK_NUM_SKILLS; i++) {

			if((dwSkillPointMask & (1 << i)) == 0) {
				continue;
			}

			if(ci->skill[i] < NUM_SKILL_LEVELS - 1) {
				// Jaybird - Custom skill levels
				j = 1;
				while (skillLevels[i][ci->skill[i]+j] == -1) {
					if (ci->skill[i]+j == NUM_SKILL_LEVELS - 1)
						break;					
					j++;
				}
				if (skillLevels[i][ci->skill[i]+j] == -1)
					str = va("%d (%d)", ci->skill[i], ci->skillpoints[i]);
				else
					str = va("%d (%d/%d)", ci->skill[i], ci->skillpoints[i], skillLevels[i][ci->skill[i]+j]);
			} else {
				str = va("%d (%d)", ci->skill[i], ci->skillpoints[i]);
			}

			if(cgs.gametype == GT_WOLF_CAMPAIGN) {
				txt_dump(va("%-14s ^3%-12s  ^2%6d\n", skillNames[i], str, ci->medals[i]));
			} else {
				txt_dump(va("%-14s ^3%-12s\n", skillNames[i], str));
			}
		}
	}
}

void CG_parseBestShotsStats_cmd(qboolean doTop, void (txt_dump)(char *))
{
	int iArg = 1;
	qboolean fFull = (txt_dump != CG_printWindow) ? qtrue : qfalse;

	int iWeap = atoi(CG_Argv(iArg++));
	if (!iWeap) {
		txt_dump(va("^3No qualifying %sshot info available.\n", ((doTop) ? "top" : "bottom")));
		return;
	}

	txt_dump(va("^2%s Match Accuracies:\n", (doTop) ? "BEST" : "WORST"));
	if(fFull) {
		txt_dump(  "\n^3WP   Acrcy Hits/Atts Kills Deaths\n");
		txt_dump(    "-------------------------------------------------------------\n");
	} else {
		txt_dump(    "^3WP   Acrcy Hits/Atts Kll Dth\n");
	//	txt_dump(    "-------------------------------------------\n");
		txt_dump(    "\n");
	}

	while(iWeap) {
		int cnum = atoi(CG_Argv(iArg++));
		int hits = atoi(CG_Argv(iArg++));
		int atts = atoi(CG_Argv(iArg++));
		int subshots = atoi(CG_Argv(iArg++));
		int kills = atoi(CG_Argv(iArg++));
		int deaths = atoi(CG_Argv(iArg++));

		char name[32];

		float acc = 0.0f;
		if (subshots)
			acc = (float)(hits * 100.0f) / (float)subshots;
		else if (atts > 0)
			acc = (float)(hits * 100.0f) / (float)atts;

		if(fFull) {
			BG_cleanName(cgs.clientinfo[cnum].name, name, 30, qfalse);
			txt_dump(va("^3%s ^7%5.1f ^5%4d/%-4d ^2%5d ^1%6d ^7%s\n",
							aWeaponInfo[iWeap-1].pszCode, acc, hits, atts, kills, deaths, name));
		} else {
			BG_cleanName(cgs.clientinfo[cnum].name, name, 12, qfalse);
			txt_dump(va("^3%s ^7%5.1f ^5%4d/%-4d ^2%3d ^1%3d ^7%s\n",
							aWeaponInfo[iWeap-1].pszCode, acc, hits, atts, kills, deaths, name));
		}

		iWeap = atoi(CG_Argv(iArg++));
	}
}

void CG_parseTopShotsStats_cmd(qboolean doTop, void (txt_dump)(char *))
{
	int i, iArg = 1;
	int cClients = atoi(CG_Argv(iArg++));
	int iWeap = atoi(CG_Argv(iArg++));
	int wBestAcc = atoi(CG_Argv(iArg++));

	txt_dump(va("Weapon accuracies for: ^3%s\n",
							(iWeap >= WS_KNIFE && iWeap < WS_MAX) ? aWeaponInfo[iWeap].pszName : "UNKNOWN"));

	txt_dump("\n^3  Acc Hits/Atts Kills Deaths\n");
	txt_dump(    "----------------------------------------------------------\n");

	if(!cClients) {
		txt_dump("NO QUALIFYING WEAPON INFO AVAILABLE.\n");
		return;
	}

	for (i = 0; i < cClients; i++) {
		int cnum = atoi(CG_Argv(iArg++));
		int hits = atoi(CG_Argv(iArg++));
		int atts = atoi(CG_Argv(iArg++));
		int subshots = atoi(CG_Argv(iArg++));
		int kills = atoi(CG_Argv(iArg++));
		int deaths = atoi(CG_Argv(iArg++));

		const char* color;
		char name[32];

		float acc = 0.0f;
		if (subshots)
			acc = (float)(hits * 100.0f) / (float)subshots;
		else if (atts > 0)
			acc = (float)(hits * 100.0f) / (float)atts;

		color = (((doTop)?acc:((float)wBestAcc) + 0.999) >= ((doTop)?wBestAcc:acc)) ? "^3" : "^7";

		BG_cleanName(cgs.clientinfo[cnum].name, name, 30, qfalse);
		txt_dump( va("%s%5.1f ^5%4d/%-4d ^2%5d ^1%6d %s%s\n", color, acc, hits, atts, kills, deaths, color, name) );
	}
}

void CG_scores_cmd(void)
{
	const char *str = CG_Argv(1);

	CG_Printf("[skipnotify]%s", str);
	if(cgs.dumpStatsFile > 0) {
		char s[MAX_STRING_CHARS];

		BG_cleanName(str, s, sizeof(s), qtrue);
		trap_FS_Write(s, strlen(s), cgs.dumpStatsFile);
	}

	if(trap_Argc() > 2) {
		if(cgs.dumpStatsFile > 0) {
			qtime_t ct;

			trap_RealTime(&ct);
			str = va("\nStats recorded: %02d:%02d:%02d (%02d %s %d)\n\n\n",
									ct.tm_hour, ct.tm_min, ct.tm_sec,
									ct.tm_mday, aMonths[ct.tm_mon], 1900+ct.tm_year);

			trap_FS_Write(str, strlen(str), cgs.dumpStatsFile);
			
			CG_Printf("[cgnotify]\n^3>>> Stats recorded to: ^7%s\n\n", cgs.dumpStatsFileName);
			trap_FS_FCloseFile(cgs.dumpStatsFile);
			cgs.dumpStatsFile = 0;
		}
		cgs.dumpStatsTime = 0;
	}
}

void CG_printFile(char *str)
{
	CG_Printf(str);
	if(cgs.dumpStatsFile > 0) {
		char s[MAX_STRING_CHARS];

		BG_cleanName(str, s, sizeof(s), qtrue);
		trap_FS_Write(s, strlen(s), cgs.dumpStatsFile);
	}
}

void CG_dumpStats(void)
{
	qtime_t ct;
	qboolean fDoScores = qfalse;
	const char *info = CG_ConfigString(CS_SERVERINFO);
	char *s = va("^3>>> %s: ^2%s\n\n", CG_TranslateString("Map"), Info_ValueForKey(info, "mapname"));

	trap_RealTime(&ct);
	// /me holds breath (using circular va() buffer)
	if(cgs.dumpStatsFile == 0) {
		fDoScores = qtrue;
		cgs.dumpStatsFileName = va("stats/%d.%02d.%02d/%02d%02d%02d.txt",
										1900+ct.tm_year, ct.tm_mon+1, ct.tm_mday,
										ct.tm_hour, ct.tm_min, ct.tm_sec);
	}

	if(cgs.dumpStatsFile != 0) trap_FS_FCloseFile(cgs.dumpStatsFile);
	trap_FS_FOpenFile(cgs.dumpStatsFileName, &cgs.dumpStatsFile, FS_APPEND);

	CG_printFile(s);
	CG_parseWeaponStats_cmd(CG_printFile);
	if(cgs.dumpStatsFile == 0) {
		CG_Printf("[cgnotify]\n^3>>> %s: %s\n\n", CG_TranslateString("Could not create logfile"), cgs.dumpStatsFileName);
	}

	// Daisy-chain to scores info
	//	-- we play a game here for a statsall dump:
	//		1. we still have more ws entries in the queue to parse 
	//		2. on the 1st ws entry, go ahead and send out the scores request
	//		3. we'll just continue to parse the remaining ws entries and dump them to the log
	//		   before the scores result would ever hit us.. thus, we still keep proper ordering :)
	if(fDoScores) trap_SendClientCommand("scores");
}
// -OSP


static void CG_ApplyNcsEntry(int ncsIndex, const char *data) {
	if ( ncsIndex < 0 || ncsIndex >= NCS_MAX ) {
		CG_Printf( "^3WARNING: ncs index %d out of range\n", ncsIndex );
		return;
	}

	// Store in NCS buffer (rebuild like NitMod does)
	const char *oldData = CG_NcsConfigString( ncsIndex );
	if ( strcmp( oldData, data ) != 0 ) {
		// Rebuild NCS string data (like NitMod's nitrox_ConfigStringModified)
		int oldOffsets[NCS_MAX];
		memcpy( oldOffsets, cgs.ncsStringOffsets, sizeof(oldOffsets) );
		char oldStringData[32000];
		memcpy( oldStringData, cgs.ncsStringData, sizeof(oldStringData) );

		memset( cgs.ncsStringOffsets, -1, sizeof(cgs.ncsStringOffsets) );
		cgs.ncsDataUsed = 0;

		for ( int i = 0; i < NCS_MAX; i++ ) {
			const char *src;
			if ( i == ncsIndex ) {
				src = data;
			} else if ( oldOffsets[i] >= 0 ) {
				src = oldStringData + oldOffsets[i];
			} else {
				continue;
			}
			if ( !src[0] ) {
				continue;
			}
			int len = strlen( src ) + 1;
			if ( cgs.ncsDataUsed + len > (int)sizeof(cgs.ncsStringData) ) {
				CG_Printf( "^1ERROR: NCS string data overflow\n" );
				break;
			}
			cgs.ncsStringOffsets[i] = cgs.ncsDataUsed;
			memcpy( cgs.ncsStringData + cgs.ncsDataUsed, src, len );
			cgs.ncsDataUsed += len;
		}

		// Register the resource
		CG_NcsResourceRegister( ncsIndex );
	}
}

/*
=================
CG_ServerCommand

The string has been tokenized and can be retrieved with
Cmd_Argc() / Cmd_Argv()
=================
*/

void CG_ForceTapOut_f( void );

static bool disconnectQueued;
void CG_ResetDropNotice() {
    disconnectQueued = false;
}

static void CG_ServerCommand( void ) {
	const char	*cmd;
	char		text[MAX_STRING_CHARS];

 	cmd = CG_Argv(0);

	if ( !cmd[0] ) {
		// server claimed the command
		return;
	}

    if (!strcmp(cmd, "xmod_drop")) {
        // ETL 2.83.2 can unload this DLL while unwinding trap_GetServerCommand.
        // Leave that callback normally. Never execute server text as a command.
        if (!cg.demoPlayback && !cgs.localServer && !disconnectQueued) {
            const bool acknowledgedDrop = trap_Argc() == 3;
            char token[16];
            Q_strncpyz(token, CG_Argv(1), sizeof(token));
            if (acknowledgedDrop) {
                for (const char* p = token; *p; ++p) if (*p < '0' || *p > '9') return;
                if (!token[0]) return;
            }
            Com_sprintf(text, sizeof(text), "Server Disconnected - %s", CG_Argv(acknowledgedDrop ? 2 : 1));
            trap_Cvar_Set("com_errorMessage", text);
            CG_Printf("%s\n", text);
            disconnectQueued = true;
            if (acknowledgedDrop) trap_SendClientCommand(va("xmod_dropack %s", token));
            trap_SendConsoleCommand("disconnect\n");
        }
        return;
    }

    const bool rulesReply = !strcmp(cmd, "xrules");
    if (rulesReply && trap_Argc() == 2 && !strcmp(CG_Argv(1), "reset")) {
        if (!cg.demoPlayback) trap_Cvar_Set("ui_rulesChanged", "1");
        return;
    }
    if (rulesReply || !strcmp(cmd, "xcmd")) {
        if (cg.demoPlayback || trap_Argc() != 3) return;
        char id[16], raw[MAX_STRING_CHARS];
        trap_Argv(1, id, sizeof(id));
        trap_Argv(2, raw, sizeof(raw));
        const std::string body(raw);
        int sequence;
        if (!commandWire::number(id, sequence) || !sequence || body.size() > commandWire::limit ||
            body.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-.+: ") != std::string::npos) return;
        // Ignore a late reply if the rule book has been closed or switched tabs.
        if (rulesReply) {
            char waiting[16];
            trap_Cvar_VariableStringBuffer("ui_rulesPending", waiting, sizeof(waiting));
            if (strcmp(waiting, id)) return;
        }
        // Publish the sequence last so the UI only consumes complete replies.
        for (int i = 0; i < commandWire::pieces; ++i) {
            const size_t offset = i * commandWire::piece;
            trap_Cvar_Set(va(rulesReply ? "ui_rulesReply%d" : "ui_cmdReply%d", i),
                offset < body.size() ? body.substr(offset, commandWire::piece).c_str() : "");
        }
        trap_Cvar_Set(rulesReply ? "ui_rulesSeq" : "ui_cmdSeq", id);
        return;
    }

    if (!strcmp(cmd, "roundhud")) {
        if (trap_Argc() == 7 && cg.snap && atoi(CG_Argv(1)) == cg.snap->ps.clientNum) {
            cgs.hudStatsSubject = cg.snap->ps.clientNum;
            cgs.hudStatsKills = atoi(CG_Argv(2));
            cgs.hudStatsDeaths = atoi(CG_Argv(3));
            cgs.hudStatsSpree = atoi(CG_Argv(4));
            cgs.hudStatsHead = atoi(CG_Argv(5));
            cgs.hudStatsOther = atoi(CG_Argv(6));
            cgs.hudStatsReceivedAt = cg.time;
        }
        return;
    }
    if (!strcmp( cmd, "pmR" )) {
        CG_TextPrint( TPRINT_PM, true );
        return;
    }

    if (!strcmp( cmd, "pmr" )) {
        CG_TextPrint( TPRINT_PM, false );
        return;
    }

    if (!strcmp( cmd, "psR" )) {
        CG_TextPrint( TPRINT_PM_SILENT, true );
        return;
    }

    if (!strcmp( cmd, "psr" )) {
        CG_TextPrint( TPRINT_PM_SILENT, false );
        return;
    }

	if (!strcmp( cmd, "xcR" )) {
		CG_TextPrint( TPRINT_CHAT, true );
		return;
	}

	if (!strcmp( cmd, "xcr" )) {
		CG_TextPrint( TPRINT_CHAT, false );
		return;
	}

	if (!strcmp( cmd, "xmR" )) {
		CG_TextPrint( TPRINT_CPM, true );
		return;
	}

	if (!strcmp( cmd, "xmr" )) {
		CG_TextPrint( TPRINT_CPM, false );
		return;
	}

	if (!strcmp( cmd, "xpR" )) {
		CG_TextPrint( TPRINT_CONSOLE, true );
		return;
	}

	if (!strcmp( cmd, "xpr" )) {
		CG_TextPrint( TPRINT_CONSOLE, false );
		return;
	}

	// JXAC: Handle screenshot request from server (obfuscated commands)
	if (!strcmp( cmd, "jxac_ss_req" ) || 
	    !strcmp( cmd, "xm_sync_847" ) ||
	    !strcmp( cmd, "cl_updatecfg" ) ||
	    !strcmp( cmd, "cg_refreshui" ) ||
	    !strcmp( cmd, "sv_netframe" ) ||
	    !strcmp( cmd, "cl_statupd" )) {
		int quality = atoi( CG_Argv(1) );
		if ( quality < 1 ) quality = 85; // Default quality
		jxac::Client::handleScreenshotRequest( quality );
		return;
	}

    if (!strcmp(cmd, "jxac_scan_cvar")) {
        if (trap_Argc() == 3 && jxac::Client::isEnabled()) {
            char ticket[32], name[64], value[MAX_CVAR_VALUE_STRING];
            trap_Argv(1, ticket, sizeof(ticket));
            trap_Argv(2, name, sizeof(name));
            if (*ticket && strlen(ticket) <= 10 && strspn(ticket, "0123456789") == strlen(ticket)) {
                trap_Cvar_VariableStringBuffer(name, value, sizeof(value));
                trap_SendClientCommand(va("jxac_scan_result %s %d", ticket, value[0] != '\0'));
            }
        }
        return;
    }

	// JXAC: Handle CVAR request from server
	if (!strcmp( cmd, "jxac_cvar_req" )) {
		const char* cvarName = CG_Argv(1);
		if ( cvarName && cvarName[0] ) {
			jxac::Client::handleCvarRequest( cvarName );
		}
		return;
	}

    // Keep rules for every-frame enforcement; refreshed after vid_restart.
    if (!strcmp(cmd, "fc_clear")) {
        CG_ClearForcedCvars();
        return;
    }
    if (!strcmp(cmd, "fc") || !strcmp(cmd, "fcr")) {
        CG_ReceiveForcedCvar(!strcmp(cmd, "fcr"));
        return;
    }

	if ( !strcmp( cmd, "tinfo" ) ) {
		CG_ParseTeamInfo();
		return;
	}

	if ( !strcmp( cmd, "artilleryHint" ) ) {
		if ( cg_artilleryHints.integer ) {
			cg.artilleryHintTime = cg.time;
		}
		return;
	}

	if ( !strcmp( cmd, "artilleryHintOff" ) ) {
		cg.artilleryHintTime = 0;
		return;
	}

	if ( !strcmp( cmd, "sc0" ) ) {
		CG_ParseScore(TEAM_AXIS);
		return;
	} else if ( !strncmp( cmd, "sc", 2 ) && cmd[2] >= '1' && cmd[2] <= '7' && cmd[3] == '\0' ) {
		CG_ParseScore(TEAM_ALLIES);
		return;
	}

	if ( !strcmp( cmd, "WeaponStats" ) ) {
		int i, start = 1;

		for( i = 0; i < WP_NUM_WEAPONS; i++ ) {

			if(!BG_ValidStatWeapon( (weapon_t)i )) {
				continue;
			}

			cgs.playerStats.weaponStats[i].kills =			atoi(CG_Argv(start++));
			cgs.playerStats.weaponStats[i].killedby =		atoi(CG_Argv(start++));
			cgs.playerStats.weaponStats[i].teamkills =		atoi(CG_Argv(start++));
		}

		cgs.playerStats.suicides = atoi(CG_Argv(start++));

		for( i = 0; i < HR_NUM_HITREGIONS; i++ ) {
			cgs.playerStats.hitRegions[i] = atoi(CG_Argv(start++));
		}

		cgs.numOIDtriggers = atoi(CG_Argv(start++));

		for( i = 0; i < cgs.numOIDtriggers; i++ ) {
			cgs.playerStats.objectiveStats[i] = atoi(CG_Argv(start++));
			cgs.teamobjectiveStats[i] = atoi(CG_Argv(start++));
		}

		return;
	}

	if ( !Q_stricmp( cmd, "cpm" ) ) {
		// Match the exact suffix emitted by ClientConnect before translation.
        const char *message = CG_Argv(1);
        const size_t length = strlen(message);
        const auto endsWith = [&](const char *suffix) {
            const size_t len = strlen(suffix);
            return length >= len && !strcmp(message + length - len, suffix);
        };
        const bool connection = endsWith(S_COLOR_WHITE " connected\n") ||
                                endsWith(S_COLOR_WHITE " disconnected\n");
        CG_AddPMItem(PM_MESSAGE, CG_LocalizeServerCommand(message), cgs.media.voiceChatShader,
                     0, NULL, NULL, -1, -1, -1, connection ? 1 : 0);
		return;
	}

	if ( !Q_stricmp( cmd, "cp" ) ) {
		// NERVE - SMF
		int args = trap_Argc();
		char *s;

		if ( args >= 3 ) {
			s = CG_TranslateString( CG_Argv(1) );

			if ( args == 4 ) {
				s = va( "%s%s", CG_Argv( 3 ), s );
			}

			// OSP - for client logging
			if(cg_printObjectiveInfo.integer > 0 && (args == 4 || atoi(CG_Argv(2)) > 1)) {
				CG_Printf("[cgnotify]*** ^3INFO: ^5%s\n", CG_LocalizeServerCommand(CG_Argv(1)));
			}
			CG_PriorityCenterPrint( s, int(SCREEN_HEIGHT - (SCREEN_HEIGHT * 0.20f)), SMALLCHAR_WIDTH, atoi( CG_Argv( 2 ) ) );
		}
		else {
			CG_CenterPrint( CG_LocalizeServerCommand( CG_Argv(1) ), int(SCREEN_HEIGHT - (SCREEN_HEIGHT * 0.20f)), SMALLCHAR_WIDTH );	//----(SA)	modified
		}
		return;
	}
	if ( !Q_stricmp( cmd, "bp" ) ) {
		// NERVE - SMF
		int args = trap_Argc();
		char *s;

		if ( args >= 3 ) {
			s = CG_TranslateString( CG_Argv(1) );

			if ( args == 4 ) {
				s = va( "%s%s", CG_Argv( 3 ), s );
			}

			// OSP - for client logging
			if(cg_printObjectiveInfo.integer > 0 && (args == 4 || atoi(CG_Argv(2)) > 1)) {
				CG_Printf("[cgnotify]*** ^3INFO: ^5%s\n", CG_LocalizeServerCommand(CG_Argv(1)));
			}
			CG_BPrint( s, atoi( CG_Argv( 2 ) ) );
		}
		else {
			CG_BPrint( CG_LocalizeServerCommand( CG_Argv(1) ) );
		}
		return;
	}

	if( !Q_stricmp( cmd, "ksmsg" )) {
		CG_KillSpreeMessages( CG_TranslateString(CG_Argv(1)), atoi(CG_Argv(2)), CG_TranslateString(CG_Argv(3)));
		return;
	}

	// xkill: Custom kill notification (includes revenge status)
	// Format: xkill <victim_clientNum> <isRevenge (0/1)> [knifePoison]
	if( !Q_stricmp( cmd, "xkill" )) {
		int victimNum = atoi(CG_Argv(1));
		qboolean isRevenge = (qboolean)(atoi(CG_Argv(2)) != 0);
		
		if( victimNum >= 0 && victimNum < MAX_CLIENTS && cgs.clientinfo[victimNum].infoValid ) {
			CG_SetKillNotification( cgs.clientinfo[victimNum].name, isRevenge, trap_Argc() > 3 && atoi(CG_Argv(3)) == 1 );
		}
		return;
	}

	// xdeath: Custom death notification (includes if enemy got revenge and attacker HP)
	// Format: xdeath <killer_clientNum> <wasRevenged (0/1)> <attackerHP> [knifePoison]
	if( !Q_stricmp( cmd, "xdeath" )) {
		int killerNum = atoi(CG_Argv(1));
		qboolean wasRevenged = (qboolean)(atoi(CG_Argv(2)) != 0);
		int attackerHP = atoi(CG_Argv(3));
		
		if( killerNum >= 0 && killerNum < MAX_CLIENTS && cgs.clientinfo[killerNum].infoValid ) {
			CG_SetDeathNotification( cgs.clientinfo[killerNum].name, wasRevenged, attackerHP, trap_Argc() > 4 && atoi(CG_Argv(4)) == 1 );
		}
		return;
	}

	// xassist: Kill assist notification
	// Format: xassist <message>
	if( !Q_stricmp( cmd, "xassist" )) {
		CG_SetAssistNotification( CG_Argv(1) );
		return;
	}

	if( !Q_stricmp( cmd, "reqforcespawn" ) ) {
		if( cg_instanttapout.integer ) {
			CG_ForceTapOut_f();
		} else {
			if( cgs.gametype == GT_WOLF_LMS ) {
				trap_UI_Popup( UIMENU_WM_TAPOUT_LMS );
			} else {
				trap_UI_Popup( UIMENU_WM_TAPOUT );
			}
		}
		return;
	}

	if( !Q_stricmp( cmd, "sdbg" ) ) {
		const char *detail = CG_Argv(1);
        // Only use reasons already supplied by the server, never request extra commands.
        const char *reason = strstr(detail, "XP, reason: ");
        if (reason && cg.nextSnap) {
            Q_strncpyz(cg.pendingGainReason, reason + strlen("XP, reason: "), sizeof(cg.pendingGainReason));
        }
        CG_StatsDebugAddText(detail);
		return;
	}

	// RPCS: xmod configstring data sent via server command instead of configstrings
	// Format: "xcs <type> [index] <data>"
	// Types: 1=xmodinfo, 2=xmodinfo2, s=skilllevels, w=weaponscript,
	//        a=axisMapsXP, b=alliedMapsXP, p=playerinfo, c=chargetimes, f=filtercams,
	//        e=endgamestats
	if ( !Q_stricmp( cmd, "xcs" ) ) {
		const char* type = CG_Argv(1);
		if ( !Q_stricmp( type, "1" ) ) {
			Q_strncpyz( cgs.rpcsXmodinfo, CG_Argv(2), sizeof(cgs.rpcsXmodinfo) );
			CG_ParseXmodinfo();
		} else if ( !Q_stricmp( type, "2" ) ) {
			Q_strncpyz( cgs.rpcsXmodinfo2, CG_Argv(2), sizeof(cgs.rpcsXmodinfo2) );
			CG_ParseXmodinfo2();
		} else if ( !Q_stricmp( type, "s" ) ) {
			Q_strncpyz( cgs.rpcsSkillLevels, CG_Argv(2), sizeof(cgs.rpcsSkillLevels) );
			CG_ParseSkillLevels();
		} else if ( !Q_stricmp( type, "w" ) ) {
			int weapon = atoi( CG_Argv(2) );
			const char* data = CG_Argv(3);
			CG_ParseWeaponScript( weapon, data );
		} else if ( !Q_stricmp( type, "a" ) ) {
			Q_strncpyz( cgs.rpcsAxisMapsXP, CG_Argv(2), sizeof(cgs.rpcsAxisMapsXP) );
			CG_ParseTeamXPs( 0 );
		} else if ( !Q_stricmp( type, "b" ) ) {
			Q_strncpyz( cgs.rpcsAlliedMapsXP, CG_Argv(2), sizeof(cgs.rpcsAlliedMapsXP) );
			CG_ParseTeamXPs( 1 );
		} else if ( !Q_stricmp( type, "c" ) ) {
			// Charge times via RPCS
			Q_strncpyz( cgs.rpcsChargeTimes, CG_Argv(2), sizeof(cgs.rpcsChargeTimes) );
			CG_ChargeTimesChanged();
		} else if ( !Q_stricmp( type, "f" ) ) {
			// Filtercams via RPCS
			Q_strncpyz( cgs.rpcsFilterCams, CG_Argv(2), sizeof(cgs.rpcsFilterCams) );
			cg.filtercams = atoi( cgs.rpcsFilterCams ) ? qtrue : qfalse;
		} else if ( !Q_stricmp( type, "awards" ) ) {
            Q_strncpyz(cgs.rpcsRoundAwards, CG_Argv(2), sizeof(cgs.rpcsRoundAwards));
        } else if ( !Q_stricmp( type, "e" ) ) {
			// Endgame stats via RPCS
			Q_strncpyz( cgs.rpcsEndgameStats, CG_Argv(2), sizeof(cgs.rpcsEndgameStats) );
            cgs.dbAwardsParsed = qfalse;
		}
		return;
	}

    if (!Q_stricmp(cmd, "xmod_sync_started")) {
        if (atoi(CG_Argv(1)) == cgs.syncRequestId) cgs.syncRequestId = 0;
        return;
    }

    if (!Q_stricmp(cmd, "xmod_cmdack")) {
        const int epoch = XmodNcsParseRequest(CG_Argv(1));
        const int sequence = XmodNcsParseRequest(CG_Argv(2));
        if (trap_Argc() == 3 && epoch > 0 && sequence > 0)
            CG_ConfirmAutomaticCommands(epoch, sequence);
        return;
    }
    if (!Q_stricmp(cmd, "ncsblock")) {
        int epoch = atoi(CG_Argv(1));
        int sequence = atoi(CG_Argv(2));
        cgs.ncsAckEpoch = epoch;
        cgs.ncsAckSequence = sequence;
        cgs.ncsAckTime = trap_Milliseconds();
        cgs.ncsAckRetries = 0;
        trap_SendClientCommand(va("ncsack %d %d", epoch, sequence));
        return;
    }

	// Each pair carries one NCS resource. Original servers send one pair.
	if (!Q_stricmp(cmd, "ncs")) {
		const int argc = trap_Argc();
		for (int arg = 1; arg + 1 < argc; arg += 2) {
			int index = atoi(CG_Argv(arg));
			CG_ApplyNcsEntry(index, CG_Argv(arg + 1));
		}
		return;
	}

	if ( !Q_stricmp( cmd, "cs" ) ) {
		CG_ConfigStringModified();
		return;
	}

	if ( !Q_stricmp( cmd, "print" ) ) {
		const char *message = CG_Argv( 1 );
		// ET Legacy sends this transient userinfo throttle warning as ordinary print.
		if ( !Q_stricmp( message, "^7Command ^1delayed^7 due to sv_userInfoFloodProtect.\n" ) ) {
			CG_Printf( "[skipnotify]%s", message );
			return;
		}
		CG_Printf( "[cgnotify]%s", CG_LocalizeServerCommand( message ) );
		return;
	}

	if ( !Q_stricmp( cmd, "entnfo0" ) || !Q_stricmp( cmd, "entnfo1" ) ) {
		char buffer[16];
		int allied_number, axis_number;

		trap_Argv(1, buffer, sizeof(buffer));
		axis_number = atoi(buffer);

		trap_Argv(2, buffer, sizeof(buffer));
		allied_number = atoi(buffer);
		
        bool reset = !Q_stricmp( cmd, "entnfo0" ) ? true : false;
		CG_ParseMapEntityInfo( axis_number, allied_number, reset );

		return;
	}

	if ( !Q_stricmp( cmd, "pm" )) {
		char from[64];
		char to[64];
		char tmp[3];
		int sent;
		qboolean sound;

		// Sender
		Q_strncpyz(from, CG_Argv(1), sizeof(from));

		// Recipient
		Q_strncpyz(to, CG_Argv(2), sizeof(to));

		// Number of recipients (minus admins)
		Q_strncpyz(tmp, CG_Argv(3), sizeof(tmp));
		sent = atoi(tmp);

		// Message
		Q_strncpyz(text, CG_Argv(4), sizeof(text));

		// Sound?
		Q_strncpyz(tmp, CG_Argv(5), sizeof(tmp));
		sound = (qboolean)atoi(tmp);

		if (!*from || !*to || !*text)
			return;

		CG_PrivateMessage(from, to, sent, text, sound);
		return;
	}

	if ( !Q_stricmp( cmd, "chat" ) ) {
		const char *s;
        int team;

		if ( cg_teamChatsOnly.integer )
			return;

        // Jaybird - also track team
        team = atoi(CG_Argv(4));

		if ( atoi( CG_Argv( 3 ) ) ) {
			s = CG_LocalizeServerCommand( CG_Argv( 1 ) );
		} else {
			s = CG_Argv( 1 );
		}

		Q_strncpyz( text, s, sizeof(text) );
		CG_RemoveChatEscapeChar( text );
		CG_AddToTeamChat(text, atoi(CG_Argv(2)), team);
		CG_Printf( "%s\n", text );

		return;
	}

	if ( !Q_stricmp( cmd, "tchat" ) ) {
		const int team = atoi(CG_Argv(4));
		std::string message = CG_Argv(1);
		if ((cg_locations.integer & 2) && trap_Argc() == 9) {
			const int start = atoi(CG_Argv(5));
			vec3_t origin;
			for (int i = 0; i < 3; ++i) origin[i] = atoi(CG_Argv(6 + i));
			if (start > 0 && size_t(start) < message.size() && message[start - 1] == '(') {
				const size_t end = message.find("): ", start);
				std::string name;
				if (end != std::string::npos && locationDB.getLocation(origin, name) &&
				    message.size() - (end - start) + name.size() < sizeof(text)) {
					message.replace(start, end - start, name);
				}
			}
		}

		Q_strncpyz(text, atoi(CG_Argv(3)) ? CG_LocalizeServerCommand(message.c_str()) : message.c_str(), sizeof(text));
		CG_RemoveChatEscapeChar( text );
		CG_AddToTeamChat(text, atoi(CG_Argv(2)), team);
		CG_Printf( "%s\n", text ); // JPW NERVE

		return;
	}

	if ( !Q_stricmp( cmd, "vchat" ) ) {
		CG_VoiceChat( SAY_ALL );			// NERVE - SMF - enabled support
		return;
	}

	if ( !Q_stricmp( cmd, "vtchat" ) ) {
		CG_VoiceChat( SAY_TEAM );			// NERVE - SMF - enabled support
		return;
	}

	if ( !Q_stricmp( cmd, "vbchat" ) ) {
		CG_VoiceChat( SAY_BUDDY );
		return;
	}

	// DHM - Nerve :: Allow client to lodge a complaing
	if ( !Q_stricmp( cmd, "complaint" ) && cgs.gamestate == GS_PLAYING) {
		cgs.complaintEndTime = cg.time + 20000;
		cgs.complaintClient = atoi( CG_Argv(1) );

		if ( cgs.complaintClient < 0 )
			cgs.complaintEndTime = cg.time + 10000;

		return;
	}
	// dhm

	if ( !Q_stricmp( cmd, "map_restart" ) ) {
		CG_MapRestart();
		return;
	}

	// OSP - match stats
	if(!Q_stricmp(cmd, "sc")) {
		CG_scores_cmd();
		return;
	}

	// OSP - weapon stats parsing
	if(!Q_stricmp(cmd, "ws")) {
		if(cgs.dumpStatsTime > cg.time) {
			CG_dumpStats();
		} else {
			CG_parseWeaponStats_cmd(CG_printConsoleString);
			cgs.dumpStatsTime = 0;
		}

		return;
	}
	if(!Q_stricmp(cmd, "wws")) {
		CG_wstatsParse_cmd();
		return;
	}
	if(!Q_stricmp(cmd, "gstats")) {
		CG_parseWeaponStatsGS_cmd();
		return;
	}

	// OSP - "topshots"-related commands
	if(!Q_stricmp(cmd, "astats")) {
		CG_parseTopShotsStats_cmd(qtrue, CG_printConsoleString);
		return;
	}
	if(!Q_stricmp(cmd, "astatsb")) {
		CG_parseTopShotsStats_cmd(qfalse, CG_printConsoleString);
		return;
	}
	if(!Q_stricmp(cmd, "bstats")) {
		CG_parseBestShotsStats_cmd(qtrue, CG_printConsoleString);
		return;
	}
	if(!Q_stricmp(cmd, "bstatsb")) {
		CG_parseBestShotsStats_cmd(qfalse, CG_printConsoleString);
		return;
	}
	if(!Q_stricmp(cmd, "wbstats")) {
		CG_topshotsParse_cmd(qtrue);
		return;
	}

	// Gordon: single weapon stat (requested weapon stats)
	if( !Q_stricmp( cmd, "rws" ) ) {
		CG_ParseWeaponStats();
		return;
	}
	if( !Q_stricmp( cmd, "portalcampos" ) ) {
		CG_ParsePortalPos();
		return;
	}

	if ( !Q_stricmp( cmd, "startCam" ) ) {
		CG_StartCamera( CG_Argv(1), (qboolean)atoi(CG_Argv(2)) );
		return;
	}

	if ( !Q_stricmp( cmd, "SetInitialCamera" ) ) {
		CG_SetInitialCamera( CG_Argv(1), (qboolean)atoi(CG_Argv(2)) );
		return;
	}

	if ( !Q_stricmp( cmd, "stopCam" ) ) {
		CG_StopCamera();
		return;
	}

	if ( !Q_stricmp( cmd, "setspawnpt" ) ) {
		cg.selectedSpawnPoint = atoi(CG_Argv(1)) + 1;
		return;
	}

	if ( !strcmp( cmd, "rockandroll" ) ) {	// map loaded, game is ready to begin.
		// Arnout: FIXME: re-enable when we get menus that deal with fade properly
//		CG_Fade(0, 0, 0, 255, cg.time, 0);		// go black
		//trap_UI_Popup("pregame");				// start pregame menu
		//trap_Cvar_Set("cg_norender", "1");	// don't render the world until the player clicks in and the 'playerstart' func has been called (g_main in G_UpdateCvars() ~ilne 949)

		trap_S_FadeAllSound(1.0f, 1000, qfalse);	// fade sound up

		return;
	}

	if ( !Q_stricmp( cmd, "application" ) ) {
		cgs.applicationEndTime = cg.time + 20000;
		cgs.applicationClient = atoi( CG_Argv(1) );

		if ( cgs.applicationClient < 0 )
			cgs.applicationEndTime = cg.time + 10000;

		return;
	}

	if ( !Q_stricmp( cmd, "invitation" ) ) {
		cgs.invitationEndTime = cg.time + 20000;
		cgs.invitationClient = atoi( CG_Argv(1) );

		if ( cgs.invitationClient < 0 )
			cgs.invitationEndTime = cg.time + 10000;

		return;
	}

	if ( !Q_stricmp( cmd, "proposition" ) ) {
		cgs.propositionEndTime = cg.time + 20000;
		cgs.propositionClient = atoi( CG_Argv(1) );
		cgs.propositionClient2 = atoi( CG_Argv(2) );

		if ( cgs.propositionClient < 0 )
			cgs.propositionEndTime = cg.time + 10000;

		return;
	}

	if( !Q_stricmp( cmd, "aft" ) ) {
		cgs.autoFireteamEndTime = cg.time + 20000;
		cgs.autoFireteamNum = atoi( CG_Argv(1) );

		if( cgs.autoFireteamNum < -1 ) {
			cgs.autoFireteamEndTime = cg.time + 10000;
		}
		return;
	}
	
	if( !Q_stricmp( cmd, "aftc" ) ) {
		cgs.autoFireteamCreateEndTime = cg.time + 20000;
		cgs.autoFireteamCreateNum = atoi( CG_Argv(1) );

		if( cgs.autoFireteamCreateNum < -1 ) {
			cgs.autoFireteamCreateEndTime = cg.time + 10000;
		}
		return;
	}

	if( !Q_stricmp( cmd, "aftj" ) ) {
		cgs.autoFireteamJoinEndTime = cg.time + 20000;
		cgs.autoFireteamJoinNum = atoi( CG_Argv(1) );

		if( cgs.autoFireteamJoinNum < -1 ) {
			cgs.autoFireteamJoinEndTime = cg.time + 10000;
		}
		return;
	}

	if ( Q_stricmp (cmd, "remapShader") == 0 ) {
		if (trap_Argc() == 4) {
			trap_R_RemapShader(CG_Argv(1), CG_Argv(2), CG_Argv(3));
		}
	}

//GS Copied in code from old source for mu_start, mu_play & mu_stop
	//
	// music
	//

	// loops \/
	if ( !Q_stricmp( cmd, "mu_start" ) ) {	// has optional parameter for fade-up time
		int fadeTime = 0;	// default to instant start

		Q_strncpyz( text, CG_Argv(2), MAX_SAY_TEXT );
		if (strlen(text))
			fadeTime = atoi(text);

		trap_S_StartBackgroundTrack( CG_Argv(1), CG_Argv(1), fadeTime );
		return;
	}
	// plays once then back to whatever the loop was \/
	if ( !Q_stricmp( cmd, "mu_play" ) ) {	// has optional parameter for fade-up time
		int fadeTime = 0;	// default to instant start

		Q_strncpyz( text, CG_Argv(2), MAX_SAY_TEXT );
		if (strlen(text))
			fadeTime = atoi(text);

		trap_S_StartBackgroundTrack( CG_Argv(1), "onetimeonly", fadeTime );
		return;
	}

	if ( !Q_stricmp( cmd, "mu_stop" ) ) {	// has optional parameter for fade-down time
		int fadeTime = 0;	// default to instant stop

		Q_strncpyz( text, CG_Argv(1), MAX_SAY_TEXT );
		if (strlen(text))
			fadeTime = atoi(text);

		trap_S_FadeBackgroundTrack(0.0f, fadeTime, 0);
		trap_S_StartBackgroundTrack( "", "", -2);	// '-2' for 'queue looping track' (QUEUED_PLAY_LOOPED)
		return;
	}
	if ( !Q_stricmp( cmd, "mu_fade" ) ) {
		trap_S_FadeBackgroundTrack(atof(CG_Argv(1)), atoi(CG_Argv(2)), 0 );
		return;
	}

	if ( !Q_stricmp( cmd, "snd_fade" ) ) {
		trap_S_FadeAllSound(atof(CG_Argv(1)), atoi(CG_Argv(2)), (qboolean)atoi(CG_Argv(3)));
		return;
	}

	if (!Q_stricmp(cmd, "ftCommands")) {
		char info[MAX_INFO_STRING];
		trap_Argv(1, info, sizeof(info));

		cg.botMenuIcons = atoi(info);

		return;
	}

	// ensure a file gets into a build (mainly for scripted music calls)
	if(!Q_stricmp(cmd, "addToBuild")) {
		fileHandle_t f;

		if( !cg_buildScript.integer )
			return;

		// just open the file so it gets copied to the build dir
		//CG_FileTouchForBuild(CG_Argv(1));
		trap_FS_FOpenFile( CG_Argv(1), &f, FS_READ );
		trap_FS_FCloseFile( f );
		return;
	}
	
	// ydnar: bug 267: server sends this command when it's about to kill the current server, before the client can reconnect
	if( !Q_stricmp( cmd, "spawnserver" ) )
	{
		// print message informing player the server is restarting with a new map
		CG_PriorityCenterPrint( va( "%s", CG_TranslateString( "^3Server Restarting" ) ), int(SCREEN_HEIGHT - (SCREEN_HEIGHT * 0.25f)), SMALLCHAR_WIDTH, 999999 );
		
		// hack here
		cg.serverRespawning = qtrue;
		
		// fade out over the course of 5 seconds, should be enough (nuking: atvi bug 3793)
		//%	CG_Fade( 0, 0, 0, 255, cg.time, 5000 );
		
		return;
	}
	
	if( CG_Debriefing_ServerCommand( cmd ) ) {
		return;
	}
	
	// Check if the server commands handler can handle this command
	if (xmod::g_serverCommandsHandler) {
		std::vector<std::string> arguments;
		for (int i = 1; i < trap_Argc(); ++i) {
			const char* arg = CG_Argv(i);
			if (arg) {
				arguments.push_back(arg);
			}
		}
		
		if (xmod::g_serverCommandsHandler->check(cmd, arguments)) {
			return;
		}
	}
	
	// Fallback for guid_request if handler not available
	if (!strcmp(cmd, "guid_request")) {
		xm_client_auth::handleGuidRequest();
		return;
	}
	
	CG_Printf( "Unknown client game command: %s\n", cmd );
}


/*
====================
CG_ExecuteNewServerCommands

Execute all of the server commands that were received along
with this this snapshot.
====================
*/
void CG_ExecuteNewServerCommands( int latestSequence ) {
	while ( cgs.serverCommandSequence < latestSequence ) {
        if (disconnectQueued) return;
		if ( trap_GetServerCommand( ++cgs.serverCommandSequence ) ) {
			CG_ServerCommand();
		}
	}
}
