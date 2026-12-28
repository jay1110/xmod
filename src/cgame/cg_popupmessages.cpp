#include "hud_editor.h"
#include <bgame/impl.h> 

#define NUM_PM_STACK_ITEMS	32

#define NUM_PM_STACK_ITEMS_BIG 8 // Gordon: we shouldn't need many of these

typedef struct pmStackItem_s pmListItem_t;
typedef struct pmStackItemBig_s pmListItemBig_t;

struct pmStackItem_s {
	popupMessageType_t		type;
	int						time;
	char                    message[384]; // two names, two 127-byte weapon strings and team prefix
    char                    weaponText[384];
	qhandle_t				shader;
	int						flag;

	char first[MAX_NAME_LENGTH+3],victimName[MAX_NAME_LENGTH+3],killerName[MAX_NAME_LENGTH+3];
    int category,weapon;
    int victimColor, killerColor; // indices in the feed's RGB palette, captured at event time
    bool killerFirst;
};

struct pmStackItemBig_s {
	popupMessageBigType_t	type;
	qboolean				inuse;
	int						time;
	char					message[128];
	qhandle_t				shader;

	pmListItemBig_t*		next;
};

// Each channel owns its queue. Filtering and promotion in one feed must not
// consume a slot, delay a row or reset an animation in another feed.
namespace {
constexpr int PopupCustomMessages=1<<16; // independent of Legacy's filter and display bits
constexpr const char *popupChannels[] = {"killfeed", "popup_2", "popup_3", "popup_4"};
constexpr int PopupChannelCount = int(sizeof(popupChannels) / sizeof(*popupChannels));
struct PopupQueue {
    pmListItem_t entries[NUM_PM_STACK_ITEMS];
    int head, count, displayed; // oldest first, followed by any pending rows

    pmListItem_t &At(int n) { return entries[(head + n) % NUM_PM_STACK_ITEMS]; }
    void Pop() {
        head = (head + 1) % NUM_PM_STACK_ITEMS;
        --count;
        --displayed;
    }
    void Push(const pmListItem_t &item, bool immediate) {
        if (count == NUM_PM_STACK_ITEMS) {
            if (displayed <= 1) return; // the current row and all pending rows are in use
            Pop();
        }
        At(count++) = item;
        if (immediate || !displayed) displayed = count;
    }
    void Update(int interval, int lifetime) {
        if (!displayed) return;
        const long long now = cg.time;
        const long long elapsed = now - At(displayed - 1).time;
        if (elapsed < 0) {
            head = count = displayed = 0;
            return;
        }
        if (displayed < count && elapsed > interval) At(displayed++).time = cg.time;
        while (displayed && now - At(0).time > lifetime) Pop();
    }
};
PopupQueue popupLists[PopupChannelCount];

struct PopupTimes {
    int interval, hold, fade;
};
PopupTimes ChannelTimes(const char *id) {
    const int interval = int(XmodHud::CustomFeedTime(id, 0, Com_Clamp(0, 2000, cg_popupTime.integer)));
    const int stay = int(XmodHud::CustomFeedTime(id, 1, Com_Clamp(0, 4000, cg_popupWaitTime.integer)));
    const int fade = int(XmodHud::CustomFeedTime(id, 2, Com_Clamp(0, 5000, cg_popupFadeTime.integer)));
    return {interval, interval + stay, fade};
}
}
pmListItemBig_t*	cg_pmWaitingListBig;

pmListItemBig_t		cg_pmStackBig[NUM_PM_STACK_ITEMS_BIG];


const char* cg_skillRewards[SK_NUM_SKILLS][NUM_SKILL_LEVELS-1] = {
    // battle sense
    { "Binoculars",
      "Improved Physical Fitness",
      "Improved Health",
      "Trap Awareness",
      "Ultimate Physical Fitness" },

    // explosives & construction
    { "Improved use of Explosive Ammunition",
      "Improved Dexterity",
      "Improved Construction and Destruction",
      "a Flak Jacket",
      "Ultimate Engineer" },

    // first aid
    { "Medic Ammo",
      "Improved Resources",
      "Full Revive",
      "Adrenalin Self",
      "Surgeon General Status" },

    // signals
    { "Improved Resources",
      "Improved Signals",
      "Improved Air and Ground Support",
      "Enemy Recognition",
      "More Resources" },

    // light weapons
    { "Improved use of Light Weapon Ammunition",
      "Faster Reload",
      "Improved Light Weapon Handling",
      "Dual-Wield Pistols",
      "Improved Recoil Handling" },

    // heavy weapons
    { "Improved Projectile Resources",
      "Heavy Weapon Proficiency",
      "Improved Dexterity",
      "Improved Weapon Handling",
      "Ultimate Soldier" },

    // scoped weapons & military intelligence
    { "Improved use of Scoped Weapon Ammunition",
      "Improved use of Sabotage and Misdirection",
      "Breath Control",
      "Assassin",
      "Expert in Poison" }
};

void CG_PMItemBigSound( pmListItemBig_t* item );



void CG_InitPMGraphics( void ) {
	cgs.media.pmImages[PM_DYNAMITE] =		trap_R_RegisterShaderNoMip( "gfx/limbo/cpm_dynamite" );
	cgs.media.pmImages[PM_CONSTRUCTION] =	trap_R_RegisterShaderNoMip( "sprites/voiceChat" );
	cgs.media.pmImages[PM_MINES] =			trap_R_RegisterShaderNoMip( "sprites/voiceChat" );
	cgs.media.pmImages[PM_DEATH] =			trap_R_RegisterShaderNoMip( "gfx/hud/pm_death" );
	cgs.media.pmImages[PM_MESSAGE] =		trap_R_RegisterShaderNoMip( "sprites/voiceChat" );
	cgs.media.pmImages[PM_OBJECTIVE] =		trap_R_RegisterShaderNoMip( "sprites/objective" );
	cgs.media.pmImages[PM_DESTRUCTION] =	trap_R_RegisterShaderNoMip( "sprites/voiceChat" );
	cgs.media.pmImages[PM_TEAM] =			trap_R_RegisterShaderNoMip( "sprites/voiceChat" );	

	cgs.media.pmImageAlliesConstruct =		trap_R_RegisterShaderNoMip( "gfx/hud/pm_constallied" );
	cgs.media.pmImageAxisConstruct =		trap_R_RegisterShaderNoMip( "gfx/hud/pm_constaxis" );
	cgs.media.pmImageAlliesMine =			trap_R_RegisterShaderNoMip( "gfx/hud/pm_mineallied" );
	cgs.media.pmImageAxisMine =				trap_R_RegisterShaderNoMip( "gfx/hud/pm_mineaxis" );
	cgs.media.hintKey =						trap_R_RegisterShaderNoMip( "gfx/hud/keyboardkey_old" );
}

struct PendingDynamitePopup {
	int objective;
	bool defused;
	int time;
};

static PendingDynamitePopup pendingDynamite[NUM_PM_STACK_ITEMS];
static int pendingDynamiteCount;

static bool CG_ShowDynamitePopup(const PendingDynamitePopup& popup, bool allowUnnamed) {
	const char* name = CG_ConfigString(CS_OID_TRIGGERS + popup.objective);
	if (!*name && !allowUnnamed) return false;

	const char* message = *name
		? va(CG_TranslateString(popup.defused ? "Defused at %s." : "Planted at %s."), name)
		: CG_TranslateString(popup.defused ? "Dynamite defused." : "Dynamite planted.");
	CG_AddPMItem(PM_DYNAMITE, message, cgs.media.pmImages[PM_DYNAMITE], 0);
	return true;
}

void CG_AddDynamitePopup(int objective, int action) {
	if (objective < 0 || objective >= MAX_OID_TRIGGERS || (action != 0 && action != 1)) return;
	PendingDynamitePopup popup = { objective, action == 1, cg.time };
	if (!CG_ShowDynamitePopup(popup, pendingDynamiteCount == NUM_PM_STACK_ITEMS)) {
		pendingDynamite[pendingDynamiteCount++] = popup;
	}
}

// The personal icon feed is independent of the four text popup queues.
// A compact, time-ordered array keeps each icon's animation when neighbors expire.
namespace {
enum class IconFeedType { Kill, TeamKill, SelfKill };
struct IconFeedEntry {
    IconFeedType type;
    int born;
    bool placed;
    float startX, targetX;
    int moved;
};

constexpr int IconFeedCapacity = 16;
IconFeedEntry iconFeed[IconFeedCapacity];
int iconFeedCount;

void ExpireIcons() {
    int kept = 0;
    for (int i = 0; i < iconFeedCount; ++i) {
        const long long age = static_cast<long long>(cg.time) - iconFeed[i].born;
        if (age < 0 || age >= cg_iconfeedStayTime.integer) continue;
        if (kept != i) iconFeed[kept] = iconFeed[i];
        ++kept;
    }
    iconFeedCount = kept;
}

float IconOffset(IconFeedEntry &entry, float target) {
    if (!entry.placed) {
        entry.startX = entry.targetX = target;
        entry.moved = cg.time;
        entry.placed = true;
    }
    const float t = Com_Clamp(0.f, 1.f, (cg.time - entry.moved) / 200.f);
    const float current = entry.startX + t * (entry.targetX - entry.startX);
    if (target != entry.targetX) {
        entry.startX = current;
        entry.targetX = target;
        entry.moved = cg.time;
    }
    return current;
}
}

void CG_AddIconFeed(int attacker, int target, int mod, bool teamKill) {
    if (mod == MOD_SWITCHTEAM || mod == MOD_SWAP_PLACES || cg_iconfeedStayTime.integer <= 0) return;
    IconFeedType type;
    if (attacker == target) {
        // Match Legacy: accidental self-kills follow the viewed player, not /kill.
        if (!cg.snap || target != cg.snap->ps.clientNum || mod == MOD_SUICIDE) return;
        type = IconFeedType::SelfKill;
    } else {
        if (attacker != cg.clientNum) return;
        type = teamKill ? IconFeedType::TeamKill : IconFeedType::Kill;
    }
    ExpireIcons();
    if (iconFeedCount == IconFeedCapacity) return;
    int pos = iconFeedCount++;
    while (pos && iconFeed[pos - 1].born == cg.time && iconFeed[pos - 1].type > type) {
        iconFeed[pos] = iconFeed[pos - 1];
        --pos;
    }
    iconFeed[pos] = {type, cg.time, false, 0.f, 0.f, 0};
}

void CG_DrawIconFeed(bool preview) {
    if (!preview) {
        ExpireIcons();
        if (!iconFeedCount) return;
    }
    const int id = XmodHud::FindComponent("icon_feed");
    XmodHud::Rect frame;
    if (id < 0 || !XmodHud::InitialRect(id, frame)) return;
    if (!preview && !XmodHud::ActiveProfile().items[id].visible) return;

    XmodHud::ComponentScope scope("icon_feed");
    const bool framed=XmodHud::BeginComponentFrame("icon_feed",frame);
    if(!framed)XmodHud::SetCaptureHint("icon_feed",frame);
    const float scale = Com_Clamp(.25f, 3.f, cg_iconfeedScale.value) *
                        (framed ? XmodHud::ActiveProfile().items[id].scale : 1.f);
    const int spacing = max(1, int(24.f * scale + .5f));
    const int cx = int(frame.x + frame.w * .5f + .5f);
    const int cy = int(frame.y + frame.h * .5f + .5f);
    const IconFeedType sample[] = {IconFeedType::Kill, IconFeedType::TeamKill, IconFeedType::SelfKill};
    const int count = preview ? 3 : iconFeedCount;
    for (int i = 0; i < count; ++i) {
        const IconFeedType type = preview ? sample[i] : iconFeed[i].type;
        const float target = (i - (count - 1) * .5f) * spacing;
        const float offset = preview ? target : IconOffset(iconFeed[i], target);
        const int age = preview ? 200 : cg.time - iconFeed[i].born;
        const float enter = min(1.f, age / 200.f);
        const float fade = preview ? 1.f : (cg_iconfeedStayTime.integer - age) / 300.f;
        const int size = max(1, int(26.f * scale * (2.f - enter) + .5f));
        vec4_t color = {1.f, type == IconFeedType::TeamKill ? 0.f : 1.f,
                        type == IconFeedType::Kill ? 1.f : 0.f, min(.01f + .99f * enter, fade)};
        trap_R_SetColor(color);
        CG_DrawPic(int(cx + offset + .5f) - size / 2, cy - size / 2, size, size, cgs.media.pmImages[PM_DEATH]);
    }
    trap_R_SetColor(NULL);
}

void CG_InitPM( void ) {
    iconFeedCount=0;
    for (auto &queue : popupLists) queue.head = queue.count = queue.displayed = 0;
	pendingDynamiteCount = 0;
	memset( &cg_pmStackBig, 0, sizeof( cg_pmStackBig ) );

	cg_pmWaitingListBig =	NULL;
}

#define PM_FADETIME_BIG (int)XmodHud::CustomFeedTime("pickup_feed",2,1000)
#define PM_WAITTIME_BIG (int)XmodHud::CustomFeedTime("pickup_feed",1,3500)

int CG_TimeForBigPopup( popupMessageBigType_t type ) {
	return static_cast<int>(XmodHud::CustomFeedTime("pickup_feed",0,2500));
}

void CG_UpdatePMLists( void ) {
	int waiting = 0;
	for (int i = 0; i < pendingDynamiteCount; ++i) {
		const PendingDynamitePopup& popup = pendingDynamite[i];
		if (!CG_ShowDynamitePopup(popup, cg.time - popup.time >= 30000)) {
			pendingDynamite[waiting++] = popup;
		}
	}
	pendingDynamiteCount = waiting;
    for (int i = 0; i < PopupChannelCount; ++i) {
        if (!popupLists[i].count) continue;
        if(cg_numPopups.integer<=0){
            popupLists[i].head=popupLists[i].count=popupLists[i].displayed=0;
            continue;
        }
        const PopupTimes times = ChannelTimes(popupChannels[i]);
        popupLists[i].Update(times.interval, times.hold + times.fade);
    }
    pmListItemBig_t* listItem2;
	if ((listItem2 = cg_pmWaitingListBig)) {
		int t = CG_TimeForBigPopup( listItem2->type ) + listItem2->time;
		if( cg.time > t ) {
			if( listItem2->next ) {
				// there's another item waiting to come on, so kill us and shove the next one to the front
				cg_pmWaitingListBig = listItem2->next;
				cg_pmWaitingListBig->time = cg.time; // set time we popped up at

				CG_PMItemBigSound( cg_pmWaitingListBig );

				listItem2->inuse = qfalse;
				listItem2->next = NULL;
			} else {
				if(cg.time>t+PM_WAITTIME_BIG+PM_FADETIME_BIG){
                    cg_pmWaitingListBig = NULL;
					listItem2->inuse = qfalse;
					listItem2->next = NULL;
				} else {
					// just sit where we are, no pressure to do anything...
				}
			}
		}
	}
}

pmListItemBig_t* CG_FindFreePMItem2( void ) {
	int i = 0;
	for( ; i < NUM_PM_STACK_ITEMS_BIG; i++ ) {
		if( !cg_pmStackBig[i].inuse ) {
			return &cg_pmStackBig[i];
		}
	}

	return NULL;
}

// Legacy uses red, green and blue as ET name-color codes for enemy, teamkill
// and teammate. Spectators use the enemy color for Axis and teammate for Allies.
static int ObituaryColorSlot(int client, bool teamKill) {
    if (teamKill) return 1;
    const int myTeam = cgs.clientinfo[cg.clientNum].team;
    if (myTeam == TEAM_SPECTATOR) return cgs.clientinfo[client].team == TEAM_AXIS ? 0 : 2;
    if (cgs.gametype == GT_WOLF_DM) return client == cg.clientNum ? 2 : 0;
    return cgs.clientinfo[client].team == myTeam ? 2 : 0;
}

void CG_AddPMItem(popupMessageType_t type, const char *message, qhandle_t shader, int flags,
                  const char *first,const char *second,int victim,int attacker,int weapon,int category,
                  const char *weaponText,bool printWeaponText) {
    pmListItem_t item = {};
	char* end;

	if( !message || !*message ) {
		return;
	}
	if (type < 0 || type >= PM_NUM_TYPES) {
		CG_Printf("Invalid popup type: %d\n", type);
		return;
	}

	if( shader ) {
		item.shader = shader;
	} else {
		item.shader = cgs.media.pmImages[type];
	}

    item.weapon=weapon;
    item.killerFirst=first && second && cg_obituaryLocation.integer==OBIT_ATTACKER_FIRST;
    if(type==PM_DEATH){
        category=16;
        if(victim>=0&&victim<MAX_CLIENTS){
            Q_strncpyz(item.victimName,cgs.clientinfo[victim].name,sizeof(item.victimName));
            const bool teamKill = attacker >= 0 && attacker < MAX_CLIENTS && attacker != victim &&
                                  cgs.gametype != GT_WOLF_DM && cgs.clientinfo[attacker].team == cgs.clientinfo[victim].team;
            item.victimColor = ObituaryColorSlot(victim, teamKill);
            const int me=cg.snap?cg.snap->ps.clientNum:cg.clientNum;
            // The team filters classify the attacker at event time. World deaths
            // have no attacker and filtering teammates must keep one's own kills.
            if (attacker >= 0 && attacker < MAX_CLIENTS) {
                item.killerColor = ObituaryColorSlot(attacker, teamKill);
                if (victim == me || attacker == me) category |= 16384;
                if (me >= 0 && me < MAX_CLIENTS) {
                    if (cgs.gametype == GT_WOLF_DM ? attacker != me : cgs.clientinfo[attacker].team != cgs.clientinfo[me].team) category |= 4096;
                    else if (attacker != me) category |= 8192;
                }
                if (attacker == victim) category |= 32768;
                else Q_strncpyz(item.killerName, cgs.clientinfo[attacker].name, sizeof(item.killerName));
            }
        }
    }else if(!category)category=type==PM_TEAM?2:type==PM_MESSAGE?2048:4;
    item.category=category;
    Q_strncpyz(item.first, first ? first : "", sizeof(item.first));
	item.flag = flags;
	item.type = type;
	Q_strncpyz( item.message, message, sizeof( item.message ) );

	// rain - moved this: print and THEN chop off the newline, as the
	// console deals with newlines perfectly.  We do chop off the newline
	// at the end, if any, though.
	if (*item.message && item.message[strlen(item.message) - 1] == '\n')
		item.message[strlen(item.message) - 1] = 0;

	if (type == PM_DEATH && weaponText)
        Q_strncpyz(item.weaponText, weaponText, sizeof(item.weaponText));
    trap_Print(va("%s\n", printWeaponText && item.weaponText[0] ? item.weaponText : item.message));

	// rain - added parens
	while ((end = strchr(item.message, '\n'))) {
		*end = '\0';
	}

	// rain - don't eat popups for empty lines
    if (!*item.message || cg_numPopups.integer<=0) return;
    item.time = cg.time;
    const auto &profile = XmodHud::ActiveProfile();
    for (int i = 0; i < PopupChannelCount; ++i) {
        const auto &p = profile.items[XmodHud::FindComponent(popupChannels[i])];
        if (!p.visible || (p.style >= 0 && (p.style & category))) continue;
        const bool legacy = p.placement.legacyFrame;
        if (!legacy && i && p.style < 0) {
            const int group = type == PM_DEATH ? 1 : (type == PM_MESSAGE || type == PM_TEAM) ? 3 : 2;
            if (i != group) continue;
        }
        pmListItem_t row = item;
        if (category == 1) {
            row.shader = flags == 3 ? cgs.media.redCross : cgs.media.greenTick;
            if (!row.shader) row.shader = cgs.media.voiceChatShader;
            row.flag = 0;
        }
        if (first) {
            if (legacy) {
                row.first[0] = 0;
                row.shader = cgs.media.pmImages[type];
            } else {
                Q_strncpyz(row.message, second ? second : "", sizeof(row.message));
            }
        }
        // Native secondary channels retain their immediate, newest-first order.
        popupLists[i].Push(row, !legacy && i != 0);
    }
}

void CG_PMItemBigSound( pmListItemBig_t* item ) {
	if( !cg.snap ) {
		return;
	}

	switch( item->type ) {
		case PM_RANK:
			trap_S_StartSound( NULL, cg.snap->ps.clientNum, CHAN_AUTO, cgs.media.sndRankUp );
			break;
		case PM_SKILL:
			trap_S_StartSound( NULL, cg.snap->ps.clientNum, CHAN_AUTO, cgs.media.sndSkillUp );
			break;
		default:
			break;
	}
}

static bool BigPopupFiltered(popupMessageBigType_t type) {
    const int flags = XmodHud::Options("pickup_feed", 0);
    return (type == PM_SKILL && (flags & 1)) || (type == PM_RANK && (flags & 2));
}

void CG_AddPMItemBig( popupMessageBigType_t type, const char* message, qhandle_t shader ) {
    // Suppressed promotions must not delay the next announcement or play its sound.
    if (!message || !*message || BigPopupFiltered(type)) return;
	pmListItemBig_t* listItem = CG_FindFreePMItem2();
	if( !listItem ) {
		return;
	}

	if( shader ) {
		listItem->shader = shader;
	} else {
		listItem->shader = cgs.media.pmImages[type];
	}

	listItem->inuse = qtrue;
	listItem->type = type;
	listItem->next = NULL;
	Q_strncpyz( listItem->message, message, sizeof( cg_pmStackBig[0].message ) );

	if( !cg_pmWaitingListBig ) {
		cg_pmWaitingListBig = listItem;
		listItem->time = cg.time;

		CG_PMItemBigSound( listItem );
	} else {
		pmListItemBig_t* loop = cg_pmWaitingListBig;
		while( loop->next ) {
			loop = loop->next;
		}

		loop->next = listItem;
	}
}

// Keep the event and the console copy intact. Different visible popup channels
// can render the same event with independent palettes and name order.
static void PopupColoredName(char *out, const char *name, const XmodHud::Properties &p, int slot) {
    const int defaults[3] = {1, 3, 2};
    const int code = p.tint ? int(Com_Clamp(0.f, 9.f, p.mainColor[slot] * 255.f)) : defaults[slot];
    *out++ = '^';
    *out++ = char('0' + code);
    for (const char *s = name; *s; ++s) {
        if (Q_IsColorString(s)) ++s;
        else *out++ = *s;
    }
    *out++ = '^';
    *out++ = '7';
    *out = 0;
}

// CG_Obituary builds the sentence with names limited to 32 bytes including
// the white reset. Match those tokens only, preserving translation and markup.
static void PopupColoredSentence(char *out, int size, const pmListItem_t &item,
                                 const char *victim, const char *killer) {
    const char *rest = item.message;
    out[0] = 0;
    for (int i = 0; i < 2; ++i) {
        const char *name = i ? item.killerName : item.victimName;
        if (!*name) break;
        char original[32];
        Q_strncpyz(original, name, sizeof(original) - 2);
        Q_strcat(original, sizeof(original), S_COLOR_WHITE);
        const char *token = strstr(rest, original);
        if (!token) break;
        const int length = int(token - rest);
        Q_strncpyz(out, rest, min(size, length + 1));
        Q_strcat(out, size, i ? killer : victim);
        const int written = int(strlen(out));
        size -= written;
        out += written;
        rest = token + strlen(original);
    }
    Q_strncpyz(out, rest, size);
}

#define PM_ICON_SIZE_NORMAL 20
#define PM_ICON_SIZE_SMALL 12
// Normalize the obituary prose for the Legacy renderer only. Preserve player
// name colors, localized weapon text and the original console/chat message.
static void LegacyObituary(pmListItem_t &shown, bool forceColors){
    if(shown.type!=PM_DEATH || shown.first[0] || !shown.victimName[0])return;
    const char *src=shown.message;
    const bool teamKill=shown.flag==2;
    const char prefix[]="^1TEAM KILL: ^7";
    if(teamKill && !strncmp(src,prefix,sizeof(prefix)-1))src+=sizeof(prefix)-1;
    char text[sizeof(shown.message)+8]={};
    int length=0;
    auto copyProse=[&](const char *end){
        while(src<end && length<int(sizeof(text))-1){
            if(Q_IsColorString(src)){src+=2;continue;}
            text[length++]=*src++;
        }
        text[length]=0;
    };
    for(int i=0;i<2;++i){
        const char *name=i?shown.killerName:shown.victimName;
        if(!*name)break;
        char original[32];
        Q_strncpyz(original,name,sizeof(original)-2);
        Q_strcat(original,sizeof(original),S_COLOR_WHITE);
        const char *token=strstr(src,original);
        if(!token || (!i && token!=src))return;
        copyProse(token);
        Q_strcat(text,sizeof(text),original);
        if(teamKill && !forceColors)Q_strcat(text,sizeof(text),S_COLOR_RED);
        length=int(strlen(text));
        src=token+strlen(original);
    }
    copyProse(src+strlen(src));
    Q_strncpyz(shown.message,text,sizeof(shown.message));
}

// Xmod keeps the selected and alternate weapon images but no width field.
// Use the same one- or two-cell footprint as its equipped weapon display.
static int FeedWeaponAspect(const pmListItem_t &row) {
    if (!row.first[0] || row.shader == cgs.media.pmImages[PM_DEATH]) return 1;
    switch (row.weapon) {
        case WP_THOMPSON: case WP_M97: case WP_PPSH: case WP_MP40: case WP_STEN:
        case WP_PANZERFAUST: case WP_FLAMETHROWER: case WP_GARAND: case WP_GARAND_SCOPE:
        case WP_FG42: case WP_FG42SCOPE: case WP_KAR98: case WP_GPG40: case WP_CARBINE:
        case WP_M7: case WP_MOBILE_MG42: case WP_MOBILE_MG42_SET: case WP_K43:
        case WP_K43_SCOPE: case WP_MORTAR: case WP_MORTAR_SET:
            return 2;
        default: return 1;
    }
}

// One set of metrics for the live feed, samples and the editor's height fit.
// Wrapped messages consume extra vertical space but still count as one event.
namespace {
struct PopupMetrics {
    fontInfo_t *font;
    float scale, glyph, line;
    float Step() const { return max(glyph,1.25f*line); }
};
PopupMetrics MeasurePopup(const XmodHud::Properties &p) {
    const bool legacy=p.placement.legacyFrame;
    auto *font=legacy?&cgs.media.legacyHudMono:
        cg_uiStyle.integer?&cgs.media.popupFont:&cgs.media.limboFont2;
    const float scale=(legacy ? .22f : cg_uiStyle.integer ? .2f : .18f)*p.scale;
    const float height=max(1.f,float(CG_Text_Height_Ext("A",scale,0,font)));
    return {font,scale,p.iconSize?p.iconSize*p.scale:2*height,height*1.75f};
}
}
float XmodHud::PopupFrameHeight(const Properties &p,int rows) {
    // Retain the authored row height in the profile. Font preferences are local.
    return ceilf(MeasurePopup(p).Step()*rows);
}
static void DrawPopupChannel(const char *id,int channel,bool preview=false) {
    const auto &p=XmodHud::ActiveProfile().items[XmodHud::FindComponent(id)];
    const int count=XmodHud::PopupRows(p.rows,cg_numPopups.integer);
    if(!count || (!preview&&!p.visible))return;
    XmodHud::ComponentScope hudScope(id);
    XmodHud::Rect rect={};
    if(channel&&!XmodHud::InitialRect(XmodHud::FindComponent(id),rect))return;
    const int size = p.iconSize?p.iconSize:(cg_drawSmallPopupIcons.integer ? PM_ICON_SIZE_SMALL : PM_ICON_SIZE_NORMAL);
    const int pitch=max(size,12)+2;
    // Lower the feed while keeping its bottom edge above the status HUD.
    float y = cg_drawSmallPopupIcons.integer ? 360.f : 356.f;
    if (cg.snap && cg.snap->ps.persistant[PERS_RESPAWNS_LEFT] >= 0)
        y -= 20;

    fontInfo_t *font = cg_uiStyle.integer ? &cgs.media.popupFont : &cgs.media.limboFont2;
    const float textScale = cg_uiStyle.integer ? .2f : .18f;
    // Match physical glyph proportions even if a client supplies unequal axis scales.
    const float pixelScaleX = cgs.screenXScale * (Ccg_Is43Screen() ? 1.f : cgs.r43da);
    const float textScaleX = pixelScaleX > 0.f ? textScale * cgs.screenYScale / pixelScaleX : textScale;
    if(channel)y=rect.y+rect.h-size;
    const float left=channel?rect.x:4.f;
    const int flags=p.style<0?XmodHud::StyleDefault(id):p.style;
    const bool downward=p.newestFirst||(flags&1024);
    // Lay out framed feeds before capture. The width of the longest current
    // message and the number of visible rows must never determine text scale.
    const bool framed=XmodHud::BeginComponentFrame(id,rect);
    if (framed && !channel && p.alignment == 0) {
        // The artillery warning is drawn before the feed during play, but
        // samples can be painted in either order. Wrap long lines in the free
        // space without moving the feed, changing its anchor or scaling text.
        const int index = XmodHud::FindComponent("artillery_hint");
        XmodHud::Rect hint, feed;
        const bool showing = XmodHud::DisplayRect(index, hint) ||
            (preview && XmodHud::EditorSamples() && XmodHud::EditorShows(index) &&
             XmodHud::ActiveProfile().items[index].visible && XmodHud::ResolvedRect(index, hint));
        if (showing && XmodHud::ResolvedRect(XmodHud::ActiveComponent(), feed) &&
            hint.y < feed.y + feed.h && hint.y + hint.h > feed.y) {
            const float available = (hint.x - feed.x)*rect.w/max(1.f,feed.w) - 2.f;
            if (available >= 128.f && available < rect.w) rect.w = available;
        }
    }
    if(framed && !channel && p.placement.legacyFrame && !preview){
        const auto &hud=XmodHud::ActiveProfile();
        const auto &viewer=cgs.clientinfo[cg.clientNum];
        // The inherited feed reaches behind the roster in the caster preset
        // and slightly across the centered clock in Competitor. Only reduce
        // the usable bottom edge of those built-ins, never a user's layout.
        const char *obstacle=nullptr;
        if(!Q_stricmp(hud.name,"Xmod_Shoutcaster") && viewer.shoutcaster && viewer.team==TEAM_SPECTATOR)
            obstacle="sc_axis";
        else if(!Q_stricmp(hud.name,"Xmod_Competitor"))obstacle="timer";
        if(obstacle){
            XmodHud::Rect anchor,feed;
            const int index=XmodHud::FindComponent(obstacle);
            if(XmodHud::ResolvedRect(index,anchor) && hud.items[index].visible &&
               XmodHud::ResolvedRect(XmodHud::ActiveComponent(),feed) &&
               anchor.x<feed.x+feed.w && anchor.x+anchor.w>feed.x && anchor.y>feed.y)
                rect.h=min(rect.h,(anchor.y-feed.y)*rect.h/max(1.f,feed.h)-2.f);
        }
    }
    const auto metrics=MeasurePopup(p);
    if(framed)font=metrics.font;
    const float scale=metrics.scale, glyph=metrics.glyph, line=metrics.line;
    float edge=downward?0.f:rect.h;
    const pmListItem_t *visible[NUM_PM_STACK_ITEMS];
    float opacity[NUM_PM_STACK_ITEMS];
    int total=0;
    auto &queue = popupLists[channel];
    const PopupTimes times = ChannelTimes(id);
    static_assert(XmodHud::MaxPopupRows<=NUM_PM_STACK_ITEMS,"Popup limit exceeds the event queue");
    static const struct { popupMessageType_t type; int category; const char *text; } examples[]={
        {PM_DEATH,16,"Alex^7 was killed by Sam^7's MP40"},
        {PM_CONSTRUCTION,4,"Command post constructed."},
        {PM_MESSAGE,2048,"The match has started."},
        {PM_MESSAGE,8,"Picked up ammunition."},
        {PM_TEAM,2,"Alex joined the Allies."},
        {PM_MESSAGE,1,"Sam connected."},
        {PM_MESSAGE,32,"Example message"}
    };
    constexpr int kinds=int(sizeof(examples)/sizeof(*examples));
    pmListItem_t sample[kinds];
    if(preview){
        // Keep a death row available to preview the weapon script switch.
        // Rotate the other examples independently of the real popup queues.
        // Legacy emits three messages on 100 ms ticks followed by a pause.
        // Derive the phase directly so even low FPS never builds a backlog.
        const unsigned tick=unsigned(cg.time)/100;
        const int shift=int(((tick/5)*3+min(tick%5,3u)+channel)%(kinds-1));
        for(int i=0;i<kinds;++i){
            if(total>=count)break;
            const auto &event=examples[i ? 1+(i-1+shift)%(kinds-1) : 0];
            if(event.category&flags)continue;
            auto &item=sample[total];
            item={};
            item.type=event.type;
            item.category=event.category;
            item.shader=item.type==PM_CONSTRUCTION?cgs.media.pmImageAlliesConstruct:
                        item.type==PM_DEATH?cgs.media.pmImages[PM_DEATH]:
                        event.category==1?cgs.media.greenTick:cgs.media.voiceChatShader;
            if(item.type==PM_DEATH){
                // M97 uses distinct prose in weapss, not just a color change.
                item.weapon=cgs.weaponScripts[WP_M97].killMessage[0]?WP_M97:WP_MP40;
                item.killerColor=2;
                Q_strncpyz(item.victimName,"Alex",sizeof(item.victimName));
                Q_strncpyz(item.killerName,"Sam",sizeof(item.killerName));
                CG_FormatWeaponObituary(item.weaponText,sizeof(item.weaponText),item.weapon,
                                         "Alex^7","Sam^7",false,
                                         item.weapon==WP_M97 ? "was blasted by" : "was killed by",
                                         item.weapon==WP_M97 ? "'s M97" : "'s MP40");
            }
            const char *label=item.weapon==WP_M97?"Alex^7 was blasted by Sam^7's M97":event.text;
            if(XmodHud::CompactSample(id) && item.type!=PM_DEATH){
                static const char *const brief[]={"","Built","Start","Ammo","Joined","Online","Sample"};
                label=brief[&event-examples];
            }
            Q_strncpyz(item.message,label,sizeof(item.message));
            visible[total]=&item;
            opacity[total++]=1.f;
        }
        // Repeat only categories allowed by the channel, including single-
        // category feeds. Reuse the strings without touching live events.
        const int cycle=total;
        while(cycle && total<count){
            visible[total]=visible[total%cycle];
            opacity[total++]=1.f;
        }
        if(!total){
            sample[0]={};
            sample[0].shader=cgs.media.pmImages[PM_MESSAGE];
            Q_strncpyz(sample[0].message,"All popup categories filtered",sizeof(sample[0].message));
            visible[total]=sample;
            opacity[total++]=1.f;
        }
    }
    for (int j = queue.displayed - 1; !preview && j >= 0 && total < count; --j) {
        const auto &event = queue.At(j);
        if (event.category & flags) continue;
        const long long age = static_cast<long long>(cg.time) - event.time;
        if (age < 0 || age > times.hold + times.fade) continue;
        visible[total] = &event;
        opacity[total++] = age <= times.hold ? 1.f : 1.f - float(age - times.hold) / times.fade;
    }
    if (!framed) {
        // Reserve the entire list at its native anchor. Using the requested
        // capacity keeps the newest message still as older messages expire.
        const float span=float((count-1)*pitch);
        if(downward)y=channel?rect.y:y-span;
        if(!p.positioned){
            const float last=max(0.f,480.f-max(size,16)*p.scale);
            const float extent=min(last,span*p.scale);
            const float top=Com_Clamp(0.f,last-extent,downward?y:y-span);
            y=downward?top:top+span;
        }
    }
    const float start=y;
    const float bottom=y+max(size,16);
    float right=4;
    int rows=0;
    for(int i=0;i<total;++i){
        const auto *item=visible[i];
        const float alpha=opacity[i];
        vec4_t textColor = {1.f, 1.f, 1.f, alpha};
        vec4_t iconColor = {1.f, item->flag == 2 ? 0.f : 1.f, item->flag ? 0.f : 1.f, alpha};
        if(p.plainIcons)iconColor[1]=iconColor[2]=1.f;
        if(p.tint)iconColor[3]*=p.mainColor[3];
        float x = left;
        pmListItem_t shown=*item;
        // Select at paint time, not when queueing. A profile switch or a
        // checkbox change updates even the rows that are already on screen.
        const bool scripted=(flags&PopupCustomMessages)&&shown.weaponText[0]&&!shown.first[0];
        if(scripted)Q_strncpyz(shown.message,shown.weaponText,sizeof(shown.message));
        if(shown.type==PM_DEATH&&(flags&64)&&shown.victimName[0]){
            qhandle_t shader=0;
            if (shown.weapon > WP_NONE && shown.weapon < WP_NUM_WEAPONS) {
                const auto &icons = cg_weapons[shown.weapon].weaponIcon;
                shader = (flags & 128) && icons[0] ? icons[0] : icons[1];
            }
            // A world death or a missing weapon still gets the compact row.
            shown.shader = shader ? shader : cgs.media.pmImages[PM_DEATH];
            shown.killerFirst = shown.killerName[0] != 0;
            Q_strncpyz(shown.first,shown.killerName[0]?shown.killerName:shown.victimName,sizeof(shown.first));
            Q_strncpyz(shown.message,shown.killerName[0]?shown.victimName:"",sizeof(shown.message));
        }
        if(shown.type==PM_DEATH&&(flags&256)&&shown.first[0]&&shown.message[0]){
            shown.killerFirst = !shown.killerFirst;
            char temp[sizeof(shown.first)];Q_strncpyz(temp,shown.first,sizeof(temp));
            Q_strncpyz(shown.first,shown.message,sizeof(shown.first));Q_strncpyz(shown.message,temp,sizeof(shown.message));
        }
        // Legacy normalizes colors in stock prose. Script colors are authored.
        if(p.placement.legacyFrame&&!scripted)LegacyObituary(shown, (flags & 512) != 0);
        const char *first=shown.first, *message=shown.message;
        char victim[sizeof(shown.victimName)+4], killer[sizeof(shown.killerName)+4];
        char sentence[sizeof(shown.message)+sizeof(victim)+sizeof(killer)];
        if ((flags & 512) && shown.type == PM_DEATH && shown.victimName[0]) {
            PopupColoredName(victim, shown.victimName, p, shown.victimColor);
            PopupColoredName(killer, shown.killerName, p, shown.killerColor);
            if (*first) {
                first = shown.killerFirst ? killer : victim;
                message = shown.killerFirst ? victim : shown.killerName[0] ? killer : "";
            } else {
                PopupColoredSentence(sentence, sizeof(sentence), shown, victim, killer);
                message = sentence;
            }
        }
        const bool flip = *first && (flags & 64) && !(flags & 256) && shown.shader != cgs.media.pmImages[PM_DEATH];
        const float aspect = float(FeedWeaponAspect(shown));
        if(framed){
            // A normal right-aligned popup ends in its icon. In weapon mode
            // the icon remains between the two names in either reading order.
            const float iconWidth = glyph * aspect;
            const float gap = *first ? max(1.f, float(CG_Text_Width_Ext(" ", scale, 0, font))) : 0.f;
            const float room = rect.w - iconWidth - gap * 2;
            if (room < 1.f) break;
            const float nameWidth = *first ? CG_Text_Width_Ext(first, scale, 0, font) : 0.f;
            const float firstScale = scale * min(1.f, room / max(1.f, nameWidth));
            const float lead = *first ? CG_Text_Width_Ext(first, firstScale, 0, font) : 0.f;
            const bool newLine = *first && *message && lead + CG_Text_Width_Ext(message, scale, 0, font) > room;
            const float wrapWidth = newLine ? rect.w : min(room - lead, max(1.f, rect.w - 2*glyph));
            hudLine_t lines[16];
            const int n=max(1,CG_WrapHudText(message,max(1.f,wrapWidth),scale,font,lines,16));
            if(!*message)lines[0].text[0]=0;
            const float extra = (n - 1 + int(newLine)) * line;
            const float step = metrics.Step() + extra;
            if(downward?edge+step>rect.h+.001f:edge+.001f<step)break;
            const float base = downward ? edge + max(glyph, line) : edge - extra;
            const float align=p.alignment==2?1.f:p.alignment?.5f:0.f;
            float widest=0;
            for(int j=0;j<n;++j)widest=max(widest,float(CG_Text_Width_Ext(lines[j].text,scale,0,font)));
            x=align*max(0.f,room-lead-(newLine?0.f:widest));
            if(*first)CG_Text_Paint_Ext(x,base-line*.25f,firstScale,firstScale,textColor,first,0,0,0,font);
            const bool trailing = !*first && p.alignment == 2;
            const float iconX = trailing ? rect.w - iconWidth : x + lead + gap;
            trap_R_SetColor(iconColor);
            CG_DrawPic(iconX,base-glyph,flip?-iconWidth:iconWidth,glyph,shown.shader);
            trap_R_SetColor(NULL);
            for(int j=0;j<n;++j){
                const float length = CG_Text_Width_Ext(lines[j].text,scale,0,font);
                const float indent = newLine ? 0.f : trailing ? x : iconX + iconWidth + gap;
                const float offset = newLine ? align * max(0.f, rect.w - length) :
                                     p.alignment == 3 ? 0.f : align * (widest - length);
                CG_Text_Paint_Ext(indent+offset,base+line*(j+int(newLine)-.25f),scale,scale,
                                  textColor,lines[j].text,0,0,0,font);
            }
            edge+=downward?step:-step;
            continue;
        }
        if (*first) {
            CG_Text_Paint_Ext(x, y + 12, textScaleX, textScale, textColor, first, 0, 0, ITEM_TEXTSTYLE_SHADOWED, font);
            x += CG_Text_Width_Ext(first, textScaleX, 0, font) + 2;
        }
        trap_R_SetColor(iconColor);
        const float width = aspect * size;
        CG_DrawPic(x, y, flip ? -width : width, size, shown.shader);
        trap_R_SetColor(NULL);
        CG_Text_Paint_Ext(x + width + 2, y + 12, textScaleX, textScale, textColor, message, 0, 0, ITEM_TEXTSTYLE_SHADOWED, font);
        right=max(right,x+width+2+CG_Text_Width_Ext(message,textScaleX,0,font)+4.f);
        ++rows;
        y += downward?pitch:-pitch;

    }
    if(rows){
        const float top=downward?start:y+pitch;
        const float end=downward?bottom+(rows-1)*pitch:bottom;
        XmodHud::SetCaptureHint(id,{left,top,max(1.f,right-left),end-top});
    }
}
void CG_DrawPMItems(void) {
    CG_DrawIconFeed();
    if(XmodHud::EditorSamples())return;
    for (int i = 0; i < PopupChannelCount; ++i)
        if (popupLists[i].displayed) DrawPopupChannel(popupChannels[i], i);
}

static void DrawBigPopup(const pmListItemBig_t &item, float opacity) {
    XmodHud::ComponentScope scope("pickup_feed");
    const auto &p = XmodHud::ActiveProfile().items[XmodHud::FindComponent("pickup_feed")];
    vec4_t color = {1, 1, 1, opacity};
    XmodHud::Rect frame;
    if (p.placement.legacyFrame && XmodHud::BeginComponentFrame("pickup_feed", frame)) {
        auto *font = &cgs.media.legacyHudMono;
        const float side = min(frame.w, frame.h * .8f);
        vec4_t iconColor;
        Vector4Copy(color, iconColor);
        if (p.tint) {
            Vector4Copy(p.mainColor, iconColor);
            iconColor[3] *= opacity;
        }
        trap_R_SetColor(iconColor);
        CG_DrawPic(frame.w - side, 0, side, side, item.shader);
        trap_R_SetColor(NULL);
        const float available = frame.w - side;
        if (available > 0) {
            const float size = .22f * p.scale;
            const float scale = size * min(1.f, available / max(1, CG_Text_Width_Ext(item.message, size, 0, font)));
            const float width = CG_Text_Width_Ext(item.message, scale, 0, font);
            CG_Text_Paint_Ext(available - width, frame.h * .9f, scale, scale, color, item.message, 0, 0, 0, font);
        }
        return;
    }
    const float right = Ccg_WideX(SCREEN_WIDTH);
    trap_R_SetColor(color);
    CG_DrawPic(right - 56, 270, 48, 48, item.shader);
    trap_R_SetColor(NULL);
    const float width = CG_Text_Width_Ext(item.message, .22f, 0, &cgs.media.limboFont2);
    CG_Text_Paint_Ext(right - 4 - width, 326, .22f, .24f, color, item.message, 0, 0, 0, &cgs.media.limboFont2);
}

void CG_DrawPMItemsBig(void) {
    if(XmodHud::EditorSamples())return;
    if (!cg_pmWaitingListBig || BigPopupFiltered(cg_pmWaitingListBig->type)) return;
    const auto &item = *cg_pmWaitingListBig;
    const int elapsed = cg.time - item.time - CG_TimeForBigPopup(item.type) - PM_WAITTIME_BIG;
    const int fade = PM_FADETIME_BIG;
    if (elapsed > 0 && elapsed >= fade) return;
    DrawBigPopup(item, elapsed <= 0 ? 1.f : 1.f - float(elapsed) / fade);
}

void CG_DrawPopupSample(const char *id) {
    if (!strcmp(id, "pickup_feed")) {
        pmListItemBig_t sample = {};
        if (!BigPopupFiltered(PM_SKILL) && (BigPopupFiltered(PM_RANK) || (cg.time/2500)%2)) {
            sample.shader = cgs.media.skillPics[SK_BATTLE_SENSE];
            Q_strncpyz(sample.message, "Increased Battle Sense skill to level 2!", sizeof(sample.message));
        } else if (!BigPopupFiltered(PM_RANK)) {
            sample.shader = rankicons[1][0].shader;
            Q_strncpyz(sample.message, "Promoted to rank Corporal!", sizeof(sample.message));
        } else {
            sample.shader=cgs.media.pmImages[PM_MESSAGE];
            Q_strncpyz(sample.message,"All promotions filtered",sizeof(sample.message));
        }
        DrawBigPopup(sample, 1.f);
        return;
    }
    for (int i = 0; i < PopupChannelCount; ++i)
        if (!strcmp(id, popupChannels[i])) DrawPopupChannel(id, i, true);
}

const char* CG_GetPMItemText( centity_t* cent ) {
    const int type = cent->currentState.effect1Time;
    const int index = cent->currentState.effect3Time;
    if ((type == PM_MINES || type == PM_TEAM) && (index < 0 || index >= MAX_CLIENTS)) return NULL;
    if (type == PM_OBJECTIVE || (type == PM_CONSTRUCTION && cent->currentState.effect2Time == -1)) {
        if (index < 0 || index >= MAX_CSSTRINGS) return NULL;
    } else if (type == PM_CONSTRUCTION || type == PM_DESTRUCTION) {
        if (index < 0 || index >= MAX_OID_TRIGGERS) return NULL;
    }
	switch( type ) {
		case PM_CONSTRUCTION:
			switch( cent->currentState.effect2Time ) {
				case -1:
					return CG_ConfigString( CS_STRINGS + cent->currentState.effect3Time );
				case 0:
					return va( CG_TranslateString("%s has been constructed."), CG_ConfigString( CS_OID_TRIGGERS + cent->currentState.effect3Time ) );
			}
			break;
		case PM_DESTRUCTION:
			switch( cent->currentState.effect2Time ) {
				case 0:
					return va( CG_TranslateString("%s has been damaged."), CG_ConfigString( CS_OID_TRIGGERS + cent->currentState.effect3Time ) );
				case 1:
					return va( CG_TranslateString("%s has been destroyed."), CG_ConfigString( CS_OID_TRIGGERS + cent->currentState.effect3Time ) );
			}
			break;
		case PM_MINES:
			// CHRUKER: b009 - Prevent spectators from being informed when a mine is spotted
			if( cgs.clientinfo[cg.clientNum].team == TEAM_SPECTATOR ) {
				return NULL;
			}
			if( cgs.clientinfo[cg.clientNum].team == cent->currentState.effect2Time ) {
				return NULL;
			}
            {
                const char *place = BG_GetLocationString(cent->currentState.origin);
                return place && *place ? va(CG_TranslateString("Spotted by %s^7 at %s"), cgs.clientinfo[index].name, place) :
                                         va(CG_TranslateString("Spotted by %s"), cgs.clientinfo[index].name);
            }
		case PM_OBJECTIVE:
			switch( cent->currentState.density ) {
				case 0:
					return va( CG_TranslateString("%s have stolen %s!"), cent->currentState.effect2Time == TEAM_ALLIES ? "Allies" : "Axis", CG_ConfigString( CS_STRINGS + cent->currentState.effect3Time ));
				case 1:
					return va( CG_TranslateString("%s have returned %s!"), cent->currentState.effect2Time == TEAM_ALLIES ? "Allies" : "Axis", CG_ConfigString( CS_STRINGS + cent->currentState.effect3Time ));
			}
			break;
		case PM_TEAM:
			switch( cent->currentState.density ) {
				case 0: // joined
					{
						const char* teamstr = NULL;
						switch( cent->currentState.effect2Time ) {
							case TEAM_AXIS:
								teamstr = "Axis team";
								break;
							case TEAM_ALLIES:
								teamstr = "Allied team";
								break;
							default:
								teamstr = "Spectators";
								break;
						}

						return va( CG_TranslateString("%s^7 has joined the %s^7!"), cgs.clientinfo[cent->currentState.effect3Time].name, teamstr );
					}
				case 1:
					return va( CG_TranslateString("%s^7 disconnected"), cgs.clientinfo[cent->currentState.effect3Time].name );
			}
	}

	return NULL;
}

void CG_PlayPMItemSound( centity_t *cent )
{
	switch( cent->currentState.effect1Time ) {
		case PM_DYNAMITE:
			switch( cent->currentState.effect2Time ) {
				case 0:
					if( cent->currentState.teamNum == TEAM_AXIS )
						CG_SoundPlaySoundScript( "axis_hq_dynamite_planted", NULL, -1, qtrue );
					else
						CG_SoundPlaySoundScript( "allies_hq_dynamite_planted", NULL, -1, qtrue );
					break;
				case 1:
					if( cent->currentState.teamNum == TEAM_AXIS )
						CG_SoundPlaySoundScript( "axis_hq_dynamite_defused", NULL, -1, qtrue );
					else
						CG_SoundPlaySoundScript( "allies_hq_dynamite_defused", NULL, -1, qtrue );
					break;
			}
			break;
		case PM_MINES:
			// CHRUKER: b009 - Prevent spectators from being informed when a mine is spotted
			if( cgs.clientinfo[cg.clientNum].team == TEAM_SPECTATOR ) {
				break;
			}
			if( cgs.clientinfo[cg.clientNum].team != cent->currentState.effect2Time ) {
				// inverted teams
				if( cent->currentState.effect2Time == TEAM_AXIS ) {
					CG_SoundPlaySoundScript( "allies_hq_mines_spotted", NULL, -1, qtrue );
				} else {
					CG_SoundPlaySoundScript( "axis_hq_mines_spotted", NULL, -1, qtrue );
				}
			}
			break;
		case PM_OBJECTIVE:
			switch( cent->currentState.density ) {
				case 0:
					if( cent->currentState.effect2Time == TEAM_AXIS )
						CG_SoundPlaySoundScript( "axis_hq_objective_taken", NULL, -1, qtrue );
					else
						CG_SoundPlaySoundScript( "allies_hq_objective_taken", NULL, -1, qtrue );
					break;
				case 1:
					if( cent->currentState.effect2Time == TEAM_AXIS )
						CG_SoundPlaySoundScript( "axis_hq_objective_secure", NULL, -1, qtrue );
					else
						CG_SoundPlaySoundScript( "allies_hq_objective_secure", NULL, -1, qtrue );
					break;
			}
			break;
		default:
			break;
	}
}

qhandle_t CG_GetPMItemIcon( centity_t* cent ) {
    if (cent->currentState.effect1Time < 0 || cent->currentState.effect1Time >= PM_NUM_TYPES) return 0;
	switch( cent->currentState.effect1Time ) {
        case PM_TEAM:
            if (cent->currentState.effect2Time == TEAM_AXIS) return cgs.media.axisFlag;
            if (cent->currentState.effect2Time == TEAM_ALLIES) return cgs.media.alliedFlag;
            return cgs.media.limboSpectator;
        case PM_DESTRUCTION:
		case PM_CONSTRUCTION:
			if( cent->currentState.density == TEAM_AXIS ) {
				return cgs.media.pmImageAxisConstruct;
			}
			return cgs.media.pmImageAlliesConstruct;
		case PM_MINES:
			if( cent->currentState.effect2Time == TEAM_AXIS ) {
				return cgs.media.pmImageAlliesMine;
			}
			return cgs.media.pmImageAxisMine;
		default:
			return cgs.media.pmImages[cent->currentState.effect1Time];
	}

	return 0;
}



void CG_DrawKeyHint( rectDef_t* rect, const char* binding ) {
/*	int k1, k2;
	char buffer[256];
	char k[2] = { 0, 0 };
	float w;

	trap_Key_KeysForBinding( binding, &k1, &k2 );

	if( k1 != -1 ) {
		trap_Key_KeynumToStringBuf( k1, buffer, 256 );
		if( strlen( buffer ) != 1 ) {
			if( k2 != -1 ) {
				trap_Key_KeynumToStringBuf( k2, buffer, 256 );
				if( strlen( buffer ) == 1 ) {
					*k = toupper( *buffer );
				}
			}
		} else {
			*k = toupper( *buffer );
		}
	}

	if( !*k ) {
		return;
	}

	CG_DrawPic( rect->x, rect->y, rect->w, rect->h, cgs.media.hintKey );

	w = CG_Text_Width_Ext( k, 0.2f, 0, &cgs.media.limboFont1 );
	CG_Text_Paint_Ext( rect->x + ((rect->w - w) * 0.5f), rect->y + 14, 0.2f, 0.2f, colorWhite, k, 0, 0, 0, &cgs.media.limboFont1 );*/
}
