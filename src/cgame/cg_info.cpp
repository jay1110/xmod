// cg_info.c -- display information while data is being loading

#include <bgame/impl.h> 

/*
===================
CG_DrawLoadingIcons
===================
*/
/*static void CG_DrawLoadingIcons( void ) {
	int		n;
	int		x, y;

	// JOSEPH 5-2-00 Per MAXX
	return;
	
	for( n = 0; n < loadingPlayerIconCount; n++ ) {
		x = 16 + n * 78;
		y = 324;
		CG_DrawPic( x, y, 64, 64, loadingPlayerIcons[n] );
	}

	for( n = 0; n < loadingItemIconCount; n++ ) {
		y = 400;
		if( n >= 13 ) {
			y += 40;
		}
		x = 16 + n % 13 * 48;
		CG_DrawPic( x, y, 32, 32, loadingItemIcons[n] );
	}
}*/


/*
======================
CG_LoadingString

======================
*/
void CG_LoadingString( const char *s ) {
	Q_strncpyz( cg.infoScreenText, s, sizeof( cg.infoScreenText ) );

	if(s && *s)
		CG_Printf(va("LOADING... %s\n",s));	//----(SA)	added so you can see from the console what's going on

	// Arnout: no need for this
	//trap_UpdateScreen();
}

/*
====================
CG_DrawInformation

Draw all the status / pacifier stuff during level loading
====================
*/
void CG_DrawInformation( qboolean forcerefresh ) {
	static int lastcalled = 0;

	if( lastcalled && (trap_Milliseconds() - lastcalled < 500) ) {
		return;
	}
	lastcalled = trap_Milliseconds();

	if( cg.snap ) {
		return;		// we are in the world, no need to draw information
	}

	// ETLegacy: erase widescreen areas with black bars to avoid flickering
	if( !cgs.dbShowing ) {
		if( !cgs.media.backTileShader ) {
			cgs.media.backTileShader = trap_R_RegisterShaderNoMip( "gfx/2d/backtile" );
		}
		if( cgs.glconfig.windowAspect != RATIO43 ) {
			float xoffset = Ccg_WideXoffset() * cgs.screenXScale * cgs.r43da;
			trap_R_DrawStretchPic( 0, 0, xoffset, cgs.glconfig.vidHeight, 0, 0, 1, 1, cgs.media.backTileShader );  // left side
			trap_R_DrawStretchPic( cgs.glconfig.vidWidth - xoffset, 0, xoffset, cgs.glconfig.vidHeight, 0, 0, 1, 1, cgs.media.backTileShader );  // right side
		}
	}

	CG_DrawConnectScreen( qfalse, forcerefresh );

	// OSP - Server MOTD window
/*	if(cg.motdWindow == NULL) {
		CG_createMOTDWindow();
	}
	if(cg.motdWindow != NULL) {
		CG_windowDraw();
	}*/
	// OSP*/
}


void CG_ShowHelp_On(int *status)
{
	int milli = trap_Milliseconds();

	if(*status == SHOW_SHUTDOWN && milli < cg.fadeTime) {
		cg.fadeTime = int( 2 * milli + STATS_FADE_TIME - cg.fadeTime );
	} else if(*status != SHOW_ON) {
		cg.fadeTime = int( milli + STATS_FADE_TIME );
	}

	*status = SHOW_ON;
}

void CG_ShowHelp_Off(int *status)
{
	if(*status != SHOW_OFF) {
		int milli = trap_Milliseconds();

		if(milli < cg.fadeTime) {
			cg.fadeTime = int( 2 * milli + STATS_FADE_TIME - cg.fadeTime );
		} else {
			cg.fadeTime = int( milli + STATS_FADE_TIME );
		}

		*status = SHOW_SHUTDOWN;
	}
}


// Demo playback key catcher support
void CG_DemoClick(int key, qboolean down)
{
	int milli = trap_Milliseconds();

	// Avoid active console keypress issues
	if(!down && !cgs.fKeyPressed[key]){
		return;
	}

	cgs.fKeyPressed[key] = down;

	switch(key)
	{
		case K_ESCAPE:
			CG_ShowHelp_Off(&cg.demohelpWindow);
			CG_keyOff_f();
			return;

		case K_TAB:
			if(down) CG_ScoresDown_f();
			else CG_ScoresUp_f();
			return;

		// Help info
		case K_BACKSPACE:
			if(!down) {
				if(cg.demohelpWindow != SHOW_ON) {
					CG_ShowHelp_On(&cg.demohelpWindow);
				} else {
					CG_ShowHelp_Off(&cg.demohelpWindow);
				}
			}
			return;

		// Screenshot keys
		case K_F11:
			if(!down) trap_SendConsoleCommand(va("screenshot%s\n", ((cg_useScreenshotJPEG.integer)?"JPEG":"")));
			return;
		case K_F12:
			if(!down) CG_autoScreenShot_f();
			return;

		// Window controls
		case K_SHIFT:
		case K_CTRL:
		case K_MOUSE4:
			cgs.fResize = down;
			return;
		case K_MOUSE1:
			cgs.fSelect = down;
			return;
		case K_MOUSE2:
			if(!down) CG_mvSwapViews_f();	// Swap the window with the main view
			return;
		case K_INS:
		case K_KP_PGUP:
			if(!down) CG_mvShowView_f();	// Make a window for the client
			return;
		case K_DEL:
		case K_KP_PGDN:
			if(!down) CG_mvHideView_f();	// Delete the window for the client
			return;
		case K_MOUSE3:
			if(!down) CG_mvToggleView_f();	// Toggle a window for the client
			return;

		// Third-person controls
		case K_ENTER:
			if(!down) {
				trap_Cvar_Set("cg_thirdperson", ((cg_thirdPerson.integer == 0) ? "1" : "0"));
			}
			return;
		case K_UPARROW:
			if(milli > cgs.thirdpersonUpdate) {
				float range = cg_thirdPersonRange.value;

				cgs.thirdpersonUpdate = milli + DEMO_THIRDPERSONUPDATE;
				range -= ((range >= 4*DEMO_RANGEDELTA) ? DEMO_RANGEDELTA : (range - DEMO_RANGEDELTA));
				trap_Cvar_Set("cg_thirdPersonRange", va("%f", range));
			}
			return;
		case K_DOWNARROW:
			if(milli > cgs.thirdpersonUpdate) {
				float range = cg_thirdPersonRange.value;

				cgs.thirdpersonUpdate = milli + DEMO_THIRDPERSONUPDATE;
				range += ((range >= 120*DEMO_RANGEDELTA) ? 0 : DEMO_RANGEDELTA);
				trap_Cvar_Set("cg_thirdPersonRange", va("%f", range));
			}
			return;
		case K_RIGHTARROW:
			if(milli > cgs.thirdpersonUpdate) {
				float angle = cg_thirdPersonAngle.value - DEMO_ANGLEDELTA;

				cgs.thirdpersonUpdate = milli + DEMO_THIRDPERSONUPDATE;
				if(angle < 0) angle += 360.0f;
				trap_Cvar_Set("cg_thirdPersonAngle", va("%f", angle));
			}
			return;
		case K_LEFTARROW:
			if(milli > cgs.thirdpersonUpdate) {
				float angle = cg_thirdPersonAngle.value + DEMO_ANGLEDELTA;

				cgs.thirdpersonUpdate = milli + DEMO_THIRDPERSONUPDATE;
				if(angle >= 360.0f) angle -= 360.0f;
				trap_Cvar_Set("cg_thirdPersonAngle", va("%f", angle));
			}
			return;

		// Timescale controls
		case K_KP_5:
		case K_KP_INS:
		case K_SPACE:
			if(!down) {
				trap_Cvar_Set("timescale", "1");
				cgs.timescaleUpdate = cg.time + 1000;
			}
			return;
		case K_KP_DOWNARROW:
			if(!down) {
				float tscale = cg_timescale.value;

				if(tscale <= 1.1f) {
					if(tscale > 0.1f) tscale -= 0.1f;
				} else tscale -= 1.0;
				trap_Cvar_Set("timescale", va("%f", tscale));
				cgs.timescaleUpdate = cg.time + (int)(1000.0f * tscale);
			}
			return;
		case K_MWHEELDOWN:
			if(!cgs.fKeyPressed[K_SHIFT]) {
				if(!down) CG_ZoomOut_f();
				return;
			}	// Roll over into timescale changes
		case K_KP_LEFTARROW:
			if(!down && cg_timescale.value > 0.1f) {
				trap_Cvar_Set("timescale", va("%f", cg_timescale.value - 0.1f));
				cgs.timescaleUpdate = cg.time + (int)(1000.0f * cg_timescale.value - 0.1f);
			}
			return;
		case K_KP_UPARROW:
			if(!down) {
				trap_Cvar_Set("timescale", va("%f", cg_timescale.value + 1.0f));
				cgs.timescaleUpdate = cg.time + (int)(1000.0f * cg_timescale.value + 1.0f);
			}
			return;
		case K_MWHEELUP:
			if(!cgs.fKeyPressed[K_SHIFT]) {
				if(!down) CG_ZoomIn_f();
				return;
			}	// Roll over into timescale changes
		case K_KP_RIGHTARROW:
			if(!down) {
				trap_Cvar_Set("timescale", va("%f", cg_timescale.value + 0.1f));
				cgs.timescaleUpdate = cg.time + (int)(1000.0f * cg_timescale.value + 0.1f);
			}
			return;

		// AVI recording controls
		case K_F1:
			if(down) cgs.aviDemoRate = demo_avifpsF1.integer;
			else trap_Cvar_Set("cl_avidemo", demo_avifpsF1.string);
			return;
		case K_F2:
			if(down) cgs.aviDemoRate = demo_avifpsF2.integer;
			else trap_Cvar_Set("cl_avidemo", demo_avifpsF2.string);
			return;
		case K_F3:
			if(down) cgs.aviDemoRate = demo_avifpsF3.integer;
			else trap_Cvar_Set("cl_avidemo", demo_avifpsF3.string);
			return;
		case K_F4:
			if(down) cgs.aviDemoRate = demo_avifpsF4.integer;
			else trap_Cvar_Set("cl_avidemo", demo_avifpsF4.string);
			return;
		case K_F5:
			if(down) cgs.aviDemoRate = demo_avifpsF5.integer;
			else trap_Cvar_Set("cl_avidemo", demo_avifpsF5.string);
			return;
	}
}



//
// Color/font info used for all overlays (below)
//
struct statsPalette_t {
	vec4_t bg;
	vec4_t border;
	vec4_t title;
	vec4_t view;
	vec4_t titleBorder;
	vec4_t viewBorder;
	vec4_t heading;
	vec4_t subheading;
	vec4_t text;
};

static const statsPalette_t &statsPalette() {
	static const statsPalette_t classic = {
		{ 0.0f, 0.0f, 0.0f, 0.6f } /* bg */,
		{ 0.5f, 0.5f, 0.5f, 0.5f } /* border */,
		{ 0.16f, 0.2f, 0.17f, 0.8f } /* title */,
		{ 0.16f, 0.2f, 0.17f, 0.8f } /* view */,
		{ 0.1f, 0.1f, 0.1f,  0.2f } /* titleBorder */,
		{ 0.2f, 0.2f, 0.2f,  0.4f } /* viewBorder */,
		{ 0.6f, 0.6f, 0.6f,  1.0f } /* heading */,
		{ 0.6f, 0.6f, 0.4f,  1.0f } /* subheading */,
		{ 0.625f, 0.625f, 0.6f,  1.0f } /* text */
	};
	static const statsPalette_t modern = {
		{ .025f, .037f, .050f, .92f } /* bg */,
		{ .29f, .35f, .39f, .72f } /* border */,
		{ .075f, .105f, .14f, .95f } /* title */,
		{ .05f, .075f, .1f, .92f } /* view */,
		{ .65f, .50f, .24f, .70f } /* titleBorder */,
		{ .6f, .5f, .31f, .8f } /* viewBorder */,
		{ .94f, .96f, .99f, 1.f } /* heading */,
		{ .98f, .76f, .34f, 1.f } /* subheading */,
		{ .89f, .92f, .95f, 1.f } /* text */
	};
	return cg_uiStyle.integer ? modern : classic;
}

#define FONT_HEADER			&cgs.media.limboFont1
#define FONT_SUBHEADER		&cgs.media.limboFont1_lo
#define FONT_TEXT			&cgs.media.limboFont2




#define VD_X	4
#define VD_Y	78
#define VD_SCALE_X_HDR	0.25f
#define VD_SCALE_Y_HDR	0.30f
#define VD_SCALE_X_NAME	0.30f
#define VD_SCALE_Y_NAME	0.30f

static void drawStatsBorder(float x, float y, float w, float h, const vec4_t color) {
	if (cg_uiStyle.integer) CG_FillRect(x, y+h-1, w, 1, color);
	else CG_DrawRect(x, y, w, h, 1, color);
}

qboolean CG_ViewingDraw()
{
	statsPalette_t colors = statsPalette();
	if(cg.mvTotalClients < 1) {
		return(qfalse);

	} else {
		int w, wTag;
		int tSpacing = 15;		// Should derive from CG_Text_Height_Ext
		int pID = cg.mvCurrentMainview->mvInfo & MV_PID;
		char *viewInfo = "Viewing:";

		wTag = CG_Text_Width_Ext(viewInfo, VD_SCALE_X_HDR, 0, FONT_HEADER);
		w = wTag + 3 + CG_Text_Width_Ext(cgs.clientinfo[pID].name, VD_SCALE_X_NAME, 0, FONT_TEXT);

		CG_DrawRect(VD_X - 2, VD_Y, w + 7, tSpacing + 4, 1, colors.viewBorder);
		CG_FillRect(VD_X - 2, VD_Y, w + 7, tSpacing + 4, colors.view);

		CG_Text_Paint_Ext(VD_X, VD_Y + tSpacing,			// x, y
						  VD_SCALE_X_HDR, VD_SCALE_Y_HDR,	// scale_x, scale_y
						  colors.subheading,
						  viewInfo,
						  0.0f, 0,
						  ITEM_TEXTSTYLE_SHADOWED,
						  FONT_HEADER);

		CG_Text_Paint_Ext(VD_X + wTag + 5, VD_Y + tSpacing,	// x, y
						  VD_SCALE_X_NAME, VD_SCALE_Y_NAME,	// scale_x, scale_y
						  colors.text,
						  cgs.clientinfo[pID].name,
						  0.0f, 0,
						  ITEM_TEXTSTYLE_SHADOWED,
						  FONT_TEXT);

		return(qtrue);
	}
}



#define GS_X	(166 + cgs.wideXoffset)
#define GS_Y	10
#define GS_W	308

// Use the same column positions for proportional text as for its headings.
static void drawStatCells(int x, int y, const int *columns, int count, const char *text,
                          float scale, vec4_t color, fontInfo_t *font) {
	char field[MAX_STRING_TOKENS];
	for (int i = 0; i < count; ++i) {
		const char *end = strchr(text, '\t');
		int length = end ? int(end - text) : int(strlen(text));
		Q_strncpyz(field, text, min(length + 1, int(sizeof(field))));
		float cellScale = scale;
		int width = CG_Text_Width_Ext(field, scale, 0, font);
		int available = columns[i + 1] - columns[i] - 3;
		if (width > available) cellScale *= float(available) / width;
		CG_Text_Paint_Ext(x + columns[i], y, cellScale, scale, color, field, 0, 0, 0, font);
		if (!end) break;
		text = end + 1;
	}
}

static const int weaponColumns[] = { 0, 66, 119, 181, 210, 250, 300 };
static const int rankColumns[] = { 0, 82, 300 };
static const int skillColumns[] = { 0, 84, 124, 210, 300 };
static const int topShotColumns[] = { 0, 60, 113, 175, 207, 305 };

void CG_GameStatsDraw()
{
	if(cgs.gamestats.show == SHOW_OFF) {
		return;

	} else {
		int i, x = GS_X + 4, y = GS_Y, h;
		gameStats_t *gs = &cgs.gamestats;

		statsPalette_t colors = statsPalette();





		// Main header
		int hStyle			= ITEM_TEXTSTYLE_SHADOWED;
		float hScale		= cg_uiStyle.integer ? .21f : .16f;
		float hScaleY		= 0.21f;
		fontInfo_t *hFont	= FONT_HEADER;

		// Sub header
		int hStyle2			= 0;
		float hScale2		= cg_uiStyle.integer ? .21f : .16f;
		float hScaleY2		= 0.20f;
		fontInfo_t *hFont2	= FONT_SUBHEADER;


		// Text settings
		int tStyle			= ITEM_TEXTSTYLE_SHADOWED;
		int tSpacing		= 9;		// Should derive from CG_Text_Height_Ext
		float tScale		= 0.19f;
		fontInfo_t *tFont	= FONT_TEXT;


		float diff = cgs.gamestats.fadeTime - cg.time;


		// FIXME: Should compute this beforehand
		h = 2 + tSpacing + 2 +								// Header
			2 + 2 + tSpacing + 2 +							// Stats columns
			1 +												// Stats + extra
			tSpacing * ((gs->cWeapons > 0) ? gs->cWeapons : 1) +
			tSpacing * ((gs->fHasStats) ? 3 : 0) +
			((cgs.gametype == GT_WOLF_LMS) ? 0 :
				(
					4 + 2 * tSpacing +								// Rank/XP
					1 + tSpacing + 
					4 + 2 * tSpacing +								// Skill columns
					1 +												// Skillz
					tSpacing * ((gs->cSkills > 0) ? gs->cSkills : 1)
				)
			) +
			2;

		// Fade-in effects
		if(diff > 0.0f) {
			float scale = (diff / STATS_FADE_TIME);

			if(cgs.gamestats.show == SHOW_ON) {
				scale = 1.0f - scale;
			}

			colors.bg[3] *= scale;
			colors.title[3] *= scale;
			colors.border[3] *= scale;
			colors.titleBorder[3] *= scale;
			colors.heading[3] *= scale;
			colors.text[3] *= scale;

			y -= int( h * (1.0f - scale) );

		} else if(cgs.gamestats.show == SHOW_SHUTDOWN) {
			cgs.gamestats.show = SHOW_OFF;
			return;
		}

		CG_DrawRect(GS_X, y, GS_W, h, 1, colors.border);
		CG_FillRect(GS_X, y, GS_W, h, colors.bg);



		// Header
		CG_FillRect(GS_X, y, GS_W, tSpacing+4, colors.title);
		drawStatsBorder(GS_X, y, GS_W, tSpacing + 4, colors.titleBorder);

		y += 1;
		y += tSpacing;
		CG_Text_Paint_Ext(x, y, hScale, hScaleY, colors.heading, "PLAYER STATS", 0.0f, 0, hStyle, hFont);
		y += 3;

		y += 2;



		// Weapon stats
		y += 2;
		CG_FillRect(GS_X, y, GS_W, tSpacing + 3, colors.title);
		drawStatsBorder(GS_X, y, GS_W, tSpacing + 3, colors.titleBorder);

		y += 1 + tSpacing;
		CG_Text_Paint_Ext(x, y, hScale2, hScaleY2, colors.heading, "Weapon", 0.0f, 0, hStyle2, hFont2);
		x += 66;
		CG_Text_Paint_Ext(x, y, hScale2, hScaleY2, colors.heading, "Accuracy", 0.0f, 0, hStyle2, hFont2);
		x += 53;
		CG_Text_Paint_Ext(x, y, hScale2, hScaleY2, colors.heading, "Hits / Shots", 0.0f, 0, hStyle2, hFont2);
		x += 62;
		CG_Text_Paint_Ext(x, y, hScale2, hScaleY2, colors.heading, "Kills", 0.0f, 0, hStyle2, hFont2);
		x += 29;
		CG_Text_Paint_Ext(x, y, hScale2, hScaleY2, colors.heading, "Deaths", 0.0f, 0, hStyle2, hFont2);
		x += 40;
		CG_Text_Paint_Ext(x, y, hScale2, hScaleY2, colors.heading, "Headshots", 0.0f, 0, hStyle2, hFont2);

		x = GS_X + 4;
		y += 2;
		
		y += 1;
		if(gs->cWeapons == 0) {
			y += tSpacing;
			CG_Text_Paint_Ext(x, y, tScale, tScale, colors.text, "No weapon info available.", 0.0f, 0, tStyle, tFont);
		} else {
			for(i=0; i<gs->cWeapons; i++) {
				y += tSpacing;
				drawStatCells(x, y, weaponColumns, 6, gs->strWS[i], tScale, colors.text, tFont);
			}

			if(gs->fHasStats) {
				y += tSpacing;
				for(i=0; i<2; i++) {
					y += tSpacing;
					CG_Text_Paint_Ext(x, y, tScale, tScale, colors.text, gs->strExtra[i], 0.0f, 0, tStyle, tFont);
				}
			}
		}


		// No rank/xp/skill info for LMS
		if(cgs.gametype == GT_WOLF_LMS) {
			return;
		}


		// Rank/XP info
		y += tSpacing;
		y += 2;
		CG_FillRect(GS_X, y, GS_W, tSpacing + 3, colors.title);
		drawStatsBorder(GS_X, y, GS_W, tSpacing + 3, colors.titleBorder);

		y += 1 + tSpacing;
		CG_Text_Paint_Ext(x, y, hScale2, hScaleY2, colors.heading, "Rank", 0.0f, 0, hStyle2, hFont2);
		x += 82;
		CG_Text_Paint_Ext(x, y, hScale2, hScaleY2, colors.heading, "XP", 0.0f, 0, hStyle2, hFont2);

		x = GS_X + 4;

		y += 1;
		y += tSpacing;
		drawStatCells(x, y, rankColumns, 2, gs->strRank, tScale, colors.text, tFont);



		// Skill info
		y += tSpacing;
		y += 2;
		CG_FillRect(GS_X, y, GS_W, tSpacing + 3, colors.title);
		drawStatsBorder(GS_X, y, GS_W, tSpacing + 3, colors.titleBorder);

		y += 1 + tSpacing;
		CG_Text_Paint_Ext(x, y, hScale2, hScaleY2, colors.heading, "Skills", 0.0f, 0, hStyle2, hFont2);
		x += 84;
		CG_Text_Paint_Ext(x, y, hScale2, hScaleY2, colors.heading, "Level", 0.0f, 0, hStyle2, hFont2);
		x += 40;
		CG_Text_Paint_Ext(x, y, hScale2, hScaleY2, colors.heading, "XP / Next Level", 0.0f, 0, hStyle2, hFont2);
		if(cgs.gametype == GT_WOLF_CAMPAIGN) {
			x += 86;
			CG_Text_Paint_Ext(x, y, hScale2, hScaleY2, colors.heading, "Medals", 0.0f, 0, hStyle2, hFont2);
		}

		x = GS_X + 4;

		y += 1;
		if(gs->cSkills == 0) {
			y += tSpacing;
			CG_Text_Paint_Ext(x, y, tScale, tScale, colors.text, "No skills acquired!", 0.0f, 0, tStyle, tFont);
		} else {
			for(i=0; i<gs->cSkills; i++) {
				y += tSpacing;
				drawStatCells(x, y, skillColumns, 4, gs->strSkillz[i], tScale, colors.text, tFont);
			}

		}
	}
}

#define TS_X	-20		// spacing from right
#define TS_Y	-60		// spacing from bottom
#define TS_W	308

void CG_TopShotsDraw()
{
	if(cgs.topshots.show == SHOW_OFF) {
		return;

	} else {
		int i, x = Ccg_WideX(SCREEN_WIDTH) + TS_X - TS_W, y = SCREEN_HEIGHT, h;
		topshotStats_t *ts = &cgs.topshots;

		statsPalette_t colors = statsPalette();





		// Main header
		int hStyle			= ITEM_TEXTSTYLE_SHADOWED;
		float hScale		= cg_uiStyle.integer ? .21f : .16f;
		float hScaleY		= 0.21f;
		fontInfo_t *hFont	= FONT_HEADER;

		// Sub header
		int hStyle2			= 0;
		float hScale2		= cg_uiStyle.integer ? .21f : .16f;
		float hScaleY2		= 0.20f;
		fontInfo_t *hFont2	= FONT_SUBHEADER;



		// Text settings
		int tStyle			= ITEM_TEXTSTYLE_SHADOWED;
		int tSpacing		= 9;		// Should derive from CG_Text_Height_Ext
		float tScale		= 0.19f;
		fontInfo_t *tFont	= FONT_TEXT;


		float diff = cgs.topshots.fadeTime - cg.time;


		// FIXME: Should compute this beforehand
		h = 2 + tSpacing + 2 +									// Header
			2 + 2 + tSpacing + 2 +							// Stats columns
			1 +												// Stats + extra
			tSpacing * ((ts->cWeapons > 0) ? ts->cWeapons : 1) +
			1;

		// Fade-in effects
		if(diff > 0.0f) {
			float scale = (diff / STATS_FADE_TIME);

			if(cgs.topshots.show == SHOW_ON) {
				scale = 1.0f - scale;
			}

			colors.bg[3] *= scale;
			colors.title[3] *= scale;
			colors.border[3] *= scale;
			colors.titleBorder[3] *= scale;
			colors.heading[3] *= scale;
			colors.subheading[3] *= scale;
			colors.text[3] *= scale;

			y += int( (TS_Y - h) * scale );

		} else if(cgs.topshots.show == SHOW_SHUTDOWN) {
			cgs.topshots.show = SHOW_OFF;
			return;
		} else {
			y += TS_Y - h;
		}

		CG_DrawRect(x, y, TS_W, h, 1, colors.border);
		CG_FillRect(x, y, TS_W, h, colors.bg);



		// Header
		CG_FillRect(x, y, TS_W, tSpacing+4, colors.title);
		drawStatsBorder(x, y, TS_W, tSpacing + 4, colors.titleBorder);

		y += 1;
		y += tSpacing;
		CG_Text_Paint_Ext(x + 4, y, hScale, hScaleY, colors.heading, "\"TOPSHOT\" ACCURACIES", 0.0f, 0, hStyle, hFont);
		y += 4;



		// Weapon stats
		y += 2;
		CG_FillRect(x, y, TS_W, tSpacing + 3, colors.title);
		drawStatsBorder(x, y, TS_W, tSpacing + 3, colors.titleBorder);

		x += 4;
		y += 1 + tSpacing;
		CG_Text_Paint_Ext(x, y, hScale2, hScaleY2, colors.heading, "Weapon", 0.0f, 0, hStyle2, hFont2);
		x += 60;
		CG_Text_Paint_Ext(x, y, hScale2, hScaleY2, colors.heading, "Accuracy", 0.0f, 0, hStyle2, hFont2);
		x += 53;
		CG_Text_Paint_Ext(x, y, hScale2, hScaleY2, colors.heading, "Hits / Shots", 0.0f, 0, hStyle2, hFont2);
		x += 62;
		CG_Text_Paint_Ext(x, y, hScale2, hScaleY2, colors.heading, "Kills", 0.0f, 0, hStyle2, hFont2);
		x += 32;
		CG_Text_Paint_Ext(x, y, hScale2, hScaleY2, colors.heading, "Player", 0.0f, 0, hStyle2, hFont2);

		x = Ccg_WideX(SCREEN_WIDTH) + TS_X - TS_W + 4;
		y += 1;
		
		if(ts->cWeapons == 0) {
			y += tSpacing;
			CG_Text_Paint_Ext(x, y, tScale, tScale, colors.text, "No qualifying weapon info available.", 0.0f, 0, tStyle, tFont);
		} else {
			for(i=0; i<ts->cWeapons; i++) {
				y += tSpacing;
				drawStatCells(x, y, topShotColumns, 5, ts->strWS[i], tScale, colors.text, tFont);
			}
		}
	}
}



#define DH_X	-20		// spacing from right
#define DH_Y	-60		// spacing from bottom
#define DH_W	148

void CG_DemoHelpDraw()
{
	if(cg.demohelpWindow == SHOW_OFF) {
		return;

	} else {
		const char *help[] = {
			"^nTAB       ^mscores",
			"^nF1-F5     ^mavidemo record",
			"^nF11-F12   ^mscreenshot",
			NULL,
			"^nKP_DOWN   ^mslow down (--)",
			"^nKP_LEFT   ^mslow down (-)",
			"^nKP_UP     ^mspeed up (++)",
			"^nKP_RIGHT  ^mspeed up (+)",
			"^nSPACE     ^mnormal speed",
			NULL,
			"^nENTER     ^mExternal view",
			"^nLFT/RGHT  ^mChange angle",
			"^nUP/DOWN   ^mMove in/out"
		};

		const char *mvhelp[] = {
			NULL,
			"^nMOUSE1    ^mSelect/move view",
			"^nMOUSE2    ^mSwap w/main view",
			"^nMOUSE3    ^mToggle on/off",
			"^nSHIFT     ^mHold to resize",
			"^nKP_PGUP   ^mEnable a view",
			"^nKP_PGDN   ^mClose a view"
		};

		int i, x, y = SCREEN_HEIGHT, w, h;

		statsPalette_t colors = statsPalette();





		// Main header
		int hStyle			= ITEM_TEXTSTYLE_SHADOWED;
		float hScale		= cg_uiStyle.integer ? .21f : .16f;
		float hScaleY		= 0.21f;
		fontInfo_t *hFont	= FONT_HEADER;


		// Text settings
		int tStyle			= ITEM_TEXTSTYLE_SHADOWED;
		int tSpacing		= 9;		// Should derive from CG_Text_Height_Ext
		float tScale		= 0.19f;
		fontInfo_t *tFont	= FONT_TEXT;


		float diff = cg.fadeTime - trap_Milliseconds();


		// FIXME: Should compute this beforehand
		w = DH_W + ((cg.mvTotalClients > 1) ? 12 : 0);
		x = Ccg_WideX(SCREEN_WIDTH) + DH_X - w;
		h = 2 + tSpacing + 2 +									// Header
			2 + 1 +
			tSpacing * (2 + (sizeof(help) + ((cg.mvTotalClients > 1) ? sizeof(mvhelp) : 0)) / sizeof(char *)) +
			2;

		// Fade-in effects
		if(diff > 0.0f) {
			float scale = (diff / STATS_FADE_TIME);

			if(cg.demohelpWindow == SHOW_ON) {
				scale = 1.0f - scale;
			}

			colors.bg[3] *= scale;
			colors.title[3] *= scale;
			colors.border[3] *= scale;
			colors.titleBorder[3] *= scale;
			colors.subheading[3] *= scale;
			colors.text[3] *= scale;

			y += int( (DH_Y - h) * scale );

		} else if(cg.demohelpWindow == SHOW_SHUTDOWN) {
			cg.demohelpWindow = SHOW_OFF;
			return;
		} else {
			y += DH_Y - h;
		}

		CG_DrawRect(x, y, w, h, 1, colors.border);
		CG_FillRect(x, y, w, h, colors.bg);



		// Header
		CG_FillRect(x, y, w, tSpacing + 4, colors.title);
		drawStatsBorder(x, y, w, tSpacing + 4, colors.titleBorder);

		x += 4;
		y += 1;
		y += tSpacing;
		CG_Text_Paint_Ext(x, y, hScale, hScaleY, colors.subheading, "DEMO CONTROLS", 0.0f, 0, hStyle, hFont);
		y += 3;



		// Control info
		for (i=0; i < int( sizeof(help)/sizeof(char*) ); i++) {
			y += tSpacing;
			if(help[i] != NULL) {
				CG_Text_Paint_Ext(x, y, tScale, tScale, colors.text, (char*)help[i], 0.0f, 0, tStyle, tFont);
			}
		}

		if(cg.mvTotalClients > 1) {
			for (i=0; i < int( sizeof(mvhelp)/sizeof(char*) ); i++) {
				y += tSpacing;
				if(mvhelp[i] != NULL) {
					CG_Text_Paint_Ext(x, y, tScale, tScale, colors.text, (char*)mvhelp[i], 0.0f, 0, tStyle, tFont);
				}
			}
		}

		y += tSpacing * 2;
		CG_Text_Paint_Ext(x, y, tScale, tScale, colors.text, "^nBACKSPACE ^mhelp on/off", 0.0f, 0, tStyle, tFont);
	}
}




char *CG_getBindKeyName(const char *cmd, char *buf, int len)
{
	int j;

	for(j=0; j<256; j++) {
		trap_Key_GetBindingBuf(j, buf, len);
		if(*buf == 0) continue;

		if(!Q_stricmp(buf, cmd)) {
			trap_Key_KeynumToStringBuf(j, buf, MAX_STRING_TOKENS);
			Q_strupr(buf);
			return(buf);
		}
	}

	Q_strncpyz(buf, va("(%s)", cmd), len);
	return(buf);
}

typedef struct
{
	char *cmd;
	char *info;
} helpType_t;


#define SH_X	2		// spacing from left
#define SH_Y	155		// spacing from top

void CG_SpecHelpDraw()
{
	if(cg.spechelpWindow == SHOW_OFF) {
		return;

	} else {
		const helpType_t help[] =
		{
			{ "+zoom",		"hold for pointer"		},
			{ "+attack",	"window move/resize"	},
			{ "+sprint",	"hold to resize"		},
			{ "weapnext",	"window on/off"			},
			{ "weapprev",	"swap w/main view"		},
			{ NULL,			NULL					},
			{ "weapalt",	"swingcam toggle"		},
			{ "spechelp",	"help on/off"			}
		};

		int i, x, y = SCREEN_HEIGHT, w, h;
		int len, maxlen = 0;
		char format[MAX_STRING_TOKENS], buf[MAX_STRING_TOKENS];
		char *lines[16];

		statsPalette_t colors = statsPalette();





		// Main header
		int hStyle			= ITEM_TEXTSTYLE_SHADOWED;
		float hScale		= cg_uiStyle.integer ? .21f : .16f;
		float hScaleY		= 0.21f;
		fontInfo_t *hFont	= FONT_HEADER;


		// Text settings
		int tStyle			= ITEM_TEXTSTYLE_SHADOWED;
		int tSpacing		= 9;		// Should derive from CG_Text_Height_Ext
		float tScale		= 0.19f;
		fontInfo_t *tFont	= FONT_TEXT;


		float diff = cg.fadeTime - trap_Milliseconds();


		// FIXME: Should compute all this stuff beforehand
		// Compute required width
		for (i=0; i < int( sizeof(help)/sizeof(helpType_t) ); i++) {
			if(help[i].cmd != NULL) {
				len = strlen(CG_getBindKeyName(help[i].cmd, buf, sizeof(buf)));
				if(len > maxlen) {
					maxlen = len;
				}
			}
		}

		Q_strncpyz(format, va("^2%%%ds ^N%%s", maxlen), sizeof(format));
		for (i=0, maxlen=0; i < int( sizeof(help)/sizeof(helpType_t) ); i++) {
			if(help[i].cmd != NULL) {
				lines[i] = va(format, CG_getBindKeyName(help[i].cmd, buf, sizeof(buf)), help[i].info);
				len = CG_Text_Width_Ext(lines[i], tScale, 0, FONT_TEXT);
				if(len > maxlen) {
					maxlen = len;
				}
			} else {
				lines[i] = NULL;
			}
		}

		w = maxlen + 8;
		x = SH_X;
		y = SH_Y;
		h = 2 + tSpacing + 2 +									// Header
			2 + 1 +
			tSpacing * (sizeof(help) / sizeof(helpType_t)) +
			2;

		// Fade-in effects
		if(diff > 0.0f) {
			float scale = (diff / STATS_FADE_TIME);

			if(cg.spechelpWindow == SHOW_ON) {
				scale = 1.0f - scale;
			}

			colors.bg[3] *= scale;
			colors.title[3] *= scale;
			colors.border[3] *= scale;
			colors.titleBorder[3] *= scale;
			colors.subheading[3] *= scale;
			colors.text[3] *= scale;

			x -= int( w * (1.0f - scale) );

		} else if(cg.spechelpWindow == SHOW_SHUTDOWN) {
			cg.spechelpWindow = SHOW_OFF;
			return;
		}

		CG_DrawRect(x, y, w, h, 1, colors.border);
		CG_FillRect(x, y, w, h, colors.bg);



		// Header
		CG_FillRect(x, y, w, tSpacing + 4, colors.title);
		drawStatsBorder(x, y, w, tSpacing + 4, colors.titleBorder);

		x += 4;
		y += 1;
		y += tSpacing;
		CG_Text_Paint_Ext(x, y, hScale, hScaleY, colors.subheading, "SPECTATOR CONTROLS", 0.0f, 0, hStyle, hFont);
		y += 3;



		// Control info
		for (i=0; i < int( sizeof(help)/sizeof(helpType_t) ); i++) {
			y += tSpacing;
			if(lines[i] != NULL) {
				CG_Text_Paint_Ext(x, y, tScale, tScale, colors.text, lines[i], 0.0f, 0, tStyle, tFont);
			}
		}
	}
}


void CG_DrawOverlays(void)
{
	CG_GameStatsDraw();
	CG_TopShotsDraw();
#ifdef MV_SUPPORT
	CG_SpecHelpDraw();
#endif
	if(cg.demoPlayback) {
		CG_DemoHelpDraw();
	}
}
