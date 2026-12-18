#include <bgame/impl.h> 

extern displayContextDef_t *DC;

qboolean	bg_loadscreeninited =	qfalse;
qboolean	bg_loadscreeninteractive;
fontInfo_t	bg_loadscreenfont1;
fontInfo_t	bg_loadscreenfont2;
qhandle_t	bg_axispin;
qhandle_t	bg_alliedpin;
qhandle_t	bg_neutralpin;
qhandle_t	bg_pin;

qhandle_t	bg_filter_pb;
qhandle_t	bg_filter_ff;
qhandle_t	bg_filter_hw;
qhandle_t	bg_filter_lv;
qhandle_t	bg_filter_al;
qhandle_t	bg_filter_bt;

qhandle_t	bg_mappic;

// panel_button_text_t FONTNAME = { SCALEX, SCALEY, COLOUR, STYLE, FONT };

panel_button_text_t missiondescriptionTxt = {
	0.2f, 0.2f,
	{ 0.0f, 0.0f, 0.0f, 1.f },
	0, 0,
	&bg_loadscreenfont2,
};

panel_button_text_t missiondescriptionHeaderTxt = {
	0.2f, 0.2f,
	{ 0.0f, 0.0f, 0.0f, 0.8f },
	 0,ITEM_ALIGN_CENTER,
	&bg_loadscreenfont2,
};

panel_button_text_t campaignpheaderTxt = {
	0.2f, 0.2f,
	{ 1.0f, 1.0f, 1.0f, 0.6f },
	0, 0,
	&bg_loadscreenfont2,
};

panel_button_text_t campaignpTxt = {
	0.30f, 0.30f,
	{ 1.0f, 1.0f, 1.0f, 0.6f },
	0, 0,
	&bg_loadscreenfont2,
};

panel_button_text_t loadScreenMeterBackTxt = {
	0.22f, 0.22f,
	{ 0.1f, 0.1f, 0.1f, 0.8f },
	 0, ITEM_ALIGN_CENTER,
	&bg_loadscreenfont2,
};

panel_button_t loadScreenMap = {
	"gfx/loading/camp_map",
	NULL,
	{ 0, 0, 440, 480 },	// shouldn't this be square?? // Gordon: no, the map is actually WIDER that tall, which makes it even worse...
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	NULL,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/	
	BG_PanelButtonsRender_Img,
	NULL,
};

panel_button_t loadScreenBack = {
	"gfx/loading/camp_side",
	NULL,
	{ 440, 0, 200, 480 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	NULL,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/	
	BG_PanelButtonsRender_Img,
	NULL,
};

panel_button_t loadScreenPins = {
	NULL,
	NULL,
	{ 0, 0, 640, 480 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	NULL,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/	
	CG_LoadPanel_RenderCampaignPins,
	NULL,
};

panel_button_t missiondescriptionPanelHeaderText = {
	NULL,
	"***TOP SECRET***",
	{ 440, 72, 200, 32 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	&missiondescriptionHeaderTxt,	/* font		*/
	NULL,					/* keyDown	*/
	NULL,					/* keyUp	*/
	BG_PanelButtonsRender_Text,
	NULL,
};

panel_button_t missiondescriptionPanelText = {
	NULL,
	NULL,
	{ 460, 84, 160, 232 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	&missiondescriptionTxt,	/* font		*/
	NULL,					/* keyDown	*/
	NULL,					/* keyUp	*/
	CG_LoadPanel_RenderMissionDescriptionText,
	NULL,
};

panel_button_t campaignheaderPanelText = {
	NULL,
	NULL,
	{ 456, 24, 152, 232 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	&campaignpheaderTxt,	/* font		*/
	NULL,					/* keyDown	*/
	NULL,					/* keyUp	*/
	CG_LoadPanel_RenderCampaignTypeText,
	NULL,
};

panel_button_t campaignPanelText = {
	NULL,
	NULL,
	{ 464, 40, 152, 232 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	&campaignpTxt,			/* font		*/
	NULL,					/* keyDown	*/
	NULL,					/* keyUp	*/
	CG_LoadPanel_RenderCampaignNameText,
	NULL,
};

panel_button_t loadScreenMeterBack = {
	"gfx/loading/progressbar_back",
	NULL,
	{ 440+26, 480-30+1, 200-56, 20 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	NULL,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/	
	BG_PanelButtonsRender_Img,
	NULL,
};

panel_button_t loadScreenMeterBack2 = {
	"gfx/loading/progressbar",
	NULL,
	{ 440+26, 480-30+1, 200-56, 20 },
	{ 1, 255, 0, 0, 255, 0, 0, 0 },
	NULL,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/	
	CG_LoadPanel_RenderLoadingBar,
	NULL,
};

panel_button_t loadScreenMeterBackText = {
	NULL,
	"LOADING",
	{ 440+28, 480-28+12+1, 200-56-2, 16 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	&loadScreenMeterBackTxt,	/* font		*/
	NULL,						/* keyDown	*/
	NULL,						/* keyUp	*/	
	BG_PanelButtonsRender_Text,
	NULL,
};

panel_button_t* loadpanelButtons[] = {
	&loadScreenMap, &loadScreenBack,


	&missiondescriptionPanelText, &missiondescriptionPanelHeaderText,

	&campaignheaderPanelText, &campaignPanelText,

	&loadScreenMeterBack, &loadScreenMeterBack2, &loadScreenMeterBackText,

	&loadScreenPins,

	NULL,
};

/*
================
CG_DrawConnectScreen
================
*/

const char* CG_LoadPanel_GameTypeName( gametype_t gt ) {
	switch( gt ) {
		case GT_SINGLE_PLAYER:
			return "Single Player";
		case GT_COOP:
			return "Co-op";
		case GT_WOLF:
			return "Objective";
		case GT_WOLF_STOPWATCH:
			return "Stopwatch";
		case GT_WOLF_CAMPAIGN:
			return "Campaign";
		case GT_WOLF_LMS:
			return "Last Man Standing";
		case GT_WOLF_MAPVOTE:
			return "Map Voting";
		case GT_WOLF_TDM: return "Team Deathmatch";
		case GT_WOLF_DM: return "Deathmatch";
		default:
			break;
	}

	return "Invalid";
}

static float loadPanelWidth() { return Ccg_WideX(640); }
static float loadPanelHeight() { return cgs.glconfig.vidHeight; }
static displayContextDef_t &loadPanelContext() { return *DC; }
#include <bgame/loadpanel_layout.h>

static void drawMissionPin(float x, float y, qhandle_t shader, bool current)
{
    // Some custom arenas omit map coordinates. Keep their name in the list.
    if (x <= 0 && y <= 0) return;
    const float px = Com_Clamp(9, theaterSize - 9, theaterSize * x / 1024.f);
    const float py = Com_Clamp(9, theaterSize - 9, theaterSize * y / 1024.f);
    if (current)
        DC->drawRect(panelX(theaterX + px - 9), panelY(theaterY + py - 9),
                     18 * panelScale(), 18 * panelScale(), panelScale(), tceModernAmber);
    CG_DrawPic(panelX(theaterX + px - 6), panelY(theaterY + py - 6),
               12 * panelScale(), 12 * panelScale(), shader);
}

static void drawMissionList(bool campaign, const char *title)
{
    const int count = campaign ? cgs.campaignData.mapCount : (cgs.arenaInfoLoaded ? 1 : 0);
    const int axisWins = atoi(CG_ConfigString(CS_ROUNDSCORES1));
    const int alliedWins = atoi(CG_ConfigString(CS_ROUNDSCORES2));
    TCE_ModernText(586, 99, .18f, 226, tceModernAmber,
                   campaign ? "CAMPAIGN MAP" : "MISSION MAP", 1);
    const char *name = campaign ? DC->nameForCampaign() : CG_LoadPanel_GameTypeName(cgs.gametype);
    if (name && *name) TCE_ModernText(586, 124, .28f, 226, tceModernWhite, name, 1);
    const float step = count > 6 ? 15.f : 21.f;
    qhandle_t currentPin = 0;
    const arenaInfo_t *currentArena = NULL;
    for (int i = 0; i < count; ++i) {
        const auto &arena = campaign ? cgs.campaignData.arenas[i] : cgs.arenaData;
        const bool current = !campaign || i == cgs.currentCampaignMap;
        const int bit = 1 << i;
        qhandle_t pin = campaign && (axisWins & bit) ? bg_axispin :
                        campaign && (alliedWins & bit) ? bg_alliedpin : bg_neutralpin;
        if (current) {
            currentPin = pin;
            currentArena = &arena;
        } else {
            drawMissionPin(arena.mappos[0], arena.mappos[1], pin, false);
        }
        const float y = 137 + i * step;
        if (current) {
            TCE_ModernPanel(582, y, 234, step, .96f);
            DC->fillRect(panelX(582), panelY(y), 2 * panelScale(), step * panelScale(), tceModernAmber);
        }
        const float centerY = y + step * .5f;
        CG_DrawPic(panelX(590), panelY(centerY - 6), 12 * panelScale(), 12 * panelScale(), pin);
        TCE_ModernText(608, centerY + 4, .21f, 202, current ? tceModernWhite : tceModernMuted,
                       *arena.longname ? arena.longname : title, current);
    }
    if (currentArena)
        drawMissionPin(currentArena->mappos[0], currentArena->mappos[1], currentPin, true);
    if (campaign && count <= 6 && cgs.currentCampaignMap >= 0 && cgs.currentCampaignMap < count)
        TCE_ModernText(586, 275, .17f, 226, tceModernMuted,
                       va("MISSION %d OF %d", cgs.currentCampaignMap + 1, count), 0);
}

static int drawServerRules(const char *info, float top, bool measureOnly = false, float *height = NULL)
{
    const bool lives = cgs.gametype != GT_WOLF_LMS &&
                       (atoi(Info_ValueForKey(info, "g_alliedmaxlives")) ||
                        atoi(Info_ValueForKey(info, "g_axismaxlives")) ||
                        atoi(Info_ValueForKey(info, "g_maxlives")));
    const char *heavy = Info_ValueForKey(info, "g_heavyWeaponRestriction");
    const bool restricted = *heavy && atoi(heavy) != 100;
    const struct { const char *label; qhandle_t icon; int classicX; bool enabled; } rules[] = {
        { "Friendly fire", bg_filter_ff, 461, atoi(Info_ValueForKey(info, "g_friendlyfire")) != 0 },
        { "Anti-lag", bg_filter_al, 575, atoi(Info_ValueForKey(info, "g_antilag")) != 0 },
        { "Team balance", bg_filter_bt, 604, atoi(Info_ValueForKey(info, "g_balancedteams")) != 0 },
        { "Limited lives", bg_filter_lv, 489, lives },
        { "Weapon limits", bg_filter_hw, 546, restricted },
        { "PunkBuster", bg_filter_pb, 518, atoi(Info_ValueForKey(info, "sv_punkbuster")) != 0 }
    };
    float rowHeight = 15.f;
    if (cg_uiStyle.integer) {
        for (const auto &rule : rules) {
            if (!rule.enabled) continue;
            const panelTextBox_t box = panelTextBox(rule.label, .16f, 77, 0);
            rowHeight = max(rowHeight, box.ascent+box.descent+2.f);
        }
    }
    int slot = 0;
    for (const auto &rule : rules) {
        if (!rule.enabled) continue;
        if (measureOnly) { ++slot; continue; }
        if (!cg_uiStyle.integer) {
            CG_DrawPic(cgs.wideXoffset + rule.classicX, 417, 16, 16, rule.icon);
            continue;
        }
        const float x = 526 + (slot % 3) * 96;
        const float y = top + (slot / 3) * rowHeight;
        const panelTextBox_t box = panelTextBox(rule.label, .16f, 77, 0);
        CG_DrawPic(panelX(x), panelY(y+(rowHeight-13.f)*.5f), 13*panelScale(), 13*panelScale(), rule.icon);
        TCE_ModernText(x+16, y+(rowHeight-box.ascent-box.descent)*.5f+box.ascent,
                       .16f, 77, tceModernMuted, rule.label, 0);
        ++slot;
    }
    if (height) *height = ((slot+2)/3)*rowHeight;
    return slot;
}

static void drawClassicLoadPanel(const char *info) {
    CG_FillRect(-10, -10, Ccg_WideX(SCREEN_WIDTH) + 20, 490, colorBlack);
    BG_PanelButtonsRender(loadpanelButtons);
    const float center = 540 + cgs.wideXoffset;
    if (*info) {
        vec4_t tint = { 1.f, 1.f, 1.f, .6f };
        CG_Text_Paint_Centred_Ext(center, 322, .22f, .22f, tint, XMOD_titlex, 0, 0, 0, &bg_loadscreenfont1);
        const char *host = Info_ValueForKey(info, "sv_hostname");
        CG_Text_Paint_Centred_Ext(center, 340, .2f, .2f, colorWhite, *host ? host : "ETHost", 0, 26, 0, &bg_loadscreenfont2);
        for (int i = 0; i < MAX_MOTDLINES; ++i) {
            const char *line = CG_ConfigString(CS_CUSTMOTD + i);
            if (!*line) continue;
            CG_Text_Paint_Centred_Ext(center, 354 + 10 * i, .2f, .2f, colorWhite, line, 0, 26, 0, &bg_loadscreenfont2);
        }
        drawServerRules(info, 417);
    }
    if (!*cgs.rawmapname) return;
    const float x = 16 + cgs.wideXoffset;
    trap_R_SetColor(colorBlack);
    CG_DrawPic(x + 1, 3, 192, 144, bg_mappic);
    trap_R_SetColor(NULL);
    CG_DrawPic(x, 2, 192, 144, bg_mappic);
    CG_DrawPic(x + 80, 8, 20, 20, bg_pin);
}

static void drawModernServerInfo(const char *buffer, float extra) {
    TCE_ModernPanel(509, 300, 319, 167+extra, .96f);
    char host[MAX_INFO_VALUE];
    Q_strncpyz(host, Info_ValueForKey(buffer, "sv_hostname"), sizeof(host));
    if (!*host) Q_strncpyz(host, "ETHost", sizeof(host));
    TCE_ModernText(526, 320, .18f, 56, tceModernAmber, "SERVER", 1);
    TCE_ModernText(586, 320, .22f, 226, tceModernWhite, host, 1);
    const panelTextBox_t caption = panelTextBox("SERVER", .18f, 56, 1);
    const panelTextBox_t hostname = panelTextBox(host, .22f, 226, 1);
    const char *motdLines[MAX_MOTDLINES];
    int count = 0;
    float ascent = 0.f, descent = 0.f;
    for (int i=0; i<MAX_MOTDLINES; ++i) {
        const char *motd = CG_ConfigString(CS_CUSTMOTD+i);
        if (!*motd) continue;
        motdLines[count++] = motd;
        const panelTextBox_t box = panelTextBox(motd, .17f, 286, 0);
        ascent=max(ascent, box.ascent); descent=max(descent, box.descent);
    }
    const char *stage = *cg.infoScreenText ? cg.infoScreenText : "Loading game assets";
    int used=0, expected=0;
    trap_GetHunkData(&used, &expected);
    const float progress=TCE_ModernProgress(used, expected);
    const char *detail=progress < 0 ? "Preparing assets" : va("%d%%", int(progress*100));
    const panelLoadMeterLayout_t meter=panelLoadMeterLayout(stage, detail, extra);
    float ruleHeight = 0.f;
    drawServerRules(buffer, 0, true, &ruleHeight);
    const float ruleTop = meter.top-4-ruleHeight;
    const float firstBaseline = 320+max(caption.descent, hostname.descent)+2+ascent;
    const float lineStep = max(10.5f, ascent+descent+2.f);
    const int visible = firstBaseline+descent <= ruleTop-3
        ? min(count, max(0, int((ruleTop-3-descent-firstBaseline)/lineStep)+1)) : 0;
    for (int i=0; i<visible; ++i) {
        char line[MAX_STRING_CHARS];
        Q_strncpyz(line, motdLines[i], sizeof(line));
        if (i==visible-1 && visible<count) Q_strcat(line, sizeof(line), "...");
        TCE_ModernText(526, firstBaseline+i*lineStep, .17f, 286, tceModernMuted, line, 0);
    }
    drawServerRules(buffer, ruleTop);
    TCE_LoadMeter(stage, progress, detail, extra);
}

static void drawModernLoadPanel(const char *buffer) {
    const bool campaign = cgs.gametype == GT_WOLF_CAMPAIGN && cgs.campaignInfoLoaded;
    const char *title = cgs.rawmapname;
    if (cgs.arenaInfoLoaded && *cgs.arenaData.longname)
        title = cgs.arenaData.longname;
    else if (campaign && cgs.currentCampaignMap >= 0 && cgs.currentCampaignMap < cgs.campaignData.mapCount &&
             *cgs.campaignData.arenas[cgs.currentCampaignMap].longname)
        title = cgs.campaignData.arenas[cgs.currentCampaignMap].longname;
    char heading[MAX_STRING_CHARS];
    if (*cgs.rawmapname && Q_stricmp(title, cgs.rawmapname))
        Com_sprintf(heading, sizeof(heading), "%s   /   %s", XMOD_title, cgs.rawmapname);
    else
        Q_strncpyz(heading, XMOD_title, sizeof(heading));
    TCE_LoadHeader(heading, *title ? title : "Preparing mission");
    TCE_LoadMaps(bg_mappic);
    drawMissionList(campaign, title);

    const float extra = panelLowerExtraHeight();
    TCE_ModernPanel(24, 300, 475, 167+extra, .96f);
    TCE_ModernText(38, 322, .19f, 446, tceModernAmber, "MISSION BRIEFING", 1);
    const char *description = campaign ? DC->descriptionForCampaign() :
                              cgs.gametype == GT_WOLF_LMS ? cgs.arenaData.lmsdescription : cgs.arenaData.description;
    char mission[MAX_STRING_CHARS];
    Q_strncpyz(mission, description ? description : "", sizeof(mission));
    for (char *ch = mission; *ch; ++ch) if (*ch == '*') *ch = '\n';
    TCE_ModernParagraph(38, 343, .22f, 446, 14, 9, tceModernWhite, mission, 457+extra);

    drawModernServerInfo(buffer, extra);
}

void CG_DrawConnectScreen( qboolean interactive, qboolean forcerefresh ) {
	static qboolean inside = qfalse;
	char buffer[1024];

	bg_loadscreeninteractive = interactive;

	if( !DC ) {
		return;
	}

	if( inside ) {
		return;
	}

	inside = qtrue;

	registerLoadPanelFonts(cg_uiStyle.integer != 0);
	if( !bg_loadscreeninited ) {
		trap_Cvar_Set( "ui_connecting", "0" );


		bg_axispin =	DC->registerShaderNoMip( "gfx/loading/pin_axis" );
		bg_alliedpin =	DC->registerShaderNoMip( "gfx/loading/pin_allied" );
		bg_neutralpin =	DC->registerShaderNoMip( "gfx/loading/pin_neutral" );
		bg_pin =		DC->registerShaderNoMip( "gfx/loading/pin_shot" );
				

		bg_filter_pb =	DC->registerShaderNoMip( "ui/assets/filter_pb" );
		bg_filter_ff =	DC->registerShaderNoMip( "ui/assets/filter_ff" );
		bg_filter_hw =	DC->registerShaderNoMip( "ui/assets/filter_weap" );
		bg_filter_lv =	DC->registerShaderNoMip( "ui/assets/filter_lives" );
		bg_filter_al =	DC->registerShaderNoMip( "ui/assets/filter_antilag" );
		bg_filter_bt =	DC->registerShaderNoMip( "ui/assets/filter_balance" );


		bg_mappic =		0;

		BG_PanelButtonsSetup( loadpanelButtons );
		C_PanelButtonsSetup( loadpanelButtons, cgs.wideXoffset );  // widescreen offset

		bg_loadscreeninited = qtrue;
	}

    DC->getConfigString(CS_SERVERINFO, buffer, sizeof(buffer));
    if (!bg_mappic && *cgs.rawmapname) {
        bg_mappic = DC->registerShaderNoMip(va("levelshots/%s", cgs.rawmapname));
        if (!bg_mappic) bg_mappic = DC->registerShaderNoMip("levelshots/unknownmap");
    }
    if (cg_uiStyle.integer) drawModernLoadPanel(buffer);
    else drawClassicLoadPanel(buffer);
    if (interactive) DC->drawHandlePic(DC->cursorx,DC->cursory,32,32,DC->Assets.cursor);

	if( forcerefresh ) {
		DC->updateScreen();
	}

	inside = qfalse;
}

void CG_LoadPanel_RenderLoadingBar( panel_button_t* button ) {
	int hunkused, hunkexpected;
	float frac;

	trap_GetHunkData( &hunkused, &hunkexpected );

	if( hunkexpected <= 0 ) {
		return;
	}

	frac = hunkused/(float)hunkexpected;
	if( frac < 0.f ) {
		frac = 0.f;
	}
	if( frac > 1.f ) {
		frac = 1.f;
	}

	CG_DrawPicST( button->rect.x, button->rect.y, button->rect.w * frac, button->rect.h, 0, 0, frac, 1, button->hShaderNormal );
}

void CG_LoadPanel_RenderCampaignTypeText( panel_button_t* button ) {
/*	char buffer[1024];
	const char* str;
	DC->getConfigString( CS_SERVERINFO, buffer, sizeof( buffer ) );
	if( !*buffer ) {
		return;
	}

	str = Info_ValueForKey( buffer, "g_gametype" );
*/
	CG_Text_Paint_Ext( button->rect.x, button->rect.y, button->font->scalex, button->font->scaley, button->font->colour, va( "%s:", CG_LoadPanel_GameTypeName( cgs.gametype ) ), 0, 0, button->font->style, button->font->font );
}


void CG_LoadPanel_RenderCampaignNameText( panel_button_t* button ) {
	const char* cs;
	float w;
	//char buffer[1024];
	//int gametype;

	//DC->getConfigString( CS_SERVERINFO, buffer, sizeof( buffer ) );
	//cs = Info_ValueForKey( buffer, "g_gametype" );
	//gametype = atoi(cs);

	if( cgs.gametype == GT_WOLF_CAMPAIGN ) {

		cs = DC->nameForCampaign();
		if( !cs ) {
			return;
		}

		cs = va( "%s %iof%i", cs, cgs.currentCampaignMap+1, cgs.campaignData.mapCount );

		w = CG_Text_Width_Ext( cs, button->font->scalex, 0, button->font->font );
		CG_Text_Paint_Ext( button->rect.x + (button->rect.w - w)*0.5f, button->rect.y, button->font->scalex, button->font->scaley, button->font->colour, cs, 0, 0, 0, button->font->font );

	} else {

		if( !cgs.arenaInfoLoaded ) {
			return;
		}

		w = CG_Text_Width_Ext( cgs.arenaData.longname, button->font->scalex, 0, button->font->font );
		CG_Text_Paint_Ext( button->rect.x + (button->rect.w - w)*0.5f, button->rect.y, button->font->scalex, button->font->scaley, button->font->colour, cgs.arenaData.longname, 0, 0, 0, button->font->font );		
	}
}

void CG_LoadPanel_RenderMissionDescriptionText( panel_button_t* button ) {
	const char* cs;
	char *s, *p;
	char buffer[1024];
	float y;
	//int gametype;

	//DC->getConfigString( CS_SERVERINFO, buffer, sizeof( buffer ) );
	//cs = Info_ValueForKey( buffer, "g_gametype" );
	//gametype = atoi(cs);

//	DC->fillRect( button->rect.x, button->rect.y, button->rect.w, button->rect.h, colorRed );

	if (cgs.gametype == GT_WOLF_DM) {
		cs = "Every player is an opponent. Earn frags to lead the individual standings.";
	} else if (cgs.gametype == GT_WOLF_TDM) {
		cs = "Score points for your team. Use /tdminfo to see the target and scoring rules.";
	} else if( cgs.gametype == GT_WOLF_CAMPAIGN ) {

		cs = DC->descriptionForCampaign();
		if( !cs ) {
			return;
		}

	} else if( cgs.gametype == GT_WOLF_LMS ) {

		//cs = CG_ConfigString( CS_MULTI_MAPDESC3 );

		if( !cgs.arenaInfoLoaded ) {
			return;
		}

		cs = cgs.arenaData.lmsdescription;

	} else {

		if( !cgs.arenaInfoLoaded ) {
			return;
		}

		cs = cgs.arenaData.description;
	}

	Q_strncpyz( buffer, cs, sizeof(buffer) );
	while ((s = strchr(buffer, '*'))) {
		*s = '\n';
	}

	BG_FitTextToWidth_Ext( buffer, button->font->scalex, button->rect.w - 16, sizeof(buffer), button->font->font );

	y = button->rect.y + 12;

	s = p = buffer;
	while(*p) {
		if(*p == '\n') {
			*p++ = '\0';
			DC->drawTextExt( button->rect.x + 4, y, button->font->scalex, button->font->scaley, button->font->colour, s, 0, 0, 0, button->font->font );
			y += 8;
			s = p;
		} else {
			p++; 
		}
	}
}

void CG_LoadPanel_KeyHandling( int key, qboolean down ) {
	if( BG_PanelButtonsKeyEvent( key, down, loadpanelButtons ) ) {
		return;
	}
}

qboolean CG_LoadPanel_ContinueButtonKeyDown( panel_button_t* button, int key ) {
	if( key == K_MOUSE1 ) {
		CG_EventHandling( CGAME_EVENT_GAMEVIEW, qfalse );
		return qtrue;
	}

	return qfalse;
}


void CG_LoadPanel_DrawPin( const char* text, float px, float py, float sx, float sy, qhandle_t shader, float pinsize, float backheight ) {
	float w;
	vec4_t colourFadedBlack = { 0.f, 0.f, 0.f, 0.4f };

	w = DC->textWidthExt( text, sx, 0, &bg_loadscreenfont2 );

	// CHRUKER: b049 - Correct placement of the map name
	// Pin half width is 16
	// Pin left margin is 4
	// Pin right margin is 0
	// Text margin is 4
	if( px + 20 + w > 440 ) {
		// x - pinhwidth (16) - pin left margin (4) - w - text margin (4) => x - w - 24
		DC->fillRect( px - w - 24 + 2, py - (backheight/2.f) + 2, 24 + w, backheight, colourFadedBlack );
		DC->fillRect( px - w - 24, py - (backheight/2.f), 24 + w, backheight, colorBlack );
	} else {
		// Width = pinhwidth (16) + pin right margin (0) + w + text margin (4) = 20 + w
		DC->fillRect( px + 2, py - (backheight/2.f) + 2, 20 + w, backheight, colourFadedBlack );
		DC->fillRect( px, py - (backheight/2.f), 20 + w, backheight, colorBlack );
	}

	DC->drawHandlePic( px - pinsize, py - pinsize, pinsize * 2.f, pinsize * 2.f, shader );

	if( px + 20 + w > 440 ) {
		// x - pinhwidth (16) - pin left margin (4) - w => x - w - 20
		DC->drawTextExt( px - w - 20, py + 4, sx, sy, colorWhite, text, 0, 0, 0, &bg_loadscreenfont2 );
	} else {
		// x + pinhwidth (16) + pin right margin (0) => x + 16
		DC->drawTextExt( px + 16, py + 4, sx, sy, colorWhite, text, 0, 0, 0, &bg_loadscreenfont2 );
	} // b049
}

void CG_LoadPanel_RenderCampaignPins( panel_button_t* button ) {
	int i;
	qhandle_t shader;
	/*char buffer[1024];
	char *s;
	int gametype;

	DC->getConfigString( CS_SERVERINFO, buffer, sizeof( buffer ) );
	s = Info_ValueForKey( buffer, "g_gametype" );
	gametype = atoi(s);*/

	if( cgs.gametype == GT_WOLF_STOPWATCH || cgs.gametype == GT_WOLF_LMS || cgs.gametype == GT_WOLF || cgs.gametype == GT_WOLF_MAPVOTE || cgs.gametype == GT_WOLF_TDM || cgs.gametype == GT_WOLF_DM ) {
		float px, py;

		if( !cgs.arenaInfoLoaded ) {
			return;
		}

		px = ( cgs.arenaData.mappos[0] / 1024.f ) * 440.f;
		py = ( cgs.arenaData.mappos[1] / 1024.f ) * 480.f;

		CG_LoadPanel_DrawPin( cgs.arenaData.longname, px, py, 0.22f, 0.25f, bg_neutralpin, 16.f, 16.f );
	} else {
		if( !cgs.campaignInfoLoaded ) {
			return;
		}

		for( i = 0; i < cgs.campaignData.mapCount; i++ ) {
			float px, py;

			cg.teamWonRounds[1] = atoi( CG_ConfigString( CS_ROUNDSCORES1 ) );
			cg.teamWonRounds[0] = atoi( CG_ConfigString( CS_ROUNDSCORES2 ) );

			if( cg.teamWonRounds[1] & (1 << i) ) {
				shader = bg_axispin;
			} else if( cg.teamWonRounds[0] & (1 << i) ) {
				shader = bg_alliedpin;
			} else {
				shader = bg_neutralpin;
			}

			px = ( cgs.campaignData.arenas[i].mappos[0] / 1024.f ) * 440.f;
			py = ( cgs.campaignData.arenas[i].mappos[1] / 1024.f ) * 480.f;

			CG_LoadPanel_DrawPin( cgs.campaignData.arenas[i].longname, px, py, 0.22f, 0.25f, shader, 16.f, 16.f );
		}
	}
}
