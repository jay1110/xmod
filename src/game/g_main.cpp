#include <game/xp_score.h>
#include <bgame/impl.h>
#include <game/g_antirush.h>
#include <game/g_customvote.h>
#include <game/g_mapvote.h>
#include <omnibot/et/g_etbot_interface.h>
#include <omnibot/common/BotExports.h>
#include <game/g_lua.h>
#include <game/jxac/jxac_server.h>
#include <game/xmod_globals.h>
#include <game/g_geoip.h>
#include <game/g_weaponscripts.h>
#include <game/vpn_globals.h>
#include <climits>

// Forward declaration for Bot_Event_EntityCreated (defined in g_etbot_interface.cpp)
void Bot_Event_EntityCreated(gentity_t *pEnt);

level_locals_t	level;

typedef struct {
	vmCvar_t	*vmCvar;
	char		*cvarName;
	char		*defaultString;
	int			cvarFlags;
	int			modificationCount;	// for tracking changes
	qboolean	trackChange;		// track this variable, and announce if changed
	qboolean	fConfigReset;		// OSP: set this var to the default on a config reset
	qboolean	teamShader;			// track and if changed, update shader state
} cvarTable_t;

gentity_t		g_entities[MAX_GENTITIES];
gclient_t		g_clients[MAX_CLIENTS];

g_campaignInfo_t g_campaigns[MAX_CAMPAIGNS];

mapEntityData_Team_t mapEntityData[2];

vmCvar_t	g_OmniBotPath;
vmCvar_t	g_OmniBotEnable;
vmCvar_t	g_OmniBotFlags;
vmCvar_t	g_OmniBotPlaying;

vmCvar_t	g_gametype;
vmCvar_t	g_fraglimit;
vmCvar_t	g_timelimit;
vmCvar_t	g_friendlyFire;
vmCvar_t	g_password;
vmCvar_t	sv_privatepassword;
vmCvar_t	g_maxclients;
vmCvar_t	g_maxGameClients;
vmCvar_t	g_minGameClients;		// NERVE - SMF
vmCvar_t	g_dedicated;
vmCvar_t	g_speed;
vmCvar_t	g_gravity;
vmCvar_t	g_cheats;
vmCvar_t	g_knockback;
vmCvar_t	g_forcerespawn;
vmCvar_t	g_inactivity;
vmCvar_t	g_debugMove;
vmCvar_t	g_debugDamage;
vmCvar_t	g_debugAlloc;
vmCvar_t	g_debugEntityBudget;

// NERVE - SMF
vmCvar_t	g_nextTimeLimit;
vmCvar_t	g_userTimeLimit;
vmCvar_t	g_userAlliedRespawnTime;
vmCvar_t	g_userAxisRespawnTime;
vmCvar_t	g_currentRound;
vmCvar_t	g_noTeamSwitching;
vmCvar_t	g_altStopwatchMode;
vmCvar_t	g_swapteams;
// -NERVE - SMF

vmCvar_t	g_restarted;
vmCvar_t	g_log;
vmCvar_t	g_logSync;
vmCvar_t	voteFlags;
vmCvar_t g_allowvote;
vmCvar_t	g_complaintlimit;		// DHM - Nerve
vmCvar_t	g_ipcomplaintlimit;
vmCvar_t	g_filtercams;
vmCvar_t	g_maxlives;				// DHM - Nerve
vmCvar_t	g_maxlivesRespawnPenalty;
vmCvar_t g_floodProtect, g_floodThreshold, g_floodWait;
static vmCvar_t g_floodProtection;
static int floodProtectRevision;
vmCvar_t	g_voiceChatsAllowed;	// DHM - Nerve
vmCvar_t	g_alliedmaxlives;		// Xian
vmCvar_t	g_axismaxlives;			// Xian
vmCvar_t	g_fastres;				// Xian
vmCvar_t	g_fastResMsec;
vmCvar_t	g_knifeonly;			// Xian
vmCvar_t	g_enforcemaxlives;		// Xian

vmCvar_t	g_needpass;
vmCvar_t	g_balancedteams;
vmCvar_t	g_doWarmup;
vmCvar_t	g_teamAutoJoin;
vmCvar_t	g_teamForceBalance;
vmCvar_t	g_banIPs;
vmCvar_t	g_filterBan;
vmCvar_t	g_smoothClients;
vmCvar_t	pmove_fixed;
vmCvar_t	pmove_msec;

// Rafael
vmCvar_t	g_scriptName;		// name of script file to run (instead of default for that map)

vmCvar_t	g_developer;

// JPW NERVE multiplayer reinforcement times
vmCvar_t		g_redlimbotime;
vmCvar_t		g_bluelimbotime;
// charge times for character class special weapons
vmCvar_t		g_medicChargeTime;
vmCvar_t		g_engineerChargeTime;
vmCvar_t		g_LTChargeTime;
vmCvar_t		g_soldierChargeTime;
// screen shakey magnitude multiplier

// Gordon
vmCvar_t		g_antilag;

// OSP
vmCvar_t		g_spectatorInactivity;
vmCvar_t		g_inactivityOptions;
vmCvar_t		match_latejoin;
vmCvar_t		match_minplayers;
vmCvar_t		match_mutespecs;
vmCvar_t		match_readypercent;
vmCvar_t		match_timeoutcount;
vmCvar_t		match_timeoutlength;
vmCvar_t		match_warmupDamage;
vmCvar_t		server_autoconfig;
vmCvar_t		team_maxplayers;
vmCvar_t		team_nocontrols;
vmCvar_t		server_motd0;
vmCvar_t		server_motd1;
vmCvar_t		server_motd2;
vmCvar_t		server_motd3;
vmCvar_t		server_motd4;
vmCvar_t		server_motd5;
vmCvar_t		vote_allow_comp;
vmCvar_t		vote_allow_gametype;
vmCvar_t		vote_allow_generic;
vmCvar_t vote_allow_poll;
vmCvar_t vote_allow_antilag;
vmCvar_t vote_allow_nextcampaign;
vmCvar_t vote_allow_restartcampaign;
vmCvar_t		vote_allow_kick;
vmCvar_t		vote_allow_map;
vmCvar_t		vote_allow_matchreset;
vmCvar_t		vote_allow_matchrestart;
vmCvar_t		vote_allow_mutespecs;
vmCvar_t		vote_allow_nextmap;
vmCvar_t		vote_allow_pub;
vmCvar_t		vote_allow_referee;
vmCvar_t		vote_allow_shuffleteamsxp;
vmCvar_t        vote_allow_surrender, vote_allow_shuffleteams, vote_allow_shuffleteams_norestart, vote_allow_swapteamsrestart;
vmCvar_t		vote_allow_startmatch;
vmCvar_t		vote_allow_swapteams;
vmCvar_t		vote_allow_friendlyfire;
vmCvar_t		vote_allow_timelimit;
vmCvar_t		vote_allow_warmupdamage;
vmCvar_t		vote_allow_balancedteams;
vmCvar_t		vote_allow_muting;
vmCvar_t		vote_limit;
vmCvar_t		vote_percent;
vmCvar_t		z_serverflags;


vmCvar_t		g_covertopsChargeTime;
vmCvar_t		refereePassword;
vmCvar_t		g_debugConstruct;
vmCvar_t		g_landminetimeout;

// Variable for setting the current level of debug printing/logging
// enabled in bot scripts and regular scripts.
// Added by Mad Doctor I, 8/23/2002
vmCvar_t		g_scriptDebugLevel;
vmCvar_t		g_movespeed;

vmCvar_t g_axismapxp;
vmCvar_t g_alliedmapxp;
vmCvar_t g_oldCampaign;
vmCvar_t g_currentCampaign;
vmCvar_t g_currentCampaignMap;

// Arnout: for LMS
vmCvar_t g_axiswins;
vmCvar_t g_alliedwins;
vmCvar_t g_lms_teamForceBalance;
vmCvar_t g_lms_roundlimit;
vmCvar_t g_lms_matchlimit;
vmCvar_t g_lms_currentMatch;
vmCvar_t g_lms_lockTeams;
vmCvar_t g_lms_followTeamOnly;

vmCvar_t		url;

vmCvar_t		g_letterbox;
vmCvar_t		bot_enable;

vmCvar_t		g_debugSkills;
vmCvar_t		g_heavyWeaponRestriction;
vmCvar_t		g_autoFireteams;

vmCvar_t		g_nextmap;
vmCvar_t		g_nextcampaign;

vmCvar_t		g_disableComplaints;

/*********************
* Start Xmod Cvars *
*********************/
vmCvar_t		sv_uptime;
vmCvar_t		sv_uptimeStamp;
vmCvar_t		g_privateMessages;
vmCvar_t		g_playDead;
vmCvar_t		g_corpseDrag;
vmCvar_t		g_shove;
vmCvar_t		g_classChange;
vmCvar_t		team_maxArtillery;
vmCvar_t team_airstrikeTime, team_artyTime, g_fieldOps;
vmCvar_t g_medPackSinkDelay, g_ammoPackSinkDelay;
vmCvar_t		g_artilleryHints;
vmCvar_t		g_dragCorpse;
vmCvar_t		g_killingSpree;
vmCvar_t		g_xpSave;
vmCvar_t		g_xpSaveTimeout;
vmCvar_t        g_XPDecay, g_XPDecayRate, g_XPDecayFloor;
vmCvar_t        g_maxLevelBattleSense, g_maxLevelEngineer, g_maxLevelMedic, g_maxLevelFieldOp;
vmCvar_t        g_maxLevelLightWeapons, g_maxLevelSoldier, g_maxLevelCovertOp;
vmCvar_t        n_noSkillUpgrades, g_maxXP, g_resetXPMapCount;
vmCvar_t		g_xpMax;
vmCvar_t		g_xpCap;
vmCvar_t		g_ammoRechargeTime;
vmCvar_t		g_healthRechargeTime;
vmCvar_t		g_packDistance;
vmCvar_t        g_poisonCure;
vmCvar_t        g_sniperWarOptions;
vmCvar_t        g_rockets;
vmCvar_t        g_missileSpeed;
vmCvar_t        g_missileHealth;
vmCvar_t        g_tripmineTimeout;
vmCvar_t		g_dropHealth;
vmCvar_t		g_dropAmmo;
vmCvar_t		g_saveCampaignStats;
vmCvar_t		g_intermissionTime;
vmCvar_t		g_intermissionReadyPercent;
vmCvar_t		g_spectator;
vmCvar_t		g_spawnInvul;
vmCvar_t		g_shoveNoZ;
vmCvar_t		g_mapConfigs;
vmCvar_t		g_slashKill;

vmCvar_t		g_censor;
vmCvar_t		g_censorPenalty;
vmCvar_t g_censorNames, g_censorMuteTime, g_rulesFile, g_bannerFile;

vmCvar_t		g_moverScale;
vmCvar_t		g_goomba;
vmCvar_t		g_headshot;
vmCvar_t		g_shortcuts;
vmCvar_t		g_campaignFile;
vmCvar_t		g_truePing;
vmCvar_t		sv_fps;
vmCvar_t		g_shoutcastpassword;
vmCvar_t		g_damagexp;
vmCvar_t		g_mapScriptDirectory;
vmCvar_t		g_logOptions;
vmCvar_t		g_userConfig;
vmCvar_t		g_fear;
vmCvar_t		g_reflectFriendlyFire;
vmCvar_t		g_teamDamageRestriction;
vmCvar_t		g_teamDamageMinHits;
vmCvar_t		vote_voteBased;
vmCvar_t		vote_minPercent;
vmCvar_t        g_muteTime;
vmCvar_t        g_antiwarp;
vmCvar_t        g_antirush;
vmCvar_t        g_antirushTime;

// GeoIP Country Flags
vmCvar_t        g_countryflags;

vmCvar_t        sv_maxRate;

// Class specific
vmCvar_t		g_engineers;
vmCvar_t        g_preciseLandmineTrigger;
vmCvar_t		g_soldiers;

vmCvar_t		g_medicSelfHealDelay;
vmCvar_t		g_medics;
vmCvar_t		g_classesMaxHP;

// Killing Sprees
vmCvar_t		g_killSpreeLevels;
vmCvar_t		g_loseSpreeLevels;

// Custom levels
vmCvar_t		g_levels_battlesense;
vmCvar_t		g_levels_covertops;
vmCvar_t		g_levels_engineer;
vmCvar_t		g_levels_fieldops;
vmCvar_t		g_levels_lightweapons;
vmCvar_t		g_levels_medic;
vmCvar_t		g_levels_soldier;
vmCvar_t		g_defaultSkills;

// Banners
vmCvar_t		g_bannerLocation;
vmCvar_t		g_bannerTime;
vmCvar_t		g_banners;

///////////////////////////////////////////////////////////////////////////////

// Warn
vmCvar_t        g_warnDecay;
vmCvar_t        g_warnMuteLevel;
vmCvar_t        g_warnBanLevel;

// Canister kicking
vmCvar_t        g_canisterKick;
vmCvar_t        g_canisterKickOwner;
vmCvar_t        g_canisterKickDistance;

// Dual SMG
vmCvar_t        g_dualSMG;

// Pick any weapon
vmCvar_t        g_pickAnyWeapon;

// Damage weapons (shoot to destroy)
vmCvar_t        g_damageweapons;

// Weapon scripts directory
vmCvar_t        g_weaponScriptsDir;

// New gameplay cvars
vmCvar_t        g_noAttackInvul;     // Lose spawn protection when attacking
vmCvar_t        g_spectatorNames;    // Spectators see names above players
vmCvar_t        g_teamChangeDelay;   // Minimum delay in ms before team change
vmCvar_t        g_revenge;           // Show "REVENGE!" and award 1XP
vmCvar_t        g_noReload;          // Unlimited ammo, clips auto-refill
vmCvar_t        g_noCharge;          // No charge usage
vmCvar_t        g_instantSpawn;      // Players respawn instantly
vmCvar_t        g_mapRecords;
vmCvar_t        g_playerProfiles;
vmCvar_t        g_userMail;
vmCvar_t        g_maxMapsVotedFor;
vmCvar_t        g_minMapAge;
vmCvar_t        g_excludedMaps;
vmCvar_t        g_mapVoteFlags;
vmCvar_t        g_DMOptions;
vmCvar_t        g_DMFragLimit;
vmCvar_t        g_TDMScore;
vmCvar_t        g_TDMOptions;
vmCvar_t        g_TDMObjBonus;
vmCvar_t        g_instantJoinTeam;   // 1=instant spawn from spectator, 2=also from other team
vmCvar_t        g_spawnInvulNoClip;  // Players can pass through bodies during spawn invul

// Kill Assistance
vmCvar_t        g_killAssistances;   // Enable kill assistance XP and notifications

// Multi-Revive System
vmCvar_t        g_reviveSpreeOptions;// Bitflags for revive spree options
vmCvar_t        g_multiReviveTime;   // Max delay between revives for multi-revive

// Admin Chat
vmCvar_t        g_adminChat;         // Enable admin chat
static vmCvar_t g_commandEditorLevel;

// Missile Cameras
vmCvar_t        g_missileCams;       // Bitflag: 1=Panzer, 2=Mortar, 4=Rifle Grenade

// Drop Objective / Drop Weapon
vmCvar_t        g_dropObj;           // Max times per life a player can drop the objective (0=disabled)
vmCvar_t        g_allowDropWeapon;   // Allow players to drop their primary weapon (0=disabled, 1=enabled)

// OS/Architecture support
vmCvar_t        g_oss;               // Supported OS/architecture bitflags for server browser

/*********************
* End Xmod Cvars   *
*********************/

cvarTable_t		gameCvarTable[] = {
    { &g_commandEditorLevel, "g_commandEditorLevel", "0", CVAR_TEMP },
    // Xmod CVARS
    { NULL, "g_xmod_title",       XMOD_title,       CVAR_ROM },
    { NULL, "g_xmod_buildTarget", XMOD_buildTarget, CVAR_ROM },
    { NULL, "g_xmod_repoLCDate",  XMOD_repoLCDate,  CVAR_ROM },
    { NULL, "g_xmod_repoLCRev",   XMOD_repoLCRev,   CVAR_ROM },
    { NULL, "g_xmod_repoUUID",    XMOD_repoUUID,    CVAR_ROM },

    { &sv_uptime,      "sv_uptime",      ""  , CVAR_ROM },
    { &sv_uptimeStamp, "sv_uptimeStamp", "-1", CVAR_ROM },

	{ &g_moverScale,		"g_moverScale",			"1.0",		CVAR_ARCHIVE },
	{ &g_privateMessages,	"g_privateMessages",	"0",		CVAR_ARCHIVE },
	{ &g_playDead,			"g_playDead",			"0",		CVAR_ARCHIVE },
	{ &g_dragCorpse,		"g_dragCorpse",			"0",		CVAR_ARCHIVE },
	{ &g_shove,				"g_shove",				"0",		CVAR_ARCHIVE },
	{ &g_classChange,		"g_classChange",		"0",		CVAR_ARCHIVE },
	{ &team_maxArtillery,	"team_maxArtillery",	"6",		CVAR_ARCHIVE | CVAR_XMODINFO },
	{ &team_airstrikeTime, "team_airstrikeTime", "0", CVAR_ARCHIVE },
	{ &team_artyTime, "team_artyTime", "0", CVAR_ARCHIVE },
	{ &g_fieldOps, "g_fieldOps", "-1", CVAR_ARCHIVE },
	{ &g_medPackSinkDelay, "g_medPackSinkDelay", "30000", CVAR_ARCHIVE },
	{ &g_ammoPackSinkDelay, "g_ammoPackSinkDelay", "30000", CVAR_ARCHIVE },
	{ &g_artilleryHints,	"g_artilleryHints",		"1",		CVAR_ARCHIVE },
	{ &g_xpSave,			"g_xpSave",				"0",		CVAR_ARCHIVE | CVAR_LATCH },
	{ &g_xpSaveTimeout,		"g_xpSaveTimeout",		"1h",		CVAR_ARCHIVE },
	{ &g_XPDecay,               "g_XPDecay",               "0",   CVAR_ARCHIVE },
	{ &g_XPDecayRate,           "g_XPDecayRate",           "0.0", CVAR_ARCHIVE },
	{ &g_XPDecayFloor,          "g_XPDecayFloor",          "0",   CVAR_ARCHIVE },
	{ &g_maxLevelBattleSense,   "g_maxLevelBattleSense",   "6",   CVAR_ARCHIVE },
	{ &g_maxLevelEngineer,      "g_maxLevelEngineer",      "6",   CVAR_ARCHIVE },
	{ &g_maxLevelMedic,         "g_maxLevelMedic",         "6",   CVAR_ARCHIVE },
	{ &g_maxLevelFieldOp,       "g_maxLevelFieldOp",       "6",   CVAR_ARCHIVE },
	{ &g_maxLevelLightWeapons,  "g_maxLevelLightWeapons",  "6",   CVAR_ARCHIVE },
	{ &g_maxLevelSoldier,       "g_maxLevelSoldier",       "6",   CVAR_ARCHIVE },
	{ &g_maxLevelCovertOp,      "g_maxLevelCovertOp",      "6",   CVAR_ARCHIVE },
	{ &n_noSkillUpgrades,       "n_noSkillUpgrades",       "0",   CVAR_ARCHIVE },
	{ &g_maxXP,                 "g_maxXP",                "-1",   CVAR_ARCHIVE },
	{ &g_resetXPMapCount,       "g_resetXPMapCount",       "0",   CVAR_ARCHIVE | CVAR_SERVERINFO },
	{ &g_xpMax,				"g_xpMax",				"0",		CVAR_ARCHIVE },
	{ &g_xpCap,				"g_xpCap",				"0",		CVAR_ARCHIVE },
	{ &g_ammoRechargeTime,	"g_ammoRechargeTime",	"60000",	CVAR_ARCHIVE },
	{ &g_healthRechargeTime,"g_healthRechargeTime",	"10000",	CVAR_ARCHIVE },
	{ &g_sniperWarOptions, "g_sniperWarOptions", "-1", CVAR_ARCHIVE | CVAR_XMODINFO },
	{ &g_rockets, "g_rockets", "0", CVAR_ARCHIVE },
	{ &g_missileSpeed, "g_missileSpeed", "0", CVAR_ARCHIVE },
	{ &g_missileHealth, "g_missileHealth", "-1", CVAR_ARCHIVE },
	{ &g_tripmineTimeout, "g_tripmineTimeout", "-1", CVAR_ARCHIVE },
	{ &g_poisonCure, "g_poisonCure", "14", CVAR_ARCHIVE },
	{ &g_packDistance,		"g_packDistance",		"1",		CVAR_ARCHIVE },
	{ &g_dropHealth,		"g_dropHealth",			"0",		CVAR_ARCHIVE },
	{ &g_dropAmmo,			"g_dropAmmo",			"0",		CVAR_ARCHIVE },
	{ &g_saveCampaignStats,	"g_saveCampaignStats",	"1",		CVAR_ARCHIVE },
	{ &g_intermissionTime,	"g_intermissionTime",	"60",		0 },
	{ &g_intermissionReadyPercent, "g_intermissionReadyPercent", "100", 0 },
	{ &g_spectator,			"g_spectator",			"0",		CVAR_ARCHIVE },
	{ &g_spawnInvul,		"g_spawnInvul",			"3",		CVAR_ARCHIVE },
	{ &g_shoveNoZ,			"g_shoveNoZ",			"0",		CVAR_ARCHIVE },
	{ &g_mapConfigs,		"g_mapConfigs",			"",			CVAR_ARCHIVE },
	{ &g_slashKill,			"g_slashKill",			"0",		CVAR_ARCHIVE },
	{ &g_fear,				"g_fear",				"0",		CVAR_ARCHIVE },
	{ &g_reflectFriendlyFire,"g_reflectFriendlyFire","100",		CVAR_ARCHIVE },
	{ &g_teamDamageRestriction,"g_teamDamageRestriction","0",	0 },
	{ &g_teamDamageMinHits,	"g_teamDamageMinHits",	"6",		0 },
	{ &vote_voteBased,		"vote_voteBased",		"0",		0 },
	{ &vote_minPercent,		"vote_minPercent",		"0",		0 },

	{ &g_censor,			"g_censor",				"0",		0 },
	{ &g_censorNames,       "g_censorNames",       "",         CVAR_ARCHIVE },
    { &g_censorMuteTime,    "g_censorMuteTime",    "-1",       CVAR_ARCHIVE },
    { &g_rulesFile,         "g_rulesFile",         "",         CVAR_ARCHIVE },
    { &g_bannerFile,        "g_bannerFile",        "",         CVAR_ARCHIVE },
	{ &g_censorPenalty,		"g_censorPenalty",		"0",		0 },

	{ &g_goomba,			"g_goomba",				"0",		CVAR_ARCHIVE },
	{ &g_headshot,			"g_headshot",			"0",		CVAR_ARCHIVE },
	{ &g_shortcuts,			"g_shortcuts",			"0",		CVAR_ARCHIVE },
	{ &g_campaignFile,		"g_campaignFile",		"",			0 },
	{ &g_truePing,			"g_truePing",			"1",		0 },
	{ &sv_fps,				"sv_fps",				"20",		CVAR_SYSTEMINFO | CVAR_ARCHIVE },
	{ &g_shoutcastpassword,	"g_shoutcastpassword",	"",			0 },
	{ &g_damagexp,			"g_damagexp",			"0",		0 },
	{ &g_mapScriptDirectory,"g_mapScriptDirectory",	"",			0 },
	{ &g_logOptions,		"g_logOptions",			"0",		0 },
	{ &g_userConfig,		"g_userConfig",			"xmod.db",	CVAR_ARCHIVE },
    { &g_muteTime,          "g_muteTime",           "0",        0 },
    { &g_antiwarp,          "g_antiwarp",           "1",        0 },
    { &g_antirush,          "g_antirush",           "0",        CVAR_ARCHIVE },
    { &g_antirushTime,      "g_antirushTime",       "30",       CVAR_ARCHIVE },
    { &g_countryflags,      "g_countryflags",       "1",        CVAR_ARCHIVE },

    { &sv_maxRate,          "sv_maxRate",           "90000",    CVAR_SYSTEMINFO | CVAR_ARCHIVE },

	// Class specific
	{ &g_engineers,			"g_engineers",			"0",		CVAR_ARCHIVE },
    { &g_preciseLandmineTrigger, "g_preciseLandmineTrigger", "0", CVAR_ARCHIVE },
	{ &g_soldiers,			"g_soldiers",			"0",		CVAR_ARCHIVE },

    { &g_medicSelfHealDelay, "g_medicSelfHealDelay", "0",       CVAR_ARCHIVE },
    { &g_medics,             "g_medics",             "0",       CVAR_ARCHIVE },
    { &g_classesMaxHP,       "g_classesMaxHP",       "0 0 0 0 0", CVAR_ARCHIVE },

	// Custom Levels
	{ &g_levels_battlesense,"g_levels_battlesense",	"",			CVAR_ARCHIVE },
	{ &g_levels_covertops,	"g_levels_covertops",	"",			CVAR_ARCHIVE },
	{ &g_levels_engineer,	"g_levels_engineer",	"",			CVAR_ARCHIVE },
	{ &g_levels_fieldops,	"g_levels_fieldops",	"",			CVAR_ARCHIVE },
	{ &g_levels_lightweapons,"g_levels_lightweapons","",		CVAR_ARCHIVE },
	{ &g_levels_medic,		"g_levels_medic",		"",			CVAR_ARCHIVE },
	{ &g_levels_soldier,	"g_levels_soldier",		"",			CVAR_ARCHIVE },
	{ &g_defaultSkills,		"g_defaultSkills",		"",			CVAR_ARCHIVE },

	// Killing Sprees
	{ &g_killingSpree,		"g_killingSpree",		"0",		CVAR_LATCH },
	{ &g_killSpreeLevels,	"g_killSpreeLevels",	"",			0 },
	{ &g_loseSpreeLevels,	"g_loseSpreeLevels",	"",			0 },

	// Banners
	{ &g_bannerTime,		"g_bannerTime",			"5",		CVAR_ARCHIVE },
	{ &g_bannerLocation,	"g_bannerLocation",		"0",		CVAR_ARCHIVE },
	{ &g_banners,			"g_banners",			"0",		CVAR_ARCHIVE },

    // Warn
    { &g_warnDecay,         "g_warnDecay",          "1",        0 },
    { &g_warnMuteLevel,     "g_warnMuteLevel",      "50",       0 },
    { &g_warnBanLevel,      "g_warnBanLevel",       "100",      0 },

    // Canister kicking
    { &g_canisterKick,          "g_canisterKick",           "0",        CVAR_ARCHIVE },
    { &g_canisterKickOwner,     "g_canisterKickOwner",      "0",        CVAR_ARCHIVE },
    { &g_canisterKickDistance,  "g_canisterKickDistance",   "250",      CVAR_ARCHIVE },

    // Dual SMG
    { &g_dualSMG,           "g_dualSMG",            "0",        CVAR_ARCHIVE },

    // Pick any weapon
    { &g_pickAnyWeapon,     "g_pickAnyWeapon",      "0",        CVAR_ARCHIVE },

    // Damage weapons (shoot to destroy)
    { &g_damageweapons,     "g_damageweapons",      "0",        CVAR_ARCHIVE },

    // Clients need the directory in SERVERINFO to load matching weapon media.
    { &g_weaponScriptsDir,  "g_weaponScriptsDir",   "",         CVAR_ARCHIVE | CVAR_SERVERINFO | CVAR_LATCH },

    // New gameplay cvars
    { &g_noAttackInvul,     "g_noAttackInvul",      "0",        CVAR_ARCHIVE },
    { &g_spectatorNames,    "g_spectatorNames",     "1",        CVAR_ARCHIVE | CVAR_SERVERINFO },
    { &g_teamChangeDelay,   "g_teamChangeDelay",    "0",        CVAR_ARCHIVE },
    { &g_revenge,           "g_revenge",            "0",        CVAR_ARCHIVE },
    // g_noReload/g_noCharge synced via XMODINFO - both gameCvarTable and static.cpp need CVAR_XMODINFO
    { &g_noReload,          "g_noReload",           "0",        CVAR_ARCHIVE | CVAR_XMODINFO },
    { &g_noCharge,          "g_noCharge",           "0",        CVAR_ARCHIVE | CVAR_XMODINFO },
    { &g_instantSpawn,      "g_instantSpawn",       "0",        CVAR_ARCHIVE },
    { &g_userMail,          "g_userMail",          "0",        CVAR_ARCHIVE },
    { &g_playerProfiles,    "g_playerProfiles",    "0",        CVAR_ARCHIVE },
    { &g_mapRecords,        "g_mapRecords",        "1",        CVAR_ARCHIVE },
    { &g_maxMapsVotedFor,   "g_maxMapsVotedFor",   "6",        CVAR_ARCHIVE },
    { &g_minMapAge,         "g_minMapAge",         "3",        CVAR_ARCHIVE },
    { &g_excludedMaps,      "g_excludedMaps",      "",         CVAR_ARCHIVE },
    { &g_mapVoteFlags,      "g_mapVoteFlags",      "0",        CVAR_ARCHIVE },
    { &g_DMOptions,         "g_DMOptions",         "0",        CVAR_ARCHIVE },
    { &g_DMFragLimit,       "g_DMFragLimit",       "25",       CVAR_ARCHIVE },
    { &g_TDMScore,          "g_TDMScore",          "500",      CVAR_ARCHIVE },
    { &g_TDMOptions,        "g_TDMOptions",        "0",        CVAR_ARCHIVE },
    { &g_TDMObjBonus,       "g_TDMObjBonus",       "100",      CVAR_ARCHIVE },
    { &g_instantJoinTeam,   "g_instantJoinTeam",    "0",        CVAR_ARCHIVE },
    { &g_spawnInvulNoClip,  "g_spawnInvulNoClip",   "0",        CVAR_ARCHIVE | CVAR_XMODINFO },

    // Kill Assistance
    { &g_killAssistances,   "g_killAssistances",    "1",        CVAR_ARCHIVE },

    // Multi-Revive System
    { &g_reviveSpreeOptions,"g_reviveSpreeOptions", "1",        CVAR_ARCHIVE },
    { &g_multiReviveTime,   "g_multiReviveTime",    "2000",     CVAR_ARCHIVE },

    // Admin Chat
    { &g_adminChat,         "g_adminChat",          "1",        CVAR_ARCHIVE },

    // Missile Cameras
    { &g_missileCams,       "g_missileCams",        "0",        CVAR_ARCHIVE | CVAR_XMODINFO },

    // Drop Objective / Drop Weapon
    { &g_dropObj,           "g_dropObj",            "0",        CVAR_ARCHIVE },
    { &g_allowDropWeapon,   "g_allowDropWeapon",    "0",        CVAR_ARCHIVE },

    // Some useful mod-info cvars.
    { NULL, "xmod_syncAck", "1", CVAR_SERVERINFO | CVAR_ROM },
    { NULL, "xmod_cmdAck", "1", CVAR_SERVERINFO | CVAR_ROM },
    { NULL, "mod_binary",  XMOD_buildTarget, CVAR_SERVERINFO | CVAR_ROM },
    { NULL, "mod_url",     XMOD_website,     CVAR_SERVERINFO | CVAR_ROM },
    { NULL, "mod_version", XMOD_version,     CVAR_SERVERINFO | CVAR_ROM },

    // OS/Architecture support for server browser
    { &g_oss, "g_oss", XMOD_OSS_DEFAULT, CVAR_SERVERINFO },

	// don't override the cheat state set by the system
	{ &g_cheats, "sv_cheats", "", 0, qfalse },

	// noset vars
	{ NULL, "gamename", GAMEVERSION , CVAR_SERVERINFO | CVAR_ROM, 0, qfalse  },
	{ NULL, "gamedate", __DATE__ , CVAR_ROM, 0, qfalse  },
	{ NULL, "g_paused", "0", CVAR_ROM },
	{ &g_restarted, "g_restarted", "0", CVAR_ROM, 0, qfalse  },
	{ NULL, "sv_mapname", "", CVAR_SERVERINFO | CVAR_ROM, 0, qfalse  },

	// latched vars
	{ &g_gametype, "g_gametype", "4", CVAR_SERVERINFO | CVAR_LATCH, 0, qfalse  },		// Arnout: default to GT_WOLF_CAMPAIGN

// JPW NERVE multiplayer stuffs
	{ &g_redlimbotime, "g_redlimbotime", "30000", CVAR_SERVERINFO | CVAR_LATCH, 0, qfalse },
	{ &g_bluelimbotime, "g_bluelimbotime", "30000", CVAR_SERVERINFO | CVAR_LATCH, 0, qfalse },
	{ &g_medicChargeTime, "g_medicChargeTime", "45000", CVAR_LATCH, 0, qfalse, qtrue },
	{ &g_engineerChargeTime, "g_engineerChargeTime", "30000", CVAR_LATCH, 0, qfalse, qtrue },
	{ &g_LTChargeTime, "g_LTChargeTime", "40000", CVAR_LATCH, 0, qfalse, qtrue },
	{ &g_soldierChargeTime, "g_soldierChargeTime", "20000", CVAR_LATCH, 0, qfalse, qtrue },
// jpw

	{ &g_covertopsChargeTime, "g_covertopsChargeTime", "30000", CVAR_LATCH, 0, qfalse, qtrue },
	{ &g_landminetimeout, "g_landminetimeout", "1", CVAR_ARCHIVE, 0, qfalse, qtrue },

	{ &g_maxclients, "sv_maxclients", "20", CVAR_SERVERINFO | CVAR_LATCH | CVAR_ARCHIVE, 0, qfalse  },			// NERVE - SMF - made 20 from 8
	{ &g_maxGameClients, "g_maxGameClients", "0", CVAR_LATCH | CVAR_ARCHIVE, 0, qfalse  },
	{ &g_minGameClients, "g_minGameClients", "8", CVAR_SERVERINFO, 0, qfalse  },								// NERVE - SMF

	// change anytime vars
	{ &g_fraglimit, "fraglimit", "0", CVAR_ARCHIVE | CVAR_NORESTART, 0, qfalse },
	{ &g_timelimit, "timelimit", "0", CVAR_SERVERINFO | CVAR_ARCHIVE | CVAR_NORESTART, 0, qtrue },

	{ &g_friendlyFire, "g_friendlyFire", "1", CVAR_SERVERINFO | CVAR_ARCHIVE, 0, qtrue, qtrue },

	{ &g_teamForceBalance, "g_teamForceBalance", "0", CVAR_ARCHIVE  },							// NERVE - SMF - merge from team arena

    { &g_doWarmup, "g_doWarmup", "0", CVAR_ARCHIVE, 0, qtrue  },

	// NERVE - SMF
	{ &g_nextTimeLimit, "g_nextTimeLimit", "0", CVAR_WOLFINFO, 0, qfalse  },
	{ &g_currentRound, "g_currentRound", "0", CVAR_WOLFINFO, 0, qfalse, qtrue },
	{ &g_altStopwatchMode, "g_altStopwatchMode", "0", CVAR_ARCHIVE, 0, qtrue, qtrue },

	{ &g_noTeamSwitching, "g_noTeamSwitching", "0", CVAR_ARCHIVE, 0, qtrue  },

	{ &g_userTimeLimit, "g_userTimeLimit", "0", 0, 0, qfalse, qtrue },
	{ &g_userAlliedRespawnTime, "g_userAlliedRespawnTime", "0", 0, 0, qfalse, qtrue },
	{ &g_userAxisRespawnTime, "g_userAxisRespawnTime", "0", 0, 0, qfalse, qtrue },
	
	{ &g_swapteams, "g_swapteams", "0", CVAR_ROM, 0, qfalse, qtrue },
	// -NERVE - SMF

	{ &g_log, "g_log", "", CVAR_ARCHIVE, 0, qfalse },
	{ &g_logSync, "g_logSync", "0", CVAR_ARCHIVE, 0, qfalse },

	{ &g_password, "g_password", "none", CVAR_TEMP, 0, qfalse },
	{ &sv_privatepassword, "sv_privatepassword", "", CVAR_TEMP, 0, qfalse },
	{ &g_banIPs, "g_banIPs", "", CVAR_ARCHIVE, 0, qfalse },
	// https://zerowing.idsoftware.com/bugzilla/show_bug.cgi?id=500
	{ &g_filterBan, "g_filterBan", "1", CVAR_ARCHIVE, 0, qfalse },

	{ &g_dedicated, "dedicated", "0", 0, 0, qfalse },

	{ &g_speed, "g_speed", "320", 0, 0, qtrue, qtrue },
	{ &g_gravity, "g_gravity", "800", 0, 0, qtrue, qtrue },
	{ &g_knockback, "g_knockback", "1000", 0, 0, qtrue, qtrue },
	
	{ &g_needpass, "g_needpass", "0", CVAR_SERVERINFO | CVAR_ROM, 0, qtrue },
	{ &g_balancedteams, "g_balancedteams", "0", CVAR_SERVERINFO | CVAR_ROM, 0, qtrue },
	{ &g_forcerespawn, "g_forcerespawn", "0", 0, 0, qtrue },
	{ &g_inactivity, "g_inactivity", "0", 0, 0, qtrue },
	{ &g_debugMove, "g_debugMove", "0", 0, 0, qfalse },
	{ &g_debugDamage, "g_debugDamage", "0", CVAR_CHEAT, 0, qfalse },
	{ &g_debugAlloc, "g_debugAlloc", "0", 0, 0, qfalse },
	{ &g_debugEntityBudget, "g_debugEntityBudget", "0", 0, 0, qfalse },

	{ &voteFlags, "voteFlags", "0", CVAR_TEMP|CVAR_ROM|CVAR_SERVERINFO, 0, qfalse },
	{ NULL, "g_voteFlags", "0", CVAR_ROM | CVAR_SERVERINFO, 0, qfalse },
	{ &g_allowvote, "g_allowvote", "1", 0, 0, qfalse },

	{ &g_complaintlimit, "g_complaintlimit", "6", CVAR_ARCHIVE, 0, qtrue },						// DHM - Nerve
	{ &g_ipcomplaintlimit, "g_ipcomplaintlimit", "3", CVAR_ARCHIVE, 0, qtrue },
	{ &g_filtercams, "g_filtercams", "0", CVAR_ARCHIVE, 0, qfalse },
	{ &g_maxlives, "g_maxlives", "0", CVAR_ARCHIVE|CVAR_LATCH|CVAR_SERVERINFO, 0, qtrue },		// DHM - Nerve
	{ &g_maxlivesRespawnPenalty, "g_maxlivesRespawnPenalty", "0", CVAR_ARCHIVE|CVAR_LATCH, 0, qtrue },
	{ &g_floodProtect, "g_floodProtect", "1", CVAR_ARCHIVE, 0, qfalse },
	{ &g_floodThreshold, "g_floodThreshold", "6", CVAR_ARCHIVE, 0, qfalse },
	{ &g_floodWait, "g_floodWait", "1000", CVAR_ARCHIVE, 0, qfalse },
	{ &g_voiceChatsAllowed, "g_voiceChatsAllowed", "4", CVAR_ARCHIVE, 0, qfalse },				// DHM - Nerve

	{ &g_alliedmaxlives, "g_alliedmaxlives", "0", CVAR_LATCH|CVAR_SERVERINFO, 0, qtrue },		// Xian
	{ &g_axismaxlives, "g_axismaxlives", "0", CVAR_LATCH|CVAR_SERVERINFO, 0, qtrue },			// Xian
	{ &g_fastres, "g_fastres", "0", CVAR_ARCHIVE, 0, qtrue, qtrue },							// Xian - Fast Medic Resing
	{ &g_fastResMsec, "g_fastResMsec", "1000", CVAR_ARCHIVE },
	{ &g_knifeonly, "g_knifeonly", "0", CVAR_XMODINFO, 0, qtrue },											// Xian - Fast Medic Resing
	{ &g_enforcemaxlives, "g_enforcemaxlives", "1", CVAR_ARCHIVE, 0, qtrue },					// Xian - Gestapo enforce maxlives stuff by temp banning

	{ &g_developer, "developer", "0", CVAR_TEMP, 0, qfalse },

	{ &g_smoothClients, "g_smoothClients", "1", 0, 0, qfalse },
	{ &pmove_fixed, "pmove_fixed", "0", CVAR_SYSTEMINFO, 0, qfalse },
	{ &pmove_msec, "pmove_msec", "8", CVAR_SYSTEMINFO, 0, qfalse },

	{ &g_scriptName, "g_scriptName", "", CVAR_CHEAT, 0, qfalse },

	{ &g_antilag, "g_antilag", "1", CVAR_ROM | CVAR_SERVERINFO, 0, qfalse },

	{ NULL, "P", "", CVAR_SERVERINFO_NOUPDATE, 0, qfalse, qfalse },

	{ &refereePassword, "refereePassword", "none", 0, 0, qfalse},
	{ &g_spectatorInactivity, "g_spectatorInactivity", "0", 0, 0, qfalse, qfalse },
	{ &g_inactivityOptions, "g_inactivityOptions", "0", 0, 0, qfalse, qfalse },
	{ &match_latejoin,		"match_latejoin", "1", 0, 0, qfalse, qfalse },
	{ &match_minplayers,	"match_minplayers", MATCH_MINPLAYERS, 0, 0, qfalse, qfalse },
	{ &match_mutespecs,		"match_mutespecs", "0", 0, 0, qfalse, qtrue },
	{ &match_readypercent,	"match_readypercent", "100", 0, 0, qfalse, qtrue },
	{ &match_timeoutcount,	"match_timeoutcount", "3", 0, 0, qfalse, qtrue },
	{ &match_timeoutlength,	"match_timeoutlength", "180", 0, 0, qfalse, qtrue },
	{ &match_warmupDamage,	"match_warmupDamage", "1", 0, 0, qfalse },
	{ &server_autoconfig, "server_autoconfig", "0", 0, 0, qfalse, qfalse },
	{ &server_motd0,	"server_motd0", " ^NEnemy Territory ^7MOTD ", 0, 0, qfalse, qfalse },
	{ &server_motd1,	"server_motd1", "", 0, 0, qfalse, qfalse },
	{ &server_motd2,	"server_motd2", "", 0, 0, qfalse, qfalse },
	{ &server_motd3,	"server_motd3", "", 0, 0, qfalse, qfalse },
	{ &server_motd4,	"server_motd4", "", 0, 0, qfalse, qfalse },
	{ &server_motd5,	"server_motd5", "", 0, 0, qfalse, qfalse },
	{ &team_maxplayers, "team_maxplayers", "0", 0, 0, qfalse, qfalse },
	{ &team_nocontrols, "team_nocontrols", "1", 0, 0, qfalse, qfalse },
	{ &vote_allow_comp,			"vote_allow_comp", "1", 0, 0, qfalse, qfalse },
	{ &vote_allow_gametype,		"vote_allow_gametype", "1", 0, 0, qfalse, qfalse },
	{ &vote_allow_generic,		"vote_allow_generic", "1", 0, 0, qfalse, qfalse },
	{ &vote_allow_poll, "vote_allow_poll", "1", 0, 0, qfalse, qfalse },
	{ &vote_allow_antilag, "vote_allow_antilag", "1", 0, 0, qfalse, qfalse },
	{ &vote_allow_nextcampaign, "vote_allow_nextcampaign", "1", 0, 0, qfalse, qfalse },
	{ &vote_allow_restartcampaign, "vote_allow_restartcampaign", "1", 0, 0, qfalse, qfalse },
	{ &vote_allow_kick,			"vote_allow_kick", "1", 0, 0, qfalse, qfalse },
	{ &vote_allow_map,			"vote_allow_map", "1", 0, 0, qfalse, qfalse },
	{ &vote_allow_matchreset,	"vote_allow_matchreset", "1", 0, 0, qfalse, qfalse },
	{ &vote_allow_matchrestart,	"vote_allow_matchrestart", "1", 0, 0, qfalse, qfalse },
	{ &vote_allow_mutespecs,	"vote_allow_mutespecs", "1", 0, 0, qfalse, qfalse },
	{ &vote_allow_nextmap,		"vote_allow_nextmap", "1", 0, 0, qfalse, qfalse },
	{ &vote_allow_pub,			"vote_allow_pub", "1", 0, 0, qfalse, qfalse },
	{ &vote_allow_referee,		"vote_allow_referee", "0", 0, 0, qfalse, qfalse },
	{ &vote_allow_shuffleteamsxp,	"vote_allow_shuffleteamsxp", "1", 0, 0, qfalse, qfalse },
	{ &vote_allow_surrender, "vote_allow_surrender", "1", 0, 0, qfalse, qfalse },
	{ &vote_allow_shuffleteams, "vote_allow_shuffleteams", "1", 0, 0, qfalse, qfalse },
	{ &vote_allow_shuffleteams_norestart, "vote_allow_shuffleteams_norestart", "1", 0, 0, qfalse, qfalse },
	{ &vote_allow_swapteamsrestart, "vote_allow_swapteamsrestart", "1", 0, 0, qfalse, qfalse },
	{ &vote_allow_startmatch,	"vote_allow_startmatch", "1", 0, 0, qfalse, qfalse },
	{ &vote_allow_swapteams,	"vote_allow_swapteams", "1", 0, 0, qfalse, qfalse },
	{ &vote_allow_friendlyfire,	"vote_allow_friendlyfire", "1", 0, 0, qfalse, qfalse },
	{ &vote_allow_timelimit,	"vote_allow_timelimit", "0", 0, 0, qfalse, qfalse },
	{ &vote_allow_warmupdamage,	"vote_allow_warmupdamage", "1", 0, 0, qfalse, qfalse },
	{ &vote_allow_balancedteams,"vote_allow_balancedteams", "1", 0, 0, qfalse, qfalse },
	{ &vote_allow_muting,		"vote_allow_muting", "1", 0, 0, qfalse, qfalse },
	{ &vote_limit,		"vote_limit", "5", 0, 0, qfalse, qfalse },
	{ &vote_percent,	"vote_percent", "50", 0, 0, qfalse, qfalse },

	// state vars
	{ &z_serverflags, "z_serverflags", "0", 0, 0, qfalse, qfalse },

	{ &g_debugConstruct, "g_debugConstruct", "0", CVAR_CHEAT, 0, qfalse },

	{ &g_scriptDebug, "g_scriptDebug", "0", CVAR_CHEAT, 0, qfalse },

	// What level of detail do we want script printing to go to.
	{ &g_scriptDebugLevel, "g_scriptDebugLevel", "0", CVAR_CHEAT, 0, qfalse },

	// How fast do we want Allied single player movement?
//	{ &g_movespeed, "g_movespeed", "127", CVAR_CHEAT, 0, qfalse },
	{ &g_movespeed, "g_movespeed", "76", CVAR_CHEAT, 0, qfalse },

	// Arnout: LMS	
	{ &g_lms_teamForceBalance,	"g_lms_teamForceBalance",	"1",	CVAR_ARCHIVE },
	{ &g_lms_roundlimit,		"g_lms_roundlimit",			"3",	CVAR_ARCHIVE },
	{ &g_lms_matchlimit,		"g_lms_matchlimit",			"2",	CVAR_ARCHIVE },
	{ &g_lms_currentMatch,		"g_lms_currentMatch",		"0",	CVAR_ROM, 0, qfalse, qtrue },
	{ &g_lms_lockTeams,			"g_lms_lockTeams",			"0",	CVAR_ARCHIVE },
	{ &g_lms_followTeamOnly,	"g_lms_followTeamOnly",		"1",	CVAR_ARCHIVE },
	{ &g_axiswins,				"g_axiswins",				"0",	CVAR_ROM, 0, qfalse, qtrue },
	{ &g_alliedwins,			"g_alliedwins",				"0",	CVAR_ROM, 0, qfalse, qtrue },
	{ &g_axismapxp,				"g_axismapxp",				"0",	CVAR_ROM, 0, qfalse, qtrue },
	{ &g_alliedmapxp,			"g_alliedmapxp",			"0",	CVAR_ROM, 0, qfalse, qtrue },

	{ &g_oldCampaign,			"g_oldCampaign",			"",		CVAR_ROM, 0, },
	{ &g_currentCampaign,		"g_currentCampaign",		"",		CVAR_WOLFINFO | CVAR_ROM, 0, },
	{ &g_currentCampaignMap,	"g_currentCampaignMap",		"0",	CVAR_WOLFINFO | CVAR_ROM, 0, },
	
	// configured by the server admin, points to the web pages for the server
	{ &url, "URL", "", CVAR_ARCHIVE | CVAR_SERVERINFO, 0, qfalse },

	{ &g_letterbox, "cg_letterbox", "0", CVAR_TEMP	},
	{ &bot_enable,	"bot_enable",	"0", 0			},

	{ &g_debugSkills,	"g_debugSkills", "0", 0		},

	{ &g_heavyWeaponRestriction, "g_heavyWeaponRestriction", "100", CVAR_ARCHIVE|CVAR_SERVERINFO },
	{ &g_autoFireteams, "g_autoFireteams", "1", CVAR_ARCHIVE },

	{ &g_nextmap, "nextmap", "", CVAR_TEMP },
	{ &g_nextcampaign, "nextcampaign", "", CVAR_TEMP },

	{ &g_disableComplaints, "g_disableComplaints", "0", CVAR_ARCHIVE },
	
	// Omni-bot user defined path to load bot library from.
	{ &g_OmniBotPath, "omnibot_path", "", CVAR_ARCHIVE | CVAR_NORESTART, 0, qfalse },
	{ &g_OmniBotEnable, "omnibot_enable", "1", CVAR_ARCHIVE | CVAR_SERVERINFO_NOUPDATE | CVAR_NORESTART, 0, qfalse },
	{ &g_OmniBotPlaying, "omnibot_playing", "0", CVAR_SERVERINFO_NOUPDATE | CVAR_ROM, 0, qfalse },	
	{ &g_OmniBotFlags, "omnibot_flags", "0", CVAR_ARCHIVE | CVAR_NORESTART, 0, qfalse },
	{ &vpnblocker::g_vpnBlockerEnabled, "g_vpnBlockerEnabled", "0", CVAR_ARCHIVE },
	{ &vpnblocker::g_vpnBlockerApiKey1, "g_vpnBlockerApiKey1", "", CVAR_ARCHIVE },
	{ &vpnblocker::g_vpnBlockerApiKey2, "g_vpnBlockerApiKey2", "", CVAR_ARCHIVE },
	{ &vpnblocker::g_vpnBlockerMaxLevel, "g_vpnBlockerMaxLevel", "0", CVAR_ARCHIVE },
	{ &vpnblocker::g_vpnBlockerBanMessageVPN, "g_vpnBlockerBanMessageVPN", "VPN/proxy connections are not allowed on this server.", CVAR_ARCHIVE },
	{ &vpnblocker::g_vpnBlockerDBPath, "g_vpnBlockerDBPath", "vpnblocker.sqlite", CVAR_ARCHIVE },
	{ &vpnblocker::g_vpnBlockerBanMessageBlacklist, "g_vpnBlockerBanMessageBlacklist", "", CVAR_ARCHIVE },
};

// bk001129 - made static to avoid aliasing
static int gameCvarTableSize = sizeof( gameCvarTable ) / sizeof( gameCvarTable[0] );


void G_InitGame( int levelTime, int randomSeed, int restart );
void G_RunFrame( int levelTime );
void G_ShutdownGame( int restart );
void CheckExitRules( void );

static bool G_IsSingleObjectiveMap() {
    return g_gametype.integer == GT_WOLF || g_gametype.integer == GT_WOLF_MAPVOTE ||
           g_gametype.integer == GT_WOLF_TDM || g_gametype.integer == GT_WOLF_DM;
}

// Keep late joins and renderer restarts in sync without requiring a scoreboard request.
static void G_UpdateTDMInfo(bool force) {
    if (g_gametype.integer != GT_WOLF_TDM) return;
    static int nextUpdate;
    if (!force && level.time < nextUpdate) return;
    const int values[] = {level.teamScores[TEAM_AXIS], level.teamScores[TEAM_ALLIES],
                          g_TDMScore.integer, g_TDMOptions.integer, g_TDMObjBonus.integer};
    constexpr size_t count = sizeof(values) / sizeof(values[0]);
    static int previous[count];
    if (!force && !memcmp(previous, values, sizeof(values))) return;
    const char *keys[] = {"tdmAxis", "tdmAllies", "tdmLimit", "tdmFlags", "tdmBonus"};
    char info[MAX_INFO_STRING];
    trap_GetConfigstring(CS_MULTI_INFO, info, sizeof(info));
    for (size_t i = 0; i < count; ++i)
        Info_SetValueForKey(info, keys[i], va("%d", values[i]));
    trap_SetConfigstring(CS_MULTI_INFO, info);
    memcpy(previous, values, sizeof(values));
    nextUpdate = level.time + 200;
}

void G_AddTDMScore(team_t team, double points) {
    if ((team != TEAM_AXIS && team != TEAM_ALLIES) || cvars::gameState.ivalue != GS_PLAYING || level.intermissionQueued)
        return;
    const double total = level.teamScores[team] + points;
    level.teamScores[team] = total >= INT_MAX ? INT_MAX : total <= INT_MIN ? INT_MIN : static_cast<int>(total);
}

void G_EndTDMRound(const char *reason) {
    if (cvars::gameState.ivalue != GS_PLAYING || level.intermissionQueued) return;
    const int axis = level.teamScores[TEAM_AXIS], allies = level.teamScores[TEAM_ALLIES];
    const int winner = axis == allies ? -1 : axis > allies ? 0 : 1;
    char info[MAX_INFO_STRING];
    trap_GetConfigstring(CS_MULTI_MAPWINNER, info, sizeof(info));
    Info_SetValueForKey(info, "winner", va("%d", winner));
    trap_SetConfigstring(CS_MULTI_MAPWINNER, info);
    G_UpdateTDMInfo(true);
    trap_SendServerCommand(-1, va("print \"TDM: %s (%d - %d).\n\"", winner < 0 ? "Draw" :
                                  winner == 0 ? "Axis win" : "Allies win", axis, allies));
    LogExit(reason);
}

qboolean G_SnapshotCallback( int entityNum, int clientNum ) {
	gentity_t* ent = &g_entities[ entityNum ];

	if( ent->s.eType == ET_MISSILE ) {
		switch (ent->s.weapon) {
			case WP_LANDMINE:
			case WP_LANDMINE_BBETTY:
			case WP_LANDMINE_PGAS:
				return G_LandmineSnapshotCallback( entityNum, clientNum );

			default:
				break;
		}
	}

	return qtrue;
}

/*
================
vmMain

This is the only way control passes into the module.
This must be the very first function compiled into the .q3vm file
================
*/
// NOTE: WebAssembly's call_indirect requires exact signature matching. The
// web engine calls vmMain through VM_EntryPoint_t which takes 13 arguments (command
// + arg0..arg11). On native platforms extra arguments are harmlessly ignored,
// but on wasm a mismatched arity traps with "indirect call signature mismatch".
// Keep this arity identical to cgame/ui and the web engine's VM_EntryPoint_t.
// Native arguments must retain the full pointer width (e.g. binary messages).
extern "C" LF_PUBLIC intptr_t
vmMain( int command, intptr_t arg0, intptr_t arg1, intptr_t arg2, intptr_t arg3, intptr_t arg4, intptr_t arg5, intptr_t arg6,
        intptr_t arg7, intptr_t arg8, intptr_t arg9, intptr_t arg10, intptr_t arg11 ) {
	switch ( command ) {
	case GAME_INIT:
		Bot_Interface_InitHandles();
		G_InitGame( arg0, arg1, arg2 );
		if (!Bot_Interface_Init())
			G_Printf(S_COLOR_RED "Unable to Initialize Omni-Bot.^7\n");
		// NOTE: Bot re-registration for persistent bots (after warmup/map_restart) is now handled
		// in ClientBegin() - NOT here. At this point in GAME_INIT, the g_entities array has been
		// cleared by G_InitGame() and clients haven't reconnected yet. The sequence is:
		// 1. GAME_INIT -> entities cleared, this code runs (but no bots exist yet)
		// 2. GAME_CLIENT_CONNECT -> for each persisted client
		// 3. GAME_CLIENT_BEGIN -> ClientBegin() -> bot re-registration happens here
		return 0;
	case GAME_SHUTDOWN:
		// Disconnect all bots from Omni-bot BEFORE shutting down the game
		// This ensures clean state transition during warmup end / map restart
		if (IsOmnibotLoaded()) {
			for (int i = 0; i < level.maxclients; i++) {
				gentity_t *ent = &g_entities[i];
				if (ent->inuse && ent->client && IsBot(ent)) {
					Bot_Event_ClientDisConnected(i);
				}
			}
		}
		if (!Bot_Interface_Shutdown())
			G_Printf(S_COLOR_RED "Error shutting down Omni-Bot.^7\n");
		G_ShutdownGame( arg0 );
		return 0;
	case GAME_CLIENT_CONNECT:
		{
			static string msg;
			if (ClientConnect( msg, arg0, (qboolean)arg1, (qboolean)arg2 ))
				return reinterpret_cast<intptr_t>(msg.c_str());
			else
				return 0;
		}
	case GAME_CLIENT_THINK:
        // ClientSpawn also calls think() locally. Only an engine usercmd
        // from the human slot gives evidence of network progress.
        if (!(g_entities[arg0].r.svFlags & SVF_BOT) && level.clients[arg0].pers.connected == CON_CONNECTED) {
            auto &flow = level.statusFlow[arg0];
            if (flow.needsSample(level.time))
                flow.input(level.time, trap_Milliseconds(), sv_fps.integer);
        }
        g_clientObjects[arg0].think();
		return 0;
	case GAME_CLIENT_USERINFO_CHANGED:
		ClientUserinfoChanged( arg0 );
		return 0;
	case GAME_CLIENT_DISCONNECT:
		ClientDisconnect( arg0 );
		return 0;
	case GAME_CLIENT_BEGIN:
		ClientBegin( arg0 );
		return 0;
	case GAME_CLIENT_COMMAND:
		ClientCommand( arg0 );
		return 0;
	case GAME_RUN_FRAME:
		G_RunFrame( arg0 );
		Bot_Interface_Update();
		return 0;
	case GAME_CONSOLE_COMMAND:
 		return ConsoleCommand();
	case BOTAI_START_FRAME:
		return qfalse;
	case BOT_VISIBLEFROMPOS:
		return qfalse;
	case BOT_CHECKATTACKATPOS:
		return qfalse;
	case GAME_SNAPSHOT_CALLBACK:
		return G_SnapshotCallback( arg0, arg1 );
	case GAME_MESSAGERECEIVED:
		// JXAC: Handle binary messages from clients
		// arg0 = clientNum, arg1 = buf, arg2 = buflen, arg3 = commandTime
		jxac::Server::handleBinaryMessage( arg0, reinterpret_cast<const char*>(static_cast<intptr_t>(arg1)), arg2 );
		return 0;
	}

	return -1;
}

void QDECL G_Printf( const char *fmt, ... ) {
	va_list		argptr;
	char		text[1024];

	va_start (argptr, fmt);
	Q_vsnprintf (text, sizeof(text), fmt, argptr);
	va_end (argptr);

	trap_Printf( text );
	G_LuaHook_Print(text);
}
//bani
void QDECL G_Printf( const char *fmt, ... )_attribute((format(printf,1,2)));

void QDECL G_DPrintf( const char *fmt, ... ) {
	va_list		argptr;
	char		text[1024];

	if (!g_developer.integer)
		return;

	va_start (argptr, fmt);
	Q_vsnprintf (text, sizeof(text), fmt, argptr);
	va_end (argptr);

	trap_Printf( text );
}
//bani
void QDECL G_DPrintf( const char *fmt, ... )_attribute((format(printf,1,2)));

void QDECL G_Error( const char *fmt, ... ) {
	va_list		argptr;
	char		text[1024];

	va_start (argptr, fmt);
	Q_vsnprintf (text, sizeof(text), fmt, argptr);
	va_end (argptr);

	trap_Error( text );
}
//bani
void QDECL G_Error( const char *fmt, ... )_attribute((format(printf,1,2)));

/*
==============
G_CursorHintIgnoreEnt: returns whether the ent should be ignored 
for cursor hint purpose (because the ent may have the designed content type
but nevertheless should not display any cursor hint)
==============
*/
static qboolean G_CursorHintIgnoreEnt(gentity_t *traceEnt, gentity_t *clientEnt) {
	return (traceEnt->s.eType == ET_OID_TRIGGER || traceEnt->s.eType == ET_TRIGGER_MULTIPLE) ? qtrue : qfalse;
}

/*
==============
G_CheckForCursorHints
	non-AI's check for cursor hint contacts

	server-side because there's info we want to show that the client
	just doesn't know about.  (health or other info of an explosive,invisible_users,items,etc.)

	traceEnt is the ent hit by the trace, checkEnt is the ent that is being
	checked against (in case the traceent was an invisible_user or something)
	
==============
*/

qboolean G_EmplacedGunIsMountable( gentity_t* ent, gentity_t* other ) {
	if( Q_stricmp( ent->classname, "misc_mg42" ) && Q_stricmp( ent->classname, "misc_aagun" ) ) {
		return qfalse;
	}

	if( !other->client ) {
		return qfalse;
	}

	if( BG_IsScopedWeapon( other->client->ps.weapon ) ) {
		return qfalse;
	}

	if( other->client->ps.pm_flags & PMF_DUCKED ) {
		return qfalse;
	}

	if( other->client->ps.persistant[PERS_HWEAPON_USE] ) {
		return qfalse;
	}

	if( ent->r.currentOrigin[2] - other->r.currentOrigin[2] >= 40 ) {
		return qfalse;
	}
	
	if( ent->r.currentOrigin[2] - other->r.currentOrigin[2] < 0 ) {
		return qfalse;
	}

	if( ent->s.frame != 0 ) {
		return qfalse;
	}

	if( ent->active ) {
		return qfalse;
	}

	if( other->client->ps.grenadeTimeLeft ) {
		return qfalse;
	}

	if( infront( ent, other ) ) {
		return qfalse;
	}

	return qtrue;
}

qboolean G_EmplacedGunIsRepairable( gentity_t* ent, gentity_t* other ) {
	if( Q_stricmp( ent->classname, "misc_mg42" ) && Q_stricmp( ent->classname, "misc_aagun" ) ) {
		return qfalse;
	}

	if( !other->client ) {
		return qfalse;
	}

	if( BG_IsScopedWeapon( other->client->ps.weapon ) ) {
		return qfalse;
	}

	if( other->client->ps.persistant[PERS_HWEAPON_USE] ) {
		return qfalse;
	}

	if( ent->s.frame == 0 ) {
		return qfalse;
	}

	return qtrue;
}

void G_CheckForCursorHints( gentity_t *ent ) {
	vec3_t		forward, right, up, offset, end;
	trace_t		*tr;
	float		dist;
	float		chMaxDist = CH_MAX_DIST;
	gentity_t	*checkEnt, *traceEnt = 0;
  	playerState_t *ps;
	static int hintValMax = 255; // CHRUKER: b080 - Breakable damage indicator can wrap when the entity has a lot of health
	int			hintType, hintDist, hintVal;
	qboolean	zooming;
	int			trace_contents;			// DHM - Nerve
	int			numOfIgnoredEnts = 0;

	if( !ent->client ) {
		return;
	}

	ps = &ent->client->ps;

	zooming = (qboolean)(ps->eFlags & EF_ZOOMING);

	AngleVectors (ps->viewangles, forward, right, up);

	VectorCopy( ps->origin, offset );

	// Jaybird - adjust for custom hitboxes
	if (ps->viewangles[PITCH] > 30 && (ps->eFlags & EF_CROUCHING)) {
		offset[2] += 30;
	}
	else {
		offset[2] += ps->viewheight;
	}

	// lean
	if( ps->leanf ) {
		VectorMA( offset, ps->leanf, right, offset );
	}

	if( zooming ) {
		VectorMA( offset, CH_MAX_DIST_ZOOM, forward, end );
	} else {
		VectorMA( offset, chMaxDist, forward, end );
	}

	tr = &ps->serverCursorHintTrace;

	trace_contents = (CONTENTS_TRIGGER|CONTENTS_SOLID|CONTENTS_MISSILECLIP|CONTENTS_BODY|CONTENTS_CORPSE);
	trap_Trace( tr, offset, NULL, NULL, end, ps->clientNum, trace_contents );

	// reset all
	hintType	= ps->serverCursorHint		= HINT_NONE;
	hintVal		= ps->serverCursorHintVal	= 0;
	
	dist = VectorDistanceSquared( offset, tr->endpos );

	if( zooming ) {
		hintDist	= CH_MAX_DIST_ZOOM;
	} else {
		hintDist	= int( chMaxDist );
	}

	// Arnout: building something - add this here because we don't have anything solid to trace to - quite ugly-ish
	if( ent->client->touchingTOI && ps->stats[ STAT_PLAYER_CLASS ] == PC_ENGINEER ) {
		gentity_t* constructible;
		if ((constructible = G_IsConstructible( ent->client->sess.sessionTeam, ent->client->touchingTOI ))) {
			ps->serverCursorHint = HINT_CONSTRUCTIBLE;
			ps->serverCursorHintVal = (int)constructible->s.angles2[0];
			return;
		}
	}

	if( ps->stats[ STAT_PLAYER_CLASS ] == PC_COVERTOPS ) {
		if(ent->client->landmineSpottedTime && level.time - ent->client->landmineSpottedTime < 500) {
			ps->serverCursorHint = HINT_LANDMINE;
			ps->serverCursorHintVal	= ent->client->landmineSpotted ? ent->client->landmineSpotted->count2 : 0;
			return;
		}
	}

	if( tr->fraction == 1 ) {
		return;
	}

	traceEnt = &g_entities[tr->entityNum];
	while( G_CursorHintIgnoreEnt(traceEnt, ent) && numOfIgnoredEnts < 10 ) {
		// xkan, 1/9/2003 - we may hit multiple invalid ents at the same point
		// count them to prevent too many loops
		numOfIgnoredEnts++;

		// xkan, 1/8/2003 - advance offset (start point) past the entity to ignore
		VectorMA( tr->endpos, 0.1, forward, offset );

		trap_Trace( tr, offset, NULL, NULL, end, traceEnt->s.number, trace_contents );

		// xkan, 1/8/2003 - (hintDist - dist) is the actual distance in the above
		// trap_Trace call. update dist accordingly.
		dist += VectorDistanceSquared( offset, tr->endpos );
		if(tr->fraction == 1) {
			return;
		}
		traceEnt = &g_entities[tr->entityNum];
	}

	if( tr->entityNum == ENTITYNUM_WORLD ) {
		if ((tr->contents & CONTENTS_WATER) && !(ps->powerups[PW_BREATHER])) {
			hintDist = CH_WATER_DIST;
			hintType = HINT_WATER;
		} else if( (tr->surfaceFlags & SURF_LADDER) && !(ps->pm_flags & PMF_LADDER) ) { // ladder
			hintDist = CH_LADDER_DIST;
			hintType = HINT_LADDER;
		}
	} else if( tr->entityNum < MAX_CLIENTS ) {
		// Show medics a syringe if they can revive someone

		if ( traceEnt->client && OnSameTeam(traceEnt, ent)) {
			if(ps->stats[ STAT_PLAYER_CLASS ] == PC_MEDIC && 
				traceEnt->client->ps.pm_type == PM_DEAD &&
				!( traceEnt->client->ps.pm_flags & PMF_LIMBO)) {
					hintDist	= CH_REVIVE_DIST; // JPW NERVE matches weapon_syringe in g_weapon.c 
					hintType	= HINT_REVIVE;
			}
		} else if(traceEnt->client && traceEnt->client->isCivilian) {
			// xkan, 1/6/2003 - check for civilian, show neutral cursor (no matter which team)		
			hintType = HINT_PLYR_NEUTRAL;
			hintDist = CH_FRIENDLY_DIST;	// far, since this will be used to determine whether to shoot bullet weaps or not
		}

		// Jaybird - live uniform stealing
		if(( cvars::bg_covertops.ivalue & COPS_LIVEUNI) && traceEnt->client && ent->client->sess.playerType == PC_COVERTOPS && !G_HasJayFlag( traceEnt, 1, JF_LOSTPANTS ) && traceEnt->client->sess.sessionTeam != ent->client->sess.sessionTeam ) {
			vec3_t	pforward, eforward;
			AngleVectors (ent->client->ps.viewangles,		pforward, NULL, NULL);
			AngleVectors (traceEnt->client->ps.viewangles,	eforward, NULL, NULL);

			if( DotProduct( eforward, pforward ) > 0.6f ) {
				hintDist = 48;
				hintType = HINT_UNIFORM;
				hintVal = traceEnt->stealProgress;
				if( hintVal > 255 ) {
					hintVal = 255;
				}
			}
		}
	} else {
		checkEnt = traceEnt;

		// Arnout: invisible entities don't show hints
		if( traceEnt->entstate == STATE_INVISIBLE || traceEnt->entstate == STATE_UNDERCONSTRUCTION ) {
			return;
		}

		// check invisible_users first since you don't want to draw a hint based
		// on that ent, but rather on what they are targeting.
		// so find the target and set checkEnt to that to show the proper hint.
		if( traceEnt->s.eType == ET_GENERAL ) {

			// ignore trigger_aidoor.  can't just not trace for triggers, since I need invisible_users...
			// damn, I would like to ignore some of these triggers though.

			if( !Q_stricmp(traceEnt->classname, "trigger_aidoor") ) {
				return;
			}

			if(!Q_stricmp(traceEnt->classname, "func_invisible_user")) {

				// DHM - Nerve :: Put this back in only in multiplayer
				if(traceEnt->s.dmgFlags) {	// hint icon specified in entity
					hintType = traceEnt->s.dmgFlags;
					hintDist = CH_ACTIVATE_DIST;
					checkEnt = 0;
				} else { // use target for hint icon
					checkEnt = G_FindByTargetname( &g_entities[MAX_CLIENTS - 1], traceEnt->target);
					if(!checkEnt) {		// no target found
						hintType = HINT_BAD_USER;
						hintDist = CH_MAX_DIST_ZOOM;	// show this one from super far for debugging
					}
				}
			}
		}


		if(checkEnt) {

			// TDF This entire function could be the poster boy for converting to OO programming!!!
			// I'm making this into a switch in a vain attempt to make this readable so I can find which
			// brackets don't match!!!

			switch (checkEnt->s.eType) {
				case ET_CORPSE:
					if( !ent->client->ps.powerups[PW_BLUEFLAG] && !ent->client->ps.powerups[PW_REDFLAG] && !ent->client->ps.powerups[PW_OPS_DISGUISED]) {
						if( BODY_TEAM(traceEnt) < 4 && BODY_TEAM(traceEnt) != ent->client->sess.sessionTeam && traceEnt->nextthink == traceEnt->timestamp + BODY_TIME(BODY_TEAM(traceEnt))) {
							if( ent->client->ps.stats[STAT_PLAYER_CLASS] == PC_COVERTOPS ) {
								hintDist	= 48;
								hintType	= HINT_UNIFORM;
								hintVal		= BODY_VALUE(traceEnt);
								if( hintVal > 255 ) {
									hintVal = 255;
								}
							}
						}
					}

					if(( cvars::bg_covertops.ivalue & COPS_LIVEUNI ) && G_HasJayFlag( ent, 1, JF_LOSTPANTS ) && BODY_TEAM(traceEnt) == ent->client->sess.sessionTeam ) {
						// Jaybird - live uni stealing
						hintDist	= 48;
						hintType	= HINT_UNIFORM;
						hintVal		= BODY_VALUE(traceEnt);
						if( hintVal > 255 ) {
							hintVal = 255;
						}
					}
					else if( g_classChange.integer && BODY_TEAM(traceEnt) == ent->client->sess.sessionTeam ) {
						// Jaybird - class stealing
						hintDist	= 48;
						hintType	= HINT_UNIFORM;
						hintVal		= BODY_VALUE(traceEnt);
						if( hintVal > 255 ) {
							hintVal = 255;
						}
					}
					break;
				case ET_GENERAL:
				case ET_MG42_BARREL:
				case ET_AAGUN:
					hintType = HINT_FORCENONE;

					if( G_EmplacedGunIsMountable( traceEnt, ent) ) {
						hintDist = CH_ACTIVATE_DIST;
						hintType = HINT_MG42;	
						hintVal = 0;
					} else {
						if( ps->stats[ STAT_PLAYER_CLASS ] == PC_ENGINEER && G_EmplacedGunIsRepairable( traceEnt, ent)) {
							hintType = HINT_BUILD;
							hintDist = CH_BREAKABLE_DIST;
							hintVal = traceEnt->health;
							if( hintVal > 255 ) {
								hintVal = 255;
							}
						} else {
							hintDist = 0;
							hintType = ps->serverCursorHint = HINT_FORCENONE;
							hintVal = ps->serverCursorHintVal = 0;
						}
					}
					break;
				case ET_EXPLOSIVE:
				{
					if( checkEnt->spawnflags & EXPLOSIVE_TANK ) {
						hintDist = CH_BREAKABLE_DIST * 2;
						hintType = HINT_TANK;
						hintVal	 = ps->serverCursorHintVal	= 0;	// no health for tank destructibles
					} else {
						switch( checkEnt->constructibleStats.weaponclass ) {
						case 0:
							hintDist = CH_BREAKABLE_DIST;
							hintType = HINT_BREAKABLE;
							hintVal  = checkEnt->health;		// also send health to client for visualization

							// CHRUKER: b080 - Breakable damage indicator can wrap when the entity has a lot of health
							if ( hintVal > hintValMax ) hintValMax = hintVal;
							hintVal = (hintVal * 255) / hintValMax;

							break;
						case 1:
							hintDist = CH_BREAKABLE_DIST * 2;
							hintType = HINT_SATCHELCHARGE;
							hintVal	 = ps->serverCursorHintVal = 0;	// no health for satchel charges
							break;
						case 2:
							hintDist = 0;
							hintType = ps->serverCursorHint = HINT_FORCENONE;
							hintVal = ps->serverCursorHintVal = 0;

							if( checkEnt->parent && checkEnt->parent->s.eType == ET_OID_TRIGGER ) {
								if( ( (ent->client->sess.sessionTeam == TEAM_AXIS) && (checkEnt->parent->spawnflags & ALLIED_OBJECTIVE) ) ||
									( (ent->client->sess.sessionTeam == TEAM_ALLIES) && (checkEnt->parent->spawnflags & AXIS_OBJECTIVE) ) ) {
									hintDist = CH_BREAKABLE_DIST * 2;
									hintType = HINT_BREAKABLE_DYNAMITE;
									hintVal	 = ps->serverCursorHintVal	= 0;	// no health for dynamite
								}
							}
							break;
						default:
							if( checkEnt->health > 0 ) {
								hintDist = CH_BREAKABLE_DIST;
								hintType = HINT_BREAKABLE;
								hintVal  = checkEnt->health;		// also send health to client for visualization

								// CHRUKER: b080 - Breakable damage indicator can wrap when the entity has a lot of health
								if ( hintVal > hintValMax ) hintValMax = hintVal;
								hintVal = (hintVal * 255) / hintValMax;
							} else {
								hintDist = 0;
								hintType = ps->serverCursorHint		= HINT_FORCENONE;
								hintVal	 = ps->serverCursorHintVal	= 0;
							}
							break;
						}
					}

					break;
				}
				case ET_CONSTRUCTIBLE:					
					if( G_ConstructionIsPartlyBuilt( checkEnt ) && !(checkEnt->spawnflags & CONSTRUCTIBLE_INVULNERABLE) ) {
						// only show hint for players who can blow it up
						if( checkEnt->s.teamNum != ent->client->sess.sessionTeam ) {
							switch( checkEnt->constructibleStats.weaponclass ) {
							case 0:
								hintDist = CH_BREAKABLE_DIST;
								hintType = HINT_BREAKABLE;
								hintVal  = checkEnt->health;		// also send health to client for visualization

								// CHRUKER: b080 - Breakable damage indicator can wrap when the entity has a lot of health
								if ( hintVal > hintValMax ) hintValMax = hintVal;
								hintVal = (hintVal * 255) / hintValMax;

								break;
							case 1:
								hintDist = CH_BREAKABLE_DIST * 2;
								hintType = HINT_SATCHELCHARGE;
								hintVal	 = ps->serverCursorHintVal	= 0;	// no health for satchel charges
								break;
							case 2:
								hintDist = CH_BREAKABLE_DIST * 2;
								hintType = HINT_BREAKABLE_DYNAMITE;
								hintVal	 = ps->serverCursorHintVal	= 0;	// no health for dynamite
								break;
							default:
								hintDist = 0;
								hintType = ps->serverCursorHint		= HINT_FORCENONE;
								hintVal	 = ps->serverCursorHintVal	= 0;
								break;
							}
						} else {
							hintDist = 0;
							hintType = ps->serverCursorHint		= HINT_FORCENONE;
							hintVal	 = ps->serverCursorHintVal	= 0;
							return;
						}
					}

					break;
				case ET_ALARMBOX:
					if(checkEnt->health > 0) {
						hintType = HINT_ACTIVATE;
					}
					break;

				case ET_ITEM: 
				{
					gitem_t* it = &bg_itemlist[checkEnt->item - bg_itemlist];

					hintDist = CH_ACTIVATE_DIST;

					switch(it->giType) {
						case IT_HEALTH:
							hintType = HINT_HEALTH;
							break;
						case IT_TREASURE:
							hintType = HINT_TREASURE;
							break;
						case IT_WEAPON: {
								qboolean canPickup = COM_BitCheck( ent->client->ps.weapons, it->giTag );

								if( !canPickup ) {
									if( it->giTag == WP_AMMO ) {
										canPickup = qtrue;
									}
								}

								if( !canPickup ) {
									canPickup = G_CanPickupWeapon( (weapon_t)it->giTag, ent );
								}

								if( canPickup ) {
									hintType = HINT_WEAPON;
								}
								break;
							}
						case IT_AMMO:	
							hintType = HINT_AMMO;
							break;
						case IT_ARMOR:	
							hintType = HINT_ARMOR;
							break;
						case IT_HOLDABLE:
							hintType = HINT_HOLDABLE;
							break;
						case IT_KEY:
							hintType = HINT_INVENTORY;
							break;
						case IT_TEAM:
							if ( !Q_stricmp( traceEnt->classname, "team_CTF_redflag" ) && ent->client->sess.sessionTeam == TEAM_ALLIES )
								hintType = HINT_POWERUP;
							else if ( !Q_stricmp( traceEnt->classname, "team_CTF_blueflag" ) && ent->client->sess.sessionTeam == TEAM_AXIS )
								hintType = HINT_POWERUP;
							break;
						case IT_BAD:
						default:
							break;
					}

					break;
				}
				case ET_MOVER:
					if(!Q_stricmp( checkEnt->classname, "script_mover" ) ) {
						if( G_TankIsMountable( checkEnt, ent ) ) {
							hintDist = CH_ACTIVATE_DIST;
							hintType = HINT_ACTIVATE;
						}
					} else if( !Q_stricmp( checkEnt->classname, "func_door_rotating" ) ) {
						if( checkEnt->moverState == MOVER_POS1ROTATE ) { // stationary/closed
							hintDist = CH_DOOR_DIST;
							hintType = HINT_DOOR_ROTATING;
							if( checkEnt->key == -1 || !G_AllowTeamsAllowed( checkEnt, ent ) ) { // locked
								hintType = HINT_DOOR_ROTATING_LOCKED;
							}
						}
					} else if(!Q_stricmp(checkEnt->classname, "func_door")) {
						if(checkEnt->moverState == MOVER_POS1) { // stationary/closed
							hintDist = CH_DOOR_DIST;
							hintType = HINT_DOOR;

							if( checkEnt->key == -1 || !G_AllowTeamsAllowed( checkEnt, ent ) ) { // locked
								hintType = HINT_DOOR_LOCKED;
							}
						}
					} else if(!Q_stricmp(checkEnt->classname, "func_button")) {
						hintDist = CH_ACTIVATE_DIST;
						hintType = HINT_BUTTON;
					} else if(!Q_stricmp(checkEnt->classname, "props_flamebarrel")) {
						hintDist = CH_BREAKABLE_DIST*2;
						hintType = HINT_BREAKABLE;
					} else if(!Q_stricmp(checkEnt->classname, "props_statue")) {
						hintDist = CH_BREAKABLE_DIST*2;
						hintType = HINT_BREAKABLE;
					}
					
					break;
				case ET_MISSILE:
				case ET_BOMB:
					if ( ps->stats[ STAT_PLAYER_CLASS ] == PC_ENGINEER ) 
					{
						hintDist	= CH_BREAKABLE_DIST;
						hintType	= HINT_DISARM;
						hintVal		= checkEnt->health;		// also send health to client for visualization
						if ( hintVal > 255 )
							hintVal = 255;
					}
					

					// hint icon specified in entity (and proper contact was made, so hintType was set)
					// first try the checkent...
					if( checkEnt->s.dmgFlags && hintType ) {
						hintType = checkEnt->s.dmgFlags;
					}

					// then the traceent
					if( traceEnt->s.dmgFlags && hintType ) {
						hintType = traceEnt->s.dmgFlags;
					}

					break;
				default:
					break;
			}

			if(zooming) {
				hintDist = CH_MAX_DIST_ZOOM;

				// zooming can eat a lot of potential hints
				switch(hintType) {

					// allow while zooming
					case HINT_PLAYER:
					case HINT_TREASURE:
					case HINT_LADDER:
					case HINT_EXIT:
					case HINT_NOEXIT:
					case HINT_PLYR_FRIEND:
					case HINT_PLYR_NEUTRAL:
					case HINT_PLYR_ENEMY:
					case HINT_PLYR_UNKNOWN:
						break;

					default:
						return;
				}
			}
		}
	} 

	if( dist <= Square( hintDist )) {
		ps->serverCursorHint = hintType;
		ps->serverCursorHintVal = hintVal;
	}

}

void G_SetTargetName( gentity_t* ent, char* targetname ) {
	if( targetname && *targetname ) {
		ent->targetname = targetname;
		ent->targetnamehash = BG_StringHashValue(targetname);
	} else {
		ent->targetnamehash = -1;
	}
}

/*
================
G_FindTeams

Chain together all entities with a matching team field.
Entity teams are used for item groups and multi-entity mover groups.

All but the first will have the FL_TEAMSLAVE flag set and teammaster field set
All but the last will have the teamchain field set to the next one
================
*/
void G_FindTeams( void ) {
	gentity_t	*e, *e2;
	int		i, j;
	int		c, c2;

	c = 0;
	c2 = 0;
	for ( i=1, e=g_entities+i ; i < level.num_entities ; i++,e++ ){
		if (!e->inuse)
			continue;
		
		if (!e->team)
			continue;

		if (e->flags & FL_TEAMSLAVE)
			continue;
		
		if (!Q_stricmp (e->classname, "func_tramcar"))
		{
			if (e->spawnflags & 8) // leader
			{
				e->teammaster = e;
			}
			else 
			{
				continue;
			}
		}
		
		c++;
		c2++;
		for (j=i+1, e2=e+1 ; j < level.num_entities ; j++,e2++)
		{
			if (!e2->inuse)
				continue;
			if (!e2->team)
				continue;
			if (e2->flags & FL_TEAMSLAVE)
				continue;
			if (!strcmp(e->team, e2->team))
			{
				c2++;
				e2->teamchain = e->teamchain;
				e->teamchain = e2;
				e2->teammaster = e;
//				e2->key = e->key;	// (SA) I can't set the key here since the master door hasn't finished spawning yet and therefore has a key of -1
				e2->flags |= FL_TEAMSLAVE;

				if (!Q_stricmp (e2->classname, "func_tramcar"))
				{
					trap_UnlinkEntity (e2);
				}
		
				// make sure that targets only point at the master
				if ( e2->targetname ) {
					G_SetTargetName( e, e2->targetname );
					
					// Rafael
					// note to self: added this because of problems
					// pertaining to keys and double doors
					if (Q_stricmp (e2->classname, "func_door_rotating"))
						e2->targetname = NULL;
				}
			}
		}
	}

		G_Printf ("%i teams with %i entities\n", c, c2);
}


/*
==============
G_RemapTeamShaders
==============
*/
void G_RemapTeamShaders() {
}


/*
=================
G_RegisterCvars
=================
*/
void G_ConfigureFloodProtection() {
    // The engine filters commands before qagame and cannot distinguish internal
    // resource/security replies from player messages. Xmod owns this policy.
    trap_Cvar_Set("sv_floodProtect", "0");
    trap_Cvar_Register(NULL, "sv_floodProtect", "0", CVAR_ROM);
}

void G_RegisterCvars( void )
{
    G_ConfigureFloodProtection();
	// An existing canonical setting takes precedence over an old config at startup.
	char currentFlood[32];
	trap_Cvar_VariableStringBuffer("g_floodProtect", currentFlood, sizeof(currentFlood));
    Cvar::init();

	int i;
	cvarTable_t	*cv;
	bool remapped = qfalse;

	level.server_settings = 0;

	for (i=0, cv=gameCvarTable; i<gameCvarTableSize; i++, cv++) {
		trap_Cvar_Register(cv->vmCvar, cv->cvarName, cv->defaultString, cv->cvarFlags);
		if(cv->vmCvar) {
			cv->modificationCount = cv->vmCvar->modificationCount;
			// OSP - Update vote info for clients, if necessary
			G_checkServerToggle(cv->vmCvar);
		}

		remapped = (remapped || cv->teamShader);
	}

	trap_Cvar_Register(&g_floodProtection, "g_floodProtection", g_floodProtect.string, 0);
	if (!currentFlood[0] && g_floodProtection.integer != g_floodProtect.integer) {
		trap_Cvar_Set("g_floodProtect", va("%d", g_floodProtection.integer));
		trap_Cvar_Update(&g_floodProtect);
	}
	trap_Cvar_Set("g_floodProtection", g_floodProtect.string);
	trap_Cvar_Update(&g_floodProtection);
	floodProtectRevision = g_floodProtect.modificationCount;

	if(remapped) {
		G_RemapTeamShaders();
	}

	// check some things
	// DHM - Gametype is currently restricted to supported types only
	if((g_gametype.integer < GT_WOLF || g_gametype.integer >= GT_MAX_GAME_TYPE)) {
		G_Printf( "g_gametype %i is out of range, defaulting to GT_WOLF(%i)\n", g_gametype.integer, GT_WOLF );
		trap_Cvar_Set( "g_gametype", va("%i",GT_WOLF) );
		trap_Cvar_Update( &g_gametype );
	}

	// OSP
	trap_SetConfigstring(CS_SERVERTOGGLES, va("%d", level.server_settings));
	if(match_readypercent.integer < 1) trap_Cvar_Set("match_readypercent", "1");

	if(pmove_msec.integer < 8) {
		trap_Cvar_Set("pmove_msec", "8");
	} else if(pmove_msec.integer > 33) {
		trap_Cvar_Set("pmove_msec", "33");
	}

}

// ET Legacy clamps these once, before late startup commands and map configs.
// Leave engines that do not supply the pair alone.
static bool hasVisibilityBounds;
static bool legacyListenServer;

static void G_CheckVisibilityBounds()
{
    if (!hasVisibilityBounds)
        return;

    int width = trap_Cvar_VariableIntegerValue("sv_wh_bbox_horz");
    int height = trap_Cvar_VariableIntegerValue("sv_wh_bbox_vert");
    if (width < 20 || width > 100)
        trap_Cvar_Set("sv_wh_bbox_horz", width < 20 ? "20" : "100");
    if (height < 40 || height > 150)
        trap_Cvar_Set("sv_wh_bbox_vert", height < 40 ? "40" : "150");
}

static void G_InitVisibilityBounds()
{
    char width[32] = {}, height[32] = {};
    trap_Cvar_VariableStringBuffer("sv_wh_bbox_horz", width, sizeof(width));
    trap_Cvar_VariableStringBuffer("sv_wh_bbox_vert", height, sizeof(height));
    hasVisibilityBounds = width[0] && height[0];
    G_CheckVisibilityBounds();
}

/*
=================
G_UpdateCvars
=================
*/
void G_UpdateCvars( void )
{
    G_CheckVisibilityBounds();
	int i;
	cvarTable_t	*cv;

	bool fToggles          = false;
	bool fVoteFlags        = false;
	bool remapped          = false;
	bool chargetimechanged = false;
	bool xmodChanged     = false;
	bool skillPolicyChanged = false;
	bool antirushChanged = false;

    Cvar::update();

    const list<Cvar*>& vars = Cvar::getUpdateList();
    const list<Cvar*>::const_iterator end = vars.end();

    for ( list<Cvar*>::const_iterator it = vars.begin(); it != end; it++ ) {
        Cvar& v = **it;

        if (v.lastModificationCount == v.modificationCount)
            continue;

        v.lastModificationCount = v.modificationCount;

        if (v.flags & CVAR_XMODINFO)
            xmodChanged = true;
    }

	for ( i = 0, cv = gameCvarTable ; i < gameCvarTableSize ; i++, cv++ ) {
		if ( cv->vmCvar ) {
			trap_Cvar_Update( cv->vmCvar );

			if(cv->modificationCount != cv->vmCvar->modificationCount) {
				cv->modificationCount = cv->vmCvar->modificationCount;
				if (cv->vmCvar == &g_censor && g_censor.integer) {
					censorDB.load();
				}
				if (cv->vmCvar == &g_debugSkills) {
					if (g_debugSkills.integer >= 2) G_DebugOpenSkillLog();
					else G_DebugCloseSkillLog();
				}
				if (G_IsSkillPolicyCvar(cv->vmCvar)) skillPolicyChanged = true;
				if (cv->vmCvar == &g_antirush || cv->vmCvar == &g_antirushTime)
					antirushChanged = true;

				// Old configs may still set these names. Never override the active rules.
				if (cv->vmCvar == &g_fraglimit || cv->vmCvar == &bot_enable) {
					G_Printf("Xmod: %s has no effect. Use %s instead.\n", cv->cvarName,
						cv->vmCvar == &g_fraglimit ? "g_DMFragLimit" : "omnibot_enable");
				}

				if ( cv->trackChange && !(cv->cvarFlags & CVAR_LATCH) ) {
					trap_SendServerCommand( -1, va("print \"Server:[lof] %s [lon]changed to[lof] %s\n\"", cv->cvarName, cv->vmCvar->string ) );
				}

				if (cv->teamShader) {
					remapped = qtrue;
				}

				if( cv->vmCvar == &g_filtercams ) {
					Q_strncpyz( level.rpcsFilterCams, va( "%i", g_filtercams.integer ), sizeof(level.rpcsFilterCams) );
					trap_SendServerCommand( -1, va("xcs f \"%s\"", level.rpcsFilterCams) );
				}

				if( cv->vmCvar == &g_soldierChargeTime ) {
					level.soldierChargeTime[0] = int( g_soldierChargeTime.value * level.soldierChargeTimeModifier[0] );
					level.soldierChargeTime[1] = int( g_soldierChargeTime.value * level.soldierChargeTimeModifier[1] );
					chargetimechanged = qtrue;
				} else if( cv->vmCvar == &g_medicChargeTime ) {
					level.medicChargeTime[0] = int( g_medicChargeTime.value * level.medicChargeTimeModifier[0] );
					level.medicChargeTime[1] = int( g_medicChargeTime.value * level.medicChargeTimeModifier[1] );
					chargetimechanged = qtrue;
				} else if( cv->vmCvar == &g_engineerChargeTime ) {
					level.engineerChargeTime[0] = int( g_engineerChargeTime.value * level.engineerChargeTimeModifier[0] );
					level.engineerChargeTime[1] = int( g_engineerChargeTime.value * level.engineerChargeTimeModifier[1] );
					chargetimechanged = qtrue;
				} else if( cv->vmCvar == &g_LTChargeTime ) {
					level.lieutenantChargeTime[0] = int( g_LTChargeTime.value * level.lieutenantChargeTimeModifier[0] );
					level.lieutenantChargeTime[1] = int( g_LTChargeTime.value * level.lieutenantChargeTimeModifier[1] );
					chargetimechanged = qtrue;
				}
				else if( cv->vmCvar == &g_covertopsChargeTime ) {
					level.covertopsChargeTime[0] = int( g_covertopsChargeTime.value * level.covertopsChargeTimeModifier[0] );
					level.covertopsChargeTime[1] = int( g_covertopsChargeTime.value * level.covertopsChargeTimeModifier[1] );
					chargetimechanged = qtrue;
				}
				else if(cv->vmCvar == &match_readypercent) {
					if(match_readypercent.integer < 1) trap_Cvar_Set(cv->cvarName, "1");
					else if(match_readypercent.integer > 100) trap_Cvar_Set(cv->cvarName, "100");
				}
				else if(cv->vmCvar == &g_gametype) {
				    // Moved this check out of the main world think loop
					int worldspawnflags = g_entities[ENTITYNUM_WORLD].spawnflags;
					int gt, gametype;
					char buffer[32];

					trap_Cvar_LatchedVariableStringBuffer( "g_gametype", buffer, sizeof( buffer ) );
					gametype = atoi( buffer );


					if( gametype == GT_WOLF_CAMPAIGN && gametype != g_gametype.integer ) {
						if( !G_MapIsValidCampaignStartMap() ) {
							gt = g_gametype.integer;
							if( gt != GT_WOLF_LMS ) {
								if( !(worldspawnflags & NO_GT_WOLF) ) {
									gt = GT_WOLF;	// Default wolf
								} else {
									gt = GT_WOLF_LMS;	// Last man standing
								}
							}

							G_Printf( "Map '%s' isn't a valid campaign start map, resetting game type to '%i'\n", level.rawmapname, gt );
							trap_Cvar_Set( "g_gametype", va( "%i", gt ) );
						}
						continue;
					}

					if(!level.latchGametype && cvars::gameState.ivalue == GS_PLAYING && 
					  ( ( ( G_IsSingleObjectiveMap() || g_gametype.integer == GT_WOLF_CAMPAIGN ) && (worldspawnflags & NO_GT_WOLF)) ||
					  (g_gametype.integer == GT_WOLF_STOPWATCH && (worldspawnflags & NO_STOPWATCH)) ||
					  (g_gametype.integer == GT_WOLF_LMS && (worldspawnflags & NO_LMS)) )
					  ) {

						if( !(worldspawnflags & NO_GT_WOLF) ) {
							gt = GT_WOLF;	// Default wolf
						} else {
							gt = GT_WOLF_LMS;	// Last man standing
						}

						level.latchGametype = qtrue;
						AP("print \"Invalid gametype was specified, Restarting\n\"");
						trap_SendConsoleCommand( EXEC_APPEND, va("wait 2 ; g_gametype %i ; map_restart 10 0\n", gt ) );
					}
				} else if(cv->vmCvar == &pmove_msec) {
					if(pmove_msec.integer < 8) {
						trap_Cvar_Set(cv->cvarName, "8");
					} else if(pmove_msec.integer > 33) {
						trap_Cvar_Set(cv->cvarName, "33");
					}
				}
				else {
					// OSP - Update vote info for clients, if necessary
					if(cv->vmCvar == &g_allowvote || cv->vmCvar == &vote_allow_comp			|| cv->vmCvar == &vote_allow_gametype		||
						cv->vmCvar == &vote_allow_kick			|| cv->vmCvar == &vote_allow_map			||
						cv->vmCvar == &vote_allow_matchreset || cv->vmCvar == &vote_allow_matchrestart || cv->vmCvar == &vote_allow_startmatch ||
						cv->vmCvar == &vote_allow_mutespecs		|| cv->vmCvar == &vote_allow_nextmap		||
						cv->vmCvar == &vote_allow_pub			|| cv->vmCvar == &vote_allow_referee		||
						cv->vmCvar == &vote_allow_shuffleteamsxp	|| cv->vmCvar == &vote_allow_swapteams		||
						cv->vmCvar == &vote_allow_friendlyfire	|| cv->vmCvar == &vote_allow_timelimit		||
						cv->vmCvar == &vote_allow_warmupdamage	|| 
						cv->vmCvar == &vote_allow_balancedteams	|| cv->vmCvar == &vote_allow_muting			||
						cv->vmCvar == &vote_allow_generic
					|| cv->vmCvar == &vote_allow_poll
					|| cv->vmCvar == &vote_allow_antilag
					|| cv->vmCvar == &vote_allow_nextcampaign
					|| cv->vmCvar == &vote_allow_restartcampaign
					|| cv->vmCvar == &vote_allow_surrender
					|| cv->vmCvar == &vote_allow_shuffleteams
					|| cv->vmCvar == &vote_allow_shuffleteams_norestart
					|| cv->vmCvar == &vote_allow_swapteamsrestart
					) {
						fVoteFlags = qtrue;
					} else {
						fToggles = (G_checkServerToggle(cv->vmCvar) || fToggles);
					}
				}
	
				if (cv->cvarFlags & CVAR_XMODINFO)
					xmodChanged = qtrue;
			}
		}
	}

	if(fVoteFlags) {
		G_voteFlags();
	}

	if (skillPolicyChanged)
		G_RefreshSkillPolicy();

	if (antirushChanged && level.rawmapname[0])
		G_AntiRushInit();

	const int legacyRevision = g_floodProtection.modificationCount;
	trap_Cvar_Update(&g_floodProtection);
	if (g_floodProtect.modificationCount != floodProtectRevision) {
		trap_Cvar_Set("g_floodProtection", g_floodProtect.string);
		trap_Cvar_Update(&g_floodProtection);
	} else if (g_floodProtection.modificationCount != legacyRevision) {
		trap_Cvar_Set("g_floodProtect", va("%d", g_floodProtection.integer));
		trap_Cvar_Update(&g_floodProtect);
	}
	floodProtectRevision = g_floodProtect.modificationCount;

	if(fToggles) {
		trap_SetConfigstring(CS_SERVERTOGGLES, va("%d", level.server_settings));
	}

	if (remapped) {
		G_RemapTeamShaders();
	}

	if( xmodChanged ) {
        ammoTableNeedsUpdate = true;
		G_UpdateXmodCS();
	}

	if( chargetimechanged ) {
		char cs[MAX_INFO_STRING];
		cs[0] = '\0';
		Info_SetValueForKey( cs, "axs_sld", va("%i", level.soldierChargeTime[0]) );
		Info_SetValueForKey( cs, "ald_sld", va("%i", level.soldierChargeTime[1]) );
		Info_SetValueForKey( cs, "axs_mdc", va("%i", level.medicChargeTime[0]) );
		Info_SetValueForKey( cs, "ald_mdc", va("%i", level.medicChargeTime[1]) );
		Info_SetValueForKey( cs, "axs_eng", va("%i", level.engineerChargeTime[0]) );
		Info_SetValueForKey( cs, "ald_eng", va("%i", level.engineerChargeTime[1]) );
		Info_SetValueForKey( cs, "axs_lnt", va("%i", level.lieutenantChargeTime[0]) );
		Info_SetValueForKey( cs, "ald_lnt", va("%i", level.lieutenantChargeTime[1]) );
		Info_SetValueForKey( cs, "axs_cvo", va("%i", level.covertopsChargeTime[0]) );
		Info_SetValueForKey( cs, "ald_cvo", va("%i", level.covertopsChargeTime[1]) );
		Q_strncpyz( level.rpcsChargeTimes, cs, sizeof(level.rpcsChargeTimes) );
		trap_SendServerCommand( -1, va("xcs c \"%s\"", cs) );
	}
}

// Reset particular server variables back to defaults if a config is voted in.
void G_wipeCvars(void)
{
	int			i;
	cvarTable_t	*pCvars;

	for(i=0, pCvars=gameCvarTable; i<gameCvarTableSize; i++, pCvars++) {
		if(pCvars->vmCvar && pCvars->fConfigReset) {
			G_Printf("set %s %s\n", pCvars->cvarName, pCvars->defaultString);
			trap_Cvar_Set(pCvars->cvarName, pCvars->defaultString);
		}
	}

	G_UpdateCvars();
}

//bani - #113
#define SNIPSIZE 250

//copies max num chars from beginning of dest into src and returns pointer to new src
char *strcut( char *dest, char *src, int num ) {
	int i;

	if( !dest || !src || !num )
		return NULL;
	for( i = 0 ; i < num ; i++ ) {
		if( (char)*src ) {
			*dest = *src;
			dest++;
			src++;
		} else { 
			break;
		}
	}
	*dest = (char)0;
	return src;
}

// Keep both legacy ROM cvars within the VM buffer. The numbered chunks
// remain authoritative. Drop whole maps in pairs, never individual skills.
static void publishMapXP() {
	const char *axis = level.axisMapsXP;
	const char *allies = level.alliedMapsXP;
	while (strlen(axis) >= MAX_CVAR_VALUE_STRING || strlen(allies) >= MAX_CVAR_VALUE_STRING) {
		for (int skill = 0; skill < SK_NUM_SKILLS; ++skill) {
			axis = *axis ? strchr(axis + 1, ' ') : NULL;
			allies = *allies ? strchr(allies + 1, ' ') : NULL;
			if (!axis || !allies) {
				axis = allies = "";
				break;
			}
		}
	}
	trap_Cvar_Set("g_axismapxp", *axis ? axis : "0");
	trap_Cvar_Set("g_alliedmapxp", *allies ? allies : "0");
}
void bani_clearmapxp( void ) {
	level.axisMapsXP[0] = '\0';
	level.alliedMapsXP[0] = '\0';
	publishMapXP();

	for (int index = 0; index <= (int)((sizeof(level.axisMapsXP) - 1) / SNIPSIZE); ++index) {
		trap_Cvar_Set(va("%s_axismapxp%i", GAMEVERSION, index), "");
		trap_Cvar_Set(va("%s_alliedmapxp%i", GAMEVERSION, index), "");
	}

	// Only broadcast if we're past init (clients get XCS data via deferred sends during init)
	if ( level.numConnectedClients > 0 ) {
		trap_SendServerCommand( -1, "xcs a \"\"" );
		trap_SendServerCommand( -1, "xcs b \"\"" );
	}
}

void bani_storemapxp( void ) {
	char u[MAX_STRING_CHARS];
	char *k;
	int i, j;

	//axis
	for( i = 0; i < SK_NUM_SKILLS; i++ ) {
		Q_strcat( level.axisMapsXP, sizeof( level.axisMapsXP ), va( " %i", xpScore::bounded(level.teamXP[i][0]) ) );
	}
	// Broadcast axis XP data to all clients
	trap_SendServerCommand( -1, va("xcs a \"%s\"", level.axisMapsXP) );

	j = 0;
	k = strcut( u, level.axisMapsXP, SNIPSIZE );
	while( strlen( u ) ) {
		//"to be continued..."
		if( *k ) {
			strcat( u, "+" );
		}
		trap_Cvar_Set( va( "%s_axismapxp%i", GAMEVERSION, j ), u );
		j++;
		k = strcut( u, k, SNIPSIZE );
	}

	//allies
	for( i = 0; i < SK_NUM_SKILLS; i++ ) {
		Q_strcat( level.alliedMapsXP, sizeof( level.alliedMapsXP ), va( " %i", xpScore::bounded(level.teamXP[i][1]) ) );
	}
	publishMapXP();
	// Broadcast allied XP data to all clients
	trap_SendServerCommand( -1, va("xcs b \"%s\"", level.alliedMapsXP) );

	j = 0;
	k = strcut( u, level.alliedMapsXP, SNIPSIZE );
	while( strlen( u ) ) {
		//"to be continued..."
		if( *k ) {
			strcat( u, "+" );
		}
		trap_Cvar_Set( va( "%s_alliedmapxp%i", GAMEVERSION, j ), u );
		j++;
		k = strcut( u, k, SNIPSIZE );
	}
}

static void readMapXP(const char *team, char *dest, size_t capacity) {
	size_t used = 0;
	dest[0] = '\0';
	for (int index = 0; index <= (int)((capacity - 1) / SNIPSIZE); ++index) {
		char chunk[MAX_STRING_CHARS];
		trap_Cvar_VariableStringBuffer(va("%s_%smapxp%i", GAMEVERSION, team, index), chunk, sizeof(chunk));
		size_t length = strlen(chunk);
		bool more = length == SNIPSIZE + 1 && chunk[SNIPSIZE] == '+';
		if (more) length--;
		if (length > SNIPSIZE || length >= capacity - used) {
			G_Printf("Invalid campaign XP history for %s\n", team);
			dest[0] = '\0';
			return;
		}
		memcpy(dest + used, chunk, length);
		used += length;
		dest[used] = '\0';
		if (!more) return;
	}
}

void bani_getmapxp( void ) {
	readMapXP("axis", level.axisMapsXP, sizeof(level.axisMapsXP));
	readMapXP("allied", level.alliedMapsXP, sizeof(level.alliedMapsXP));
	publishMapXP();
}

/*
============
G_InitGame

============
*/
void G_InitGame( int levelTime, int randomSeed, int restart ) {
    BG_InitWeaponScriptState();

	int					i;
	char				cs[MAX_INFO_STRING];
	char				mapConfig[MAX_STRING_CHARS];

	G_Printf ("------- Game Initialization -------\n");
	G_Printf ("gamename: %s\n", GAMEVERSION);
	G_Printf ("gamedate: %s\n", __DATE__);

	srand( randomSeed );

	/*
     * Reference pak2.pk3 for pure-checks.
     */
	if (trap_FS_FOpenFile( "pak2.dat", &i, FS_READ ) != -1) {
	    trap_FS_FCloseFile( i );
    }
    else {
        G_Printf( "-------\n"); 
        G_Printf( "------- WARNING: unable to open %s .\n", "pak2.dat" );
        G_Printf( "------- Please verify you have installed %s correctly.\n", "pak2.pk3" );
        G_Printf( "-------\n");
    }

	/*
     * Reference xmod-X.Y.Z.pk3 for pure-checks.
     */
	if (trap_FS_FOpenFile( XMOD_packageBase ".dat", &i, FS_READ ) != -1) {
        trap_FS_FCloseFile( i );
    }
    else {
        G_Printf( "-------\n");
        G_Printf( "------- WARNING: unable to open %s .\n", XMOD_packageBase ".dat" );
        G_Printf( "------- Please verify you have installed %s correctly.\n", XMOD_pk3 );
        G_Printf( "-------\n");
    }

	G_RegisterCvars();
	G_InitVisibilityBounds();
	char engineVersion[128] = {};
	trap_Cvar_VariableStringBuffer("etversion", engineVersion, sizeof(engineVersion));
	legacyListenServer = !g_dedicated.integer && !Q_stricmpn(engineVersion, "ET Legacy ", 10);
	trap_Cvar_Set("g_paused", "0");
    process.init();
    molotov::init();
	BG_cpuUpdate();
    adminLog.init();

    // Initialize GeoIP database for country flags
    GeoIP_open();

    // Load users databases
	levelDB.load();
	// userDB.load( false );  // Disabled: Using xmod SQLite database instead of legacy user.db

    // Load maps database
    mapDB.load();

    // Load censor word list
    censorDB.load();

    // Load custom admin commands
    customCommandDB.load();
    customvote::reload(true);

	// Load weapon scripts
	G_InitWeaponScripts();

	// We guarantee that this array always points a user object.
	for (int i = 0; i < MAX_CLIENTS; i++)
		connectedUsers[i] = &User::BAD;

	// Xian enforcemaxlives stuff	
	/*
	we need to clear the list even if enforce maxlives is not active
	in case the g_maxlives was changed, and a map_restart happened
	*/
	ClearMaxLivesBans();
	
	// just for verbosity
	if( g_gametype.integer != GT_WOLF_LMS ) {
		if( g_enforcemaxlives.integer &&
			( g_maxlives.integer > 0 || g_axismaxlives.integer > 0 || g_alliedmaxlives.integer > 0 ) ) { 
			G_Printf ( "EnforceMaxLives-Cleared GUID List\n" );
		}
	}

	G_ProcessIPBans();
	G_InitMemory();

	// Reset static entity free list to prevent stale data from previous map loads
	G_ResetEntityFreeList();
    for (int slot = 0; slot < MAX_CLIENTS; ++slot) SEngine::clearClientDrop(slot);

	// NERVE - SMF - intialize gamestate
	if (cvars::gameState.ivalue == GS_INITIALIZE)
		cvars::gameState.set( g_gametype.integer >= GT_WOLF ? GS_WARMUP : GS_PLAYING );

	// set some level globals
	i = level.server_settings;
	{
		qboolean oldspawning = level.spawning;
		voteInfo_t votedata;

		memcpy( &votedata, &level.voteInfo, sizeof( voteInfo_t ) );

		memset( &level, 0, sizeof( level ) );

		memcpy( &level.voteInfo, &votedata, sizeof( voteInfo_t ) );

		level.spawning = oldspawning;
	}
	level.time = levelTime;
	level.startTime = levelTime;
	level.server_settings = i;
    jxac::Server::init();  // Timers use this map's initialized server time.
    vpnblocker::init();


	for( i =0; i < level.numConnectedClients; i++ ) {
		level.clients[ level.sortedClients[ i ] ].sess.spawnObjectiveIndex = 0;
	}

	// RF, init the anim scripting
	level.animScriptData.soundIndex = G_SoundIndex;
	level.animScriptData.playSound = G_AnimScriptSound;

	level.warmupModificationCount = cvars::g_warmup.modificationCount;

	level.soldierChargeTime[0] = level.soldierChargeTime[1] = g_soldierChargeTime.integer;
	level.medicChargeTime[0] = level.medicChargeTime[1] = g_medicChargeTime.integer;
	level.engineerChargeTime[0] = level.engineerChargeTime[1] = g_engineerChargeTime.integer;
	level.lieutenantChargeTime[0] = level.lieutenantChargeTime[1] = g_LTChargeTime.integer;

	level.covertopsChargeTime[0] = level.covertopsChargeTime[1] = g_covertopsChargeTime.integer;

	level.soldierChargeTimeModifier[0] = level.soldierChargeTimeModifier[1] = 1.f;
	level.medicChargeTimeModifier[0] = level.medicChargeTimeModifier[1] = 1.f;
	level.engineerChargeTimeModifier[0] = level.engineerChargeTimeModifier[1] = 1.f;
	level.lieutenantChargeTimeModifier[0] = level.lieutenantChargeTimeModifier[1] = 1.f;
	level.covertopsChargeTimeModifier[0] = level.covertopsChargeTimeModifier[1] = 1.f;

	cs[0] = '\0';
	Info_SetValueForKey( cs, "axs_sld", va("%i", level.soldierChargeTime[0]) );
	Info_SetValueForKey( cs, "ald_sld", va("%i", level.soldierChargeTime[1]) );
	Info_SetValueForKey( cs, "axs_mdc", va("%i", level.medicChargeTime[0]) );
	Info_SetValueForKey( cs, "ald_mdc", va("%i", level.medicChargeTime[1]) );
	Info_SetValueForKey( cs, "axs_eng", va("%i", level.engineerChargeTime[0]) );
	Info_SetValueForKey( cs, "ald_eng", va("%i", level.engineerChargeTime[1]) );
	Info_SetValueForKey( cs, "axs_lnt", va("%i", level.lieutenantChargeTime[0]) );
	Info_SetValueForKey( cs, "ald_lnt", va("%i", level.lieutenantChargeTime[1]) );
	Info_SetValueForKey( cs, "axs_cvo", va("%i", level.covertopsChargeTime[0]) );
	Info_SetValueForKey( cs, "ald_cvo", va("%i", level.covertopsChargeTime[1]) );
	// RPCS: Store charge times for connecting clients (sent in G_SendXmodCS)
	Q_strncpyz( level.rpcsChargeTimes, cs, sizeof(level.rpcsChargeTimes) );

	// RPCS: Store filtercams for connecting clients (sent in G_SendXmodCS)
	Q_strncpyz( level.rpcsFilterCams, va( "%i", g_filtercams.integer ), sizeof(level.rpcsFilterCams) );

	// Xmod - XCS: Don't broadcast during init.
	// Clients get this data via deferred G_SendXmodCS during ClientBegin.
	// Broadcasting here during map_restart wastes reliable command buffer slots.

	G_SoundIndex( "sound/misc/referee.wav"	);
	G_SoundIndex( "sound/misc/vote.wav"		);
	G_SoundIndex( "sound/player/gurp1.wav"	);
	G_SoundIndex( "sound/player/gurp2.wav"	);
	// Send the sound indices in the initial NCS table. Registering on the
	// first friendly hit can let its sound event arrive ahead of the path.
	G_SoundIndex( "sound/chat/axis/26a.wav" );
	G_SoundIndex( "sound/chat/allies/26a.wav" );

	if( g_gametype.integer == GT_WOLF_LMS ) {
		trap_GetConfigstring( CS_MULTI_MAPWINNER, cs, sizeof(cs) );
		Info_SetValueForKey( cs, "winner", "-1" );
		trap_SetConfigstring( CS_MULTI_MAPWINNER, cs );

		level.firstbloodTeam = -1;

		if( g_currentRound.integer == 0 ) {
			trap_Cvar_Set( "g_axiswins", "0" );
			trap_Cvar_Set( "g_alliedwins", "0" );

			trap_Cvar_Update( &g_axiswins );
			trap_Cvar_Update( &g_alliedwins );
		}

		trap_SetConfigstring( CS_ROUNDSCORES1, va("%i", g_axiswins.integer ) );
		trap_SetConfigstring( CS_ROUNDSCORES2, va("%i", g_alliedwins.integer ) );
	}

	if( G_IsSingleObjectiveMap() ) {
		//bani - #113
		bani_clearmapxp();
	}

	if( g_gametype.integer == GT_WOLF_STOPWATCH ) {
		//bani - #113
		bani_clearmapxp();
	}


	trap_GetServerinfo( cs, sizeof( cs ) );
	Q_strncpyz( level.rawmapname, Info_ValueForKey( cs, "mapname" ), sizeof(level.rawmapname) );

	G_AntiRushInit();

	G_ParseCampaigns();
	if( g_gametype.integer == GT_WOLF_CAMPAIGN ) {
		if( g_campaigns[level.currentCampaign].current == 0 || level.newCampaign ) {
			trap_Cvar_Set( "g_axiswins", "0" );
			trap_Cvar_Set( "g_alliedwins", "0" );

			//bani - #113
			bani_clearmapxp();

			trap_Cvar_Update( &g_axiswins );
			trap_Cvar_Update( &g_alliedwins );
		} else {
			//bani - #113
			bani_getmapxp();
		}
	}

	trap_SetConfigstring( CS_SCRIPT_MOVER_NAMES, "" );	// clear out

	G_DebugOpenSkillLog();

	if ( g_log.string[0] ) {
		if ( g_logSync.integer ) {
			trap_FS_FOpenFile( g_log.string, &level.logFile, FS_APPEND_SYNC );
		} else {
			trap_FS_FOpenFile( g_log.string, &level.logFile, FS_APPEND );
		}
		if ( !level.logFile ) {
			G_Printf( "WARNING: Couldn't open logfile: %s\n", g_log.string );
		} else {
			G_LogPrintf("------------------------------------------------------------\n" );
			G_LogPrintf("InitGame: %s\n", cs );
		}
	} else {
			G_Printf( "Not logging to disk.\n" );
	}

	// Jaybird - print OSP style servertime
	{
		time_t t;
		struct tm *lt;
		char s[38];

		if(time(&t)) {
			lt = localtime(&t);
			strftime(s, sizeof(s), "%Y%m%d%H%M%S %H:%M:%S (%d %b %Y)", lt);
			G_LogPrintf("ServerTime: %s\n", s);
		}
	}

	// Jaybird - map-specific configs
	if(g_mapConfigs.string[0]) {
		Com_sprintf(mapConfig, sizeof(mapConfig), "exec \"%s/default.cfg\"\n", g_mapConfigs.string);
		trap_SendConsoleCommand(EXEC_APPEND, mapConfig);
		Com_sprintf(mapConfig, sizeof(mapConfig), "exec \"%s/%s.cfg\"\n", g_mapConfigs.string, level.rawmapname);
		trap_SendConsoleCommand(EXEC_APPEND, mapConfig);
	}

    // Jaybird - set up map object
    string err;
    currentMap = &mapDB.fetchByKey( level.rawmapname, err, true );
    if (cvars::gameState.ivalue != GS_WARMUP) {
        currentMap->timestamp = time(NULL);
        currentMap->count++;
    }

	G_InitWorldSession();

	Team_InitGame();

	// DHM - Nerve :: Clear out spawn target config strings
	trap_GetConfigstring( CS_MULTI_INFO, cs, sizeof(cs) );
	Info_SetValueForKey( cs, "numspawntargets", "0" );
	Info_SetValueForKey( cs, "numobjectives", "0" );
	trap_SetConfigstring( CS_MULTI_INFO, cs );

	for ( i=CS_MULTI_SPAWNTARGETS; i<CS_MULTI_SPAWNTARGETS + MAX_MULTI_SPAWNTARGETS; i++ ) {
		G_XSetConfigstring( i, "" );
	}

	G_ResetTeamMapData();

	// initialize all entities for this game
	memset( g_entities, 0, MAX_GENTITIES * sizeof(g_entities[0]) );
	level.gentities = g_entities;

	// initialize all clients for this game
	level.maxclients = g_maxclients.integer;
	level.clients = g_clients;
	
	// Preserve authentication state during map restart
	// Authentication is established once at connect and should persist through map changes
	for (i = 0; i < MAX_CLIENTS; i++) {
		// Save authentication state before init
		bool savedAuthenticated = g_clientObjects[i].authenticated;
		bool savedAuthWarningShown = g_clientObjects[i].authWarningShown;
		string savedAuthGuid = g_clientObjects[i].authGuid;
		string savedAuthHwid = g_clientObjects[i].authHwid;
		
		g_clientObjects[i].init();
		
		// Restore authentication state if client was authenticated
		if (savedAuthenticated) {
			g_clientObjects[i].authenticated = savedAuthenticated;
			g_clientObjects[i].authWarningShown = savedAuthWarningShown;
			g_clientObjects[i].authGuid = savedAuthGuid;
			g_clientObjects[i].authHwid = savedAuthHwid;
		}
	}

	for (i = 0; i < MAX_GENTITIES; i++)
		g_entityObjects[i].init();

	// set client fields on player ents
	for (i = 0; i < level.maxclients ; i++ )
		g_entities[i].client = level.clients + i;

	// always leave room for the max number of clients,
	// even if they aren't all used, so numbers inside that
	// range are NEVER anything but clients
	level.num_entities = MAX_CLIENTS;

	// let the server system know where the entites are
	trap_LocateGameData( level.gentities, level.num_entities, sizeof( gentity_t ), 
		&level.clients[0].ps, sizeof( level.clients[0] ) );

	// load level script
	G_Script_ScriptLoad();

	// reserve some spots for dead player bodies
	InitBodyQue();

	numSplinePaths = 0 ;
	numPathCorners = 0;

	// START	Mad Doctor I changes, 8/21/2002
	// This needs to be called before G_SpawnEntitiesFromString, or the 
	// bot entities get trashed.
	//initialize the bot game entities
//	BotInitBotGameEntities();
	// END		Mad Doctor I changes, 8/21/2002

	// TAT 11/13/2002
	//		similarly set up the Server entities
	InitServerEntities();

	// parse the key/value pairs and spawn gentities
	G_SpawnEntitiesFromString();

	// TAT 11/13/2002 - entities are spawned, so now we can do setup
	InitialServerEntitySetup();

	// Gordon: debris test
	G_LinkDebris();

	// Gordon: link up damage parents
	G_LinkDamageParents();

	BG_ClearScriptSpeakerPool();

	BG_LoadSpeakerScript( va( "sound/maps/%s.sps", level.rawmapname ) );

	// ===================

	if( !level.gameManager ) {
		G_Printf( "^1ERROR No 'script_multiplayer' found in map\n" );
	}

	level.tracemapLoaded = qfalse;
	if( !BG_LoadTraceMap( level.rawmapname, level.mapcoordsMins, level.mapcoordsMaxs ) ) {
		G_Printf( "^1ERROR No tracemap found for map\n" );
	} else {
		level.tracemapLoaded = qtrue;
	}

	// Link all the splines up
	BG_BuildSplinePaths();

	// create the camera entity that will communicate with the scripts
//	G_SpawnScriptCamera();

	// general initialization
	G_FindTeams();

	G_Printf ("-----------------------------------\n");

	trap_PbStat ( -1 , "INIT" , "GAME" ) ;

	G_RemapTeamShaders();

	BG_ClearAnimationPool();

	BG_ClearCharacterPool();

	BG_InitWeaponStrings();

	G_RegisterPlayerClasses();

	// Match init work
	G_loadMatchGame();

	// Reinstate any MV views for clients -- need to do this after all init is complete
	// --- maybe not the best place to do this... seems to be some race conditions on map_restart
	G_spawnPrintf(DP_MVSPAWN, level.time + 2000, NULL);

	// Custom Levels
	G_InitCustomLevels();

	// Kill Spree Init
	G_InitKillSpreeLevels();

	// Binoc War
	level.binocWarTime = level.time;
	
	// Banners
	level.bannerTime = level.time;
	level.iBanner = 1;
    G_ReloadServerText();

    BG_updateAmmoTable();

	// Initialize Lua
	G_LuaInit();

	// Call Lua et_InitGame callback
	G_LuaHook_InitGame(levelTime, randomSeed, restart);

	// Initialize xmod SQLite database and sessions
	xmod::initXmod();
	if (g_gametype.integer == GT_WOLF_CAMPAIGN && level.newCampaign &&
	    (!restart || level.newSession) && (g_xpSave.integer & XPSAVE_RESETCAMPAIGN)) {
		if (xmod::g_database && xmod::g_database->resetAllXp()) {
			// Returning players can also restore XP from their engine slot.
			for (int slot = 0; slot < MAX_CLIENTS; ++slot) {
				trap_Cvar_Set(va("sessionstats%d", slot), "");
			}
			G_LogPrintf("Campaign: reset saved XP at the start of a new campaign\n");
		} else {
			G_LogPrintf("Campaign: could not reset saved XP at campaign start\n");
		}
	}
    G_InitMapRecords();
    mapvote::init();
    G_UpdateTDMInfo(true);
    G_UpdateDMInfo(true);
    antirush::init();

	// Clear NCS dirty flags from init-time model/sound/shader registration.
	// Each connecting client receives full NCS data via deferred G_ProcessPendingCommands.
	// Without this, G_ProcessPendingCommands in the first G_RunFrame would re-send all
	// init-time NCS entries to all clients that connected during this init cycle.
	memset( level.ncsDirty, 0, sizeof(level.ncsDirty) );

	// Delay deferred sends for a few frames after init.
	// During map_restart, clients are loading the map and can't process server commands.
	// The ET engine buffers up to 128 reliable commands per client. If we start sending
	// deferred XCS/NCS immediately while init broadcasts (configstrings, "entered the game")
	// are still unacknowledged, we overflow the buffer. Wait for clients to finish loading
	// and acknowledge existing commands before starting deferred sends.
	level.deferredSendDelay = 20;	// ~1 second at 20fps
}



/*
=================
G_ShutdownGame
=================
*/
void G_ShutdownGame( int restart ) {

    antirush::shutdown();

	// Arnout: gametype latching
	if	( 
		( ( G_IsSingleObjectiveMap() || g_gametype.integer == GT_WOLF_CAMPAIGN ) && (g_entities[ENTITYNUM_WORLD].r.worldflags & NO_GT_WOLF)) ||
		(g_gametype.integer == GT_WOLF_STOPWATCH && (g_entities[ENTITYNUM_WORLD].r.worldflags & NO_STOPWATCH)) ||
		(g_gametype.integer == GT_WOLF_LMS && (g_entities[ENTITYNUM_WORLD].r.worldflags & NO_LMS))		
		) {

		if ( !(g_entities[ENTITYNUM_WORLD].r.worldflags & NO_GT_WOLF) )
			trap_Cvar_Set( "g_gametype", va("%i", GT_WOLF) );
		else
			trap_Cvar_Set( "g_gametype", va("%i", GT_WOLF_LMS) );

		trap_Cvar_Update( &g_gametype );
	}

	G_Printf ("==== ShutdownGame ====\n");

	// Call Lua et_ShutdownGame callback
	G_LuaHook_ShutdownGame(restart);

	// Shutdown Lua
	G_LuaShutdown();

    jxac::Server::shutdown();
    vpnblocker::shutdown();

    G_FlushPlayerProfiles(true);
    G_SaveMapRecords(qfalse);

    // Clear custom commands before further shutdown
    customCommandDB.clear();

    // Free any ghosts that still may be alive.
    AbstractHitModel::ghostCleanup();

	G_DebugCloseSkillLog();

	if ( level.logFile ) {
		G_LogPrintf("ShutdownGame:\n" );
		G_LogPrintf("------------------------------------------------------------\n" );
		trap_FS_FCloseFile( level.logFile );
		level.logFile = 0;
	}

	// write all the client session data so we can get it back
	G_WriteSessionData( (qboolean)restart );
	// Authentication snapshots and the final XP backup need live sessions/SQLite.
	xmod::shutdownXmod();

    for (int i = 0; i < MAX_CLIENTS; i++) {
		g_clientObjects[i].shutdown();
    }

    for (int i = 0; i < MAX_GENTITIES; i++) {
        g_entityObjects[i].shutdown();
    }

	// zinx - realistic hitboxes
	mdx_cleanup();
	trap_Cvar_Set("g_paused", "0");

	levelDB.save();
    // userDB.purge();  // Disabled: Using xmod SQLite database instead of legacy user.db
	// userDB.save();   // Disabled: Using xmod SQLite database instead of legacy user.db
    mapDB.save();

    // Close GeoIP database
    GeoIP_close();

    molotov::shutdown();
    process.shutdown();

    if (cvars::g_shutdownExit.ivalue)
        exit( cvars::g_shutdownExit.ivalue );
}



//===================================================================

#ifndef GAME_HARD_LINKED
// this is only here so the functions in q_shared.c and bg_*.c can link

void QDECL Com_Error ( int level, const char *error, ... ) {
	va_list		argptr;
	char		text[1024];

	va_start (argptr, error);
	Q_vsnprintf (text, sizeof(text), error, argptr);
	va_end (argptr);

	G_Error( "%s", text);
}
//bani
void QDECL Com_Error( int level, const char *error, ... )_attribute((format(printf,2,3)));

void QDECL Com_Printf( const char *msg, ... ) {
	va_list		argptr;
	char		text[1024];

	va_start (argptr, msg);
	Q_vsnprintf (text, sizeof(text), msg, argptr);
	va_end (argptr);

	G_Printf ("%s", text);
}
//bani  
void QDECL Com_Printf( const char *msg, ... )_attribute((format(printf,1,2)));

#endif

/*
========================================================================

PLAYER COUNTING / SCORE SORTING

========================================================================
*/

/*
=============
SortRanks

=============
*/
int QDECL SortRanks( const void *a, const void *b ) {
	gclient_t	*ca, *cb;

	ca = &level.clients[*(int *)a];
	cb = &level.clients[*(int *)b];

	// sort special clients last
	if ( /*ca->sess.spectatorState == SPECTATOR_SCOREBOARD ||*/ ca->sess.spectatorClient < 0 ) {
		return 1;
	}
	if ( /*cb->sess.spectatorState == SPECTATOR_SCOREBOARD ||*/ cb->sess.spectatorClient < 0  ) {
		return -1;
	}

	// then connecting clients
	if ( ca->pers.connected == CON_CONNECTING ) {
		return 1;
	}
	if ( cb->pers.connected == CON_CONNECTING ) {
		return -1;
	}


	// then spectators
	if ( ca->sess.sessionTeam == TEAM_SPECTATOR && cb->sess.sessionTeam == TEAM_SPECTATOR ) {
		if ( ca->sess.spectatorTime < cb->sess.spectatorTime ) {
			return -1;
		}
		if ( ca->sess.spectatorTime > cb->sess.spectatorTime ) {
			return 1;
		}
		return 0;
	}
	if ( ca->sess.sessionTeam == TEAM_SPECTATOR ) {
		return 1;
	}
	if ( cb->sess.sessionTeam == TEAM_SPECTATOR ) {
		return -1;
	}

	if (g_gametype.integer == GT_WOLF_DM) {
		if (ca->pers.dmFrags != cb->pers.dmFrags)
			return ca->pers.dmFrags > cb->pers.dmFrags ? -1 : 1;
		return *(const int *)a - *(const int *)b;
	}
	if( g_gametype.integer == GT_WOLF_LMS ) {
		// then sort by score
		if ( ca->ps.persistant[PERS_SCORE]
			> cb->ps.persistant[PERS_SCORE] ) {
			return -1;
		}
		if ( ca->ps.persistant[PERS_SCORE]
			< cb->ps.persistant[PERS_SCORE] ) {
			return 1;
		}
	} else {
		const int totalXP[2] = { G_TotalSkillXP(ca), G_TotalSkillXP(cb) };

		// then sort by xp
		if ( totalXP[0] > totalXP[1] ) {
			return -1;
		}
		if ( totalXP[0] < totalXP[1] ) {
			return 1;
		}
	}
	return 0;
}

//bani - #184
//(relatively) sane replacement for OSP's Players_Axis/Players_Allies
void etpro_PlayerInfo( void ) {
	//128 bits
	char playerinfo[MAX_CLIENTS + 1];
	gentity_t *e;
	team_t playerteam;
	int i;
	int lastclient;

	memset( playerinfo, 0, sizeof( playerinfo ) );

	lastclient = -1;
	e = &g_entities[0];
	for ( i = 0; i < MAX_CLIENTS; i++, e++ ) {
		if( e->client == NULL || e->client->pers.connected == CON_DISCONNECTED ) {
			playerinfo[i] = '-';
			continue;
		}

		//keep track of highest connected/connecting client
		lastclient = i;

		if( e->inuse == qfalse ) {
			playerteam = TEAM_FREE;
		} else {
			playerteam = e->client->sess.sessionTeam;
		}
		playerinfo[i] = (char)'0' + playerteam;
	}
	//terminate the string, if we have any non-0 clients
	if( lastclient != -1 ) {
		playerinfo[lastclient+1] = (char)0;
	} else {
		playerinfo[0] = (char)0;
	}

	trap_Cvar_Set( "P", playerinfo );
}

/*
============
CalculateRanks

Recalculates the score ranks of all players
This will be called on every client connect, begin, disconnect, death,
and team change.
============
*/
void CalculateRanks( void ) {
	int		i;
//	int		rank;
//	int		score;
//	int		newScore;
	char	teaminfo[TEAM_NUM_TEAMS][256];	// OSP

	level.follow1 = -1;
	level.follow2 = -1;
	level.numConnectedClients = 0;
	level.numNonSpectatorClients = 0;
	level.numPlayingClients = 0;
	level.voteInfo.numVotingClients = 0;		// don't count bots

	level.numFinalDead[0] = 0;		// NERVE - SMF
	level.numFinalDead[1] = 0;		// NERVE - SMF

	level.voteInfo.numVotingTeamClients[ 0 ] = 0;
	level.voteInfo.numVotingTeamClients[ 1 ] = 0;

	for ( i = 0; i < TEAM_NUM_TEAMS; i++ ) {
		if( i < 2 ) {
			level.numTeamClients[i] = 0;
		}
		teaminfo[i][0] = 0;			// OSP
	}

	for ( i = 0 ; i < level.maxclients ; i++ ) {
		if ( level.clients[i].pers.connected != CON_DISCONNECTED ) {
			int team = level.clients[i].sess.sessionTeam;

			level.sortedClients[level.numConnectedClients] = i;
			level.numConnectedClients++;

			if ( team != TEAM_SPECTATOR ) {
				level.numNonSpectatorClients++;
			
				// OSP
				Q_strcat(teaminfo[team], sizeof(teaminfo[team])-1, va("%d ", level.numConnectedClients));
			
				// decide if this should be auto-followed
				if ( level.clients[i].pers.connected == CON_CONNECTED ) {
					int teamIndex = level.clients[i].sess.sessionTeam == TEAM_AXIS ? 0 : 1;
					level.numPlayingClients++;
					if ( !(g_entities[i].r.svFlags & SVF_BOT) ) {
						level.voteInfo.numVotingClients++;
					}

					if( level.clients[i].sess.sessionTeam == TEAM_AXIS ||
						level.clients[i].sess.sessionTeam == TEAM_ALLIES ) {
						if( g_gametype.integer == GT_WOLF_LMS ) {
							if( g_entities[i].health <= 0 || level.clients[i].ps.pm_flags & PMF_LIMBO ) {
								level.numFinalDead[teamIndex]++;
							}
						} else {
							if( level.clients[i].ps.persistant[PERS_RESPAWNS_LEFT] == 0 && g_entities[i].health <= 0 ) {
								level.numFinalDead[teamIndex]++;
							}
						}

						level.numTeamClients[teamIndex]++;
						if ( !(g_entities[i].r.svFlags & SVF_BOT) ) {
							level.voteInfo.numVotingTeamClients[ teamIndex ]++;
						}
					}

					if ( level.follow1 == -1 ) {
						level.follow1 = i;
					} else if ( level.follow2 == -1 ) {
						level.follow2 = i;
					}
				}
			}
		}
	}

	// OSP
	for(i=0; i<TEAM_NUM_TEAMS; i++) {
		if(0 == teaminfo[i][0]) Q_strncpyz(teaminfo[i], "(None)", sizeof(teaminfo[i]));
	}

	qsort( level.sortedClients, level.numConnectedClients, 
		sizeof(level.sortedClients[0]), SortRanks );

	// set the CS_SCORES1/2 configstrings, which will be visible to everyone
//	trap_SetConfigstring( CS_SCORES1, va("%i", level.teamScores[TEAM_AXIS] ) );
//	trap_SetConfigstring( CS_SCORES2, va("%i", level.teamScores[TEAM_ALLIES] ) );

	trap_SetConfigstring( CS_FIRSTBLOOD, va("%i", level.firstbloodTeam ) );
	trap_SetConfigstring( CS_ROUNDSCORES1, va("%i", g_axiswins.integer ) );
	trap_SetConfigstring( CS_ROUNDSCORES2, va("%i", g_alliedwins.integer ) );

	//bani - #184
	etpro_PlayerInfo();

	// if we are at the intermission, send the new info to everyone
	if( cvars::gameState.ivalue == GS_INTERMISSION ) {
		SendScoreboardMessageToAllClients();
	} else if (g_gametype.integer != GT_WOLF_TDM && g_gametype.integer != GT_WOLF_DM) {
		// Frag modes resolve after all death, XP and objective callbacks for this frame.
		// see if it is time to end the level
		CheckExitRules();
	}
}


/*
========================================================================

MAP CHANGING

========================================================================
*/

/*
========================
SendScoreboardMessageToAllClients

Do this at BeginIntermission time and whenever ranks are recalculated
due to enters/exits/forced team changes
========================
*/
void SendScoreboardMessageToAllClients( void ) {
	int		i;

	for(i=0; i<level.numConnectedClients; i++) {
		if(level.clients[level.sortedClients[i]].pers.connected == CON_CONNECTED) {
			level.clients[level.sortedClients[i]].wantsscore = qtrue;
//			G_SendScore(g_entities + level.sortedClients[i]);
		}
	}
}

/*
========================
MoveClientToIntermission

When the intermission starts, this will be called for all players.
If a new client connects, this will be called after the spawn function.
========================
*/
void MoveClientToIntermission( gentity_t *ent ) {
//	float			timeLived;

	// take out of follow mode if needed
	if ( ent->client->sess.spectatorState == SPECTATOR_FOLLOW ) {
		StopFollowing( ent );
	}

	/*if ( ent->client->sess.sessionTeam == TEAM_AXIS || ent->client->sess.sessionTeam == TEAM_ALLIES ) {
		timeLived = (level.time - ent->client->pers.lastSpawnTime) * 0.001f;
	
		G_AddExperience( ent, min((timeLived * timeLived) * 0.00005f, 5) );
	}*/

	// move to the spot
	VectorCopy( level.intermission_origin, ent->s.origin );
	VectorCopy( level.intermission_origin, ent->client->ps.origin );
	VectorCopy (level.intermission_angle, ent->client->ps.viewangles);
	ent->client->ps.pm_type = PM_INTERMISSION;

	// clean up powerup info
	// memset( ent->client->ps.powerups, 0, sizeof(ent->client->ps.powerups) );

	// Clear limbo and follow flags to prevent camera issues during intermission
	// Players who died before intermission have both PMF_LIMBO and PMF_FOLLOW set
	// These must be cleared to ensure proper camera positioning at end of map
	ent->client->ps.pm_flags &= ~PMF_LIMBO;
	ent->client->ps.pm_flags &= ~PMF_FOLLOW;

	ent->client->ps.eFlags = 0;
	ent->s.eFlags = 0;
	ent->s.eType = ET_GENERAL;
	ent->s.modelindex = 0;
	ent->s.loopSound = 0;
	ent->s.event = 0;
	ent->s.events[0] = ent->s.events[1] = ent->s.events[2] = ent->s.events[3] = 0;		// DHM - Nerve
	ent->r.contents = 0;
	
	// Clear limbo camera portal positioning flags and origin2
	// Without this, players in limbo remain stuck viewing limbo camera during intermission
	ent->r.svFlags &= ~(SVF_SELF_PORTAL | SVF_SELF_PORTAL_EXCLUSIVE);
	VectorClear( ent->s.origin2 );
}

/*
==================
FindIntermissionPoint

This is also used for spectator spawns
==================
*/
void FindIntermissionPoint( void ) {
	gentity_t	*ent = NULL, *target;
	vec3_t		dir;
	char		cs[MAX_STRING_CHARS];		// DHM - Nerve
	char		*buf;						// DHM - Nerve
	int			winner;						// DHM - Nerve

	// NERVE - SMF - if the match hasn't ended yet, and we're just a spectator
	if( !level.intermissiontime ) {
		// try to find the intermission spawnpoint with no team flags set
		ent = G_Find( NULL, FOFS(classname), "info_player_intermission" );

		for( ; ent; ent = G_Find (ent, FOFS(classname), "info_player_intermission") ) {
			if( !ent->spawnflags )
				break;
		}
	}

	trap_GetConfigstring( CS_MULTI_MAPWINNER, cs, sizeof(cs) );
	buf = Info_ValueForKey( cs, "winner" );
	winner = atoi( buf );

	// Change from scripting value for winner (0==AXIS, 1==ALLIES) to spawnflag value
	if( winner == 0 ) {
		winner = TEAM_AXIS;
	} else {
		winner = TEAM_ALLIES;
	}


	if( !ent ) {
		ent = G_Find( NULL, FOFS(classname), "info_player_intermission" );
		while( ent ) {
			if( ent->spawnflags & winner ) {
				break;
			}

			ent = G_Find( ent, FOFS(classname), "info_player_intermission" );
		}
	}

	if( !ent ) {	// the map creator forgot to put in an intermission point...
		SelectSpawnPoint ( vec3_origin, level.intermission_origin, level.intermission_angle );
	} else {
		VectorCopy( ent->s.origin, level.intermission_origin );
		VectorCopy( ent->s.angles, level.intermission_angle );
		// if it has a target, look towards it
		if ( ent->target ) {
			target = G_PickTarget( ent->target );
			if ( target ) {
				VectorSubtract( target->s.origin, level.intermission_origin, dir );
				vectoangles( dir, level.intermission_angle );
			}
		}
	}

}

/*
==================
BeginIntermission
==================
*/
void BeginIntermission( void ) {
	int			i;
	gentity_t	*client;

	if( cvars::gameState.ivalue == GS_INTERMISSION ) {
		return;		// already active
	}

	// Jaybird - Custom intermission time
	if (g_intermissionTime.integer >= 0) {
		level.intermissiontime = level.time - ((60 * 1000) - (g_intermissionTime.integer * 1000));
	}
	else {
		level.intermissiontime = level.time;
	}

	trap_SetConfigstring( CS_INTERMISSION_START_TIME, va( "%i", level.intermissiontime ) );
    cvars::gameState.set( GS_INTERMISSION );
    mapvote::begin();

	FindIntermissionPoint();

	// move all clients to the intermission point
	for (i=0 ; i< level.maxclients ; i++) {
		client = g_entities + i;
		if (!client->inuse)
			continue;
		MoveClientToIntermission( client );
	}

	// send the current scoring to all clients
	SendScoreboardMessageToAllClients();

	// Display some final statistics
	G_BinocWar( qtrue );		// Binocular War
	G_DisplayLastKill();		// Last kill of the map
	G_LSFinalizeMap();			// Killing spree record
}


/*
=============
ExitLevel

When the intermission has been exited, the server is either killed
or moved to a new level based on the "nextmap" cvar 

=============
*/
void ExitLevel (void) {
	int		i;
	gclient_t *cl;

	if( g_gametype.integer == GT_WOLF_CAMPAIGN ) {
		g_campaignInfo_t *campaign = &g_campaigns[level.currentCampaign];

		if( campaign->current + 1 < campaign->mapCount ) {
			trap_Cvar_Set( "g_currentCampaignMap", va( "%i", campaign->current + 1 ) );
#if 0
			if( g_developer.integer )
				trap_SendConsoleCommand( EXEC_APPEND, va( "devmap %s\n", campaign->mapnames[campaign->current + 1] ) );
			else
#endif
				trap_SendConsoleCommand( EXEC_APPEND, va( "map %s\n", campaign->mapnames[campaign->current + 1] ) );
		} else {
			char s[MAX_STRING_CHARS];
			trap_Cvar_VariableStringBuffer( "nextcampaign", s, sizeof(s) );

			if( *s ) {
				trap_SendConsoleCommand( EXEC_APPEND, "vstr nextcampaign\n" );
			} else {
				// restart the campaign
				trap_Cvar_Set( "g_currentCampaignMap", "0" );
#if 0
				if( g_developer.integer )
					trap_SendConsoleCommand( EXEC_APPEND, va( "devmap %s\n", campaign->mapnames[0] ) );
				else
#endif
					trap_SendConsoleCommand( EXEC_APPEND, va( "map %s\n", campaign->mapnames[0] ) );
			}

			// FIXME: do we want to do something else here?
			//trap_SendConsoleCommand( EXEC_APPEND, "vstr nextmap\n" );
		}
	} else if( g_gametype.integer == GT_WOLF_LMS ) {
		if( level.lmsDoNextMap ) {
			trap_SendConsoleCommand( EXEC_APPEND, "vstr nextmap\n" );
		} else {
			trap_SendConsoleCommand( EXEC_APPEND, "map_restart 0\n" );
		}
	} else if (!mapvote::queueNextMap()) {
		trap_SendConsoleCommand( EXEC_APPEND, "vstr nextmap\n" );
	}
	level.changemap = NULL;
	level.intermissiontime = 0;

	// reset all the scores so we don't enter the intermission again
	level.teamScores[TEAM_AXIS] = 0;
	level.teamScores[TEAM_ALLIES] = 0;
	if( g_gametype.integer != GT_WOLF_CAMPAIGN ) {
		for ( i=0 ; i< g_maxclients.integer ; i++ ) {
			cl = level.clients + i;
			if ( cl->pers.connected != CON_CONNECTED ) {
				continue;
			}
			cl->ps.persistant[PERS_SCORE] = 0;
		}
	}

	// we need to do this here before chaning to CON_CONNECTING
	G_WriteSessionData( qfalse );

	// change all client states to connecting, so the early players into the
	// next level will know the others aren't done reconnecting
	for (i=0 ; i< g_maxclients.integer ; i++) {

		if ( level.clients[i].pers.connected == CON_CONNECTED ) {
			level.clients[i].pers.connected = CON_CONNECTING;
			trap_UnlinkEntity(&g_entities[i]);
		}
	}

	G_LogPrintf( "ExitLevel: executed\n" );
}

/*
=================
G_LogPrintf

Print to the logfile with a time stamp if it is open
=================
*/
void G_ObjectiveEvent(const char* line) {
    if (g_logOptions.integer & LOGOPTS_OBJECTIVE) G_LogPrintf("%s", line);
    else antirush::observeEvent(line);
}

void QDECL G_LogPrintf( const char *fmt, ... ) {
	va_list		argptr;
	char		string[4096];
	int			min, tens, sec, l;

	sec = level.time / 1000;

	min = sec / 60;
	sec -= min * 60;
	tens = sec / 10;
	sec -= tens * 10;

	// When LOGOPTS_REALTIME is set, prepend real-time timestamp
	if ( g_logOptions.integer & (LOGOPTS_REALTIME | LOGOPTS_REALTIME_LEGACY) ) {
		time_t now = time( NULL );
		struct tm* lt = localtime( &now );
		char stime[32];
		if (!lt || !strftime( stime, sizeof(stime), "%Y-%m-%d %H:%M:%S", lt ))
			Q_strncpyz(stime, "time unavailable", sizeof(stime));
		Com_sprintf( string, sizeof(string), "[%s] %i:%i%i ", stime, min, tens, sec );
	} else {
		Com_sprintf( string, sizeof(string), "%i:%i%i ", min, tens, sec );
	}

	l = strlen( string );

	va_start( argptr, fmt );
	Q_vsnprintf( string + l, sizeof( string ) - l, fmt, argptr );
	va_end( argptr );

	antirush::observeEvent(string + l);
	if ( g_dedicated.integer ) {
		G_Printf( "%s", string + l );
	}

	if ( !level.logFile ) {
		return;
	}

	trap_FS_Write( string, strlen( string ), level.logFile );
}
//bani
void QDECL G_LogPrintf( const char *fmt, ... )_attribute((format(printf,1,2)));

/*
================
LogExit

Append information about this game to the log file
================
*/
void LogExit( const char *string ) {
	int				i;
	gclient_t		*cl;
	char			cs[MAX_STRING_CHARS];

	// NERVE - SMF - do not allow LogExit to be called in non-playing gamestate
	if ( cvars::gameState.ivalue != GS_PLAYING )
		return;

	if (g_gametype.integer == GT_WOLF_DM) {
		if (level.intermissionQueued) return;
		G_PublishDMResult();
	}
	G_LogPrintf( "Exit: %s\n", string );

	level.intermissionQueued = level.time;

	// this will keep the clients from playing any voice sounds
	// that will get cut off when the queued intermission starts
	trap_SetConfigstring( CS_INTERMISSION, "1" );

	for( i = 0; i < level.numConnectedClients; i++ ) {
		int		ping;

		cl = &level.clients[level.sortedClients[i]];

		// rain - #105 - use G_MakeUnready instead
		G_MakeUnready(&g_entities[level.sortedClients[i]]);

		if ( cl->sess.sessionTeam == TEAM_SPECTATOR ) {
			continue;
		}
		if ( cl->pers.connected == CON_CONNECTING ) {
			continue;
		}

		// CHRUKER: b016 - Make sure all the stats are recalculated and accurate
		G_CalcRank( cl );

		ping = cl->ps.ping < 999 ? cl->ps.ping : 999;

		G_LogPrintf( "score: %i  ping: %i  client: %i %s\n", cl->ps.persistant[PERS_SCORE], ping, level.sortedClients[i], cl->pers.netname );
	}

	// CHRUKER: b016 - Moved here because we needed the stats to be up-to-date before sending
	G_LogPrintf( "red:%i blue:%i\n", level.teamScores[TEAM_AXIS], level.teamScores[TEAM_ALLIES] );
	
	// NERVE - SMF - send gameCompleteStatus message to master servers
	trap_SendConsoleCommand( EXEC_APPEND, "gameCompleteStatus\n" ); // b016

	// NERVE - SMF
	if( g_gametype.integer == GT_WOLF_STOPWATCH ) {
		char	cs[MAX_STRING_CHARS];
		int		winner, defender;

		trap_GetConfigstring( CS_MULTI_INFO, cs, sizeof(cs) );
		defender = atoi( Info_ValueForKey( cs, "defender" ) );

		trap_GetConfigstring( CS_MULTI_MAPWINNER, cs, sizeof(cs) );
		winner = atoi( Info_ValueForKey( cs, "winner" ) );

		// NERVE - SMF
		if ( !g_currentRound.integer ) {
			if ( winner == defender ) {
				// if the defenders won, use default timelimit
				char limit[MAX_CVAR_VALUE_STRING];
				trap_Cvar_VariableStringBuffer( "timelimit", limit, sizeof(limit) );
				trap_Cvar_Set( "g_nextTimeLimit", limit );
			}
			else {
				// use remaining time as next timer
				trap_Cvar_Set( "g_nextTimeLimit", va( "%f", (level.timeCurrent - level.startTime) / 60000.f ) );
			}
		}
		else {
			// reset timer
			trap_Cvar_Set( "g_nextTimeLimit", "0" );
		}

		trap_Cvar_Set( "g_currentRound", va( "%i", !g_currentRound.integer ) );

		//bani - #113
		bani_storemapxp();
	}
	// -NERVE - SMF

	else if( g_gametype.integer == GT_WOLF_CAMPAIGN ) {
		char	cs[MAX_STRING_CHARS];
		int		winner;
		int		highestskillpoints, highestskillpointsclient, j, teamNum;
		int highestskillpointsincrease; // CHRUKER: b017 - Preventing medals from being handed out left and right

		trap_GetConfigstring( CS_MULTI_MAPWINNER, cs, sizeof(cs) );
		winner = atoi( Info_ValueForKey( cs, "winner" ) );

		if( winner == 0 ) {
			g_axiswins.integer |= (1 << g_campaigns[level.currentCampaign].current);
			trap_Cvar_Set( "g_axiswins", va( "%i", g_axiswins.integer ) );
			trap_Cvar_Update( &g_axiswins );
		} else if( winner == 1 ) {
			g_alliedwins.integer |= (1 << g_campaigns[level.currentCampaign].current);
			trap_Cvar_Set( "g_alliedwins", va( "%i", g_alliedwins.integer ) );
			trap_Cvar_Update( &g_alliedwins );
		}

		trap_SetConfigstring( CS_ROUNDSCORES1, va("%i", g_axiswins.integer ) );
		trap_SetConfigstring( CS_ROUNDSCORES2, va("%i", g_alliedwins.integer ) );

		//bani - #113
		bani_storemapxp();

		// award medals
		for( teamNum = TEAM_AXIS; teamNum <= TEAM_ALLIES; teamNum++ ) {
			for( i = 0; i < SK_NUM_SKILLS; i++ ) {
				highestskillpoints = 0;
				highestskillpointsincrease = 0; // CHRUKER: b017 - Preventing medals from being handed out left and right
				highestskillpointsclient = -1;
				for( j = 0; j < level.numConnectedClients; j++ ) {
					cl = &level.clients[level.sortedClients[j]];

					if( cl->sess.sessionTeam != teamNum )
						continue;

					// CHRUKER: b017 - Make sure the player got some skills
					if( cl->sess.skill[i] < 1 )
						continue;
					
					// CHRUKER: b017 - Only battlesense and light weapons medals are awarded to the highest score
					// Class medals get awarded to best ones.
					if ( i == SK_BATTLE_SENSE || i == SK_LIGHT_WEAPONS ) {
						if( cl->sess.skillpoints[i] > highestskillpoints ) {
							highestskillpoints = xpScore::bounded(cl->sess.skillpoints[i]);
							highestskillpointsclient = j;
						}
					} else {
						if( (cl->sess.skillpoints[i] - cl->sess.startskillpoints[i]) > highestskillpointsincrease ) {
							highestskillpointsincrease = xpScore::bounded(static_cast<double>(cl->sess.skillpoints[i]) - cl->sess.startskillpoints[i]);
							highestskillpointsclient = j;
						}
					} // b017
				}

				if( highestskillpointsclient >= 0 ) {
					// highestskillpointsclient is the first client that has this highest
					// score. See if there are more clients with this same score. If so,
					// give them medals too
					for( j = highestskillpointsclient; j < level.numConnectedClients; j++ ) {
						cl = &level.clients[level.sortedClients[j]];

						if( cl->sess.sessionTeam != teamNum )
							continue;

						// CHRUKER: b017 - Make sure the player got some skills
						if( cl->sess.skill[i] < 1 )
							continue;
						
						// CHRUKER: b017 - Only battlesense and light weapons medals are awarded to the highest score
						// Class medals get awarded to best ones.
						if ( i == SK_BATTLE_SENSE || i == SK_LIGHT_WEAPONS ) {
							if( cl->sess.skillpoints[i] == highestskillpoints ) {
								cl->sess.medals[i]++;

								ClientUserinfoChanged( level.sortedClients[j] );
							}
						} else {
							if( (cl->sess.skillpoints[i] - cl->sess.startskillpoints[i]) == highestskillpointsincrease ) {
								cl->sess.medals[i]++;
								ClientUserinfoChanged( level.sortedClients[j] );
							}
						} // b017
					}
				}
			}
		}
	} else if( g_gametype.integer == GT_WOLF_LMS ) {
		int		winner;
		int		roundLimit = g_lms_roundlimit.integer < 3 ? 3 : g_lms_roundlimit.integer;
		int		numWinningRounds = (roundLimit / 2) + 1;

		roundLimit -= 1;	// -1 as it starts at 0

		trap_GetConfigstring( CS_MULTI_MAPWINNER, cs, sizeof(cs) );
		winner = atoi( Info_ValueForKey( cs, "winner" ) );

		if( winner == -1 ) {
			// who drew first blood?
			if( level.firstbloodTeam == TEAM_AXIS )
				winner = 0;
			else
				winner = 1;
		}

		if( winner == 0 ) {
			trap_Cvar_Set( "g_axiswins", va( "%i", g_axiswins.integer + 1 ) );
			trap_Cvar_Update( &g_axiswins );
		} else {
			trap_Cvar_Set( "g_alliedwins", va( "%i", g_alliedwins.integer + 1 ) );
			trap_Cvar_Update( &g_alliedwins );
		}

		if( g_currentRound.integer >= roundLimit || g_axiswins.integer == numWinningRounds || g_alliedwins.integer == numWinningRounds ) {
			trap_Cvar_Set( "g_currentRound", "0" );
			if( g_lms_currentMatch.integer + 1 >= g_lms_matchlimit.integer ) {
				trap_Cvar_Set( "g_lms_currentMatch", "0" );
				level.lmsDoNextMap = qtrue;
			} else {
				trap_Cvar_Set( "g_lms_currentMatch", va( "%i", g_lms_currentMatch.integer + 1 ) );
				level.lmsDoNextMap = qfalse;
			}
		} else {
			trap_Cvar_Set( "g_currentRound", va( "%i", g_currentRound.integer + 1 ) );
			trap_Cvar_Update( &g_currentRound );
		}
	} else if( G_IsSingleObjectiveMap() ) {

		//bani - #113
		bani_storemapxp();
	}

	Bot_Util_SendTrigger(NULL, NULL, "Round End.", "roundend");
	G_BuildEndgameStats();
}


/*
=================
CheckIntermissionExit

The level will stay at the intermission for a minimum of 5 seconds
If all players wish to continue, the level will then exit.
If one or more players have not acknowledged the continue, the game will
wait 10 seconds before going on.
=================
*/
void CheckIntermissionExit( void ) {
	static int fActions = 0;
	qboolean exit = qtrue;
	int i;
	// rain - for #105
	gclient_t *cl;
	int ready = 0, notReady = 0;

	// OSP - end-of-level auto-actions
	//		  maybe make the weapon stats dump available to single player?
	if(!(fActions & EOM_WEAPONSTATS) && level.time - level.intermissiontime > 300) {
		G_matchInfoDump(EOM_WEAPONSTATS);
		fActions |= EOM_WEAPONSTATS;
	}
	if(!(fActions & EOM_MATCHINFO) && level.time - level.intermissiontime > 800) {
		G_matchInfoDump(EOM_MATCHINFO);
		fActions |= EOM_MATCHINFO;
	}

	for( i = 0; i < level.numConnectedClients; i++ ) {
		// rain - #105 - spectators and people who are still loading
		// don't have to be ready at the end of the round.
		// additionally, make readypercent apply here.

		cl = level.clients + level.sortedClients[i];

		if ( cl->pers.connected != CON_CONNECTED || cl->sess.sessionTeam == TEAM_SPECTATOR ) {
			continue;
		} else if ( cl->pers.ready || ( g_entities[level.sortedClients[i]].r.svFlags & SVF_BOT ) ) {
			ready++;
		} else {
			notReady++;
		}
	}


	// rain - #105 - use the same code as the beginning of round ready to
	// decide whether enough players are ready to exceed
	// match_readypercent
	// Jaybird - untied match_readypercent in favor of g_intermissionreadypercent
	if( level.ref_allready || ( ( ready + notReady > 0 ) && 100 * ready / ( ready + notReady ) >= g_intermissionReadyPercent.value && mapvote::readyToExit() ) ) {
		level.ref_allready = qfalse;
		exit = qtrue;
	} else {
		exit = qfalse;
	}

	// Gordon: changing this to a minute for now
	if( !exit && (level.time < level.intermissiontime + 60000) ) {
		return;
	}

	ExitLevel();
}

/*
=============
ScoreIsTied
=============
*/
qboolean ScoreIsTied( void ) {
	int		a;
	char	cs[MAX_STRING_CHARS];
	char	*buf;

	// DHM - Nerve :: GT_WOLF checks the current value of
		trap_GetConfigstring( CS_MULTI_MAPWINNER, cs, sizeof(cs) );

		buf = Info_ValueForKey( cs, "winner" );
		a = atoi( buf );

		return (a == -1) ? qtrue : qfalse;
}

qboolean G_ScriptAction_SetWinner( gentity_t *ent, char *params );

/*
=================
CheckExitRules

There will be a delay between the time the exit is qualified for
and the time everyone is moved to the intermission spot, so you
can see the last frag.
=================
*/
void CheckExitRules( void ) {
	char	cs[MAX_STRING_CHARS];

	// if at the intermission, wait for all non-bots to
	// signal ready, then go to next level
	if( cvars::gameState.ivalue == GS_INTERMISSION ) {
		CheckIntermissionExit ();
		return;
	}

	if ( level.intermissionQueued ) {
		level.intermissionQueued = 0;
		BeginIntermission();
		return;
	}

	if (g_gametype.integer == GT_WOLF_TDM) {
		if (cvars::gameState.ivalue != GS_PLAYING) return;
		const int limit = g_TDMScore.integer;
		if (limit > 0 && (level.teamScores[TEAM_AXIS] >= limit || level.teamScores[TEAM_ALLIES] >= limit))
			G_EndTDMRound("TDM score limit.");
		else if ((g_TDMOptions.integer & 16) && g_timelimit.value > 0 && !level.warmupEndTime &&
		         level.timeCurrent - level.startTime >= g_timelimit.value * 60000.f)
			G_EndTDMRound("TDM timelimit.");
		return;
	}

	if (g_gametype.integer == GT_WOLF_DM) {
		G_CheckDMEnd();
		return;
	}
	if ( g_timelimit.value && !level.warmupEndTime ) {
		// OSP
		if((level.timeCurrent - level.startTime) >= (g_timelimit.value * 60000)) {
		// OSP

			// Check who has the most players alive
			if( g_gametype.integer == GT_WOLF_LMS ) {
				int axisSurvivors, alliedSurvivors;

				axisSurvivors = level.numTeamClients[0] - level.numFinalDead[0];
				alliedSurvivors = level.numTeamClients[1] - level.numFinalDead[1];

				//bani - if team was eliminated < 3 sec before round end, we _properly_ end it here
				if( level.teamEliminateTime ) {
					LogExit( va( "%s team eliminated.", level.lmsWinningTeam == TEAM_ALLIES ? "Axis" : "Allied" ) );
				}

				if( axisSurvivors == alliedSurvivors ) {
					// First blood wins
					if( level.firstbloodTeam == TEAM_AXIS ) {
						trap_GetConfigstring( CS_MULTI_MAPWINNER, cs, sizeof(cs) );
						Info_SetValueForKey( cs, "winner", "0" );
						trap_SetConfigstring( CS_MULTI_MAPWINNER, cs );
						LogExit( "Axis team wins by drawing First Blood." );
						trap_SendServerCommand( -1, "print \"Axis team wins by drawing First Blood.\n\"");
					} else if( level.firstbloodTeam == TEAM_ALLIES ) {
						trap_GetConfigstring( CS_MULTI_MAPWINNER, cs, sizeof(cs) );
						Info_SetValueForKey( cs, "winner", "1" );
						trap_SetConfigstring( CS_MULTI_MAPWINNER, cs );
						LogExit( "Allied team wins by drawing First Blood." );
						trap_SendServerCommand( -1, "print \"Allied team wins by drawing First Blood.\n\"");
					} else {
						// no winner yet - sudden death!
						return;
					}
				} else if( axisSurvivors > alliedSurvivors ) {
					trap_GetConfigstring( CS_MULTI_MAPWINNER, cs, sizeof(cs) );
					Info_SetValueForKey( cs, "winner", "0" );
					trap_SetConfigstring( CS_MULTI_MAPWINNER, cs );
					LogExit( "Axis team has the most survivors." );
					trap_SendServerCommand( -1, "print \"Axis team has the most survivors.\n\"");
					return;
				} else {
					trap_GetConfigstring( CS_MULTI_MAPWINNER, cs, sizeof(cs) );
					Info_SetValueForKey( cs, "winner", "1" );
					trap_SetConfigstring( CS_MULTI_MAPWINNER, cs );
					LogExit( "Allied team has the most survivors." );
					trap_SendServerCommand( -1, "print \"Allied team has the most survivors.\n\"");
					return;
				}
			} else {
				// check for sudden death 
				if ( ScoreIsTied() ) {
					// score is tied, so don't end the game
					return;
				}
			}

			if ( level.gameManager ) {
				G_Script_ScriptEvent( level.gameManager, "trigger", "timelimit_hit" );
			}

			// NERVE - SMF - do not allow LogExit to be called in non-playing gamestate
			// - This already happens in LogExit, but we need it for the print command
			if ( cvars::gameState.ivalue != GS_PLAYING )
				return;

			trap_SendServerCommand( -1, "print \"Timelimit hit.\n\"");
			LogExit( "Timelimit hit." );

			return;
		}
	}

	//bani - #444
	//i dont really get the point of the delay anyway, why not end it immediately like maxlives games?
	if( g_gametype.integer == GT_WOLF_LMS ) {
		if( !level.teamEliminateTime ) {
			if( level.numFinalDead[0] >= level.numTeamClients[0] && level.numTeamClients[0] > 0 ) {
				level.teamEliminateTime = level.time;
				level.lmsWinningTeam = TEAM_ALLIES;
				trap_GetConfigstring( CS_MULTI_MAPWINNER, cs, sizeof( cs ) );
				Info_SetValueForKey( cs, "winner", "1" );
				trap_SetConfigstring( CS_MULTI_MAPWINNER, cs );
			} else if( level.numFinalDead[1] >= level.numTeamClients[1] && level.numTeamClients[1] > 0 ) {
				level.teamEliminateTime = level.time;
				level.lmsWinningTeam = TEAM_AXIS;
				trap_GetConfigstring( CS_MULTI_MAPWINNER, cs, sizeof( cs ) );
				Info_SetValueForKey( cs, "winner", "0" );
				trap_SetConfigstring( CS_MULTI_MAPWINNER, cs );
			}
		} else if( level.teamEliminateTime + 3000 < level.time ) {
			LogExit( va( "%s team eliminated.", level.lmsWinningTeam == TEAM_ALLIES ? "Axis" : "Allied" ) );
		}
		return;
	}

	if ( level.numPlayingClients < 2 ) {
		return;
	}

	if( g_gametype.integer != GT_WOLF_LMS ) {
		if( g_maxlives.integer > 0 || g_axismaxlives.integer > 0 || g_alliedmaxlives.integer > 0 ) {
			if ( level.numFinalDead[0] >= level.numTeamClients[0] && level.numTeamClients[0] > 0 ) {
				trap_GetConfigstring( CS_MULTI_MAPWINNER, cs, sizeof(cs) );
				Info_SetValueForKey( cs, "winner", "1" );
				trap_SetConfigstring( CS_MULTI_MAPWINNER, cs );
				LogExit( "Axis team eliminated." );
			}
			else if ( level.numFinalDead[1] >= level.numTeamClients[1] && level.numTeamClients[1] > 0 ) {
				trap_GetConfigstring( CS_MULTI_MAPWINNER, cs, sizeof(cs) );
				Info_SetValueForKey( cs, "winner", "0" );
				trap_SetConfigstring( CS_MULTI_MAPWINNER, cs );
				LogExit( "Allied team eliminated." );
			}
		}
	}
}



/*
========================================================================

FUNCTIONS CALLED EVERY FRAME

========================================================================
*/

int G_WarmupSeconds(void) {
    return cvars::g_warmup.ivalue < 10 ? 10 : cvars::g_warmup.ivalue;
}

void CheckWolfMP() {
    if(g_gametype.integer >= GT_WOLF) {
        if(cvars::gameState.ivalue == GS_PLAYING || cvars::gameState.ivalue == GS_INTERMISSION) {
            if(level.intermissiontime && cvars::gameState.ivalue != GS_INTERMISSION)
                cvars::gameState.set( GS_INTERMISSION );
            return;
        }

        // The engine runs GAME_INIT_FRAMES and a final frame for reconnecting
        // clients inside one restart. Start timing only after those frames.
        if (level.time - level.startTime <= FRAMETIME * GAME_INIT_FRAMES) return;

        // g_doWarmup controls readiness only, never the countdown duration.
        if(cvars::gameState.ivalue == GS_WARMUP) {
            if(!g_doWarmup.integer ||
              (level.numPlayingClients >= match_minplayers.integer &&
               level.lastRestartTime + 1000 < level.time && G_readyMatchState()))
            {
                cvars::gameState.set( GS_WARMUP_COUNTDOWN );
            }
        }

        if (cvars::gameState.ivalue != GS_WARMUP_COUNTDOWN) return;

        // Initial countdown and live edits share one deadline. While waiting
        // for Ready, changing g_warmup must not publish a start time.
        if (!level.warmupEndTime || level.warmupModificationCount != cvars::g_warmup.modificationCount) {
            level.warmupModificationCount = cvars::g_warmup.modificationCount;
            const int64_t end = level.time + G_WarmupSeconds() * 1000LL;
            level.warmupEndTime = end > INT_MAX ? INT_MAX : static_cast<int>(end);
            trap_SetConfigstring(CS_WARMUP, va("%i", level.warmupEndTime));
        }

        if (level.time >= level.warmupEndTime && level.time >= level.nextWarmupRestartTime) {
            // A successful restart clears level. If a command is ignored, keep
            // simulating and retry at most once per second while still counting down.
            level.nextWarmupRestartTime = level.time + 1000;
            trap_Cvar_Set( "g_restarted", "1" );
            trap_SendConsoleCommand( EXEC_APPEND, "map_restart 0\n" );
        }
    }
}

/*
==================
CheckVote
==================
*/
void CheckVote( void ) {
	if(!level.voteInfo.voteTime || level.voteInfo.vote_fn == NULL || level.time - level.voteInfo.voteTime < 1000) return;

	const bool surrender = level.voteInfo.vote_fn == G_Surrender_v;
	const int teamVoters = surrender ? G_SurrenderElectorate() : 0;
	if (surrender && !teamVoters) {
		AP("cpm \"Surrender vote cancelled: no eligible team members remain.\n\"");
		G_LogPrintf("Vote Cancelled: %s (empty team)\n", level.voteInfo.voteString);
	} else if(level.time - level.voteInfo.voteTime >= VOTE_TIME) {
		if( vote_voteBased.integer ) {
			// Voting percentage based
			int total;
			int pcnt = (level.voteInfo.vote_fn == G_StartMatch_v) ? 75 : vote_percent.integer;
            int voted = level.voteInfo.voteYes + level.voteInfo.voteNo;

			// Bounds check it
			if( pcnt > 99 )
				pcnt = 99;
			if( pcnt < 1 )
				pcnt = 1;

			if (surrender) {
				total = teamVoters;
			} else if( level.voteInfo.vote_fn == G_Kick_v ) {
				gentity_t* other = &g_entities[ atoi( level.voteInfo.vote_value ) ];
				if( !other->client || other->client->sess.sessionTeam == TEAM_SPECTATOR ) {
					total = level.voteInfo.numVotingClients;
				} else {
					total = level.voteInfo.numVotingTeamClients[ other->client->sess.sessionTeam == TEAM_AXIS ? 0 : 1 ];
				}
			} else {
				total = level.voteInfo.numVotingClients;
			}

			const bool quorum = surrender ? 100LL * voted >= static_cast<long long>(vote_minPercent.integer) * total :
				voted >= vote_minPercent.integer * total / 100;
			if (quorum && level.voteInfo.voteYes > pcnt * voted / 100) {
				// Do the action
				AP("cpm \"^5Vote passed!\n\"");
				G_LogPrintf("Vote Passed: %s\n", level.voteInfo.voteString);
				level.voteInfo.vote_fn(NULL, 0, NULL, NULL, qfalse);
			} else {
				// Vote failed
				AP(va("cpm \"^2Vote FAILED! ^3(%s)\n\"", level.voteInfo.voteString));
				G_LogPrintf("Vote Failed: %s\n", level.voteInfo.voteString);
			}
		} else {
			AP(va("cpm \"^2Vote FAILED! ^3(%s)\n\"", level.voteInfo.voteString));
			G_LogPrintf("Vote Failed: %s\n", level.voteInfo.voteString);
		}
	} else if( !vote_voteBased.integer ) {
		int pcnt = (level.voteInfo.vote_fn == G_StartMatch_v) ? 75 : vote_percent.integer;
		int total;

		if( pcnt > 99 ) {
			pcnt = 99;
		}
		if( pcnt < 1 ) {
			pcnt = 1;
		}

		if (surrender) {
			total = teamVoters;
		} else if( level.voteInfo.vote_fn == G_Kick_v ) {
			gentity_t* other = &g_entities[ atoi( level.voteInfo.vote_value ) ];
			if( !other->client || other->client->sess.sessionTeam == TEAM_SPECTATOR ) {
				total = level.voteInfo.numVotingClients;
			} else {
				total = level.voteInfo.numVotingTeamClients[ other->client->sess.sessionTeam == TEAM_AXIS ? 0 : 1 ];
			}
		} else {
			total = level.voteInfo.numVotingClients;
		}

		if( level.voteInfo.voteYes > pcnt*total/100 ) {
			// execute the command, then remove the vote
			if(level.voteInfo.voteYes > total + 1) {
				// Don't announce some votes, as in comp mode, it is generally a ref
				// who is policing people who shouldn't be joining and players don't want
				// this sort of spam in the console
				if(level.voteInfo.vote_fn != G_Kick_v) {
					AP(va("cpm \"^5Referee changed setting! ^7(%s)\n\"", level.voteInfo.voteString));
				}
				G_LogPrintf("Referee Setting: %s\n", level.voteInfo.voteString);
			} else {
				AP("cpm \"^5Vote passed!\n\"");
				G_LogPrintf("Vote Passed: %s\n", level.voteInfo.voteString);
			}

			// Perform the passed vote
			level.voteInfo.vote_fn(NULL, 0, NULL, NULL, qfalse);

		} else if (surrender ? (total - level.voteInfo.voteNo <= pcnt * total / 100) :
			(level.voteInfo.voteNo && level.voteInfo.voteNo >= (100-pcnt)*total/100)) {
			// same behavior as a no response vote
			AP(va("cpm \"^2Vote FAILED! ^3(%s)\n\"", level.voteInfo.voteString));
			G_LogPrintf("Vote Failed: %s\n", level.voteInfo.voteString);
		} else {
			// still waiting for a majority
			return;
		}
	}
	else {
		return;
	}

	level.voteInfo.voteTime = 0;
	trap_SetConfigstring(CS_VOTE_TIME, "");
}

bool G_TeamBalanceEnabled() {
	if (g_gametype.integer == GT_WOLF_DM) return false;
	return (g_gametype.integer == GT_WOLF_LMS ? g_lms_teamForceBalance.integer : g_teamForceBalance.integer) != 0;
}

/*
==================
CheckCvars
==================
*/
void CheckCvars( void ) {
	static int g_password_lastMod = -1;
	static bool warnedDebugPassword = false;
	// ET Legacy prints raw userinfo before dispatching it to the game DLL.
	const bool debugPassword = g_developer.integer &&
		((*g_password.string && Q_stricmp(g_password.string, "none")) || *sv_privatepassword.string);
	if (debugPassword && !warnedDebugPassword) {
		G_Printf("WARNING: Engine debug logs can expose join or private slot passwords. Use developer 0 on live servers.\n");
	}
	warnedDebugPassword = debugPassword;


    if ( g_password.modificationCount != g_password_lastMod ) {
		g_password_lastMod = g_password.modificationCount;
		if ( *g_password.string && Q_stricmp( g_password.string, "none" ) ) {
			trap_Cvar_Set( "g_needpass", "1" );
		} else {
			trap_Cvar_Set( "g_needpass", "0" );
		}
	}

	const bool balanced = G_TeamBalanceEnabled();
	if (g_balancedteams.integer != static_cast<int>(balanced)) {
		trap_Cvar_Set("g_balancedteams", balanced ? "1" : "0");
	}
}

/*
=============
G_RunThink

Runs thinking code for this frame if necessary
=============
*/
void G_RunThink (gentity_t *ent) {
	int	thinktime;

	// An armed charge still had time left at the start of the paused frame.
	// Freeze that last tick too, matching effect1Time in G_RunEntity.
	if (level.match_pause != PAUSE_NONE && (ent - g_entities) >= g_maxclients.integer) {
		const bool armedDynamite = ent->s.eType == ET_MISSILE && ent->s.weapon == WP_DYNAMITE &&
			ent->think == G_ExplodeMissile;
		if (ent->nextthink > (armedDynamite ? level.previousTime : level.time) &&
			strstr(ent->classname, "DPRINTF_") == NULL) {
			ent->nextthink += level.time - level.previousTime;
		}
	}

	// RF, run scripting
	if (ent->s.number >= MAX_CLIENTS) {
		G_Script_ScriptRun( ent );
	}

	thinktime = ent->nextthink;
	if (thinktime <= 0) {
		return;
	}
	if (thinktime > level.time) {
		return;
	}
	
	ent->nextthink = 0;
	if (!ent->think) {
		G_Error ( "NULL ent->think");
	}
	ent->think (ent);
}

void G_RunEntity( gentity_t* ent, int msec );

/*
======================
G_PositionEntityOnTag
======================
*/
qboolean G_PositionEntityOnTag( gentity_t *entity, gentity_t* parent, char *tagName ) {
	int				i;
	orientation_t	tag;
	vec3_t			axis[3];
	AnglesToAxis( parent->r.currentAngles, axis );

	VectorCopy( parent->r.currentOrigin, entity->r.currentOrigin );
	
	if(!trap_GetTag( -1, parent->tagNumber, tagName, &tag )) {
		return qfalse;
	}

	for ( i = 0 ; i < 3 ; i++ ) {
		VectorMA( entity->r.currentOrigin, tag.origin[i], axis[i], entity->r.currentOrigin );
	}

	if( entity->client && entity->s.eFlags & EF_MOUNTEDTANK ) {
		// zinx - moved tank hack to here
		// bani - fix tank bb
		// zinx - figured out real values, only tag_player is applied,
		// so there are two left:
		// mg42upper attaches to tag_mg42nest[mg42base] at:
		// 0.03125, -1.171875, 27.984375
		// player attaches to tag_playerpo[mg42upper] at:
		// 3.265625, -1.359375, 2.96875
		// this is a hack, by the way.
		entity->r.currentOrigin[0] += 0.03125 + 3.265625;
		entity->r.currentOrigin[1] += -1.171875 + -1.359375;
		entity->r.currentOrigin[2] += 27.984375 + 2.96875;
	}

	G_SetOrigin( entity, entity->r.currentOrigin );

	if( entity->r.linked && !entity->client ) {
		if( !VectorCompare( entity->oldOrigin, entity->r.currentOrigin ) ) {
			trap_LinkEntity( entity );
		}
	}

	return qtrue;
}

void G_TagLinkEntity( gentity_t* ent, int msec ) {
	gentity_t* parent = &g_entities[ent->s.torsoAnim];
	vec3_t move, amove;
	gentity_t* obstacle;
	vec3_t origin = { 0.0f, 0.0f, 0.0f };
	vec3_t angles;
	vec3_t v;

	if( ent->linkTagTime >= level.time ) {
		return;
	}

	G_RunEntity( parent, msec );

	if (!(parent->s.eFlags & EF_PATH_LINK)) {
		if( parent->s.pos.trType == TR_LINEAR_PATH ) {
			int pos;
			float frac;

			if((ent->backspline = BG_GetSplineData( parent->s.effect2Time, &ent->back )) == NULL) {
				return;
			}

			ent->backdelta = parent->s.pos.trDuration ? (level.time - parent->s.pos.trTime) / ((float)parent->s.pos.trDuration) : 0;

			if(ent->backdelta < 0.f) {
				ent->backdelta = 0.f;
			} else if(ent->backdelta > 1.f) {
				ent->backdelta = 1.f;
			}

			if(ent->back) {
				ent->backdelta = 1 - ent->backdelta;
			}

			pos = int(ent->backdelta * (MAX_SPLINE_SEGMENTS));
			if(pos >= MAX_SPLINE_SEGMENTS) {
				pos = MAX_SPLINE_SEGMENTS - 1;
				frac = ent->backspline->segments[pos].length;
			} else {
				frac = ((ent->backdelta * (MAX_SPLINE_SEGMENTS)) - pos) * ent->backspline->segments[pos].length;
			}
			

			VectorMA( ent->backspline->segments[pos].start, frac, ent->backspline->segments[pos].v_norm, v );
			if(parent->s.apos.trBase[0]) {
				BG_LinearPathOrigin2( parent->s.apos.trBase[0], &ent->backspline, &ent->backdelta, v, ent->back );
			}

			VectorCopy( v, origin );
			
			if(ent->s.angles2[0]) {
				BG_LinearPathOrigin2( ent->s.angles2[0], &ent->backspline, &ent->backdelta, v, ent->back );
			}

			VectorCopy( v, ent->backorigin );

			if(	ent->s.angles2[0] < 0 ) {
				VectorSubtract( v, origin, v );
				vectoangles( v, angles );
			} else if( ent->s.angles2[0] > 0 ){
				VectorSubtract( origin, v, v );
				vectoangles( v, angles );
			} else {
				VectorCopy( vec3_origin, origin );
			}

			ent->moving = qtrue;
		} else {
			ent->moving = qfalse;
		}
	} else {
		if(parent->moving) {
			VectorCopy( parent->backorigin, v );

			ent->back =			parent->back;
			ent->backdelta =	parent->backdelta;
			ent->backspline =	parent->backspline;

			VectorCopy( v, origin );
			
			if(ent->s.angles2[0]) {
				BG_LinearPathOrigin2( ent->s.angles2[0], &ent->backspline, &ent->backdelta, v, ent->back );
			}

			VectorCopy( v, ent->backorigin );

			if(	ent->s.angles2[0] < 0 ) {
				VectorSubtract( v, origin, v );
				vectoangles( v, angles );				
			} else if( ent->s.angles2[0] > 0 ){
				VectorSubtract( origin, v, v );
				vectoangles( v, angles );
			} else {
				VectorCopy( vec3_origin, origin );
			}

			ent->moving = qtrue;
		} else {
			ent->moving = qfalse;
		}
	}

	if( ent->moving ) {
		VectorSubtract( origin, ent->r.currentOrigin, move );
		VectorSubtract( angles, ent->r.currentAngles, amove );

		if(!G_MoverPush( ent, move, amove, &obstacle )) {
			script_mover_blocked( ent, obstacle );
		}

		VectorCopy( origin, ent->s.pos.trBase );
		VectorCopy( angles, ent->s.apos.trBase );
	} else {
		memset( &ent->s.pos, 0, sizeof( ent->s.pos ) );
		memset( &ent->s.apos, 0, sizeof( ent->s.apos ) );

		VectorCopy( ent->r.currentOrigin, ent->s.pos.trBase );
		VectorCopy( ent->r.currentAngles, ent->s.apos.trBase );
	}

	ent->linkTagTime = level.time;
}

void G_RunEntity( gentity_t* ent, int msec ) {
	if( ent->runthisframe ) {
		return;
	}

	ent->runthisframe = qtrue;

	if( !ent->inuse ) {
		return;
	}

	if( ent->tagParent ) {

		G_RunEntity( ent->tagParent, msec );

		if( ent->tagParent ) {
			if( G_PositionEntityOnTag( ent, ent->tagParent, ent->tagName ) ) {
				if( !ent->client ) {
					if( !ent->s.density) {
						BG_EvaluateTrajectory( &ent->s.apos, level.time, ent->r.currentAngles, qtrue, ent->s.effect2Time  );
						VectorAdd( ent->tagParent->r.currentAngles, ent->r.currentAngles, ent->r.currentAngles );
					} else {
						BG_EvaluateTrajectory( &ent->s.apos, level.time, ent->r.currentAngles, qtrue, ent->s.effect2Time  );
					}
				}
			}
		}
	} else if (ent->s.eFlags & EF_PATH_LINK ) {
		G_TagLinkEntity( ent, msec );
	}

	// ydnar: hack for instantaneous velocity
	VectorCopy( ent->r.currentOrigin, ent->oldOrigin );

	// check EF_NODRAW status for non-clients
	if( ent-g_entities > level.maxclients ) {
		if (ent->flags & FL_NODRAW) {
			ent->s.eFlags |= EF_NODRAW;
		} else {
			ent->s.eFlags &= ~EF_NODRAW;
		}
	}


	// clear events that are too old
	if ( level.time - ent->eventTime > EVENT_VALID_MSEC ) {
		if ( ent->s.event ) {
			ent->s.event = 0;
		}
		if ( ent->freeAfterEvent ) {
			// tempEntities or dropped items completely go away after their event
			G_FreeEntity( ent );
			return;
		} else if ( ent->unlinkAfterEvent ) {
			// items that will respawn will hide themselves after their pickup event
			ent->unlinkAfterEvent = qfalse;
			trap_UnlinkEntity( ent );
		}
	}

	// temporary entities don't think
	if( ent->freeAfterEvent ) {
		return;
	}

	// Arnout: invisible entities don't think
	// NOTE: hack - constructible one does
	if( ent->s.eType != ET_CONSTRUCTIBLE && ( ent->entstate == STATE_INVISIBLE || ent->entstate == STATE_UNDERCONSTRUCTION ) ) {
		// Gordon: we want them still to run scripts tho :p
		if (ent->s.number >= MAX_CLIENTS) {
			G_Script_ScriptRun( ent );
		}
		return;
	}

	if ( !ent->r.linked && ent->neverFree ) {
		return;
	}

	if ( ent->s.eType == ET_MISSILE 
		|| ent->s.eType == ET_FLAMEBARREL 
		|| ent->s.eType == ET_FP_PARTS
		|| ent->s.eType == ET_FIRE_COLUMN
		|| ent->s.eType == ET_FIRE_COLUMN_SMOKE
		|| ent->s.eType == ET_EXPLO_PART
		|| ent->s.eType == ET_RAMJET ) {

		// OSP - pausing
		if( level.match_pause == PAUSE_NONE ) {
			G_RunMissile( ent );
		} else {
			// During a pause, gotta keep track of stuff in the air
			ent->s.pos.trTime += level.time - level.previousTime;
			// Keep pulsing right for dynmamite
			if( ent->methodOfDeath == MOD_DYNAMITE ) {
				ent->s.effect1Time += level.time - level.previousTime;
			}
			G_RunThink(ent);
		}
		// OSP

		return;
	}

	// DHM - Nerve :: Server-side collision for flamethrower
	if( ent->s.eType == ET_FLAMETHROWER_CHUNK ) {
		G_RunFlamechunk( ent );
		
		// ydnar: hack for instantaneous velocity
		VectorSubtract( ent->r.currentOrigin, ent->oldOrigin, ent->instantVelocity );
		VectorScale( ent->instantVelocity, 1000.0f / msec, ent->instantVelocity );
		
		return;
	}

	if( ent->s.eType == ET_ITEM || ent->physicsObject ) {
		G_RunItem( ent );
		
		// ydnar: hack for instantaneous velocity
		VectorSubtract( ent->r.currentOrigin, ent->oldOrigin, ent->instantVelocity );
		VectorScale( ent->instantVelocity, 1000.0f / msec, ent->instantVelocity );
		
		return;
	}

	if ( ent->s.eType == ET_MOVER || ent->s.eType == ET_PROP)
	{
		G_RunMover( ent );
		
		// ydnar: hack for instantaneous velocity
		VectorSubtract( ent->r.currentOrigin, ent->oldOrigin, ent->instantVelocity );
		VectorScale( ent->instantVelocity, 1000.0f / msec, ent->instantVelocity );
		
		return;
	}
	
	if( ent-g_entities < MAX_CLIENTS ) {
		G_RunClient( ent );
		
		// ydnar: hack for instantaneous velocity
		VectorSubtract( ent->r.currentOrigin, ent->oldOrigin, ent->instantVelocity );
		VectorScale( ent->instantVelocity, 1000.0f / msec, ent->instantVelocity );
		
		return;
	}

	// OSP - multiview
	if( ent->s.eType == ET_PORTAL && G_smvRunCamera(ent) ) {
		return;
	}

	if((ent->s.eType == ET_HEALER || ent->s.eType == ET_SUPPLIER) && ent->target_ent) {
		ent->target_ent->s.onFireStart =	ent->health;
		ent->target_ent->s.onFireEnd =		ent->count;
	}

	G_RunThink( ent );
		
	// ydnar: hack for instantaneous velocity
	VectorSubtract( ent->r.currentOrigin, ent->oldOrigin, ent->instantVelocity );
	VectorScale( ent->instantVelocity, 1000.0f / msec, ent->instantVelocity );
}

/*
================
G_RunFrame

Advances the non-player objects in the world
================
*/
void G_RunFrame( int levelTime ) {
    stats::frame.sample( 1 );

    // ET Legacy's SV_CheckPaused returns early when cl_paused clears.
    // A resumed simulation frame proves the engine pause has ended.
    // Match pauses (g_paused) keep running frames and are independent.
    if (legacyListenServer && trap_Cvar_VariableIntegerValue("sv_paused") == 1 &&
        !trap_Cvar_VariableIntegerValue("cl_paused")) {
        trap_Cvar_Set("sv_paused", "0");
    }

    if (process.pendingReload) {
        // clear
        process.setPendingReload( false );

        time_t now = time( 0 );
        char fnow[32];
        strftime( fnow, sizeof(fnow), "%c", localtime( &now ));

        ostringstream msg;
        msg <<   "-------" 
            << "\n------- TIMESTAMP: " << fnow
            << "\n------- Action: RELOAD"
            << "\n------- Executing: !dbload"
            << "\n-------"
            << endl;
        trap_Print( msg.str().c_str() );

        G_DbLoad();
    }

    if (process.pendingShutdown) {
        // clear
        process.setPendingShutdown( false );

        time_t now = time( 0 );
        char fnow[32];
        strftime( fnow, sizeof(fnow), "%c", localtime( &now ));

        ostringstream msg;
        msg <<   "-------"
            << "\n------- TIMESTAMP: " << fnow
            << "\n------- Action: SHUTDOWN"
            << "\n------- Executing: killserver"
            << "\n------- Executing: quit"
            << "\n-------"
            << endl;
        trap_Print( msg.str().c_str() );

        trap_SendConsoleCommand( EXEC_APPEND, "killserver\n" );
        trap_SendConsoleCommand( EXEC_APPEND, "quit\n" );
    }

    BG_updateAmmoTable();

    int i, msec;

	G_UpdateUptime();

	// Handling of pause offsets
	if( level.match_pause == PAUSE_NONE ) {
		level.timeCurrent = levelTime - level.timeDelta;
	} else {
		const int previousDelta = level.timeDelta;
		level.timeDelta = levelTime - level.timeCurrent;
		// Frames can skip the exact 500 ms boundary, especially at 30 or 60 Hz.
		if (level.timeDelta / 500 != previousDelta / 500) {
			trap_SetConfigstring(CS_LEVEL_START_TIME, va("%i", level.startTime + level.timeDelta));
		}
	}

	level.frameTime = trap_Milliseconds();

	level.framenum++;
	level.previousTime = level.time;
	level.time = levelTime;
    G_FlushPlayerProfiles(false);
    SEngine::processClientDrops();

	msec = level.time - level.previousTime;

	level.axisBombCounter -= msec;
	level.alliedBombCounter -= msec;

	if( level.axisBombCounter < 0 ) {
		level.axisBombCounter = 0;
	}
	if( level.alliedBombCounter < 0 ) {
		level.alliedBombCounter = 0;
	}
	
	// get any cvar changes
	G_UpdateCvars();
	G_RunXPDecay();
	vpnblocker::frame();
	antirush::frame();

	for( i = 0; i < level.num_entities; i++ ) {
		g_entities[i].runthisframe = qfalse;
	}

    // process molotov chunks
    molotov::runChunks();

    // JXAC: Run frame update for anticheat system
    jxac::Server::frame();

	// go through all allocated objects
	for( i = 0; i < level.num_entities; i++ ) {
		G_RunEntity( &g_entities[ i ], msec );
	}

    // prune global ghosts.
    AbstractHitModel::ghostPrune();

	for (i = 0; i < level.numConnectedClients; i++)
        g_clientObjects[ level.sortedClients[i] ].run();

    // NERVE - SMF
    CheckWolfMP();

    // AntiRush: check if antirush timer has expired
    G_AntiRushCheck();

	// see if it is time to end the level
	mapvote::update();
	G_UpdateTDMInfo(false);
	G_UpdateDMInfo(false);
	CheckExitRules();

	// update to team status?
	CheckTeamStatus();

	// cancel vote if timed out
	CheckVote();

	// for tracking changes
	CheckCvars();

	G_UpdateTeamMapData();

	if(level.gameManager) {
		level.gameManager->s.otherEntityNum = MAX_TEAM_LANDMINES - G_CountTeamLandmines(TEAM_AXIS);
		level.gameManager->s.otherEntityNum2 = MAX_TEAM_LANDMINES - G_CountTeamLandmines(TEAM_ALLIES);
		level.gameManager->s.effect1Time = MAX_TEAM_TRIPMINES - G_CountTeamTripmines(TEAM_AXIS);
		level.gameManager->s.effect2Time = MAX_TEAM_TRIPMINES - G_CountTeamTripmines(TEAM_ALLIES);
	}

	// Jaybird - Xmod per-server-frame stuff.
	G_Banners();
	G_BinocWar(qfalse);
    cmd::CrazyGravity::run();
	G_Update_CS_Airstrikes();

	// Process deferred CS_PLAYERS, XCS, and NCS commands with per-client throttling
	G_ProcessPendingCommands();

	// Call Lua et_RunFrame callback
	G_LuaHook_RunFrame(levelTime);
	G_ReportEntityBudget();

	// record the time at the end of this frame - it should be about
	// the time the next frame begins - when the server starts
	// accepting commands from connected clients
	level.frameStartTime = trap_Milliseconds();
}
