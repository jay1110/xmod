#include "hud_runtime.h"
#include <bgame/impl.h> 

#define NUM_PM_STACK_ITEMS	32
#define MAX_VISIBLE_ITEMS	CG_PopupNumPopups()

#define NUM_PM_STACK_ITEMS_BIG 8 // Gordon: we shouldn't need many of these

typedef struct pmStackItem_s pmListItem_t;
typedef struct pmStackItemBig_s pmListItemBig_t;

struct pmStackItem_s {
	popupMessageType_t		type;
	qboolean				inuse;
	int						time;
	char					message[128];
	qhandle_t				shader;
	int						flag;

	char                    first[MAX_NAME_LENGTH + 3];
	pmListItem_t*			next;
};

struct pmStackItemBig_s {
	popupMessageBigType_t	type;
	qboolean				inuse;
	int						time;
	char					message[128];
	qhandle_t				shader;

	pmListItemBig_t*		next;
};

pmListItem_t		cg_pmStack[NUM_PM_STACK_ITEMS];
pmListItem_t*		cg_pmOldList;
pmListItem_t*		cg_pmWaitingList;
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
int CG_PopupNumPopups();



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
		? va(popup.defused ? "Defused at %s." : "Planted at %s.", name)
		: (popup.defused ? "Dynamite defused." : "Dynamite planted.");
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

void CG_InitPM( void ) {
	pendingDynamiteCount = 0;
	memset( &cg_pmStack,	0, sizeof( cg_pmStack ) );
	memset( &cg_pmStackBig, 0, sizeof( cg_pmStackBig ) );

	cg_pmOldList =			NULL;
	cg_pmWaitingList =		NULL;
	cg_pmWaitingListBig =	NULL;
}

/*
=================
CG_PopupNumPopups
=================
*/
int CG_PopupNumPopups() {
	if( cg_numPopups.integer < 0 )
		return 0;
	else if( cg_numPopups.integer > 20 )
		return 20;
	else
		return cg_numPopups.integer;
}

/*
================
CG_PopupFadeTime
================
*/
int CG_PopupFadeTime() {
    const float custom=XmodHud::CustomFeedTime("killfeed",2,-1);if(custom>=0)return static_cast<int>(custom);
	if( cg_popupFadeTime.integer < 0 )
		return 0;
	else if( cg_popupFadeTime.integer > 5000 )
		return 5000;
	else
		return cg_popupFadeTime.integer;
}

/*
================
CG_PopupFadeTime
================
*/
int CG_PopupWaitTime() {
    const float custom=XmodHud::CustomFeedTime("killfeed",1,-1);if(custom>=0)return static_cast<int>(custom);
	if( cg_popupWaitTime.integer < 0 )
		return 0;
	else if( cg_popupWaitTime.integer > 4000 )
		return 4000;
	else
		return cg_popupWaitTime.integer;
}

// Jaybird - Customize these
#define PM_FADETIME CG_PopupFadeTime()	// 2500 default
#define PM_WAITTIME CG_PopupWaitTime()	// 2000 default

#define PM_FADETIME_BIG (int)XmodHud::CustomFeedTime("pickup_feed",2,1000)
#define PM_WAITTIME_BIG (int)XmodHud::CustomFeedTime("pickup_feed",1,3500)

int CG_TimeForPopup( popupMessageType_t type ) {
    const float custom=XmodHud::CustomFeedTime("killfeed",0,-1);if(custom>=0)return static_cast<int>(custom);
	// Jaybird - cg_popupTime
	if( cg_popupTime.integer < 0 )
		return 0;
	else if( cg_popupTime.integer > 2000 )
		return 2000;
	else
		return cg_popupTime.integer;
}

int CG_TimeForBigPopup( popupMessageBigType_t type ) {
	return static_cast<int>(XmodHud::CustomFeedTime("pickup_feed",0,2500));
}

void CG_AddToListFront( pmListItem_t** list, pmListItem_t* item ) {
	item->next = *list;
	*list = item;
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
	pmListItem_t* listItem;
	pmListItem_t* lastItem;
	pmListItemBig_t* listItem2;

	if ((listItem = cg_pmWaitingList)) {
		int t = (CG_TimeForPopup( listItem->type ) + listItem->time);
		if( cg.time > t ) {
			if( listItem->next ) {
				// there's another item waiting to come on, so move to old list
				cg_pmWaitingList = listItem->next;
				cg_pmWaitingList->time = cg.time; // set time we popped up at

				CG_AddToListFront( &cg_pmOldList, listItem );
			} else {
				if( cg.time > t + PM_WAITTIME + PM_FADETIME ) {
					// we're gone completely
					cg_pmWaitingList = NULL;
					listItem->inuse = qfalse;
					listItem->next = NULL;
				} else {
					// just sit where we are, no pressure to do anything...
				}
			}
		}
	}

	listItem = cg_pmOldList;
	lastItem = NULL;
	while( listItem ) {
		int t = (CG_TimeForPopup( listItem->type ) + listItem->time + PM_WAITTIME + PM_FADETIME);
		if( cg.time > t ) {
			// nuke this, and everything below it (though there shouldn't BE anything below us anyway)
			pmListItem_t* next;

			if( !lastItem ) {
				// we're the top of the old list, so set to NULL
				cg_pmOldList = NULL;
			} else {
				lastItem->next = NULL;
			}

			do {
				next = listItem->next;

				listItem->next = NULL;
				listItem->inuse = qfalse;

			} while ((listItem = next));
			

			break;
		}

		lastItem = listItem;
		listItem = listItem->next;
	}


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
				if( cg.time > t + PM_WAITTIME + PM_FADETIME ) {
					// we're gone completely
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

pmListItem_t* CG_FindFreePMItem( void ) {
	pmListItem_t* listItem;
	pmListItem_t* lastItem;

	int i = 0;
	for( ; i < NUM_PM_STACK_ITEMS; i++ ) {
		if( !cg_pmStack[i].inuse ) {
			return &cg_pmStack[i];
		}
	}

	// no totally free items, so just grab the last item in the oldlist
	if ((lastItem = listItem = cg_pmOldList)) {
		while( listItem->next ) {
			lastItem = listItem;
			listItem = listItem->next;			
		}

		if( lastItem == cg_pmOldList ) {
			cg_pmOldList = NULL;
		} else {
			lastItem->next = NULL;
		}

		listItem->inuse = qfalse;

		return listItem;
	} else {
		// there is no old list... PANIC!
		return NULL;
	}
}

void CG_AddPMItem(popupMessageType_t type, const char *message, qhandle_t shader, int flags,
                  const char *first, const char *second) {
	pmListItem_t* listItem;
	char* end;

	if( !message || !*message ) {
		return;
	}
	if (type < 0 || type >= PM_NUM_TYPES) {
		CG_Printf("Invalid popup type: %d\n", type);
		return;
	}

	listItem = CG_FindFreePMItem();

	if( !listItem ) {
		return;
	}

	if( shader ) {
		listItem->shader = shader;
	} else {
		listItem->shader = cgs.media.pmImages[type];
	}

    listItem->next = NULL;
    Q_strncpyz(listItem->first, first ? first : "", sizeof(listItem->first));
	listItem->flag = flags;
	listItem->inuse = qtrue;
	listItem->type = type;
	Q_strncpyz( listItem->message, message, sizeof( cg_pmStack[0].message ) );

	// rain - moved this: print and THEN chop off the newline, as the
	// console deals with newlines perfectly.  We do chop off the newline
	// at the end, if any, though.
	if (listItem->message[strlen(listItem->message) - 1] == '\n')
		listItem->message[strlen(listItem->message) - 1] = 0;

	trap_Print( va( "%s\n", listItem->message ) );

	// rain - added parens
	while ((end = strchr(listItem->message, '\n'))) {
		*end = '\0';
	}

	// rain - don't eat popups for empty lines
	if (!*listItem->message) {
        listItem->inuse = qfalse;
        return;
    }
    if (first)
        Q_strncpyz(listItem->message, second ? second : "", sizeof(listItem->message));

	if( !cg_pmWaitingList ) {
		cg_pmWaitingList = listItem;
		listItem->time = cg.time;
	} else {
		pmListItem_t* loop = cg_pmWaitingList;
		while( loop->next ) {
			loop = loop->next;
		}

		loop->next = listItem;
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

void CG_AddPMItemBig( popupMessageBigType_t type, const char* message, qhandle_t shader ) {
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

#define PM_ICON_SIZE_NORMAL 20
#define PM_ICON_SIZE_SMALL 12
static void DrawPopupChannel(const char *id,int channel) {
    const auto &p=XmodHud::ActiveProfile().items[XmodHud::FindComponent(id)];
    if(!p.visible)return;
    XmodHud::ComponentScope hudScope(id);
    XmodHud::Rect rect={};
    if(channel&&!XmodHud::InitialRect(XmodHud::FindComponent(id),rect))return;
    const int count = CG_PopupNumPopups();
    const int size = p.iconSize?p.iconSize:(cg_drawSmallPopupIcons.integer ? PM_ICON_SIZE_SMALL : PM_ICON_SIZE_NORMAL);
    const int pitch=max(size,12)+2;
    // Lower the feed while keeping its bottom edge above the status HUD.
    float y = cg_drawSmallPopupIcons.integer ? 360.f : 356.f;
    if (cg.snap->ps.persistant[PERS_RESPAWNS_LEFT] >= 0)
        y -= 20;

    fontInfo_t *font = cg_uiStyle.integer ? &cgs.media.popupFont : &cgs.media.limboFont2;
    const float textScale = cg_uiStyle.integer ? .2f : .18f;
    // Match physical glyph proportions even if a client supplies unequal axis scales.
    const float pixelScaleX = cgs.screenXScale * (Ccg_Is43Screen() ? 1.f : cgs.r43da);
    const float textScaleX = pixelScaleX > 0.f ? textScale * cgs.screenYScale / pixelScaleX : textScale;
    if(channel)y=rect.y+rect.h-size;
    const float left=channel?rect.x:4.f;
    if(p.newestFirst){
        int total=0;
        for(pmListItem_t *it=cg_pmWaitingList;it && total<count && (!p.rows || total<p.rows);it=it==cg_pmWaitingList?cg_pmOldList:it->next)
            ++total;
        y-=max(0,total-1)*pitch;
    }
    const float start=y;
    const float bottom=y+max(size,16);
    float right=4;
    int rows=0;
    pmListItem_t *item = cg_pmWaitingList;
    for (int i = 0; item && i < count && (!p.rows || rows<p.rows); ++i) {
        const int group=item->type==PM_DEATH?1:
            (item->type==PM_MESSAGE||item->type==PM_TEAM)?3:2;
        if(channel>0&&channel<4&&channel!=group){
            item=i==0?cg_pmOldList:item->next;
            continue;
        }
        const int fadeStart = item->time + CG_TimeForPopup(item->type) + PM_WAITTIME;
        const int fadeTime = PM_FADETIME;
        float alpha = 1.f;
        if (cg.time > fadeStart)
            alpha = fadeTime > 0 ? Com_Clamp(0.f, 1.f, 1.f - float(cg.time - fadeStart) / fadeTime) : 0.f;
        vec4_t textColor = {1.f, 1.f, 1.f, alpha};
        vec4_t iconColor = {1.f, item->flag == 2 ? 0.f : 1.f, item->flag ? 0.f : 1.f, alpha};
        if(p.plainIcons)iconColor[1]=iconColor[2]=1.f;
        float x = left;
        if(channel==4){
            x+=rows*(size+2);
            trap_R_SetColor(iconColor);
            CG_DrawPic(x,y,size,size,item->shader);
            trap_R_SetColor(NULL);
            right=x+size;
            ++rows;
            item=i==0?cg_pmOldList:item->next;
            continue;
        }
        if (item->first[0]) {
            CG_Text_Paint_Ext(x, y + 12, textScaleX, textScale, textColor, item->first, 0, 0, ITEM_TEXTSTYLE_SHADOWED, font);
            x += CG_Text_Width_Ext(item->first, textScaleX, 0, font) + 2;
        }
        trap_R_SetColor(iconColor);
        const float width = item->first[0] && item->shader != cgs.media.pmImages[PM_DEATH] ? 2 * size : size;
        CG_DrawPic(x, y, width, size, item->shader);
        trap_R_SetColor(NULL);
        CG_Text_Paint_Ext(x + width + 2, y + 12, textScaleX, textScale, textColor, item->message, 0, 0, ITEM_TEXTSTYLE_SHADOWED, font);
        right=max(right,x+width+2+CG_Text_Width_Ext(item->message,textScaleX,0,font)+4.f);
        ++rows;
        y += p.newestFirst?pitch:-pitch;
        item = i == 0 ? cg_pmOldList : item->next;
    }
    if(rows){
        const float top=channel==4||p.newestFirst?start:y+pitch;
        const float end=p.newestFirst?bottom+(rows-1)*pitch:bottom;
        XmodHud::SetCaptureHint(id,{left,top,max(1.f,right-left),end-top});
    }
}
void CG_DrawPMItems(void) {
    if(!cg_pmWaitingList)return;
    const char *channels[]={"killfeed","popup_2","popup_3","popup_4","icon_feed"};
    for(int i=0;i<5;i++)DrawPopupChannel(channels[i],i);
}

void CG_DrawPMItemsBig( void ) {
    XmodHud::ComponentScope hudScope("pickup_feed");
	vec4_t colour = { 0.f, 0.f, 0.f, 1.f };
	vec4_t colourText = { 1.f, 1.f, 1.f, 1.f };
	float t;
	float y = 270;
	float w;

	if( !cg_pmWaitingListBig ) {
		return;
	}

	t = cg_pmWaitingListBig->time + CG_TimeForBigPopup( cg_pmWaitingListBig->type ) + PM_WAITTIME_BIG;
	if( cg.time > t ) {
		colourText[3] = colour[3] = 1 - ((cg.time - t) / (float)PM_FADETIME_BIG);
	}

	trap_R_SetColor( colourText );
	CG_DrawPic( Ccg_WideX(SCREEN_WIDTH) - 56, y, 48, 48, cg_pmWaitingListBig->shader );
	trap_R_SetColor( NULL );


	w = CG_Text_Width_Ext( cg_pmWaitingListBig->message, 0.22f, 0, &cgs.media.limboFont2 );
	CG_Text_Paint_Ext( Ccg_WideX(SCREEN_WIDTH) - 4 - w, y + 56, 0.22f, 0.24f, colourText, cg_pmWaitingListBig->message, 0, 0, 0, &cgs.media.limboFont2 );
}

const char* CG_GetPMItemText( centity_t* cent ) {
	switch( cent->currentState.effect1Time ) {
		case PM_CONSTRUCTION:
			switch( cent->currentState.effect2Time ) {
				case -1:
					return CG_ConfigString( CS_STRINGS + cent->currentState.effect3Time );
				case 0:
					return va( "%s has been constructed.", CG_ConfigString( CS_OID_TRIGGERS + cent->currentState.effect3Time ) );
			}
			break;
		case PM_DESTRUCTION:
			switch( cent->currentState.effect2Time ) {
				case 0:
					return va( "%s has been damaged.", CG_ConfigString( CS_OID_TRIGGERS + cent->currentState.effect3Time ) );
				case 1:
					return va( "%s has been destroyed.", CG_ConfigString( CS_OID_TRIGGERS + cent->currentState.effect3Time ) );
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
			return va( "Spotted by %s^7 at %s", cgs.clientinfo[cent->currentState.effect3Time].name, BG_GetLocationString( cent->currentState.origin ) );
		case PM_OBJECTIVE:
			switch( cent->currentState.density ) {
				case 0:
					return va( "%s have stolen %s!", cent->currentState.effect2Time == TEAM_ALLIES ? "Allies" : "Axis", CG_ConfigString( CS_STRINGS + cent->currentState.effect3Time ));
				case 1:
					return va( "%s have returned %s!", cent->currentState.effect2Time == TEAM_ALLIES ? "Allies" : "Axis", CG_ConfigString( CS_STRINGS + cent->currentState.effect3Time ));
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

						return va( "%s^7 has joined the %s^7!", cgs.clientinfo[cent->currentState.effect3Time].name, teamstr );
					}
				case 1:
					return va( "%s^7 disconnected", cgs.clientinfo[cent->currentState.effect3Time].name );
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
	switch( cent->currentState.effect1Time ) {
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
