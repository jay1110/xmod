#include <bgame/impl.h> 

#define SOUNDEVENT( sound ) trap_S_StartLocalSound( sound, CHAN_LOCAL_SOUND )

#define SOUND_SELECT	SOUNDEVENT( cgs.media.sndLimboSelect )
#define SOUND_FOCUS		SOUNDEVENT( cgs.media.sndLimboFocus )
#define SOUND_FILTER	SOUNDEVENT( cgs.media.sndLimboFilter )
#define SOUND_CANCEL	SOUNDEVENT( cgs.media.sndLimboCancel )

void CG_DrawBorder( float x, float y, float w, float h, qboolean fill, qboolean drawMouseOver );

team_t teamOrder[3] = {
	TEAM_ALLIES,
	TEAM_AXIS,
	TEAM_SPECTATOR,
};

panel_button_text_t nameEditFont = {
	0.22f, 0.24f,
	{ 1.f, 1.f, 1.f, 0.8f },
	ITEM_TEXTSTYLE_SHADOWED, 0,
	&cgs.media.limboFont2,
};

panel_button_text_t classBarFont = {
	0.22f, 0.24f,
	{ .94f,.75f,.27f,1.f },
	0, 0,
	&cgs.media.limboFont2,
};

panel_button_text_t titleLimboFont = {
	0.24f, 0.28f,
	{ 1.f, 1.f, 1.f, 1.f },
	0, 0,
	&cgs.media.limboFont1,
};

panel_button_text_t titleLimboFontBig = {
	0.3f, 0.3f,
	{ 1.f, 1.f, 1.f, 1.f },
	0, 0,
	&cgs.media.limboFont1,
};

panel_button_text_t titleLimboFontBigCenter = {
	0.3f, 0.3f,
	{ 1.f, 1.f, 1.f, 1.f },
	0, ITEM_ALIGN_CENTER,
	&cgs.media.limboFont1,
};

panel_button_text_t spawnLimboFont = {
	0.18f, 0.22f,
	{ 1.f, 1.f, 1.f, 1.f },
	0, 0,
	&cgs.media.limboFont1,
};

panel_button_text_t weaponButtonFont = {
	0.33f, 0.33f,
	{ .94f,.95f,.98f,1.f },
	0, 0,
	&cgs.media.limboFont1,
};

panel_button_text_t weaponPanelNameFont = {
	0.20f, 0.24f,
	{ 1.0f, 1.0f, 1.0f, 1.0f },
	0, 0,
	&cgs.media.limboFont1,
};

panel_button_text_t weaponPanelFilterFont = {
	0.17f, 0.17f,
	{ 1.0f, 1.0f, 1.0f, 0.6f },
	0, 0,
	&cgs.media.limboFont1_lo,
};

panel_button_text_t weaponPanelStatsFont = {
	0.15f, 0.17f,
	{ 1.0f, 1.0f, 1.0f, 0.6f },
	0, 0,
	&cgs.media.limboFont1_lo,
};

panel_button_text_t weaponPanelStatsPercFont = {
	0.2f, 0.2f,
	{ 1.0f, 1.0f, 1.0f, 0.6f },
	0, 0,
	&cgs.media.limboFont1,
};

panel_button_text_t objectivePanelTxt = {
	0.2f, 0.2f,
	{ .92f, .95f, .98f, 1.f },
	0, 0,
	&cgs.media.limboFont2,
};


static vec4_t deploymentBase = { .025f, .035f, .05f, 1.f };
static vec4_t deploymentCard = { .055f, .085f, .115f, .98f };
static vec4_t deploymentHover = { .10f, .16f, .20f, 1.f };
static vec4_t deploymentAccent = { .94f, .75f, .27f, 1.f };

static vec4_t deployMuted = { .70f, .76f, .81f, 1 };
static vec4_t deployLine = { .18f, .24f, .29f, 1 };
static vec4_t deploySelected = { .15f, .16f, .15f, 1 };
static const char *const teamLabels[] = { "ALLIES", "AXIS", "SPECTATOR" };

static void deployText(float x, float baseline, float width, float scale, vec4_t color,
                       const char *text, bool heading = false)
{
	fontInfo_t *font = heading ? &cgs.media.limboFont1 : &cgs.media.limboFont2;
	const int measured = CG_Text_Width_Ext(text, scale, 0, font);
	if (measured > width && measured) scale *= width / measured;
	CG_Text_Paint_Ext(x, baseline, scale, scale, color, text, 0, 0, 0, font);
}

static void drawDeploymentControl(panel_button_t *button, bool selected = false)
{
	const rectDef_t &r = button->rect;
	CG_FillRect(r.x,r.y,r.w,r.h,BG_CursorInRect(&button->rect) ? deploymentHover : deploymentCard);
	if (selected || BG_CursorInRect(&button->rect))
		CG_FillRect(r.x,r.y+r.h-2,r.w,2,deploymentAccent);
}

static void drawDeploymentCard(panel_button_t *button)
{
	const rectDef_t &r = button->rect;
	CG_FillRect(r.x,r.y,r.w,r.h,deploymentCard);
}

static void drawDeploymentBackground(panel_button_t *button)
{
	const float x = button->rect.x - 440;
	// Keep the rendered objective camera and command map unobstructed.
	CG_FillRect(x,0,640,23,deploymentBase);
	CG_FillRect(x,23,64,352,deploymentBase);
	CG_FillRect(x+416,23,24,352,deploymentBase);
	CG_FillRect(x,375,LIMBO_3D_X,105,deploymentBase);
	CG_FillRect(x+LIMBO_3D_X+LIMBO_3D_W,375,440-LIMBO_3D_X-LIMBO_3D_W,105,deploymentBase);
	CG_FillRect(x+440,0,200,480,deploymentBase);
	CG_FillRect(x+446,22,187,1,deploymentAccent);
	CG_FillRect(x+446,146,187,28,deploymentCard);
	CG_FillRect(x+446,177,187,64,deploymentCard);
	CG_FillRect(x+446,245,187,95,deploymentCard);
	CG_FillRect(x+446,344,187,105,deploymentCard);
	CG_FillRect(x+6,21,428,1,deploymentAccent);
	CG_FillRect(x+6,395,270,1,deploymentAccent);
}

panel_button_t rightLimboPannel = {
	NULL,
	NULL,
	{ 440, 0, 200, 480 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	NULL,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/	
	drawDeploymentBackground,
	NULL,
};

#define MEDAL_PIC_GAP	((MEDAL_PIC_SIZE - (MEDAL_PIC_WIDTH * MEDAL_PIC_COUNT)) / (MEDAL_PIC_COUNT + 1.f))
#define MEDAL_PIC_COUNT	7.f
#define MEDAL_PIC_WIDTH	22.f
#define MEDAL_PIC_X		450.f
#define MEDAL_PIC_SIZE	(630.f - MEDAL_PIC_X)
#define MEDAL_PIC( number  )				\
panel_button_t medalPic##number = {			\
	NULL,									\
	NULL,									\
	{ MEDAL_PIC_X + MEDAL_PIC_GAP + (number*(MEDAL_PIC_GAP + MEDAL_PIC_WIDTH)), 119, MEDAL_PIC_WIDTH, 26 },	\
	{ number, 0, 0, 0, 0, 0, 0, 0 },		\
	NULL,	/* font		*/					\
	NULL,	/* keyDown	*/					\
	NULL,	/* keyUp	*/					\
	CG_LimboPanel_RenderMedal,				\
	NULL,									\
}

MEDAL_PIC( 0 );
MEDAL_PIC( 1 );
MEDAL_PIC( 2 );
MEDAL_PIC( 3 );
MEDAL_PIC( 4 );
MEDAL_PIC( 5 );
MEDAL_PIC( 6 );


#define TEAM_COUNTER_GAP	((TEAM_COUNTER_SIZE - (TEAM_COUNTER_WIDTH * TEAM_COUNTER_COUNT)) / (TEAM_COUNTER_COUNT + 1.f))
#define TEAM_COUNTER_COUNT	3.f
#define TEAM_COUNTER_WIDTH	20.f
#define TEAM_COUNTER_X		432.f
#define TEAM_COUNTER_SIZE	(660.f - TEAM_COUNTER_X)
#define TEAM_COUNTER_BUTTON_DIFF -24.f
#define TEAM_COUNTER_SPACING	4.f

#define TEAM_COUNTER( number  )				\
panel_button_t teamCounter##number = {		\
	NULL,									\
	NULL,									\
	{ TEAM_COUNTER_X + TEAM_COUNTER_GAP + (number*(TEAM_COUNTER_GAP + TEAM_COUNTER_WIDTH)), 236, TEAM_COUNTER_WIDTH, 14 },	\
	{ 1, number, 0, 0, 0, 0, 0, 0 },		\
	NULL,	/* font		*/					\
	NULL,	/* keyDown	*/					\
	NULL,	/* keyUp	*/					\
	CG_LimboPanel_RenderCounter,			\
	NULL,									\
};											\
panel_button_t teamCounterLight##number = {	\
	NULL,									\
	NULL,									\
	{ TEAM_COUNTER_X + TEAM_COUNTER_GAP + (number*(TEAM_COUNTER_GAP + TEAM_COUNTER_WIDTH)) - 20, 236, 16, 16 },	\
	{ 1, number, 0, 0, 0, 0, 0, 0 },		\
	NULL,	/* font		*/					\
	NULL,	/* keyDown	*/					\
	NULL,	/* keyUp	*/					\
	CG_LimboPanel_RenderLight,				\
	NULL,									\
};											\
panel_button_t teamButton##number = {		\
	NULL,									\
	NULL,									\
	{ TEAM_COUNTER_X + TEAM_COUNTER_GAP + (number*(TEAM_COUNTER_GAP + TEAM_COUNTER_WIDTH) + (TEAM_COUNTER_BUTTON_DIFF/2.f)) - 17 + TEAM_COUNTER_SPACING, \
	  188 + TEAM_COUNTER_SPACING, \
	  TEAM_COUNTER_WIDTH - TEAM_COUNTER_BUTTON_DIFF + 20 - 2 * TEAM_COUNTER_SPACING, \
	  44 - 2 * TEAM_COUNTER_SPACING },	\
	{ number, 0, 0, 0, 0, 0, 0, 0 },		\
	NULL,	/* font		*/					\
	CG_LimboPanel_TeamButton_KeyDown,	/* keyDown	*/\
	NULL,	/* keyUp	*/					\
	CG_LimboPanel_RenderTeamButton,			\
	NULL,									\
}

TEAM_COUNTER( 0 );
TEAM_COUNTER( 1 );
TEAM_COUNTER( 2 );

#define CLASS_COUNTER_GAP	((CLASS_COUNTER_SIZE - (CLASS_COUNTER_WIDTH * CLASS_COUNTER_COUNT)) / (CLASS_COUNTER_COUNT + 1.f))
#define CLASS_COUNTER_COUNT	5.f
#define CLASS_COUNTER_WIDTH 20.f
#define CLASS_COUNTER_X		435.f
#define CLASS_COUNTER_SIZE	(645.f - CLASS_COUNTER_X)
#define CLASS_COUNTER_LIGHT_DIFF 4.f
#define CLASS_COUNTER_BUTTON_DIFF -18.f
#define CLASS_COUNTER( number  )			\
panel_button_t classCounter##number = {		\
	NULL,									\
	NULL,									\
	{ CLASS_COUNTER_X + CLASS_COUNTER_GAP + (number*(CLASS_COUNTER_GAP + CLASS_COUNTER_WIDTH)), 302, CLASS_COUNTER_WIDTH, 14 },	\
	{ 0, number, 0, 0, 0, 0, 0, 0 },		\
	NULL,	/* font		*/					\
	NULL,	/* keyDown	*/					\
	NULL,	/* keyUp	*/					\
	CG_LimboPanel_RenderCounter,			\
	NULL,									\
};											\
panel_button_t classButton##number = {		\
	NULL,									\
	NULL,									\
	{ CLASS_COUNTER_X + CLASS_COUNTER_GAP + (number*(CLASS_COUNTER_GAP + CLASS_COUNTER_WIDTH)) + (CLASS_COUNTER_BUTTON_DIFF/2.f), 266, CLASS_COUNTER_WIDTH - CLASS_COUNTER_BUTTON_DIFF, 34 },	\
	{ 0, number, 0, 0, 0, 0, 0, 0 },		\
	NULL,	/* font		*/					\
	CG_LimboPanel_ClassButton_KeyDown,	/* keyDown	*/	\
	NULL,	/* keyUp	*/					\
	CG_LimboPanel_RenderClassButton,		\
	NULL,									\
}
/*panel_button_t classCounterLight##number = {\
	NULL,									\
	NULL,									\
	{ CLASS_COUNTER_X + CLASS_COUNTER_GAP + (number*(CLASS_COUNTER_GAP + CLASS_COUNTER_WIDTH)) + (CLASS_COUNTER_LIGHT_DIFF/2.f), 266, CLASS_COUNTER_WIDTH - CLASS_COUNTER_LIGHT_DIFF, 16 },	\
	{ 0, number, 0, 0, 0, 0, 0, 0 },		\
	NULL,									\
	CG_LimboPanel_ClassButton_KeyDown,		\
	NULL,									\
	CG_LimboPanel_RenderLight,				\
	NULL,									\
};											\*/

panel_button_t classBar = {
	NULL,
	NULL,
	{ 470, 320, 140, 20 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	NULL,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/	
	drawDeploymentCard,
	NULL,
};

panel_button_t classBarText = {
	NULL,
	NULL,
	{ 460, 334, 160, 16 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	&classBarFont,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/	
	CG_LimboPanel_ClassBar_Draw,
	NULL,
};

CLASS_COUNTER( 0 );
CLASS_COUNTER( 1 );
CLASS_COUNTER( 2 );
CLASS_COUNTER( 3 );
CLASS_COUNTER( 4 );

#define FILTER_BUTTON( number )	\
panel_button_t filterButton##number = {	\
	NULL,								\
	NULL,								\
	{ 15, 54+(number*31), 26, 26 },		\
	{ number, 0, 0, 0, 0, 0, 0, 0 },	\
	NULL,	/* font		*/				\
	CG_LimboPanel_Filter_KeyDown,	/* keyDown	*/				\
	NULL,	/* keyUp	*/				\
	CG_LimboPanel_Filter_Draw,			\
	NULL,								\
}

FILTER_BUTTON( 0 );
FILTER_BUTTON( 1 );
FILTER_BUTTON( 2 );
FILTER_BUTTON( 3 );
FILTER_BUTTON( 4 );
FILTER_BUTTON( 5 );
FILTER_BUTTON( 6 );
FILTER_BUTTON( 7 );

panel_button_t filterTitleText = {
	NULL,
	"FILTERS",
	{ 8, 36, 0, 0 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	&weaponPanelFilterFont,	/* font		*/
	NULL,					/* keyDown	*/
	NULL,					/* keyUp	*/
	BG_PanelButtonsRender_Text,
	NULL,
};

#define LEFT_FRAME( shader, number, x, y, w, h )\
panel_button_t leftFrame0##number = {	\
	shader,								\
	NULL,								\
	{ x, y, w, h },						\
	{ 0, 0, 0, 0, 0, 0, 0, 0 },			\
	NULL,	/* font		*/				\
	NULL,	/* keyDown	*/				\
	NULL,	/* keyUp	*/				\
	BG_PanelButtonsRender_Img,			\
	NULL,								\
}

#define LF_X1 64
#define LF_X2 416
#define LF_X3 440

#define LF_W1 (LF_X1 - 0)
#define LF_W2 (LF_X2 - LF_X1)
#define LF_W3 (LF_X3 - LF_X2)

#define LF_Y1 23
#define LF_Y2 375
#define LF_Y3 480

#define LF_H1 (LF_Y1 - 0)
#define LF_H2 (LF_Y2 - LF_Y1)
#define LF_H3 (LF_Y3 - LF_Y2)

LEFT_FRAME( "gfx/limbo/limbo_frame01",	1, 0,		0,		LF_W1,	LF_H1 );
LEFT_FRAME( "gfx/limbo/limbo_frame02",	2, LF_X1,	0,		LF_W2,	LF_H1 );
LEFT_FRAME( "gfx/limbo/limbo_frame03",	3, LF_X2,	0,		LF_W3,	LF_H1 );

LEFT_FRAME( "gfx/limbo/limbo_frame04",	4, LF_X2,	LF_Y1,	LF_W3,	LF_H2 );

LEFT_FRAME( "gfx/limbo/limbo_frame05",	5, LF_X2,	LF_Y2,	LF_W3,	LF_H3 );
LEFT_FRAME( "gfx/limbo/limbo_frame06",	6, LF_X1,	LF_Y2,	LF_W2,	LF_H3 );
LEFT_FRAME( "gfx/limbo/limbo_frame07",	7, 0,		LF_Y2,	LF_W1,	LF_H3 );

LEFT_FRAME( "gfx/limbo/limbo_frame08",	8, 0,		LF_Y1,	LF_W1,	LF_H2 );

panel_button_t playerLimboHead = {
	NULL,
	NULL,
	{ 456, 30, 68, 84 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	NULL,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/
	CG_LimboPanel_RenderHead,
	NULL,
};

panel_button_t playerXPCounterText = {
	NULL,
	"XP",
	{ 546, 108, 60, 16 },
	{ 2, 0, 0, 0, 0, 0, 0, 0 },
	&spawnLimboFont,	/* font		*/
	NULL,				/* keyDown	*/
	NULL,				/* keyUp	*/
	CG_LimboPanelRenderText_NoLMS,
	NULL,
};

panel_button_t playerXPCounter = {
	NULL,
	NULL,
	{ 564, 96, 60, 16 },
	{ 2, 0, 0, 0, 0, 0, 0, 0 },
	NULL,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/
	CG_LimboPanel_RenderCounter,
	NULL,
};

panel_button_t playerSkillCounter0 = {
	NULL,
	NULL,
	{ 552, 36, 60, 16 },
	{ 4, 0, 0, 0, 0, 0, 4, 0 },
	NULL,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/
	CG_LimboPanel_RenderCounter,
	NULL,
};

panel_button_t playerSkillCounter1 = {
	NULL,
	NULL,
	{ 552, 56, 60, 16 },
	{ 4, 1, 0, 0, 0, 0, 4, 0 },
	NULL,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/
	CG_LimboPanel_RenderCounter,
	NULL,
};

panel_button_t playerSkillCounter2 = {
	NULL,
	NULL,
	{ 552, 76, 60, 16 },
	{ 4, 2, 0, 0, 0, 0, 4, 0 },
	NULL,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/
	CG_LimboPanel_RenderCounter,
	NULL,
};

panel_button_t playerSkillIcon0 = {
	NULL,
	NULL,
	{ 532, 36, 16, 16 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	NULL,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/
	CG_LimboPanel_RenderSkillIcon,
	NULL,
};

panel_button_t playerSkillIcon1 = {
	NULL,
	NULL,
	{ 532, 56, 16, 16 },
	{ 1, 0, 0, 0, 0, 0, 0, 0 },
	NULL,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/
	CG_LimboPanel_RenderSkillIcon,
	NULL,
};

panel_button_t playerSkillIcon2 = {
	NULL,
	NULL,
	{ 532, 76, 16, 16 },
	{ 2, 0, 0, 0, 0, 0, 0, 0 },
	NULL,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/
	CG_LimboPanel_RenderSkillIcon,
	NULL,
};

// =======================


panel_button_t mapTimeCounter = {
	NULL,
	NULL,
	{ 276, 5, 20, 14 },
	{ 5, 0, 0, 0, 0, 0, 0, 0 },
	NULL,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/
	CG_LimboPanel_RenderCounter,
	NULL,
};

panel_button_t mapTimeCounter2 = {
	NULL,
	NULL,
	{ 252, 5, 20, 14 },
	{ 5, 1, 0, 0, 0, 0, 0, 0 },
	NULL,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/
	CG_LimboPanel_RenderCounter,
	NULL,
};

panel_button_t mapTimeCounterText = {
	NULL,
	"MISSION TIME",
	{ 172, 16, 0, 0 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	&spawnLimboFont,/* font		*/
	NULL,			/* keyDown	*/
	NULL,			/* keyUp	*/
	BG_PanelButtonsRender_Text,
	NULL,
};

// =======================

panel_button_t respawnCounter = {
	NULL,
	NULL,
	{ 400, 5, 20, 14 },
	{ 3, 0, 0, 0, 0, 0, 0, 0 },
	NULL,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/
	CG_LimboPanel_RenderCounter,
	NULL,
};

panel_button_t respawnCounterText = {
	NULL,
	"REINFORCEMENTS",
	{ 300, 16, 0, 0 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	&spawnLimboFont,/* font		*/
	NULL,			/* keyDown	*/
	NULL,			/* keyUp	*/
	BG_PanelButtonsRender_Text,
	NULL,
};

// =======================

panel_button_t limboTitleText = {
	NULL,
	"COMMAND MAP",
	{ 8, 16, 0, 0 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	&titleLimboFont,/* font		*/
	NULL,			/* keyDown	*/
	NULL,			/* keyUp	*/
	BG_PanelButtonsRender_Text,
	NULL,
};

panel_button_t playerSetupText = {
	NULL,
	"PLAYER SETUP",
	{ 448, 16, 0, 0 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	&titleLimboFont,/* font		*/
	NULL,			/* keyDown	*/
	NULL,			/* keyUp	*/
	BG_PanelButtonsRender_Text,
	NULL,
};

panel_button_t skillsText = {
	NULL,
	"SKILLS",
	{ 532, 32, 0, 0 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	&weaponPanelStatsFont,	/* font		*/
	NULL,					/* keyDown	*/
	NULL,					/* keyUp	*/
	CG_LimboPanelRenderText_SkillsText,
	NULL,
};

// =======================

panel_button_t weaponPanel = {
	NULL,
	NULL,
	{ 455, 353, 140, 56 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	NULL,								/* font		*/
	CG_LimboPanel_WeaponPanel_KeyDown,	/* keyDown	*/
	CG_LimboPanel_WeaponPanel_KeyUp,	/* keyUp	*/
	CG_LimboPanel_WeaponPanel,
	NULL,
};

panel_button_t weaponLight1 = {
	NULL,
	NULL,
	{ 605, 362, 20, 20 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	NULL,	/* font		*/
	CG_LimboPanel_WeaponLights_KeyDown,	/* keyDown	*/
	NULL,	/* keyUp	*/
	CG_LimboPanel_WeaponLights,
	NULL,
};

panel_button_t weaponLight1Text = {
	NULL,
	"1",
	{ 609, 378, 0, 0 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	&weaponButtonFont,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/
	BG_PanelButtonsRender_Text,
	NULL,
};

panel_button_t weaponLight2 = {
	NULL,
	NULL,
	{ 605, 386, 20, 20 },
	{ 1, 0, 0, 0, 0, 0, 0, 0 },
	NULL,	/* font		*/
	CG_LimboPanel_WeaponLights_KeyDown,	/* keyDown	*/
	NULL,	/* keyUp	*/
	CG_LimboPanel_WeaponLights,
	NULL,
};

panel_button_t weaponLight2Text = {
	NULL,
	"2",
	{ 609, 402, 0, 0 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	&weaponButtonFont,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/
	BG_PanelButtonsRender_Text,
	NULL,
};

panel_button_t weaponStatsShotsText = {
	NULL,
	"SHOTS",
	{ 460, 422, 0, 0 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	&weaponPanelStatsFont,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/
	BG_PanelButtonsRender_Text,
	NULL,
};

panel_button_t weaponStatsShotsCounter = {
	NULL,
	NULL,
	{ 460, 426, 40, 14 },
	{ 6, 0, 0, 0, 0, 0, 0, 0 },
	NULL,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/
	CG_LimboPanel_RenderCounter,
	NULL,
};


panel_button_t weaponStatsHitsText = {
	NULL,
	"HITS",
	{ 516, 422, 0, 0 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	&weaponPanelStatsFont,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/
	BG_PanelButtonsRender_Text,
	NULL,
};

panel_button_t weaponStatsHitsCounter = {
	NULL,
	NULL,
	{ 516, 426, 40, 14 },
	{ 6, 1, 0, 0, 0, 0, 0, 0 },
	NULL,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/
	CG_LimboPanel_RenderCounter,
	NULL,
};


panel_button_t weaponStatsAccText = {
	NULL,
	"ACC",
	{ 570, 422, 0, 0 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	&weaponPanelStatsFont,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/
	BG_PanelButtonsRender_Text,
	NULL,
};

panel_button_t weaponStatsAccCounter = {
	NULL,
	NULL,
	{ 570, 426, 30, 14 },
	{ 6, 2, 0, 0, 0, 0, 0, 0 },
	NULL,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/
	CG_LimboPanel_RenderCounter,
	NULL,
};

panel_button_t weaponStatsAccPercentage = {
	NULL,
	"%",
	{ 600, 436, 0, 0 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	&weaponPanelStatsPercFont,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/
	BG_PanelButtonsRender_Text,
	NULL,
};

// =======================

panel_button_t commandmapPanel = {
	NULL,
	NULL,
	{ CC_2D_X, CC_2D_Y, CC_2D_W, CC_2D_H },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	NULL,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/
	CG_LimboPanel_RenderCommandMap,
	NULL,
};

// =======================

panel_button_t objectivePanel = {
	NULL,
	NULL,
	{ 8, 398, 240, 74 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	NULL,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/
	CG_LimboPanel_RenderObjectiveBack,
	NULL,
};

panel_button_t objectivePanelText = {
	NULL,
	NULL,
	{ 8, 398, 240, 74 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	&objectivePanelTxt,		/* font		*/
	NULL,					/* keyDown	*/
	NULL,					/* keyUp	*/
	CG_LimboPanel_RenderObjectiveText,
	NULL,
};

panel_button_t objectivePanelTitle = {
	NULL,
	"OBJECTIVES",
	{ 8, 392, 0, 0 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	&titleLimboFont,	/* font		*/
	NULL,				/* keyDown	*/
	NULL,				/* keyUp	*/
	BG_PanelButtonsRender_Text,
	NULL,
};

panel_button_t objectivePanelButtonUp = {
	"gfx/limbo/but_objective_up",
	NULL,
	{ 252, 416, 24, 24 },
	{ 0, 0, 0, 0, 0, 0, 0, 1 },
	NULL,									/* font		*/
	CG_LimboPanel_ObjectiveText_KeyDown,	/* keyDown	*/
	NULL,									/* keyUp	*/
	BG_PanelButtonsRender_Img,
	NULL,
};

panel_button_t briefingButton = {
	NULL,
	NULL,
	{ 252, 388, 24, 24 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	NULL,									/* font		*/
	CG_LimboPanel_BriefingButton_KeyDown,	/* keyDown	*/
	NULL,									/* keyUp	*/
	CG_LimboPanel_BriefingButton_Draw,
	NULL,
};

panel_button_t objectivePanelButtonDown = {
	"gfx/limbo/but_objective_dn",
	NULL,
	{ 252, 444, 24, 24 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	NULL,									/* font		*/
	CG_LimboPanel_ObjectiveText_KeyDown,	/* keyDown	*/
	NULL,									/* keyUp	*/
	BG_PanelButtonsRender_Img,
	NULL,
};

// =======================

panel_button_t okButtonText = {
	NULL,
	"OK",
	{ 484, 469, 100, 40 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	&titleLimboFont,					/* font		*/
	NULL,								/* keyDown	*/
	NULL,								/* keyUp	*/
	BG_PanelButtonsRender_Text,
	NULL,
};

panel_button_t okButton = {
	NULL,
	NULL,
	{ 454+2, 454+2, 82-4, 18-4 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	NULL,								/* font		*/
	CG_LimboPanel_OkButton_KeyDown,		/* keyDown	*/
	NULL,								/* keyUp	*/
	CG_LimboPanel_Border_Draw,
	NULL,
};

panel_button_t cancelButtonText = {
	NULL,
	"CANCEL",
	{ 556, 469, 100, 40 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	&titleLimboFont,					/* font		*/
	NULL,								/* keyDown	*/
	NULL,								/* keyUp	*/
	BG_PanelButtonsRender_Text,
	NULL,
};

panel_button_t cancelButton = {
	NULL,
	NULL,
	{ 543+2, 454+2, 82-4, 18-4 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	NULL,								/* font		*/
	CG_LimboPanel_CancelButton_KeyDown,		/* keyDown	*/
	NULL,								/* keyUp	*/
	CG_LimboPanel_Border_Draw,
	NULL,
};

// =======================

panel_button_t nameEdit = {
	NULL,
	"limboname",
	{ 480, 150, 120, 20 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	&nameEditFont,						/* font		*/
	BG_PanelButton_EditClick,			/* keyDown	*/
	NULL,								/* keyUp	*/
	BG_PanelButton_RenderEdit,
	CG_LimboPanel_NameEditFinish,
};

panel_button_t plusButton = {
	NULL,
	NULL,
	{ 19, 320, 18, 14 },
	{ 12, 0, 0, 0, 0, 0, 0, 0 },
	NULL,								/* font		*/
	CG_LimboPanel_PlusButton_KeyDown,	/* keyDown	*/
	NULL,								/* keyUp	*/
	CG_LimboPanel_Border_Draw,
	NULL,
};

panel_button_t plusButtonText = {
	NULL,
	"+",
	{ 19, 321, 18, 14 },
	{ 12, 0, 0, 0, 0, 0, 0, 0 },
	&titleLimboFontBigCenter,			/* font		*/
	NULL,								/* keyDown	*/
	NULL,								/* keyUp	*/
	BG_PanelButtonsRender_Text,
	NULL,
};

panel_button_t minusButton = {
	NULL,
	NULL,
	{ 19, 346, 18, 14 },
	{ 12, 0, 0, 0, 0, 0, 0, 0 },
	NULL,								/* font		*/
	CG_LimboPanel_MinusButton_KeyDown,	/* keyDown	*/
	NULL,								/* keyUp	*/
	CG_LimboPanel_Border_Draw,
	NULL,
};

panel_button_t minusButtonText = {
	NULL,
	"-",
	{ 19, 346, 18, 14 },
	{ 12, 0, 0, 0, 0, 0, 0, 0 },
	&titleLimboFontBigCenter,			/* font		*/
	NULL,								/* keyDown	*/
	NULL,								/* keyUp	*/
	BG_PanelButtonsRender_Text,
	NULL,
};

panel_button_t* limboPanelButtons[] = {
	&rightLimboPannel,

	&classCounter0,			&classCounter1,			&classCounter2,			&classCounter3,			&classCounter4,
//	&classCounterLight0,	&classCounterLight1,	&classCounterLight2,	&classCounterLight3,	&classCounterLight4, 
	&classButton0,			&classButton1,			&classButton2,			&classButton3,			&classButton4,

	&classBar, &classBarText,

	&filterButton0, &filterButton1, &filterButton2, &filterButton3, &filterButton4,
	&filterButton5, &filterButton6, &filterButton7,/* &filterButton8,*/
	&filterTitleText,

	&medalPic0, &medalPic1, &medalPic2, &medalPic3, &medalPic4, &medalPic5, &medalPic6,

	&teamCounter0,		&teamCounter1,		&teamCounter2,
	&teamCounterLight0,	&teamCounterLight1,	&teamCounterLight2,
	&teamButton0,		&teamButton1,		&teamButton2,

	&playerLimboHead,
	&playerXPCounter, &playerXPCounterText, 

	&respawnCounter, &respawnCounterText,
	&mapTimeCounter, &mapTimeCounter2, &mapTimeCounterText,

	&playerSkillCounter0, &playerSkillCounter1, &playerSkillCounter2,
	&playerSkillIcon0, &playerSkillIcon1, &playerSkillIcon2,

	&objectivePanel, &objectivePanelTitle, &objectivePanelText,
	&objectivePanelButtonUp, &objectivePanelButtonDown,

	&limboTitleText,
	&playerSetupText,
	&skillsText,

	&commandmapPanel,

	&okButton, &okButtonText,
	&cancelButton, &cancelButtonText,

	&nameEdit,

	&weaponLight1,		&weaponLight2, 
	&weaponLight1Text,	&weaponLight2Text,
	&weaponPanel,
	&weaponStatsShotsText, &weaponStatsHitsText, &weaponStatsAccText,
	&weaponStatsShotsCounter, &weaponStatsHitsCounter, &weaponStatsAccCounter,
	&weaponStatsAccPercentage,

	&briefingButton,

	&plusButton, &plusButtonText,
	&minusButton, &minusButtonText,

	NULL,
};

int CG_LimboPanel_TeamClassCount( int classNum ) {
	int i, cnt;

	if( classNum == -1 ) { // we aint checking for a class, so always include ourselves
		cnt = 1;
	} else { // we ARE checking for a class, so ignore ourselves
		cnt = 0;
	}

	for( i = 0; i < MAX_CLIENTS; i++ ) {
		if( i == cg.clientNum ) {
			continue;
		}

		if( !cgs.clientinfo[i].infoValid ) {
			continue;
		}

		if( cgs.clientinfo[i].team != CG_LimboPanel_GetTeam() ) {
			continue;
		}

		if (classNum != -1 && cgs.clientinfo[i].cls != classNum && cgs.clientinfo[i].latchedClass != classNum) {
			continue;
		}

		cnt++;
	}

	return cnt;
}

static bool CG_IsClassDisabled(int classNum)
{
	int count = 0, wcount;
    bool percent = false;

    // All classes are disabled for specs :)
	if (CG_LimboPanel_GetTeam() == TEAM_SPECTATOR)
		return true;

	if (cvars::bg_sniperWar.ivalue) return classNum != PC_COVERTOPS;
	if (cvars::bg_panzerWar.ivalue) return classNum != PC_SOLDIER;

    // Soldiers are not limited
	if (classNum == PC_SOLDIER)
		return false;

	switch (classNum) {
		case PC_MEDIC:
			if (cvars::bg_maxMedics.ivalue < 0)
				break;

			if (cvars::bg_maxMedics.ivalue == 0)
				return true;

            percent = BG_IsPercent(cvars::bg_maxMedics.svalue);
			count = cvars::bg_maxMedics.ivalue;
			break;

		case PC_ENGINEER:
			if (cvars::bg_maxEngineers.ivalue < 0)
				break;

			if (cvars::bg_maxEngineers.ivalue == 0)
				return true;

            percent = BG_IsPercent(cvars::bg_maxEngineers.svalue);
			count = cvars::bg_maxEngineers.ivalue;
			break;

		case PC_FIELDOPS:
			if (cvars::bg_maxFieldOps.ivalue < 0)
				break;

			if (cvars::bg_maxFieldOps.ivalue == 0)
				return true;

            percent = BG_IsPercent(cvars::bg_maxFieldOps.svalue);
			count = cvars::bg_maxFieldOps.ivalue;
			break;

		case PC_COVERTOPS:
			if (cvars::bg_maxCovertOps.ivalue < 0)
				break;

			if (cvars::bg_maxCovertOps.ivalue == 0)
				return true;

            percent = BG_IsPercent(cvars::bg_maxCovertOps.svalue);
			count = cvars::bg_maxCovertOps.ivalue;
			break;

		default:
			return true;
	}

    // If count was set above, then do the proper calculation
	if (count) {
		wcount = CG_LimboPanel_TeamClassCount( classNum );

        if (percent) {
            int pcount = CG_LimboPanel_TeamClassCount( -1 );

            if (wcount >= ceil(pcount * count * 0.01f))
                return true;
        } else {
		    if (wcount >= count)
			    return true;
        }
	}

	return false;
}

qboolean CG_LimboPanel_BriefingButton_KeyDown( panel_button_t* button, int key ) {
	if( cg_gameType.integer == GT_WOLF_LMS ) {
		return qfalse;
	}

	if( key == K_MOUSE1 ) {

		SOUND_SELECT;

		if( cg.limboEndCinematicTime > cg.time ) {
			trap_S_StopStreamingSound( -1 );
			cg.limboEndCinematicTime = 0;

			return qtrue;
		}

		cg.limboEndCinematicTime = cg.time + CG_SoundPlaySoundScript( va( "news_%s", cgs.rawmapname ), NULL, -1, qfalse );

		return qtrue;
	}

	return qfalse;
}

void CG_LimboPanel_BriefingButton_Draw( panel_button_t* button ) {
	if( cg_gameType.integer == GT_WOLF_LMS ) {
		return;
	}

	if( cg.limboEndCinematicTime > cg.time ) {
		CG_DrawPic( button->rect.x, button->rect.y, button->rect.w, button->rect.h, BG_CursorInRect( &button->rect ) ? cgs.media.limboBriefingButtonStopOn : cgs.media.limboBriefingButtonStopOff );
	} else {
		CG_DrawPic( button->rect.x, button->rect.y, button->rect.w, button->rect.h, BG_CursorInRect( &button->rect ) ? cgs.media.limboBriefingButtonOn : cgs.media.limboBriefingButtonOff );
	}
}

void CG_LimboPanel_NameEditFinish( panel_button_t* button ) {
	char buffer[256];
	trap_Cvar_VariableStringBuffer( button->text, buffer, 256 );
	trap_Cvar_Set( "name", buffer );
}

qboolean CG_LimboPanel_CancelButton_KeyDown( panel_button_t* button, int key ) {
	if( key == K_MOUSE1 ) {
		SOUND_CANCEL;

		if( cgs.limboLoadoutModified ) {
			trap_SendClientCommand( "rs" );

			cgs.limboLoadoutSelected = qfalse;
		}

		CG_EventHandling( CGAME_EVENT_NONE, qfalse );

		return qtrue;
	}
	return qfalse;
}

qboolean CG_LimboPanel_PlusButton_KeyDown( panel_button_t* button, int key ) {
	if( key == K_MOUSE1 ) {
		SOUND_SELECT;

		cgs.ccZoomFactor /= 0.75f;
		
		if( cgs.ccZoomFactor > 1.f ) {
			cgs.ccZoomFactor = 1.f;
		}

		return qtrue;
	}

	return qfalse;
}

qboolean CG_LimboPanel_MinusButton_KeyDown( panel_button_t* button, int key ) {
	if( key == K_MOUSE1 ) {
		SOUND_SELECT;

		cgs.ccZoomFactor *= 0.75f;

		if( cgs.ccZoomFactor < (0.75f*0.75f*0.75f*0.75f*0.75f) ) {
			cgs.ccZoomFactor = (0.75f*0.75f*0.75f*0.75f*0.75f);
		}

		return qtrue;
	}

	return qfalse;
}

void CG_LimboPanel_SendSetupMsg( qboolean forceteam ) {
	weapon_t weap1, weap2;
	const char* str;
	team_t team;

	team = CG_LimboPanel_GetTeam();
	if (!forceteam && team != cgs.clientinfo[cg.clientNum].team) {
		// Only Deploy commits a team change. Keep its loadout local until then.
		cgs.limboLoadoutModified = qtrue;
		return;
	}

	if( team == TEAM_SPECTATOR ) {
		if( forceteam ) {
			if( cgs.clientinfo[ cg.clientNum ].team != TEAM_SPECTATOR ) {
				trap_SendClientCommand( "team s 0 0 0\n" );
			}
			CG_EventHandling( CGAME_EVENT_NONE, qfalse );
		}
		return;
	}

	weap1 = CG_LimboPanel_GetSelectedWeaponForSlot( 1 );
	weap2 = CG_LimboPanel_GetSelectedWeaponForSlot( 0 );

	switch( team ) {
		case TEAM_AXIS:
			str = "r";
			break;
		case TEAM_ALLIES:
			str = "b";
			break;
		default:
			str = NULL; // rain - don't go spec
			break;
	}

	// rain - if this happens, we're dazed and confused, abort
	if( !str ) {
		return;
	}

	trap_SendClientCommand( va( "team %s %i %i %i\n", str, CG_LimboPanel_GetClass(), weap1, weap2 ) );

	if( forceteam ) {
		CG_EventHandling( CGAME_EVENT_NONE, qfalse );
	}

	// print center message
	switch( CG_LimboPanel_GetTeam() ) {
		case TEAM_AXIS:
			str = "Axis";
			break;
		case TEAM_ALLIES:
			str = "Allied";
			break;
		default: // rain - added default
			str = "unknown";
			break;
	}


	{
		weaponType_t* wt = WM_FindWeaponTypeForWeapon( weap1 );
		CG_PriorityCenterPrint( va( "You will spawn as an %s %s with a %s.", str, BG_ClassnameForNumber( CG_LimboPanel_GetClass() ), wt ? wt->desc : "^1UNKNOWN WEAPON" ), SCREEN_HEIGHT - 88, SMALLCHAR_WIDTH, -1 );	
	}

	cgs.limboLoadoutSelected = qtrue;
	cgs.limboLoadoutModified = qtrue;
}

qboolean CG_LimboPanel_OkButton_KeyDown( panel_button_t* button, int key ) {
	if( key == K_MOUSE1 ) {
		SOUND_SELECT;

		CG_LimboPanel_SendSetupMsg( qtrue );

		return qtrue;
	}

	return qfalse;
}

qboolean CG_LimboPanel_TeamButton_KeyDown( panel_button_t* button, int key ) {
	if( key == K_MOUSE1 ) {
		SOUND_SELECT;

		if(cgs.ccSelectedTeam != button->data[0]) {
			int oldmax = CG_LimboPanel_GetMaxObjectives();

			cgs.ccSelectedTeam = button->data[0];

			if( cgs.ccSelectedObjective == oldmax ) {
				cgs.ccSelectedObjective = CG_LimboPanel_GetMaxObjectives();
			}

			CG_LimboPanel_SetSelectedWeaponNumForSlot( 0, 0 );

			CG_LimboPanel_RequestWeaponStats();

			cgs.limboLoadoutModified = qtrue;
		}

		return qtrue;
	}

	return qfalse;
}

void CG_LimboPanel_RenderTeamButton( panel_button_t* button ) {
	qhandle_t shader;
	drawDeploymentControl(button,CG_LimboPanel_GetTeam() == teamOrder[button->data[0]]);
	switch( button->data[0] ) {
		case 0:
			shader = cgs.media.limboTeamButtonAllies;
			break;
		case 1:
			shader = cgs.media.limboTeamButtonAxis;
			break;
		case 2:
			shader = cgs.media.limboTeamButtonSpec;
			break;
		default:
			return;
	}
	
	trap_R_SetColor( NULL );
	CG_DrawPic( button->rect.x, button->rect.y, button->rect.w, button->rect.h, shader );
}

qboolean CG_LimboPanel_ClassButton_KeyDown( panel_button_t* button, int key ) {
	if( CG_LimboPanel_GetTeam() == TEAM_SPECTATOR ) {
		return qfalse;
	}

	// Check if the class is disabled
	if (CG_IsClassDisabled(button->data[1]))
		return qfalse;

	if( key == K_MOUSE1 ) {
		SOUND_SELECT;

		if( cgs.ccSelectedClass != button->data[1] ) {
			cgs.ccSelectedClass = button->data[1];

			CG_LimboPanel_SetSelectedWeaponNumForSlot( 0, 0 );

			CG_LimboPanel_RequestWeaponStats();

			CG_LimboPanel_SendSetupMsg( qfalse );
		}

		return qtrue;
	}

	return qfalse;
}

void CG_LimboPanel_ClassBar_Draw( panel_button_t* button ) {
	const char* text = NULL;
	char buffer[64];
	float w;

	if( BG_CursorInRect( &medalPic0.rect ) ) {
		text = skillNames[0];
	} else if( BG_CursorInRect( &medalPic1.rect ) ) {
		text = skillNames[1];
	} else if( BG_CursorInRect( &medalPic2.rect ) ) {
		text = skillNames[2];
	} else if( BG_CursorInRect( &medalPic3.rect ) ) {
		text = skillNames[3];
	} else if( BG_CursorInRect( &medalPic4.rect ) ) {
		text = skillNames[4];
	} else if( BG_CursorInRect( &medalPic5.rect ) ) {
		text = skillNames[5];
	} else if( BG_CursorInRect( &medalPic6.rect ) ) {
		text = skillNames[6];
	} else if( CG_LimboPanel_GetTeam() == TEAM_SPECTATOR ) {
		text = "JOIN A TEAM";
	} else if( BG_CursorInRect( &classButton0.rect ) ) {
		text = BG_ClassnameForNumber( 0 );
	} else if( BG_CursorInRect( &classButton1.rect ) ) {
		text = BG_ClassnameForNumber( 1 );
	} else if( BG_CursorInRect( &classButton2.rect ) ) {
		text = BG_ClassnameForNumber( 2 );
	} else if( BG_CursorInRect( &classButton3.rect ) ) {
		text = BG_ClassnameForNumber( 3 );
	} else if( BG_CursorInRect( &classButton4.rect ) ) {
		text = BG_ClassnameForNumber( 4 );
	}

	if( !text ) {
		text = BG_ClassnameForNumber( CG_LimboPanel_GetClass() );
	}

	Q_strncpyz( buffer, text, sizeof( buffer ) );
	Q_strupr( buffer );

	w = CG_Text_Width_Ext( buffer, button->font->scalex, 0, button->font->font );
	CG_Text_Paint_Ext( button->rect.x + (button->rect.w - w) * 0.5f, button->rect.y, button->font->scalex, button->font->scaley, button->font->colour, buffer, 0, 0, button->font->style, button->font->font );	
}

void CG_LimboPanel_RenderClassButton( panel_button_t* button ) {
	vec4_t clr = { 1.f, 1.f, 1.f, 0.4f };
	vec4_t clr2 = { 1.f, 1.f, 1.f, 0.75f };
	vec4_t clr3 = { 1.f, 1.f, 1.f, 0.6f };
    vec4_t clr4 = { 1.f, 1.f, 1.f, 0.25f };

	int i;
	float s0, t0, s1, t1;
	float x, y, w, h;
	qboolean skill5 = (cgs.clientinfo[cg.clientNum].skill[BG_ClassSkillForClass(button->data[1])] >= 5) ? qtrue : qfalse;

	drawDeploymentControl(button,CG_LimboPanel_GetTeam() != TEAM_SPECTATOR &&
		!CG_IsClassDisabled(button->data[1]) && button->data[1] == CG_LimboPanel_GetClass());

	for( i = 0; i < 4; i++ ) {
		if( cgs.clientinfo[cg.clientNum].skill[BG_ClassSkillForClass(button->data[1])] <= i ) {
			break;
		}

		if( i == 0 || i == 1 ) {
			s0 = 0.5f;
			s1 = 1.0f;
		} else {
			s0 = 0.0f;
			s1 = 0.5f;
		}
		if( i == 1 || i == 2 ) {
			t0 = 0.5f;
			t1 = 1.0f;
		} else {
			t0 = 0.0f;
			t1 = 0.5f;
		}

		x = button->rect.x + button->rect.w * s0;
		y = button->rect.y + button->rect.h * t0;
		w = button->rect.w * 0.5f;
		h = button->rect.h * 0.5f;

		CG_AdjustFrom640( &x, &y, &w, &h );

		if( CG_LimboPanel_GetTeam() == TEAM_SPECTATOR ) {
			if (skill5) {
				trap_R_DrawStretchPic( x, y, w, h, s0, t0, s1, t1, cgs.media.limboClassButton2Wedge_off_5 );
			} else {
				trap_R_DrawStretchPic( x, y, w, h, s0, t0, s1, t1, cgs.media.limboClassButton2Wedge_off );
			}
		} else {
			if( button->data[1] == CG_LimboPanel_GetClass() ) {
				if (skill5) {
					trap_R_DrawStretchPic( x, y, w, h, s0, t0, s1, t1, cgs.media.limboClassButton2Wedge_on_5 );
				} else {
					trap_R_DrawStretchPic( x, y, w, h, s0, t0, s1, t1, cgs.media.limboClassButton2Wedge_on );
				}
			} else if( BG_CursorInRect( &button->rect ) ) {
				trap_R_SetColor( clr3 );
				if (skill5) {
					trap_R_DrawStretchPic( x, y, w, h, s0, t0, s1, t1, cgs.media.limboClassButton2Wedge_on_5 );
				} else {
					trap_R_DrawStretchPic( x, y, w, h, s0, t0, s1, t1, cgs.media.limboClassButton2Wedge_on );
				}
				trap_R_SetColor( NULL );
			} else {
				if (skill5) {
					trap_R_DrawStretchPic( x, y, w, h, s0, t0, s1, t1, cgs.media.limboClassButton2Wedge_off_5 );
				} else {
					trap_R_DrawStretchPic( x, y, w, h, s0, t0, s1, t1, cgs.media.limboClassButton2Wedge_off );
				}
			}
		}
	}

	
	if( CG_LimboPanel_GetTeam() != TEAM_SPECTATOR && button->data[1] == CG_LimboPanel_GetClass() ) {
		CG_DrawPic( button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.limboClassButtons2[button->data[1]] );
	} else {
        if (CG_LimboPanel_GetTeam() != TEAM_SPECTATOR && CG_IsClassDisabled(button->data[1]))
            trap_R_SetColor( clr4 );
        else
		    trap_R_SetColor( clr2 );
		CG_DrawPic( button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.limboClassButtons2[button->data[1]] );
		trap_R_SetColor( NULL );
	}
}

int CG_LimboPanel_GetMaxObjectives( void ) {
	if( CG_LimboPanel_GetTeam() == TEAM_SPECTATOR ) {
		return 0;
	}

	return atoi( Info_ValueForKey( CG_ConfigString( CS_MULTI_INFO ), "numobjectives" ) );
}

qboolean CG_LimboPanel_ObjectiveText_KeyDown( panel_button_t* button, int key ) {
	int max;

	if( key == K_MOUSE1 ) {
		SOUND_SELECT;

		max = CG_LimboPanel_GetMaxObjectives();

		if( button->data[7] == 0 ) {
			if( ++cgs.ccSelectedObjective > max ) {
				cgs.ccSelectedObjective = 0;
			}
		} else {
			if( --cgs.ccSelectedObjective < 0 ) {
				cgs.ccSelectedObjective = max;
			}
		}

		CG_LimboPanel_RequestObjective();

		return qtrue;
	}

	return qfalse;
}

static int objectiveScroll, objectiveScrollMax;
static rectDef_t objectiveScrollUp, objectiveScrollDown;

void CG_LimboPanel_RenderObjectiveText( panel_button_t* button ) {
	const char* cs;
	char *info, *s, *p;
	float y;
	char buffer[1024];
	int status = 0;

	if( cg_gameType.integer == GT_WOLF_LMS ) {
		//cs = CG_ConfigString( CS_MULTI_MAPDESC ); 
		//Q_strncpyz( buffer, cs, sizeof(buffer) );

		Q_strncpyz( buffer, cg.objMapDescription_Neutral, sizeof(buffer) );
	} else {
		if( CG_LimboPanel_GetTeam() == TEAM_SPECTATOR ) {
			//cs = CG_ConfigString( CS_MULTI_MAPDESC3 );
			//Q_strncpyz( buffer, cs, sizeof(buffer) );

			Q_strncpyz( buffer, cg.objMapDescription_Neutral, sizeof(buffer) );
		} else {
			if( cgs.ccSelectedObjective != CG_LimboPanel_GetMaxObjectives() ) {
				cs = CG_ConfigString( CS_MULTI_OBJECTIVE );

				if( CG_LimboPanel_GetTeam() == TEAM_AXIS ) {
					//info = Info_ValueForKey( cs, "axis_desc" );
					info = cg.objDescription_Axis[cgs.ccSelectedObjective];
					status = atoi(Info_ValueForKey( cs, va( "x%i", cgs.ccSelectedObjective+1 )));
				} else {
					//info = Info_ValueForKey( cs, "allied_desc" );
					info = cg.objDescription_Allied[cgs.ccSelectedObjective];
					status = atoi(Info_ValueForKey( cs, va( "a%i", cgs.ccSelectedObjective+1 )));
				}

				if(!(info && *info)) {
					info = "No Information Supplied";
				}
				
				Q_strncpyz( buffer, info, sizeof(buffer) );
			} else {
				//cs = CG_ConfigString( CG_LimboPanel_GetTeam() == TEAM_AXIS ? CS_MULTI_MAPDESC2 : CS_MULTI_MAPDESC );
				//Q_strncpyz( buffer, cs, sizeof(buffer) );

				if( CG_LimboPanel_GetTeam() == TEAM_AXIS ) {
					Q_strncpyz( buffer, cg.objMapDescription_Axis, sizeof(buffer) );
				} else {
					Q_strncpyz( buffer, cg.objMapDescription_Allied, sizeof(buffer) );
				}
			}
		}
	}

	while ((s = strchr(buffer, '*'))) {
		*s = '\n';
	}

	CG_FitTextToWidth_Ext( buffer, button->font->scalex, button->rect.w - 16, sizeof(buffer), &cgs.media.limboFont2 );

	int lines = 0;
	for (p = buffer; *p; ++p) {
		if (*p == '\n' || !p[1]) ++lines;
	}
	// Keep a fixed readable line height, including on maps with long briefings.
	const int pageLines = (int)((button->rect.h - 18) / 10);
	objectiveScrollMax = lines > pageLines ? lines - pageLines : 0;
	static int lastObjective = -1, lastTeam = -1;
	if (lastObjective != cgs.ccSelectedObjective || lastTeam != CG_LimboPanel_GetTeam()) objectiveScroll = 0;
	lastObjective = cgs.ccSelectedObjective;
	lastTeam = CG_LimboPanel_GetTeam();
	if (objectiveScroll > objectiveScrollMax) objectiveScroll = objectiveScrollMax;
	y = button->rect.y + 10;
	int line = 0;
	for (s = buffer; *s && line < objectiveScroll + pageLines; s = p + 1, ++line) {
		p = strchr(s, '\n');
		if (p) *p = '\0';
		if (line >= objectiveScroll) {
			CG_Text_Paint_Ext(button->rect.x + 4, y, button->font->scalex, button->font->scaley,
				button->font->colour, s, 0, 0, 0, &cgs.media.limboFont2);
			y += 10;
		}
		if (!p) break;
	}
	if (objectiveScrollMax) {
		const float x = button->rect.x + (status ? 29 : 4), bottom = button->rect.y + button->rect.h;
		objectiveScrollUp = { x, bottom - 15, 20, 14 };
		objectiveScrollDown = { x + 23, bottom - 15, 20, 14 };
		deployText(x + 3, bottom - 3, 17, .20f, objectiveScroll ? colorWhite : deployMuted, "-", true);
		deployText(x + 26, bottom - 3, 17, .20f, objectiveScroll < objectiveScrollMax ? colorWhite : deployMuted, "+", true);
	}

	if( cg_gameType.integer != GT_WOLF_LMS && CG_LimboPanel_GetTeam() != TEAM_SPECTATOR ) {
		const char* ofTxt;
		float w, x;

		if( cgs.ccSelectedObjective == CG_LimboPanel_GetMaxObjectives() ) {
			ofTxt = va( "1 / %i", CG_LimboPanel_GetMaxObjectives()+1 );
		} else {
			ofTxt = va( "%i / %i", cgs.ccSelectedObjective+2, CG_LimboPanel_GetMaxObjectives()+1 );
		}
		
		w = CG_Text_Width_Ext( ofTxt, 0.2f, 0, &cgs.media.limboFont2 );
		
		x = button->rect.x + button->rect.w - w - 4;

		CG_Text_Paint_Ext( x, button->rect.y + button->rect.h - 2, 0.2f, 0.2f, colorWhite, ofTxt, 0, 0, 0, &cgs.media.limboFont2 );
	}

	if (status == 1 || status == 2) {
		const float stamp = 22;
		CG_DrawPic(button->rect.x + 3, button->rect.y + button->rect.h - stamp, stamp, stamp, cgs.media.ccStamps[status - 1]);
	}
}

void CG_LimboPanel_RenderObjectiveBack( panel_button_t* button ) {
	drawDeploymentCard(button);
}

void CG_LimboPanel_RenderCommandMap( panel_button_t* button ) {
	CG_DrawMap( button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.ccFilter, NULL, qtrue, 1.f, qtrue );
	CG_CommandMap_DrawHighlightText();
}

qboolean CG_LimboPanel_RenderLight_GetValue( panel_button_t* button ) {
	switch( button->data[0] ) {
		case 0:
			return (CG_LimboPanel_GetClass() == button->data[1]) ? qtrue : qfalse;
		case 1:
			return (CG_LimboPanel_GetTeam() == teamOrder[button->data[1]]) ? qtrue : qfalse;
	}

	return qfalse;
}

void CG_LimboPanel_RenderLight( panel_button_t* button ) {
	if( CG_LimboPanel_RenderLight_GetValue( button ) ) {
//		if( !button->data[2] || (button->data[2] - cg.time < 0) ) {
			button->data[3] = button->data[3] ^ 1;
//			if( button->data[3] ) {
//				button->data[2] = cg.time + rand() % 200;
//			} else {
//				button->data[2] = cg.time + rand() % 1000;
//			}
//		}

		CG_DrawPic( button->rect.x - 4, button->rect.y - 2, button->rect.w + 4, button->rect.h + 4, button->data[3] ? cgs.media.limboLight_on2 : cgs.media.limboLight_on );
	} else {
		CG_DrawPic( button->rect.x - 4, button->rect.y - 2, button->rect.w + 4, button->rect.h + 4, cgs.media.limboLight_off );	
	}
}

void CG_DrawPlayerHead( rectDef_t *rect, bg_character_t* character, bg_character_t* headcharacter, float yaw, float pitch, qboolean drawHat, hudHeadAnimNumber_t animation, qhandle_t painSkin, int rank, qboolean spectator ) {
	float			len;
	vec3_t			origin;
	vec3_t			mins, maxs, angles;
	float			x, y, w, h;
	refdef_t		refdef;
	refEntity_t		head, hat, mrank;

	if( !character ) {
		return;
	}

	trap_R_SaveViewParms();

	x = rect->x;
	y = rect->y;
	w = rect->w;
	h = rect->h;

	CG_AdjustFrom640( &x, &y, &w, &h );

	memset( &refdef, 0, sizeof( refdef ) );

	refdef.rdflags = RDF_NOWORLDMODEL;
	AxisClear( refdef.viewaxis );

	refdef.fov_x = 8;
	refdef.fov_y = 10;

	refdef.x      = int( x );
	refdef.y      = int( y );
	refdef.width  = int( w );
	refdef.height = int( h );

	refdef.time = cg.time;

	trap_R_ClearScene();

	// offset the origin y and z to center the head
	trap_R_ModelBounds( character->hudhead, mins, maxs );

	origin[2] = -0.7 * ( mins[2] + maxs[2] );
	origin[1] = 0.5 * ( mins[1] + maxs[1] );

	// calculate distance so the head nearly fills the box
	// assume heads are taller than wide
	len = 3.5f * ( maxs[2] - mins[2] );		
	origin[0] = len / tan( 10.0f ); // 0.268;	// len / tan( fov/2 )

	angles[PITCH] = pitch;
	angles[YAW] = yaw;
	angles[ROLL] = 0;

	memset( &head, 0, sizeof( head ) );
	AnglesToAxis( angles, head.axis );
	VectorCopy( origin, head.origin );
	head.hModel = headcharacter->hudhead;
	head.customSkin = headcharacter->hudheadskin;
	head.renderfx = RF_NOSHADOW | RF_FORCENOLOD;		// no stencil shadows
	
	// ydnar: light the model with the current lightgrid
	//VectorCopy( cg.refdef.vieworg, head.lightingOrigin );
	if( !cg.showGameView )
		head.renderfx |= /*RF_LIGHTING_ORIGIN |*/ RF_MINLIGHT;

	CG_HudHeadAnimation( headcharacter, &cg.predictedPlayerEntity.pe.hudhead, &head.oldframe, &head.frame, &head.backlerp, animation );

	if( drawHat ) {
		memset( &hat, 0, sizeof( hat ) );
		hat.hModel = character->accModels[ACC_HAT];
		hat.customSkin = character->accSkins[ACC_HAT];
		hat.renderfx = RF_NOSHADOW | RF_FORCENOLOD;		// no stencil shadows
		
		// ydnar: light the model with the current lightgrid
		//VectorCopy( cg.refdef.vieworg, hat.lightingOrigin );
		if( !cg.showGameView )
			hat.renderfx |= /*RF_LIGHTING_ORIGIN |*/ RF_MINLIGHT;
		
		CG_PositionEntityOnTag( &hat, &head, "tag_mouth", 0, NULL);

		if( rank ) {
			memset( &mrank, 0, sizeof( mrank ) );

			mrank.hModel = character->accModels[ ACC_RANK ];
			mrank.customShader = rankicons[ rank ][ 1 ].shader;
			mrank.renderfx = RF_NOSHADOW | RF_FORCENOLOD;		// no stencil shadows

			CG_PositionEntityOnTag( &mrank, &head, "tag_mouth", 0, NULL);
		}
	}

	head.shaderRGBA[0] = 255;
	head.shaderRGBA[1] = 255;
	head.shaderRGBA[2] = 255;
	head.shaderRGBA[3] = 255;

	hat.shaderRGBA[0] = 255;
	hat.shaderRGBA[1] = 255;
	hat.shaderRGBA[2] = 255;
	hat.shaderRGBA[3] = 255;

	mrank.shaderRGBA[0] = 255;
	mrank.shaderRGBA[1] = 255;
	mrank.shaderRGBA[2] = 255;
	mrank.shaderRGBA[3] = 255;

	/*if( spectator ) {
		head.customShader = cgs.media.limboSpectator;
		head.customSkin = 0;
	}*/
	trap_R_AddRefEntityToScene( &head );

	if( painSkin ) {
		head.customShader = 0;
		head.customSkin = painSkin;
		trap_R_AddRefEntityToScene( &head );
	}

	if( drawHat ) {
		/*if( spectator ) {
			hat.customShader = cgs.media.limboSpectator;
			hat.customSkin = 0;
		}*/
		trap_R_AddRefEntityToScene( &hat );

		if( rank ) {
			trap_R_AddRefEntityToScene( &mrank );
		}
	}
	trap_R_RenderScene( &refdef );

//bani - render to texture api example
//draws the player head on one of the fueldump textures.
#ifdef TEST_API_RENDERTOTEXTURE
	{
		static int texid = 0;

		if( !texid ) {
			texid = trap_R_GetTextureId( "textures/stone/mxsnow3.tga" );
		}
		trap_R_RenderToTexture( texid, 0, 0, 256, 256 );
	}
#endif

	trap_R_RestoreViewParms();
}

void CG_LimboPanel_RenderHead( panel_button_t* button ) {
	vec4_t clrBack = { 0.05f, 0.05f, 0.05f, 1.f };

	if( CG_LimboPanel_GetTeam() != TEAM_SPECTATOR ) {
		CG_FillRect( button->rect.x, button->rect.y, button->rect.w, button->rect.h, clrBack );
		CG_DrawPlayerHead( &button->rect, CG_LimboPanel_GetCharacter(), CG_LimboPanel_GetCharacter(), 180, 0, qtrue, HD_IDLE4, 0, cgs.clientinfo[ cg.clientNum ].rank, qfalse );
	} else {
		//CG_FillRect( button->rect.x, button->rect.y, button->rect.w, button->rect.h, colorBlack );
		//CG_DrawPlayerHead( &button->rect, BG_GetCharacter( TEAM_ALLIES, PC_SOLDIER ), BG_GetCharacter( TEAM_ALLIES, PC_SOLDIER ), 180, 0, qtrue, HD_IDLE4, 0, 0, qtrue );

		CG_DrawPic( button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.limboSpectator );
	}

	VectorSet( clrBack, .6f, .6f, .6f );
	trap_R_SetColor( clrBack );

	// top / bottom
	CG_DrawPic( button->rect.x, button->rect.y - 2, button->rect.w, 2, cgs.media.limboWeaponCardSurroundH );
	CG_DrawPicST( button->rect.x, button->rect.y + button->rect.h, button->rect.w, 2, 0.f, 1.f, 1.f, 0.f, cgs.media.limboWeaponCardSurroundH );

	CG_DrawPic( button->rect.x - 2,					button->rect.y,						2,	button->rect.h, cgs.media.limboWeaponCardSurroundV );
	CG_DrawPicST( button->rect.x +  button->rect.w, button->rect.y,						2,	button->rect.h, 1.f, 0.f, 0.f, 1.f, cgs.media.limboWeaponCardSurroundV );

	CG_DrawPicST( button->rect.x - 2,				button->rect.y - 2,					2,	2, 0.f, 0.f, 1.f, 1.f, cgs.media.limboWeaponCardSurroundC );
	CG_DrawPicST( button->rect.x + button->rect.w,	button->rect.y - 2,					2,	2, 1.f, 0.f, 0.f, 1.f, cgs.media.limboWeaponCardSurroundC );
	CG_DrawPicST( button->rect.x + button->rect.w,	button->rect.y + button->rect.h,	2,	2, 1.f, 1.f, 0.f, 0.f, cgs.media.limboWeaponCardSurroundC );
	CG_DrawPicST( button->rect.x - 2,				button->rect.y + button->rect.h,	2,	2, 0.f, 1.f, 1.f, 0.f, cgs.media.limboWeaponCardSurroundC );

	trap_R_SetColor( NULL );
}

qboolean CG_LimboPanel_Filter_KeyDown( panel_button_t* button, int key ) {
	if( key == K_MOUSE1 ) {
		SOUND_FILTER;

		cgs.ccFilter ^= (1 << button->data[0]);
		return qtrue;
	}

	return qfalse;
}

void CG_LimboPanel_Filter_Draw( panel_button_t* button ) {
	const bool enabled = !(cgs.ccFilter & (1 << button->data[0]));
	drawDeploymentControl(button,enabled);
	vec4_t tint = { 1,1,1, enabled ? 1.f : .45f };
	trap_R_SetColor(tint);
	CG_DrawPic( button->rect.x+1, button->rect.y+1, button->rect.w-2, button->rect.h-2, cgs.media.ccFilterPics[button->data[0]] );
	trap_R_SetColor(NULL);
}


void CG_LimboPanel_RenderSkillIcon( panel_button_t* button ) {
	qhandle_t shader;
	if( cg_gameType.integer == GT_WOLF_LMS /*|| CG_LimboPanel_GetTeam() == TEAM_SPECTATOR*/ ) {
		return;
	}

	switch( button->data[0] ) {
		case 0:
			shader = cgs.media.limboSkillsBS;
			break;
		case 1:
			shader = cgs.media.limboSkillsLW;
			break;
		case 2:
			shader = cgs.media.limboClassButtons[CG_LimboPanel_GetClass()];
			break;
		default:
			return;
	}

	CG_DrawPic( button->rect.x, button->rect.y, button->rect.w, button->rect.h, shader );
}


qboolean CG_LimboPanel_WeaponLights_KeyDown( panel_button_t* button, int key ) {
	if( CG_LimboPanel_GetTeam() == TEAM_SPECTATOR ) {
		return qfalse;
	}

	if( key == K_MOUSE1 ) {
		SOUND_SELECT;

		cgs.ccSelectedWeaponNumber = button->data[0];
		CG_LimboPanel_RequestWeaponStats();
		return qtrue;
	}

	return qfalse;
}

void CG_LimboPanel_WeaponLights( panel_button_t* button ) {
	drawDeploymentControl(button,CG_LimboPanel_GetTeam()!=TEAM_SPECTATOR && button->data[0]==cgs.ccSelectedWeaponNumber);
}

qboolean CG_LimboPanel_WeaponPanel_KeyDown( panel_button_t* button, int key ) {
	button->data[7] = 0;

	if( CG_LimboPanel_GetTeam() == TEAM_SPECTATOR ) {
		return qfalse;
	}

	if( key == K_MOUSE1 ) {
		SOUND_SELECT;

		BG_PanelButtons_SetFocusButton( button );
		return qtrue;
	}

	return qfalse;
}

qboolean CG_LimboPanel_WeaponPanel_KeyUp( panel_button_t* button, int key ) {
	int cnt, i;
	rectDef_t rect;

	if( CG_LimboPanel_GetTeam() == TEAM_SPECTATOR ) {
		return qfalse;
	}

	if( key == K_MOUSE1 ) {
		if( BG_PanelButtons_GetFocusButton() == button ) {

			memcpy( &rect, &button->rect, sizeof( rect ) );
			rect.y -= rect.h;

			cnt = CG_LimboPanel_WeaponCount();
			for( i = 1; i < cnt; i++, rect.y -= rect.h ) {

				if( !BG_CursorInRect( &rect ) ) {
					continue;
				}

				if( !CG_LimboPanel_GetSelectedWeaponNum() ) {
					CG_LimboPanel_SetSelectedWeaponNum( i );
					CG_LimboPanel_SendSetupMsg( qfalse );
				} else {
					if( i <= CG_LimboPanel_GetSelectedWeaponNum() ) {
						CG_LimboPanel_SetSelectedWeaponNum( i -1 );
						CG_LimboPanel_SendSetupMsg( qfalse );
					} else {
						CG_LimboPanel_SetSelectedWeaponNum( i );
						CG_LimboPanel_SendSetupMsg( qfalse );
					}
				}
			}

			BG_PanelButtons_SetFocusButton( NULL );

			return qtrue;
		}
	}

	return qfalse;
}

void CG_LimboPanel_WeaponPanel_DrawWeapon(rectDef_t *rect, weapon_t weap, qboolean highlight, const char *ofTxt, qboolean disabled)
{
	weaponType_t *type = WM_FindWeaponTypeForWeapon(weap);
	if (!type) return;
	const bool hover = highlight && BG_CursorInRect(rect);
	vec4_t fill;
	Vector4Copy(hover ? deploymentHover : deploymentCard, fill);
	fill[3] = 1; // Expanded rows cover the team and class choices below.
	CG_FillRect(rect->x, rect->y, rect->w, rect->h, fill);
	CG_FillRect(rect->x, rect->y+rect->h-1, rect->w, 1, hover ? deploymentAccent : deployLine);
	const float scale = rect->h < 20 ? .17f : .23f;
	deployText(rect->x+9,rect->y+rect->h*.68f,rect->w-101,scale,
	           disabled ? deployMuted : colorWhite,type->desc,true);
	deployText(rect->x+rect->w-90,rect->y+rect->h*.68f,82,scale*.85f,deployMuted,
	           disabled ? va("%s   LOCKED",ofTxt) : ofTxt);
}

#define BRDRSIZE 4

static vec4_t clrBackBorder = { 0.1f, 0.1f, 0.1f, 1.f };
static vec4_t clrBackBorder2 = { 0.2f, 0.2f, 0.2f, 1.f };

void CG_DrawBorder( float x, float y, float w, float h, qboolean fill, qboolean drawMouseOver ) {
	// top / bottom
	CG_DrawPic( x, y - BRDRSIZE, w, BRDRSIZE, cgs.media.limboWeaponCardSurroundH );
	CG_DrawPicST( x, y + h, w, BRDRSIZE, 0.f, 1.f, 1.f, 0.f, cgs.media.limboWeaponCardSurroundH );

	CG_DrawPic( x - BRDRSIZE, y, BRDRSIZE, h, cgs.media.limboWeaponCardSurroundV );
	CG_DrawPicST( x + w, y, BRDRSIZE, h, 1.f, 0.f, 0.f, 1.f, cgs.media.limboWeaponCardSurroundV );

	CG_DrawPicST( x - BRDRSIZE, y - BRDRSIZE,	BRDRSIZE, BRDRSIZE, 0.f, 0.f, 1.f, 1.f, cgs.media.limboWeaponCardSurroundC );
	CG_DrawPicST( x + w,		y - BRDRSIZE,	BRDRSIZE, BRDRSIZE, 1.f, 0.f, 0.f, 1.f, cgs.media.limboWeaponCardSurroundC );
	CG_DrawPicST( x + w,		y + h,			BRDRSIZE, BRDRSIZE, 1.f, 1.f, 0.f, 0.f, cgs.media.limboWeaponCardSurroundC );
	CG_DrawPicST( x - BRDRSIZE,	y + h,			BRDRSIZE, BRDRSIZE, 0.f, 1.f, 1.f, 0.f, cgs.media.limboWeaponCardSurroundC );

	if( fill ) {
		if( drawMouseOver ) {
			rectDef_t rect;

			rect.x = x;
			rect.y = y;
			rect.w = w;
			rect.h = h;			

			if( BG_CursorInRect( &rect ) ) {
				CG_FillRect( x, y, w, h, clrBackBorder2 );
			} else {
				CG_FillRect( x, y, w, h, clrBackBorder );
			}
		} else {
			CG_FillRect( x, y, w, h, clrBackBorder );
		}
	}
}

void CG_LimboPanel_Border_Draw( panel_button_t* button ) {
	drawDeploymentControl(button);
}


void CG_LimboPanel_WeaponPanel( panel_button_t* button ) {
	weapon_t weap = CG_LimboPanel_GetSelectedWeapon();
	int cnt = CG_LimboPanel_WeaponCount();

	if( cgs.ccSelectedWeapon2 >= CG_LimboPanel_WeaponCount_ForSlot( 0 ) ) {
		cgs.ccSelectedWeapon2 = CG_LimboPanel_WeaponCount_ForSlot( 0 ) - 1;
	}

	if( CG_LimboPanel_GetTeam() == TEAM_SPECTATOR ) {
		drawDeploymentCard(button);
		CG_Text_Paint_Ext( button->rect.x + 4, button->rect.y + 12, weaponPanelNameFont.scalex, weaponPanelNameFont.scaley, weaponPanelNameFont.colour, "SPECTATOR", 0, 0, weaponPanelNameFont.style, weaponPanelNameFont.font );

		return;
	}

	if( BG_PanelButtons_GetFocusButton() == button && cnt > 1 ) {
		int i, x;
		rectDef_t rect;
		memcpy( &rect, &button->rect, sizeof( rect ) );

		CG_LimboPanel_WeaponPanel_DrawWeapon( &rect, weap, qtrue, va( "%i / %i", CG_LimboPanel_GetSelectedWeaponNum()+1, cnt ), CG_LimboPanel_RealWeaponIsDisabled( weap ) );
		if( BG_CursorInRect( &rect ) ) {
			if( button->data[7] != 0 ) {
				SOUND_FOCUS;

				button->data[7] = 0;
			}
		}
		rect.y -= rect.h;

		// render in expanded mode ^
		for( i = 0, x = 1; i < cnt; i++ ) {
			weapon_t cycleWeap = CG_LimboPanel_GetWeaponForNumber( i, cgs.ccSelectedWeaponNumber, qtrue );
			if( cycleWeap != weap ) {
				CG_LimboPanel_WeaponPanel_DrawWeapon( &rect, cycleWeap, qtrue, va( "%i / %i", i+1, cnt ), CG_LimboPanel_RealWeaponIsDisabled( cycleWeap ) );

				if( BG_CursorInRect( &rect ) ) {
					if( button->data[7] != x ) {
						SOUND_FOCUS;

						button->data[7] = x;
					}
				}

				rect.y -= rect.h;
				x++;
			}
		}

		} else {
		CG_LimboPanel_WeaponPanel_DrawWeapon(&button->rect,weap,cnt>1 ? qtrue : qfalse,
		    va("%i / %i",CG_LimboPanel_GetSelectedWeaponNum()+1,cnt),CG_LimboPanel_RealWeaponIsDisabled(weap));
		if (cnt>1) {
			deployText(button->rect.x+button->rect.w-20,button->rect.y+button->rect.h*.68f,14,.22f,deploymentAccent,"^",true);
		}
	}
}

void CG_LimboPanel_RenderCounterNumber( float x, float y, float w, float h, float number, qhandle_t shaderBack, qhandle_t shaderRoll, int numbuttons ) {
	float numberS = (((numbuttons-1)-number) + 0) * (1.f / numbuttons);
	float numberE = (((numbuttons-1)-number) + 1) * (1.f / numbuttons);

	CG_AdjustFrom640( &x, &y, &w, &h );
	trap_R_DrawStretchPic( x, y, w, h, 0, 0,		1, 1,		shaderBack );
	trap_R_DrawStretchPic( x, y, w, h, 0, numberS,	1, numberE, shaderRoll );
}

int CG_LimboPanel_RenderCounter_ValueForButton( panel_button_t* button ) {
	int i, count = 0;

	switch( button->data[0] ) {
		case 0: // class counts
			if( CG_LimboPanel_GetTeam() == TEAM_SPECTATOR || CG_LimboPanel_GetRealTeam() != CG_LimboPanel_GetTeam()) {
				return 0; // dont give class counts unless we are on that team (or spec)
			}
			for( i = 0; i < MAX_CLIENTS; i++ ) {
				if( !cgs.clientinfo[i].infoValid ) {
					continue;
				}
				if( cgs.clientinfo[i].team != CG_LimboPanel_GetTeam() || cgs.clientinfo[i].cls != button->data[1]) {
					continue;
				}

				count++;
			}
			return count;
		case 1: // team counts
			for( i = 0; i < MAX_CLIENTS; i++ ) {
				if( !cgs.clientinfo[i].infoValid ) {
					continue;
				}

				if( cgs.clientinfo[i].team != teamOrder[button->data[1]] ) {
					continue;
				}

				count++;
			}
			return count;
		case 2: // xp
			return cg.xp;
		case 3: // respawn time
			return int( CG_CalculateReinfTime_Float( qtrue ));
		case 4: // skills
			switch( button->data[1] ) {
				case 0:
					count = cgs.clientinfo[cg.clientNum].skill[SK_BATTLE_SENSE];
					break;
				case 1:
					count = cgs.clientinfo[cg.clientNum].skill[SK_LIGHT_WEAPONS];
					break;
				case 2:
					count = cgs.clientinfo[cg.clientNum].skill[BG_ClassSkillForClass(CG_LimboPanel_GetClass())];
					break;
			}

			return (1 << count) - 1;
		case 5: // clock
			if( !cgs.timelimit ) {
				return 0;
			}
			count = int( (( cgs.timelimit * 60 * 1000 ) - ( cg.time - cgs.levelStartTime )) / 1000 );
			switch( button->data[1] ) {
				case 0: // secs
					return count % 60;
				case 1: // mins
					return count / 60;
			}
			return 0;
		case 6: // stats
			switch( button->data[1] ) {
				case 0:
					return cgs.ccWeaponShots;
				case 1:
					return cgs.ccWeaponHits;
				case 2:
					return cgs.ccWeaponShots != 0 ? 100 * cgs.ccWeaponHits / cgs.ccWeaponShots : 0;
			}
	}

	return 0;
}

int CG_LimboPanel_RenderCounter_RollTimeForButton( panel_button_t* button ) {
	float diff;
	switch( button->data[0] ) {
		case 0: // class counts
		case 1: // team counts
			return 100;

		case 4: // skills
			return 1000;

		case 6: // stats
			diff = Q_fabs( button->data[3] - CG_LimboPanel_RenderCounter_ValueForButton( button ));
			if( diff < 5 ) {
				return int( 200 / diff );
			} else {
				return 50;
			}

		case 5: // clock
		case 3: // respawn time
		case 2: // xp
			return 50;
	}

	return 1000;
}

int CG_LimboPanel_RenderCounter_MaxChangeForButton( panel_button_t* button ) {
	switch( button->data[0] ) {
		case 2: // xp
		case 6: // stats
			return 5;
	}

	return 1;
}
int CG_LimboPanel_RenderCounter_NumRollers( panel_button_t* button ) {
	switch( button->data[0] ) {
		case 0: // class counts
		case 1: // team counts
		case 5: // clock
		case 3: // respawn time
			return 2;

		case 4: // skills
			if( cg_gameType.integer == GT_WOLF_LMS /*|| CG_LimboPanel_GetTeam() == TEAM_SPECTATOR*/ ) {
				return 0;
			}
			return NUM_SKILL_LEVELS - 1;

		case 6: // stats
			switch( button->data[1] ) {
				case 0:
				case 1:
					return 4;
				case 2:
					return 3;
			}

		case 2: // xp
			if( cg_gameType.integer == GT_WOLF_LMS ) {
				return 0;
			}
			return 6;
	}

	return 0;
}

qboolean CG_LimboPanel_RenderCounter_CountsDown( panel_button_t* button ) {
	switch( button->data[0] ) {
		case 4: // skill
		case 2: // xp
			return qfalse;

		default:
			break;
	}

	return qtrue;
}

qboolean CG_LimboPanel_RenderCounter_CountsUp( panel_button_t* button ) {
	switch( button->data[0] ) {
		case 4: // skill
		case 3: // respawn time
		case 5: // clock
			return qfalse;

		default:
			break;
	}

	return qtrue;
}

qboolean CG_LimboPanel_RenderCounter_StartSet( panel_button_t* button ) {
	switch( button->data[0] ) {
		case 3: // respawn time
		case 5: // clock
			return qtrue;

		default:
			break;
	}

	return qfalse;
}



void CG_LimboPanel_RenderMedal( panel_button_t* button ) {	
	drawDeploymentCard(button);
	if( cgs.clientinfo[cg.clientNum].medals[button->data[0]] ) {
		CG_DrawPic( button->rect.x - 2, button->rect.y, button->rect.w + 4, button->rect.h, cgs.media.medals[button->data[0]] );
	}
}

qboolean CG_LimboPanel_RenderCounter_IsReversed( panel_button_t* button ) {
	switch( button->data[0] ) {
		case 4: // skill
			return qtrue;

		default:
			break;
	}

	return qfalse;
}

void CG_LimboPanel_RenderCounter_GetShaders( panel_button_t* button, qhandle_t* shaderBack, qhandle_t* shaderRoll, int* numimages ) {
	switch( button->data[0] ) {
		case 4: // skills
			*shaderBack = cgs.media.limboStar_back;
			*shaderRoll = cgs.media.limboStar_roll;
			*numimages = 2;
			return;
		default:
			*shaderBack = cgs.media.limboNumber_back;
			*shaderRoll = cgs.media.limboNumber_roll;
			*numimages = 10;
			return;
	}
}

void CG_LimboPanelRenderText_NoLMS( panel_button_t* button ) {
	if( cg_gameType.integer == GT_WOLF_LMS ) {
		return;
	}

	BG_PanelButtonsRender_Text( button );
}

void CG_LimboPanelRenderText_SkillsText( panel_button_t* button ) {
	if( cg_gameType.integer == GT_WOLF_LMS /*|| CG_LimboPanel_GetTeam() == TEAM_SPECTATOR*/) {
		return;
	}

	BG_PanelButtonsRender_Text( button );
}

void CG_LimboPanel_RenderCounter(panel_button_t *button) {
	const int digits = CG_LimboPanel_RenderCounter_NumRollers(button);
	if (!digits) return;
	const int value = CG_LimboPanel_RenderCounter_ValueForButton(button);
	const rectDef_t &r = button->rect;
	if (button->data[0] == 4) {
		for (int i=0;i<digits;++i)
			CG_FillRect(r.x+i*r.w/digits,r.y+4,r.w/digits-2,r.h-8,
			            (value & (1<<i)) ? deploymentAccent : deploymentHover);
		return;
	}

	const char *label = button->data[0] == 5 ? va("%02d",value) : va("%d",value);
	float scale = .25f;
	int width = CG_Text_Width_Ext(label,scale,0,&cgs.media.limboFont2);
	if (width>r.w) scale *= r.w/width;
	CG_Text_Paint_Centred_Ext(r.x+r.w*.5f,r.y+r.h*.82f,scale,scale,colorWhite,label,0,0,0,&cgs.media.limboFont2);
}

static panel_button_t *teamChoices[] = { &teamButton0, &teamButton1, &teamButton2 };
static panel_button_t *teamCounts[] = { &teamCounter0, &teamCounter1, &teamCounter2 };
static panel_button_t *classChoices[] = { &classButton0, &classButton1, &classButton2, &classButton3, &classButton4 };
static panel_button_t *classCounts[] = { &classCounter0, &classCounter1, &classCounter2, &classCounter3, &classCounter4 };
static panel_button_t *medals[] = { &medalPic0, &medalPic1, &medalPic2, &medalPic3, &medalPic4, &medalPic5, &medalPic6 };
static panel_button_t *deploymentInputs[] = {
	&nameEdit, &teamButton0, &teamButton1, &teamButton2, &classButton0, &classButton1,
	&classButton2, &classButton3, &classButton4, &weaponLight1, &weaponLight2,
	&filterButton0, &filterButton1, &filterButton2, &filterButton3, &filterButton4,
	&filterButton5, &filterButton6, &filterButton7, &plusButton, &minusButton, &briefingButton,
	&objectivePanelButtonUp, &objectivePanelButtonDown, &okButton, &cancelButton, NULL
};
static panel_button_t weaponChoices[MAX_WEAPS_PER_CLASS + 2];
static panel_button_t mapLayer;

static void setDeployRect(panel_button_t &button, float x, float y, float w, float h)
{
	button.rect.x = x;
	button.rect.y = y;
	button.rect.w = w;
	button.rect.h = h;
}

float CG_LimboPanel_Left()
{
	const float fullWidth = 640 + 2 * cgs.wideXoffset;
	return 12 + (fullWidth > 766 ? (fullWidth - 766) * .5f : 0.f);
}

static void deploySurface(panel_button_t &button, bool selected, bool enabled = true)
{
	const rectDef_t &r = button.rect;
	const bool hover = enabled && BG_CursorInRect(&button.rect);
	CG_FillRect(r.x, r.y, r.w, r.h, hover ? deploymentHover : selected ? deploySelected : deploymentCard);
	CG_FillRect(r.x, r.y + r.h - 1, r.w, 1, selected || hover ? deploymentAccent : deployLine);
}

static void deployAction(panel_button_t &button, const char *label, bool primary)
{
	deploySurface(button, primary);
	const rectDef_t &r = button.rect;
	CG_Text_Paint_Centred_Ext(r.x + r.w * .5f, r.y + r.h * .67f, .20f, .20f,
		primary ? deploymentAccent : colorWhite, CG_TranslateString(label), 0, 0, 0, &cgs.media.limboFont1);
}

static void deploySection(float x, float y, float width, const char *label)
{
	label = CG_TranslateString(label);
	deployText(x, y, width, .20f, deploymentAccent, label, true);
	const float start = CG_Text_Width_Ext(label, .20f, 0, &cgs.media.limboFont1) + 8;
	if (width > start) CG_FillRect(x + start, y - 3, width - start, 1, deployLine);
}

static void drawMissionColumn(float x, float w)
{
	deploySection(x, 46, w, "COMMAND MAP");
	const float mapSize = 281;
	setDeployRect(commandmapPanel, x, 53, mapSize, mapSize);
	CG_LimboPanel_RenderCommandMap(&commandmapPanel);
	const float toolsX = x + mapSize + 5;
	panel_button_t *filters[] = { &filterButton0, &filterButton1, &filterButton2, &filterButton3,
		&filterButton4, &filterButton5, &filterButton6, &filterButton7 };
	for (int i = 0; i < 8; ++i) {
		setDeployRect(*filters[i], toolsX, 53 + i * 25, 22, 22);
		CG_LimboPanel_Filter_Draw(filters[i]);
	}
	setDeployRect(plusButton, toolsX, 258, 22, 19);
	setDeployRect(minusButton, toolsX, 279, 22, 19);
	deployAction(plusButton, "+", false);
	deployAction(minusButton, "-", false);
	if (cgs.ccLayers > 1) {
		setDeployRect(mapLayer, toolsX, 305, 22, 26);
		deployAction(mapLayer, va("%d/%d", cgs.ccSelectedLayer + 1, cgs.ccLayers), false);
	}

	deploySection(x, 355, w - 53, "OBJECTIVES");
	setDeployRect(objectivePanelButtonUp, x + w - 48, 340, 22, 19);
	setDeployRect(objectivePanelButtonDown, x + w - 24, 340, 22, 19);
	deployAction(objectivePanelButtonUp, "<", false);
	deployAction(objectivePanelButtonDown, ">", false);
	const float textX = x + LIMBO_3D_W + 7;
	setDeployRect(objectivePanelText, textX, 361, x + w - textX, 80);
	CG_FillRect(textX, 361, objectivePanelText.rect.w, 80, deploymentCard);
	CG_LimboPanel_RenderObjectiveText(&objectivePanelText);
	if (cg.limboEndCinematicTime > cg.time)
		CG_DrawPic(x, LIMBO_3D_Y, LIMBO_3D_W, LIMBO_3D_H, cgs.media.limboRadioBroadcast);
	if (cg_gameType.integer != GT_WOLF_LMS) {
		setDeployRect(briefingButton, x, 425, LIMBO_3D_W, 16);
		deployAction(briefingButton, cg.limboEndCinematicTime > cg.time ? "STOP" : "BRIEFING", false);
	} else {
		setDeployRect(briefingButton, x, 425, 0, 0);
	}
}

static void drawTeamAndClass(float x, float w, bool playing)
{
	deploySection(x, 46, w, "TEAM");
	qhandle_t flags[] = { cgs.media.alliedFlag, cgs.media.axisFlag, cgs.media.limboTeamButtonSpec };
	const float tw = (w - 8) / 3;
	for (int i = 0; i < 3; ++i) {
		const float left = x + i * (tw + 4);
		const bool selected = CG_LimboPanel_GetTeam() == teamOrder[i];
		setDeployRect(*teamChoices[i], left, 53, tw, 22);
		deploySurface(*teamChoices[i], selected);
		CG_DrawPic(left + 4, 57, 18, 13, flags[i]);
		deployText(left + 25, 67, tw - 43, .20f, selected ? colorWhite : deployMuted, CG_TranslateString(teamLabels[i]), true);
		deployText(left + tw - 15, 67, 13, .19f, deployMuted, va("%d", CG_LimboPanel_RenderCounter_ValueForButton(teamCounts[i])));
	}
	deploySection(x, 91, w, "CLASS");
	const float cw = (w - 12) / 5;
	for (int i = 0; i < 5; ++i) {
		const float left = x + i * (cw + 3);
		const bool enabled = playing && !CG_IsClassDisabled(i);
		const bool selected = enabled && CG_LimboPanel_GetClass() == i;
		setDeployRect(*classChoices[i], left, 97, cw, 37);
		deploySurface(*classChoices[i], selected, enabled);
		vec4_t tint = { 1, 1, 1, enabled ? 1.f : .40f };
		trap_R_SetColor(tint);
		CG_DrawPic(left + 5, 99, 17, 17, cgs.media.limboClassButtons2[i]);
		trap_R_SetColor(NULL);
		deployText(left + cw - 16, 112, 13, .18f, deployMuted, va("%d",CG_LimboPanel_RenderCounter_ValueForButton(classCounts[i])));
		deployText(left + 5, 128, cw - 10, .19f, enabled ? colorWhite : deployMuted,
			CG_TranslateString(BG_ClassnameForNumber(i)));
	}
}

static void drawEquipment(float x, float w, bool playing)
{
	deploySection(x, 151, w, "EQUIPMENT");
	const float col = (w - 5) * .5f;
	panel_button_t *slots[] = { &weaponLight2, &weaponLight1 };
	for (int i = 0; i < 2; ++i) {
		const int slot = slots[i]->data[0];
		const float left = x + i * (col + 5);
		setDeployRect(*slots[i], left, 157, col, 39);
		deploySurface(*slots[i], playing && cgs.ccSelectedWeaponNumber == slot, playing);
		const weapon_t weapon = playing ? CG_LimboPanel_GetSelectedWeaponForSlot(slot) : WP_NONE;
		weaponType_t *type = weapon == WP_NONE ? NULL : WM_FindWeaponTypeForWeapon(weapon);
		const float preview = col * .40f;
		if (type && weapon != WP_KNIFE) {
			float sw, sh, s0, t0, s1, t1;
			qhandle_t shader;
			CG_LimboPanel_GetWeaponCardIconData(weapon, &shader, &sw, &sh, &s0, &t0, &s1, &t1);
			vec4_t back = { .46f, .51f, .53f, 1 };
			CG_FillRect(left + 4, 161, preview, 29, back);
			// Atlas tiles are 256 x 64 (128 x 64 for a single pistol).
			// Fit each tile as a unit and sample inside its first and last texels.
			const float tileW = 256 * sw, tileH = 64 * sh;
			const float fit = (std::min)((preview - 4) / tileW, 25.f / tileH);
			const float pw = tileW * fit, ph = tileH * fit;
			const float du = (s1 - s0) / (2 * tileW), dv = (t1 - t0) / (2 * tileH);
			CG_DrawPicST(left + 4 + (preview - pw) * .5f, 161 + (29 - ph) * .5f,
				pw, ph, s0 + du, t0 + dv, s1 - du, t1 - dv, shader);
		}
		const float nameX = type && weapon != WP_KNIFE ? left + preview + 9 : left + 7;
		deployText(nameX, 170, col - preview - 12, .17f, deployMuted,
			CG_TranslateString(slot ? "PRIMARY" : "SIDEARM"), true);
		deployText(nameX, 185, left + col - nameX - 4, .23f, type ? colorWhite : deployMuted,
			type ? type->desc : playing ? CG_TranslateString("LOCKED") : "--", true);
	}
	if (playing) {
		const int count = CG_LimboPanel_WeaponCount();
		const int selected = CG_LimboPanel_GetSelectedWeaponNum();
		const int rows = (count + 1) / 2;
		const float step = rows > 4 ? 81.f / rows : 20;
		for (int i = 0; i < count; ++i) {
			const float left = x + (i % 2) * (col + 5);
			const float y = 201 + (i / 2) * step;
			const weapon_t weapon = CG_LimboPanel_GetWeaponForNumber(i, cgs.ccSelectedWeaponNumber, qtrue);
			const bool locked = CG_LimboPanel_RealWeaponIsDisabled(weapon);
			const bool active = !locked && i == selected;
			setDeployRect(weaponChoices[i], left, y, col, step - 2);
			deploySurface(weaponChoices[i], active, !locked);
			if (active) CG_FillRect(left, y + 3, 2, step - 8, deploymentAccent);
			weaponType_t *type = WM_FindWeaponTypeForWeapon(weapon);
			if (type) deployText(left + 6, y + step * .60f, col - (locked ? 45 : 12), .21f,
				locked ? deployMuted : colorWhite, type->desc);
			if (locked) deployText(left + col - 36, y + step * .60f, 34, .16f, deploymentAccent, CG_TranslateString("LOCKED"), true);
		}
	} else {
		deployText(x, 222, w, .22f, deployMuted, CG_TranslateString("Select a team to choose equipment."));
	}
	const char *labels[] = { "Shots", "Hits", "Accuracy" };
	const int values[] = { cgs.ccWeaponShots, cgs.ccWeaponHits, CG_LimboPanel_RenderCounter_ValueForButton(&weaponStatsAccCounter) };
	if (playing && CG_LimboPanel_GetSelectedWeapon() != WP_NONE) for (int i = 0; i < 3; ++i)
		deployText(x + i * w / 3, 294, w / 3 - 4, .19f, deployMuted,
			va("%s  %d%s", CG_TranslateString(labels[i]), values[i], i == 2 ? "%" : ""));
}

static void drawIdentity(float x, float w)
{
	deploySection(x, 315, w, "PLAYER");
	setDeployRect(playerLimboHead, x + 2, 325, 39, 48);
	CG_LimboPanel_RenderHead(&playerLimboHead);
	const float inset = x + 50, inner = w - 50;
	deployText(inset, 333, inner, .18f, deployMuted, CG_TranslateString("PLAYER NAME"), true);
	setDeployRect(nameEdit, inset + 4, 338, inner - 8, 21);
	CG_FillRect(inset, 337, inner, 24, deploymentCard);
	CG_FillRect(inset, 360, inner, 1, BG_PanelButtons_GetFocusButton() == &nameEdit ? deploymentAccent : deployLine);
	BG_PanelButton_RenderEdit(&nameEdit);
	if (cg_gameType.integer == GT_WOLF_LMS) return;
	deployText(inset, 376, inner, .20f, deploymentAccent, va("%d XP", cg.xp), true);
	panel_button_t *skills[] = { &playerSkillCounter0, &playerSkillCounter1, &playerSkillCounter2 };
	const int ids[] = { SK_BATTLE_SENSE, SK_LIGHT_WEAPONS, BG_ClassSkillForClass(CG_LimboPanel_GetClass()) };
	const float cell = w / 3;
	for (int i = 0; i < 3; ++i) {
		deployText(x + i * cell, 395, cell - 8, .20f, deployMuted, CG_TranslateString(skillNames[ids[i]]));
		setDeployRect(*skills[i], x + i * cell, 397, cell - 8, 12);
		CG_LimboPanel_RenderCounter(skills[i]);
	}
	float medalX = x;
	const char *caption = CG_TranslateString("No medals");
	for (int i = 0; i < 7; ++i) {
		if (!cgs.clientinfo[cg.clientNum].medals[i]) continue;
		setDeployRect(*medals[i], medalX, 416, 15, 19);
		CG_DrawPic(medalX, 416, 15, 19, cgs.media.medals[i]);
		if (medalX == x) caption = CG_TranslateString("Medals");
		if (BG_CursorInRect(&medals[i]->rect)) caption = CG_TranslateString(skillNames[i]);
		medalX += 17;
	}
	deployText(medalX + (medalX > x ? 4 : 0), 430, x + w - medalX - 4, .18f, deployMuted, caption);
}

static void drawDeploymentPage()
{
	const float fullWidth = 640 + 2 * cgs.wideXoffset;
	const float x = CG_LimboPanel_Left(), right = fullWidth - x;
	const float missionW = 308;
	const float loadout = x + missionW + 15, loadoutW = right - loadout;
	const bool playing = CG_LimboPanel_GetTeam() != TEAM_SPECTATOR;
	// Leave only the objective camera open to the rendered world.
	CG_FillRect(0, 0, fullWidth, LIMBO_3D_Y, deploymentBase);
	CG_FillRect(0, LIMBO_3D_Y, x, LIMBO_3D_H, deploymentBase);
	CG_FillRect(x + LIMBO_3D_W, LIMBO_3D_Y, fullWidth - x - LIMBO_3D_W, LIMBO_3D_H, deploymentBase);
	CG_FillRect(0, LIMBO_3D_Y + LIMBO_3D_H, fullWidth, 480 - LIMBO_3D_Y - LIMBO_3D_H, deploymentBase);
	deployText(x, 24, missionW, .40f, colorWhite, CG_TranslateString("DEPLOYMENT"), true);
	const char *map = cgs.rawmapname;
	if (cgs.arenaInfoLoaded && *cgs.arenaData.longname) map = cgs.arenaData.longname;
	else if (cgs.campaignInfoLoaded && cgs.currentCampaignMap >= 0 &&
		cgs.currentCampaignMap < cgs.campaignData.mapCount && *cgs.campaignData.arenas[cgs.currentCampaignMap].longname)
		map = cgs.campaignData.arenas[cgs.currentCampaignMap].longname;
	deployText(loadout, 23, loadoutW, .31f, colorWhite, map, true);
	CG_FillRect(x, 30, right - x, 1, deployLine);
	drawMissionColumn(x, missionW);
	drawTeamAndClass(loadout, loadoutW, playing);
	drawEquipment(loadout, loadoutW, playing);
	drawIdentity(loadout, loadoutW);
	CG_FillRect(x, 447, right - x, 1, deployLine);
	deployText(x, 466, 124, .21f, deployMuted, va("%s  %02d:%02d", CG_TranslateString("Mission time"),
		CG_LimboPanel_RenderCounter_ValueForButton(&mapTimeCounter2), CG_LimboPanel_RenderCounter_ValueForButton(&mapTimeCounter)));
	deployText(x + 132, 466, missionW - 132, .21f, deployMuted, va("%s  %ds", CG_TranslateString("Reinforcements"),
		CG_LimboPanel_RenderCounter_ValueForButton(&respawnCounter)));
	setDeployRect(cancelButton, right - 144, 452, 61, 21);
	setDeployRect(okButton, right - 78, 452, 78, 21);
	deployAction(cancelButton, "CANCEL", false);
	deployAction(okButton, playing ? "DEPLOY" : "SPECTATE", true);
}

void CG_LimboPanel_Setup(bool opening) {
	clientInfo_t* ci = &cgs.clientinfo[cg.clientNum];
	int i;
	char buffer[256];

	// The server also refreshes client info while the user is editing a loadout.
	// Reset objective, name and active slot only when entering the menu.
	const bool resetView = opening || !cg.showGameView;
	if (resetView) {
		objectiveScroll = 0;
		cgs.limboLoadoutModified = qfalse;
		cgs.ccSelectedWeaponNumber = 1;
		trap_Cvar_VariableStringBuffer("name", buffer, sizeof(buffer));
		trap_Cvar_Set("limboname", buffer);
		if (cgs.ccLayers)
			cgs.ccSelectedLayer = CG_CurLayerForZ((int)cg.predictedPlayerEntity.lerpOrigin[2]);
	}

	if (!cgs.limboLoadoutSelected && !cgs.limboLoadoutModified) {
		for (i = 0; i < 3; ++i) {
			if (teamOrder[i] == ci->team) cgs.ccSelectedTeam = i;
		}
		if (ci->team != TEAM_SPECTATOR) cgs.ccSelectedClass = ci->latchedClass;
		for (int slot = 0; slot < 2; ++slot) {
			const int latched = slot ? ci->latchedweapon : ci->secondaryweapon;
			int &selected = slot ? cgs.ccSelectedWeapon : cgs.ccSelectedWeapon2;
			selected = 0;
			for (i = 0; i < CG_LimboPanel_WeaponCount_ForSlot(slot); ++i) {
				if (CG_LimboPanel_GetWeaponForNumber(i, slot, qtrue) == latched) {
					selected = i;
					break;
				}
			}
		}
	}

	CG_LimboPanel_RequestWeaponStats();
	if (resetView) {
		cgs.ccRequestedObjective = cgs.ccSelectedObjective = CG_LimboPanel_GetMaxObjectives();
		CG_LimboPanel_RequestObjective();
	}

}


void CG_LimboPanel_Init( void ) {
	BG_PanelButtonsSetup( limboPanelButtons );
	C_PanelButtonsSetup( limboPanelButtons, cgs.wideXoffset );  // widescreen offset
}

qboolean CG_LimboPanel_Draw( void ) {
	drawDeploymentPage();

	trap_R_SetColor( NULL );
	CG_DrawPic( cgDC.cursorx, cgDC.cursory, 32, 32, cgs.media.cursorIcon );

	if( cgs.ccRequestedObjective != -1 ) {
		if( cg.time - cgs.ccLastObjectiveRequestTime > 1000 ) {
			if( CG_LimboPanel_GetTeam() == TEAM_SPECTATOR ) {
				if( cgs.ccCurrentCamObjective != -1 || cgs.ccPortalEnt != -1 ) {
					CG_LimboPanel_RequestObjective();
				}
			} else {
				if( (cgs.ccRequestedObjective == cgs.ccSelectedObjective && (cgs.ccCurrentCamObjective != cgs.ccRequestedObjective || cgs.ccPortalEnt != -1)) ) {
					if( !(cgs.ccRequestedObjective == CG_LimboPanel_GetMaxObjectives() && cgs.ccCurrentCamObjective == -1 && cgs.ccPortalEnt == -1) ) {
						CG_LimboPanel_RequestObjective();
					}
				}
			}
		}
	}


	return qtrue;
}

void CG_LimboPanel_KeyHandling( int key, qboolean down ) {
	int b1, b2;
	if (down && objectiveScrollMax && BG_CursorInRect(&objectivePanelText.rect)) {
		if (key == K_MWHEELUP || (key == K_MOUSE1 && BG_CursorInRect(&objectiveScrollUp))) {
			if (objectiveScroll > 0) --objectiveScroll;
			return;
		}
		if (key == K_MWHEELDOWN || (key == K_MOUSE1 && BG_CursorInRect(&objectiveScrollDown))) {
			if (objectiveScroll < objectiveScrollMax) ++objectiveScroll;
			return;
		}
	}
	if( BG_PanelButtonsKeyEvent( key, down, deploymentInputs ) ) {
		return;
	}

	if( down ) {
		cgDC.getKeysForBinding( "openlimbomenu", &b1, &b2 );
		if( (b1 != -1 && b1 == key) || (b2 != -1 && b2 == key)) {
			CG_EventHandling( CGAME_EVENT_NONE, qfalse );
			return;
		}
	}

	if (down && key == K_MOUSE1) {
		if (BG_CursorInRect(&commandmapPanel.rect)) {
			CG_CommandCentreSpawnPointClick(commandmapPanel.rect);
			return;
		}
		if (cgs.ccLayers > 1 && BG_CursorInRect(&mapLayer.rect)) {
			cgs.ccSelectedLayer = (cgs.ccSelectedLayer + 1) % cgs.ccLayers;
			SOUND_SELECT;
			return;
		}
		if (CG_LimboPanel_GetTeam() == TEAM_SPECTATOR) return;
		for (int i = 0; i < CG_LimboPanel_WeaponCount(); ++i) {
			if (!BG_CursorInRect(&weaponChoices[i].rect)) continue;
			const weapon_t weapon = CG_LimboPanel_GetWeaponForNumber(i, cgs.ccSelectedWeaponNumber, qtrue);
			if (!CG_LimboPanel_RealWeaponIsDisabled(weapon) && i != CG_LimboPanel_GetSelectedWeaponNum()) {
				SOUND_SELECT;
				CG_LimboPanel_SetSelectedWeaponNum(i);
				CG_LimboPanel_SendSetupMsg(qfalse);
			}
			return;
		}
	}
}

void CG_LimboPanel_GetWeaponCardIconData( weapon_t weap, qhandle_t* shader, float* w, float* h, float* s0, float* t0, float* s1, float* t1 ) {
	// setup the shader

    // Xmod weapons will use dedicated cards.
    // So we setup all the values assuming this is the case.

    *s0 = 0.0f;
    *s1 = 1.0f;
    *t0 = 0.0f;
    *t1 = 1.0f;
    *w  = 1.0f;
    *h  = 1.0f;

	switch ( weap ) {
        case WP_M97:
            *shader = cgs.media.limboWeaponCard_M97;
            return;

        case WP_PPSH:
            *shader = cgs.media.limboWeaponCard3;
            *t1 = 1.0f / 8.0f; // First 64-pixel row of the 256x512 atlas.
            return;

		case WP_MORTAR:
		case WP_PANZERFAUST:
		case WP_FLAMETHROWER:
		case WP_FG42:
		case WP_MOBILE_MG42:
		case WP_MP40:
		case WP_STEN:
		case WP_THOMPSON:
			*shader = cgs.media.limboWeaponCard1;
			break;

		case WP_COLT:
		case WP_LUGER:
		case WP_AKIMBO_COLT:
		case WP_AKIMBO_LUGER:
		case WP_AKIMBO_SILENCEDCOLT:
		case WP_AKIMBO_SILENCEDLUGER:
		case WP_SILENCED_COLT:
		case WP_SILENCER:
		case WP_CARBINE:
		case WP_GARAND:
		case WP_KAR98:
		case WP_K43:
			*shader = cgs.media.limboWeaponCard2;
			break;
		
		default: // shouldn't happen
			*shader = 0;
	}

	// setup s co-ords
	switch( weap ) {
		case WP_SILENCED_COLT:
		case WP_SILENCER:
		case WP_LUGER:
		case WP_COLT:
			*s0 = 0;
			*s1 = 0.5f;
			break;
		default:
			*s0 = 0;
			*s1 = 1;
			break;
	}

	// setup t co-ords
	switch( weap ) {
		case WP_AKIMBO_SILENCEDLUGER:
		case WP_SILENCER:
		case WP_MORTAR:
			*t0 = 0/8.f;
			*t1 = 1/8.f;
			break;
		case WP_AKIMBO_SILENCEDCOLT:
		case WP_SILENCED_COLT:
		case WP_PANZERFAUST:
			*t0 = 1/8.f;
			*t1 = 2/8.f;
			break;
		case WP_LUGER:
		case WP_AKIMBO_LUGER:
		case WP_FLAMETHROWER:
			*t0 = 2/8.f;
			*t1 = 3/8.f;
			break;
		case WP_AKIMBO_COLT:
		case WP_COLT:
		case WP_FG42:
			*t0 = 3/8.f;
			*t1 = 4/8.f;
			break;
		case WP_CARBINE:
		case WP_MOBILE_MG42:
			*t0 = 4/8.f;
			*t1 = 5/8.f;
			break;
		case WP_KAR98:
		case WP_MP40:
			*t0 = 5/8.f;
			*t1 = 6/8.f;
			break;
		case WP_K43:
		case WP_STEN:
			*t0 = 6/8.f;
			*t1 = 7/8.f;
			break;
		case WP_GARAND:
		case WP_THOMPSON:
			*t0 = 7/8.f;
			*t1 = 8/8.f;
			break;
		default: // shouldn't happen
			*t0 = 0.0;
			*t1 = 1.0;
			break;
	}

	*h = 1.f;
	switch( weap ) {
		case WP_SILENCED_COLT:
		case WP_SILENCER:
		case WP_COLT:
		case WP_LUGER:
			*w = 0.5f;
			break;
		default:
			*w = 1.f;
			break;
	}
}

// Gordon: Utility funcs
team_t CG_LimboPanel_GetTeam( void ) {
	return teamOrder[cgs.ccSelectedTeam];
}

team_t CG_LimboPanel_GetRealTeam( void ) {
	return cgs.clientinfo[cg.clientNum].team == TEAM_SPECTATOR ? CG_LimboPanel_GetTeam() : cgs.clientinfo[cg.clientNum].team;
}

int CG_LimboPanel_GetClass( void ) {
	if (cvars::bg_sniperWar.ivalue) return PC_COVERTOPS;
	if (cvars::bg_panzerWar.ivalue) return PC_SOLDIER;
	return cgs.ccSelectedClass;
}

bg_character_t* CG_LimboPanel_GetCharacter( void ) {
	return BG_GetCharacter( CG_LimboPanel_GetTeam(), CG_LimboPanel_GetClass() );
}

bg_playerclass_t* CG_LimboPanel_GetPlayerClass( void ) {
	return BG_GetPlayerClassInfo( CG_LimboPanel_GetTeam(), CG_LimboPanel_GetClass() );
}

int CG_LimboPanel_WeaponCount( void ) {
	return CG_LimboPanel_WeaponCount_ForSlot( cgs.ccSelectedWeaponNumber );
}

int CG_LimboPanel_WeaponCount_ForSlot( int number ) {
	if( number == 1 ) {
		bg_playerclass_t* classInfo = CG_LimboPanel_GetPlayerClass();
		int cnt = 0, i;

		for(i = 0; i < MAX_WEAPS_PER_CLASS; i++) {
			if( !classInfo->classWeapons[i] ) {
				break;
			}

			cnt++;
		}

		// SBW_ENGI - Add Sten to weapon count for Medics and Engineers (both teams)
		if (cvars::bg_weapons.ivalue & SBW_ENGI) {
			int cls = CG_LimboPanel_GetClass();
			if (cls == PC_MEDIC || cls == PC_ENGINEER) {
				cnt++;
			}
		}

		return cnt + (cgs.knifeOnly ? 1 : 0);
	} else {
		if( cgs.clientinfo[cg.clientNum].skill[SK_HEAVY_WEAPONS] >= 4 && CG_LimboPanel_GetClass() == PC_SOLDIER ) {
			if( cgs.clientinfo[cg.clientNum].skill[SK_LIGHT_WEAPONS] >= 4 ) {
				return 3;
			} else {
				return 2;
			}
		} else {
			if( cgs.clientinfo[cg.clientNum].skill[SK_LIGHT_WEAPONS] >= 4 ) {
				return 2;
			} else {
				return 1;
			}
		}
	}
}

static weapon_t weaponAtIndex(int number, int slot)
{
	const int count = CG_LimboPanel_WeaponCount_ForSlot(slot);
	if (CG_LimboPanel_GetTeam() == TEAM_SPECTATOR || number < 0 || number >= count) return WP_NONE;
	if (slot == 1) {
		if (cgs.knifeOnly && number + 1 == count) return WP_KNIFE;
		const bg_playerclass_t *cls = CG_LimboPanel_GetPlayerClass();
		// The optional Sten follows the class table for medics and engineers.
		if (number >= MAX_WEAPS_PER_CLASS || !cls->classWeapons[number]) return WP_STEN;
		return cls->classWeapons[number];
	}
	const bool axis = CG_LimboPanel_GetTeam() == TEAM_AXIS;
	const bool covert = CG_LimboPanel_GetClass() == PC_COVERTOPS;
	if (number == 0) return covert ? (axis ? WP_SILENCER : WP_SILENCED_COLT) : (axis ? WP_LUGER : WP_COLT);
	if (number == 1 && cgs.clientinfo[cg.clientNum].skill[SK_LIGHT_WEAPONS] >= 4)
		return covert ? (axis ? WP_AKIMBO_SILENCEDLUGER : WP_AKIMBO_SILENCEDCOLT) : (axis ? WP_AKIMBO_LUGER : WP_AKIMBO_COLT);
	return axis ? WP_MP40 : WP_THOMPSON;
}

static int availableWeaponIndex(int selected, int slot)
{
	if (!CG_LimboPanel_RealWeaponIsDisabled(weaponAtIndex(selected, slot))) return selected;
	for (int i = 0; i < CG_LimboPanel_WeaponCount_ForSlot(slot); ++i) {
		if (!CG_LimboPanel_RealWeaponIsDisabled(weaponAtIndex(i, slot))) return i;
	}
	return -1;
}

weapon_t CG_LimboPanel_GetWeaponForNumber(int number, int slot, qboolean ignoreDisabled)
{
	return weaponAtIndex(ignoreDisabled ? number : availableWeaponIndex(number, slot), slot);
}

weapon_t CG_LimboPanel_GetSelectedWeaponForSlot(int slot)
{
	return CG_LimboPanel_GetWeaponForNumber(slot == 1 ? cgs.ccSelectedWeapon : cgs.ccSelectedWeapon2, slot, qfalse);
}

void CG_LimboPanel_SetSelectedWeaponNumForSlot( int index, int number ) {
	if( index == 0 ) {
		cgs.ccSelectedWeapon = number;
	} else {
		cgs.ccSelectedWeapon2 = number;
	}
}

weapon_t CG_LimboPanel_GetSelectedWeapon( void ) {
	return CG_LimboPanel_GetWeaponForNumber( CG_LimboPanel_GetSelectedWeaponNum(), cgs.ccSelectedWeaponNumber, qfalse );
}

int CG_LimboPanel_GetSelectedWeaponNum( void ) {
	int &selected = cgs.ccSelectedWeaponNumber ? cgs.ccSelectedWeapon : cgs.ccSelectedWeapon2;
	selected = availableWeaponIndex(selected, cgs.ccSelectedWeaponNumber);
	return selected;
}

void CG_LimboPanel_RequestWeaponStats( void ) {
	extWeaponStats_t weapStat = CG_LimboPanel_GetSelectedWeaponStat();
	if(weapStat == WS_MAX) {
		// Bleh?
		return;
	}

	trap_SendClientCommand( va( "ws %i", weapStat ) );
}

void CG_LimboPanel_RequestObjective( void ) {
	int max = CG_LimboPanel_GetMaxObjectives();

	if( cgs.ccSelectedObjective != max && CG_LimboPanel_GetTeam() != TEAM_SPECTATOR ) {
		trap_SendClientCommand( va("obj %i", cgs.ccSelectedObjective) );
	} else {
		trap_SendClientCommand( va("obj %i", -1) );
	}
	cgs.ccRequestedObjective = cgs.ccSelectedObjective;
	cgs.ccLastObjectiveRequestTime = cg.time;
}


void CG_LimboPanel_SetSelectedWeaponNum( int number ) {
	if (CG_LimboPanel_RealWeaponIsDisabled(weaponAtIndex(number, cgs.ccSelectedWeaponNumber))) return;
	if (cgs.ccSelectedWeaponNumber) cgs.ccSelectedWeapon = number;
	else cgs.ccSelectedWeapon2 = number;

	CG_LimboPanel_RequestWeaponStats();
}

extWeaponStats_t CG_LimboPanel_GetSelectedWeaponStat( void ) {
	return BG_WeapStatForWeapon( CG_LimboPanel_GetSelectedWeapon() );
}

int CG_LimboPanel_TeamCount( weapon_t weap ) {
	int i, cnt;

	if( weap == -1 ) { // we aint checking for a weapon, so always include ourselves
		cnt = 1;
	} else { // we ARE checking for a weapon, so ignore ourselves
		cnt = 0;
	}

	for( i = 0; i < MAX_CLIENTS; i++ ) {
		if( i == cg.clientNum ) {
			continue;
		}

		if( !cgs.clientinfo[i].infoValid ) {
			continue;
		}

		if( cgs.clientinfo[i].team != CG_LimboPanel_GetTeam() ) {
			continue;
		}

		if( weap != -1 ) {
			if( cgs.clientinfo[i].weapon != weap && cgs.clientinfo[i].latchedweapon != weap ) {
				continue;
			}
		}

		cnt++;
	}

	return cnt;
}

qboolean CG_IsHeavyWeapon( weapon_t weap ) {
	int i;

	for( i = 0; i < NUM_HEAVY_WEAPONS; i++ ) {
		if( bg_heavyWeapons[i] == weap ) {
			return qtrue;
		}
	}

	return qfalse;
}

qboolean CG_LimboPanel_RealWeaponIsDisabled(weapon_t weapon)
{
	if (weapon == WP_NONE || CG_LimboPanel_GetTeam() == TEAM_SPECTATOR) return qtrue;
	if (cgs.knifeOnly) return weapon != WP_KNIFE ? qtrue : qfalse;
	if (cvars::bg_sniperWar.ivalue)
		return weapon != (CG_LimboPanel_GetTeam() == TEAM_AXIS ? WP_K43 : WP_GARAND) ? qtrue : qfalse;
	if (cvars::bg_panzerWar.ivalue) return weapon != WP_PANZERFAUST ? qtrue : qfalse;
	if (cgs.clientinfo[cg.clientNum].skill[SK_LIGHT_WEAPONS] >= 4 &&
			(weapon == WP_COLT || weapon == WP_LUGER || weapon == WP_SILENCER || weapon == WP_SILENCED_COLT)) return qtrue;
	const Cvar *limit = NULL;
	switch (weapon) {
		case WP_M97:
			if (!(cvars::bg_weaponsenable.ivalue & WPEN_M97)) return qtrue;
			limit = &cvars::bg_maxM97s;
			break;
		case WP_PPSH:
			if (!(cvars::bg_weaponsenable.ivalue & WPEN_PPSH)) return qtrue;
			limit = &cvars::bg_maxPPSHs;
			break;
		case WP_PANZERFAUST:
			limit = &cvars::bg_maxPanzers;
			break;
		case WP_MOBILE_MG42: limit = &cvars::bg_maxMG42s; break;
		case WP_FLAMETHROWER: limit = &cvars::bg_maxFlamers; break;
		case WP_MORTAR: limit = &cvars::bg_maxMortars; break;
		case WP_KAR98:
		case WP_CARBINE: limit = &cvars::bg_maxGrenLaunchers; break;
		default: return qfalse;
	}

	const int players = CG_LimboPanel_TeamCount((weapon_t)-1);
	const int used = CG_LimboPanel_TeamCount(weapon);
	if (CG_IsHeavyWeapon(weapon) && used >= ceil(players * cgs.weaponRestrictions)) return qtrue;
	if (!limit || limit->ivalue == -1) return qfalse;
	const int maximum = BG_IsPercent(limit->svalue) ? (int)ceil(players * limit->ivalue * .01f) : limit->ivalue;
	return used >= maximum ? qtrue : qfalse;
}
