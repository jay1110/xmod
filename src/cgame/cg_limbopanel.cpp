#include "hud_editor.h"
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
	{ 0.f, 0.f, 0.f, 0.8f },
	0, 0,
	&cgs.media.limboFont2,
};

panel_button_text_t titleLimboFont = {
	0.24f, 0.28f,
	{ 1.f, 1.f, 1.f, 0.6f },
	0, 0,
	&cgs.media.limboFont1,
};

panel_button_text_t titleLimboFontBig = {
	0.3f, 0.3f,
	{ 1.f, 1.f, 1.f, 0.6f },
	0, 0,
	&cgs.media.limboFont1,
};

panel_button_text_t titleLimboFontBigCenter = {
	0.3f, 0.3f,
	{ 1.f, 1.f, 1.f, 0.6f },
	0, ITEM_ALIGN_CENTER,
	&cgs.media.limboFont1,
};

panel_button_text_t spawnLimboFont = {
	0.18f, 0.22f,
	{ 1.f, 1.f, 1.f, 0.6f },
	0, 0,
	&cgs.media.limboFont1,
};

panel_button_text_t weaponButtonFont = {
	0.33f, 0.33f,
	{ 0.f, 0.f, 0.f, 0.6f },
	0, 0,
	&cgs.media.limboFont1,
};

panel_button_text_t weaponPanelNameFont = {
	0.20f, 0.24f,
	{ 1.0f, 1.0f, 1.0f, 0.4f },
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
	{ 0.0f, 0.0f, 0.0f, 0.5f },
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

panel_button_t rightLimboPannel = {
	"gfx/limbo/limbo_back",
	NULL,
	{ 440, 0, 200, 480 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	NULL,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/	
	BG_PanelButtonsRender_Img,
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
	"gfx/limbo/lightup_bar",
	NULL,
	{ 470, 320, 140, 20 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	NULL,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/	
	BG_PanelButtonsRender_Img,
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

	&leftFrame01, &leftFrame02, &leftFrame03, &leftFrame04,
	&leftFrame05, &leftFrame06, &leftFrame07, &leftFrame08,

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

static bool CG_IsClassDisabled(int playerClass)
{
	return CG_LimboPanel_GetTeam() == TEAM_SPECTATOR ||
		BG_ClassLimitReached(playerClass, CG_LimboPanel_TeamClassCount(-1), CG_LimboPanel_TeamClassCount(playerClass));
}

static void CG_LimboPanel_SelectAvailableClass()
{
	if (CG_LimboPanel_GetTeam() == TEAM_SPECTATOR || !CG_IsClassDisabled(cgs.ccSelectedClass)) return;
	for (int playerClass = PC_SOLDIER; playerClass < NUM_PLAYER_CLASSES; ++playerClass) {
		if (!CG_IsClassDisabled(playerClass)) {
			cgs.ccSelectedClass = playerClass;
			cgs.ccSelectedWeapon = 0;
			cgs.ccSelectedWeapon2 = 0;
			return;
		}
	}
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

	if (CG_IsClassDisabled(CG_LimboPanel_GetClass())) {
		CG_PriorityCenterPrint(CG_TranslateString("The requested class is full or disabled."), SCREEN_HEIGHT - 88, SMALLCHAR_WIDTH, -1);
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
			CG_LimboPanel_SelectAvailableClass();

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
//	vec4_t clr = { 1.f, 1.f, 1.f, 1.0f };
	vec4_t clr2 = { 1.f, 1.f, 1.f, 0.4f };

	qhandle_t shader;

	trap_R_SetColor( colorBlack );
	CG_DrawPic( button->rect.x + 1, button->rect.y + 1, button->rect.w, button->rect.h, cgs.media.limboTeamButtonBack_off );

	trap_R_SetColor( NULL );
	CG_DrawPic( button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.limboTeamButtonBack_off );

	if( CG_LimboPanel_GetTeam() == teamOrder[button->data[0]] ) {
		CG_DrawPic( button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.limboTeamButtonBack_on );
	} else if( BG_CursorInRect( &button->rect ) ) {
		trap_R_SetColor( clr2 );
		CG_DrawPic( button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.limboTeamButtonBack_on );
		trap_R_SetColor( NULL );
	}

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

	CG_DrawPic( button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.limboClassButton2Back_off );

	if( CG_LimboPanel_GetTeam() != TEAM_SPECTATOR && !CG_IsClassDisabled(button->data[1]) ) {
		if( button->data[1] == CG_LimboPanel_GetClass() ) {
			CG_DrawPic( button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.limboClassButton2Back_on );
		} else if( BG_CursorInRect( &button->rect ) ) {
			trap_R_SetColor( clr );
			CG_DrawPic( button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.limboClassButton2Back_on );
			trap_R_SetColor( NULL );
		}
	}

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
	const float lineHeight = cg_uiStyle.integer ? 10.f : 8.f;
	const int pageLines = (int)((button->rect.h - 16) / lineHeight);
	float *ink = cg_uiStyle.integer ? colorWhite : colorBlack;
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
				cg_uiStyle.integer ? colorWhite : button->font->colour, s, 0, 0, 0, &cgs.media.limboFont2);
			y += lineHeight;
		}
		if (!p) break;
	}
	if (objectiveScrollMax) {
		const float x = button->rect.x + (status ? 29 : 4), bottom = button->rect.y + button->rect.h;
		objectiveScrollUp = { x, bottom - 15, 20, 14 };
		objectiveScrollDown = { x + 23, bottom - 15, 20, 14 };
		deployText(x + 3, bottom - 3, 17, .20f, cg_uiStyle.integer ? (objectiveScroll ? colorWhite : deployMuted) : colorBlack, "-", true);
		deployText(x + 26, bottom - 3, 17, .20f, cg_uiStyle.integer ? (objectiveScroll < objectiveScrollMax ? colorWhite : deployMuted) : colorBlack, "+", true);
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

		CG_Text_Paint_Ext( x, button->rect.y + button->rect.h - 2, 0.2f, 0.2f, ink, ofTxt, 0, 0, 0, &cgs.media.limboFont2 );
	}

	if (status == 1 || status == 2) {
		if (cg_uiStyle.integer) {
			const float stamp = 22;
			CG_DrawPic(button->rect.x + 3, button->rect.y + button->rect.h - stamp, stamp, stamp, cgs.media.ccStamps[status - 1]);
		} else {
			CG_DrawPic(button->rect.x + 87, button->rect.y + 8, button->rect.w - 174, button->rect.h - 8,
			           cgs.media.ccStamps[status - 1]);
		}
	}
}

void CG_LimboPanel_RenderObjectiveBack( panel_button_t* button ) {
	CG_DrawPic(button->rect.x, button->rect.y, button->rect.w, button->rect.h,
	           cgs.media.limboObjectiveBack[TEAM_SPECTATOR - TEAM_AXIS]);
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

    static lerpFrame_t previewFrame={};
    static bg_character_t *previewHead=nullptr;
    auto *lerp=&cg.predictedPlayerEntity.pe.hudhead;
    if(XmodHud::IsSamplePass()){
        if(previewHead!=headcharacter || previewFrame.oldFrameTime>cg.time)previewFrame={};
        previewHead=headcharacter;
        lerp=&previewFrame;
    }
    CG_HudHeadAnimation(headcharacter,lerp,&head.oldframe,&head.frame,&head.backlerp,animation);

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

		// Mirror the actual map filter masks for UI scripts, including repeated toggles.
		trap_Cvar_Set("ui_limboPrevOptions", va("%d", cgs.ccFilter));
		cgs.ccFilter ^= (1 << button->data[0]);
		trap_Cvar_Set("ui_limboOptions", va("%d", cgs.ccFilter));
		return qtrue;
	}

	return qfalse;
}

void CG_LimboPanel_Filter_Draw( panel_button_t* button ) {
	if( cgs.ccFilter & (1 << button->data[0]) ) {
		CG_DrawPic( button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.ccFilterBackOff );
	} else {
		CG_DrawPic( button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.ccFilterBackOn );
	}

//	CG_DrawPic( button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.ccFilterPics[button->data[0]] );
	CG_DrawPic( button->rect.x+1, button->rect.y+1, button->rect.w-2, button->rect.h-2, cgs.media.ccFilterPics[button->data[0]] );
}

static void drawDeploymentFilter( panel_button_t* button ) {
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
	if( CG_LimboPanel_GetTeam() == TEAM_SPECTATOR ) {
		CG_DrawPic( button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.limboWeaponNumber_off );
	} else {
		CG_DrawPic( button->rect.x, button->rect.y, button->rect.w, button->rect.h, button->data[0] == cgs.ccSelectedWeaponNumber ? cgs.media.limboWeaponNumber_on : cgs.media.limboWeaponNumber_off );
	}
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

// The selected card stays in place; the other slots open above it.
static rectDef_t firstWeaponChoiceRow(const panel_button_t *button, int count)
{
	rectDef_t row = button->rect;
	if (count > 1) row.h = (std::min)(row.h, row.y / (count - 1));
	row.y -= row.h;
	return row;
}

qboolean CG_LimboPanel_WeaponPanel_KeyUp(panel_button_t *button, int key)
{
	if (key != K_MOUSE1 || BG_PanelButtons_GetFocusButton() != button) return qfalse;
	BG_PanelButtons_SetFocusButton(NULL);
	if (CG_LimboPanel_GetTeam() == TEAM_SPECTATOR) return qtrue;
	const int count = CG_LimboPanel_WeaponCount();
	const int selected = CG_LimboPanel_GetSelectedWeaponNum();
	rectDef_t row = firstWeaponChoiceRow(button, selected >= 0 ? count : count + 1);
	for (int i = 0; i < count; ++i) {
		if (i == selected) continue;
		if (BG_CursorInRect(&row)) {
			weapon_t weapon = CG_LimboPanel_GetWeaponForNumber(i, cgs.ccSelectedWeaponNumber, qtrue);
			if (!CG_LimboPanel_RealWeaponIsDisabled(weapon)) {
				CG_LimboPanel_SetSelectedWeaponNum(i);
				CG_LimboPanel_SendSetupMsg(qfalse);
			}
			break;
		}
		row.y -= row.h;
	}
	return qtrue;
}

void CG_LimboPanel_WeaponPanel_DrawWeapon( rectDef_t* rect, weapon_t weap, qboolean highlight, const char* ofTxt, qboolean disabled ) {
	weaponType_t* wt = WM_FindWeaponTypeForWeapon( weap );
	qhandle_t shader = cgs.media.limboWeaponCard;
	int width = CG_Text_Width_Ext( ofTxt, 0.2f, 0, &cgs.media.limboFont2 );
	float x = rect->x + rect->w - width - 4;
	vec4_t clr;

	if (weap == WP_NONE || !wt) {
		CG_DrawPic(rect->x, rect->y, rect->w, rect->h, cgs.media.limboWeaponCard);
		CG_Text_Paint_Ext(rect->x + 4, rect->y + 12, .2f, .24f, colorWhite, CG_TranslateString("LOCKED"),
		                  0, 0, 0, weaponPanelNameFont.font);
		return;
	}

	CG_DrawPic( rect->x, rect->y, rect->w, rect->h, shader );
//	CG_DrawRect( rect->x, rect->y, rect->w, rect->h, 1, colorWhite );
	if( wt->desc ) {
		if( highlight && BG_CursorInRect( rect ) ) {
			Vector4Copy( weaponPanelNameFont.colour, clr );
			clr[3] *= 1.5;
			CG_Text_Paint_Ext( rect->x + 4, rect->y + 12, weaponPanelNameFont.scalex, weaponPanelNameFont.scaley, clr, wt->desc, 0, 0, weaponPanelNameFont.style, weaponPanelNameFont.font );
		} else {
			CG_Text_Paint_Ext( rect->x + 4, rect->y + 12, weaponPanelNameFont.scalex, weaponPanelNameFont.scaley, weaponPanelNameFont.colour, wt->desc, 0, 0, weaponPanelNameFont.style, weaponPanelNameFont.font );
		}
	}

	{
		float x2, y2, w, h, s0, s1, t0, t1;

		trap_R_SetColor( NULL );

		x2 = rect->x;
		y2 = rect->y + (rect->h * 0.25f);

		CG_LimboPanel_GetWeaponCardIconData( weap, &shader, &w, &h, &s0, &t0, &s1, &t1 );

		w *= rect->w;
		h *= rect->h * 0.75f;

		CG_DrawPicST( x2, y2, w, h, s0, t0, s1, t1, shader );

		if( disabled ) {
			vec4_t clr = { 1.f, 1.f, 1.f, 0.6f };

			trap_R_SetColor( clr );
			CG_DrawPic( x2, y2 + 4 + (h - 16)*0.5f, w, 16, cgs.media.limboWeaponCardOOS );
			trap_R_SetColor( NULL );
		}
	}
	CG_Text_Paint_Ext( x, rect->y +rect->h - 2, 0.2f, 0.2f, colorBlack, ofTxt, 0, 0, 0, &cgs.media.limboFont2 );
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
	CG_DrawBorder( button->rect.x, button->rect.y, button->rect.w, button->rect.h, qtrue, qtrue );
}


void CG_LimboPanel_WeaponPanel( panel_button_t* button ) {
	weapon_t weap = CG_LimboPanel_GetSelectedWeapon();
	int cnt = CG_LimboPanel_WeaponCount();

	if( cgs.ccSelectedWeapon2 >= CG_LimboPanel_WeaponCount_ForSlot( 0 ) ) {
		cgs.ccSelectedWeapon2 = CG_LimboPanel_WeaponCount_ForSlot( 0 ) - 1;
	}

	if( CG_LimboPanel_GetTeam() == TEAM_SPECTATOR ) {
		vec4_t clr = { 0.f, 0.f, 0.f, 0.4f };


		CG_DrawPic( button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.limboWeaponCard );

		trap_R_SetColor( clr );
		CG_DrawPic( button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.limboWeaponBlendThingy );
		trap_R_SetColor( NULL );

		CG_Text_Paint_Ext( button->rect.x + 4, button->rect.y + 12, weaponPanelNameFont.scalex, weaponPanelNameFont.scaley, weaponPanelNameFont.colour, "SPECTATOR", 0, 0, weaponPanelNameFont.style, weaponPanelNameFont.font );

		return;
	}

	if( BG_PanelButtons_GetFocusButton() == button && cnt > 1 ) {
		int i, x;
		rectDef_t rect;
		memcpy( &rect, &button->rect, sizeof( rect ) );

		CG_LimboPanel_WeaponPanel_DrawWeapon( &rect, weap, qtrue, va( "%iof%i", CG_LimboPanel_GetSelectedWeaponNum()+1, cnt ), CG_LimboPanel_RealWeaponIsDisabled( weap ) );
		if( BG_CursorInRect( &rect ) ) {
			if( button->data[7] != 0 ) {
				SOUND_FOCUS;

				button->data[7] = 0;
			}
		}
		const int selected = CG_LimboPanel_GetSelectedWeaponNum();
		const int choices = cnt - (selected >= 0 ? 1 : 0);
		rect = firstWeaponChoiceRow(button, choices + 1);
		const float listTop = button->rect.y - choices * rect.h;

		// render in expanded mode ^
		for( i = 0, x = 1; i < cnt; i++ ) {
			weapon_t cycleWeap = CG_LimboPanel_GetWeaponForNumber( i, cgs.ccSelectedWeaponNumber, qtrue );
			if( i != selected ) {
				CG_LimboPanel_WeaponPanel_DrawWeapon( &rect, cycleWeap, qtrue, va( "%iof%i", i+1, cnt ), CG_LimboPanel_RealWeaponIsDisabled( cycleWeap ) );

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

		CG_DrawBorder( button->rect.x, listTop, button->rect.w, button->rect.y + button->rect.h - listTop, qfalse, qfalse );
	} else {
		vec4_t clr = { 0.f, 0.f, 0.f, 0.4f };
		vec4_t clr2 = { 1.f, 1.f, 1.f, 0.4f };

		// render in normal mode
		CG_LimboPanel_WeaponPanel_DrawWeapon( &button->rect, weap, cnt > 1 ? qtrue : qfalse, va( "%iof%i", CG_LimboPanel_GetSelectedWeaponNum()+1, cnt ), CG_LimboPanel_RealWeaponIsDisabled( weap ) );

		if( cnt <= 1 || !BG_CursorInRect( &button->rect ) ) {
			trap_R_SetColor( clr2 );
		}
		CG_DrawPic( button->rect.x + button->rect.w - 20, button->rect.y + 4, 16, 12, cgs.media.limboWeaponCardArrow );


		trap_R_SetColor( clr );
		CG_DrawPic( button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.limboWeaponBlendThingy );
		trap_R_SetColor( NULL );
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
			if (count < 0) return 0;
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
			return cg_uiStyle.integer ? NUM_SKILL_LEVELS - 1 : 4;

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
	CG_DrawPic( button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.medal_back );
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

#define MAX_ROLLERS 8
#define COUNTER_ROLLTOTAL (cg.time - button->data[4])
void CG_LimboPanel_RenderCounter( panel_button_t* button ) {
	float x, w;
	float count[MAX_ROLLERS];
	int i, j;
	qhandle_t shaderBack;
	qhandle_t shaderRoll;
	int numimages;

	float counter_rolltime =	CG_LimboPanel_RenderCounter_RollTimeForButton	( button );
	int num =					CG_LimboPanel_RenderCounter_NumRollers			( button );
	int value =					CG_LimboPanel_RenderCounter_ValueForButton		( button );
	if (!num) return;
	if( num > MAX_ROLLERS ) {
		num = MAX_ROLLERS;
	}

	CG_LimboPanel_RenderCounter_GetShaders( button, &shaderBack, &shaderRoll, &numimages );

	if( COUNTER_ROLLTOTAL < counter_rolltime ) {
		// we're rolling
		float frac = (COUNTER_ROLLTOTAL / counter_rolltime);

		for( i = 0, j = 1; i < num; i++, j *= numimages ) {
			int valueOld = (button->data[3] / j) % numimages;
			int valueNew = (button->data[5] / j) % numimages;

			if( valueNew == valueOld ) {
				count[i] = valueOld;
			} else if( (valueNew > valueOld) != (button->data[5] > button->data[3]) ) {
				// we're flipping around so....
				if(button->data[5] > button->data[3]) {
					count[i] = valueOld + frac;
				} else {
					count[i] = valueOld - frac;
				}
			} else {
				// normal flip
				count[i] = valueOld + ((valueNew - valueOld) * frac);
			}
		}
	} else {
		if( button->data[3] != button->data[5] ) {
			button->data[3] = button->data[5];
		} else if( value != button->data[3] ) {
			int maxchange = abs( value - button->data[3] );
			if( maxchange > CG_LimboPanel_RenderCounter_MaxChangeForButton( button ) ) {
				maxchange = CG_LimboPanel_RenderCounter_MaxChangeForButton( button );
			}

			if( value > button->data[3] ) {
				if( CG_LimboPanel_RenderCounter_CountsUp( button ) ) {
					button->data[5] = button->data[3] + maxchange;
				} else {
//					button->data[3] =
					button->data[5] = value;
				}
			} else {
				if( CG_LimboPanel_RenderCounter_CountsDown( button ) ) {
					button->data[5] = button->data[3] - maxchange;
				} else {
//					button->data[3] =
					button->data[5] = value;
				}
			}
			button->data[4] = cg.time;
		}

		for( i = 0, j = 1; i < num; i++, j *= numimages ) {
			count[i] = (int)(button->data[3] / j);
		}
	}

	x = button->rect.x;
	w = button->rect.w / (float)num;

	if( CG_LimboPanel_RenderCounter_IsReversed( button ) ) {
		for( i = 0; i < num; i++ ) {
			CG_LimboPanel_RenderCounterNumber( x, button->rect.y, w, button->rect.h, count[i], shaderBack, shaderRoll, numimages );

			x += w + button->data[6];
		}
	} else {
		for( i = num-1; i >= 0; i-- ) {
			CG_LimboPanel_RenderCounterNumber( x, button->rect.y, w, button->rect.h, count[i], shaderBack, shaderRoll, numimages );

			x += w + button->data[6];
		}
	}

	if( button->data[0] == 0 || button->data[0] == 1) {
		CG_DrawPic( button->rect.x-2, button->rect.y-2, button->rect.w * 1.4f, button->rect.h+7, cgs.media.limboCounterBorder );
	}
}

static void drawDeploymentSkill(panel_button_t *button)
{
	const int marks = CG_LimboPanel_RenderCounter_NumRollers(button);
	const int value = CG_LimboPanel_RenderCounter_ValueForButton(button);
	const rectDef_t &r = button->rect;
	for (int i = 0; i < marks; ++i)
		CG_FillRect(r.x + i * r.w / marks, r.y + 4, r.w / marks - 2, r.h - 8,
		            (value & (1 << i)) ? deploymentAccent : deploymentHover);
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

// Rectangles are in the same virtual coordinates as the cursor and command map.
struct deploymentLayout_t {
	rectDef_t map, tools, teams, classes, equipment, player, objectives;
	float left, right;
	const char *title;
};

static int deploymentLayoutNumber()
{
	return (int)Com_Clamp(1, 5, cg_limboLayout.integer);
}

static deploymentLayout_t deploymentLayout()
{
	const float full = 640 + 2 * cgs.wideXoffset;
	const float width = (std::min)(full - 20, 854.f);
	const float left = (full - width) * .5f;
	const float right = left + width;
	const float gap = 10;
	deploymentLayout_t l = {};
	l.left = left;
	l.right = right;
	switch (deploymentLayoutNumber()) {
	case 2: { // Map right, player dossier first, controls on the inside edge.
		const float size = (std::min)(width - 278, 381.f);
		const float side = width - size - 21 - gap;
		l.title = "Loadout";
		l.map = {right - size, 48, size, size};
		l.tools = {l.map.x - 21, 48, 17, size};
		l.player = {left, 34, side, 76};
		l.teams = {left, 115, side, 34};
		l.classes = {left, 154, side, 43};
		l.equipment = {left, 202, side, 132};
		l.objectives = {left, 339, side, 100};
		break;
	}
	case 3: { // One selection strip across the top, equipment beside the map.
		const float size = (std::min)(width - 275, 341.f);
		const float sideX = left + size + 21 + gap;
		const float side = right - sideX;
		l.title = "Roster";
		l.teams = {left, 33, size - 4, 42};
		l.classes = {left + size + gap, 33, width - size - gap, 42};
		l.map = {left, 99, size, size};
		l.tools = {left + size + 4, 99, 17, size};
		l.equipment = {sideX, 85, side, 135};
		l.objectives = {sideX, 227, side, 116};
		l.player = {sideX, 350, side, 90};
		break;
	}
	case 4: { // Mission briefing beside the map, team selection at the bottom.
		const float size = (std::min)(width - 266, 321.f);
		const float side = width - size - gap;
		l.title = "Briefing";
		l.map = {right - size, 48, size, size};
		l.tools = {right - size, 48 + size + 3, size, 16};
		l.player = {left, 34, side, 76};
		l.objectives = {left, 117, side, 119};
		l.equipment = {left, 241, side, 142};
		l.teams = {left, 395, side, 45};
		l.classes = {right - size, 395, size, 45};
		break;
	}
	case 5: { // Central map, stacked team/class controls and a single weapon list.
		const float size = (std::min)(width * .51f, 318.f);
		const float roster = (width - size - 2 * gap) * .41f;
		const float mapX = left + roster + gap;
		const float split = width * .46f;
		l.title = "Recon";
		l.map = {mapX, 47, size, size};
		l.tools = {mapX, 50 + size, size, 16};
		l.teams = {left, 33, roster, 100};
		l.classes = {left, 140, roster, 205};
		l.equipment = {mapX + size + gap, 33, right - mapX - size - gap, 334};
		l.player = {left, 386, split - gap, 57};
		l.objectives = {left + split, 386, width - split, 57};
		break;
	}
	default: { // Full-size map on the left with a horizontal filter strip.
		const float size = (std::min)(width - 266, 374.f);
		const float sideX = left + size + gap;
		const float side = right - sideX;
		l.title = "Atlas";
		l.map = {left, 48, size, size};
		l.tools = {left, 51 + size, size, 17};
		l.teams = {sideX, 33, side, 35};
		l.classes = {sideX, 75, side, 45};
		l.equipment = {sideX, 127, side, 137};
		l.player = {sideX, 271, side, 75};
		l.objectives = {sideX, 353, side, 88};
		break;
	}
	}
	return l;
}

// The frame around the objective scene and both 3D passes must use the same rectangle.
static rectDef_t deploymentCamera(const rectDef_t &r)
{
	const float h = (std::min)(r.h - 15 - 14, 66.f);
	return {r.x, r.y + 15, h * (4.f / 3.f), h};
}

// The objective scene is rendered twice, by the view setup and the final 3D pass.
void CG_LimboPanel_SetCameraViewport(refdef_t &view)
{
	rectDef_t rect = cg_uiStyle.integer ? deploymentCamera(deploymentLayout().objectives)
	                                    : rectDef_t{ 287.f + cgs.wideXoffset, 382, 128, 96 };
	CG_AdjustFrom640(&rect.x, &rect.y, &rect.w, &rect.h);
	view.x = (int)rect.x;
	view.y = (int)rect.y;
	if (cg_letterbox.integer) {
		view.y += (int)(rect.h * .075f) & ~1;
		rect.h *= .85f;
	}
	view.width = (int)rect.w & ~1;
	view.height = (int)rect.h & ~1;
}

static void deploySurface(panel_button_t &button, bool selected, bool enabled = true)
{
	const rectDef_t &r = button.rect;
	const bool hover = enabled && BG_CursorInRect(&button.rect);
	CG_FillRect(r.x, r.y, r.w, r.h, hover ? deploymentHover : selected ? deploySelected : deploymentCard);
	CG_FillRect(r.x, r.y + r.h - 1, r.w, 1, selected || hover ? deploymentAccent : deployLine);
}

static void deployAction(panel_button_t &button, const char *label, bool primary, bool enabled = true)
{
	deploySurface(button, primary && enabled, enabled);
	const rectDef_t &r = button.rect;
	CG_Text_Paint_Centred_Ext(r.x + r.w * .5f, r.y + r.h * .67f, .20f, .20f,
		!enabled ? deployMuted : primary ? deploymentAccent : colorWhite, CG_TranslateString(label), 0, 0, 0, &cgs.media.limboFont1);
}

static void deploySection(float x, float y, float width, const char *label)
{
	label = CG_TranslateString(label);
	deployText(x, y, width, .20f, deploymentAccent, label, true);
	const float start = CG_Text_Width_Ext(label, .20f, 0, &cgs.media.limboFont1) + 8;
	if (width > start) CG_FillRect(x + start, y - 3, width - start, 1, deployLine);
}

static void drawMap(const deploymentLayout_t &layout)
{
	const rectDef_t &map = layout.map;
	deploySection(map.x, map.y - 5, map.w, "COMMAND MAP");
	commandmapPanel.rect = map;
	CG_LimboPanel_RenderCommandMap(&commandmapPanel);
	panel_button_t *buttons[] = { &filterButton0, &filterButton1, &filterButton2, &filterButton3,
		&filterButton4, &filterButton5, &filterButton6, &filterButton7, &plusButton, &minusButton, &mapLayer };
	const rectDef_t &tools = layout.tools;
	const bool horizontal = tools.w > tools.h;
	const int count = cgs.ccLayers > 1 ? 11 : 10;
	for (int i = 0; i < count; ++i) {
		const float size = horizontal ? tools.h : tools.w;
		// Group map filters at the start, navigation at the opposite end.
		const float at = i < 8 ? i * (size + 3) : (horizontal ? tools.w : tools.h) - (count - i) * (size + 3) + 3;
		setDeployRect(*buttons[i], tools.x + (horizontal ? at : 0), tools.y + (horizontal ? 0 : at), size, size);
		if (i < 8) drawDeploymentFilter(buttons[i]);
		else deployAction(*buttons[i], i == 8 ? "+" : i == 9 ? "-" : va("%d/%d", cgs.ccSelectedLayer + 1, cgs.ccLayers), false);
	}
}

static void drawObjectives(const rectDef_t &r)
{
	deploySection(r.x, r.y + 8, r.w - 45, "OBJECTIVES");
	setDeployRect(objectivePanelButtonUp, r.x + r.w - 41, r.y - 1, 19, 13);
	setDeployRect(objectivePanelButtonDown, r.x + r.w - 19, r.y - 1, 19, 13);
	deployAction(objectivePanelButtonUp, "<", false);
	deployAction(objectivePanelButtonDown, ">", false);
	const rectDef_t camera = deploymentCamera(r);
	const float textX = camera.x + camera.w + 5;
	setDeployRect(objectivePanelText, textX, camera.y, r.x + r.w - textX, r.h - 15);
	CG_FillRect(textX, camera.y, objectivePanelText.rect.w, objectivePanelText.rect.h, deploymentCard);
	CG_LimboPanel_RenderObjectiveText(&objectivePanelText);
	if (cg.limboEndCinematicTime > cg.time)
		CG_DrawPic(camera.x, camera.y, camera.w, camera.h, cgs.media.limboRadioBroadcast);
	if (cg_gameType.integer != GT_WOLF_LMS) {
		setDeployRect(briefingButton, camera.x, camera.y + camera.h + 1, camera.w, 13);
		deployAction(briefingButton, cg.limboEndCinematicTime > cg.time ? "STOP" : "BRIEFING", false);
	} else {
		setDeployRect(briefingButton, camera.x, camera.y, 0, 0);
	}
}

static void drawTeamAndClass(const deploymentLayout_t &layout, bool playing)
{
	const rectDef_t &team = layout.teams;
	const bool stacked = deploymentLayoutNumber() == 5;
	deploySection(team.x, team.y + 8, team.w, "TEAM");
	qhandle_t flags[] = { cgs.media.alliedFlag, cgs.media.axisFlag, cgs.media.limboTeamButtonSpec };
	const float tw = stacked ? team.w : (team.w - 6) / 3;
	const float th = stacked ? (team.h - 19) / 3 : team.h - 13;
	for (int i = 0; i < 3; ++i) {
		const float x = team.x + (stacked ? 0 : i * (tw + 3));
		const float y = team.y + 13 + (stacked ? i * (th + 3) : 0);
		const bool selected = CG_LimboPanel_GetTeam() == teamOrder[i];
		setDeployRect(*teamChoices[i], x, y, tw, th);
		deploySurface(*teamChoices[i], selected);
		CG_DrawPic(x + 3, y + (th - 12) * .5f, 16, 12, flags[i]);
		deployText(x + 23, y + th * .5f + 3, tw - 38, .20f, selected ? colorWhite : deployMuted,
			CG_TranslateString(teamLabels[i]), true);
		deployText(x + tw - 13, y + th * .5f + 3, 12, .18f, deployMuted,
			va("%d", CG_LimboPanel_RenderCounter_ValueForButton(teamCounts[i])));
	}
	const rectDef_t &classes = layout.classes;
	deploySection(classes.x, classes.y + 8, classes.w, "CLASS");
	const float cw = stacked ? classes.w : (classes.w - 12) / 5;
	const float ch = stacked ? (classes.h - 25) / 5 : classes.h - 13;
	for (int i = 0; i < 5; ++i) {
		const float x = classes.x + (stacked ? 0 : i * (cw + 3));
		const float y = classes.y + 13 + (stacked ? i * (ch + 3) : 0);
		const bool enabled = playing && !CG_IsClassDisabled(i);
		const bool selected = enabled && CG_LimboPanel_GetClass() == i;
		setDeployRect(*classChoices[i], x, y, cw, ch);
		deploySurface(*classChoices[i], selected, enabled);
		vec4_t tint = { 1, 1, 1, enabled ? 1.f : .40f };
		trap_R_SetColor(tint);
		CG_DrawPic(x + 4, y + (stacked ? (ch - 15) * .5f : 2), 15, 15, cgs.media.limboClassButtons2[i]);
		trap_R_SetColor(NULL);
		deployText(x + cw - 14, y + (stacked ? ch * .5f + 3 : 12), 12, .17f, deployMuted,
			va("%d", CG_LimboPanel_RenderCounter_ValueForButton(classCounts[i])));
		deployText(x + (stacked ? 24 : 4), y + (stacked ? ch * .5f + 3 : ch - 3),
			cw - (stacked ? 42 : 8), .20f, enabled ? colorWhite : deployMuted, CG_TranslateString(BG_ClassnameForNumber(i)));
	}
}

static void drawEquipment(const rectDef_t &r, bool playing)
{
	deploySection(r.x, r.y + 8, r.w, "EQUIPMENT");
	const bool single = deploymentLayoutNumber() == 5;
	const float col = single ? r.w : (r.w - 4) * .5f;
	const float slotH = single ? 43.f : 30.f;
	panel_button_t *slots[] = { &weaponLight2, &weaponLight1 };
	for (int i = 0; i < 2; ++i) {
		const int slot = slots[i]->data[0];
		const float x = r.x + (single ? 0 : i * (col + 4));
		const float y = r.y + 13 + (single ? i * (slotH + 3) : 0);
		setDeployRect(*slots[i], x, y, col, slotH);
		deploySurface(*slots[i], playing && cgs.ccSelectedWeaponNumber == slot, playing);
		const weapon_t weapon = playing ? CG_LimboPanel_GetSelectedWeaponForSlot(slot) : WP_NONE;
		weaponType_t *type = weapon == WP_NONE ? NULL : WM_FindWeaponTypeForWeapon(weapon);
		const float preview = col * .39f;
		const float previewH = slotH - 8;
		if (type && weapon != WP_KNIFE) {
			float sw, sh, s0, t0, s1, t1;
			qhandle_t shader;
			CG_LimboPanel_GetWeaponCardIconData(weapon, &shader, &sw, &sh, &s0, &t0, &s1, &t1);
			vec4_t back = { .46f, .51f, .53f, 1 };
			CG_FillRect(x + 3, y + 3, preview, previewH, back);
			const float tileW = 256 * sw, tileH = 64 * sh;
			const float fit = (std::min)((preview - 3) / tileW, (previewH - 3) / tileH);
			const float pw = tileW * fit, ph = tileH * fit;
			const float du = (s1 - s0) / (2 * tileW), dv = (t1 - t0) / (2 * tileH);
			CG_DrawPicST(x + 3 + (preview - pw) * .5f, y + 3 + (previewH - ph) * .5f,
				pw, ph, s0 + du, t0 + dv, s1 - du, t1 - dv, shader);
		}
		const float nameX = type && weapon != WP_KNIFE ? x + preview + 7 : x + 5;
		const char *slotLabel = slot ? "PRIMARY" : cvars::bg_rifleGrenadeWar.ivalue ? "LAUNCHER" : "SIDEARM";
		deployText(nameX, y + slotH * .42f, x + col - nameX - 4, .17f, deployMuted,
			CG_TranslateString(slotLabel), true);
		deployText(nameX, y + slotH * .79f, x + col - nameX - 4, .23f, type ? colorWhite : deployMuted,
			type ? type->desc : playing ? CG_TranslateString("LOCKED") : "--", true);
	}
	const float listY = r.y + 13 + slotH + (single ? slotH + 3 : 0) + 4;
	if (playing) {
		const int count = CG_LimboPanel_WeaponCount();
		const int selected = CG_LimboPanel_GetSelectedWeaponNum();
		const int columns = single ? 1 : 2;
		const int rows = (count + columns - 1) / columns;
		const float step = rows ? (std::min)((r.y + r.h - 14 - listY) / rows, single ? 25.f : 21.f) : 0;
		for (int i = 0; i < count; ++i) {
			const float x = r.x + (i % columns) * (col + 4);
			const float y = listY + (i / columns) * step;
			const weapon_t weapon = CG_LimboPanel_GetWeaponForNumber(i, cgs.ccSelectedWeaponNumber, qtrue);
			const bool locked = CG_LimboPanel_RealWeaponIsDisabled(weapon);
			const bool active = !locked && i == selected;
			setDeployRect(weaponChoices[i], x, y, col, step - 2);
			deploySurface(weaponChoices[i], active, !locked);
			if (active) CG_FillRect(x, y + 2, 2, step - 6, deploymentAccent);
			weaponType_t *type = WM_FindWeaponTypeForWeapon(weapon);
			if (type) deployText(x + 5, y + step * .61f, col - (locked ? 41 : 10), .20f, locked ? deployMuted : colorWhite, type->desc);
			if (locked) deployText(x + col - 33, y + step * .61f, 30, .16f, deploymentAccent, CG_TranslateString("LOCKED"), true);
		}
		if (CG_LimboPanel_GetSelectedWeapon() != WP_NONE) {
			const char *labels[] = { "Shots", "Hits", "Accuracy" };
			const int values[] = { cgs.ccWeaponShots, cgs.ccWeaponHits, CG_LimboPanel_RenderCounter_ValueForButton(&weaponStatsAccCounter) };
			for (int i = 0; i < 3; ++i)
				deployText(r.x + i * r.w / 3, (std::min)(r.y + r.h - 2, listY + rows * step + 9), r.w / 3 - 3, .18f, deployMuted,
					va("%s %d%s", CG_TranslateString(labels[i]), values[i], i == 2 ? "%" : ""));
		}
	} else {
		deployText(r.x, listY + 13, r.w, .21f, deployMuted, CG_TranslateString("Select a team to choose equipment."));
	}
}

static void drawIdentity(const rectDef_t &r)
{
	deploySection(r.x, r.y + 8, r.w * .47f, "PLAYER");
	const float headH = (std::min)(r.h - 16, 50.f), headW = headH * .78f;
	setDeployRect(playerLimboHead, r.x + 2, r.y + 14, headW, headH);
	CG_LimboPanel_RenderHead(&playerLimboHead);
	const float inset = r.x + headW + 8, inner = r.x + r.w - inset;
	const float editW = inner * .64f;
	setDeployRect(nameEdit, inset + 3, r.y + 15, editW - 6, 16);
	CG_FillRect(inset, r.y + 14, editW, 18, deploymentCard);
	CG_FillRect(inset, r.y + 31, editW, 1, BG_PanelButtons_GetFocusButton() == &nameEdit ? deploymentAccent : deployLine);
	BG_PanelButton_RenderEdit(&nameEdit);
	if (cg_gameType.integer == GT_WOLF_LMS) return;
	deployText(inset + editW + 5, r.y + 26, inner - editW - 5, .20f, deploymentAccent, va("%d XP", cg.xp), true);
	panel_button_t *skills[] = { &playerSkillCounter0, &playerSkillCounter1, &playerSkillCounter2 };
	const int ids[] = { SK_BATTLE_SENSE, SK_LIGHT_WEAPONS, BG_ClassSkillForClass(CG_LimboPanel_GetClass()) };
	const float cell = inner / 3;
	for (int i = 0; i < 3; ++i) {
		deployText(inset + i * cell, r.y + 43, cell - 4, .18f, deployMuted, CG_TranslateString(skillNames[ids[i]]));
		setDeployRect(*skills[i], inset + i * cell, r.y + 45, cell - 4, 9);
		drawDeploymentSkill(skills[i]);
	}
	float medalX = r.x + r.w - 13;
	for (int i = 0; i < 7; ++i) {
		if (!cgs.clientinfo[cg.clientNum].medals[i]) continue;
		setDeployRect(*medals[i], medalX, r.y - 1, 10, 12);
		CG_DrawPic(medalX, r.y - 1, 10, 12, cgs.media.medals[i]);
		if (BG_CursorInRect(&medals[i]->rect))
			deployText(r.x + 40, r.y + 8, medalX - r.x - 42, .18f, colorWhite, CG_TranslateString(skillNames[i]));
		medalX -= 12;
	}
	if (medalX == r.x + r.w - 13)
		deployText(r.x + r.w * .52f, r.y + 8, r.w * .48f, .17f, deployMuted, CG_TranslateString("No medals"));
}

static panel_button_t layoutPrevious, layoutNext;
static int renderedLayout;

static void drawDeploymentPage()
{
	const float full = 640 + 2 * cgs.wideXoffset;
	const deploymentLayout_t l = deploymentLayout();
	const rectDef_t c = deploymentCamera(l.objectives);
	const float left = l.left, right = l.right;
	const bool playing = CG_LimboPanel_GetTeam() != TEAM_SPECTATOR;
	CG_FillRect(0, 0, full, c.y, deploymentBase);
	CG_FillRect(0, c.y, c.x, c.h, deploymentBase);
	CG_FillRect(c.x + c.w, c.y, full - c.x - c.w, c.h, deploymentBase);
	CG_FillRect(0, c.y + c.h, full, 480 - c.y - c.h, deploymentBase);
	deployText(left, 22, 129, .36f, colorWhite, CG_TranslateString("DEPLOYMENT"), true);
	const char *map = cgs.rawmapname;
	if (cgs.arenaInfoLoaded && *cgs.arenaData.longname) map = cgs.arenaData.longname;
	else if (cgs.campaignInfoLoaded && cgs.currentCampaignMap >= 0 && cgs.currentCampaignMap < cgs.campaignData.mapCount &&
		*cgs.campaignData.arenas[cgs.currentCampaignMap].longname) map = cgs.campaignData.arenas[cgs.currentCampaignMap].longname;
	deployText(left + 133, 21, right - left - 265, .26f, deployMuted, map);
	setDeployRect(layoutPrevious, right - 115, 7, 18, 17);
	setDeployRect(layoutNext, right - 18, 7, 18, 17);
	deployAction(layoutPrevious, "<", false);
	deployAction(layoutNext, ">", false);
	const int layoutNumber = deploymentLayoutNumber();
	deployText(right - 91, 19, 71, .21f, deploymentAccent, va("%s  %d/5", CG_TranslateString(l.title), layoutNumber), true);
	CG_FillRect(left, 28, right - left, 1, deployLine);
	drawMap(l);
	drawTeamAndClass(l, playing);
	drawEquipment(l.equipment, playing);
	drawIdentity(l.player);
	drawObjectives(l.objectives);
	CG_FillRect(left, 447, right - left, 1, deployLine);
	deployText(left, 466, 118, .21f, deployMuted, va("%s  %02d:%02d", CG_TranslateString("Mission time"),
		CG_LimboPanel_RenderCounter_ValueForButton(&mapTimeCounter2), CG_LimboPanel_RenderCounter_ValueForButton(&mapTimeCounter)));
	deployText(left + 125, 466, 125, .21f, deployMuted, va("%s  %ds", CG_TranslateString("Reinforcements"),
		CG_LimboPanel_RenderCounter_ValueForButton(&respawnCounter)));
	setDeployRect(cancelButton, right - 144, 452, 61, 21);
	setDeployRect(okButton, right - 78, 452, 78, 21);
	deployAction(cancelButton, "CANCEL", false);
	const bool canDeploy = !playing || !CG_IsClassDisabled(CG_LimboPanel_GetClass());
	deployAction(okButton, !canDeploy ? "CLASS FULL" : playing ? "DEPLOY" : "SPECTATE", true, canDeploy);
	renderedLayout = layoutNumber;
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

	CG_LimboPanel_SelectAvailableClass();
	CG_LimboPanel_RequestWeaponStats();
	if (resetView) {
		cgs.ccRequestedObjective = cgs.ccSelectedObjective = CG_LimboPanel_GetMaxObjectives();
		CG_LimboPanel_RequestObjective();
	}

}


static rectDef_t classicRects[sizeof(limboPanelButtons) / sizeof(limboPanelButtons[0]) - 1];
static int renderedStyle = -1;

static void restoreClassicRects()
{
	for (int i = 0; limboPanelButtons[i]; ++i) {
		limboPanelButtons[i]->rect = classicRects[i];
		limboPanelButtons[i]->rect.x += cgs.wideXoffset;
	}
}

void CG_LimboPanel_Init(void)
{
	static bool captured = false;
	if (!captured) {
		for (int i = 0; limboPanelButtons[i]; ++i) classicRects[i] = limboPanelButtons[i]->rect;
		captured = true;
	}
	BG_PanelButtonsSetup(limboPanelButtons);
	renderedStyle = -1;
}

static void drawClassicDeployment()
{
	if (!Ccg_Is43Screen()) {
		const float side = Ccg_WideXoffset() * cgs.screenXScale * cgs.r43da;
		if (!cgs.media.backTileShader) cgs.media.backTileShader = trap_R_RegisterShaderNoMip("gfx/2d/backtile");
		trap_R_DrawStretchPic(0, 0, side, cgs.glconfig.vidHeight, 0, 0, 1, 1, cgs.media.backTileShader);
		trap_R_DrawStretchPic(cgs.glconfig.vidWidth - side, 0, side, cgs.glconfig.vidHeight, 0, 0, 1, 1, cgs.media.backTileShader);
	}
	if (cg.limboEndCinematicTime > cg.time)
		CG_DrawPic(291.f + cgs.wideXoffset, 374, 120, 120, cgs.media.limboRadioBroadcast);
	BG_PanelButtonsRender(limboPanelButtons);
	if (cgs.ccLayers > 1) {
		const rectDef_t &map = commandmapPanel.rect;
		setDeployRect(mapLayer, map.x + map.w - 31, map.y + map.h - 19, 28, 16);
		CG_DrawPic(mapLayer.rect.x, mapLayer.rect.y, mapLayer.rect.w, mapLayer.rect.h, cgs.media.ccFilterBackOn);
		CG_Text_Paint_Centred_Ext(mapLayer.rect.x + 14, mapLayer.rect.y + 11, .20f, .20f, colorWhite,
			va("%d/%d", cgs.ccSelectedLayer + 1, cgs.ccLayers), 0, 0, 0, &cgs.media.limboFont2);
	}
}

// Both layouts expose the pending selection rather than the last spawn.
void CG_LimboPanel_UpdateUI(bool visible) {
	static int lastTeam = -1, lastClass = -1, lastWeapon = -1, lastPage = -1;
	if (!visible) {
		lastTeam = lastClass = lastWeapon = lastPage = -1;
		trap_Cvar_Set("ui_limboMode", "0");
		trap_Cvar_Set("ui_team", "");
		trap_Cvar_Set("ui_class", "");
		trap_Cvar_Set("ui_weapon", "");
		trap_Cvar_Set("ui_objective", "");
		trap_Cvar_Set("ui_limboObjective", "0");
		return;
	}

	const team_t team = CG_LimboPanel_GetTeam();
	const bool spectator = team == TEAM_SPECTATOR;
	const int cls = spectator ? -1 : CG_LimboPanel_GetClass();
	const weapon_t weapon = spectator ? WP_NONE : CG_LimboPanel_GetSelectedWeaponForSlot(cgs.ccSelectedWeaponNumber);
	const int page = spectator || cg_gameType.integer == GT_WOLF_LMS ? 0 :
		(cgs.ccSelectedObjective == CG_LimboPanel_GetMaxObjectives() ? 1 : cgs.ccSelectedObjective + 2);
	if (team == lastTeam && cls == lastClass && weapon == lastWeapon && page == lastPage) return;

	const weaponType_t *type = weapon == WP_NONE ? NULL : WM_FindWeaponTypeForWeapon(weapon);
	trap_Cvar_Set("ui_team", spectator ? "Spectator" : team == TEAM_AXIS ? "Axis" : "Allies");
	trap_Cvar_Set("ui_class", spectator ? "" : BG_ClassnameForNumber(cls));
	trap_Cvar_Set("ui_weapon", type ? type->desc : "");
	trap_Cvar_Set("ui_objective", page ? va("%d", page) : "");
	trap_Cvar_Set("ui_limboObjective", va("%d", page));
	trap_Cvar_Set("ui_limboMode", "1");
	lastTeam = team;
	lastClass = cls;
	lastWeapon = weapon;
	lastPage = page;
}

qboolean CG_LimboPanel_Draw( void ) {
	const int style = cg_uiStyle.integer != 0;
	if (renderedStyle != style) {
		BG_PanelButtons_SetFocusButton(NULL);
		objectiveScroll = objectiveScrollMax = 0;
		if (!style) {
			restoreClassicRects();
			for (int i = 0; limboPanelButtons[i]; ++i) {
				panel_button_t *b = limboPanelButtons[i];
				if (b->onDraw == CG_LimboPanel_RenderCounter) {
					b->data[3] = b->data[5] = CG_LimboPanel_RenderCounter_ValueForButton(b);
					b->data[4] = 0;
				}
			}
		}
		renderedStyle = style;
	}
	if (style) drawDeploymentPage();
	else drawClassicDeployment();
	CG_LimboPanel_UpdateUI(true);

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
	if (renderedStyle != (cg_uiStyle.integer != 0) || (cg_uiStyle.integer && renderedLayout != deploymentLayoutNumber()))
		return; // The next draw initializes the new hitboxes.
	if (cg_uiStyle.integer && down && key == K_MOUSE1 &&
		(BG_CursorInRect(&layoutPrevious.rect) || BG_CursorInRect(&layoutNext.rect))) {
		const int next = (renderedLayout - 1 + (BG_CursorInRect(&layoutNext.rect) ? 1 : 4)) % 5 + 1;
		trap_Cvar_Set("cg_limboLayout", va("%d", next));
		BG_PanelButtons_SetFocusButton(NULL);
		SOUND_SELECT;
		return;
	}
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
	if( BG_PanelButtonsKeyEvent( key, down, cg_uiStyle.integer ? deploymentInputs : limboPanelButtons ) ) {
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
		if (cgs.ccLayers > 1 && BG_CursorInRect(&mapLayer.rect)) {
			cgs.ccSelectedLayer = (cgs.ccSelectedLayer + 1) % cgs.ccLayers;
			SOUND_SELECT;
			return;
		}
		if (BG_CursorInRect(&commandmapPanel.rect)) {
			CG_CommandCentreSpawnPointClick(commandmapPanel.rect);
			return;
		}
		if (!cg_uiStyle.integer) return;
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
		case WP_GPG40:
		case WP_M7:
			CG_RegisterWeapon(weap, qfalse);
			*shader = cg_weapons[weap].weaponIcon[1];
			return;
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
	const int forcedClass = BG_ForcedWarClass();
	return forcedClass >= 0 ? forcedClass : cgs.ccSelectedClass;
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
	if (cvars::bg_rifleGrenadeWar.ivalue) return 1;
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
	if (cvars::bg_rifleGrenadeWar.ivalue) return BG_RifleWarWeapon(CG_LimboPanel_GetTeam(), slot == 0);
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

// The compact selector uses the same class limits, weapon ordering and submission
// path as Limbo. Browsing it must not change an uncommitted Limbo selection.
static int quickMenuClass = -1;
static const char quickKeys[] = "1234567890-=";
static_assert(sizeof(quickKeys) - 1 >= MAX_WEAPS_PER_CLASS + 2, "Quick menu needs more weapon rows");

static bool CG_CanOpenQuickClass() {
    if (!cg.snap || cg.demoPlayback) return false;
    const team_t team = cgs.clientinfo[cg.clientNum].team;
    return team == TEAM_AXIS || team == TEAM_ALLIES;
}

static void CG_SetQuickRow(int index, const char *label, bool locked) {
    trap_Cvar_Set(va("ui_quickVisible%d", index + 1), label ? "1" : "0");
    if (label)
        trap_Cvar_Set(va("ui_quickRow%d", index + 1),
                      va("%c. %s%s", quickKeys[index], CG_TranslateString(label), locked ? " ^3[LOCKED]" : ""));
}

// cls == -1 displays classes. A selected class displays its weapons unless submitted.
static void CG_QuickLoadout(int cls, bool submit, int requestedWeapon) {
    if (!CG_CanOpenQuickClass()) return;
    const int savedTeam = cgs.ccSelectedTeam, savedClass = cgs.ccSelectedClass;
    const int forced = BG_ForcedWarClass();
    cgs.ccSelectedTeam = cgs.clientinfo[cg.clientNum].team == TEAM_ALLIES ? 0 : 1;
    if (cls >= 0)
        cgs.ccSelectedClass = cls;
    if (cls >= 0 && ((forced >= 0 && forced != cls) || CG_IsClassDisabled(cls))) {
        CG_Printf("%s\n", CG_TranslateString("The requested class is full or disabled."));
    } else if (submit) {
        const int weapon = requestedWeapon < 0 ? availableWeaponIndex(0, 1) : requestedWeapon;
        const weapon_t selected = weaponAtIndex(weapon, 1);
        if (selected != WP_NONE && !CG_LimboPanel_RealWeaponIsDisabled(selected)) {
            cgs.ccSelectedWeapon = weapon;
            cgs.ccSelectedWeapon2 = availableWeaponIndex(cgs.ccSelectedWeapon2, 0);
            CG_LimboPanel_SendSetupMsg(qfalse);
            if (trap_Key_GetCatcher() & KEYCATCH_UI) trap_UI_Popup(UIMENU_NONE);
            return;
        }
        CG_Printf("%s\n", CG_TranslateString("Weapon unavailable."));
    } else {
        const int rows = cls < 0 ? NUM_PLAYER_CLASSES : CG_LimboPanel_WeaponCount_ForSlot(1);
        for (int i = 0; i < int(sizeof(quickKeys)) - 1; ++i) {
            const char *label = NULL;
            bool locked = false;
            if (i < rows && cls < 0) {
                label = BG_ClassnameForNumber(i);
                locked = (forced >= 0 && forced != i) || CG_IsClassDisabled(i);
            } else if (i < rows) {
                const weapon_t weapon = weaponAtIndex(i, 1);
                const weaponType_t *info = WM_FindWeaponTypeForWeapon(weapon);
                label = info ? info->desc : "Unavailable";
                locked = !info || CG_LimboPanel_RealWeaponIsDisabled(weapon);
            }
            CG_SetQuickRow(i, label, locked);
        }
        quickMenuClass = cls;
        trap_Cvar_Set("ui_quickTitle", CG_TranslateString(cls < 0 ? "CLASS" : "PRIMARY WEAPON"));
        CG_EventHandling(CGAME_EVENT_NONE, qfalse);
        trap_UI_Popup(UIMENU_XMOD_QUICKCLASS);
    }
    cgs.ccSelectedTeam = savedTeam;
    cgs.ccSelectedClass = savedClass;
}

void CG_ClassMenu_f() {
    CG_QuickLoadout(-1, false, -1);
}

void CG_QuickPick_f() {
    char *end;
    const long row = strtol(CG_Argv(1), &end, 10);
    if (*end || row < 1 || row >= int(sizeof(quickKeys))) return;
    if (quickMenuClass < 0) {
        if (row <= NUM_PLAYER_CLASSES) CG_QuickLoadout(int(row - 1), false, -1);
    } else {
        CG_QuickLoadout(quickMenuClass, true, int(row - 1));
    }
}

void CG_QuickClass_f() {
    char name[32];
    trap_Argv(1, name, sizeof(name));
    int cls = BG_ClassTextToClass(name);
    if (strlen(name) == 1) {
        const char *letters = "smefc";
        Q_strlwr(name);
        const char *p = strchr(letters, name[0]);
        if (p) cls = int(p - letters);
    }
    int weapon = -1;
    if (trap_Argc() == 3) {
        char *end;
        const long slot = strtol(CG_Argv(2), &end, 10);
        if (*end || slot < 1 || slot >= int(sizeof(quickKeys))) return;
        weapon = int(slot) - 1;
    }
    if (cls < 0 || trap_Argc() > 3) {
        CG_Printf("Usage: class <soldier|medic|engineer|fieldops|covertops> [weapon slot]\n");
        return;
    }
    CG_QuickLoadout(cls, true, weapon);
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
	const team_t team = CG_LimboPanel_GetTeam();
	if (weapon == WP_NONE || team == TEAM_SPECTATOR) return qtrue;
	if (cvars::bg_rifleGrenadeWar.ivalue)
		return weapon != BG_RifleWarWeapon(team, false) && weapon != BG_RifleWarWeapon(team, true) ? qtrue : qfalse;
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
