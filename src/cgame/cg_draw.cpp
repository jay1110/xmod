// cg_draw.c -- draw all of the graphical elements during
// active (after loading) gameplay

#include <climits>
#include "hud_runtime.h"
#include "hud_stats_metrics.h"
#include "hud_editor.h"
#include "hud_paint.h"
#include <bgame/impl.h>
#include <bgame/dynamite_fuse.h>
#include "hud_layout.h"

#define STATUSBARHEIGHT 452
char* BindingFromName(const char *cvar);
void Controls_GetConfig( void );
void SetHeadOrigin(clientInfo_t *ci, playerInfo_t *pi);
void CG_DrawOverlays();
int activeFont;

#define CHATLOC_X (cg_althud.integer ? 155 : 100)
#define CHATLOC_Y 478
#define CHATLOC_TEXT_X (CHATLOC_X + 0.25f * TINYCHAR_WIDTH)

#define TEAM_OVERLAY_TIME 1000

////////////////////////
////////////////////////
////// new hud stuff
///////////////////////
///////////////////////

/*
=================
CG_ParseHudColor

Parse a color cvar string "r g b a" into a vec4_t.
Applies cg_hudAlpha as a multiplier to the alpha component.
=================
*/
static void CG_ParseHudColor( vec4_t out, const char *cvarString, const float *fallback ) {
	float r, g, b, a;
	int numParsed = sscanf( cvarString, "%f %f %f %f", &r, &g, &b, &a );
	if ( numParsed >= 3 ) {
		out[0] = r;
		out[1] = g;
		out[2] = b;
		if ( numParsed < 4 ) {
			a = fallback[3];
		}
	} else {
		out[0] = fallback[0];
		out[1] = fallback[1];
		out[2] = fallback[2];
		a = fallback[3];
	}
	// Apply cg_hudAlpha as a multiplier
	float hudAlpha = cg_hudAlpha.value;
	if ( hudAlpha < 0.0f ) hudAlpha = 0.0f;
	if ( hudAlpha > 1.0f ) hudAlpha = 1.0f;
	out[3] = a * hudAlpha;
}

void CG_GetHudBackgroundColor( vec4_t out ) {
	static const vec4_t defaultBg = { .06f, .09f, .12f, .88f };
	static const vec4_t original = { .16f, .2f, .17f, .8f };
	const char *color = cg_hudBackgroundColor.string;
	if (!strcmp(color, cg_uiStyle.integer ? ".16 .2 .17 .8" : ".06 .09 .12 .88")) color = "";
	CG_ParseHudColor(out, color, cg_uiStyle.integer ? defaultBg : original);
}

void CG_GetHudBorderColor( vec4_t out ) {
	static const vec4_t defaultBorder = { .62f, .51f, .32f, .7f };
	static const vec4_t original = { .5f, .5f, .5f, .5f };
	const char *color = cg_hudBorderColor.string;
	if (!strcmp(color, cg_uiStyle.integer ? ".5 .5 .5 .5" : ".62 .51 .32 .7")) color = "";
	CG_ParseHudColor(out, color, cg_uiStyle.integer ? defaultBorder : original);
}

void CG_Text_SetActiveFont( int font ) {
	activeFont = font;
}

static float TextWidthFloat( const char *text, float scale, int limit, fontInfo_t* font ) {
	int count, len;
	glyphInfo_t *glyph;
	const char *s = text;
	float out, useScale = scale * font->glyphScale * XmodHud::TextFactor();
	
	out = 0;
	if( text ) {
		len = strlen( text );
		if (limit > 0 && len > limit) {
			len = limit;
		}
		count = 0;
		while (s && *s && count < len) {
			if ( Q_IsColorString(s) ) {
				s += 2;
				continue;
			} else {
				glyph = &font->glyphs[(unsigned char)*s];
				out += glyph->xSkip;
				s++;
				count++;
			}
		}
	}

	return out * useScale;
}

int CG_Text_Width_Ext( const char *text, float scale, int limit, fontInfo_t* font ) {
    return int(TextWidthFloat(text,scale,limit,font));
}

int CG_Text_Width( const char *text, float scale, int limit ) {
	fontInfo_t *font = &cgDC.Assets.fonts[activeFont];

	return CG_Text_Width_Ext( text, scale, limit, font );
}

int CG_Text_Height_Ext( const char *text, float scale, int limit, fontInfo_t* font ) {
 int len, count;
	float max;
	glyphInfo_t *glyph;
	float useScale;
	const char *s = text;

	useScale = scale * font->glyphScale * XmodHud::TextFactor();
	max = 0;
	if (text) {
		len = strlen(text);
		if (limit > 0 && len > limit) {
			len = limit;
		}
		count = 0;
		while (s && *s && count < len) {
			if ( Q_IsColorString(s) ) {
				s += 2;
				continue;
			} else {
				glyph = &font->glyphs[(unsigned char)*s];
	      if (max < glyph->height) {
		      max = glyph->height;
			  }
				s++;
				count++;
			}
		}
	}
	return int(max * useScale);
}

int CG_Text_Height( const char *text, float scale, int limit ) {
	fontInfo_t *font = &cgDC.Assets.fonts[activeFont];

	return CG_Text_Height_Ext( text, scale, limit, font );
}

void CG_Text_PaintChar_Ext(float x, float y, float w, float h, float scalex, float scaley, float s, float t, float s2, float t2, qhandle_t hShader) {
	w *= scalex;
	h *= scaley;
	CG_AdjustFrom640( &x, &y, &w, &h );
	trap_R_DrawStretchPic( x, y, w, h, s, t, s2, t2, hShader );
}

void CG_Text_PaintChar(float x, float y, float width, float height, float scale, float s, float t, float s2, float t2, qhandle_t hShader) {
	float w, h;
	w = width * scale;
	h = height * scale;
	CG_AdjustFrom640( &x, &y, &w, &h );
	trap_R_DrawStretchPic( x, y, w, h, s, t, s2, t2, hShader );
}

void CG_Text_Paint_Centred_Ext( float x, float y, float scalex, float scaley, vec4_t color, const char *text, float adjust, int limit, int style, fontInfo_t* font ) {
	x -= CG_Text_Width_Ext( text, scalex, limit, font ) * 0.5f;

	CG_Text_Paint_Ext( x, y, scalex, scaley, color, text, adjust, limit, style, font );
}

void CG_Text_Paint_Ext( float x, float y, float scalex, float scaley, vec4_t color, const char *text, float adjust, int limit, int style, fontInfo_t* font ) {
	const float textFactor=XmodHud::TextFactor();
    scalex*=textFactor;
    scaley*=textFactor;
    XmodHud::PaintScope textPass(XmodHud::PaintRole::Text,scalex*font->glyphScale,scaley*font->glyphScale);
	int len, count;
	vec4_t newColor;
	glyphInfo_t *glyph;

	scalex *= font->glyphScale;
	scaley *= font->glyphScale;

	if (text) {
		const char *s = text;
		trap_R_SetColor( color );
		memcpy(&newColor[0], &color[0], sizeof(vec4_t));
		len = strlen(text);
		if (limit > 0 && len > limit) {
			len = limit;
		}
		count = 0;
		while (s && *s && count < len) {
			glyph = &font->glyphs[(unsigned char)*s];
			if ( Q_IsColorString( s ) ) {
				if( *(s+1) == COLOR_NULL ) {
					memcpy( newColor, color, sizeof(newColor) );
				} else {
					memcpy( newColor, g_color_table[ColorIndex(*(s+1))], sizeof( newColor ) );
					newColor[3] = color[3];
				}
				trap_R_SetColor( newColor );
				s += 2;
				continue;
			} else {
                // Spaces have an advance but no ink. Both the foreground and
                // its shadow used to consume an editor picture command.
                if(*s==' ' && XmodHud::EditorActive()){
                    x += glyph->xSkip * scalex + adjust;
                    ++s; ++count; continue;
                }
				float yadj = scaley * glyph->top;
				if (style == ITEM_TEXTSTYLE_SHADOWED || style == ITEM_TEXTSTYLE_SHADOWEDMORE) {
					XmodHud::PaintScope shadowPass(XmodHud::PaintRole::Shadow);
					int ofs = style == ITEM_TEXTSTYLE_SHADOWED ? 1 : 2;
					colorBlack[3] = newColor[3];
					trap_R_SetColor( colorBlack );
					CG_Text_PaintChar_Ext(x + (glyph->pitch * scalex) + ofs, y - yadj + ofs, glyph->imageWidth, glyph->imageHeight, scalex, scaley, glyph->s, glyph->t, glyph->s2, glyph->t2, glyph->glyph);
					colorBlack[3] = 1.0;
					trap_R_SetColor( newColor );
				}
				CG_Text_PaintChar_Ext(x + (glyph->pitch * scalex), y - yadj, glyph->imageWidth, glyph->imageHeight, scalex, scaley, glyph->s, glyph->t, glyph->s2, glyph->t2, glyph->glyph);
				x += (glyph->xSkip * scalex) + adjust;
				s++;
				count++;
			}
		}
		trap_R_SetColor( NULL );
	}
}

// HUD body text uses the UI style, independently of the HUD arrangement.
static fontInfo_t *CG_HudBodyFont() {
    const int id=XmodHud::ActiveComponent();
    if(id>=0 && XmodHud::ActiveProfile().items[id].placement.legacyFrame)
        return &cgs.media.legacyHudMono;
    return cg_uiStyle.integer ? &cgs.media.popupFont : &cgs.media.spectatorFont;
}

static float CG_HudTextScaleX(float scale) {
    const float pixels = cgs.screenXScale * (Ccg_Is43Screen() ? 1.f : cgs.r43da);
    return pixels > 0.f ? scale * cgs.screenYScale / pixels : scale;
}

float CG_HudTextWidth(const char *text, float scale, int limit) {
    return CG_Text_Width_Ext(text, CG_HudTextScaleX(scale), limit, CG_HudBodyFont());
}

void CG_DrawHudText(float x, float top, const char *text, float scale, vec4_t color,
                    qboolean forceColor, bool centered, int limit,
                    float maxWidth, qboolean shadow) {
    char plain[MAX_STRING_CHARS];
    if (forceColor) {
        int n = 0;
        for (const char *c = text; *c && n < int(sizeof(plain))-1;) {
            if (Q_IsColorString(c)) c += 2;
            else plain[n++] = *c++;
        }
        plain[n] = 0;
        text = plain;
    }
    fontInfo_t *font = CG_HudBodyFont();
    float sx = CG_HudTextScaleX(scale);
    float width = CG_Text_Width_Ext(text, sx, limit, font);
    if (maxWidth > 0.f && width > maxWidth) {
        const float fit = maxWidth / width;
        sx *= fit;
        scale *= fit;
        width = maxWidth;
    }
    if (centered) x -= width * .5f;
    const float baseline = top + CG_Text_Height_Ext("Hg", scale, 0, font);
    CG_Text_Paint_Ext(x, baseline, sx, scale, color, text, 0, limit,
                      shadow ? ITEM_TEXTSTYLE_SHADOWED : ITEM_TEXTSTYLE_NORMAL, font);
}

// Legacy text lives inside the component frame. Fit the entire block, so
// multi-line hints and colour-coded names never change the widget's anchor.
static bool LegacyMeter();
static void DrawFrameLines(const XmodHud::Rect &r,const char *text,float baseScale,vec4_t color,
                           fontInfo_t *font=&cgs.media.legacyHudMono,bool forceColor=false,
                           bool scaleInFrame=true) {
    const auto &p=XmodHud::ActiveProfile().items[XmodHud::ActiveComponent()];
    char copy[MAX_STRING_CHARS];
    Q_strncpyz(copy,text,sizeof(copy));
    if(forceColor)Q_CleanStr(copy);
    char *lines[32]={copy};
    int count=1;
    for(char *q=copy;*q;++q){
        if(*q!='\n')continue;
        *q=0;
        if(!q[1]||count==32)break;
        lines[count++]=q+1;
    }
    // Content-sized widgets are already scaled by the HUD compositor.
    const float widgetScale=scaleInFrame?p.scale:1.f;
    float scale=baseScale*widgetScale;
    int widest=1;
    for(int i=0;i<count;++i)widest=max(widest,CG_Text_Width_Ext(lines[i],scale,0,font));
    if(count>1 && p.placement.legacyFrame){
        // Legacy distributes multiline baselines across the entire frame.
        // AutoAdjust only contracts the occupied height when the lines fit.
        float height=0;
        for(int i=0;i<count;++i)height+=CG_Text_Height_Ext(lines[i],1,0,font);
        scale*=min(1.f,min(r.w/widest,r.h/max(1.f,height*scale)));
        height*=scale;
        float width=0;
        for(int i=0;i<count;++i)width=max(width,TextWidthFloat(lines[i],scale,0,font));
        const float padX=Com_Clamp(0.f,TextWidthFloat("A",scale,0,font)*.5f,(r.w-width)*.5f);
        const float padY=Com_Clamp(0.f,CG_Text_Height_Ext("A",scale,0,font)*.75f,(r.h-height)*.75f);
        const bool fit=p.placement.widthMode==XmodHud::WidthMode::Content;
        const float block=fit?min(r.h,height+padY*(count+1)):r.h;
        const float baseline=r.y+(r.h-block)*.5f+(block+height)*.5f/count;
        for(int i=0;i<count;++i){
            const float length=TextWidthFloat(lines[i],scale,0,font);
            const float x=p.alignment==1?(r.w-length)*.5f:p.alignment==2?r.w-length-padX:padX;
            CG_Text_Paint_Ext(r.x+x,baseline+i*block/count,scale,scale,color,lines[i],0,0,0,font);
        }
        return;
    }
    const float height=max(1,CG_Text_Height_Ext("Ag",scale,0,font));
    scale*=min(1.f,min(r.w/widest,r.h/(height*count+(count-1)*2.f*widgetScale)));
    const float cap=max(1,CG_Text_Height_Ext("A",scale,0,font));
    const float advance=CG_Text_Height_Ext("Ag",scale,0,font)+2.f*scale/baseScale;
    const float baseline=r.y+(r.h+cap-(count-1)*advance)*.5f;
    widest=0;
    for(int i=0;i<count;++i)widest=max(widest,CG_Text_Width_Ext(lines[i],scale,0,font));
    for(int i=0;i<count;++i){
        const float width=CG_Text_Width_Ext(lines[i],scale,0,font);
        const float pad=max(0.f,min((r.w-width)*.5f,CG_Text_Width_Ext("A",scale,0,font)*.5f));
        const float x=p.alignment==0?pad:p.alignment==2?r.w-width-pad:
                      (r.w-(p.alignment==3?widest:width))*.5f;
        CG_Text_Paint_Ext(r.x+x,baseline+i*advance,scale,scale,color,lines[i],0,0,0,font);
    }
}

static bool DrawFrameText(const char *id,const char *text,float baseScale,vec4_t color,
                          bool forceColor=false) {
    XmodHud::Rect r;
    if(!LegacyMeter()||!XmodHud::BeginComponentFrame(id,r))return false;
    DrawFrameLines(r,text,baseScale,color,&cgs.media.legacyHudMono,forceColor);
    return true;
}

static void CG_DrawCrosshairLabel(const char *text, vec4_t color, qboolean forceColor = qfalse) {
    if(DrawFrameText("crosshair_name",text,.25f,color,forceColor))return;
    CG_DrawHudText(Ccg_WideX(SCREEN_WIDTH)*.5f, 170, text, .18f, color,
                   forceColor, true, 0, min(320.f, Ccg_WideX(SCREEN_WIDTH)-16));
}

static void CG_DrawCrosshairMeter(float fraction, vec4_t color, vec4_t background) {
    XmodHud::ComponentScope meterScope("crosshair_bar");
    XmodHud::ObserveBar(Com_Clamp(0.f,1.f,fraction));
    const float x = Ccg_WideX(SCREEN_WIDTH)*.5f - 45.f;
    const float y = 184.f;
    fraction = Com_Clamp(0.f, 1.f, fraction);
    if (LegacyMeter()||!cg_uiStyle.integer||XmodHud::CustomBarFlags(-1)>=0) {
        CG_FilledBar(x, y, 90, 6, color, NULL, background, fraction, 16);
    } else {
        vec4_t track, border;
        CG_GetHudBackgroundColor(track); CG_GetHudBorderColor(border);
        track[3] *= color[3]; border[3] *= color[3];
        vec4_t fill = { .18f + .65f*(1.f-fraction), .28f + .48f*fraction, .28f, color[3] };
        vec4_t shade = { fill[0]*.65f, fill[1]*.65f, fill[2]*.65f, fill[3] };
        CG_FillRect(x-1, y-1, 92, 8, border);
        CG_FillRect(x, y, 90, 6, track);
        if (fraction > 0.f) CG_FillRectGradient(x, y, 90*fraction, 6, fill, shade, 0);
    }
    trap_R_SetColor(NULL);
}

void CG_Text_Paint(float x, float y, float scale, vec4_t color, const char *text, float adjust, int limit, int style) {
	fontInfo_t *font = &cgDC.Assets.fonts[activeFont];

	CG_Text_Paint_Ext( x, y, scale, scale, color, text, adjust, limit, style, font );
}

// NERVE - SMF - added back in
int CG_DrawFieldWidth (int x, int y, int width, int value, int charWidth, int charHeight ) {
	char	num[16], *ptr;
	int		l;
	int		frame;
	int		totalwidth = 0;

	if ( width < 1 ) {
		return 0;
	}

	// draw number string
	if ( width > 5 ) {
		width = 5;
	}

	switch ( width ) {
	case 1:
		value = value > 9 ? 9 : value;
		value = value < 0 ? 0 : value;
		break;
	case 2:
		value = value > 99 ? 99 : value;
		value = value < -9 ? -9 : value;
		break;
	case 3:
		value = value > 999 ? 999 : value;
		value = value < -99 ? -99 : value;
		break;
	case 4:
		value = value > 9999 ? 9999 : value;
		value = value < -999 ? -999 : value;
		break;
	}

	Com_sprintf (num, sizeof(num), "%i", value);
	l = strlen(num);
	if (l > width)
		l = width;

	ptr = num;
	while (*ptr && l)
	{
		if (*ptr == '-')
			frame = STAT_MINUS;
		else
			frame = *ptr -'0';

		totalwidth += charWidth;
		ptr++;
		l--;
	}

	return totalwidth;
}

int CG_DrawField (int x, int y, int width, int value, int charWidth, int charHeight, qboolean dodrawpic, qboolean leftAlign ) {
	char	num[16], *ptr;
	int		l;
	int		frame;
	int		startx;

	if ( width < 1 ) {
		return 0;
	}

	// draw number string
	if ( width > 5 ) {
		width = 5;
	}

	switch ( width ) {
	case 1:
		value = value > 9 ? 9 : value;
		value = value < 0 ? 0 : value;
		break;
	case 2:
		value = value > 99 ? 99 : value;
		value = value < -9 ? -9 : value;
		break;
	case 3:
		value = value > 999 ? 999 : value;
		value = value < -99 ? -99 : value;
		break;
	case 4:
		value = value > 9999 ? 9999 : value;
		value = value < -999 ? -999 : value;
		break;
	}

	Com_sprintf (num, sizeof(num), "%i", value);
	l = strlen(num);
	if (l > width)
		l = width;

	// NERVE - SMF
	if ( !leftAlign ) {
		x -= 2 + charWidth*(l);
	}

	startx = x;

	ptr = num;
	while (*ptr && l)
	{
		if (*ptr == '-')
			frame = STAT_MINUS;
		else
			frame = *ptr -'0';

		if ( dodrawpic )
			CG_DrawPic( x,y, charWidth, charHeight, cgs.media.numberShaders[frame] );
		x += charWidth;
		ptr++;
		l--;
	}

	return startx;
}
// -NERVE - SMF

/*
================
CG_Draw3DModel

================
*/
void CG_Draw3DModel( float x, float y, float w, float h, qhandle_t model, qhandle_t skin, vec3_t origin, vec3_t angles ) {
	refdef_t		refdef;
	refEntity_t		ent;

	CG_AdjustFrom640( &x, &y, &w, &h );

	memset( &refdef, 0, sizeof( refdef ) );

	memset( &ent, 0, sizeof( ent ) );
	AnglesToAxis( angles, ent.axis );
	VectorCopy( origin, ent.origin );
	ent.hModel = model;
	ent.customSkin = skin;
	ent.renderfx = RF_NOSHADOW;		// no stencil shadows

	refdef.rdflags = RDF_NOWORLDMODEL;

	AxisClear( refdef.viewaxis );

	refdef.fov_x = 30;
	refdef.fov_y = 30;

	refdef.x = int(x);
	refdef.y = int(y);
	refdef.width = int(w);
	refdef.height = int(h);

	refdef.time = cg.time;

	trap_R_ClearScene();
	trap_R_AddRefEntityToScene( &ent );
	trap_R_RenderScene( &refdef );
}

static void CG_DrawGameState() {
    static const int drawUntilPeriod = 4000; // 4 total seconds (2 opaque, 2 fade)
    static const int drawFadePeriod  = 2000;

    static gamestate_t activeState = GS_INITIALIZE;
    static int         initTime = 0;
    static int         drawUntil = 0;
    static bool        drawFade = false;
    static vec2_t      iconSize = { 48.0f, 48.0f };
    static vec4_t      colorCorner = { 1.0f, 1.0f, 1.0f, 1.0f };
    static vec4_t      colorText = { 0.0f, 0.0f, 0.0f, 1.0f };

    qhandle_t shaderCorner = cgs.media.gamestateCorner;
    qhandle_t shaderText;

    // ugly hack to copy code here for pause support
    if (cg.server_settings & CV_SVS_PAUSE) {
        colorCorner[0] = 1.0f; // red
        colorCorner[1] = 0.0f;
        colorCorner[2] = 0.0f;
        colorCorner[3] = 1.0f;

        colorText[0] = 0.0f; // black
        colorText[1] = 0.0f;
        colorText[2] = 0.0f;
        colorText[3] = 1.0f;

        float bx = Ccg_WideX(SCREEN_WIDTH) - iconSize[0];
        float by = 0;
        float bw = iconSize[0];
        float bh = iconSize[1];
        CG_AdjustFrom640( &bx, &by, &bw, &bh );
        const vec4_t box = { bx, by, bw, bh };

        trap_R_SetColor( colorCorner );
        trap_R_DrawStretchPic( box[0], box[1], box[2], box[3], 0.0f, 0.0f, 1.0f, 1.0f, shaderCorner );

        trap_R_SetColor( colorText );
        trap_R_DrawStretchPic( box[0], box[1], box[2], box[3], 0.0f, 0.0f, 1.0f, 1.0f, cgs.media.gamestatePause);

        return;
    }

    if (initTime != cgs.levelStartTime) {
        initTime = cgs.levelStartTime;
        activeState = GS_INITIALIZE;
    }

    int countDown = -1;
    switch (cgs.gamestate) {
        case GS_PLAYING:
            if (activeState != GS_PLAYING) {
                activeState = GS_PLAYING;
                drawUntil = cg.time + drawUntilPeriod;
                drawFade = false;

                colorCorner[0] = 0.0f; // green
                colorCorner[1] = 1.0f;
                colorCorner[2] = 0.0f;
                colorCorner[3] = 1.0f;

                colorText[0] = 0.0f; // black
                colorText[1] = 0.0f;
                colorText[2] = 0.0f;
                colorText[3] = 1.0f;

                if (cg_announcer.integer > 0)
                    trap_S_StartLocalSound( cgs.media.countFight, CHAN_ANNOUNCER );
            }

            if (cg.time > drawUntil)
                return;

            if (drawFade) {
                colorCorner[3] = (float)(drawUntil - cg.time) / (float)drawFadePeriod;
                colorText[3] = colorCorner[3];
            }
            else if ((drawUntil - cg.time) <= drawFadePeriod) {
                drawFade = true;
            }

            shaderText = cgs.media.gamestatePlay;
            break;

        case GS_WARMUP_COUNTDOWN:
        case GS_WARMUP:
            if (activeState != GS_WARMUP) {
                activeState = GS_WARMUP;
                drawUntil = INT_MAX;
                drawFade = false;

                colorCorner[0] = 1.0f; // yellow
                colorCorner[1] = 1.0f;
                colorCorner[2] = 0.0f;
                colorCorner[3] = 1.0f;

                colorText[0] = 0.0f; // black
                colorText[1] = 0.0f;
                colorText[2] = 0.0f;
                colorText[3] = 1.0f;

                if (cg_announcer.integer > 0)
                    trap_S_StartLocalSound( cgs.media.countPrepare, CHAN_ANNOUNCER );

                if (!cg.demoPlayback && cg_autoAction.integer & AA_DEMORECORD)
                    CG_autoRecord_f();
            }

            if (cg.time > drawUntil)
                return;

            if (cg.time > cg.warmupEndTime) {
                shaderCorner = cgs.media.gamestateCorner;
            }
            else {
                shaderCorner = cgs.media.gamestateCornerCount;
                countDown = (cg.warmupEndTime - cg.time) / 1000;
                colorCorner[3] = fabs( cos( (float)(cg.warmupEndTime - cg.time) / 1000.0f * M_PI ));
            }

            shaderText = cgs.media.gamestateWarmup;
            break;

        default:
            return;
    }

    // Keep countdown sounds and recording side effects. Legacy displays
    // match state in its own title and round timer instead of a corner badge.
    if(XmodHud::ActiveProfile().items[XmodHud::FindComponent("warmup_title")].placement.legacyFrame)return;
    {
        float bx = Ccg_WideX(SCREEN_WIDTH) - iconSize[0];
        float by = 0;
        float bw = iconSize[0];
        float bh = iconSize[1];
        CG_AdjustFrom640( &bx, &by, &bw, &bh );
        const vec4_t box = { bx, by, bw, bh };

        trap_R_SetColor( colorCorner );
        trap_R_DrawStretchPic( box[0], box[1], box[2], box[3], 0.0f, 0.0f, 1.0f, 1.0f, shaderCorner );

        trap_R_SetColor( colorText );
        trap_R_DrawStretchPic( box[0], box[1], box[2], box[3], 0.0f, 0.0f, 1.0f, 1.0f, shaderText );
    }

    if (countDown < 0)
        return;

    if (countDown > 999)
        countDown = 999;

    // compute center point (0.1875 each icon dimension in from top right of icon size)
    float cpx = 0.1875f * iconSize[0];
    float cpy = 0.1875f * iconSize[1];
    float cpw = 0;
    float cph = 0;
    CG_AdjustFrom640( &cpx, &cpy, &cpw, &cph );
    const vec2_t cp = { cpx, cpy };

    ostringstream oss;
    oss << countDown;
    const string text = oss.str();

    console.fontShadowed.drawLine(
        1 + (int)(cgs.glconfig.vidWidth - cp[0] - ((text.length()*console.fontShadowed.charWidth) / 2.0f)),
        1 + (int)(cp[1] - (console.fontShadowed.charHeight / 2.0f)),
        text,
        colorGreen );

    // send tick sound every change for counter
    static int lastCount = -1;
    if (lastCount != countDown) {
        lastCount = countDown;

        if (cg_announcer.integer > 0)
            trap_S_StartLocalSound( cgs.media.counterTickSound, CHAN_ANNOUNCER );

    }
}

/*
==============
CG_DrawKeyModel
==============
*/
void CG_DrawKeyModel( int keynum, float x, float y, float w, float h, int fadetime) {
	qhandle_t		cm;
	float			len;
	vec3_t			origin, angles;
	vec3_t			mins, maxs;

	VectorClear( angles );

	cm = cg_items[keynum].models[0];

	// offset the origin y and z to center the model
	trap_R_ModelBounds( cm, mins, maxs );

	origin[2] = -0.5 * ( mins[2] + maxs[2] );
	origin[1] = 0.5 * ( mins[1] + maxs[1] );

//	len = 0.5 * ( maxs[2] - mins[2] );		
	len = 0.75 * ( maxs[2] - mins[2] );		
	origin[0] = len / 0.268;	// len / tan( fov/2 )

	angles[YAW] = 30 * sin( cg.time / 2000.0 );;

	CG_Draw3DModel( x, y, w, h, cg_items[keynum].models[0], 0, origin, angles);
}

/*
================
CG_DrawTeamBackground

================
*/
void CG_DrawTeamBackground( int x, int y, int w, int h, float alpha, int team )
{
	vec4_t		hcolor;

	hcolor[3] = alpha;
	if ( team == TEAM_AXIS ) {
		hcolor[0] = 1;
		hcolor[1] = 0;
		hcolor[2] = 0;
	} else if ( team == TEAM_ALLIES ) {
		hcolor[0] = 0;
		hcolor[1] = 0;
		hcolor[2] = 1;
	} else {
		return;
	}
	trap_R_SetColor( hcolor );
	CG_DrawPic( x, y, w, h, cgs.media.teamStatusBar );
	trap_R_SetColor( NULL );
}

/*
===========================================================================================

  UPPER RIGHT CORNER

===========================================================================================
*/

// Right-aligned elements: use Ccg_WideX for correct widescreen placement
#define UPPERRIGHT_X (Ccg_WideX(SCREEN_WIDTH) - 6)

static float rightHudBottom = 140.f;
static const float RIGHT_STATS_HEIGHT = 49.f;

// Reserve the ammo/charge area below y=388. The graph yields a little height
// when all diagnostic rows and the temporary protection timer are visible.
static rectDef_t CG_RightLagometerRect() {
    rectDef_t rect = { UPPERRIGHT_X + 3.f - 48.f, max(280.f, rightHudBottom + 2.f), 48.f, 48.f };
    rect.h = max(16.f, min(48.f, 384.f - RIGHT_STATS_HEIGHT - 4.f - rect.y));
    return rect;
}

/*
==================
CG_DrawSnapshot
==================
*/
static float CG_DrawSnapshot( float y ) {
    XmodHud::ComponentScope hudScope("snapshot");
    XmodHud::Rect frame;
    if(LegacyMeter()&&XmodHud::BeginComponentFrame("snapshot",frame)){
        DrawFrameLines(frame,va("t:%i\nsn:%i\ncmd:%i",cg.snap->serverTime,cg.latestSnapshotNum,
                       cgs.serverCommandSequence),.19f,colorWhite,&cgs.media.legacyHudFont);
        return y+16;
    }
	char		*s;
	int			w;

	s = va( "time:%i snap:%i cmd:%i", cg.snap->serverTime, 
		cg.latestSnapshotNum, cgs.serverCommandSequence );
    w = CG_Text_Width_Ext(s, .19f, 0, &cgs.media.roundStatsFont);
    vec4_t background, border;
    CG_GetHudBackgroundColor(background); CG_GetHudBorderColor(border);
    CG_FillRect(UPPERRIGHT_X - w - 2, y, w + 5, 14, background);
    CG_DrawRect_FixedBorder(UPPERRIGHT_X - w - 2, y, w + 5, 14, 1, border);
    CG_Text_Paint_Ext(UPPERRIGHT_X - w, y + 11, .19f, .19f, colorWhite, s, 0, 0, 0, &cgs.media.roundStatsFont);
    return y + 16;
}

/*
==================
CG_DrawFPS
==================
*/
static const int HUD_METER_INTERVAL = 1000;
static int hudFpsStart = -1;
static int hudFpsPrevious = -1;
static int hudFpsFrames = 0;
static int hudFpsValue = -1;

// A local diagnostic, deliberately independent of the FPS widget's visibility.
static int hudProbeStart=-1,hudProbeFrames=0;
void CG_HudPerfProbe(){
    const int now=trap_Milliseconds();
    if(hudProbeStart>=0 && now>hudProbeStart){
        CG_Printf("[skipnotify]HUD benchmark: %d frames in %d ms (%.1f FPS)\n",
                  hudProbeFrames,now-hudProbeStart,1000.0*hudProbeFrames/(now-hudProbeStart));
        hudProbeStart=-1;
    }else{
        hudProbeFrames=0;hudProbeStart=now;
        CG_Printf("[skipnotify]HUD benchmark started. Run hudedit perf again to finish.\n");
    }
}
// Sample every rendered frame, including frames where these boxes are hidden.
void CG_UpdateHudFrameRate() {
    if(hudProbeStart>=0)++hudProbeFrames;
    const int now = trap_Milliseconds();
    if (hudFpsStart < 0 || now < hudFpsPrevious) {
        hudFpsStart = now;
        hudFpsFrames = 0;
        hudFpsValue = -1;
    } else {
        ++hudFpsFrames;
        const long long elapsed = (long long)now - hudFpsStart;
        if (elapsed >= HUD_METER_INTERVAL) {
            hudFpsValue = (int)(1000LL * hudFpsFrames / elapsed);
            hudFpsFrames = 0;
            hudFpsStart = now;
        }
    }
    hudFpsPrevious = now;
}

static int WidgetStyle(const char *id,int fallback=0){
    int i=XmodHud::FindComponent(id);
    return i<0||XmodHud::ActiveProfile().items[i].style<0?fallback:XmodHud::ActiveProfile().items[i].style;
}
// Imported Legacy meters are independently anchored text frames. The HUD
// runtime draws the configured background, border, text tint and shadow.
static bool LegacyMeter() {
    const int index=XmodHud::ActiveComponent();
    return index>=0 && XmodHud::ActiveProfile().items[index].placement.legacyFrame;
}

// Reserve the width of the changing digits without modifying the value
// or applying the reservation to unrelated text such as warmup titles.
static float MeterWidth(const char *id,const char *label,float scale,fontInfo_t *font){
    const float actual=TextWidthFloat(label,scale,0,font);
    if(!cg_hudScaleMode.integer)return actual;
    const char *reserve=nullptr;
    if(!strcmp(id,"fps"))reserve=strstr(label,"FPS")?"888 FPS":"888";
    if(!strcmp(id,"ping"))reserve=strstr(label,"Ping")?"Ping 888":strstr(label,"ms")?"888 ms":"888";
    if(!strcmp(id,"timer") && strchr(label,':'))reserve="88:88";
    if(!strcmp(id,"clock"))reserve=strlen(label)>5?"88:88:88":"88:88";
    if(!reserve)return actual;
    return max(actual,TextWidthFloat(reserve,scale,0,font));
}
static bool DrawLegacyMeter(const char *id,const char *first,const char *second=nullptr) {
    XmodHud::Rect frame;
    if(!LegacyMeter()||!XmodHud::BeginComponentFrame(id,frame))return false;
    const auto &p=XmodHud::ActiveProfile().items[XmodHud::ActiveComponent()];
    fontInfo_t *font=&cgs.media.legacyHudFont;
    if(second && p.placement.legacyFrame){
        DrawFrameLines(frame,va("%s\n%s",first,second),.19f,colorWhite,font);
        return true;
    }
    const char *lines[]={first,second};
    const int count=second?2:1;
    float scale=.19f*p.scale;
    const float maxWidth=max(MeterWidth(id,first,scale,font),
                             second?MeterWidth(id,second,scale,font):0.f);
    const float height=max(1,CG_Text_Height_Ext("Ag",scale,0,font));
    const float fullHeight=height+(count-1)*(height+2.f*p.scale);
    // Keep a narrow user frame or an unusually long value inside the box.
    scale*=min(1.f,min(frame.w/max(1.f,maxWidth),frame.h/fullHeight));
    const float glyphHeight=max(1,CG_Text_Height_Ext("A",scale,0,font));
    const float advance=CG_Text_Height_Ext("Ag",scale,0,font)+2.f*scale/.19f;
    const float baseline=(frame.h+glyphHeight-(count-1)*advance)*.5f;
    const float widest=max(CG_Text_Width_Ext(first,scale,0,font),
                           second?CG_Text_Width_Ext(second,scale,0,font):0);
    for(int i=0;i<count;++i){
        const float width=CG_Text_Width_Ext(lines[i],scale,0,font);
        const float padding=max(0.f,min((frame.w-width)*.5f,CG_Text_Width_Ext("A",scale,0,font)*.5f));
        const float x=p.alignment==0?padding:p.alignment==2?frame.w-width-padding:
                      (frame.w-(p.alignment==3?widest:width))*.5f;
        CG_Text_Paint_Ext(x,baseline+i*advance,scale,scale,colorWhite,lines[i],0,0,0,font);
    }
    return true;
}

static float CG_DrawFPS(float y) {
    XmodHud::ComponentScope hudScope("fps");
    const bool suffix=(WidgetStyle("fps",1)&1)!=0;
    const char* text = hudFpsValue < 0 ? (suffix?"-- FPS":"--") : va(suffix?"%i FPS":"%i", hudFpsValue);
    if(DrawLegacyMeter("fps",hudFpsValue<0?"estimating":text))return y+16;
    const int width = int(MeterWidth("fps",text,.19f,&cgs.media.roundStatsFont));
    vec4_t background, border;
    vec4_t color = { .625f, .625f, .6f, 1.f };
    CG_GetHudBackgroundColor(background);
    CG_GetHudBorderColor(border);
    CG_FillRect(UPPERRIGHT_X - width - 2, y, width + 5, 14, background);
    CG_DrawRect_FixedBorder(UPPERRIGHT_X - width - 2, y, width + 5, 14, 1, border);
    CG_Text_Paint_Ext(UPPERRIGHT_X - width, y + 11, .19f, .19f, color,
                      text, 0, 0, 0, &cgs.media.roundStatsFont);
    return y + 16;
}

/*
==================
CG_DrawPing
==================
*/
static float CG_DrawPing( float y ) {
    XmodHud::ComponentScope hudScope("ping");
	char		*s;
	int			w;
	vec4_t		timerBackground;
	vec4_t		timerBorder;
	CG_GetHudBackgroundColor( timerBackground );
	CG_GetHudBorderColor( timerBorder );
	vec4_t		tclr			=	{ 0.625f,	0.625f,	0.6f,	1.0f	};

	static int updated = -1, subject = -1, shownPing = 0;
    const int now = trap_Milliseconds();
    if (updated < 0 || now < updated || (long long)now - updated >= HUD_METER_INTERVAL ||
        subject != cg.snap->ps.clientNum) {
        shownPing = min(999,cg.snap->ping);
        subject = cg.snap->ps.clientNum;
        updated = now;
    }
    const int style=WidgetStyle("ping",LegacyMeter()?1:-1);
    s = va(style<0?"%i ms":style&1?"Ping %i":"%i", shownPing);
    if(DrawLegacyMeter("ping",s))return y+16;
	w = int(MeterWidth("ping",s,.19f,&cgs.media.roundStatsFont));

	const XmodHud::Rect box = XmodHud::MeasureComponent("ping", {UPPERRIGHT_X - w - 2, y, float(w + 5), 14.f});
	CG_FillRect(box.x, box.y, box.w, box.h, timerBackground);
	CG_DrawRect_FixedBorder(box.x, box.y, box.w, box.h, 1, timerBorder);

	CG_Text_Paint_Ext( box.x + 2, box.y + 11, 0.19f, 0.19f, tclr, s, 0, 0, 0, &cgs.media.roundStatsFont );

	return y + 12 + 4;
}

/*
==================
CG_DrawSpeed
==================
*/
#define   SPEED_US_TO_KPH   15.58f  
#define   SPEED_US_TO_MPH   23.44f  
void CG_UpdateSpeed() {
    const float speed = VectorLength(cg.predictedPlayerState.velocity);
    const int now = trap_Milliseconds();
    const int interval = max(HUD_METER_INTERVAL, cg_speedRefresh.integer);
    const bool changedPlayer = cg.speedClient != cg.snap->ps.clientNum;
    if (changedPlayer) {
        cg.speedClient = cg.snap->ps.clientNum;
        cg.maxSpeed = 0;
    }
    if (speed > cg.maxSpeed) cg.maxSpeed = speed;
    if (changedPlayer || !cg.speedTime || now < cg.speedTime ||
        (long long)now - cg.speedTime >= interval) {
        cg.lastSpeed = speed;
        cg.speedTime = now;
    }
}

static float CG_DrawSpeed( float y ) {
    XmodHud::ComponentScope hudScope("speed");
	int w;

    char* s;

	vec4_t		color =				{ 0.625f,	0.625f,	0.6f,	1.0f };
	vec4_t		timerBackground;
	vec4_t		timerBorder;
	CG_GetHudBackgroundColor( timerBackground );
	CG_GetHudBorderColor( timerBorder );

    static int sampleTime = -1, subject = -1;
    static float shownMaximum = 0;
    if (sampleTime != cg.speedTime || subject != cg.speedClient || cg.maxSpeed < shownMaximum) {
        shownMaximum = cg.maxSpeed;
        sampleTime = cg.speedTime;
        subject = cg.speedClient;
    }
	const int mode = cg_drawSpeed.integer;
	const float divisor = mode == 3 || mode == 4 ? SPEED_US_TO_KPH : mode == 5 || mode == 6 ? SPEED_US_TO_MPH : 1.f;
	const char *unit = mode == 3 || mode == 4 ? "km/hr" : mode == 5 || mode == 6 ? "mi/hr" : "UPS";
    const int style=WidgetStyle("speed",LegacyMeter()?2:-1);
    // Keep the original one-line Xmod meter until a layout sets its own flags.
    const bool stock=style<0;
    const bool maximum=stock ? mode==2||mode==4||mode==6 : (style&1)!=0;
    const char *line2=nullptr;
    if(stock){
        s=maximum ? va("%.1f %s (max %.1f)",cg.lastSpeed/divisor,unit,shownMaximum/divisor)
                  : va("%.1f %s",cg.lastSpeed/divisor,unit);
    }else{
        const char *suffix=mode==3||mode==4?"KPH":mode==5||mode==6?"MPH":"UPS";
        s=(style&2)?va("%.1f %s",cg.lastSpeed/divisor,suffix):va("%.1f",cg.lastSpeed/divisor);
        if(maximum)line2=va((style&2)?"%.1f MAX":"%.1f",shownMaximum/divisor);
    }
    if(DrawLegacyMeter("speed",s,line2))return y+(line2?28:16);
    const int firstWidth=CG_Text_Width_Ext(s,.19f,0,&cgs.media.roundStatsFont);
    const int lastWidth=line2?CG_Text_Width_Ext(line2,.19f,0,&cgs.media.roundStatsFont):0;
    const float height=line2?26.f:14.f;
    w=max(firstWidth,lastWidth);
    CG_FillRect(UPPERRIGHT_X-w-2,y,w+5,height,timerBackground);
    CG_DrawRect_FixedBorder(UPPERRIGHT_X-w-2,y,w+5,height,1,timerBorder);
    CG_Text_Paint_Ext(UPPERRIGHT_X-firstWidth,y+11,.19f,.19f,color,s,0,0,0,&cgs.media.roundStatsFont);
    if(line2)CG_Text_Paint_Ext(UPPERRIGHT_X-lastWidth,y+23,.19f,.19f,color,line2,0,0,0,&cgs.media.roundStatsFont);
    return y+height+2;
}

/*
==================
CG_DrawClock
==================
*/
static float CG_DrawClock( float y ) {
    XmodHud::ComponentScope hudScope("clock");
	time_t timestamp = time( NULL );
	struct tm *timestamp_s = localtime( &timestamp );
	char s[12];
	int w;
	vec4_t		color =				{ 0.625f,	0.625f,	0.6f,	1.0f	};
	vec4_t		timerBackground;
	vec4_t		timerBorder;
	CG_GetHudBackgroundColor( timerBackground );
	CG_GetHudBorderColor( timerBorder );

	const int style=WidgetStyle("clock",LegacyMeter()?0:cg_drawClock.integer==2?1:3);
    const char *format=style&2?(style&1?"%I:%M:%S%p":"%I:%M%p"):(style&1?"%H:%M:%S":"%H:%M");
    if(!timestamp_s)return y;
    if(LegacyMeter()){
        const int hour=timestamp_s->tm_hour;
        if(style&2){
            const int h=hour%12?hour%12:12;
            const char *suffix=hour<12?"AM":"PM";
            if(style&1)Com_sprintf(s,sizeof(s),"%d:%02d:%02d %s",h,timestamp_s->tm_min,timestamp_s->tm_sec,suffix);
            else Com_sprintf(s,sizeof(s),"%d:%02d %s",h,timestamp_s->tm_min,suffix);
        }else strftime(s,sizeof(s),format,timestamp_s);
        if(DrawLegacyMeter("clock",s))return y+16;
    }
    strftime(s,sizeof(s),format,timestamp_s);

	w = int(MeterWidth("clock",s,.19f,&cgs.media.roundStatsFont));

	CG_FillRect( UPPERRIGHT_X - w - 2, y, w + 5, 12 + 2, timerBackground );
	CG_DrawRect_FixedBorder( UPPERRIGHT_X - w - 2, y, w + 5, 12 + 2, 1, timerBorder );

	CG_Text_Paint_Ext( UPPERRIGHT_X - w, y + 11, 0.19f, 0.19f, color, s, 0, 0, 0, &cgs.media.roundStatsFont );

	return y + 12 + 4;
}

/*
=================
CG_DrawTimer
=================
*/

// Keep the stock inline layout until the user positions the field separately.
static bool InlineTimerField(const char *name) {
    const auto &hud=XmodHud::ActiveProfile();
    const auto &field=hud.items[XmodHud::FindComponent(name)];
    return field.visible && !field.positioned && field.style<0 && !field.tint && !field.hideWhen &&
           field.scale==1 && field.shadow<0 && field.background<0 && field.border<0 &&
           hud.items[XmodHud::FindComponent("timer")].visible;
}
extern vmCvar_t cg_reinforceWarningTime, cg_reinforceWarningAudio;

static bool HudWarmup() {
    return cgs.gamestate==GS_WARMUP || cgs.gamestate==GS_WARMUP_COUNTDOWN;
}

static int WavePeriod(int team) {
    return team==TEAM_AXIS ? cg_redlimbotime.integer :
           team==TEAM_ALLIES ? cg_bluelimbotime.integer : 0;
}

static float WaveSeconds(int team,int lead=0) {
    const int period=WavePeriod(team);
    if(period<=0 || cgs.gametype==GT_WOLF_DM)return 0.f;
    const long long elapsed=(long long)cg.time-cgs.levelStartTime+cgs.aReinfOffset[team]+lead;
    const int phase=int((elapsed%period+period)%period);
    return 1.f+(period-phase)*.001f;
}

static bool HudWarmupTitle() {
    return HudWarmup() && sinf(cg.time/float(BLINK_DIVISOR))>=0.f;
}

// Both the combined clock and detached fields must use the same phase.
// The enemy timer is manually anchored for players, live for shoutcasters.
static int HudSpawnSeconds(bool enemy) {
    if(cg_paused.integer || cgs.gametype==GT_WOLF_DM || cgs.gametype==GT_WOLF_LMS)return 0;
    const auto &viewer=cgs.clientinfo[cg.clientNum];
    const int team=cgs.clientinfo[cg.snap->ps.clientNum].team;
    const int other=team==TEAM_AXIS?TEAM_ALLIES:TEAM_AXIS;
    if(HudWarmup())return HudWarmupTitle()?0:WavePeriod(enemy?other:team==TEAM_AXIS?TEAM_AXIS:TEAM_ALLIES)/1000;
    if(cgs.gamestate!=GS_PLAYING)return 0;
    if(viewer.shoutcaster)return int(WaveSeconds(enemy?TEAM_AXIS:TEAM_ALLIES));
    if(viewer.team==TEAM_SPECTATOR && !(cg.snap->ps.pm_flags&PMF_FOLLOW))return 0;
    if(!enemy)return int(WaveSeconds(team));
    const int anchor=cg_spawnTimer_set.integer;
    if(anchor<0 || anchor>cg.time)return 0;
    const int period=cg_spawnTimer_period.integer>0 ? cg_spawnTimer_period.integer : WavePeriod(other)/1000;
    return period>0 ? period-((cg.time-anchor)/1000)%period : 0;
}

static bool HudWaveWarning(int seconds) {
    const auto &viewer=cgs.clientinfo[cg.clientNum];
    return seconds>0 && seconds<=cg_reinforceWarningTime.integer && cgs.gamestate==GS_PLAYING &&
           !(cg.snap->ps.pm_flags&PMF_FOLLOW) && viewer.team!=TEAM_SPECTATOR && !viewer.shoutcaster;
}

static void UpdateWaveWarning() {
    static int previous=-1;
    if(HudWarmup() && cg_spawnTimer_set.integer!=-1)trap_Cvar_Set("cg_spawnTimer_set","-1");
    if(!cg_reinforceWarningAudio.integer || cg_paused.integer || cgs.gametype==GT_WOLF_LMS || !HudWaveWarning(1)){
        previous=-1;
        return;
    }
    const int remaining=int(WaveSeconds(cgs.clientinfo[cg.clientNum].team,100));
    if(remaining>0 && remaining==cg_reinforceWarningTime.integer && remaining!=previous)
        trap_S_StartLocalSound(cgs.media.counterTickSound,CHAN_LOCAL_SOUND);
    previous=remaining;
}

static float CG_DrawTimer(float y) {
    if(cg_paused.integer || (cgs.gamestate!=GS_PLAYING && !HudWarmup()))return y;
    XmodHud::ComponentScope hudScope("timer");
    const int flags=WidgetStyle("timer");
    const bool legacy=LegacyMeter();
    const bool title=HudWarmupTitle();
    const float limit=cgs.gametype==GT_WOLF_TDM && !(cgs.tdmFlags&16)?0.f:cgs.timelimit;
    vec4_t color={.625f,.625f,.6f,1.f},background,border;
    CG_GetHudBackgroundColor(background);
    CG_GetHudBorderColor(border);
    char line[128]={};
    if(!(flags&1) && !title){
        // Legacy's Simple flag controls the inline times independently of
        // the visibility or positioning of the standalone countdown widgets.
        const int enemy=(legacy||InlineTimerField("spawn_timer"))?HudSpawnSeconds(true):0;
        const int own=(legacy||(InlineTimerField("reinforcement")&&cg_drawReinforcementTime.integer))?HudSpawnSeconds(false):0;
        if(enemy>0)Q_strcat(line,sizeof(line),va(flags&2?"^1%02d":"^1%d",enemy));
        if(own>0){
            const bool warn=(flags&4) && HudWaveWarning(own);
            Q_strcat(line,sizeof(line),va(flags&2?"%s%s%02d":"%s%s%d",*line?" ":"",warn?"^3":legacy?"^$":"^F",own));
        }
    }
    if(title)Q_strncpyz(line,CG_TranslateString("WARMUP"),sizeof(line));
    else if(limit>0){
        const int ms=int(limit*60000.f)-(cg.time-cgs.levelStartTime);
        const int seconds=max(0,ms/1000);
        if(ms<0)color[3]=fabsf(sinf(cg.time*.002f));
        Q_strcat(line,sizeof(line),va(legacy||WidgetStyle("timer",-1)>=0?"%s^*%02d:%02d":"%s^*%d:%02d",
                                     *line?" ":"",seconds/60,seconds%60));
    }
    if(!*line)return y;
    const bool showRound=cgs.clientinfo[cg.clientNum].shoutcaster && cgs.gametype==GT_WOLF_STOPWATCH;
    const char *round=showRound?va("%d/2",cgs.currentRound+1):"";
    if(legacy&&DrawLegacyMeter("timer",line,showRound?round:nullptr))return y+(showRound?28:16);
    const int w1=CG_Text_Width_Ext(line,.19f,0,&cgs.media.roundStatsFont);
    const int w2=showRound?CG_Text_Width_Ext(round,.19f,0,&cgs.media.roundStatsFont):0;
    const int width=max(int(MeterWidth("timer",line,.19f,&cgs.media.roundStatsFont)),w2),height=showRound?26:14;
    CG_FillRect(UPPERRIGHT_X-width-2,y,width+5,height,background);
    CG_DrawRect_FixedBorder(UPPERRIGHT_X-width-2,y,width+5,height,1,border);
    CG_Text_Paint_Ext(UPPERRIGHT_X-w1,y+11,.19f,.19f,color,line,0,0,0,&cgs.media.roundStatsFont);
    if(showRound)CG_Text_Paint_Ext(UPPERRIGHT_X-w2,y+23,.19f,.19f,color,round,0,0,0,&cgs.media.roundStatsFont);
    return y+height+2;
}

// START	xkan, 8/29/2002
int CG_BotIsSelected(int clientNum)
{
	int i;

	for (i=0; i<MAX_NUM_BUDDY; i++)
	{
		if (cg.selectedBotClientNumber[i] == 0)
			return 0;
		else if (cg.selectedBotClientNumber[i] == clientNum)
			return 1;
	}
	return 0;
}
// END		xkan, 8/29/2002

/*
=================
CG_DrawTeamOverlay
=================
*/

int maxCharsBeforeOverlay;

#define TEAM_OVERLAY_MAXNAME_WIDTH	16
#define TEAM_OVERLAY_MAXLOCATION_WIDTH	20

/*
=====================
CG_DrawUpperRight

=====================
*/
void XmodHud::DrawStatsGrid(float right,float top,const int *values) {
    const StatsStyle &s=ActiveProfile().items[FindComponent("round_stats")].stats;
    const int count=(int)strlen(s.order), cols=min(s.columns,count);
    if(!cols)return;
    fontInfo_t *font=s.font?&cgs.media.popupFont:&cgs.media.roundStatsFont;
    const float scale=.17f*s.size/100.f;
    // Stable geometry across engines that rasterize the same font at different DPI.
    auto advance=[&](const char *str){
        int units=0;
        for(;*str;++str)units+=statsAdvances[s.font][*str-32];
        return floorf(units*scale*TextFactor()*48.f/(s.font?30.f:27.f)+.0001f);
    };
    float labels[5]={}, numbers[5]={}, left[5]={};
    char text[5][16];
    for(int i=0;i<count;++i){
        const int id=s.order[i]-'0', col=i%cols;
        Com_sprintf(text[i],sizeof(text[i]),"%d",values[id]);
        float w=advance(s.labels[id]);
        labels[col]=max(labels[col],w);
        w=advance(text[i]);
        numbers[col]=max(numbers[col],w);
    }
    float width=2.f*s.padding;
    for(int c=0;c<cols;++c){
        left[c]=width-s.padding;
        width+=labels[c]+(labels[c]?2:0)+numbers[c]+(c+1<cols?6:0);
    }
    width=max(width,(float)s.minimum);
    const int rows=(count+cols-1)/cols;
    const float line=ceilf(9.f*s.size*TextFactor()/100.f), pitch=line+s.spacing;
    float height=2.f*s.padding+rows*pitch-s.spacing;
    Rect r=MeasureComponent("round_stats",{right-width,top,width,height});
    vec4_t bg,edge,value={.20f,.62f,.82f,1.f};
    CG_GetHudBackgroundColor(bg);CG_GetHudBorderColor(edge);
    CG_FillRect(r.x,r.y,width,height,bg);
    CG_DrawRect_FixedBorder(r.x,r.y,width,height,1,edge);
    for(int i=0;i<count;++i){
        const int col=i%cols;
        float x=r.x+left[col],y=r.y+s.padding+line*.78f+(i/cols)*pitch;
        CG_Text_Paint_Ext(x,y,scale,scale,colorWhite,s.labels[s.order[i]-'0'],0,0,0,font);
        CG_Text_Paint_Ext(x+labels[col]+(labels[col]?2:0),y,scale,scale,value,text[i],0,0,0,font);
    }
}

static float CG_DrawRoundStats(float y) {
    XmodHud::ComponentScope hudScope("round_stats");
    if (!cg_drawRoundStats.integer || !cg.snap || !atoi(Info_ValueForKey(cgs.rpcsXmodinfo, "imws2"))) return y;
    const int subject = cg.snap->ps.clientNum;
    const bool validSubject = subject >= 0 && subject < MAX_CLIENTS && cgs.clientinfo[subject].infoValid &&
        cgs.clientinfo[subject].team != TEAM_SPECTATOR;
    // Keep the last complete display during respawn/follow transitions. An
    // unrelated delayed reply is still rejected by the roundhud receiver.
    const bool activePlayer = cg.clientNum >= 0 && cg.clientNum < MAX_CLIENTS &&
        (cgs.clientinfo[cg.clientNum].team == TEAM_AXIS || cgs.clientinfo[cg.clientNum].team == TEAM_ALLIES);
    if (!validSubject && (!cgs.hudStatsReceivedAt ||
        (!(cg.snap->ps.pm_flags & PMF_FOLLOW) && !activePlayer && cg.time - cgs.hudStatsReceivedAt > 2500))) return y;
    if (validSubject && (cgs.hudStatsSubject != subject || cgs.hudStatsRequestedAt > cg.time)) {
        cgs.hudStatsSubject = subject;
        cgs.hudStatsRequestedAt = 0;
    }
    if (validSubject && !cg.demoPlayback && (!cgs.hudStatsRequestedAt || cg.time - cgs.hudStatsRequestedAt >= 1000)) {
        cgs.hudStatsRequestedAt = cg.time;
        trap_SendClientCommand(cgs.ncsAckSequence ? va("roundhud %d %d", cgs.ncsAckEpoch, cgs.ncsAckSequence) : "roundhud");
    }
    const char *labels[] = { "Spree:", "BS:", "HS:", "K:", "D:" };
    const int values[] = { cgs.hudStatsSpree, cgs.hudStatsOther, cgs.hudStatsHead,
                           cgs.hudStatsKills, cgs.hudStatsDeaths };
    if(XmodHud::ActiveProfile().items[XmodHud::FindComponent("round_stats")].stats.order[0]){
        const rectDef_t graph=CG_RightLagometerRect();
        y=max(332.f,rightHudBottom+2.f);
        if(cg_lagometer.integer && !cgs.localServer)y=max(y,graph.y+graph.h+4.f);
        XmodHud::DrawStatsGrid(UPPERRIGHT_X+3.f,y,values);
        return y;
    }
    const float scale = .17f, pitch = 9.f*XmodHud::TextFactor(), padding = 3.f;
    float lineWidth = 0.f;
    for (int i = 0; i < 5; ++i) {
        const float rowWidth = CG_Text_Width_Ext(labels[i], scale, 0, &cgs.media.roundStatsFont) + 1.f +
            CG_Text_Width_Ext(va("%d", values[i]), scale, 0, &cgs.media.roundStatsFont);
        lineWidth = max(lineWidth, rowWidth);
    }
    const float width = ceilf(lineWidth) + 2.f * padding;
    const float height = 4.f + 5.f*pitch;
    const rectDef_t graph = CG_RightLagometerRect();
    y = max(332.f, rightHudBottom + 2.f);
    if (cg_lagometer.integer && !cgs.localServer) y = max(y, graph.y + graph.h + 4.f);
    const XmodHud::Rect box = XmodHud::MeasureComponent("round_stats", {UPPERRIGHT_X + 3.f - width, y, width, height});
    const float x = box.x;
    y = box.y;
    vec4_t background, border;
    CG_GetHudBackgroundColor(background); CG_GetHudBorderColor(border);
    vec4_t valueColor = { .20f, .62f, .82f, 1.f };
    CG_FillRect(x, y, width, height, background);
    CG_DrawRect_FixedBorder(x, y, width, height, 1, border);
    for (int i = 0; i < 5; ++i) {
        const float baseline = y + (i+1)*pitch;
        CG_Text_Paint_Ext(x + padding, baseline, scale, scale, colorWhite, labels[i], 0, 0,
                          ITEM_TEXTSTYLE_NORMAL, &cgs.media.roundStatsFont);
        const float valueX = x + padding + CG_Text_Width_Ext(labels[i], scale, 0, &cgs.media.roundStatsFont) + 1.f;
        CG_Text_Paint_Ext(valueX, baseline, scale, scale, valueColor, va("%d", values[i]), 0, 0,
                          ITEM_TEXTSTYLE_NORMAL, &cgs.media.roundStatsFont);
    }
    return y;
}

static void CG_DrawUpperRight( void ) {
	float	y;

	y = 140;
    rightHudBottom = y;

	// CHRUKER: b008 - Round timer and respawn timer gone when cg_drawFireteamOverlay
	if( cg_drawFireteamOverlay.integer && cgs.gametype != GT_WOLF_DM ) {
		if(CG_IsOnFireteam( cg.clientNum )) {
			rectDef_t rect = { 10, 10, 100, 100 };
			CG_DrawFireTeamOverlay( &rect );
		} else {
//			CG_DrawTeamOverlay( 0 );
		}
	} // b008

	if( !( cg.snap->ps.pm_flags & PMF_LIMBO ) && ( cg.snap->ps.persistant[PERS_TEAM] != TEAM_SPECTATOR ) &&
		( cgs.autoMapExpanded || ( !cgs.autoMapExpanded && ( cg.time - cgs.autoMapExpandTime < 250.f ) ) ) )
		return;

	if ( cg_drawRoundTimer.integer ) {
		y = CG_DrawTimer( y );
	}

	if ( cg_drawClock.integer ) {
		y = CG_DrawClock( y );
	}

    if ( cg_drawSpeed.integer ) {
        y = CG_DrawSpeed( y );
    }

	if ( cg_drawFPS.integer ) {
		y = CG_DrawFPS( y );
	}




	if ( cg_drawSnapshot.integer ) {
		y = CG_DrawSnapshot( y );
	}

    if (cg_drawPing.integer) y = CG_DrawPing(y);

	// Spawn invulnerability shield indicator, directly below ping.
	if ( cg_drawSpawnShieldTimer.integer && cg.snap->ps.powerups[PW_INVULNERABLE] > cg.time && !(cg.snap->ps.pm_flags & PMF_LIMBO) && cg.snap->ps.persistant[PERS_TEAM] != TEAM_SPECTATOR ) {
		XmodHud::ComponentScope shieldScope("spawn_shield");
        float iconSize = 20;
		float textW;
		char *s;
		int remaining;
		vec4_t shieldColor = { 1.f, 1.f, 1.f, 1.f };
		vec4_t timerBackground;
		vec4_t timerBorder;
		vec4_t tclr = { 0.625f, 0.625f, 0.6f, 1.0f };
		CG_GetHudBackgroundColor( timerBackground );
		CG_GetHudBorderColor( timerBorder );

		remaining = (cg.snap->ps.powerups[PW_INVULNERABLE] - cg.time);

		s = va( "%i.%is", remaining / 1000, (remaining % 1000) / 100 );
		textW = CG_Text_Width_Ext( s, 0.19f, 0, &cgs.media.roundStatsFont );

		// One measured rectangle is shared by drawing and future editor hit tests.
        const XmodHud::Rect box = XmodHud::MeasureComponent("spawn_shield",
            {UPPERRIGHT_X - iconSize - textW - 6, y, iconSize + textW + 9, iconSize + 2});
        CG_FillRect(box.x, box.y, box.w, box.h, timerBackground);
        CG_DrawRect_FixedBorder(box.x, box.y, box.w, box.h, 1, timerBorder);

		// Pulsing shield icon
		shieldColor[3] = 0.67f + 0.33f * sin(cg.time / 200.0);
		trap_R_SetColor( shieldColor );
		CG_DrawPic(box.x + 2, box.y + 1, iconSize, iconSize, cgs.media.spawnInvincibleShader);
		trap_R_SetColor( NULL );

		// Remaining time text
		CG_Text_Paint_Ext( box.x + iconSize + 6, box.y + 14, 0.19f, 0.19f, tclr, s, 0, 0, 0, &cgs.media.roundStatsFont );

		y += iconSize + 6;
	}


    rightHudBottom = y;

}

/*
===========================================================================================

  LOWER RIGHT CORNER

===========================================================================================
*/

/*
=================
CG_DrawTeamInfo
=================
*/
// Do not leave a sender alone on a line. If a word cannot fit even on
// an empty row, split it at the last fitting glyph on this row instead.
static bool ChatWordFits(const char *space, float width, float scale, const fontInfo_t *font) {
    if (space[-1] == ':') return false;
    float used = 0;
    for (const char *c = space + 1; *c && *c != ' ' && *c != '\n'; ++c) {
        if (Q_IsColorString(c)) { ++c; continue; }
        used += font->glyphs[(unsigned char)*c].xSkip * scale * font->glyphScale;
        if (used > width) return false;
    }
    return true;
}

// Break at a word boundary when possible. Keep color escapes intact across
// visual rows without rewriting the chat history or the popup queue.
template<typename Line>
static int WrapHudText(const char *text,float width,float scale,const fontInfo_t *font,
                       Line *lines,int capacity,bool chat) {
    scale*=XmodHud::TextFactor();
    int count=0;
    char color=0;
    while (*text && count<capacity) {
        char *out=lines[count++].text;
        int n=0;
        if(color){out[n++]=Q_COLOR_ESCAPE;out[n++]=color;}
        const char *start=text,*space=nullptr;
        float used=0;
        while (*text && *text!='\n' && n+(text-start)<int(sizeof(lines->text))-2) {
            if(Q_IsColorString(text)){text+=2;continue;}
            if(*text==' ')space=text;
            const float dx=font->glyphs[(unsigned char)*text].xSkip*scale*font->glyphScale;
            if(used>0 && used+dx>width){
                if (space && space > start &&
                    (!chat || space == text || ChatWordFits(space, width, scale, font)))
                    text = space;
                break;
            }
            used+=dx;
            ++text;
        }
        for(const char *c=start;c<text;++c)if(Q_IsColorString(c))color=*++c;
        memcpy(out+n,start,text-start);
        out[n+(text-start)]=0;
        if(*text=='\n')++text;
        else while(*text==' ')++text;
    }
    return count;
}

int CG_WrapHudText(const char *text,float width,float scale,const fontInfo_t *font,hudLine_t *lines,int capacity) {
    return WrapHudText(text,width,scale,font,lines,capacity,false);
}

// The square Competitor map intersects the edge of two readouts and the chat
// at 4:3. Leave the authored anchors and custom layouts untouched. Restrict
// just the text to the clear portion of the frame on the narrow viewport.
static void ClearCompetitorMap(XmodHud::Rect &frame){
    const auto &hud=XmodHud::ActiveProfile();
    if(Q_stricmp(hud.name,"Xmod_Competitor"))return;
    const int compass=XmodHud::FindComponent("compass");
    XmodHud::Rect map,box;
    if(!hud.items[compass].visible||!XmodHud::ResolvedRect(compass,map)||
       !XmodHud::ResolvedRect(XmodHud::ActiveComponent(),box))return;
    if(box.y>=map.y+map.h||box.y+box.h<=map.y)return;
    const float units=frame.w/max(1.f,box.w);
    const float left=(map.x-box.x)*units-1.f,right=left+map.w*units+2.f;
    if(left>0 && left<frame.w)frame.w=left;
    else if(right>0 && right<frame.w){frame.x+=right;frame.w-=right;}
}

// Read-only editor examples. Advancing the text does not enqueue chat,
// reset fade timers or affect which live messages have been consumed.
static const char *PreviewChat(int row,bool framed=false){
    static const char *const lines[]={
        "Allies: ^2Team ready","Axis: ^3Defend the command post!",
        "Allies: ^2Escort the tank to the bank.","Axis: ^3Medic!"
    };
    static const char *const wrapped[]={
        "Engineers are in position. Cover the path to the command post.",
        "The west courtyard is clear.",
        "Escort the tank down the main road, clear the barricade and keep the bridge open for reinforcements.",
        "Medic needed at the bridge!"
    };
    const unsigned index=(row+(unsigned(cg.time)/1500)*2)&3;
    return framed && !XmodHud::CompactSample("chat")?wrapped[index]:lines[index];
}

// Messages are visited newest first. For bottom-up drawing the last
// visual row belongs at the bottom, but only row zero gets a team icon.
int CG_ChatRows(chatRow_t *rows, int limit, float width, float scale, const fontInfo_t *font,
                bool newestFirst, int hold, int fade, bool preview, bool framed) {
    if (width <= 0 || limit <= 0) return 0;
    limit = min(limit, TEAMCHAT_HEIGHT);
    const int first = preview ? 0 : cgs.teamLastChatPos;
    const int end = preview ? TEAMCHAT_HEIGHT : cgs.teamChatPos;
    int count = 0;
    chatRow_t lines[TEAMCHAT_HEIGHT];
    for (int i = end - 1; i >= first && count < limit; --i) {
        const int slot = i % TEAMCHAT_HEIGHT;
        float alpha = 1.f;
        if (!preview && (hold || fade)) {
            const int age = cg.time - cgs.teamChatMsgTimes[slot];
            if (age > hold + fade) break;
            alpha = Com_Clamp(0, 1, 1.f - (age - hold) / float(max(1, fade)));
        }
        const char *text = preview ? PreviewChat(slot, framed) : cgs.teamChatMsgs[slot];
        const int n = WrapHudText(text, width, scale, font, lines, limit, true);
        for (int k = 0; k < n && count < limit; ++k) {
            const int j = newestFirst ? k : n - 1 - k;
            chatRow_t &row = rows[count++];
            Q_strncpyz(row.text, lines[j].text, sizeof(row.text));
            row.slot = slot;
            row.first = j == 0;
            row.alpha = alpha;
        }
    }
    return count;
}

static void DrawFramedChat(const XmodHud::Properties &p,XmodHud::Rect r,int height,int hold,int fade,bool preview=false) {
    if(!preview)ClearCompetitorMap(r);
    chatRow_t rows[TEAMCHAT_HEIGHT];
    auto *font=p.placement.legacyFrame?&cgs.media.legacyHudMono:&cgs.media.limboFont2;
    const float scale=.2f*p.scale;
    const float icon=(p.iconSize?p.iconSize:12)*p.scale;
    const float pad=p.plainIcons||(p.style>=0&&(p.style&1))?0:icon+4*p.scale;
    const float step=max(1.f,max(CG_Text_Height_Ext("A",scale,0,font)*1.75f,pad?icon*2/3:0.f));
    const int limit=min(int(r.h/step),p.rows?min(p.rows,height):height);
    if(limit<=0 || r.w<=pad)return;
    const int count=CG_ChatRows(rows,limit,r.w-pad,scale,font,p.newestFirst,hold,fade,preview,true);
    float widest=0;
    for(int i=0;i<count;++i)
        widest=max(widest,TextWidthFloat(rows[i].text,scale,0,font));
    const float align=p.alignment==2?1.f:p.alignment>0?.5f:0.f;
    const float left=max(0.f,r.w-pad-widest)*align;
    for(int i=0;i<count;++i){
        const auto &row=rows[i];
        const auto team=preview?(cg.snap->ps.persistant[PERS_TEAM]==TEAM_AXIS?TEAM_AXIS:TEAM_ALLIES):cgs.teamChatMsgTeams[row.slot];
        const auto flag=preview?(team==TEAM_AXIS?cgs.media.axisFlag:cgs.media.alliedFlag):cgs.teamChatMsgIcons[row.slot];
        const float y=p.newestFirst?(i+1)*step:r.h-i*step;
        vec4_t color;
        Vector4Set(color,team==TEAM_AXIS,team!=TEAM_AXIS&&team!=TEAM_ALLIES,team==TEAM_ALLIES,p.backgroundColor[3]*row.alpha);
        trap_R_SetColor(color);
        CG_DrawPic(r.x+left+pad,y-step,min(r.w-pad-left,widest+2),step,cgs.media.teamStatusBar);
        Vector4Set(color,1,1,1,row.alpha);
        trap_R_SetColor(color);
        if(pad && row.first && flag>=0)
            CG_DrawPic(r.x+left,y-icon*2/3,icon,icon*2/3,flag);
        CG_Text_Paint_Ext(r.x+left+pad,y-p.scale,scale,scale,color,row.text,0,0,0,font);
    }
    trap_R_SetColor(NULL);
}

static float DefaultChatLineHeight(const XmodHud::Properties &chat) {
    const int icon = chat.iconSize ? chat.iconSize : 10;
    return max(cg_uiStyle.integer ? 11.f : 9.f, icon * .8f + 1.f);
}

static void CG_DrawTeamInfo(bool preview=false) {
    if(!preview && XmodHud::EditorSamples())return;
    XmodHud::ComponentScope hudScope("chat");
    const auto &list=XmodHud::ActiveProfile().items[XmodHud::FindComponent("chat")];
    const int chatHeight = preview ? TEAMCHAT_HEIGHT : min(cg_teamChatHeight.integer, TEAMCHAT_HEIGHT);
    if (!preview && (chatHeight <= 0 || cg_teamChatTime.integer <= 0)) return;

    const int hold=int((list.feedTime+list.feedStay)*1000);
    const int fade=list.feedFade>0?int(list.feedFade*1000):(hold?0:cg_teamChatTime.integer);
    if (!preview) {
        while (cgs.teamLastChatPos < cgs.teamChatPos &&
               cg.time - cgs.teamChatMsgTimes[cgs.teamLastChatPos % TEAMCHAT_HEIGHT] > hold + fade)
            ++cgs.teamLastChatPos;
        if (cgs.teamLastChatPos == cgs.teamChatPos) return;
    }

    XmodHud::Rect frame;
    if (XmodHud::BeginComponentFrame("chat",frame)) {
        DrawFramedChat(list,frame,chatHeight,hold,fade,preview);
        return;
    }

    const int icon = list.iconSize ? list.iconSize : 10;
    const float lineHeight = DefaultChatLineHeight(list);
    const float flagWidth = list.plainIcons || (list.style >= 0 && (list.style & 1)) ? 0 : icon;
    const float chatWidth = Ccg_WideX(SCREEN_WIDTH) - CHATLOC_X - 90;
    const float textWidth = chatWidth - (CHATLOC_TEXT_X - CHATLOC_X) - flagWidth - 2;
    const int limit = list.rows ? min(list.rows, chatHeight) : chatHeight;
    chatRow_t rows[TEAMCHAT_HEIGHT];
    auto *font = &cgs.media.limboFont2;
    const int count = CG_ChatRows(rows, limit, textWidth, .2f, font, list.newestFirst, hold, fade, preview);

    for (int i = 0; i < count; ++i) {
        const auto &row = rows[i];
        const float top = CHATLOC_Y - (list.newestFirst ? count - i : i + 1) * lineHeight;
        vec4_t color;
        if (cg_uiStyle.integer) {
            const float ink = TextWidthFloat(row.text, .2f, 0, font);
            const float width = min(chatWidth, ink + flagWidth + 10.f);
            vec4_t surface, edge;
            CG_GetHudBackgroundColor(surface);
            CG_GetHudBorderColor(edge);
            surface[3] *= row.alpha;
            edge[3] *= row.alpha;
            CG_FillRect(CHATLOC_X, top, width, lineHeight, surface);
            CG_FillRect(CHATLOC_X, top, 1, lineHeight, edge);
        } else {
            const int team = cg.snap->ps.persistant[PERS_TEAM];
            Vector4Set(color, team == TEAM_AXIS, team != TEAM_AXIS && team != TEAM_ALLIES,
                       team == TEAM_ALLIES, .33f * row.alpha);
            trap_R_SetColor(color);
            CG_DrawPic(CHATLOC_X, top, chatWidth, lineHeight, cgs.media.teamStatusBar);
        }
        Vector4Set(color, 1, 1, 1, row.alpha);
        trap_R_SetColor(color);
        const auto flag = preview ? (row.slot % 2 ? cgs.media.axisFlag : cgs.media.alliedFlag)
                                  : cgs.teamChatMsgIcons[row.slot];
        if (row.first && flagWidth && flag >= 0)
            CG_DrawPic(CHATLOC_X + (cg_uiStyle.integer ? 2 : 0), top + 1, icon, icon * .8f, flag);

        CG_Text_Paint_Ext(CHATLOC_TEXT_X + flagWidth, top + lineHeight - 1, .2f, .2f, color,
                          row.text, 0, 0, 0, font);
    }
}

void CG_DrawChatSample(){
    if(XmodHud::IsSamplePass())CG_DrawTeamInfo(true);
}

const char* CG_PickupItemText( int item ) {
	if( bg_itemlist[ item ].giType == IT_HEALTH ) {
		if(bg_itemlist[ item ].world_model[2])	{	// this is a multi-stage item
			// FIXME: print the correct amount for multi-stage
			return va( "a %s", bg_itemlist[ item ].pickup_name );
		} else {
			return va( "%i %s", bg_itemlist[ item ].quantity, bg_itemlist[ item ].pickup_name );
		}
	} else if( bg_itemlist[ item ].giType == IT_TEAM ) {
		return "an Objective";
	} else {
		if( bg_itemlist[ item ].pickup_name[0] == 'a' ||  bg_itemlist[ item ].pickup_name[0] == 'A' ) {
			return va( "an %s", bg_itemlist[ item ].pickup_name );
		} else {
			return va( "a %s", bg_itemlist[ item ].pickup_name );
		}
	}
}

/*
=================
CG_DrawNotify
=================
*/
#define NOTIFYLOC_Y 42 // bottom end
#define NOTIFYLOC_X 0
#define NOTIFYLOC_Y_SP 128

static void CG_DrawNotify( void ) {
    XmodHud::ComponentScope hudScope("notify");
	if (!cg_drawNotifyText.integer || cgs.notifyLastPos == cgs.notifyPos) return;

	char value[MAX_TOKEN_CHARS];
	trap_Cvar_VariableStringBuffer("con_notifytime", value, sizeof(value));
	const float duration = atof(value) * 1000.f;
	while (cgs.notifyLastPos < cgs.notifyPos &&
	       cg.time - cgs.notifyMsgTimes[cgs.notifyLastPos % NOTIFY_HEIGHT] >= duration) {
		++cgs.notifyLastPos;
	}
	if (duration <= 0.f) return;

    // The usual bottom edge (42) only fits three 12-unit lines. Keep
    // short notices where they are and allow the full queue to grow down.
    const int bottom = max(NOTIFYLOC_Y, 2 + (cgs.notifyPos - cgs.notifyLastPos) * TINYCHAR_HEIGHT);
	for (int i = cgs.notifyLastPos; i < cgs.notifyPos; ++i) {
        const int top = bottom - (cgs.notifyPos - i) * TINYCHAR_HEIGHT;
		const int slot = i % NOTIFY_HEIGHT;
		const float remaining = 1.f - (cg.time - cgs.notifyMsgTimes[slot]) / duration;
		vec4_t color = { 1.f, 1.f, 1.f, Com_Clamp(0.f, 1.f, remaining * 2.f) };
        if (cg_uiStyle.integer)
            CG_DrawHudText(NOTIFYLOC_X+TINYCHAR_WIDTH, top,
                           cgs.notifyMsgs[slot], .18f, color, qfalse, false,
                           maxCharsBeforeOverlay > 0 ? maxCharsBeforeOverlay : 80, 0, qfalse);
        else
		CG_DrawStringExt(NOTIFYLOC_X + TINYCHAR_WIDTH, top,
		                 cgs.notifyMsgs[slot], color, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT,
		                 maxCharsBeforeOverlay > 0 ? maxCharsBeforeOverlay : 80);
	}
}

/*
===============================================================================

LAGOMETER

===============================================================================
*/

#define	LAG_SAMPLES		128


typedef struct {
	int		frameSamples[LAG_SAMPLES];
	int		frameCount;
	int		snapshotFlags[LAG_SAMPLES];
	int		snapshotSamples[LAG_SAMPLES];
    int     snapshotAntiwarp[LAG_SAMPLES];
	int		snapshotCount;
} lagometer_t;

lagometer_t		lagometer;

namespace stats {
    SampledStat snapshot( 5*1000 );
}

/*
==============
CG_AddLagometerFrameInfo

Adds the current interpolate / extrapolate bar for this frame
==============
*/
void CG_AddLagometerFrameInfo( void ) {
	int			offset;

	offset = cg.time - cg.latestSnapshotTime;
	lagometer.frameSamples[ lagometer.frameCount & ( LAG_SAMPLES - 1) ] = offset;
	lagometer.frameCount++;
}

/*
==============
CG_AddLagometerSnapshotInfo

Each time a snapshot is received, log its ping time and
the number of snapshots that were dropped before it.

Pass NULL for a dropped packet.
==============
*/
void CG_AddLagometerSnapshotInfo( snapshot_t *snap )
{

    int index = lagometer.snapshotCount & ( LAG_SAMPLES - 1 );

	// dropped packet
	if ( !snap ) {
		lagometer.snapshotSamples[ index ] = -1;
		lagometer.snapshotCount++;
		return;
	}

    stats::snapshot.sample( 1 );

	// add this snapshot's info
	lagometer.snapshotSamples  [index ] = max(snap->ping - snap->ps.stats[STAT_ANTIWARP_DELAY], 0);
	lagometer.snapshotFlags    [index ] = snap->snapFlags;
    lagometer.snapshotAntiwarp [index ] = snap->ping;
	lagometer.snapshotCount++;
}

/*
==============
CG_DrawDisconnect

Should we draw something differnet for long lag vs no packets?
==============
*/
static void CG_DrawDisconnect( void ) {
    XmodHud::ComponentScope hudScope("disconnect");
	float		x, y;
	const char		*s;
	int			w;  // bk010215 - FIXME char message[1024];

	if( !cg.snap || cg.serverRespawning || cg_paused.integer || cg.demoPlayback )
		return;

	// At high FPS the command ring can fill in a fraction of a second.
	// Require a sustained stall. Even spectators must see a real outage.
	const unsigned now = static_cast<unsigned>(trap_Milliseconds());
	constexpr unsigned stallMs = 1000;
	if (now - cg.lastSnapshotArrival < stallMs) {
		if (!cg.trackingCommands || now - cg.lastCommandProgress < stallMs) return;
		const int oldest = trap_GetCurrentCmdNumber() - CMD_BACKUP + 1;
		usercmd_t cmd = {};
		if (oldest < 0 || !trap_GetUserCmd(oldest, &cmd) ||
			cmd.serverTime <= cg.lastAcknowledgedTime || cmd.serverTime > cg.time) {
			return;
		}
	}

	// also add text in center of screen
	s = CG_TranslateString( "Connection Interrupted" ); // bk 010215 - FIXME
    XmodHud::Rect frame,position;
    const int active=XmodHud::ActiveComponent();
    if(LegacyMeter()&&XmodHud::ResolvedRect(active,position)&&XmodHud::BeginComponentFrame("disconnect",frame)){
        if(cg.intermissionStarted)return;
        if(!(XmodHud::Options("disconnect")&1)){
            // The warning stays at screen centre even if the icon is moved.
            const float scale=.35f*XmodHud::ActiveProfile().items[active].scale;
            auto *font=&cgs.media.legacyHudMono;
            const float unit=frame.w/max(1.f,position.w);
            const float left=(Ccg_WideX(SCREEN_WIDTH)*.5f-position.x)*unit-CG_Text_Width_Ext(s,scale,0,font)*.5f;
            CG_Text_Paint_Ext(left,(100-position.y)*unit,scale,scale,colorWhite,s,0,0,0,font);
        }
        if(!((cg.time>>9)&1)){
            trap_R_SetColor(NULL);
            CG_DrawPic(0,0,frame.w,frame.h,cgs.media.disconnectIcon);
        }
        return;
    }
	w = CG_DrawStrlen( s ) * BIGCHAR_WIDTH;
    if(!(XmodHud::Options("disconnect")&1)){
    if (cg_uiStyle.integer)
        CG_DrawHudText(Ccg_WideX(SCREEN_WIDTH)*.5f, 100, s, .28f, colorWhite, qfalse, true);
    else
        CG_DrawBigString((Ccg_WideX(SCREEN_WIDTH)/2)-w/2, 100, s, 1.f);
    }

	// blink the icon
	if ( ( cg.time >> 9 ) & 1 ) {
		return;
	}

	x = Ccg_WideX(SCREEN_WIDTH) - 48;
	y = SCREEN_HEIGHT - 200;

	CG_DrawPic( x, y, 48, 48, cgs.media.disconnectIcon );
}

#define	MAX_LAGOMETER_PING	900
#define	MAX_LAGOMETER_RANGE	300

/*
==============
CG_DrawLagometer
==============
*/
static void CG_DrawLagometer( void ) {
    XmodHud::ComponentScope hudScope("lagometer");
	int		a, i;
    float x, y;
	float	v;
	float	ax, ay, aw, ah, mid, range;
	int		color;
	float	vscale;
	vec4_t colorBG;
	vec4_t colorBD;
    vec4_t colorAW = { 0, 0.5, 0, 0.5f};

	CG_GetHudBackgroundColor( colorBG );
	CG_GetHudBorderColor( colorBD );

	if ( !cg_lagometer.integer || cgs.localServer ) {
		return;
	}

	//
	// draw the graph
	//
	rectDef_t graph = CG_RightLagometerRect();
    XmodHud::Rect frame;
    const auto &meter=XmodHud::ActiveProfile().items[XmodHud::FindComponent("lagometer")];
    if(XmodHud::BeginComponentFrame("lagometer",frame)){
        graph.x=graph.y=0;graph.w=frame.w;graph.h=frame.h;
    }else XmodHud::SetCaptureHint("lagometer",{graph.x,graph.y,graph.w,graph.h});
    x = graph.x;
    y = graph.y;

	trap_R_SetColor( NULL );
	if (cgs.media.lagometerShader == cgs.media.whiteShader) {
		CG_FillRect( x, y, graph.w, graph.h, colorBG );
		CG_DrawRect_FixedBorder( x, y, graph.w, graph.h, 1, colorBD );
	}
	else {
		CG_DrawPic( x, y, graph.w, graph.h, cgs.media.lagometerShader );
	}

	ax = x;
	ay = y;
	aw = graph.w;
	ah = graph.h;
	CG_AdjustFrom640( &ax, &ay, &aw, &ah );

	color = -1;
	range = ah / 3;
	mid = ay + range;

	vscale = range / MAX_LAGOMETER_RANGE;

	// draw the frame interpoalte / extrapolate graph
	for ( a = 0 ; a < aw ; a++ ) {
		i = ( lagometer.frameCount - 1 - a ) & (LAG_SAMPLES - 1);
		v = lagometer.frameSamples[i];
		v *= vscale;
		if ( v > 0 ) {
			if ( color != 1 ) {
				color = 1;
				trap_R_SetColor( colorYellow );
			}
			if ( v > range ) {
				v = range;
			}
			trap_R_DrawStretchPic ( ax + aw - a, mid - v, 1, v, 0, 0, 0, 0, cgs.media.whiteShader );
		} else if ( v < 0 ) {
			if ( color != 2 ) {
				color = 2;
				trap_R_SetColor( colorBlue );
			}
			v = -v;
			if ( v > range ) {
				v = range;
			}
			trap_R_DrawStretchPic( ax + aw - a, mid, 1, v, 0, 0, 0, 0, cgs.media.whiteShader );
		}
	}

	// draw the snapshot latency / drop graph
	range = ah / 2;
	vscale = range / MAX_LAGOMETER_PING;

	for ( a = 0 ; a < aw ; a++ ) {
		i = ( lagometer.snapshotCount - 1 - a ) & (LAG_SAMPLES - 1);
		v = lagometer.snapshotSamples[i];
		if ( v > 0 ) {
            // Jaybird - antiwarp indicator
            if (lagometer.snapshotAntiwarp[i] > 0) {

                if (color != 6) {
                    color = 6;
                    trap_R_SetColor( colorAW );
                }

                float w = lagometer.snapshotAntiwarp[i] * vscale;

                if (w > range)
                    w = range;

                trap_R_DrawStretchPic( ax + aw - a, ay + ah - w - 2, 1, w, 0, 0, 0, 0, cgs.media.whiteShader );
            }

			if ( lagometer.snapshotFlags[i] & SNAPFLAG_RATE_DELAYED ) {
				if ( color != 5 ) {
					color = 5;	// YELLOW for rate delay
					trap_R_SetColor( colorYellow );
				}
			} else {
				if ( color != 3 ) {
					color = 3;
					trap_R_SetColor( colorGreen );
				}
			}
			v = v * vscale;
			if ( v > range ) {
				v = range;
			}
			trap_R_DrawStretchPic( ax + aw - a, ay + ah - v - 2, 1, v, 0, 0, 0, 0, cgs.media.whiteShader );
		} else if ( v < 0 ) {
			if ( color != 4 ) {
				color = 4;		// RED for dropped snapshots
				trap_R_SetColor( colorRed );
			}
			trap_R_DrawStretchPic( ax + aw - a, ay + ah - range - 2, 1, range, 0, 0, 0, 0, cgs.media.whiteShader );
		}
	}

	trap_R_SetColor( NULL );

	if ( cg_nopredict.integer ) {
		CG_Text_Paint_Ext(x + 2, y + 10, .16f, .16f, colorWhite, "snc", 0, 0, 0, &cgs.media.roundStatsFont);
	}

    // Keep graph and snapshots in one capture. A nested component flushes it.
    {
        const int avg = int(stats::snapshot.avg() + 0.5f);

        vec4_t* color;
        if (avg < int(cvars::sv_fps.ivalue * 0.50f))
            color = &colorRed;
        else if (avg < int(cvars::sv_fps.ivalue * 0.75f))
            color = &colorYellow;
        else
            color = &colorGreen;

        ostringstream oss;
        oss << avg;
        const string s = oss.str();

        if(meter.placement.legacyFrame){
            const float size=.19f*meter.scale;
            CG_Text_Paint_Centred_Ext(x+graph.w*.5f,y+graph.h*.2f,size,size,
                color==&colorGreen?colorWhite:*color,s.c_str(),0,0,0,&cgs.media.legacyHudFont);
            return;
        }
        const float textScale = .14f;
        const float textWidth = CG_Text_Width_Ext(s.c_str(), textScale, 0, &cgs.media.roundStatsFont);
        CG_Text_Paint_Ext(x + graph.w - textWidth - 2, y + 8, textScale, textScale, *color,
                          s.c_str(), 0, 0, 0, &cgs.media.roundStatsFont);
    }
}


void CG_DrawLivesLeft( void ) {
    XmodHud::ComponentScope hudScope("lives");
	const bool preview=XmodHud::IsSamplePass();
    if( !preview && cg_gameType.integer == GT_WOLF_LMS ) {
		return;
	}

    const int lives=preview?7:cg.snap->ps.persistant[PERS_RESPAWNS_LEFT];
    if( lives < 0 ) {
		return;
	}

    XmodHud::Rect frame;
    if (XmodHud::ActiveProfile().items[XmodHud::ActiveComponent()].placement.legacyFrame &&
        XmodHud::BeginComponentFrame("lives", frame)) {
        if (!preview && cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR) return;
        CG_DrawPic(frame.x, frame.y, frame.w, frame.h, cg.snap->ps.persistant[PERS_TEAM] == TEAM_ALLIES ?
                   cgs.media.hudAlliedHelmet : cgs.media.hudAxisHelmet);
        // Keep the number next to the helmet as Legacy does. It is not part
        // of the measured frame and should not shrink the helmet at 10 lives.
        CG_DrawField(int(frame.x + frame.w - 4), int(frame.y), 3,
                     lives, 14, 20, qtrue, qtrue);
        return;
    }
	CG_DrawPic( 4, 360, 48, 24, cg.snap->ps.persistant[PERS_TEAM] == TEAM_ALLIES ? cgs.media.hudAlliedHelmet : cgs.media.hudAxisHelmet );

	CG_DrawField( 44, 360, 3, lives, 14, 20, qtrue, qtrue );
}

/*
===============================================================================

CENTER PRINTING

===============================================================================
*/
#define CP_LINEWIDTH 56			// NERVE - SMF

/*
==============
Killing spree display functions
==============
*/
void CG_DrawKillSpreeMessages( void ) {
    XmodHud::ComponentScope hudScope("spree");
	int x, y;
	float *color;
	int num;
	char *kills;
	float scale;

	if ( !cg.ksPrintTime || !cg.ksNumber || !cg.ksPlayer || !cg.ksMessage ) {
		return;
	}

	if( cg.ksType != 1 && cg.ksType != 2 )
		return;

	color = CG_FadeColor( cg.ksPrintTime, 5000 );
	if ( !color ) {
		cg.ksPrintTime = 0;
		return;
	}

	if( cg.ksType == 1 )
		color[0] = color[2] = 0;
	else
		color[1] = color[2] = 0;

	trap_R_SetColor( color );

	// Set up coords
	x = 8;
	y = 230;

	kills = va( "%i", cg.ksNumber );
	scale = sin( (float)cg.time / 300.f ) * 5.f;
	while( *kills ) {
		num = *kills - '0';
		CG_DrawPic( x - (scale/2.f), y - (scale/2.f), 18 + scale, 24 + scale, cgs.media.numberShaders[num] );
        x += 18;
		kills++;
	}
	trap_R_SetColor( NULL );

	x += 4;
	y -= 2;

	color[0] = color[1] = color[2] = 1;
    if (cg_uiStyle.integer) {
        CG_DrawHudText(x, y, cg.ksMessage, .18f, color);
        CG_DrawHudText(x, y+TINYCHAR_HEIGHT, cg.ksPlayer, .18f, color);
    } else {
        CG_DrawStringExt(x, y, cg.ksMessage, color, qfalse, qtrue, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);
        CG_DrawStringExt(x, y+TINYCHAR_HEIGHT, cg.ksPlayer, color, qfalse, qtrue, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);
    }
}

void CG_KillSpreeMessages( const char *client, int kills, const char *message ) {
	int type = 1;

	if( kills < 0 ) {
		kills *= -1;
		type = 2;
	}

	cg.ksNumber = kills;
	Q_strncpyz( cg.ksPlayer, client, sizeof( cg.ksPlayer ) );
	cg.ksPrintTime = cg.time;
	cg.ksType = type;
	Q_strncpyz( cg.ksMessage, message, sizeof( cg.ksMessage ) );
}

/*
==============
CG_DrawKillNotifications
Custom kill/death notifications with fixed position and limboFont1
Position: Between crosshair and top edge of screen
==============
*/
#define KILL_NOTIFY_DURATION 3000
#define KILL_NOTIFY_Y_POS 70   // Y position - moved up ~50px from 120
#define KILL_NOTIFY_FONT_SCALE 0.176f  // 80% of 0.22f
#define KILL_NOTIFY_SPACING 15  // Vertical spacing (scaled down from 18)

void CG_DrawKillNotifications( void ) {
    XmodHud::ComponentScope hudScope("kill_notification");
	float *color;
	float w;
	float x, y;
	vec4_t textColor;

	if ( !cg_drawKillNotifications.integer ) {
		return;
	}

	// Draw kill notification (when you killed someone)
	if ( cg.killNotifyTime ) {
		color = CG_FadeColor( cg.killNotifyTime, KILL_NOTIFY_DURATION );
		if ( !color ) {
			cg.killNotifyTime = 0;
		} else {
			// Position - centered horizontally, at custom Y position
			y = KILL_NOTIFY_Y_POS;
			w = CG_Text_Width_Ext( cg.killNotifyText, KILL_NOTIFY_FONT_SCALE, 0, &cgs.media.limboFont1 );
			x = ( Ccg_WideX(SCREEN_WIDTH) - w ) / 2;

			// Slow fade: alpha ramps down over full duration
			float elapsed = (float)( cg.time - cg.killNotifyTime );
			float alpha = 1.0f - ( elapsed / (float)KILL_NOTIFY_DURATION );
			if ( alpha < 0.0f ) alpha = 0.0f;
			if ( alpha > 1.0f ) alpha = 1.0f;

			Vector4Copy( color, textColor );
			textColor[3] = alpha;

			// Draw using limboFont1 (same as spectatorNames)
			CG_Text_Paint_Ext( x, y, KILL_NOTIFY_FONT_SCALE, KILL_NOTIFY_FONT_SCALE, textColor, cg.killNotifyText, 0, 0, ITEM_TEXTSTYLE_SHADOWED, &cgs.media.limboFont1 );
		}
	}

	// Draw death notification (when you were killed)
	if ( cg.deathNotifyTime ) {
		color = CG_FadeColor( cg.deathNotifyTime, KILL_NOTIFY_DURATION );
		if ( !color ) {
			cg.deathNotifyTime = 0;
		} else {
			// Position - centered horizontally, below the kill notification
			y = KILL_NOTIFY_Y_POS + KILL_NOTIFY_SPACING;
			w = CG_Text_Width_Ext( cg.deathNotifyText, KILL_NOTIFY_FONT_SCALE, 0, &cgs.media.limboFont1 );
			x = ( Ccg_WideX(SCREEN_WIDTH) - w ) / 2;

			// Slow fade: alpha ramps down over full duration
			float elapsed = (float)( cg.time - cg.deathNotifyTime );
			float alpha = 1.0f - ( elapsed / (float)KILL_NOTIFY_DURATION );
			if ( alpha < 0.0f ) alpha = 0.0f;
			if ( alpha > 1.0f ) alpha = 1.0f;

			Vector4Copy( color, textColor );
			textColor[3] = alpha;

			// Draw using limboFont1 (same as spectatorNames)
			CG_Text_Paint_Ext( x, y, KILL_NOTIFY_FONT_SCALE, KILL_NOTIFY_FONT_SCALE, textColor, cg.deathNotifyText, 0, 0, ITEM_TEXTSTYLE_SHADOWED, &cgs.media.limboFont1 );
		}
	}

	// Draw assist notification (when you got a kill assist)
	if ( cg.assistNotifyTime ) {
		color = CG_FadeColor( cg.assistNotifyTime, KILL_NOTIFY_DURATION );
		if ( !color ) {
			cg.assistNotifyTime = 0;
		} else {
			// Position - centered horizontally, below the death notification
			y = KILL_NOTIFY_Y_POS + KILL_NOTIFY_SPACING * 2;
			w = CG_Text_Width_Ext( cg.assistNotifyText, KILL_NOTIFY_FONT_SCALE, 0, &cgs.media.limboFont1 );
			x = ( Ccg_WideX(SCREEN_WIDTH) - w ) / 2;

			// Slow fade: alpha ramps down over full duration
			float elapsed = (float)( cg.time - cg.assistNotifyTime );
			float alpha = 1.0f - ( elapsed / (float)KILL_NOTIFY_DURATION );
			if ( alpha < 0.0f ) alpha = 0.0f;
			if ( alpha > 1.0f ) alpha = 1.0f;

			Vector4Copy( color, textColor );
			textColor[3] = alpha;

			// Draw using limboFont1 (same as spectatorNames)
			CG_Text_Paint_Ext( x, y, KILL_NOTIFY_FONT_SCALE, KILL_NOTIFY_FONT_SCALE, textColor, cg.assistNotifyText, 0, 0, ITEM_TEXTSTYLE_SHADOWED, &cgs.media.limboFont1 );
		}
	}
}

/*
==============
CG_SetKillNotification
Set kill notification message when player kills someone
==============
*/
void CG_SetKillNotification( const char *victimName, qboolean isRevenge, bool knifePoison ) {
	Com_sprintf(cg.killNotifyText, sizeof(cg.killNotifyText), "%sYou killed %s^7%s",
	            isRevenge ? "^1Revenge^7: " : "", victimName,
	            knifePoison ? " with a poisoned throwing knife" : "");
	cg.killNotifyTime = cg.time;
	cg.killNotifyIsRevenge = isRevenge;
}

/*
==============
CG_SetDeathNotification
Set death notification message when player is killed
==============
*/
void CG_SetDeathNotification( const char *killerName, qboolean wasRevenged, int attackerHP, bool knifePoison ) {
	const char *hpColor;
	if ( attackerHP > 100 ) {
		hpColor = "^2";  // green
	} else if ( attackerHP > 20 ) {
		hpColor = "^3";  // yellow
	} else {
		hpColor = "^1";  // red
	}

	Com_sprintf(cg.deathNotifyText, sizeof(cg.deathNotifyText), "%s %s^7%s / %s%d^7HP left",
	            wasRevenged ? "^1Revenged^7 by" : "Killed by", killerName,
	            knifePoison ? "'s poisoned throwing knife" : "", hpColor, attackerHP);
	cg.deathNotifyTime = cg.time;
	cg.deathNotifyIsRevenged = wasRevenged;
}

/*
==============
CG_SetAssistNotification
Set assist notification message when player gets a kill assist
==============
*/
void CG_SetAssistNotification( const char *message ) {
	Q_strncpyz( cg.assistNotifyText, message, sizeof(cg.assistNotifyText) );
	cg.assistNotifyTime = cg.time;
}

// Keep the original text so a HUD switch or resize reflows a live banner.
void CG_BPrint(const char *str, int priority) {
    if (cg.bPrintTime && priority < cg.bPrintPriority) return;
    Q_strncpyz(cg.bPrint, str, sizeof(cg.bPrint));
    cg.bPrintPriority = priority;
    cg.bPrintTime = cg.time + (priority > 0 ? 2000 : 0);
}

static void DrawBanner(const char *message, vec4_t color) {
    XmodHud::ComponentScope scope("banner");
    XmodHud::Rect frame;
    const bool framed = XmodHud::BeginComponentFrame("banner", frame);
    const int slot = XmodHud::ActiveComponent();
    if (!framed) {
        // Native HUDs start without a saved frame. Anchor the whole box,
        // not the bounds of the current text, for stable editor hit testing.
        if (!XmodHud::InitialRect(slot, frame)) return;
        XmodHud::SetCaptureHint("banner", frame);
    }
    const auto &p = XmodHud::ActiveProfile().items[slot];
    auto *font = CG_HudBodyFont();
    const float baseScale = p.placement.legacyFrame ? .23f : .20f;
    const float scale = framed ? baseScale * p.scale : baseScale;
    hudLine_t lines[12];
    const int count = CG_WrapHudText(message, frame.w, scale, font, lines, 12);
    char text[MAX_STRING_CHARS] = {};
    for (int i = 0; i < count; ++i) {
        if (i) Q_strcat(text, sizeof(text), "\n");
        Q_strcat(text, sizeof(text), lines[i].text);
    }
    DrawFrameLines(frame, text, baseScale, color, font, false, framed);
}

extern vmCvar_t cg_bannerTime;
static void CG_DrawBCenterString() {
    if (!cg.bPrintTime) return;
    float *color = cg_bannerTime.integer > 0 ? CG_FadeColor(cg.bPrintTime, cg_bannerTime.integer) : nullptr;
    if (!color) {
        cg.bPrintTime = 0;
        cg.bPrintPriority = 0;
        return;
    }
    DrawBanner(cg.bPrint, color);
}

/*
==============
CG_CenterPrint

Called for important messages that should stay in the center of the screen
for a few moments
==============
*/

void CG_CenterPrint( const char *str, int y, int charWidth ) {
	char	*s;
	int		i, len;						// NERVE - SMF
	qboolean neednewline = qfalse;		// NERVE - SMF
	int priority = 0;

	// NERVE - SMF - don't draw if this print message is less important
	if ( cg.centerPrintTime && priority < cg.centerPrintPriority )
		return;

	Q_strncpyz( cg.centerPrint, str, sizeof(cg.centerPrint) );
	cg.centerPrintPriority = priority;	// NERVE - SMF

	// NERVE - SMF - turn spaces into newlines, if we've run over the linewidth
	len = strlen( cg.centerPrint );
	for ( i = 0; i < len; i++ ) {

		// NOTE: subtract a few chars here so long words still get displayed properly
		if ( i % ( CP_LINEWIDTH - 20 ) == 0 && i > 0 )
			neednewline = qtrue;
		if ( cg.centerPrint[i] == ' ' && neednewline ) {
			cg.centerPrint[i] = '\n';
			neednewline = qfalse;
		}
	}
	// -NERVE - SMF

	cg.centerPrintTime = cg.time;
	cg.centerPrintY = y;
	cg.centerPrintCharWidth = charWidth;

	// count the number of lines for centering
	cg.centerPrintLines = 1;
	s = cg.centerPrint;
	while( *s ) {
		if (*s == '\n')
			cg.centerPrintLines++;
		s++;
	}
}

// NERVE - SMF
/*
==============
CG_PriorityCenterPrint

Called for important messages that should stay in the center of the screen
for a few moments
==============
*/
void CG_PriorityCenterPrint( const char *str, int y, int charWidth, int priority ) {
	char	*s;
	int		i, len;						// NERVE - SMF
	qboolean neednewline = qfalse;		// NERVE - SMF

	// NERVE - SMF - don't draw if this print message is less important
	if( cg.centerPrintTime && priority < cg.centerPrintPriority )
		return;

	Q_strncpyz( cg.centerPrint, str, sizeof(cg.centerPrint) );
	cg.centerPrintPriority = priority;	// NERVE - SMF

	// NERVE - SMF - turn spaces into newlines, if we've run over the linewidth
	len = strlen( cg.centerPrint );
	for ( i = 0; i < len; i++ ) {

		// NOTE: subtract a few chars here so long words still get displayed properly
		if ( i % ( CP_LINEWIDTH - 20 ) == 0 && i > 0 )
			neednewline = qtrue;
		if ( cg.centerPrint[i] == ' ' && neednewline ) {
			cg.centerPrint[i] = '\n';
			neednewline = qfalse;
		}
	}
	// -NERVE - SMF

	cg.centerPrintTime = cg.time + 2000;
	cg.centerPrintY = y;
	cg.centerPrintCharWidth = charWidth;

	// count the number of lines for centering
	cg.centerPrintLines = 1;
	s = cg.centerPrint;
	while( *s ) {
		if (*s == '\n')
			cg.centerPrintLines++;
		s++;
	}
}
// -NERVE - SMF

/*
===================
CG_DrawCenterString
===================
*/
static void CG_DrawCenterString( void ) {
    XmodHud::ComponentScope hudScope("center");
	char	*start;
	int		l;
	int		x, y, w;
	float	*color;

	if ( !cg.centerPrintTime ) {
		return;
	}

	color = CG_FadeColor( cg.centerPrintTime, int( 1000 * cg_centertime.value ));
	if ( !color ) {
		cg.centerPrintTime = 0;
		cg.centerPrintPriority = 0;
		return;
	}

    if(DrawFrameText("center",cg.centerPrint,.22f,color))return;
	trap_R_SetColor( color );

	start = cg.centerPrint;

	y = cg.centerPrintY - cg.centerPrintLines * BIGCHAR_HEIGHT / 2;

	while ( 1 ) {
		char linebuffer[1024];

		for ( l = 0; l < CP_LINEWIDTH; l++ ) {			// NERVE - SMF - added CP_LINEWIDTH
			if ( !start[l] || start[l] == '\n' ) {
				break;
			}
			linebuffer[l] = start[l];
		}
		linebuffer[l] = 0;

		w = cg.centerPrintCharWidth * CG_DrawStrlen( linebuffer );

		x = ( Ccg_WideX(SCREEN_WIDTH) - w ) / 2;

		if (cg_uiStyle.integer)
            CG_DrawHudText(Ccg_WideX(SCREEN_WIDTH)*.5f, y, linebuffer,
                           Com_Clamp(.18f, .32f, cg.centerPrintCharWidth*.025f), color, qfalse, true);
        else
            CG_DrawStringExt( x, y, linebuffer, color, qfalse, qtrue, cg.centerPrintCharWidth, (int)(cg.centerPrintCharWidth * 1.5), 0 );

		y += int(cg.centerPrintCharWidth * 1.5);

		while ( *start && ( *start != '\n' ) ) {
			start++;
		}
		if ( !*start ) {
			break;
		}
		start++;
	}

	trap_R_SetColor( NULL );
}

/*
===================
CG_DrawArtilleryHint
===================
*/
static constexpr char artilleryText[] = "friendly artillery area";
static constexpr int artilleryIcon = 32;
static constexpr int artilleryBottom = SCREEN_HEIGHT * 4 / 5;
static constexpr float artilleryScale = .18f;

// Before the first sample or event, hit testing needs the same icon, glyph
// and one-unit shadow bounds that the renderer records for the whole hint.
rectDef_t CG_ArtilleryHintBounds(bool legacyFrame) {
    const float mid = Ccg_WideX(SCREEN_WIDTH) * .5f;
    const float top = artilleryBottom - artilleryIcon;
    if (!cg_uiStyle.integer) {
        const int width = CG_DrawStrlen(artilleryText) * TINYCHAR_WIDTH;
        return {mid - width * .5f - 1.f, top, width + 2.f, artilleryIcon + 2.f + TINYCHAR_HEIGHT + 1.f};
    }

    auto *font = legacyFrame ? &cgs.media.legacyHudMono : &cgs.media.popupFont;
    const float factor = XmodHud::DisplayScale().font;
    const float sx = CG_HudTextScaleX(artilleryScale) * factor;
    // The editor can request these bounds outside the active component.
    const float textUnit = 1.f / XmodHud::TextFactor();
    float x = mid - CG_Text_Width_Ext(artilleryText, sx * textUnit, 0, font) * .5f;
    const float baseline = artilleryBottom + 2.f + CG_Text_Height_Ext("Hg", artilleryScale * factor * textUnit, 0, font);
    float left = mid - artilleryIcon * .5f, right = left + artilleryIcon;
    float bottom = artilleryBottom;
    for (const char *s = artilleryText; *s; ++s) {
        const auto &g = font->glyphs[(unsigned char)*s];
        const float gx = x + g.pitch * sx * font->glyphScale;
        left = min(left, gx);
        right = max(right, gx + g.imageWidth * sx * font->glyphScale + 1.f);
        bottom = max(bottom, baseline + (g.imageHeight - g.top) * artilleryScale * factor * font->glyphScale + 1.f);
        x += g.xSkip * sx * font->glyphScale;
    }
    // Include the shadow without letting asymmetric glyphs shift the icon.
    const float half = max(mid - left, right - mid);
    return {mid - half, top, 2.f * half, bottom - top};
}

static void CG_DrawArtilleryHint() {
    if (!XmodHud::IsSamplePass() &&
        (!cg_artilleryHints.integer || !cg.artilleryHintTime || cg.time - cg.artilleryHintTime > 3000)) return;

    XmodHud::ComponentScope hudScope("artillery_hint");
    const auto &item = XmodHud::ActiveProfile().items[XmodHud::FindComponent("artillery_hint")];
    const auto bounds = CG_ArtilleryHintBounds(item.placement.legacyFrame);
    XmodHud::SetCaptureHint("artillery_hint", {bounds.x, bounds.y, bounds.w, bounds.h});
    vec4_t hintColor = {1.f, 1.f, 0.f, .7f};
    const float mid = Ccg_WideX(SCREEN_WIDTH) * .5f;
    trap_R_SetColor(hintColor);
    CG_DrawPic(mid - artilleryIcon * .5f, artilleryBottom - artilleryIcon,
               artilleryIcon, artilleryIcon, cgs.media.artilleryHintShader);
    if (cg_uiStyle.integer) {
        CG_DrawHudText(mid, artilleryBottom + 2, artilleryText, artilleryScale, hintColor, qfalse, true);
    } else {
        const int x = int(mid - CG_DrawStrlen(artilleryText) * TINYCHAR_WIDTH * .5f);
        CG_DrawStringExt(x, artilleryBottom + 2, artilleryText, hintColor, qfalse, qtrue,
                         TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);
    }
    trap_R_SetColor(NULL);
}



/*
================================================================================

CROSSHAIRS

================================================================================
*/

/*
==============
CG_DrawWeapReticle
==============
*/
static void CG_DrawWeapReticle(void) {
	vec4_t	color = {0, 0, 0, 1};
	qboolean fg, garand, k43;

	// DHM - Nerve :: So that we will draw reticle
	if ( (cg.snap->ps.pm_flags & PMF_FOLLOW) || cg.demoPlayback ) {
		garand = (qboolean)(cg.snap->ps.weapon == WP_GARAND_SCOPE);
		k43 = (qboolean)(cg.snap->ps.weapon == WP_K43_SCOPE);
		fg = (qboolean)(cg.snap->ps.weapon == WP_FG42SCOPE);
	} else {
		fg = (qboolean)(cg.weaponSelect == WP_FG42SCOPE);
		garand = (qboolean)(cg.weaponSelect == WP_GARAND_SCOPE);
		k43 = (qboolean)(cg.weaponSelect == WP_K43_SCOPE);
	}

	if(fg) {
		// ETLegacy widescreen scope: 80 is the 4:3 side margin (480/2 = 240, (640-480)/2 = 80)
		// wideXoffset adds extra for widescreen. 560 = SCREEN_WIDTH - 80.
		float sideMargin = 80 + cgs.wideXoffset;
		float rightEdge = (SCREEN_WIDTH - 80) + cgs.wideXoffset;

		// sides
		CG_FillRect (0, 0, sideMargin, 480, color);
		CG_FillRect (rightEdge, 0, sideMargin, 480, color);

		// center
		if(cgs.media.reticleShaderSimple)
			CG_DrawPic( sideMargin, 0, 480, 480, cgs.media.reticleShaderSimple );

/*		if(cgs.media.reticleShaderSimpleQ) {
			trap_R_DrawStretchPic( x,	0, w, h, 0, 0, 1, 1, cgs.media.reticleShaderSimpleQ );	// tl
			trap_R_DrawStretchPic( x+w, 0, w, h, 1, 0, 0, 1, cgs.media.reticleShaderSimpleQ );	// tr
			trap_R_DrawStretchPic( x,	h, w, h, 0, 1, 1, 0, cgs.media.reticleShaderSimpleQ );	// bl
			trap_R_DrawStretchPic( x+w, h, w, h, 1, 1, 0, 0, cgs.media.reticleShaderSimpleQ );	// br
		}*/

		// hairs
		// 84
		// 234
		// 407
		CG_FillRect (sideMargin + 4, SCREEN_HEIGHT/2 - 1, 150, 3, color);	// left
		CG_FillRect (sideMargin + 4 + 150, SCREEN_HEIGHT/2, 173, 1, color);	// horiz center
		CG_FillRect (rightEdge - 3 - 150, SCREEN_HEIGHT/2 - 1, 150, 3, color);	// right

		CG_FillRect (320 + cgs.wideXoffset - 1, 2,   3, 151, color);	// top center top
		CG_FillRect (320 + cgs.wideXoffset, 153, 1, 114, color);	// top center bot

		CG_FillRect (320 + cgs.wideXoffset, 241, 1, 87, color);	// bot center top
		CG_FillRect (320 + cgs.wideXoffset - 1, 327, 3, 151, color);	// bot center bot
	} else if(garand || k43) {
		// ETLegacy widescreen scope
		float sideMargin = 80 + cgs.wideXoffset;
		float rightEdge = (SCREEN_WIDTH - 80) + cgs.wideXoffset;

		// sides
		CG_FillRect (0, 0, sideMargin, 480, color);
		CG_FillRect (rightEdge, 0, sideMargin, 480, color);

		// center
		if(cgs.media.reticleShaderSimple)
			CG_DrawPic( sideMargin, 0, 480, 480, cgs.media.reticleShaderSimple );

		// hairs
		CG_FillRect (sideMargin + 4, SCREEN_HEIGHT/2 - 1, 177, 2, color);	// left
		CG_FillRect (320 + cgs.wideXoffset, SCREEN_HEIGHT/2 + 2, 1, 58, color);	// center top
		CG_FillRect (320 + cgs.wideXoffset - 1, SCREEN_HEIGHT/2 + 60, 2, 178, color);	// center bot
		CG_FillRect (rightEdge - 3 - 177, SCREEN_HEIGHT/2 - 1, 177, 2, color);	// right
	/*
	} else if (k43) {
		// sides
		CG_FillRect (0, 0, 80, 480, color);
		CG_FillRect (560, 0, 80, 480, color);

		// center
		if(cgs.media.reticleShaderSimple)
			CG_DrawPic( 80, 0, 480, 480, cgs.media.reticleShaderSimple );

		// hairs
		CG_FillRect (84, 239, 177, 2, color);	// left
		CG_FillRect (320, 242, 1, 58, color);	// center top
		CG_FillRect (319, 300, 2, 178, color);	// center bot
		CG_FillRect (380, 239, 177, 2, color);	// right
	*/
	}
}

/*
==============
CG_DrawMortarReticle
==============
*/
static void CG_DrawMortarReticle( void ) {
	vec4_t	color = { 1.f, 1.f, 1.f, .5f };
	vec4_t	color_back = { 0.f, 0.f, 0.f, .25f };
	vec4_t	color_extends = { .77f, .73f, .1f, 1.f };
	vec4_t	color_lastfire = { .77f, .1f, .1f, 1.f };
	//vec4_t	color_firerequest = { .23f, 1.f, .23f, 1.f };
	vec4_t	color_firerequest = { 1.f, 1.f, 1.f, 1.f };
	float	offset, localOffset;
	int		i, min, majorOffset, val, printval, fadeTime;
	char	*s;
	float	angle, angleMin, angleMax;
	qboolean hasRightTarget, hasLeftTarget;

	// Background
	CG_FillRect( cgs.wideXoffset + 136, 236, 154, 38, color_back );
	CG_FillRect( cgs.wideXoffset + 290, 160, 60, 208, color_back );
	CG_FillRect( cgs.wideXoffset + 350, 236, 154, 38, color_back );

	// Horizontal bar

	// bottom
	CG_FillRect( cgs.wideXoffset + 140, 264, 150, 1, color);	// left
	CG_FillRect( cgs.wideXoffset + 350, 264, 150, 1, color);	// right

	// 10 units - 5 degrees
	// total of 360 units
	// nothing displayed between 150 and 210 units
	// 360 / 10 = 36 bits, means 36 * 5 = 180 degrees
	// that means left is cg.predictedPlayerState.viewangles[YAW] - .5f * 180
	angle = 360 - AngleNormalize360(cg.predictedPlayerState.viewangles[YAW] - 90.f);

	offset = (5.f / 65536) * ((int)(angle * (65536 / 5.f)) & 65535);
	min = (int)(AngleNormalize360(angle - .5f * 180) / 15.f) * 15;
	majorOffset = ((int)AngleNormalize360(angle - .5f * 180) % 15) / 5;

	for( val = i = 0; i < 36; i++ ) {
		localOffset = i * 10.f + (offset * 2.f);

		if( localOffset >= 150 && localOffset <= 210 ) {
			if( i % 3 == majorOffset)
				val++;
			continue;
		}

		if( i % 3 == majorOffset) {
			printval = min - val * 15 + 180;
			
			// rain - old tertiary abuse was nasty and had undefined result
			if (printval < 0)
				printval += 360;
			else if (printval >= 360)
				printval -= 360;

			s = va( "%i", printval );
			//CG_Text_Paint_Ext( 140 + localOffset - .5f * CG_Text_Width_Ext( s, .15f, 0, &cgs.media.limboFont1 ), 244, .15f, .15f, color, s, 0, 0, 0, &cgs.media.limboFont1 );
			//CG_FillRect( 140 + localOffset, 248, 1, 16, color);
			CG_Text_Paint_Ext( cgs.wideXoffset + 500 - localOffset - .5f * CG_Text_Width_Ext( s, .15f, 0, &cgs.media.limboFont1 ), 244, .15f, .15f, color, s, 0, 0, 0, &cgs.media.limboFont1 );
			CG_FillRect( cgs.wideXoffset + 500 - localOffset, 248, 1, 16, color);
			val++;
		} else {
			//CG_FillRect( 140 + localOffset, 256, 1, 8, color);
			CG_FillRect( cgs.wideXoffset + 500 - localOffset, 256, 1, 8, color);			
		}
	}

	// the extremes
	// 30 degrees plus a 15 degree border
	angleMin = AngleNormalize360(360 - (cg.pmext.mountedWeaponAngles[YAW] - 90.f) - (30.f + 15.f));
	angleMax = AngleNormalize360(360 - (cg.pmext.mountedWeaponAngles[YAW] - 90.f) + (30.f + 15.f));

	// right
	localOffset = (AngleNormalize360(angle - angleMin) / 5.f ) * 10.f;
	//CG_FillRect( 320 + localOffset, 252, 2, 18, color_extends);
	CG_FillRect( cgs.wideXoffset + 320 - localOffset, 252, 2, 18, color_extends);

	// left
	localOffset = (AngleNormalize360(angleMax - angle) / 5.f ) * 10.f;
	//CG_FillRect( 320 - localOffset, 252, 2, 18, color_extends);
	CG_FillRect( cgs.wideXoffset + 320 + localOffset, 252, 2, 18, color_extends);

	// last fire pos
	fadeTime = 0;
	if( cg.lastFiredWeapon == WP_MORTAR_SET && cg.mortarImpactTime >= -1 ) {
		fadeTime = cg.time - (cg.predictedPlayerEntity.muzzleFlashTime + 5000);

		if( fadeTime < 3000 ) {
			float lastfireAngle;

			if( fadeTime > 0 ) {
				color_lastfire[3] = 1.f - (fadeTime/3000.f);
			}

			lastfireAngle = AngleNormalize360(360 - (cg.mortarFireAngles[YAW] - 90.f));

			localOffset = ( ( AngleSubtract( angle, lastfireAngle ) ) / 5.f ) * 10.f;
			//CG_FillRect( 320 + localOffset, 252, 2, 18, color_lastfire);
			CG_FillRect( cgs.wideXoffset + 320 - localOffset, 252, 2, 18, color_lastfire);
		}
	}

	// mortar attack requests
	hasRightTarget = hasLeftTarget = qfalse;
	for( i = 0; i < MAX_CLIENTS; i++ ) {
		int requestFadeTime = cg.time - (cg.artilleryRequestTime[i] + 25000);

		if( requestFadeTime < 5000 ) {
			vec3_t dir;
			float yaw;
			float attackRequestAngle;

			VectorSubtract( cg.artilleryRequestPos[i], cg.predictedPlayerEntity.lerpOrigin, dir );

			// ripped this out of vectoangles
			if( dir[1] == 0 && dir[0] == 0 ) {
				yaw = 0;
			} else {
				if( dir[0] ) {
					yaw = ( atan2 ( dir[1], dir[0] ) * 180 / M_PI );
				}
				else if ( dir[1] > 0 ) {
					yaw = 90;
				}
				else {
					yaw = 270;
				}
				if ( yaw < 0 ) {
					yaw += 360;
				}
			}

			if( requestFadeTime > 0 ) {
				color_firerequest[3] = 1.f - (requestFadeTime/5000.f);
			}

			attackRequestAngle = AngleNormalize360(360 - (yaw - 90.f));

			yaw = AngleSubtract( attackRequestAngle, angleMin );

			if( yaw < 0 ) {
				if( !hasLeftTarget ) {
					//CG_FillRect( 136 + 2, 236 + 38 - 6, 4, 4, color_firerequest );

					trap_R_SetColor( color_firerequest );
					CG_DrawPic( cgs.wideXoffset + 136 + 2, 236 + 38 - 10 + 1, 8, 8, cgs.media.ccMortarTargetArrow );
					trap_R_SetColor( NULL );

					hasLeftTarget = qtrue;
				}
			} else if( yaw > 90 ) {
				if( !hasRightTarget ) {
					//CG_FillRect( 350 + 154 - 6, 236 + 38 - 6, 4, 4, color_firerequest );

					trap_R_SetColor( color_firerequest );
					CG_DrawPic( cgs.wideXoffset + 350 + 154 - 10, 236 + 38 - 10 + 1, -8, 8, cgs.media.ccMortarTargetArrow );
					trap_R_SetColor( NULL );

					hasRightTarget = qtrue;
				}
			} else {
				localOffset = ( ( AngleSubtract( angle, attackRequestAngle ) ) / 5.f ) * 10.f;
				//CG_FillRect( 320 + localOffset - 3, 264 - 3, 6, 6, color_firerequest );

				trap_R_SetColor( color_firerequest );
 				//CG_DrawPic( 320 + localOffset - 8, 264 - 8, 16, 16, cgs.media.ccMortarTarget );
				CG_DrawPic( cgs.wideXoffset + 320 - localOffset - 8, 264 - 8, 16, 16, cgs.media.ccMortarTarget );
				trap_R_SetColor( NULL );
			}
		}
	}

 	/*s = va( "%.2f (%i / %i)",AngleNormalize360(angle - .5f * 180), majorOffset, min );
	CG_Text_Paint( 140, 224, .25f, color, s, 0, 0, 0 );
	s = va( "%.2f",AngleNormalize360(angle) );
	CG_Text_Paint( 320 - .5f * CG_Text_Width( s, .25f, 0), 224, .25f, color, s, 0, 0, 0 );
	s = va( "%.2f", AngleNormalize360(angle + .5f * 180) );
	CG_Text_Paint( 500 - CG_Text_Width( s, .25f, 0 ), 224, .25f, color, s, 0, 0, 0 );*/

	// Vertical bar

	// sides
	CG_FillRect( cgs.wideXoffset + 295, 164, 1, 200, color);	// left
	CG_FillRect( cgs.wideXoffset + 345, 164, 1, 200, color);	// right

	// 10 units - 2.5 degrees
	// total of 200 units
	// 200 / 10 = 20 bits, means 20 * 2.5 = 50 degrees
	// that means left is cg.predictedPlayerState.viewangles[PITCH] - .5f * 50
	angle = AngleNormalize180(360 - (cg.predictedPlayerState.viewangles[PITCH] - 60));

	offset = (2.5f / 65536) * ((int)(angle * (65536 / 2.5f)) & 65535);
	min = int(floor((angle + .5f * 50) / 10.f) * 10);
	majorOffset = ((int)((angle + .5f * 50) * 10.f) % 100) / 25;

	for( val = i = 0; i < 20; i++ ) {
		localOffset = i * 10.f + (offset * 4.f);

		/*if( localOffset >= 150 && localOffset <= 210 ) {
			if( i % 3 == majorOffset)
				val++;
			continue;
		}*/

		if( i % 4 == majorOffset ) {
			printval = min - val * 10;
			
			// rain - old tertiary abuse was nasty and had undefined result
			if (printval <= -180)
				printval += 360;
			else if (printval >= 180)
				printval -= 180;

			s = va( "%i", printval );
			CG_Text_Paint_Ext( cgs.wideXoffset + 320 - .5f * CG_Text_Width_Ext( s, .15f, 0, &cgs.media.limboFont1 ), 164 + localOffset + .5f * CG_Text_Height_Ext( s, .15f, 0, &cgs.media.limboFont1 ), .15f, .15f, color, s, 0, 0, 0, &cgs.media.limboFont1 );
			CG_FillRect( cgs.wideXoffset + 295 + 1, 164 + localOffset, 12, 1, color);
			CG_FillRect( cgs.wideXoffset + 345 - 12, 164 + localOffset, 12, 1, color);
			val++;
		} else {
			CG_FillRect( cgs.wideXoffset + 295 + 1, 164 + localOffset, 8, 1, color);
			CG_FillRect( cgs.wideXoffset + 345 - 8, 164 + localOffset, 8, 1, color);
		}
	}

	// the extremes
	// 30 degrees up
	// 20 degrees down
	angleMin = AngleNormalize180(360 - (cg.pmext.mountedWeaponAngles[PITCH] - 60)) - 20.f;
	angleMax = AngleNormalize180(360 - (cg.pmext.mountedWeaponAngles[PITCH] - 60)) + 30.f;

	// top
	localOffset = angleMax - angle;
	if( localOffset < 0 )
		localOffset = 0;
	localOffset = (AngleNormalize360(localOffset) / 2.5f ) * 10.f;
	if( localOffset < 100 ) {
		CG_FillRect( cgs.wideXoffset + 295 - 2, 264 - localOffset, 6, 2, color_extends);
		CG_FillRect( cgs.wideXoffset + 345 - 4 + 1, 264 - localOffset, 6, 2, color_extends);
	}

	// bottom
	localOffset = angle - angleMin;
	if( localOffset < 0 )
		localOffset = 0;
	localOffset = (AngleNormalize360(localOffset) / 2.5f ) * 10.f;
	if( localOffset < 100 ) {
		CG_FillRect( cgs.wideXoffset + 295 - 2, 264 + localOffset, 6, 2, color_extends);
		CG_FillRect( cgs.wideXoffset + 345 - 4 + 1, 264 + localOffset, 6, 2, color_extends);
	}

	// last fire pos
	if( cg.lastFiredWeapon == WP_MORTAR_SET && cg.mortarImpactTime >= -1 ) {
		if( fadeTime < 3000 ) {
			float lastfireAngle;

			lastfireAngle = AngleNormalize180(360 - (cg.mortarFireAngles[PITCH] - 60));

			if( lastfireAngle > angle ) {
				localOffset = lastfireAngle - angle;
				if( localOffset < 0 )
					localOffset = 0;
				localOffset = (AngleNormalize360(localOffset) / 2.5f ) * 10.f;
				if( localOffset < 100 ) {
					CG_FillRect( cgs.wideXoffset + 295 - 2, 264 - localOffset, 6, 2, color_lastfire);
					CG_FillRect( cgs.wideXoffset + 345 - 4 + 1, 264 - localOffset, 6, 2, color_lastfire);
				}
			} else {
				localOffset = angle - lastfireAngle;
				if( localOffset < 0 )
					localOffset = 0;
				localOffset = (AngleNormalize360(localOffset) / 2.5f ) * 10.f;
				if( localOffset < 100 ) {
					CG_FillRect( cgs.wideXoffset + 295 - 2, 264 + localOffset, 6, 2, color_lastfire);
					CG_FillRect( cgs.wideXoffset + 345 - 4 + 1, 264 + localOffset, 6, 2, color_lastfire);
				}
			}
		}
	}
 
	/*s = va( "%.2f (%i / %i)", angle + .5f * 50, majorOffset, min );
	CG_Text_Paint( 348, 164, .25f, color, s, 0, 0, 0 );
	s = va( "%.2f",angle );
	CG_Text_Paint( 348, 264, .25f, color, s, 0, 0, 0 );
	s = va( "%.2f", angle - .5f * 50 );
	CG_Text_Paint( 348, 364, .25f, color, s, 0, 0, 0 );*/
}

/*
==============
CG_DrawBinocReticle
==============
*/
static void CG_DrawBinocReticle(void) {
	// an alternative.  This gives nice sharp lines at the expense of a few extra polys
	vec4_t	color;
	color[0] = color[1] = color[2] = 0;
	color[3] = 1;

	if(cgs.media.binocShaderSimple)
		CG_DrawPic( 0, 0, Ccg_WideX(SCREEN_WIDTH), SCREEN_HEIGHT, cgs.media.binocShaderSimple );

	CG_FillRect (cgs.wideXoffset + 146, 239, 348, 1, color);

	CG_FillRect (cgs.wideXoffset + 188, 234, 1, 13, color);	// ll
	CG_FillRect (cgs.wideXoffset + 234, 226, 1, 29, color);	// l
	CG_FillRect (cgs.wideXoffset + 274, 234, 1, 13, color);	// lr
	CG_FillRect (cgs.wideXoffset + 320, 213, 1, 55, color);	// center
	CG_FillRect (cgs.wideXoffset + 360, 234, 1, 13, color);	// rl
	CG_FillRect (cgs.wideXoffset + 406, 226, 1, 29, color);	// r
	CG_FillRect (cgs.wideXoffset + 452, 234, 1, 13, color);	// rr
}

void CG_FinishWeaponChange(int lastweap, int newweap); // JPW NERVE


/*
=================
CG_DrawCrosshair
=================
*/
static void CG_DrawCrosshair(void) {
    // Scope, binocular and mortar reticles are independent of the regular crosshair.
	float		w, h;
	qhandle_t	hShader;
	float		f;
	float		x, y;
	int			weapnum;		// DHM - Nerve

	if ( cg.renderingThirdPerson ) {
		return;
	}

	// using binoculars
	if(cg.zoomedBinoc) {
		CG_DrawBinocReticle();
		return;
	}

	// DHM - Nerve :: show reticle in limbo and spectator
	if ( (cg.snap->ps.pm_flags & PMF_FOLLOW) || cg.demoPlayback )
		weapnum = cg.snap->ps.weapon;
	else
		weapnum = cg.weaponSelect;


	switch(weapnum) {

		// weapons that get no reticle
		case WP_NONE:	// no weapon, no crosshair
			if(cg.zoomedBinoc)
				CG_DrawBinocReticle();

			if ( cg.snap->ps.persistant[PERS_TEAM] != TEAM_SPECTATOR )
				return;
			break;

		// special reticle for weapon
		case WP_FG42SCOPE:
		case WP_GARAND_SCOPE:
		case WP_K43_SCOPE:
			if(!BG_PlayerMounted(cg.snap->ps.eFlags)) {
				// JPW NERVE -- don't let players run with rifles -- speed 80 == crouch, 128 == walk, 256 == run
					if (VectorLengthSquared(cg.snap->ps.velocity) > SQR(127)) {
						if( cg.snap->ps.weapon == WP_FG42SCOPE ) {
							CG_FinishWeaponChange( WP_FG42SCOPE, WP_FG42 );
						}
						if( cg.snap->ps.weapon == WP_GARAND_SCOPE ) {
							CG_FinishWeaponChange( WP_GARAND_SCOPE, WP_GARAND );
						}
						if( cg.snap->ps.weapon == WP_K43_SCOPE ) {
							CG_FinishWeaponChange( WP_K43_SCOPE, WP_K43 );
						}
					}
				
				// OSP
				if(cg.mvTotalClients < 1 || cg.snap->ps.stats[STAT_HEALTH] > 0)
					CG_DrawWeapReticle();

				return;
			}
			break;
		default:
			break;
	}

	if( cg.predictedPlayerState.eFlags & EF_PRONE_MOVING ) {
		return;
	}

	// FIXME: spectators/chasing?
	if( cg.predictedPlayerState.weapon == WP_MORTAR_SET && cg.predictedPlayerState.weaponstate != WEAPON_RAISING ) {
		CG_DrawMortarReticle();
		return;
	}

	if ( cg_drawCrosshair.integer < 0 )	//----(SA)	moved down so it doesn't keep the scoped weaps from drawing reticles
		return;

    XmodHud::ComponentScope hudScope("crosshair");
	// no crosshair while leaning (unless SBW_FIRE_LEAN is enabled)
	if( cg.snap->ps.leanf && !(cvars::bg_weapons.ivalue & SBW_FIRE_LEAN) ) {
		return;
	}

	// TAT 1/10/2003 - Don't draw crosshair if have exit hintcursor
	if (cg.snap->ps.serverCursorHint >= HINT_EXIT && cg.snap->ps.serverCursorHint <= HINT_NOEXIT )
		return;

	// set color based on health
	const int crossFlags=WidgetStyle("crosshair", XmodHud::StyleDefault("crosshair"));
    if(crossFlags&4){
		vec4_t		hcolor;

		CG_ColorForHealth( hcolor );
		trap_R_SetColor( hcolor );
	} else {
		trap_R_SetColor(cg.xhairColor);
	}

	w = h = cg_crosshairSize.value;

	// RF, crosshair size represents aim spread
	f = (float)((!(crossFlags&1)) ? 0 : cg.snap->ps.aimSpreadScale / 255.0);
	w *= ( 1 + f*2.0 ) * BG_WeaponScriptStanceSpread(&cg.snap->ps);
	h *= ( 1 + f*2.0 ) * BG_WeaponScriptStanceSpread(&cg.snap->ps);
	
	x = cg_crosshairX.integer;
	y = cg_crosshairY.integer;
	CG_AdjustFrom640( &x, &y, &w, &h );

	hShader = cgs.media.crosshairShader[ cg_drawCrosshair.integer % NUM_CROSSHAIRS ];

	if (!(crossFlags & 16)) {
		trap_R_DrawStretchPic( x + 0.5 * (cg.refdef_current->width - w), y + 0.5 * (cg.refdef_current->height - h), w, h, 0, 0, 1, 1, hShader );
	}

	if ( !(crossFlags & 32) && cg.crosshairShaderAlt[ cg_drawCrosshair.integer % NUM_CROSSHAIRS ] ) {
        w=h=cg_crosshairSize.value*((crossFlags&2)?1.f+2.f*cg.snap->ps.aimSpreadScale/255.f:1.f);
		x = cg_crosshairX.integer;
		y = cg_crosshairY.integer;
		CG_AdjustFrom640( &x, &y, &w, &h );

		if(crossFlags&8){
            vec4_t hp;CG_ColorForHealth(hp);trap_R_SetColor(hp);
        }else{
			trap_R_SetColor(cg.xhairColorAlt);
		}

		trap_R_DrawStretchPic( x + 0.5 * (cg.refdef_current->width - w), y + 0.5 * (cg.refdef_current->height - h), w, h, 0, 0, 1, 1, cg.crosshairShaderAlt[ cg_drawCrosshair.integer % NUM_CROSSHAIRS ] );
	}
	trap_R_SetColor(NULL);
}

static void CG_DrawNoShootIcon( void ) {
    XmodHud::ComponentScope hudScope("no_shoot");
	float x, y, w, h;
	float *color;

	if( cg.predictedPlayerState.eFlags & EF_PRONE && cg.snap->ps.weapon == WP_PANZERFAUST ) {
		trap_R_SetColor( colorRed );
	} else if ( cgs.gametype == GT_WOLF_DM ) {
		return;
	} else if ( cg.crosshairClientNoShoot 
				// xkan, 1/6/2003 - don't shoot friend or civilian
				|| cg.snap->ps.serverCursorHint == HINT_PLYR_NEUTRAL
				|| cg.snap->ps.serverCursorHint == HINT_PLYR_FRIEND) {
		color = CG_FadeColor( cg.crosshairClientTime, 1000 );

		if ( !color ) {
			trap_R_SetColor( NULL );
			return;
		} else {
			trap_R_SetColor( color );
		}
	} else {
		return;
	}

	w = h = 48.f;

	x = cg_crosshairX.integer + 1;
	y = cg_crosshairY.integer + 1;
	CG_AdjustFrom640( &x, &y, &w, &h );

	// FIXME precache
	trap_R_DrawStretchPic( x + 0.5 * (cg.refdef_current->width - w), y + 0.5 * (cg.refdef_current->height - h), w, h, 0, 0, 1, 1, cgs.media.friendShader );
}

/*
=================
CG_ScanForCrosshairMine
=================

 forty - mine id.

*/

void CG_ScanForCrosshairMine(centity_t *cent) {
	trace_t      trace;
	vec3_t      start, end;

	VectorCopy( cg.refdef.vieworg, start );
	VectorMA( start, 512, cg.refdef.viewaxis[0], end );   

	CG_Trace( &trace, start, NULL, NULL, end, -1, MASK_SOLID );

	if(
		Square(trace.endpos[0] - cent->currentState.pos.trBase[0]) < 256 &&
		Square(trace.endpos[1] - cent->currentState.pos.trBase[1]) < 256 &&
		Square(trace.endpos[2] - cent->currentState.pos.trBase[2]) < 256 )
	{

		cg.crosshairMine = cent->currentState.otherEntityNum;
		cg.crosshairMineTime = cg.time;
		cg.crosshairMineEntity = cent;
	} /*
	else {
		//Don't unset, just cause we didn't get a trace hit,
		//don't worry the cross hair mine id will be unset at print time.
		// - forty
		//cg.crosshairMine = -1;
	} */
}

struct DynamiteCountdown {
	int seconds;
	float fraction;
};

static DynamiteCountdown CG_DynamiteCountdown(const entityState_t& charge) {
	// Older servers and demos have no per-charge fuse in effect3Time.
	int duration = charge.effect3Time;
	if (duration < 1000 || duration > dynamite::maxSeconds * 1000 || duration % 1000)
		duration = cg.dynamiteTime;
	if (duration <= 0) duration = dynamite::defaultSeconds * 1000;
	const long long elapsed = static_cast<long long>(cg.time) - charge.effect1Time;
	const int left = elapsed <= 0 ? duration : elapsed >= duration ? 0 : duration - static_cast<int>(elapsed);
	return { (left + 999) / 1000, static_cast<float>(left) / duration };
}

/*
=================
CG_ScanForCrosshairDynamite
=================
*/
void CG_ScanForCrosshairDynamite(centity_t *cent) {
	trace_t      trace;
	vec3_t      start, end;

	VectorCopy( cg.refdef.vieworg, start );
	VectorMA( start, 512, cg.refdef.viewaxis[0], end );

	CG_Trace( &trace, start, NULL, NULL, end, -1, MASK_SOLID );

	if(
		Square(trace.endpos[0] - cent->currentState.pos.trBase[0]) < 256 &&
		Square(trace.endpos[1] - cent->currentState.pos.trBase[1]) < 256 &&
		Square(trace.endpos[2] - cent->currentState.pos.trBase[2]) < 256 )
	{
		cg.crosshairDynamite = cent->currentState.clientNum;
		cg.crosshairDynamiteTime = cg.time;
		cg.crosshairDynamiteEntity = cent;
	}
}

/*
=================
CG_ScanForCrosshairEntity
=================

Returns the distance to the entity

*/
static float CG_ScanForCrosshairEntity( float * zChange, qboolean * hitClient ) {
	trace_t		trace;
//	gentity_t	*traceEnt;
	vec3_t		start, end;
	float		dist;
	centity_t*	cent;

	// We haven't hit a client yet
	*hitClient = qfalse;

	VectorCopy( cg.refdef.vieworg, start );
	VectorMA( start, 8192, cg.refdef.viewaxis[0], end );	//----(SA)	changed from 8192

	cg.crosshairClientNoShoot = qfalse;

	CG_Trace( &trace, start, NULL, NULL, end, cg.snap->ps.clientNum, CONTENTS_SOLID|CONTENTS_BODY|CONTENTS_ITEM );

	// How far from start to end of trace?
	dist = VectorDistance( start, trace.endpos );

	// How far up or down are we looking?
	*zChange = trace.endpos[2] - start[2];

    // Non-player hits
	if ( trace.entityNum >= MAX_CLIENTS ) {
		if( cg_entities[trace.entityNum].currentState.eFlags & EF_TAGCONNECT ) {
			trace.entityNum = cg_entities[trace.entityNum].tagParent;
		}

		// is a tank with a healthbar
		// this might have some side-effects, but none right now as the script_mover is the only one that sets effect1Time
		if( ( cg_entities[trace.entityNum].currentState.eType == ET_MOVER && cg_entities[trace.entityNum].currentState.effect1Time ) ||
			cg_entities[trace.entityNum].currentState.eType == ET_CONSTRUCTIBLE_MARKER ) {
			// update the fade timer
			cg.crosshairClientNum = trace.entityNum;
			cg.crosshairClientTime = cg.time;
			cg.identifyClientRequest = cg.crosshairClientNum;
		}

		// Default: We're not looking at a client
		cg.crosshairNotLookingAtClient = qtrue;
		
		return dist;
	}

	// Reset the draw time for the SP crosshair
	cg.crosshairSPClientTime = cg.time;

	// Default: We're not looking at a client
	cg.crosshairNotLookingAtClient = qfalse;

	// We hit a client
	*hitClient = qtrue;

	// Update the fade timer
	cg.crosshairClientNum = trace.entityNum;
	cg.crosshairClientTime = cg.time;
	if ( cg.crosshairClientNum != cg.snap->ps.identifyClient && cg.crosshairClientNum != ENTITYNUM_WORLD ) {
		cg.identifyClientRequest = cg.crosshairClientNum;
	}

	cent = &cg_entities[cg.crosshairClientNum];

	if( cgs.gametype != GT_WOLF_DM && cent && cent->currentState.powerups & (1 << PW_OPS_DISGUISED) ) {
		if (cgs.clientinfo[cg.crosshairClientNum].team == cgs.clientinfo[cg.clientNum].team) {
			cg.crosshairClientNoShoot = qtrue;
		}
	}

	return dist;
}



#define CH_KNIFE_DIST		64	// from g_weapon.c
#define CH_LADDER_DIST		100
#define CH_WATER_DIST		100
#define CH_BREAKABLE_DIST	64
#define CH_DOOR_DIST		96

#define CH_DIST				100 //128		// use the largest value from above

/*
==============
CG_CheckForCursorHints
	concept in progress...
==============
*/
void CG_CheckForCursorHints( void ) {
	trace_t		trace;
	vec3_t		start, end;
	centity_t	*tracent;
	vec3_t		pforward, eforward;
	float		dist;


	if ( cg.renderingThirdPerson ) {
		return;
	}

	if(cg.snap->ps.serverCursorHint) {	// server is dictating a cursor hint, use it.
		cg.cursorHintTime = cg.time;
		cg.cursorHintFade = 500;	// fade out time
		cg.cursorHintIcon = cg.snap->ps.serverCursorHint;
		cg.cursorHintValue = cg.snap->ps.serverCursorHintVal;
		return;
	}

	// From here on it's client-side cursor hints.  So if the server isn't sending that info (as an option)
	// then it falls into here and you can get basic cursorhint info if you want, but not the detailed info
	// the server sends.

	// the trace
	VectorCopy( cg.refdef_current->vieworg, start );
	VectorMA( start, CH_DIST, cg.refdef_current->viewaxis[0], end );

//	CG_Trace( &trace, start, vec3_origin, vec3_origin, end, cg.snap->ps.clientNum, MASK_ALL &~CONTENTS_MONSTERCLIP);
	CG_Trace( &trace, start, vec3_origin, vec3_origin, end, cg.snap->ps.clientNum, MASK_PLAYERSOLID);

	if(trace.fraction == 1)
		return;

	dist = trace.fraction * CH_DIST;

	tracent = &cg_entities[ trace.entityNum ];

	// Arnout: invisible entities don't show hints
	if( trace.entityNum >= MAX_CLIENTS &&
		( tracent->currentState.powerups == STATE_INVISIBLE ||
		tracent->currentState.powerups == STATE_UNDERCONSTRUCTION ) ) {
		return;
	}

	//
	// world
	//
	if(trace.entityNum == ENTITYNUM_WORLD) {
		if( (trace.surfaceFlags & SURF_LADDER) && !(cg.snap->ps.pm_flags & PMF_LADDER) ) {
			if(dist <= CH_LADDER_DIST) {
				cg.cursorHintIcon = HINT_LADDER;
				cg.cursorHintTime = cg.time;
				cg.cursorHintFade = 500;
				cg.cursorHintValue = 0;
			}
		}


	} else if(trace.entityNum < MAX_CLIENTS ) { // people

		// knife
		if(trace.entityNum < MAX_CLIENTS && (cg.snap->ps.weapon == WP_KNIFE ) ) {
			if(dist <= CH_KNIFE_DIST) {

				AngleVectors (cg.snap->ps.viewangles,	pforward, NULL, NULL);
				AngleVectors (tracent->lerpAngles,		eforward, NULL, NULL);

				if( DotProduct( eforward, pforward ) > 0.6f )	{	// from behind(-ish)
					cg.cursorHintIcon = HINT_KNIFE;
					cg.cursorHintTime = cg.time;
					cg.cursorHintFade = 100;
					cg.cursorHintValue = 0;
				}
			}
		}
	}
}



/*
=====================
CG_DrawCrosshairNames
=====================
*/
static void CG_DrawCrosshairNames( void ) {
    XmodHud::ComponentScope hudScope("crosshair_name");
	float		*color;
	char		*name;
	const char	*s, *playerClass;
	int			playerHealth = 0;
	vec4_t		c;
	float		barFrac;
	const char *playerRank;
	int			maxHealth = 1;
	int			i;

	// Distance to the entity under the crosshair
	float		dist;
	float		zChange;

	qboolean hitClient = qfalse;

	// Target information has its own visibility group.
	if (!cg_drawCrosshairNames.integer)
		return;

    // Killer viewlock
    if (cg.snap->ps.stats[STAT_HEALTH] <= 0 && !(cg.snap->ps.pm_flags & PMF_FOLLOW)) {
        if (!(cg.snap->ps.pm_flags & PMF_LIMBO)) {
            if (cg.snap->ps.viewlocked == 7 && cg.snap->ps.viewlocked_entNum>=0 &&
                cg.snap->ps.viewlocked_entNum<MAX_CLIENTS &&
                cgs.clientinfo[cg.snap->ps.viewlocked_entNum].team != cgs.clientinfo[cg.snap->ps.clientNum].team) {

                int clientNum = cg.snap->ps.viewlocked_entNum;

		        // Determine player class
		        playerClass = BG_ClassLetterForNumber(cgs.clientinfo[clientNum].cls);

                // Get the name
		        name = cgs.clientinfo[clientNum].name;

                // Get player rank
		        playerRank = cgs.clientinfo[clientNum].team != TEAM_AXIS ? rankNames_Axis[cgs.clientinfo[clientNum].rank] : rankNames_Allies[cgs.clientinfo[clientNum].rank];

                // Construct name string
		        s = va( "[%s] %s %s^7", CG_TranslateString( playerClass ), playerRank, name );


		        // Draw the name and class (force red for color)
                CG_DrawCrosshairLabel(s, colorRed, qtrue);

		        // Set the health
		        // rain - #480 - make sure it's the health for the right entity;
		        // if it's not, use the clientinfo health (which is updated
		        // by tinfo)
		        playerHealth = cgs.clientinfo[clientNum].health;

		        maxHealth = 100;

                // Draw the health bar
	            vec4_t bgcolor;

                // Scale
	            barFrac = (float)playerHealth / maxHealth;
	            if ( barFrac > 1.0 )
		            barFrac = 1.0;
	            else if ( barFrac < 0 )
		            barFrac = 0;

                // Set colors
	            c[0] = 1.0f;
	            c[1] = c[2] = (WidgetStyle("crosshair_bar",7)&4)?barFrac:1.f;
	            c[3] = 0.25 + barFrac * 0.5;
	            Vector4Set( bgcolor, 1.f, 1.f, 1.f, 0.25f );

                // Draw the bar
	            CG_DrawCrosshairMeter(barFrac, c, bgcolor);

                // Reset color
	            trap_R_SetColor( NULL );
            }
        }
        return;
    }

    // Nearly dead players will be rendering third person,
    // so don't check this until after we do the above.
	if (cg.renderingThirdPerson)
		return;

	// Mine spotting - this is different than everything else
	if ( cg.crosshairMine > -1 ) {
		color = CG_FadeColor( cg.crosshairMineTime, 1000 );

		if( color ) {
			switch (cg.crosshairMineEntity->currentState.weapon) {
				default:
				case WP_LANDMINE:
					s = va("%s^7's mine", cgs.clientinfo[cg.crosshairMine].name);
					break;

				case WP_LANDMINE_BBETTY:
					s = va("%s^7's S-mine", cgs.clientinfo[cg.crosshairMine].name);
					break;

				case WP_LANDMINE_PGAS:
					s = va("%s^7's poison-gas mine", cgs.clientinfo[cg.crosshairMine].name);
					break;
					
				case WP_TRIPMINE:
					s = va("%s^7's tripmine", cgs.clientinfo[cg.crosshairMine].name);
					break;
			}

			CG_DrawCrosshairLabel(s, color);
			cg.crosshairMine = -1;
			return;
		}
	}

	// Dynamite crosshair - timer bar + owner name
	if ( cg.crosshairDynamiteEntity ) {
		color = CG_FadeColor( cg.crosshairDynamiteTime, 1000 );

		if ( color ) {
			centity_t *dynaEnt = cg.crosshairDynamiteEntity;
			int ownerClientNum = cg.crosshairDynamite;
			team_t dynaTeam = (team_t)dynaEnt->currentState.teamNum;
			team_t playerTeam = cgs.clientinfo[cg.snap->ps.clientNum].team;
			qboolean isTeammate = (qboolean)(playerTeam == dynaTeam);
			qboolean isSpectator = (qboolean)(playerTeam == TEAM_SPECTATOR);

			// Show owner name for teammates and spectators
			if ((isTeammate||isSpectator)&&(WidgetStyle("crosshair_name",3)&2)&&ownerClientNum>=0&&ownerClientNum<MAX_CLIENTS) {
                s = va("%s^7's dynamite", cgs.clientinfo[ownerClientNum].name);

				CG_DrawCrosshairLabel(s, color);
			}

			// Draw timer bar for everyone
			const float timerFrac = CG_DynamiteCountdown(dynaEnt->currentState).fraction;

			vec4_t timerColor, timerBgColor;
			timerColor[0] = 1.0f - timerFrac;
			timerColor[1] = timerFrac;
			timerColor[2] = 0.0f;
			timerColor[3] = (0.25f + timerFrac * 0.5f) * color[3];
			Vector4Set( timerBgColor, 1.f, 1.f, 1.f, 0.25f * color[3] );

			CG_DrawCrosshairMeter(timerFrac, timerColor, timerBgColor);
			trap_R_SetColor( NULL );

			cg.crosshairDynamiteEntity = NULL;
			return;
		}

		cg.crosshairDynamiteEntity = NULL;
	}

	// See if we're pointing at an entity
	dist = CG_ScanForCrosshairEntity(&zChange, &hitClient );

	// See if we should draw this
	color = CG_FadeColor( cg.crosshairClientTime, 1000 );
	if ( !color ) {
		trap_R_SetColor( NULL );
		return;
	}

    if(cg.crosshairClientNum<0||cg.crosshairClientNum>=MAX_GENTITIES)return;
    // Non-players
	if (cg.crosshairClientNum >= MAX_CLIENTS) {

        // Only players and shoutcasters see this
        if (cgs.clientinfo[cg.snap->ps.clientNum].team == TEAM_SPECTATOR && !cgs.clientinfo[cg.snap->ps.clientNum].shoutcaster)
            return;

        // Constructibles
		if( cg_entities[cg.crosshairClientNum].currentState.eType == ET_CONSTRUCTIBLE_MARKER ) {
            // Get the name of the constructible, or bail out
			s = Info_ValueForKey( CG_ConfigString( CS_CONSTRUCTION_NAMES ), va( "%i", cg.crosshairClientNum ) );
			if( *s ) {

				CG_DrawCrosshairLabel(s, color, qtrue);
			}

            // No health is needed for these, so we're done
			return;
		}

        // We only want tanks/movers past this point
        if (cg_entities[cg.crosshairClientNum].currentState.eType != ET_MOVER || !cg_entities[cg.crosshairClientNum].currentState.effect1Time)
            return;

        // Set health
		playerHealth = cg_entities[cg.crosshairClientNum].currentState.dl_intensity;
		maxHealth = 255;

        // Get the name of the mover, or bail out
		s = Info_ValueForKey( CG_ConfigString( CS_SCRIPT_MOVER_NAMES ), va( "%i", cg.crosshairClientNum ) );
		if (!*s) {
			return;
		}

		CG_DrawCrosshairLabel(s, color, qtrue);

    // Handle players
    } else {
        if (cgs.gametype == GT_WOLF_DM && cgs.clientinfo[cg.clientNum].team != TEAM_SPECTATOR) return;
        // Non-teammates
        if (cgs.clientinfo[cg.crosshairClientNum].team != cgs.clientinfo[cg.snap->ps.clientNum].team ) {
            // Disguised players
		    if (cg_entities[cg.crosshairClientNum].currentState.powerups & (1 << PW_OPS_DISGUISED)) {

                // Level 4 Field Ops support
			    if (cgs.clientinfo[cg.snap->ps.clientNum].team != TEAM_SPECTATOR &&
				    cgs.clientinfo[cg.snap->ps.clientNum].skill[SK_SIGNALS] >= 4 &&
				    (cgs.clientinfo[cg.snap->ps.clientNum].cls == PC_FIELDOPS ||
				    cvars::bg_skills.ivalue & SBS_FOPS)) {
				    s = CG_TranslateString( "Disguised Enemy!" );

				    CG_DrawCrosshairLabel(s, color, qtrue);
				    return;
                }

                // Handle distance falloff
                if (dist <= 512 && !(cvars::bg_covertops.ivalue & COPS_DRAWNAME)) {
                    cg.crosshairClientTime = 0;
                    return;
                }

				// Determine player class
				playerClass = BG_ClassLetterForNumber( (cg_entities[ cg.crosshairClientNum ].currentState.powerups >> PW_OPS_CLASS_1) & 6 );

                // Get the correct name
				name = cgs.clientinfo[ cg.crosshairClientNum ].disguiseName;

                // Get player rank
				playerRank = cgs.clientinfo[cg.crosshairClientNum].team != TEAM_AXIS ? rankNames_Axis[cgs.clientinfo[cg.crosshairClientNum].disguiseRank] : rankNames_Allies[cgs.clientinfo[cg.crosshairClientNum].disguiseRank];

                // Construct name string
				s = va( "[%s] %s %s^7", CG_TranslateString( playerClass ), playerRank, name );


				// Draw the name and class
                CG_DrawCrosshairLabel(s, color);

				// Set the health
				// rain - #480 - make sure it's the health for the right entity;
				// if it's not, use the clientinfo health (which is updated
				// by tinfo)
				if (cg.crosshairClientNum == cg.snap->ps.identifyClient) {
					playerHealth = cg.snap->ps.identifyClientHealth;
				} else {
					playerHealth = cgs.clientinfo[cg.crosshairClientNum].health;
				}

				maxHealth = 100;

            // Handle killer viewlock
            } else {
                if (cg.snap->ps.viewlocked != 7 || cg.snap->ps.viewlocked_entNum != cg.crosshairClientNum) {
                    cg.crosshairClientTime = 0;
                    return;
                }

				// Determine player class
				playerClass = BG_ClassLetterForNumber(cgs.clientinfo[cg.crosshairClientNum].cls);

                // Get the name
				name = cgs.clientinfo[cg.crosshairClientNum].name;

                // Get player rank
				playerRank = cgs.clientinfo[cg.crosshairClientNum].team != TEAM_AXIS ? rankNames_Axis[cgs.clientinfo[cg.crosshairClientNum].rank] : rankNames_Allies[cgs.clientinfo[cg.crosshairClientNum].rank];

                // Construct name string
				s = va( "[%s] %s %s^7", CG_TranslateString( playerClass ), playerRank, name );


				// Draw the name and class (force red for color)
                CG_DrawCrosshairLabel(s, colorRed, qtrue);

				// Set the health
				// rain - #480 - make sure it's the health for the right entity;
				// if it's not, use the clientinfo health (which is updated
				// by tinfo)
				if (cg.crosshairClientNum == cg.snap->ps.identifyClient) {
					playerHealth = cg.snap->ps.identifyClientHealth;
				} else {
					playerHealth = cgs.clientinfo[cg.crosshairClientNum].health;
				}

				maxHealth = 100;
            }

        // Teammates
        } else {
		    // Determine player class
		    playerClass = BG_ClassLetterForNumber( cg_entities[ cg.crosshairClientNum ].currentState.teamNum );

            // Get the name
		    name = cgs.clientinfo[ cg.crosshairClientNum ].name;

            // Get the rank
		    playerRank = cgs.clientinfo[cg.crosshairClientNum].team == TEAM_AXIS ? rankNames_Axis[cgs.clientinfo[cg.crosshairClientNum].rank] : rankNames_Allies[cgs.clientinfo[cg.crosshairClientNum].rank];

            // Construct the name string
		    const int elements=WidgetStyle("crosshair_bar",7);
            const char *prefix=(elements&1)?va("[%s] ",CG_TranslateString(playerClass)):"";
            s=va("%s%s%s%s",prefix,(elements&2)?playerRank:"",(elements&2)?" ":"",name);


		    // Draw the name and class
            CG_DrawCrosshairLabel(LegacyMeter()?name:s,color,(WidgetStyle("crosshair_name",3)&1)?qfalse:qtrue);

		    // Set the health
		    if( cg.crosshairClientNum == cg.snap->ps.identifyClient ) {
			    playerHealth = cg.snap->ps.identifyClientHealth;
		    } else {
			    playerHealth = cgs.clientinfo[ cg.crosshairClientNum ].health;
		    }

		    maxHealth = 100;

            // Check the proper max health
		    for( i = 0; i < MAX_CLIENTS; i++ ) {
			    if( !cgs.clientinfo[i].infoValid ) {
				    continue;
			    }

			    if( cgs.clientinfo[i].team != cgs.clientinfo[cg.snap->ps.clientNum].team ) {
				    continue;
			    }

			    if( cgs.clientinfo[i].cls != PC_MEDIC ) {
				    continue;
			    }

			    maxHealth += 10;

			    if( maxHealth >= 125 ) {
				    maxHealth = 125;
				    break;
			    }
		    }

            // More health for battle sense
		    if( cgs.clientinfo[ cg.crosshairClientNum ].skill[SK_BATTLE_SENSE] >= 3 ) {
			    maxHealth += 15;
		    }

            // Even more health for medics
		    if( cgs.clientinfo[ cg.crosshairClientNum ].cls == PC_MEDIC ) {
			    maxHealth = int(maxHealth * 1.12f);
		    }
        }
	}

    // Draw the health bar
	vec4_t bgcolor;

    // Scale
	barFrac = (float)playerHealth / maxHealth;
	if ( barFrac > 1.0 )
		barFrac = 1.0;
	else if ( barFrac < 0 )
		barFrac = 0;

    // Set colors
	c[0] = 1.0f;
	c[1] = c[2] = (WidgetStyle("crosshair_bar",7)&4)?barFrac:1.f;
	c[3] = (0.25 + barFrac * 0.5) * color[3];
	Vector4Set( bgcolor, 1.f, 1.f, 1.f, .25f * color[3] );

    // Draw the bar
	CG_DrawCrosshairMeter(barFrac, c, bgcolor);

    // Reset color
	trap_R_SetColor( NULL );
}



//==============================================================================

/*
=================
CG_DrawSpectator
=================
*/
static void drawHudHint(float x, float y, const char *text, vec4_t color,
                        int limit = 80, qboolean forceColor = qtrue, qboolean shadow = qtrue) {
	const bool vote=XmodHud::ActiveComponent()==XmodHud::FindComponent("vote");
    const int style=vote?WidgetStyle("vote",5):0;
    float open=1.f;
    if(vote && !(style&4)){
        static int since[9]={}, last[9]={}, keys[9]={};
        const int row=max(0,min(8,int((214-y)/14)));
        const int key=cgs.voteTime ^ cgs.invitationEndTime ^ cgs.applicationEndTime ^ cgs.complaintEndTime;
        if(cg.time<last[row] || cg.time-last[row]>250 || keys[row]!=key)since[row]=cg.time;
        last[row]=cg.time;keys[row]=key;
        open=Com_Clamp(0.f,1.f,(cg.time-since[row])/180.f);
        x+=18.f*(1-open)*(1-open);
    }
    if(vote && LegacyMeter()){
        CG_DrawHudText(x,y,text,.22f,color,forceColor,false,limit,0,shadow);
        return;
    }
    if (!cg_uiStyle.integer || (style&8)) {
        CG_DrawStringExt(int(x), int(y), text, color, forceColor, shadow, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, limit);
		return;
	}
	const float height = 12.f;
	const float maxWidth = Ccg_WideX(SCREEN_WIDTH) * .68f;
	const float ink = CG_Text_Width_Ext(text, .21f, 0, &cgs.media.limboFont2);
	float width = min(ink, maxWidth);
	vec4_t back, edge;
	CG_GetHudBackgroundColor(back);
	CG_GetHudBorderColor(edge);
	CG_FillRect(x - 3, y, (width + 10)*open, height, back);
	CG_FillRect(x - 3, y, 1, height, edge);
	CG_Text_Paint_Ext(x + 2, y + 9, ink > maxWidth ? .21f * maxWidth / ink : .21f, .21f,
	                  color, text, 0, 0, 0, &cgs.media.limboFont2);
}

static void CG_DrawSpectator(void) {
    XmodHud::ComponentScope hudScope("spectator");
    if(DrawFrameText("spectator",CG_TranslateString("SPECTATOR"),.35f,colorWhite))return;
    // Reserve the configured rows, so incoming lines cannot cover or move
    // the default label. Explicit HUD placements always take precedence.
    const auto &hud = XmodHud::ActiveProfile();
    const auto &chat = hud.items[XmodHud::FindComponent("chat")];
    float top = 440.f;
    if (!hud.items[XmodHud::FindComponent("spectator")].positioned && !chat.positioned &&
        chat.visible && cg_teamChatTime.integer > 0) {
        const int rows = min(cg_teamChatHeight.integer, chat.rows ? min(chat.rows, TEAMCHAT_HEIGHT) : TEAMCHAT_HEIGHT);
        top = min(top, CHATLOC_Y - rows * DefaultChatLineHeight(chat) - 14.f);
    }
    CG_DrawHudText(Ccg_WideX(SCREEN_WIDTH)*.5f, top, CG_TranslateString("SPECTATOR"),
                   .20f, colorWhite, qfalse, true);
}

/*
=================
CG_DrawVote
=================
*/
// Legacy renders the whole vote in one component frame. A preview supplies
// its own question and counts without touching the live vote state.
static bool DrawLegacyVote(int seconds,const char *question,int yes,int no,bool voted) {
    if(!LegacyMeter())return false;
    const auto &viewer=cgs.clientinfo[cg.clientNum];
    char lines[MAX_STRING_CHARS],answer[256];
    if(voted){
        Com_sprintf(lines,sizeof(lines),CG_TranslateString("YOU VOTED ON: %s"),question);
        Com_sprintf(answer,sizeof(answer),CG_TranslateString("Y:%i, N:%i"),yes,no);
    }else{
        Com_sprintf(lines,sizeof(lines),CG_TranslateString("VOTE(%i): %s"),seconds,question);
        if(viewer.team==TEAM_AXIS || viewer.team==TEAM_ALLIES){
            char forKey[32],againstKey[32];
            Q_strncpyz(forKey,BindingFromName("vote yes"),sizeof(forKey));
            Q_strncpyz(againstKey,BindingFromName("vote no"),sizeof(againstKey));
            Com_sprintf(answer,sizeof(answer),CG_TranslateString("YES(%s):%i, NO(%s):%i"),forKey,yes,againstKey,no);
        }else{
            Com_sprintf(answer,sizeof(answer),CG_TranslateString("YES:%i, NO:%i"),yes,no);
            Q_strcat(answer,sizeof(answer),"\n");
            Q_strcat(answer,sizeof(answer),va(CG_TranslateString("Can't vote as %s"),
                viewer.shoutcaster?"Shoutcaster":"Spectator"));
        }
    }
    Q_strcat(lines,sizeof(lines),"\n^*");
    Q_strcat(lines,sizeof(lines),answer);
    return DrawFrameText("vote",lines,.22f,colorWhite);
}

bool CG_DrawVoteSample() {
    if(!XmodHud::IsSamplePass())return false;
    XmodHud::ComponentScope scope("vote");
    return DrawLegacyVote(VOTE_TIME/1000,"Do you want cast a vote ?",0,0,false);
}

static void CG_DrawVote(void) {
    XmodHud::ComponentScope hudScope("vote");
    const int voteFlags=WidgetStyle("vote",5);
    const bool legacy=LegacyMeter();
    // Legacy has one active prompt. Xmod can also display pending requests.
    if(!legacy&&!(voteFlags&2)){
        int slot=0;
        auto pending=[&](bool enabled,int deadline,const char *label){
            if(!enabled || deadline<=cg.time || !slot++)return;
            vec4_t ink={.8f,.86f,.91f,1.f};
            drawHudHint(8,200-14*(slot-1),va("%s  %ds",CG_TranslateString(label),(deadline-cg.time+999)/1000),ink);
        };
        pending((voteFlags&1)&&!cg.demoPlayback&&cg_complaintPopUp.integer>0&&cgs.complaintClient>=0,cgs.complaintEndTime,"Complaint");
        pending(cgs.applicationClient>=0,cgs.applicationEndTime,"Fireteam application");
        pending(cgs.propositionClient>=0,cgs.propositionEndTime,"Fireteam proposal");
        pending(cgs.invitationClient>=0,cgs.invitationEndTime,"Fireteam invitation");
        pending(cgs.autoFireteamNum==-1,cgs.autoFireteamEndTime,"Private fireteam");
        pending(cgs.autoFireteamCreateNum==-1,cgs.autoFireteamCreateEndTime,"Create fireteam");
        pending(cgs.autoFireteamJoinNum==-1,cgs.autoFireteamJoinEndTime,"Join fireteam");
        pending(cgs.voteTime>0 && Q_stricmpn(cgs.voteString,"kick",4)!=0,cgs.voteTime+VOTE_TIME,"Vote");
    }
    vec4_t color = { .98f, .80f, .43f, 1.f };
    const auto prompt=[&](const char *question){
        char yes[32],no[32],lines[MAX_STRING_CHARS];
        Q_strncpyz(lines,question,sizeof(lines));
        Q_strncpyz(yes,BindingFromName("vote yes"),sizeof(yes));
        Q_strncpyz(no,BindingFromName("vote no"),sizeof(no));
        if(legacy){
            Q_strcat(lines,sizeof(lines),"\n");
            Q_strcat(lines,sizeof(lines),va(CG_TranslateString("Press '%s' for YES, or '%s' for NO"),yes,no));
            DrawFrameText("vote",lines,.22f,colorWhite);
        }else{
            drawHudHint(8,200,lines,color);
            drawHudHint(8,214,va(CG_TranslateString("Press '%s' for YES, or '%s' for No"),yes,no),color);
        }
    };
    const auto reply=[&](const char *message,qboolean shadow=qtrue){
        const char *text=CG_TranslateString(message);
        if(!DrawFrameText("vote",text,.22f,colorWhite))drawHudHint(8,200,text,color,80,qtrue,shadow);
    };
    const auto client=[](int id){return id>=0&&id<MAX_CLIENTS;};
    if((voteFlags&1)&&cgs.complaintEndTime>cg.time&&!cg.demoPlayback&&cg_complaintPopUp.integer>0&&client(cgs.complaintClient)){
        const char *name=cgs.clientinfo[cgs.complaintClient].name;
        if(legacy)prompt(va(CG_TranslateString("File complaint against ^7%s^* for %s?"),name,
                            cgs.complaintClient==CG_LastAttacker()?"team-killing":"team-bleeding"));
        else prompt(va(CG_TranslateString("File complaint against %s for team-killing?"),name));
        return;
    }
    if(cgs.applicationEndTime>cg.time&&client(cgs.applicationClient)){
        prompt(va(CG_TranslateString(legacy?"Accept ^7%s^*'s application to join your fireteam?":
                                           "Accept %s's application to join your fireteam?"),cgs.clientinfo[cgs.applicationClient].name));
        return;
    }
    if(cgs.propositionEndTime>cg.time&&client(cgs.propositionClient)&&client(cgs.propositionClient2)){
        prompt(va(CG_TranslateString(legacy?"Accept ^7%s^*'s proposition to invite ^7%s^* to join your fireteam?":
                                           "Accept %s's proposition to invite %s to join your fireteam?"),
                  cgs.clientinfo[cgs.propositionClient2].name,cgs.clientinfo[cgs.propositionClient].name));
        return;
    }
    if(cgs.invitationEndTime>cg.time&&client(cgs.invitationClient)){
        prompt(va(CG_TranslateString(legacy?"Accept ^7%s^*'s invitation to join their fireteam?":
                                           "Accept %s's invitation to join their fireteam?"),cgs.clientinfo[cgs.invitationClient].name));
        return;
    }
    if(cgs.autoFireteamEndTime>cg.time&&cgs.autoFireteamNum==-1){
        prompt(legacy?CG_TranslateString("Make Fireteam private?"):"Make Fireteam private?");
        return;
    }
    if(cgs.autoFireteamCreateEndTime>cg.time&&cgs.autoFireteamCreateNum==-1){
        prompt(legacy?CG_TranslateString("Create a Fireteam?"):"Create a Fireteam?");
        return;
    }
    if(cgs.autoFireteamJoinEndTime>cg.time&&cgs.autoFireteamJoinNum==-1){
        prompt(legacy?CG_TranslateString("Join a Fireteam?"):"Join a Fireteam?");
        return;
    }

    char *s;
    char str1[32],str2[32];
    int sec;
	if( cgs.voteTime ) {
		// play a talk beep whenever it is modified
		if( cgs.voteModified ) {
			cgs.voteModified = qfalse;
		}

		sec = ( VOTE_TIME - ( cg.time - cgs.voteTime ) ) / 1000;
		if( sec <= 0 ) {
			return;     // Jaybird - #26 - stuck vote on connect
		}

		if( !Q_stricmpn( cgs.voteString, "kick", 4 ) ) {
			if( strlen( cgs.voteString ) > 5 ) {
				int nameindex;
				char buffer[ 128 ];
				Q_strncpyz( buffer, cgs.voteString + 5, sizeof( buffer ) );
				Q_CleanStr( buffer );

				for( nameindex = 0; nameindex < MAX_CLIENTS; nameindex++ ) {
					if( !cgs.clientinfo[ nameindex ].infoValid ) {
						continue;
					}

					if( !Q_stricmp( cgs.clientinfo[ nameindex ].cleanname, buffer ) ) {
						if( cgs.clientinfo[ nameindex ].team != TEAM_SPECTATOR && cgs.clientinfo[ nameindex ].team != cgs.clientinfo[ cg.clientNum ].team ) {
							return;
						}
					}
				}
			}
		}

        if(DrawLegacyVote(sec,cgs.voteString,cgs.voteYes,cgs.voteNo,(cg.snap->ps.eFlags&EF_VOTED)!=0))return;
        Q_strncpyz(str1,BindingFromName("vote yes"),sizeof(str1));
        Q_strncpyz(str2,BindingFromName("vote no"),sizeof(str2));
        if ( !(cg.snap->ps.eFlags & EF_VOTED) ) {
			s = va( CG_TranslateString( "VOTE(%i): %s" ), sec, cgs.voteString);
			drawHudHint(8, 200, s, color);

			if( cgs.clientinfo[cg.clientNum].team != TEAM_AXIS && cgs.clientinfo[cg.clientNum].team != TEAM_ALLIES ) {
				s = CG_TranslateString( "Cannot vote as Spectator" );
			} else {
				s = va( CG_TranslateString( "YES(%s):%i, NO(%s):%i" ), str1, cgs.voteYes, str2, cgs.voteNo );
			}
			drawHudHint(8, 214, s, color, 60);
			return;
		} else {
			s = va( CG_TranslateString( "YOU VOTED ON: %s" ), cgs.voteString);
			drawHudHint(8, 200, s, color);

			s = va( CG_TranslateString( "Y:%i, N:%i" ), cgs.voteYes, cgs.voteNo );
			drawHudHint(8, 214, s, color, 20);
			return;
		}
	}

	if((voteFlags&1)&&cgs.complaintEndTime > cg.time && !cg.demoPlayback && cg_complaintPopUp.integer > 0 && cgs.complaintClient < 0 ) {
		if( cgs.complaintClient == -1 ) {
			reply("Your complaint has been filed");
			return;
		}
		if( cgs.complaintClient == -2 ) {
			reply("Complaint dismissed");
			return;
		}
		if( cgs.complaintClient == -3 ) {
			reply("Server Host cannot be complained against");
			return;
		}
		if( cgs.complaintClient == -4 ) {
			reply("You were team-killed by the Server Host");
			return;
		}
		if( cgs.complaintClient == -5 ) {
			reply("You were team-killed by a bot.");
			return;
		}
	}

	if( cgs.applicationEndTime > cg.time && cgs.applicationClient < 0 ) {
		if( cgs.applicationClient == -1 ) {
			reply("Your application has been submitted");
			return;
		}

		if( cgs.applicationClient == -2 ) {
			reply("Your application failed");
			return;
		}

		if( cgs.applicationClient == -3 ) {
			reply("Your application has been approved");
			return;
		}

		if( cgs.applicationClient == -4 ) {
			reply("Your application reply has been sent");
			return;
		}
	}

	if( cgs.propositionEndTime > cg.time && cgs.propositionClient < 0) {
		if( cgs.propositionClient == -1 ) {
			reply("Your proposition has been submitted");
			return;
		}

		if( cgs.propositionClient == -2 ) {
			reply("Your proposition was rejected");
			return;
		}

		if( cgs.propositionClient == -3 ) {
			reply("Your proposition was accepted");
			return;
		}

		if( cgs.propositionClient == -4 ) {
			reply("Your proposition reply has been sent");
			return;
		}
	}

	if( cgs.invitationEndTime > cg.time && cgs.invitationClient < 0 ) {
		if( cgs.invitationClient == -1 ) {
			reply("Your invitation has been submitted",qfalse);
			return;
		}

		if( cgs.invitationClient == -2 ) {
			reply("Your invitation was rejected",qfalse);
			return;
		}

		if( cgs.invitationClient == -3 ) {
			reply("Your invitation was accepted",qfalse);
			return;
		}

		if( cgs.invitationClient == -4 ) {
			reply("Your invitation reply has been sent",qfalse);
			return;
		}

		if( cgs.invitationClient < 0 ) {
			return;
		}
	}

	if( (cgs.autoFireteamEndTime > cg.time && cgs.autoFireteamNum == -2) || (cgs.autoFireteamCreateEndTime > cg.time && cgs.autoFireteamCreateNum == -2) || (cgs.autoFireteamJoinEndTime > cg.time && cgs.autoFireteamJoinNum == -2)) {
		reply("Response Sent");
		return;
	}
}

/*
=================
CG_DrawIntermission
=================
*/
static void CG_DrawIntermission( void )
{
	// End-of-level autoactions
	if(!cg.demoPlayback) {
		static int doScreenshot = 0, doDemostop = 0;

		if(!cg.latchAutoActions) {
			cg.latchAutoActions = qtrue;

			if(cg_autoAction.integer & AA_SCREENSHOT) {
				doScreenshot = cg.time + 1000;
			}

			if(cg_autoAction.integer & AA_STATSDUMP) {
				CG_dumpStats_f();
			}

			if((cg_autoAction.integer & AA_DEMORECORD) &&
			  ((cgs.gametype == GT_WOLF_STOPWATCH && cgs.currentRound == 0) ||
			    cgs.gametype != GT_WOLF_STOPWATCH))
			{
				doDemostop = cg.time + 5000;	// stats should show up within 5 seconds
			}
		}

		if(doScreenshot > 0 && doScreenshot < cg.time) {
			CG_autoScreenShot_f();
			doScreenshot = 0;
		}

		if(doDemostop > 0 && doDemostop < cg.time) {
			trap_SendConsoleCommand("stoprecord\n");
			doDemostop = 0;
		}
	}

	// Intermission view
	CG_Debriefing_Draw();

/*	cg.scoreFadeTime = cg.time;
	CG_DrawScoreboard();
*/
}

/*
=================
CG_ActivateLimboMenu

NERVE - SMF
=================
*/
static void CG_ActivateLimboMenu(void) {
/*	static qboolean latch = qfalse;
	qboolean test;

	// should we open the limbo menu (make allowances for MV clients)
	test = ((cg.snap->ps.pm_flags & PMF_LIMBO) ||
			( (cg.mvTotalClients < 1 && (
				(cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR) ||
				(cg.warmup))
			  )
			&& cg.snap->ps.pm_type != PM_INTERMISSION ) );


	// auto open/close limbo mode
	if(cg_popupLimboMenu.integer && !cg.demoPlayback) {
		if(test && !latch) {			
			CG_LimboMenu_f();
			latch = qtrue;
		} else if(!test && latch && cg.showGameView) {
			CG_EventHandling(CGAME_EVENT_NONE, qfalse);
			latch = qfalse;
		}
	}*/
}

static void DrawLegacySpectatorHint(const XmodHud::Rect &frame,const char *key) {
    char lines[MAX_STRING_CHARS];
    Com_sprintf(lines,sizeof(lines),CG_TranslateString("Press %s to open Limbo Menu"),key);
    Q_strcat(lines,sizeof(lines),"\n");
    const int target=cg.crosshairClientNum;
    const char *attack=BindingFromName("+attack");
    if(!cg.crosshairNotLookingAtClient && cg.crosshairClientTime>0 &&
       cg.snap->ps.persistant[PERS_TEAM]==TEAM_SPECTATOR && target>=0 &&
       target<MAX_CLIENTS && cgs.clientinfo[target].infoValid)
        Q_strcat(lines,sizeof(lines),va(CG_TranslateString("Press %s to follow %s"),attack,cgs.clientinfo[target].name));
    else
        Q_strcat(lines,sizeof(lines),va(CG_TranslateString("Press %s to follow next player"),attack));
    Q_strcat(lines,sizeof(lines),"\n");
    Q_strcat(lines,sizeof(lines),va(CG_TranslateString("^*Press %s to follow previous player"),BindingFromName("weapalt")));
#ifdef MV_SUPPORT
    if(cgs.clientinfo[cg.clientNum].team==TEAM_SPECTATOR){
        Q_strcat(lines,sizeof(lines),"\n");
        Q_strcat(lines,sizeof(lines),va(CG_TranslateString("Press %s to %s multiview mode"),
                 BindingFromName("mvactivate"),cg.mvTotalClients>0?"disable":"activate"));
    }
#endif
    DrawFrameLines(frame,lines,.22f,colorWhite);
}

/*
=================
CG_DrawSpectatorMessage
=================
*/
static void CG_DrawSpectatorMessage( void ) {
    XmodHud::ComponentScope hudScope("spectator_hint");
    fontInfo_t *font = cg_uiStyle.integer ? &cgs.media.popupFont : &cgs.media.spectatorFont;
	const char *str, *str2;
	static int lastconfigGet = 0;

    if(LegacyMeter()?cgs.clientinfo[cg.clientNum].shoutcaster:!cg_descriptiveText.integer)
        return;

    const bool spectator=LegacyMeter()?cg.snap->ps.persistant[PERS_TEAM]==TEAM_SPECTATOR:
                                       cgs.clientinfo[cg.clientNum].team==TEAM_SPECTATOR;
    if (!(cg.snap->ps.pm_flags & PMF_LIMBO) && !spectator)
		return;

	if(cg.time - lastconfigGet > 1000) {
		Controls_GetConfig();

		lastconfigGet = cg.time;
	}

	str2 = BindingFromName( "openlimbomenu" );
	if ( !Q_stricmp( str2, "(openlimbomenu)" ) ) {
		str2 = "ESCAPE";
	}
    XmodHud::Rect frame;
    if(LegacyMeter()&&XmodHud::BeginComponentFrame("spectator_hint",frame)){
        DrawLegacySpectatorHint(frame,str2);
        return;
    }
	str = va( CG_TranslateString( "Press %s to open Limbo Menu" ), str2 );
    CG_Text_Paint_Ext(8, 154, .20f, .20f, colorWhite, str, 0, 0, ITEM_TEXTSTYLE_SHADOWED, font);

	str2 = BindingFromName( "+attack" );
	str = va( CG_TranslateString( "Press %s to follow next player" ), str2 );
    CG_Text_Paint_Ext(8, 166, .20f, .20f, colorWhite, str, 0, 0, ITEM_TEXTSTYLE_SHADOWED, font);

#ifdef MV_SUPPORT
	str2 = BindingFromName( "mvactivate" );
	str = va( CG_TranslateString( "- Press %s to %s multiview mode" ), str2, ((cg.mvTotalClients > 0) ? "disable" : "activate") );
	CG_Text_Paint_Ext(8, 178, .20f, .20f, colorWhite, str, 0, 0, ITEM_TEXTSTYLE_SHADOWED, font);
#endif
}


float CG_CalculateReinfTime_Float( qboolean menu ) {
	if (cgs.gametype == GT_WOLF_DM) return 0.f;
	team_t team; 

	if( menu ) {
		if(cgs.clientinfo[cg.clientNum].team == TEAM_SPECTATOR) {
			team = cgs.ccSelectedTeam == 0 ? TEAM_AXIS : TEAM_ALLIES;
		} else {
			team = cgs.clientinfo[cg.clientNum].team;
		}
	} else {
		team = cgs.clientinfo[cg.snap->ps.clientNum].team;
	}

    return WaveSeconds(team);
}

int CG_CalculateReinfTime( qboolean menu ) {
	return((int)CG_CalculateReinfTime_Float( menu ));
}


static void DrawLegacyLimboHint(const XmodHud::Rect &frame,bool preview) {
    const bool details=!(WidgetStyle("limbo_hint")&1);
    const char *wounded=CG_TranslateString("You are wounded and waiting for a medic.");
    if(!preview && cgs.gametype==GT_WOLF_LMS){
        if(details)DrawFrameLines(frame,wounded,.22f,colorWhite);
        return;
    }
    char lines[MAX_STRING_CHARS];
    if(!preview && cg.snap->ps.persistant[PERS_RESPAWNS_LEFT]==0)
        Q_strncpyz(lines,CG_TranslateString("No more reinforcements this round."),sizeof(lines));
    else{
        const int sec=preview?15-(cg.time/1000)%15:CG_CalculateReinfTime(qfalse);
        const char *warning=sec<=2&&cgs.clientinfo[cg.clientNum].health==0?"^1":"^3";
        Com_sprintf(lines,sizeof(lines),CG_TranslateString(sec>1?"Deploying in %s%d ^*seconds":"Deploying in %s%d ^*second"),warning,sec);
    }
    if(details){
        Q_strcat(lines,sizeof(lines),"\n");
        Q_strcat(lines,sizeof(lines),wounded);
        Q_strcat(lines,sizeof(lines),"\n");
        Q_strcat(lines,sizeof(lines),va(CG_TranslateString("Press %s to go into reinforcement queue."),BindingFromName("+moveup")));
    }
    DrawFrameLines(frame,lines,.22f,colorWhite);
}

/*
=================
CG_DrawLimboMessage
=================
*/

#define INFOTEXT_STARTX	8

static void CG_DrawLimboMessage( void ) {
    XmodHud::ComponentScope hudScope("limbo_hint");
	const char *str; 
	playerState_t *ps;
	int y = 118;


	ps = &cg.snap->ps;

	if ( ps->stats[STAT_HEALTH] > 0 ) {
		return;
	}

	if( cg.snap->ps.pm_flags & PMF_LIMBO || cgs.clientinfo[cg.clientNum].team == TEAM_SPECTATOR ) {
		return;
	}

	if (cgs.gametype == GT_WOLF_DM) return;

    XmodHud::Rect frame;
    if(LegacyMeter()&&XmodHud::BeginComponentFrame("limbo_hint",frame)){
        DrawLegacyLimboHint(frame,false);
        return;
    }

	if( cg_descriptiveText.integer ) {
		if(!(WidgetStyle("limbo_hint")&1)){
        str = CG_TranslateString( "You are wounded and waiting for a medic." );
        drawHudHint(INFOTEXT_STARTX, y, str, colorWhite);
        y+=12;}

        if( cgs.gametype == GT_WOLF_LMS ) {
			trap_R_SetColor( NULL );
			return;
		}

		str = CG_TranslateString( "Press JUMP to go into reinforcement queue." );
        drawHudHint(INFOTEXT_STARTX, y, str, colorWhite);
		y += 12;
	} else if( cgs.gametype == GT_WOLF_LMS ) {
		trap_R_SetColor( NULL );
		return;
	}

	// JPW NERVE
	str = (ps->persistant[PERS_RESPAWNS_LEFT] == 0) ? CG_TranslateString("^7No more reinforcements this round.") : va(CG_TranslateString("^7Reinforcements deploy in ^3%d ^7seconds."), CG_CalculateReinfTime( qfalse ));
    drawHudHint(INFOTEXT_STARTX, y, str, colorWhite, 80, qfalse);
	y += 12;
	// jpw

	trap_R_SetColor( NULL );
}
// -NERVE - SMF

/*
=================
CG_DrawFollow
=================
*/
static void DrawFramedFollow(const XmodHud::Rect &frame,const clientInfo_t *sample=nullptr) {
    const auto &ps=cg.snap->ps;
    if(!sample&&(cgs.clientinfo[cg.clientNum].shoutcaster || ps.clientNum<0 || ps.clientNum>=MAX_CLIENTS))return;
    const auto &ci=sample?*sample:cgs.clientinfo[ps.clientNum];
    if(!ci.infoValid)return;
    const auto &p=XmodHud::ActiveProfile().items[XmodHud::ActiveComponent()];
    const bool limbo=!sample&&(ps.pm_flags&PMF_LIMBO)!=0;
    const float h=frame.h*.5f;
    float y=0;
    if(limbo && !(WidgetStyle("follow")&1) && cgs.gametype!=GT_WOLF_LMS && cgs.gametype!=GT_WOLF_DM){
        const int remaining=ps.persistant[PERS_RESPAWNS_LEFT],penalty=ps.persistant[PERS_RESPAWNS_PENALTY];
        int sec=CG_CalculateReinfTime(qfalse);
        if(!remaining && penalty>=0)
            sec+=penalty*((ci.team==TEAM_AXIS?cg_redlimbotime.integer:cg_bluelimbotime.integer)/1000);
        const char *line;
        if(!remaining && penalty<0)line=CG_TranslateString("No more deployments this round");
        else if(!remaining)line=va(CG_TranslateString("Bonus Life! Deploying in ^3%d ^*seconds"),sec);
        else line=va(CG_TranslateString(sec==1?"Deploying in ^3%d ^*second":"Deploying in ^3%d ^*seconds"),sec);
        DrawFrameLines({0,0,frame.w,h},line,.22f,colorWhite);
        y+=h;
    }else if(sample || (cg.clientNum!=ps.clientNum && cgs.clientinfo[cg.clientNum].team==TEAM_SPECTATOR)){
        trap_R_SetColor(NULL);
        const float fw=min(1.5f*h,frame.w);
        CG_DrawPic(1,0,fw,h,ci.team==TEAM_ALLIES?cgs.media.alliedFlag:cgs.media.axisFlag);
        vec4_t border={.4f,.4f,.4f,.85f};
        CG_DrawRect_FixedBorder(0,-1,fw+2,h+2,1,border);
        y+=h;
    }
    if(!sample&&ps.clientNum==cg.clientNum)return;
    fontInfo_t *font=&cgs.media.legacyHudMono;
    const char *label=va("%s%s",limbo?"(":"",CG_TranslateString("Following"));
    const bool showClass=ci.cls>=PC_SOLDIER && ci.cls<NUM_PLAYER_CLASSES;
    const bool showRank=ci.rank>0 && ci.rank<NUM_EXPERIENCE_LEVELS;
    float scale=.22f*p.scale;
    float icon=CG_Text_Height_Ext("A",scale,0,font)*2.5f;
    float gap=CG_Text_Width_Ext("A",scale,0,font);
    const float full=CG_Text_Width_Ext(label,scale,0,font)+CG_Text_Width_Ext(ci.name,scale,0,font)+
        (limbo?CG_Text_Width_Ext(")",scale,0,font):0)+gap+showClass*(icon+gap);
    const float fit=min(1.f,frame.w/max(1.f,full+showRank*icon));
    scale*=fit;icon*=fit;gap*=fit;
    float x=(frame.w-full*fit)*(p.alignment==0?0.f:p.alignment==2?1.f:.5f);
    const float baseline=y+(h+CG_Text_Height_Ext("A",scale,0,font))*.5f;
    const float iconY=y+(h-icon)*.5f;
    CG_Text_Paint_Ext(x,baseline,scale,scale,colorWhite,label,0,0,0,font);
    x+=CG_Text_Width_Ext(label,scale,0,font)+gap;
    if(showClass){
        CG_DrawPic(x,iconY,icon,icon,cgs.media.skillPics[BG_ClassSkillForClass(ci.cls)]);
        x+=icon+gap;
    }
    CG_Text_Paint_Ext(x,baseline,scale,scale,colorWhite,ci.name,0,0,0,font);
    x+=CG_Text_Width_Ext(ci.name,scale,0,font);
    if(showRank){
        CG_DrawPic(x,iconY,icon,icon,rankicons[ci.rank][0].shader);
        x+=icon;
    }
    if(limbo)CG_Text_Paint_Ext(x,baseline,scale,scale,colorWhite,")",0,0,0,font);
}

static qboolean CG_DrawFollow(void)
{
    XmodHud::ComponentScope hudScope("follow");
    fontInfo_t *font = cg_uiStyle.integer ? &cgs.media.popupFont : &cgs.media.spectatorFont;
	char deploytime[128];

	// MV following info for mainview
	if(CG_ViewingDraw()) {
		return(qtrue);
	}

	if(!(cg.snap->ps.pm_flags & PMF_FOLLOW)) {
		return(qfalse);
	}

    XmodHud::Rect frame;
    if(LegacyMeter()&&XmodHud::BeginComponentFrame("follow",frame)){
        DrawFramedFollow(frame);
        return qtrue;
    }

	// if in limbo, show different follow message 
	if(cg.snap->ps.pm_flags & PMF_LIMBO) {
		if(cgs.gametype != GT_WOLF_LMS && cgs.gametype != GT_WOLF_DM) {
			if( cg.snap->ps.persistant[PERS_RESPAWNS_LEFT] == 0 ) {
				if( cg.snap->ps.persistant[PERS_RESPAWNS_PENALTY] >= 0 ) {
					int deployTime = (cgs.clientinfo[cg.snap->ps.clientNum].team == TEAM_AXIS) ? cg_redlimbotime.integer : cg_bluelimbotime.integer;

					deployTime = int(deployTime * 0.001f);

					sprintf(deploytime, CG_TranslateString("^7Bonus Life! Deploying in ^3%d ^7seconds"), CG_CalculateReinfTime(qfalse) + cg.snap->ps.persistant[PERS_RESPAWNS_PENALTY] * deployTime );
				} else {
					sprintf(deploytime, "%s", CG_TranslateString("^7No more deployments this round"));
				}
			} else {
				sprintf(deploytime, CG_TranslateString("^7Deploying in ^3%d ^7seconds"), CG_CalculateReinfTime(qfalse));
			}

			if(!(WidgetStyle("follow")&1))drawHudHint(INFOTEXT_STARTX, 118, deploytime, colorWhite, 80, qfalse);
		}

		// Don't display if you're following yourself
		if(cg.snap->ps.clientNum != cg.clientNum) {
			sprintf(deploytime, "^7(%s %s %s ^7[%s])", CG_TranslateString("Following"),
					cgs.clientinfo[cg.snap->ps.clientNum].team == TEAM_ALLIES ? rankNames_Allies[cgs.clientinfo[cg.snap->ps.clientNum].rank] : rankNames_Axis[cgs.clientinfo[cg.snap->ps.clientNum].rank],
					cgs.clientinfo[cg.snap->ps.clientNum].name,
					BG_ClassnameForNumber(cgs.clientinfo[cg.snap->ps.clientNum].cls));

			drawHudHint(INFOTEXT_STARTX, 130, deploytime, colorWhite, 80, qfalse);
		}
    } else {
        const int subject = cg.snap->ps.clientNum;
        if (subject >= 0 && subject < MAX_CLIENTS && cgs.clientinfo[subject].infoValid) {
            const clientInfo_t *ci = &cgs.clientinfo[subject];
            const int rank = max(0, min(ci->rank, NUM_EXPERIENCE_LEVELS-1));
            trap_R_SetColor(NULL);
            CG_DrawPic(8, 116, 22, 16, ci->team == TEAM_ALLIES ? cgs.media.alliedFlag : cgs.media.axisFlag);
            if (ci->cls >= PC_SOLDIER && ci->cls < NUM_PLAYER_CLASSES)
                CG_DrawPic(32, 116, 16, 16, cgs.media.limboClassButtons[ci->cls]);
            const char *rankName = ci->team == TEAM_ALLIES ? rankNames_Allies[rank] : rankNames_Axis[rank];
            const char *label = va("^7%s %s ^3%s", CG_TranslateString("Following"), rankName, ci->name);
            const float width = CG_Text_Width_Ext(label, .20f, 0, font);
            const float available = Ccg_WideX(SCREEN_WIDTH)-60;
            const float sx = width > available ? .20f*available/width : .20f;
            CG_Text_Paint_Ext(52, 130, sx, .20f, colorWhite, label, 0, 0,
                              ITEM_TEXTSTYLE_SHADOWED, font);
        }
	}

	return(qtrue);
}


/*
=================
CG_DrawWarmup
=================
*/
static void DrawLegacyReadyPrompt(bool ready) {
    const char *action=ready?"notready":"ready";
    const char *key=BindingFromName(action);
    char prompt[256];
    if(!key||!*key||*key=='(')
        Com_sprintf(prompt,sizeof(prompt),CG_TranslateString(ready?"^*Type ^3\\%s^* in the console to unready":"^*Type ^3\\%s^* in the console to start"),action);
    else
        Com_sprintf(prompt,sizeof(prompt),CG_TranslateString(ready?"^*Press ^3%s^* to unready":"^*Press ^3%s^* to start"),key);
    DrawFrameText("warmup",va(" \n%s\n%s",ready?CG_TranslateString("^2Ready"):" ",prompt),.22f,colorWhite);
}

static void CG_DrawWarmup( void ) {
    XmodHud::ComponentScope hudScope("warmup");
    if(!LegacyMeter()||cg.serverRespawning)return;
    const auto &ps=cg.snap->ps;
    const int team=ps.persistant[PERS_TEAM];
    if(cgs.gamestate==GS_WARMUP||cgs.gamestate==GS_WAITING_FOR_PLAYERS){
        if(cg.demoPlayback||team==TEAM_SPECTATOR||((ps.pm_flags&PMF_FOLLOW)&&!(ps.pm_flags&PMF_LIMBO)))return;
        const bool ready=(ps.eFlags&EF_READY)!=0;
        DrawLegacyReadyPrompt(ready);
    }else if(cgs.gamestate==GS_WARMUP_COUNTDOWN&&cgs.gametype==GT_WOLF_STOPWATCH){
        const bool axis=team==TEAM_AXIS;
        const bool switched=cgs.currentRound==1;
        const bool defending=axis==(atoi(Info_ValueForKey(CG_ConfigString(CS_MULTI_INFO),"defender"))==0);
        char lines[MAX_STRING_CHARS];
        Com_sprintf(lines,sizeof(lines),"%s %d",CG_TranslateString("STOPWATCH ROUND"),cgs.currentRound+1);
        if(team==TEAM_AXIS||team==TEAM_ALLIES){
            Q_strcat(lines,sizeof(lines),"\n");
            Q_strcat(lines,sizeof(lines),CG_TranslateString(axis?
                (switched?"You have been switched to the Axis team":"You are on the Axis team"):
                (switched?"You have been switched to the Allied team":"You are on the Allied team")));
            if(switched){
                Q_strcat(lines,sizeof(lines),"\n");
                Q_strcat(lines,sizeof(lines),CG_TranslateString(!defending?"Try to beat the clock!":
                    axis?"Keep the Allies from beating the clock!":"Keep the Axis from beating the clock!"));
            }
        }
        DrawFrameText("warmup",lines,.22f,colorWhite);
    }
}

//==================================================================================

/*
=================
CG_DrawFlashFade
=================
*/
static void CG_DrawFlashFade( void ) {
	static int lastTime;
	int elapsed, time;
	vec4_t col;
    const int flags = cg.snap->ps.powerups[PW_BLACKOUT];
    const int blackout = cg.mvTotalClients > 0 ? (flags & BLACKOUT_ADMIN) : flags;
    const bool fBlackout = blackout != 0;

	if (cgs.fadeStartTime + cgs.fadeDuration < cg.time) {
		cgs.fadeAlphaCurrent = cgs.fadeAlpha;
	} else if (cgs.fadeAlphaCurrent != cgs.fadeAlpha) {
		elapsed = (time = trap_Milliseconds()) - lastTime;	// we need to use trap_Milliseconds() here since the cg.time gets modified upon reloading
		lastTime = time;
		if (elapsed < 500 && elapsed > 0) {
			if (cgs.fadeAlphaCurrent > cgs.fadeAlpha) {
				cgs.fadeAlphaCurrent -= ((float)elapsed/(float)cgs.fadeDuration);
				if (cgs.fadeAlphaCurrent < cgs.fadeAlpha)
					cgs.fadeAlphaCurrent = cgs.fadeAlpha;
			} else {
				cgs.fadeAlphaCurrent += ((float)elapsed/(float)cgs.fadeDuration);
				if (cgs.fadeAlphaCurrent > cgs.fadeAlpha)
					cgs.fadeAlphaCurrent = cgs.fadeAlpha;
			}
		}
	}

	// OSP - ugh, have to inform the ui that we need to remain blacked out (or not)
    if (int_ui_blackout.integer != blackout)
        trap_Cvar_Set("ui_blackout", va("%d", blackout));

	// now draw the fade
	if(cgs.fadeAlphaCurrent > 0.0 || fBlackout) {
		VectorClear( col );
		col[3] = (fBlackout) ? 1.0f : cgs.fadeAlphaCurrent;
		CG_FillRect( -10, -10, Ccg_WideX(SCREEN_WIDTH) + 10, SCREEN_HEIGHT + 10, col );

		//bani - #127 - bail out if we're a speclocked spectator with cg_draw2d = 0
		if( cgs.clientinfo[ cg.clientNum ].team == TEAM_SPECTATOR && !cg_draw2D.integer ) {
			return;
		}

		// OSP - Show who is speclocked
		if(fBlackout) {
			int i, nOffset = 90;
			char *str, *format = "The %s team is speclocked!";
			char *teams[TEAM_NUM_TEAMS] = { "??", "AXIS", "ALLIES", "???" };
			float color[4] = { 1, 1, 0, 1 };

			for(i=TEAM_AXIS; i<=TEAM_ALLIES; i++) {
				if(cg.snap->ps.powerups[PW_BLACKOUT] & i) {
					str = va(format, teams[i]);
                    if (cg_uiStyle.integer)
                        CG_DrawHudText(INFOTEXT_STARTX, nOffset, str, .18f, color, qtrue);
                    else
                        CG_DrawStringExt(INFOTEXT_STARTX, nOffset, str, color, qtrue, qfalse, 10, 10, 0);
					nOffset += 12;
				}
			}
		}
	}
}



/*
==============
CG_DrawFlashZoomTransition
	hide the snap transition from regular view to/from zoomed

  FIXME: TODO: use cg_fade?
==============
*/
static void CG_DrawFlashZoomTransition(void) {
	vec4_t	color;
	float	frac;
	int		fadeTime;

	if (!cg.snap)
		return;

	if( BG_PlayerMounted( cg.snap->ps.eFlags ) ) {
		// don't draw when on mg_42
		// keep the timer fresh so when you remove yourself from the mg42, it'll fade
		cg.zoomTime = cg.time;
		return;
	}

	if( cg.renderingThirdPerson ) {
		return;
	}

	fadeTime = 400;

	frac = cg.time - cg.zoomTime;

	if(frac < fadeTime) {
		frac = frac/(float)fadeTime;
		Vector4Set( color, 0, 0, 0, 1.0f - frac );
		CG_FillRect( -10, -10, Ccg_WideX(SCREEN_WIDTH) + 10, SCREEN_HEIGHT + 10, color );
	}
}



/*
=================
CG_DrawFlashDamage
=================
*/
static void CG_DrawFlashDamage( void ) {
	vec4_t		col;
	float		redFlash;

	if (!cg.snap)
		return;

	if (cg.v_dmg_time > cg.time) {
		redFlash = fabs(cg.v_dmg_pitch * ((cg.v_dmg_time - cg.time) / DAMAGE_TIME));

		// blend the entire screen red
		if (redFlash > 5)
			redFlash = 5;

		VectorSet( col, 0.2, 0, 0 );
		col[3] =  0.7 * (redFlash/5.0) * ((cg_bloodFlash.value > 1.0) ? 1.0 :
												(cg_bloodFlash.value < 0.0) ? 0.0 :
																			  cg_bloodFlash.value);

		CG_FillRect( -10, -10, Ccg_WideX(SCREEN_WIDTH) + 10, SCREEN_HEIGHT + 10, col );
	}
}


/*
=================
CG_DrawFlashFire
=================
*/
static void CG_DrawFlashFire( void ) {
	vec4_t		col={1,1,1,1};
	float		alpha, max, f;

	if (!cg.snap)
		return;

	if ( cg.renderingThirdPerson ) {
		return;
	}

	if (!cg.snap->ps.onFireStart) {
		cg.v_noFireTime = cg.time;
		return;
	}

	alpha = (float)((FIRE_FLASH_TIME-1000) - (cg.time - cg.snap->ps.onFireStart))/(FIRE_FLASH_TIME-1000);
	if (alpha > 0) {
		if (alpha >= 1.0) {
			alpha = 1.0;
		}

		// fade in?
		f = (float)(cg.time - cg.v_noFireTime)/FIRE_FLASH_FADEIN_TIME;
		if (f >= 0.0 && f < 1.0)
			alpha = f;

		max = 0.5 + 0.5*sin((float)((cg.time/10)%1000)/1000.0);
		if (alpha > max)
			alpha = max;
		col[0] = alpha;
		col[1] = alpha;
		col[2] = alpha;
		col[3] = alpha;
		trap_R_SetColor( col );
		CG_DrawPic( -10, -10, Ccg_WideX(SCREEN_WIDTH) + 10, SCREEN_HEIGHT + 10, cgs.media.viewFlashFire[(cg.time/50)%16] );
		trap_R_SetColor( NULL );

		trap_S_AddLoopingSound( cg.snap->ps.origin, vec3_origin, cgs.media.flameSound, (int)(255.0*alpha), 0 );
		trap_S_AddLoopingSound( cg.snap->ps.origin, vec3_origin, cgs.media.flameCrackSound, (int)(255.0*alpha), 0 );
	} else {
		cg.v_noFireTime = cg.time;
	}
}



/*
==============
CG_DrawFlashBlendBehindHUD
	screen flash stuff drawn first (on top of world, behind HUD)
==============
*/
static void CG_DrawFlashBlendBehindHUD(void) {
	CG_DrawFlashZoomTransition();
	CG_DrawFlashFade();
}


/*
=================
CG_DrawFlashBlend
	screen flash stuff drawn last (on top of everything)
=================
*/
static void CG_DrawFlashBlend( void ) {
	// Gordon: no flash blends if in limbo or spectator, and in the limbo menu
	if( (cg.snap->ps.pm_flags & PMF_LIMBO || cgs.clientinfo[cg.clientNum].team == TEAM_SPECTATOR) && cg.showGameView ) {
		return;
	}

	CG_DrawFlashFire();
	CG_DrawFlashDamage();
}

/*
=================
CG_WorldCoordToScreenCoordFloat

Projects a 3D world point to 2D screen coordinates.
Returns qtrue if the point is in front of the camera.
=================
*/
static qboolean CG_WorldCoordToScreenCoordFloat( vec3_t point, float *x, float *y ) {
	vec3_t trans;
	float  xc, yc;
	float  px, py;
	float  z;

	px = tanf( DEG2RAD( cg.refdef.fov_x ) * 0.5f );
	py = tanf( DEG2RAD( cg.refdef.fov_y ) * 0.5f );

	VectorSubtract( point, cg.refdef.vieworg, trans );

	xc = 640.0f * 0.5f;
	yc = 480.0f * 0.5f;

	z = DotProduct( trans, cg.refdef.viewaxis[0] );
	if ( z < 0.1f )
		return qfalse;

	px *= z;
	py *= z;
	if ( px == 0.f || py == 0.f )
		return qfalse;

	*x = xc - ( DotProduct( trans, cg.refdef.viewaxis[1] ) * xc ) / px;
	*y = yc - ( DotProduct( trans, cg.refdef.viewaxis[2] ) * yc ) / py;
	*x = Ccg_WideX( *x );

	return qtrue;
}

/*
=================
CG_DrawObjectiveIndicators / CG_WorldCoordToScreenCoordForObjective constants
=================
*/
#define OBJIND_UNITS_PER_METER   52.5f
#define OBJIND_DIST_TEXT_MIN     0.12f
#define OBJIND_DIST_TEXT_MAX     0.20f
#define OBJIND_EDGE_MARGIN       18.0f  // px from screen border for edge-pinned indicators

/*
=================
CG_WorldCoordToScreenCoordForObjective

Like CG_WorldCoordToScreenCoordFloat but also handles objectives that are behind
the camera:
 - In front (z > 0):  normal projection, result clamped to screen edge with margin.
 - Behind  (z <= 0):  the 2D screen-plane direction to the objective is used to
                      find the screen-edge intersection, so the icon always appears
                      on the correct edge (e.g. behind-left â†’ left edge).
Sets *onEdge = qtrue when the result was clamped/pinned to a screen border.
When *onEdge is true the caller should skip distance text (it would be misleading
on an edge arrow).
Returns qfalse only when the vector is degenerate (player standing inside entity).
=================
*/

static qboolean CG_WorldCoordToScreenCoordForObjective( vec3_t point, float *x, float *y, qboolean *onEdge ) {
	vec3_t trans;
	float  xc, yc, screenW;
	float  px, py, z;

	px = tanf( DEG2RAD( cg.refdef.fov_x ) * 0.5f );
	py = tanf( DEG2RAD( cg.refdef.fov_y ) * 0.5f );
	if ( px == 0.f || py == 0.f )
		return qfalse;

	VectorSubtract( point, cg.refdef.vieworg, trans );
	if ( VectorLength( trans ) < 0.1f )
		return qfalse;

	xc      = 640.0f * 0.5f;
	yc      = 480.0f * 0.5f;
	screenW = Ccg_WideX( 640.0f );
	*onEdge = qfalse;

	z = DotProduct( trans, cg.refdef.viewaxis[0] );

	if ( z > 0.1f ) {
		// Normal in-front projection
		*x = Ccg_WideX( xc - ( DotProduct( trans, cg.refdef.viewaxis[1] ) * xc ) / ( px * z ) );
		*y = yc           - ( DotProduct( trans, cg.refdef.viewaxis[2] ) * yc ) / ( py * z );
	} else {
		// Behind camera: derive direction from the 2D screen-plane components.
		// viewaxis[1] points LEFT, viewaxis[2] points UP.
		// Map to screen-right/down: dx = -(left), dy = -(up)
		float s   = DotProduct( trans, cg.refdef.viewaxis[1] );
		float u   = DotProduct( trans, cg.refdef.viewaxis[2] );
		float dx  = -s;
		float dy  = -u;
		float len = sqrtf( dx * dx + dy * dy );

		if ( len < 0.01f ) {
			// Directly behind with no lateral offset: default to bottom-centre
			*x = screenW * 0.5f;
			*y = 480.0f - OBJIND_EDGE_MARGIN;
			*onEdge = qtrue;
			return qtrue;
		}

		dx /= len;
		dy /= len;

		// Find the t that first hits the horizontal or vertical screen edge
		float hHalf = screenW * 0.5f - OBJIND_EDGE_MARGIN;
		float vHalf = yc - OBJIND_EDGE_MARGIN;
		float tx    = ( fabsf( dx ) > 0.001f ) ? hHalf / fabsf( dx ) : 1e9f;
		float ty    = ( fabsf( dy ) > 0.001f ) ? vHalf / fabsf( dy ) : 1e9f;
		float t     = ( tx < ty ) ? tx : ty;

		*x = screenW * 0.5f + t * dx;
		*y = 480.0f  * 0.5f + t * dy;
		*onEdge = qtrue;
		return qtrue;
	}

	// Clamp in-front coords that project outside the viewport
	{
		float xmin = OBJIND_EDGE_MARGIN, xmax = screenW - OBJIND_EDGE_MARGIN;
		float ymin = OBJIND_EDGE_MARGIN, ymax = 480.0f - OBJIND_EDGE_MARGIN;
		if ( *x < xmin ) { *x = xmin; *onEdge = qtrue; }
		if ( *x > xmax ) { *x = xmax; *onEdge = qtrue; }
		if ( *y < ymin ) { *y = ymin; *onEdge = qtrue; }
		if ( *y > ymax ) { *y = ymax; *onEdge = qtrue; }
	}

	return qtrue;
}

/*
=================
CG_DrawObjectiveIndicators

Draws world-space icons for active objectives (explosives, constructibles, tanks,
capture points). Icons are shown through walls at reduced alpha, and at full alpha
when in line of sight. Set cg_objectiveIndicatorMaxDist > 0 to limit visibility range.
Indicators are hidden within 1 metre of the player. When an objective is behind the
player the icon is pinned to the nearest screen edge.
=================
*/

static void CG_DrawObjectiveIndicators( void ) {
    if(XmodHud::EditorActive())return;
	int           num;
	centity_t     *cent;
	float         sx, sy;
	float         alpha, size;
	vec4_t        color;
	qhandle_t     icon;
	trace_t       trace;
	int           playerTeam;
	float         dist;
	float         maxDist;
	vec3_t        dir;
	int           eType;
	int           objTeam;
	char          distStr[16];
	float         textScale;
	float         textW;
	qboolean      onEdge;

	if ( !cg.snap )
		return;

	playerTeam = cg.snap->ps.persistant[PERS_TEAM];
	if ( playerTeam != TEAM_AXIS && playerTeam != TEAM_ALLIES )
		return;

	maxDist = cg_objectiveIndicatorMaxDist.value;

	for ( num = 0; num < cg.snap->numEntities; num++ ) {
		cent = &cg_entities[cg.snap->entities[num].number];
		eType = cent->currentState.eType;

		if ( eType != ET_EXPLOSIVE_INDICATOR &&
		     eType != ET_CONSTRUCTIBLE_INDICATOR &&
		     eType != ET_TANK_INDICATOR &&
		     eType != ET_TANK_INDICATOR_DEAD &&
		     eType != ET_TRAP &&
		     eType != ET_WOLF_OBJECTIVE ) {
			continue;
		}

		// Distance check
		VectorSubtract( cent->lerpOrigin, cg.refdef.vieworg, dir );
		dist = VectorLength( dir );
		// Hide when closer than 1 metre â€” the icon would just clutter the screen
		if ( dist < OBJIND_UNITS_PER_METER )
			continue;
		if ( maxDist > 0.f && dist > maxDist )
			continue;

		if ( !CG_WorldCoordToScreenCoordForObjective( cent->lerpOrigin, &sx, &sy, &onEdge ) )
			continue;

		// Determine icon per objective type
		if ( eType == ET_WOLF_OBJECTIVE || eType == ET_TRAP ) {
			// Capture-and-Hold checkpoint flag. WCP_ANIM_* states in s.frame:
			//   0 = NOFLAG (neutral)   1/3/7 = axis owns   2/4/8 = allies owns
			//   5/6 = transitioning (both can capture)
			int frame = cent->currentState.frame;
			if ( frame == 1 || frame == 3 || frame == 7 ) {
				objTeam = TEAM_AXIS;
			} else if ( frame == 2 || frame == 4 || frame == 8 ) {
				objTeam = TEAM_ALLIES;
			} else {
				objTeam = TEAM_FREE;   // neutral / transitioning
			}
			if ( objTeam == TEAM_FREE ) {
				icon = cgs.media.objectiveIndicatorRegroupShader;  // neutral: go capture
			} else if ( objTeam == playerTeam ) {
				icon = cgs.media.objectiveIndicatorDefendShader;   // ours: defend it
			} else {
				icon = cgs.media.objectiveIndicatorAttackShader;   // enemy holds: go take it
			}
		} else if ( eType == ET_TANK_INDICATOR_DEAD ) {
			// Destroyed tank: only relevant to same-team engineers (repair it).
			if ( (int)cent->currentState.teamNum != playerTeam ) {
				continue;  // nothing actionable for the enemy
			}
			icon = cgs.media.objectiveIndicatorConstructShader;  // repair/rebuild
		} else if ( eType == ET_TANK_INDICATOR ) {
			if ( (int)cent->currentState.teamNum == playerTeam ) {
				icon = cgs.media.objectiveIndicatorEscortShader;   // escort our tank
			} else {
				icon = cgs.media.objectiveIndicatorDestroyShader;  // destroy enemy tank
			}
		} else if ( eType == ET_CONSTRUCTIBLE_INDICATOR ) {
			if ( (int)cent->currentState.teamNum == playerTeam ) {
				icon = cgs.media.objectiveIndicatorConstructShader; // build/repair ours
			} else {
				icon = cgs.media.objectiveIndicatorDestroyShader;   // blow up theirs
			}
		} else {
			// ET_EXPLOSIVE_INDICATOR: teamNum = team that OWNS the targeted constructible.
			// If it's ours â†’ enemy placed dynamite on our objective â†’ DEFUSE it.
			// If it's theirs â†’ our team placed dynamite on their objective â†’ press the attack.
			if ( (int)cent->currentState.teamNum == playerTeam ) {
				// Enemy placed dynamite on our objective â€” defuse it
				icon = cgs.media.objectiveIndicatorDefendShader;
			} else {
				// Our team placed dynamite on enemy objective â€” keep attacking
				icon = cgs.media.objectiveIndicatorAttackShader;
			}
		}

		// Line-of-sight trace: full alpha if visible, reduced if through wall
		CG_Trace( &trace, cg.refdef.vieworg, NULL, NULL, cent->lerpOrigin, -1, CONTENTS_SOLID );
		alpha = ( trace.fraction >= 1.0f ) ? 1.0f : 0.35f;

		// Distance-based scale: base 18px, clamped [10, 24]
		size = 18.0f * ( 300.0f / ( dist > 1.0f ? dist : 1.0f ) );
		if ( size < 10.0f ) size = 10.0f;
		if ( size > 24.0f ) size = 24.0f;

		// Subtle pulse
		alpha *= 0.8f + 0.2f * sinf( cg.time * 0.003f );

		color[0] = 1.0f;
		color[1] = 1.0f;
		color[2] = 1.0f;
		color[3] = alpha;

		trap_R_SetColor( color );
		CG_DrawPic( sx - size * 0.5f, sy - size * 0.5f, size, size, icon );
		trap_R_SetColor( NULL );

		// Distance label below the icon â€” only when cvar >= 2 and not edge-pinned
		if ( cg_drawObjectiveIndicators.integer >= 2 && !onEdge ) {
			Com_sprintf( distStr, sizeof( distStr ), "%im", (int)( dist / OBJIND_UNITS_PER_METER + 0.5f ) );
			textScale = size * 0.011f;   // scale text proportionally to icon
			if ( textScale < OBJIND_DIST_TEXT_MIN ) textScale = OBJIND_DIST_TEXT_MIN;
			if ( textScale > OBJIND_DIST_TEXT_MAX ) textScale = OBJIND_DIST_TEXT_MAX;
			textW = (float)CG_Text_Width_Ext( distStr, textScale, 0, &cgs.media.limboFont2 );
			color[3] = alpha;
			// +8px gap below icon bottom so text doesn't overlap with the icon
			CG_Text_Paint_Ext( sx - textW * 0.5f, sy + size * 0.5f + 8.0f, textScale, textScale, color, distStr, 0, 0, ITEM_TEXTSTYLE_SHADOWED, &cgs.media.limboFont2 );
		}
	}
}

// NERVE - SMF
/*
=================
CG_DrawObjectiveInfo
=================
*/
#define OID_LEFT	10
#define OID_TOP		360

void CG_ObjectivePrint( const char *str, int charWidth ) {
	char	*s;
	int		i, len;						// NERVE - SMF
	qboolean neednewline = qfalse;		// NERVE - SMF

	if( cg.centerPrintTime ) {
		return;
	}

	s = CG_TranslateString( str );

	Q_strncpyz( cg.oidPrint, s, sizeof(cg.oidPrint) );

	// NERVE - SMF - turn spaces into newlines, if we've run over the linewidth
	len = strlen( cg.oidPrint );
	for ( i = 0; i < len; i++ ) {

		// NOTE: subtract a few chars here so long words still get displayed properly
		if ( i % ( CP_LINEWIDTH - 20 ) == 0 && i > 0 )
			neednewline = qtrue;
		if ( cg.oidPrint[i] == ' ' && neednewline ) {
			cg.oidPrint[i] = '\n';
			neednewline = qfalse;
		}
	}
	// -NERVE - SMF

	cg.oidPrintTime = cg.time;
	cg.oidPrintY = OID_TOP;
	cg.oidPrintCharWidth = charWidth;

	// count the number of lines for oiding
	cg.oidPrintLines = 1;
	s = cg.oidPrint;
	while( *s ) {
		if (*s == '\n')
			cg.oidPrintLines++;
		s++;
	}
}

static void CG_DrawObjectiveInfo( void ) {
    XmodHud::ComponentScope hudScope("objective_text");
	char	*start;
	int		l;
	int		x, y, w,h;
	int		x1, y1, x2, y2;
	float	*color;
	vec4_t	backColor;
	backColor[0] = 0.2f;
	backColor[1] = 0.2f;
	backColor[2] = 0.2f;
	backColor[2] = 1.f;

	if ( !cg.oidPrintTime ) {
		return;
	}

	color = CG_FadeColor( cg.oidPrintTime, 250 );
	if ( !color ) {
		cg.oidPrintTime = 0;
		return;
	}

    if(LegacyMeter()&&cgs.clientinfo[cg.clientNum].shoutcaster)return;
    if(DrawFrameText("objective_text",cg.oidPrint,.22f,color))return;
	trap_R_SetColor( color );

	start = cg.oidPrint;

// JPW NERVE
	//	y = cg.oidPrintY - cg.oidPrintLines * BIGCHAR_HEIGHT / 2;
	y = 400 - cg.oidPrintLines*BIGCHAR_HEIGHT/2; 

	x1 = (Ccg_WideX(SCREEN_WIDTH) / 2) - 1;
	y1 = y - 2;
	x2 = (Ccg_WideX(SCREEN_WIDTH) / 2) + 1;
// jpw

	// first just find the bounding rect
	while ( 1 ) {
		char linebuffer[1024];

		for ( l = 0; l < CP_LINEWIDTH; l++ ) {
			if ( !start[l] || start[l] == '\n' ) {
				break;
			}
			linebuffer[l] = start[l];
		}
		linebuffer[l] = 0;

		w = cg_uiStyle.integer ? CG_HudTextWidth(linebuffer, Com_Clamp(.18f, .28f, cg.oidPrintCharWidth*.025f))+10 : cg.oidPrintCharWidth * CG_DrawStrlen(linebuffer)+10;
// JPW NERVE
		if ((Ccg_WideX(SCREEN_WIDTH) / 2) - w/2 < x1) {
			x1 = (Ccg_WideX(SCREEN_WIDTH) / 2) - w/2;
			x2 = (Ccg_WideX(SCREEN_WIDTH) / 2) + w/2;
		}

/*
		if ( x1 + w > x2 )
			x2 = x1 + w;
*/
		x = (Ccg_WideX(SCREEN_WIDTH) / 2) - w/2;
// jpw
		y += int(cg.oidPrintCharWidth * 1.5);

		while ( *start && ( *start != '\n' ) ) {
			start++;
		}
		if ( !*start ) {
			break;
		}
		start++;
	}

	x2 = x2 + 4;
	y2 = y - int(cg.oidPrintCharWidth * 1.5) + 4;

	h = y2 - y1; // JPW NERVE

	VectorCopy( color, backColor );
	backColor[3] = 0.5 * color[3];
	trap_R_SetColor( backColor );

    if (cg_uiStyle.integer) {
        CG_GetHudBackgroundColor(backColor); backColor[3] *= color[3];
        CG_FillRect(x1, y1, x2-x1, y2-y1, backColor);
    } else
        CG_DrawPic(x1, y1, x2-x1, y2-y1, cgs.media.teamStatusBar);

	VectorSet( backColor, 0, 0, 0 );
	CG_DrawRect( x1, y1, x2 - x1, y2 - y1, 1, backColor );

	trap_R_SetColor( color );

	// do the actual drawing
	start = cg.oidPrint;
//	y = cg.oidPrintY - cg.oidPrintLines * BIGCHAR_HEIGHT / 2;
	y = 400 - cg.oidPrintLines*BIGCHAR_HEIGHT/2; // JPW NERVE


	while ( 1 ) {
		char linebuffer[1024];

		for ( l = 0; l < CP_LINEWIDTH; l++ ) {
			if ( !start[l] || start[l] == '\n' ) {
				break;
			}
			linebuffer[l] = start[l];
		}
		linebuffer[l] = 0;

		w = cg_uiStyle.integer ? CG_HudTextWidth(linebuffer, Com_Clamp(.18f, .28f, cg.oidPrintCharWidth*.025f)) : cg.oidPrintCharWidth * CG_DrawStrlen(linebuffer);
		if ( x1 + w > x2 )
			x2 = x1 + w;

		x = (Ccg_WideX(SCREEN_WIDTH) / 2) - w/2; // JPW NERVE

        if (cg_uiStyle.integer)
            CG_DrawHudText(Ccg_WideX(SCREEN_WIDTH)*.5f, y, linebuffer,
                           Com_Clamp(.18f, .28f, cg.oidPrintCharWidth*.025f), color, qfalse, true);
        else
            CG_DrawStringExt(x, y, linebuffer, color, qfalse, qtrue,
                            cg.oidPrintCharWidth, (int)(cg.oidPrintCharWidth*1.5), 0);

		y += int(cg.oidPrintCharWidth * 1.5);

		while ( *start && ( *start != '\n' ) ) {
			start++;
		}
		if ( !*start ) {
			break;
		}
		start++;
	}

	trap_R_SetColor( NULL );
}

//==================================================================================

void CG_DrawTimedMenus() {
	if (cg.voiceTime) {
		int t = cg.time - cg.voiceTime;
		if ( t > 2500 ) {
			Menus_CloseByName("voiceMenu");
			trap_Cvar_Set("cl_conXOffset", "0");
			cg.voiceTime = 0;
		}
	}
}

/*
=================
CG_Fade
=================
*/
void CG_Fade( int r, int g, int b, int a, int time, int duration ) {

	// incorporate this into the current fade scheme

	cgs.fadeAlpha = (float)a / 255.0f;
	cgs.fadeStartTime = time;
	cgs.fadeDuration = duration;

	if (cgs.fadeStartTime + cgs.fadeDuration <= cg.time) {
		cgs.fadeAlphaCurrent = cgs.fadeAlpha;
	}
	return;


	if ( time <= 0 ) {	// do instantly
		cg.fadeRate = 1;
		cg.fadeTime = cg.time - 1;	// set cg.fadeTime behind cg.time so it will start out 'done'
	} else {
		cg.fadeRate = 1.0f / time;
		cg.fadeTime = cg.time + time;
	}

	cg.fadeColor2[ 0 ] = ( float )r / 255.0f;
	cg.fadeColor2[ 1 ] = ( float )g / 255.0f;
	cg.fadeColor2[ 2 ] = ( float )b / 255.0f;
	cg.fadeColor2[ 3 ] = ( float )a / 255.0f;
}

/*
=================
CG_ScreenFade
=================
*/
static void CG_ScreenFade( void ) {
	int		msec;
	int		i;
	float	t, invt;
	vec4_t	color;

	if ( !cg.fadeRate ) {
		return;
	}

	msec = cg.fadeTime - cg.time;
	if ( msec <= 0 ) {
		cg.fadeColor1[ 0 ] = cg.fadeColor2[ 0 ];
		cg.fadeColor1[ 1 ] = cg.fadeColor2[ 1 ];
		cg.fadeColor1[ 2 ] = cg.fadeColor2[ 2 ];
		cg.fadeColor1[ 3 ] = cg.fadeColor2[ 3 ];

		if ( !cg.fadeColor1[ 3 ] ) {
			cg.fadeRate = 0;
			return;
		}

		CG_FillRect( 0, 0, Ccg_WideX(SCREEN_WIDTH), SCREEN_HEIGHT, cg.fadeColor1 );

	} else {
		t = ( float )msec * cg.fadeRate;
		invt = 1.0f - t;

		for( i = 0; i < 4; i++ ) {
			color[ i ] = cg.fadeColor1[ i ] * t + cg.fadeColor2[ i ] * invt;
		}

		if ( color[ 3 ] ) {
			CG_FillRect( 0, 0, Ccg_WideX(SCREEN_WIDTH), SCREEN_HEIGHT, color );
		}
	}
}

#if 0 // rain - unused
// JPW NERVE
void CG_Draw2D2(void) {
	qhandle_t weapon;

	trap_R_SetColor( NULL );

	CG_DrawPic( 0,480, Ccg_WideX(SCREEN_WIDTH), -70, cgs.media.hud1Shader );

	if(!BG_PlayerMounted(cg.snap->ps.eFlags) ) {
		switch (cg.snap->ps.weapon) {
		case WP_COLT:
		case WP_LUGER:
			weapon = cgs.media.hud2Shader;
			break;
		case WP_KNIFE:
			weapon = cgs.media.hud5Shader;
			break;
		default:
			weapon = cgs.media.hud3Shader;
		}
		CG_DrawPic( 220,410, 200,-200,weapon);
	}
}
#endif

static void CG_DrawCompassIcon( float x, float y, float w, float h, vec3_t origin, vec3_t dest, qhandle_t shader ) {
	float angle, pi2 = M_PI * 2;
	vec3_t v1, angles;
	float len;

	VectorCopy( dest, v1 );
	VectorSubtract( origin, v1, v1 );
	len = VectorLength( v1 );
	VectorNormalize( v1 );
	vectoangles( v1, angles );

	if ( v1[0] == 0 && v1[1] == 0 && v1[2] == 0 )
		return;

    const int flags=WidgetStyle("compass",LegacyMeter()?1118:62);
    float offset=XmodHud::ActiveProfile().items[XmodHud::FindComponent("compass")].compass.radius*.01f;
    const bool north=(flags&256)&&!(flags&1024);
    const float yaw = LegacyMeter() ? cg.refdefViewAngles[YAW] : cg.predictedPlayerState.viewangles[YAW];
    angles[YAW]=AngleSubtract(north?90.f:yaw,angles[YAW]);
    angle=(angles[YAW]+90.f)*pi2/360.f;
    if(flags&512)offset=min(offset,.62f);
    if(flags&1)offset/=max(fabsf(cosf(angle)),fabsf(sinf(angle)));

	w /= 2;
	h /= 2;

	x += w;
	y += h;

    x = x + (cos(angle) * w * offset);
    y = y + (sin(angle) * (LegacyMeter()?h:w) * offset);

    len = 1 - min(1.f, len / 2000.f);

    const int size=XmodHud::ActiveProfile().items[XmodHud::FindComponent("compass")].symbols.size;
    w=h=size?float(size):14*len+8;
    x-=w*.5f;y-=h*.5f;

    CG_DrawPic( x, y, w, h, shader );
}

void CG_DrawLegacyAutoMap(const XmodHud::Rect &mask, int flags, float zoomScale);

static void DrawLegacyCompassFace(const XmodHud::Rect &r, int flags, float lastangle) {
    const auto &settings = XmodHud::ActiveProfile().items[XmodHud::FindComponent("compass")].compass;
    const bool square = (flags & 1) != 0;
    const bool decor = (flags & 16) && settings.ring;
    const bool rotateTicks = (flags & 1024) || !(flags & 256);
    const bool rotateDirection = !rotateTicks && (flags & 2048);
    const bool inset = decor || (flags & 64) || !(flags & 512);
    const float dx = inset ? r.w * .125f : .5f, dy = inset ? r.h * .125f : .5f;
    const float x = r.x + dx, y = r.y + dy, w = r.w - dx * 2, h = r.h - dy * 2;
    if (w < 1.f || h < 1.f) return;
    if (square && decor)
        CG_DrawPic(r.x + .5f, r.y + .5f, r.w - 1.f, r.h - 1.f, cgs.media.limboObjectiveBack[2]);
    CG_DrawLegacyAutoMap({x, y, w, h}, flags, settings.zoom * .01f);

    const float yaw = cg.refdefViewAngles[YAW];
    const auto ring = [&](qhandle_t shader, bool rotate, float angle, float pad) {
        const float ax = w * pad, ay = h * pad;
        if (rotate) CG_DrawRotatedPic(x - ax, y - ay, w + ax * 2, h + ay * 2, shader, angle);
        else CG_DrawPic(x - ax, y - ay, w + ax * 2, h + ay * 2, shader);
    };
    if (!square && decor) ring(cgs.media.compassShader, rotateDirection, .25f - lastangle, .125f);
    else if ((flags & 32) && settings.needle && (!square || (flags & 64)))
        ring(cgs.media.compassDirectionShader, rotateDirection,
             square ? (-yaw - 45.f) / 360.f : .25f - lastangle, .125f);
    if (!(flags & 64)) return;
    if (!square) {
        trap_R_SetColor(colorLtGrey);
        ring(decor ? cgs.media.compass2Shader : cgs.media.compassCircleTickShader,
             rotateTicks, lastangle, decor ? .1275f : .125f);
        trap_R_SetColor(nullptr);
        return;
    }

    CG_DrawRect_FixedBorder(x - .75f, y - .75f, w + 1.5f, h + 1.5f, 2, colorLtGrey);
    const char *names[] = {"W","NW","N","NE","E","SE","S","SW"};
    const int first = rotateTicks ? int(floorf((180.f - yaw + 22.5f) / 45.f)) : 0;
    const float scale = w * .0022f;
    auto *font = &cgs.media.limboFont2;
    for (int i = 0; i < 4; ++i) {
        const char *name = names[(first + 2 * i) & 7];
        if (i & 1) {
            const float length = CG_Text_Width_Ext(name, scale, 0, font);
            CG_Text_Paint_Ext(i == 1 ? x + 1.03f * w : x - .03f * w - length,
                              y + .5f * (h + length), scale, scale, colorLtGrey, name,
                              0, 0, ITEM_TEXTSTYLE_SHADOWED, font);
        } else {
            const float by = i ? y + h * 1.03f + CG_Text_Height_Ext(name, scale, 0, font) : y - .03f * h;
            CG_Text_Paint_Centred_Ext(x + .5f * w, by, scale, scale, colorLtGrey, name,
                                      0, 0, ITEM_TEXTSTYLE_SHADOWED, font);
        }
    }
}

static void CG_DrawNewCompass( void ) {
    const auto &profile = XmodHud::ActiveProfile().items[XmodHud::FindComponent("compass")];
    const int flags = WidgetStyle("compass", profile.placement.legacyFrame ? 1118 : 62);
    // Keep the command map out of the edited compass transform.
    if (cgs.autoMapExpanded || cg.time-cgs.autoMapExpandTime<250)
        CG_DrawExpandedAutoMap();
    if (!cg_drawCompass.integer) return;
    XmodHud::ComponentScope hudScope("compass");
	float basex, basey;
	float basew, baseh;
	snapshot_t	*snap;
	float angle;
	static float lastangle = 0;
	static float anglespeed = 0;
	float diff;

	if ( cg.nextSnap && !cg.nextFrameTeleport && !cg.thisFrameTeleport ) {
		snap = cg.nextSnap;
	} else {
		snap = cg.snap;
	}

    // ETLegacy still allows the expanded command map during free flight.
    if (cg.mvTotalClients > 0 || (profile.placement.legacyFrame &&
        snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR && !(snap->ps.pm_flags & PMF_FOLLOW) &&
        !cgs.clientinfo[cg.clientNum].shoutcaster)) return;

	// Arnout: bit larger
    int offset = 16;
    basex = CM_DEFAULT_X - offset;
	basey = CM_DEFAULT_Y - offset;
	basew = CM_DEFAULT_W + offset * 2;
	baseh = CM_DEFAULT_H + offset * 2;

	// Jaybird - Alternate Hud
    if (cg_althud.integer) {
        offset = int(offset * CM_ALT_SCALE);
		basex = CM_ALT_X - offset;
		basey = CM_ALT_Y - offset;
		basew *= CM_ALT_SCALE;
		baseh *= CM_ALT_SCALE;
	}

	// Moving markers and the map key hint must never resize the placement.
    const auto &settings = profile.compass;
    XmodHud::Rect frame;
    const bool custom = profile.placement.legacyFrame && XmodHud::BeginComponentFrame("compass", frame);
    if (custom) {
        basex = frame.x; basey = frame.y; basew = frame.w; baseh = frame.h;
    } else {
        XmodHud::SetCaptureHint("compass",{basex+4,basey+4,basew-8,baseh-8});
        CG_DrawAutoMap(settings.zoom*.01f);
    }

    if (!(flags&128) && cgs.autoMapExpanded ) {
		if( cg.time - cgs.autoMapExpandTime < 100.f ) {
			// Jaybird - Alternate Hud
			if (!cg_althud.integer)
				basey -= ( ( cg.time - cgs.autoMapExpandTime ) / 100.f ) * 128.f;
			else
				basey += ( ( cg.time - cgs.autoMapExpandTime ) / 100.f ) * 128.f;
		} else {
			//basey -= 128.f;
			return;
		}
	} else if(!(flags&128)) {
		if( cg.time - cgs.autoMapExpandTime <= 150.f ) {
			//basey -= 128.f;
			return;
		} else if( ( cg.time - cgs.autoMapExpandTime > 150.f ) && ( cg.time - cgs.autoMapExpandTime < 250.f ) ) {
			// Jaybird - Alternate Hud
			if (!cg_althud.integer)
				basey = ( basey - 128.f ) + ( ( cg.time - cgs.autoMapExpandTime - 150.f ) / 100.f ) * 128.f;
			else
				basey = ( basey + 128.f ) - ( ( cg.time - cgs.autoMapExpandTime - 150.f ) / 100.f ) * 128.f;
		} else {
			rectDef_t compassHintRect = { (float)(Ccg_WideX(SCREEN_WIDTH) - 22), 128.0f, 20.0f, 20.0f };

			if (!custom) CG_DrawKeyHint( &compassHintRect, "+mapexpand" );
		}
	}

    const bool north=(flags&256)&&!(flags&1024);
    const float cx=basex+basew*.5f,cy=basey+baseh*.5f;
    if(!custom&&(flags&16)&&settings.ring&&(flags&1))CG_DrawRect_FixedBorder(basex+4,basey+4,basew-8,baseh-8,1,colorWhite);
    const bool dynamicDirection=north && (flags&2048);
    const bool decorated=(flags&16) && settings.ring && !(flags&1);

    angle = ((custom ? cg.refdefViewAngles[YAW] : cg.predictedPlayerState.viewangles[YAW]) + 180.f) / 360.f - .125f;
	diff = AngleSubtract( angle * 360, lastangle * 360 ) / 360.f;
	anglespeed /= 1.08f;
	anglespeed += diff * 0.01f;
	if( Q_fabs(anglespeed) < 0.00001f ) {
		anglespeed = 0;
	}
	lastangle += anglespeed;
    if (custom) {
        DrawLegacyCompassFace({basex,basey,basew,baseh},flags,lastangle);
    } else {
        if(decorated){
            if(dynamicDirection)CG_DrawRotatedPic(basex+4,basey+4,basew-8,baseh-8,cgs.media.compassShader,-lastangle+.25f);
            else CG_DrawPic(basex+4,basey+4,basew-8,baseh-8,cgs.media.compassShader);
        }
        // Preserve the original Xmod compass for profiles without a custom style.
        const bool stock=WidgetStyle("compass",-1)<0;
        if(decorated && settings.needle && (stock || (flags&64)))
            CG_DrawRotatedPic(basex+4,basey+4,basew-8,baseh-8,cgs.media.compass2Shader,north?0.f:lastangle);
        const float yaw=cg.predictedPlayerState.viewangles[YAW];
        if(!decorated && (flags&64)){
            const char *names[]={"E","N","W","S"};
            for(int i=0;i<24;i++){
                const float a=(i*15.f-(north?90.f:yaw)+90.f)*M_PI/180.f;
                const float x=cx+cosf(a)*basew*.35f,y=cy-sinf(a)*baseh*.35f;
                if((flags&64)&&!(i%6))CG_DrawHudText(x,y-4,names[i/6],.15f,colorWhite,qtrue,true);
                else if(flags&1024)CG_FillRect(x,y,1.3f,1.3f,colorWhite);
            }
        }
        if(!decorated && settings.needle && (flags&32)){
            const float heading=(dynamicDirection?yaw:90.f)*M_PI/180.f;
            for(int j=0;j<6;++j){
                float dx=cosf(heading),dy=-sinf(heading);
                float spread=j*.55f;
                for(int side=-1;side<=1;side+=2)
                    CG_FillRect(cx+dx*(basew*.29f-j)+dy*side*spread,
                                cy+dy*(baseh*.29f-j)-dx*side*spread,1.5f,1.5f,colorWhite);
            }
        }
    }

	if (!settings.markers || cgs.gametype == GT_WOLF_DM) return;

    // Voice chat icons
	for (int i = 0; i < MAX_CLIENTS; i++) {
		centity_t *cent = &cg_entities[i];

		if (cg.predictedPlayerState.clientNum == i || !cgs.clientinfo[i].infoValid || cg.predictedPlayerState.persistant[PERS_TEAM] != cgs.clientinfo[i].team)
			continue;

		// also draw revive icons if cent is dead and player is a medic
		if (cent->voiceChatSpriteTime < cg.time) {
			continue;
		}

		if (cgs.clientinfo[i].health <= 0) {
			// reset
			cent->voiceChatSpriteTime = cg.time;
			continue;
		}

		CG_DrawCompassIcon( basex, basey, basew, baseh, cg.predictedPlayerState.origin, cent->lerpOrigin, cent->voiceChatSprite );
	}

	// Medic revive icons
	if (cg.predictedPlayerState.stats[ STAT_PLAYER_CLASS ] == PC_MEDIC) {
		for (int i = 0; i < snap->numEntities; i++) {
			entityState_t *ent = &snap->entities[i];

			if (ent->eType != ET_PLAYER)
				continue;

			if ((ent->eFlags & EF_DEAD) && ent->number == ent->clientNum) {
				if ( !cgs.clientinfo[ent->clientNum].infoValid || cg.predictedPlayerState.persistant[PERS_TEAM] != cgs.clientinfo[ent->clientNum].team )
					continue;

				CG_DrawCompassIcon( basex, basey, basew, baseh, cg.predictedPlayerState.origin, ent->pos.trBase, cgs.media.medicReviveShader );
			}
		}
	}

	// Fireteam icons
	if (cg_drawBuddies.integer) {
		for (int i = 0; i < snap->numEntities; i++) {
			entityState_t *ent = &snap->entities[i];

			if (ent->eType != ET_PLAYER) {
				continue;
			}

			if (ent->eFlags & EF_DEAD) {
				continue;
			}

			if (!cgs.clientinfo[ent->clientNum].infoValid || cg.predictedPlayerState.persistant[PERS_TEAM] != cgs.clientinfo[ent->clientNum].team) {
				continue;
			}

			if (!CG_IsOnSameFireteam(cg.clientNum, ent->clientNum)) {
				continue;
			}

			CG_DrawCompassIcon( basex, basey, basew, baseh, cg.predictedPlayerState.origin, ent->pos.trBase, cgs.media.buddyShader );
		}

	}

	// Dropped flag (objective item) icons on compass
    if(flags&2){
		int playerTeam = cg.predictedPlayerState.persistant[PERS_TEAM];
		if ( playerTeam == TEAM_AXIS || playerTeam == TEAM_ALLIES ) {
			for (int i = 0; i < snap->numEntities; i++) {
				entityState_t *ent = &snap->entities[i];
				if ( ent->eType != ET_ITEM )
					continue;
				if ( ent->modelindex <= 0 || ent->modelindex >= bg_numItems )
					continue;

				gitem_t *item = &bg_itemlist[ ent->modelindex ];
				if ( item->giType != IT_TEAM )
					continue;

				qhandle_t icon = 0;
				if ( item->giTag == PW_BLUEFLAG ) {
					icon = ( playerTeam == TEAM_AXIS ) ? cgs.media.objectiveBlueShader : cgs.media.objectiveRedShader;
				} else if ( item->giTag == PW_REDFLAG ) {
					icon = ( playerTeam == TEAM_ALLIES ) ? cgs.media.objectiveBlueShader : cgs.media.objectiveRedShader;
				}

				if ( icon ) {
					centity_t *cent2 = &cg_entities[ent->number];
					CG_DrawCompassIcon( basex, basey, basew, baseh, cg.predictedPlayerState.origin, cent2->lerpOrigin, icon );
				}
			}
		}
	}

	// Objective indicator icons on compass
    if (cg_drawObjectiveIndicators.integer && (flags&12)) {
		int playerTeam = cg.predictedPlayerState.persistant[PERS_TEAM];
		if ( playerTeam == TEAM_AXIS || playerTeam == TEAM_ALLIES ) {
			for ( int i = 0; i < snap->numEntities; i++ ) {
				entityState_t *ent2  = &snap->entities[i];
				centity_t     *cent2 = &cg_entities[ent2->number];
				qhandle_t      icon  = 0;
				int            eTeam = (int)ent2->teamNum;

				if(!(flags&((ent2->eType==ET_WOLF_OBJECTIVE||ent2->eType==ET_TANK_INDICATOR||ent2->eType==ET_TANK_INDICATOR_DEAD)?8:4)))continue;
                switch ( ent2->eType ) {
				case ET_EXPLOSIVE_INDICATOR:
					icon = ( eTeam == playerTeam )
					       ? cgs.media.objectiveIndicatorDefendShader
					       : cgs.media.objectiveIndicatorAttackShader;
					break;
				case ET_CONSTRUCTIBLE_INDICATOR:
					icon = ( eTeam == playerTeam )
					       ? cgs.media.objectiveIndicatorConstructShader
					       : cgs.media.objectiveIndicatorDestroyShader;
					break;
				case ET_TANK_INDICATOR:
					icon = ( eTeam == playerTeam )
					       ? cgs.media.objectiveIndicatorEscortShader
					       : cgs.media.objectiveIndicatorDestroyShader;
					break;
				case ET_TANK_INDICATOR_DEAD:
					if ( eTeam == playerTeam )
						icon = cgs.media.objectiveIndicatorConstructShader;
					break;
				case ET_WOLF_OBJECTIVE:
				case ET_TRAP:
				{
					int frame = ent2->frame;
					int objTeam;
					if ( frame == 1 || frame == 3 || frame == 7 )      objTeam = TEAM_AXIS;
					else if ( frame == 2 || frame == 4 || frame == 8 ) objTeam = TEAM_ALLIES;
					else                                                objTeam = TEAM_FREE;
					if ( objTeam == TEAM_FREE )         icon = cgs.media.objectiveIndicatorRegroupShader;
					else if ( objTeam == playerTeam )   icon = cgs.media.objectiveIndicatorDefendShader;
					else                                icon = cgs.media.objectiveIndicatorAttackShader;
					break;
				}
				default:
					break;
				}

				if ( icon )
					CG_DrawCompassIcon( basex, basey, basew, baseh, cg.predictedPlayerState.origin, cent2->lerpOrigin, icon );
			}
		}
	}
}

// HUD counters and clip bars share the same weapon and ammunition snapshot.
static float HudClipFraction(int weapon,int rounds,int reserve,int second) {
    if(weapon<=WP_NONE || weapon>=WP_NUM_WEAPONS || rounds<0)return -1.f;
    float capacity=GetAmmoTableData(weapon)->maxclip;
    float current=rounds;
    if(weapon==WP_M7 || weapon==WP_GPG40){
        capacity=BG_MaxAmmoForWeapon((weapon_t)weapon,cgs.clientinfo[cg.snap->ps.clientNum].skill);
        current=reserve;
    }else if(second>=0){
        current+=second;
        capacity*=2;
    }
    return capacity>0 && current>=0?Com_Clamp(0.f,1.f,current/capacity):-1.f;
}
static float *HudClipColor(float fraction,float *fallback) {
    if(fraction<0 || fraction>.5f)return fallback;
    return fraction<=.3f?colorRed:fraction<=.4f?colorOrange:colorYellow;
}
static int CG_PlayerAmmoValue( int *ammo, int *clips, int *akimboammo ) {
	centity_t		*cent;
	playerState_t	*ps;
	int				weap;
	qboolean		skipammo = qfalse;

	*ammo = *clips = *akimboammo = -1;

	if( cg.snap->ps.clientNum == cg.clientNum )
		cent = &cg.predictedPlayerEntity;
	else
		cent = &cg_entities[cg.snap->ps.clientNum];
	ps = &cg.snap->ps;

	weap = cent->currentState.weapon;

	if (weap<=WP_NONE || weap>=WP_NUM_WEAPONS)
		return WP_NONE;

	switch(weap) {		// some weapons don't draw ammo count text
		case WP_AMMO:
		case WP_BINOCULARS:
		case WP_DYNAMITE:
		case WP_MEDKIT:
		case WP_PLIERS:
		case WP_POISON_GAS:
		case WP_SATCHEL:
		case WP_SATCHEL_DET:
		case WP_SMOKE_BOMB:
		case WP_SMOKE_MARKER:
		case WP_BOMB_ALLIES:
		case WP_BOMB:
			return weap;

		case WP_ADRENALINE_SHARE:
		case WP_FLAMETHROWER:
		case WP_GRENADE_LAUNCHER:
		case WP_GRENADE_PINEAPPLE:
		case WP_LANDMINE:
		case WP_LANDMINE_BBETTY:
		case WP_LANDMINE_PGAS:
		case WP_MEDIC_ADRENALINE:
		case WP_MEDIC_SYRINGE:
		case WP_MOLOTOV:
		case WP_MORTAR:
		case WP_MORTAR_SET:
		case WP_PANZERFAUST:
		case WP_POISON_SYRINGE:
		case WP_TRIPMINE:
			skipammo = qtrue;
			break;

		default:
			break;
	}

	if( cg.snap->ps.eFlags & EF_MG42_ACTIVE || cg.snap->ps.eFlags & EF_MOUNTEDTANK ) {
		return WP_MOBILE_MG42;
	}

	// total ammo in clips
	*clips = cg.snap->ps.ammo[BG_FindAmmoForWeapon( (weapon_t)weap )];

	// current clip
	*ammo = ps->ammoclip[BG_FindClipForWeapon( (weapon_t)weap) ];

	if( BG_IsAkimboWeapon( weap ) ) {
		*akimboammo = ps->ammoclip[BG_FindClipForWeapon( (weapon_t)BG_AkimboSidearm( weap ) )];
	} else {
		*akimboammo = -1;
	}

	switch (weap) {
		case WP_LANDMINE:
		case WP_LANDMINE_BBETTY:
		case WP_LANDMINE_PGAS:
			if( !cgs.gameManager ) {
				*ammo = 0;
			} else {
				if( cgs.clientinfo[ps->clientNum].team == TEAM_AXIS ) {
					*ammo = cgs.gameManager->currentState.otherEntityNum;
				} else {
					*ammo = cgs.gameManager->currentState.otherEntityNum2;
				}
			}
			break;

		case WP_TRIPMINE:
			if( !cgs.gameManager ) {
				*ammo = 0;
			} else {
				if( cgs.clientinfo[ps->clientNum].team == TEAM_AXIS ) {
					*ammo = cgs.gameManager->currentState.effect1Time;
				} else {
					*ammo = cgs.gameManager->currentState.effect2Time;
				}
			}
			break;

		case WP_MORTAR:
		case WP_MORTAR_SET:
		case WP_PANZERFAUST:
			*ammo += *clips;
			break;

		default:
			break;
	}
	
    if (skipammo)
        *clips = -1;

    return weap;
}

// All four meters use the same continuous track. The shaded edge follows the fill.
static void statusGaugeTrack(vec4_t track, float classicAlpha) {
	if (cg_uiStyle.integer) CG_GetHudBackgroundColor(track);
	else Vector4Set(track, 1.f, 1.f, 1.f, classicAlpha);
}

static void drawStatusGauge(const rectDef_t *rect, float fraction, float *fill, const float *track, bool charge = false) {
    XmodHud::ObserveBar(Com_Clamp(0.f,1.f,fraction));
    if(XmodHud::CustomBarFlags(-1)>=0){
        vec4_t low={fill[0]*.45f,fill[1]*.45f,fill[2]*.45f,fill[3]};
        CG_FilledBar(rect->x,rect->y,rect->w,rect->h,(XmodHud::CustomBarFlags(0)&256)?low:fill,fill,track,fraction,0);
        return;
    }
	if (!cg_uiStyle.integer) {
		const int flags = charge ? (1 | 4 | 16) : (1 | 4 | 16 | 64);
		CG_FilledBar(rect->x, rect->y + rect->h * .1f, rect->w, rect->h * .84f, fill, NULL, track, fraction, flags);
		trap_R_SetColor(NULL);
		CG_DrawPic(rect->x, rect->y, rect->w, rect->h, cgs.media.hudSprintBar);
		return;
	}
	const float width = rect->w * .50f;
	const float height = rect->h * .84f;
	const float x = rect->x + (rect->w - width) * .5f;
	const float y = rect->y + rect->h * .10f;
	vec4_t rim;
	CG_GetHudBorderColor(rim);
	CG_FillRect(x - 1, y - 1, width + 2, height + 2, rim);
	CG_FillRect(x, y, width, height, track);

	const float filled = Com_Clamp(0.f, 1.f, fraction) * height;
	if (filled > 0.f) {
		vec4_t shade = { fill[0] * .60f, fill[1] * .60f, fill[2] * .60f, fill[3] };
		CG_FillRectGradient(x, y + height - filled, width, filled, fill, shade, 0);
	}
}

static bool HideLegacyPlayerBar() {
    return LegacyMeter() && (cgs.clientinfo[cg.clientNum].shoutcaster ||
           cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR || cg.snap->ps.stats[STAT_HEALTH] <= 0);
}

static void CG_DrawPlayerHealthBar( rectDef_t *rect ) {
    XmodHud::ComponentScope hudScope("health_bar");
    if (HideLegacyPlayerBar() || cg.snap->ps.stats[STAT_MAX_HEALTH] <= 0) return;
	vec4_t bgcolour;
	statusGaugeTrack(bgcolour, .3f);
	vec4_t colour;
	float frac;

	if(WidgetStyle("health_bar",1)&1)CG_ColorForHealth(colour);else Vector4Copy(colorGreen,colour);
    colour[3] = cg_uiStyle.integer ? .88f : .5f;

	if( cgs.clientinfo[ cg.snap->ps.clientNum ].cls == PC_MEDIC && !cgs.sv_customClassMaxHP ) {
		frac = cg.snap->ps.stats[STAT_HEALTH] / ( (float) cg.snap->ps.stats[STAT_MAX_HEALTH] * 1.12f );
	} else {
		frac = cg.snap->ps.stats[STAT_HEALTH] / (float) cg.snap->ps.stats[STAT_MAX_HEALTH];
	}


	drawStatusGauge(rect, frac, colour, bgcolour);

	trap_R_SetColor( NULL );
	CG_DrawPic( rect->x, rect->y + rect->h + 4, rect->w, rect->w, cgs.media.hudHealthIcon );
}

static void CG_DrawBreathBar( rectDef_t *rect )
{
    XmodHud::ComponentScope hudScope("breath_bar");
    if (HideLegacyPlayerBar()) return;
	float frac = (float)(cg.waterundertime - cg.time) / (float)HOLDBREATHTIME;

	vec4_t bgcolour;
	statusGaugeTrack(bgcolour, .3f);
    vec4_t bgcolour2 =  { 1.f,  0.0f, 0.0f, 0.5f };
    vec4_t clrMid =     { 1.f,  1.f,  1.f,  0.5f };
	vec4_t clrHigh =    { 0.0f,	0.5f, 1.0f, 0.5f };
	vec4_t clrLow =     { 1.0f,	0.0f, 0.0f, 0.5f };
	vec4_t color;

    CG_LerpColor3( clrHigh, clrMid, clrLow, color, frac );

    // Adjust background
    if (frac < 0) {
        CG_LerpColor2(bgcolour2, bgcolour, bgcolour, 0.5f * sin((float)cg.time / 100.f) + 0.5f);
    }

	drawStatusGauge(rect, frac, color, bgcolour);

	trap_R_SetColor( NULL );
	CG_DrawPic( rect->x, rect->y + rect->h + 4, rect->w, rect->w, cgs.media.waterHintShader);
}

static void CG_DrawStaminaBar( rectDef_t *rect ) {
    XmodHud::ComponentScope hudScope("stamina_bar");
    if (HideLegacyPlayerBar()) return;
	vec4_t bgcolour;
	statusGaugeTrack(bgcolour, .3f);
	vec4_t colour =		{	.34f, .79f, .64f, .9f	};
	vec4_t colourlow =	{	1.0f,	0.1f,	0.1f,	0.5f	};
	if (!cg_uiStyle.integer) Vector4Set(colour, .1f, 1.f, .1f, .5f);
	vec_t* color = colour;
	float frac = cg.pmext.sprintTime / (float)SPRINTTIME;

	if( cg.snap->ps.powerups[PW_ADRENALINE] ) {
		if ( cg.snap->ps.pm_flags & PMF_FOLLOW ) {
			Vector4Average( colour, colorWhite, sin(cg.time*.005f), colour);
		} else {
			float msec = cg.snap->ps.powerups[PW_ADRENALINE] - cg.time;

			if( msec < 0 ) {
				msec = 0;
			} else {
				Vector4Average( colour, colorWhite, .5f + sin(.2f * sqrt(msec) * 2 * M_PI) * .5f, colour);
			}
		}
	} else {
		if((WidgetStyle("stamina_bar",1)&1)&&frac<.25f){
			color = colourlow;
		}
	}

	drawStatusGauge(rect, frac, color, bgcolour);

	trap_R_SetColor( NULL );
	CG_DrawPic( rect->x, rect->y + rect->h + 4, rect->w, rect->w, cgs.media.hudSprintIcon);
}

static void CG_DrawWeapRecharge( rectDef_t *rect ) {
    XmodHud::ComponentScope hudScope("charge_bar");
    if (HideLegacyPlayerBar()) return;
    if (cg.snap->ps.persistant[PERS_TEAM] != TEAM_AXIS && cg.snap->ps.persistant[PERS_TEAM] != TEAM_ALLIES) return;
	float barFrac, chargeTime;

	vec4_t bgcolor;
	statusGaugeTrack(bgcolor, .25f);
	vec4_t	color;

	// Draw power bar
	if( cg.snap->ps.stats[ STAT_PLAYER_CLASS ] == PC_ENGINEER ) {
		chargeTime = cg.engineerChargeTime[cg.snap->ps.persistant[PERS_TEAM]-1];
	} else if( cg.snap->ps.stats[ STAT_PLAYER_CLASS ] == PC_MEDIC ) {
		chargeTime = cg.medicChargeTime[cg.snap->ps.persistant[PERS_TEAM]-1];
	} else if( cg.snap->ps.stats[ STAT_PLAYER_CLASS ] == PC_FIELDOPS ) {
		chargeTime = cg.ltChargeTime[cg.snap->ps.persistant[PERS_TEAM]-1];
	} else if( cg.snap->ps.stats[ STAT_PLAYER_CLASS ] == PC_COVERTOPS ) {
		chargeTime = cg.covertopsChargeTime[cg.snap->ps.persistant[PERS_TEAM]-1];
	} else {
		chargeTime = cg.soldierChargeTime[cg.snap->ps.persistant[PERS_TEAM]-1];
	}

	barFrac = chargeTime > 0 ? (float)(cg.time - cg.snap->ps.classWeaponTime) / chargeTime : 1.f;
	if( barFrac > 1.0 ) {
		barFrac = 1.0;
	}

	color[0] = 1.0f;
	color[1] = color[2] = barFrac;
	color[3] = 0.25 + barFrac*0.5;

	drawStatusGauge(rect, barFrac, color, bgcolor, true);

	trap_R_SetColor( NULL );

	// Jaybird - Colored Field Ops recharge.
	if (cgs.clientinfo[LegacyMeter()?cg.snap->ps.clientNum:cg.clientNum].cls == PC_FIELDOPS ) {
		int teamNum = cgs.clientinfo[cg.snap->ps.clientNum].team;
		const char *info = CG_ConfigString(CS_AVAILABLESTRIKES);
		const char *key = teamNum == TEAM_AXIS ? "axis" : "allies";
		const char *available = Info_ValueForKey(info, key);
		if (cg.snap->ps.weapon == WP_BINOCULARS || (cg.snap->ps.eFlags & EF_ZOOMING)) {
			const char *arty = Info_ValueForKey(info, teamNum == TEAM_AXIS ? "axisArty" : "alliesArty");
			if (*arty) available = arty;
		} else if (cg.snap->ps.weapon == WP_SMOKE_MARKER) {
			const char *air = Info_ValueForKey(info, teamNum == TEAM_AXIS ? "axisAir" : "alliesAir");
			if (*air) available = air;
		}
		if (!atoi(available)) {
			color[0] = color[3] = 1.f;
			color[1] = color[2] = 0.f;
			trap_R_SetColor( color );
		}
	}

	CG_DrawPic( rect->x + (rect->w * 0.25f) - 1, rect->y + rect->h + 4, (rect->w * 0.5f) + 2, rect->w + 2, cgs.media.hudPowerIcon );
	trap_R_SetColor(NULL);
}

// Equipment belongs to the displayed snapshot (including followed players).
static void CG_DrawPlayerEquipment(void) {
    XmodHud::ComponentScope hudScope("equipment");
 const playerState_t *ps = &cg.snap->ps;
 const clientInfo_t *ci = &cgs.clientinfo[ps->clientNum];
 const auto &sym=XmodHud::ActiveProfile().items[XmodHud::FindComponent("equipment")].symbols;
 const float size=sym.size?sym.size:18, step=size+sym.gap;
 const float w=sym.vertical?size:size+step*2,h=sym.vertical?size+step*2:size;
 const float x=Ccg_WideX(SCREEN_WIDTH)-28-w,y=SCREEN_HEIGHT-50-h;
 XmodHud::SetCaptureHint("equipment",{x,y,w,h});
 auto drawSlot=[&](int i,const char *path){
    const float d=(sym.reverse?2-i:i)*step;
    CG_DrawPic(x+(sym.vertical?0:d),y+(sym.vertical?d:0),size,size,trap_R_RegisterShaderNoMip(path));
 };
 trap_R_SetColor(NULL);
 if (COM_BitCheck(ps->weapons, WP_BINOCULARS))
  drawSlot(0,"icons/iconw_binoculars_1_select");
 if (!(ps->eFlags & EF_HEADSHOT))
  drawSlot(1,"ui/assets/filter_lives.tga");
 if (ci->skill[SK_EXPLOSIVES_AND_CONSTRUCTION] >= 4 &&
     (ci->cls == PC_ENGINEER || (cvars::bg_skills.ivalue & SBS_ENGI)))
  drawSlot(2,"gfx/flakjacket_axis");
 trap_R_SetColor(NULL);
}

/*
=================
CG_DrawObjectiveStatus
Draw flag/objective status indicator on the left side of the HUD.
Shows flag carrying/drop status via pulsing diamond indicator (ET:Legacy parity).
Objective count numbers are displayed next to the existing flag icons within the diamond.
=================
*/
static void CG_DrawObjectiveStatus( void ) {
    XmodHud::ComponentScope hudScope("objective_status");
	playerState_t *ps = &cg.snap->ps;
	float x = 4;
	float y = SCREEN_HEIGHT - 136;
	float w = 36;
	float h = 36;
	float flagIconWidth        = w * 0.333f;
	float flagIconHeight       = h * 0.222f;
	float flagIconHeightOffset = h * 0.777f;

    const bool sample=XmodHud::IsSamplePass();
    if(!sample&&ps->persistant[PERS_TEAM]==TEAM_SPECTATOR)return;
	if ( !sample && !(cg.flagIndicator & (1 << PW_REDFLAG)) && !(cg.flagIndicator & (1 << PW_BLUEFLAG)) && !(cg.flagIndicator & (1 << PW_NUM_POWERUPS)) )
		return;

	// Pulsing alpha: base 0.67 + amplitude 0.33, period ~1.26s (ET:Legacy parity)
	vec4_t color = { 1.f, 1.f, 1.f, 1.f };
	color[3] *= 0.67f + 0.33f * sin(cg.time / 200.0);
	trap_R_SetColor(color);

	if ( sample || (cg.flagIndicator & (1 << PW_REDFLAG) && cg.flagIndicator & (1 << PW_BLUEFLAG)) || cg.flagIndicator & (1 << PW_NUM_POWERUPS) ) {
		if ( cg.redFlagCounter > 0 && cg.blueFlagCounter > 0 ) {
			CG_DrawPic(x, y, w, h, cgs.media.objectiveBothTEShader);
		} else if ( cg.redFlagCounter > 0 && !cg.blueFlagCounter ) {
			CG_DrawPic(x, y, w, h, ps->persistant[PERS_TEAM] == TEAM_AXIS ? cgs.media.objectiveBothTDShader : cgs.media.objectiveBothDEShader);
		} else if ( !cg.redFlagCounter && cg.blueFlagCounter > 0 ) {
			CG_DrawPic(x, y, w, h, ps->persistant[PERS_TEAM] == TEAM_ALLIES ? cgs.media.objectiveBothTDShader : cgs.media.objectiveBothDEShader);
		} else {
			CG_DrawPic(x, y, w, h, cgs.media.objectiveDroppedShader);
		}
		trap_R_SetColor(NULL);
		color[3] = 1.f;
		trap_R_SetColor(color);
		CG_DrawPic(x, y + flagIconHeightOffset, flagIconWidth, flagIconHeight,
			ps->persistant[PERS_TEAM] == TEAM_AXIS ? cgs.media.axisFlag : cgs.media.alliedFlag);
		CG_DrawPic(x + w - flagIconWidth, y + flagIconHeightOffset, flagIconWidth, flagIconHeight,
			ps->persistant[PERS_TEAM] == TEAM_AXIS ? cgs.media.alliedFlag : cgs.media.axisFlag);
		// Objective count numbers next to each flag
		{
			vec4_t cntClr = { 1.f, 1.f, 1.f, 0.9f };
			int leftCount = ps->persistant[PERS_TEAM] == TEAM_AXIS ? cg.redFlagCounter : cg.blueFlagCounter;
			int rightCount = ps->persistant[PERS_TEAM] == TEAM_AXIS ? cg.blueFlagCounter : cg.redFlagCounter;
			CG_Text_Paint_Ext(x + flagIconWidth + 1, y + flagIconHeightOffset + flagIconHeight, 0.17f, 0.17f, cntClr, va("%i", leftCount), 0, 0, 0, &cgs.media.limboFont1);
			CG_Text_Paint_Ext(x + w + 1, y + flagIconHeightOffset + flagIconHeight, 0.17f, 0.17f, cntClr, va("%i", rightCount), 0, 0, 0, &cgs.media.limboFont1);
		}
		// clear debug/sentinel bit after display (intentional side effect, matches ET:Legacy)
		cg.flagIndicator &= ~(1 << PW_NUM_POWERUPS);
	} else if ( cg.flagIndicator & (1 << PW_REDFLAG) ) {
		if ( cg.redFlagCounter > 0 ) {
			CG_DrawPic(x, y, w, h, ps->persistant[PERS_TEAM] == TEAM_ALLIES ? cgs.media.objectiveTeamShader : cgs.media.objectiveEnemyShader);
		} else {
			CG_DrawPic(x, y, w, h, cgs.media.objectiveDroppedShader);
		}
		trap_R_SetColor(NULL);
		color[3] = 1.f;
		trap_R_SetColor(color);
		CG_DrawPic(x + (ps->persistant[PERS_TEAM] == TEAM_AXIS ? w - flagIconWidth : 0), y + flagIconHeightOffset, flagIconWidth, flagIconHeight, cgs.media.alliedFlag);
		{
			vec4_t cntClr = { 1.f, 1.f, 1.f, 0.9f };
			float flagX = x + (ps->persistant[PERS_TEAM] == TEAM_AXIS ? w - flagIconWidth : 0);
			CG_Text_Paint_Ext(flagX + flagIconWidth + 1, y + flagIconHeightOffset + flagIconHeight, 0.17f, 0.17f, cntClr, va("%i", cg.redFlagCounter), 0, 0, 0, &cgs.media.limboFont1);
		}
	} else if ( cg.flagIndicator & (1 << PW_BLUEFLAG) ) {
		if ( cg.blueFlagCounter > 0 ) {
			CG_DrawPic(x, y, w, h, ps->persistant[PERS_TEAM] == TEAM_AXIS ? cgs.media.objectiveTeamShader : cgs.media.objectiveEnemyShader);
		} else {
			CG_DrawPic(x, y, w, h, cgs.media.objectiveDroppedShader);
		}
		trap_R_SetColor(NULL);
		color[3] = 1.f;
		trap_R_SetColor(color);
		CG_DrawPic(x + (ps->persistant[PERS_TEAM] == TEAM_ALLIES ? w - flagIconWidth : 0), y + flagIconHeightOffset, flagIconWidth, flagIconHeight, cgs.media.axisFlag);
		{
			vec4_t cntClr = { 1.f, 1.f, 1.f, 0.9f };
			float flagX = x + (ps->persistant[PERS_TEAM] == TEAM_ALLIES ? w - flagIconWidth : 0);
			CG_Text_Paint_Ext(flagX + flagIconWidth + 1, y + flagIconHeightOffset + flagIconHeight, 0.17f, 0.17f, cntClr, va("%i", cg.blueFlagCounter), 0, 0, 0, &cgs.media.limboFont1);
		}
	}

	trap_R_SetColor(NULL);
}

static bool HudUnderwater() {
    return (CG_PointContents(cg.refdef.vieworg,-1)&(CONTENTS_WATER|CONTENTS_LAVA|CONTENTS_SLIME))!=0;
}

// Imported Legacy counters are single, uniformly scaled strings. Native
// Xmod layouts retain their own fonts, split suffixes and anchor points.
static bool LegacyCounterFrame(const char *id, XmodHud::Rect &frame) {
    const int index = XmodHud::ActiveComponent();
    return index >= 0 && XmodHud::ActiveProfile().items[index].placement.legacyFrame &&
           XmodHud::BeginComponentFrame(id, frame);
}

void CG_DrawLegacyCounter(const XmodHud::Rect &frame, const char *text, float hardScale, vec4_t color) {
    if (!XmodHud::IsSamplePass() && (cgs.clientinfo[cg.clientNum].shoutcaster ||
        cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR)) return;
    const auto &p = XmodHud::ActiveProfile().items[XmodHud::ActiveComponent()];
    fontInfo_t *font = &cgs.media.legacyHudFont;
    const float scale = hardScale * p.scale;
    const float width = CG_Text_Width_Ext(text, scale, 0, font);
    const float height = CG_Text_Height_Ext(text, scale, 0, font);
    const float freeWidth = max(0.f, frame.w - width);
    const float halfGlyph = CG_Text_Width_Ext("A", scale, 0, font) * .5f;
    const float pad = min(freeWidth * .5f, halfGlyph);
    const float x = p.alignment == 2 ? freeWidth - pad : p.alignment == 0 ? pad : freeWidth * .5f;
    const float baseline = (max(frame.h, height) + height) * .5f;
    CG_Text_Paint_Ext(frame.x + x, frame.y + baseline, scale, scale, color, text,
                      0, 0, ITEM_TEXTSTYLE_SHADOWED, font);
}

static const char *LegacyExperience(int xp, bool suffix) {
    static const char *units[] = {"", "k", "M", "G"};
    float value = float(xp);
    int unit = 0;
    while (value > 10000.f && unit < 3) {
        value /= 1000.f;
        ++unit;
    }
    return va("%g%s%s", roundf(value * 100.f) / 100.f, units[unit], suffix ? " XP" : "");
}

static void DrawHudWeaponIcon(bool sample) {
    XmodHud::ComponentScope scope("weapon_icon");
    rectDef_t rect = {Ccg_WideX(SCREEN_WIDTH) - 82.f, SCREEN_HEIGHT - 48.f, 60.f, 24.f};
    if (!sample) CG_DrawWeapHeat(&rect, HUD_HORIZONTAL);
    const auto &icon = XmodHud::ActiveProfile().items[XmodHud::FindComponent("weapon_icon")];
    XmodHud::Rect frame;
    const bool legacy = LegacyCounterFrame("weapon_icon", frame);
    int alignment = ITEM_ALIGN_RIGHT;
    if (legacy) {
        rect = {frame.x, frame.y, frame.w, frame.h};
        alignment = icon.alignment == 0 ? ITEM_ALIGN_LEFT : icon.alignment == 2 ? ITEM_ALIGN_RIGHT : ITEM_ALIGN_CENTER;
    } else if (icon.symbols.size) {
        const float height = icon.symbols.size;
        rect.x += rect.w - 2.5f * height;
        rect.y += rect.h - height;
        rect.w = 2.5f * height;
        rect.h = height;
    }
    const int flash = WidgetStyle("weapon_icon", legacy ? 1 : XmodHud::StyleDefault("weapon_icon"));
    if (!legacy) XmodHud::SetCaptureHint("weapon_icon", {rect.x, rect.y, rect.w, rect.h});
    if (sample) {
        CG_DrawPlayerWeaponIcon(&rect, qtrue, alignment, (flash & 1) && (cg.time / 800) % 2 ? &colorYellow : &colorWhite);
        trap_R_SetColor(NULL);
        return;
    }
    if((!legacy || !cgs.clientinfo[cg.clientNum].shoutcaster) &&
       (!(flash&2) || cg.predictedPlayerState.grenadeTimeLeft)){
        const int ws=cg.mvTotalClients>0 ? cgs.clientinfo[cg.snap->ps.clientNum].weaponState
                                       : BG_simpleWeaponState(cg.snap->ps.weaponstate);
        vec4_t *ink=&colorWhite;
        if(flash&1){
            if(ws==WSTATE_SWITCH || ws==WSTATE_RELOAD)ink=&colorYellow;
            else if(ws==WSTATE_FIRE)ink=&colorRed;
        }
        CG_DrawPlayerWeaponIcon(&rect,qtrue,alignment,ink);
    }
}

static void DrawHudAmmo(bool sample) {
    XmodHud::ComponentScope scope("ammo");
    // Xmod displays the second pistol first for akimbo, and omits the reserve
    // (or the entire counter) for equipment that does not use it.
    char buffer[32];
    int value = 9, value2 = 60, value3 = -1;
    const int weapon = sample ? WP_MP40 : CG_PlayerAmmoValue(&value, &value2, &value3);
    XmodHud::Rect frame;
    const bool legacy = LegacyCounterFrame("ammo", frame);
	if (value3 >= 0) {
		Com_sprintf(buffer, sizeof(buffer), legacy ? "%i:%i/%i" : "%i|%i/%i", value3, value, value2);
	} else if (value2 >= 0) {
		Com_sprintf(buffer, sizeof(buffer), "%i/%i", value, value2);
	} else if (value >= 0) {
		Com_sprintf(buffer, sizeof(buffer), "%i", value);
	} else {
		buffer[0] = '\0';
	}
	if (buffer[0]) {
        float *ink = (WidgetStyle("ammo") & 1) ?
            HudClipColor(HudClipFraction(weapon, value, value2, value3), colorWhite) : colorWhite;
        if (legacy) {
            CG_DrawLegacyCounter(frame, buffer, .25f, ink);
        } else {
            const float scale = .25f;
            float right = Ccg_WideX(SCREEN_WIDTH) - 22;
            float width = CG_Text_Width_Ext(buffer, scale, 0, &cgs.media.hudAmmoFont);
            CG_Text_Paint_Ext(right - width, SCREEN_HEIGHT - 10, scale, scale, ink,
                              buffer, 0, 0, ITEM_TEXTSTYLE_SHADOWED, &cgs.media.hudAmmoFont);
        }
	}
}

static void CG_DrawPlayerStatus(void) {
    DrawHudWeaponIcon(false);
    DrawHudAmmo(false);

    rectDef_t rect;
// ==
	rect.x = 24;
	rect.y = SCREEN_HEIGHT - 92;
	rect.w = 12;
	rect.h = 72;
	CG_DrawPlayerHealthBar( &rect );
// ==

// ==
	rect.x = 4;
	rect.y = SCREEN_HEIGHT - 92;
	rect.w = 12;
	rect.h = 72;

    if (HudUnderwater())
        CG_DrawBreathBar( &rect );
    else
	    CG_DrawStaminaBar( &rect );
// ==

// ==
	rect.x = Ccg_WideX(SCREEN_WIDTH) - 16;
	rect.y = SCREEN_HEIGHT - 92;
	rect.w = 12;
	rect.h = 72;
	CG_DrawWeapRecharge( &rect );
// ==
}

static void CG_DrawSkillBar( float x, float y, float w, float h, int skill ) {
	int i;
	float blockheight = ( h - 4 ) / 4.0f;
	float draw_y;
	vec4_t colour;
	float x1, y1, w1, h1;

	draw_y = y + h - blockheight;
	for( i = 0; i < 4; i++ ) {
        if (skill >= NUM_SKILL_LEVELS-1)
			Vector4Set( colour, 0.0f, 0.6f, 0.0f, 0.4f );
        else if (i >= skill)
			Vector4Set( colour, 1.0f, 1.0f, 1.0f, 0.15f );
        else
			Vector4Set( colour, 0.0f, 0.0f, 0.0f, 0.4f );

		CG_FillRect( x, draw_y, w, blockheight, colour );

		if( i < skill ) {
			x1 = x;
			y1 = draw_y;
			w1 = w;
			h1 = blockheight;
			CG_AdjustFrom640( &x1, &y1, &w1, &h1 );

			trap_R_DrawStretchPic( x1, y1, w1, h1, 0, 0, 1.f, 0.5f, cgs.media.limboStar_roll );
		}

		CG_DrawRect_FixedBorder( x, draw_y, w, blockheight, 1, colorBlack );
		draw_y -= ( blockheight + 1 );
	}
}

#define SKILL_ICON_SIZE		14

#define SKILLS_X 44
#define SKILLS_Y 20

#define SKILL_BAR_OFFSET	(2*SKILL_BAR_X_INDENT)
#define SKILL_BAR_X_INDENT	0
#define SKILL_BAR_Y_INDENT	6

#define SKILL_BAR_WIDTH		( SKILL_ICON_SIZE - SKILL_BAR_OFFSET )
#define SKILL_BAR_X			( SKILL_BAR_OFFSET + SKILL_BAR_X_INDENT + SKILLS_X )
#define SKILL_BAR_X_SCALE	( SKILL_ICON_SIZE + 2 )
#define SKILL_ICON_X		( SKILL_BAR_OFFSET + SKILLS_X )
#define SKILL_ICON_X_SCALE	( SKILL_ICON_SIZE + 2 )
#define SKILL_BAR_Y			( SKILL_BAR_Y_INDENT - SKILL_BAR_OFFSET - SKILLS_Y )
#define SKILL_BAR_Y_SCALE	( SKILL_ICON_SIZE + 2 )
#define SKILL_ICON_Y		(- ( SKILL_ICON_SIZE + 2 ) - SKILL_BAR_OFFSET - SKILLS_Y )

skillType_t CG_ClassSkillForPosition( clientInfo_t* ci, int pos ) {
	switch( pos ) {
		case 0:
			return BG_ClassSkillForClass(ci->cls);
		case 1:
			return SK_BATTLE_SENSE;
		case 2:
			return SK_LIGHT_WEAPONS;
	}

	return SK_BATTLE_SENSE;
}

static void DrawLegacySkills(const XmodHud::Rect &r, clientInfo_t *ci) {
    if (!XmodHud::IsSamplePass() && cgs.clientinfo[cg.clientNum].shoutcaster) return;
    const auto &p = XmodHud::ActiveProfile().items[XmodHud::ActiveComponent()];
    const int weapon = cg.snap->ps.weapon;
    const bool heavy = BG_PlayerMounted(cg.snap->ps.eFlags) || weapon == WP_PANZERFAUST ||
                       weapon == WP_MORTAR || weapon == WP_MORTAR_SET || weapon == WP_FLAMETHROWER ||
                       weapon == WP_MOBILE_MG42 || weapon == WP_MOBILE_MG42_SET;
    for (int i = 0; i < 3; ++i) {
        const skillType_t skill = i == 2 && ci->cls != PC_SOLDIER && heavy ?
                                  SK_HEAVY_WEAPONS : CG_ClassSkillForPosition(ci, i);
        const int level = ci->skill[skill];
        if (WidgetStyle("skills") & 1) {
            const float row = r.h / 3.f, h = row * .6f, y = r.y + i * row;
            int earned = 0;
            for (int j = 1; j < NUM_SKILL_LEVELS && j <= level; ++j)
                if (skillLevels[skill][j] >= 0) ++earned;
            trap_R_SetColor(colorBlack);
            CG_DrawPic(r.x + r.w * .07f, y + h * .07f, r.w, h, cgs.media.skillPics[skill]);
            trap_R_SetColor(NULL);
            CG_DrawPic(r.x, y, r.w, h, cgs.media.skillPics[skill]);
            const float scale = .25f * p.scale;
            CG_Text_Paint_Centred_Ext(r.x + r.w * .5f, y + row, scale, scale, colorWhite, va("%d", earned),
                                      0, 0, ITEM_TEXTSTYLE_SHADOWED, &cgs.media.legacyHudFont);
            continue;
        }
        // Keep the original three columns and show Xmod's extra skill level
        // when enabled. Disabled intermediate levels have a red background.
        const float side = max(1.f, min(r.h, floorf((r.w - 3.f) / 3.f)));
        const float x = r.x + i * (side + 1.f);
        const int levels = skillLevels[skill][NUM_SKILL_LEVELS - 1] < 0 ? NUM_SKILL_LEVELS - 2 : NUM_SKILL_LEVELS - 1;
        const float block = (r.h - side - levels) / levels;
        for (int j = 1; j <= levels && block > 0; ++j) {
            const float y = r.y + r.h - side - j * (block + 1.f) + 1.f;
            const bool enabled = skillLevels[skill][j] >= 0;
            vec4_t bg = {1.f, 1.f, 1.f, .15f};
            if (!enabled) { bg[1] = bg[2] = 0.f; }
            else if (level >= j) { Vector4Set(bg, 0.f, 0.f, 0.f, .4f); }
            CG_FillRect(x, y, side, block, bg);
            if (enabled && level >= j) CG_DrawPicST(x, y, side, block, 0, 0, 1, .5f, cgs.media.limboStar_roll);
            CG_DrawRect_FixedBorder(x, y, side, block, 1, colorBlack);
        }
        CG_DrawPic(x, r.y + r.h - side, side, side, cgs.media.skillPics[skill]);
    }
}

static void DrawHudHealth(int hp) {
    XmodHud::ComponentScope scope("health");
    float w, h;
    const int hpStyle=WidgetStyle("health",2);
    vec4_t hpColor;
    if(!XmodHud::IsSamplePass() && (hpStyle&1))CG_ColorForHealth(hpColor);else Vector4Copy(colorWhite,hpColor);
    const char *str = va("%i", hp);
    XmodHud::Rect frame;
    if (LegacyCounterFrame("health", frame)) {
        CG_DrawLegacyCounter(frame, (hpStyle & 2) ? va("%i HP", hp) : str, .25f, hpColor);
    } else if (cg_althud.integer == 0) {
        w = CG_Text_Width_Ext(str, .25f, 0, &cgs.media.limboFont1);
        CG_Text_Paint_Ext(Ccg_WideX(SCREEN_WIDTH)-40-w, SCREEN_HEIGHT-82, .25f, .25f,
                         hpColor, str, 0, 0, ITEM_TEXTSTYLE_SHADOWED, &cgs.media.limboFont1);
        if(hpStyle&2)CG_Text_Paint_Ext(Ccg_WideX(SCREEN_WIDTH)-38, SCREEN_HEIGHT-82, .2f, .2f,
                         hpColor, "HP", 0, 0, ITEM_TEXTSTYLE_SHADOWED, &cgs.media.limboFont1);
    }
	else {
		w = CG_Text_Width_Ext( str, 0.2f, 0, &cgs.media.limboFont1 );
		h = CG_Text_Height_Ext( str, 0.2f, 0, &cgs.media.limboFont1 );
		CG_Text_Paint_Ext( Ccg_WideX(SCREEN_WIDTH) - 40 - w, SCREEN_HEIGHT - 92 + h + 3, 0.2f, 0.2f, hpColor, str, 0, 0, ITEM_TEXTSTYLE_SHADOWED, &cgs.media.limboFont1 );
		if(hpStyle&2)CG_Text_Paint_Ext( Ccg_WideX(SCREEN_WIDTH) - 40 + 2, SCREEN_HEIGHT - 92 + h + 3, 0.16f, 0.16f, hpColor, "HP", 0, 0, ITEM_TEXTSTYLE_SHADOWED, &cgs.media.limboFont1 );
	}
}

static void DrawHudSkills(clientInfo_t *ci) {
    XmodHud::ComponentScope scope("skills");
    XmodHud::Rect frame;
    if (LegacyCounterFrame("skills", frame)) DrawLegacySkills(frame, ci);
    else for (int i = 0; i < 3; ++i) {
		const auto skill = CG_ClassSkillForPosition( ci, i );
		// Jaybird - Alternate Hud
		if (!(WidgetStyle("skills", XmodHud::StyleDefault("skills"))&1)) {
			CG_DrawSkillBar( i * SKILL_BAR_X_SCALE + SKILL_BAR_X, SCREEN_HEIGHT - (5 * SKILL_BAR_Y_SCALE) + SKILL_BAR_Y, SKILL_BAR_WIDTH, 4 * SKILL_ICON_SIZE, ci->skill[skill] );
			CG_DrawPic( i * SKILL_ICON_X_SCALE + SKILL_ICON_X, SCREEN_HEIGHT + SKILL_ICON_Y, SKILL_ICON_SIZE, SKILL_ICON_SIZE, cgs.media.skillPics[skill] );
		}
		else {
            trap_R_SetColor(colorBlack);
			CG_DrawPic( 44 + 1, SCREEN_HEIGHT - 92 + (i * (SKILL_ICON_SIZE + 10)) + 1, SKILL_ICON_SIZE, SKILL_ICON_SIZE, cgs.media.skillPics[skill] );
            trap_R_SetColor(NULL);
            CG_DrawPic( 44, 480 - 92 + (i * (SKILL_ICON_SIZE + 10)), SKILL_ICON_SIZE, SKILL_ICON_SIZE, cgs.media.skillPics[skill] );
			CG_Text_Paint_Ext( 44+3, SCREEN_HEIGHT - 92 + 23 + (i * (SKILL_ICON_SIZE+10)), 0.2f, 0.2f, colorWhite, va("%i", min(ci->skill[skill],5)), 0, 0, ITEM_TEXTSTYLE_SHADOWED, &cgs.media.limboFont1 );
		}
	}
}

static void DrawHudXP(int totalXp, bool gained) {
    XmodHud::ComponentScope scope("xp");
    float w, h;
    vec_t *clr = gained ? colorYellow : colorWhite;
    const char *str = va("%d", totalXp);
    XmodHud::Rect frame;
    if (LegacyCounterFrame("xp", frame)) {
        const bool highlight = gained && cg.snap->ps.clientNum == cg.clientNum &&
                               cg.hudXpGain > 0 && cg.time >= cg.xpChangeTime;
        CG_DrawLegacyCounter(frame, LegacyExperience(totalXp, (WidgetStyle("xp", 1) & 1) != 0),
                             .25f, highlight ? colorYellow : colorWhite);
    } else if (cg_althud.integer == 0) {
        const char *xp = (WidgetStyle("xp",1)&1)?va("%s XP", str):str;
        w = CG_Text_Width_Ext(xp, .22f, 0, &cgs.media.limboFont1);
        const float scaleX = w > 46.f ? .22f * 46.f / w : .22f;
        CG_Text_Paint_Ext(SKILLS_X, SCREEN_HEIGHT-4, scaleX, .22f, clr, xp,
                         0, 0, ITEM_TEXTSTYLE_SHADOWED, &cgs.media.limboFont1);
    }
	else {
		w = CG_Text_Width_Ext( str, 0.2f, 0, &cgs.media.limboFont1 );
		h = CG_Text_Height_Ext( str, 0.2f, 0, &cgs.media.limboFont1 );
		CG_Text_Paint_Ext( Ccg_WideX(SCREEN_WIDTH) - 40 - w, SCREEN_HEIGHT - 92 + (2 * (h + 3)), 0.2f, 0.2f, clr, str, 0, 0, ITEM_TEXTSTYLE_SHADOWED, &cgs.media.limboFont1 );
		if(WidgetStyle("xp",1)&1)CG_Text_Paint_Ext( Ccg_WideX(SCREEN_WIDTH) - 40 + 2, SCREEN_HEIGHT - 92 + (2 * (h + 3)), 0.16f, 0.16f, clr, "XP", 0, 0, ITEM_TEXTSTYLE_SHADOWED, &cgs.media.limboFont1 );
	}
}

static void CG_DrawPlayerStats(void) {
    playerState_t *ps = &cg.snap->ps;
    DrawHudHealth(ps->stats[STAT_HEALTH]);
    CG_DrawPlayerEquipment();
    if (cgs.gametype == GT_WOLF_LMS) return;

    DrawHudSkills(&cgs.clientinfo[ps->clientNum]);
    DrawHudXP(BG_SnapshotXP(ps), cg.time - cg.xpChangeTime < 1000);

    const int value = 0;
    XmodHud::ComponentScope powerupScope("powerups");
    // draw treasure icon if we have the flag
	// rain - #274 - use the playerstate instead of the clientinfo
	if( ps->powerups[PW_REDFLAG] || ps->powerups[PW_BLUEFLAG] ) {
		trap_R_SetColor( NULL );
		CG_DrawPic( Ccg_WideX(SCREEN_WIDTH) - 40, SCREEN_HEIGHT - 140 - value, 36, 36, cgs.media.objectiveShader );
	} else if ( ps->powerups[PW_OPS_DISGUISED] ) { // Disguised?
		CG_DrawPic( Ccg_WideX(SCREEN_WIDTH) - 40, SCREEN_HEIGHT - 140 - value, 36, 36, ps->persistant[PERS_TEAM] == TEAM_AXIS ? cgs.media.alliedUniformShader : cgs.media.axisUniformShader );
	}
}

static char statsDebugStrings[6][512];
static int statsDebugTime[6];
static int statsDebugTextWidth[6];
static int statsDebugPos;

void CG_InitStatsDebug( void )
{
	memset( &statsDebugStrings, 0, sizeof(statsDebugStrings) );
	memset( &statsDebugTime, 0, sizeof(statsDebugTime) );
	statsDebugPos = -1;
}

void CG_StatsDebugAddText( const char *text )
{
	if( cg_debugSkills.integer ) {
		statsDebugPos++;

		if( statsDebugPos >= 6 )
			statsDebugPos = 0;

		Q_strncpyz( statsDebugStrings[statsDebugPos], text, 512 );
		statsDebugTime[statsDebugPos] = cg.time;
		statsDebugTextWidth[statsDebugPos] = CG_Text_Width_Ext( text, .15f, 0, &cgs.media.limboFont2 );

		CG_Printf( "%s\n", text );
	}
}

static void CG_DrawStatsDebug( void )
{
	int textWidth = 0;
	int i, x, y, w, h;

	if( !cg_debugSkills.integer )
		return;

	for( i = 0; i < 6; i++ ) {
		if( statsDebugTime[i] + 9000 > cg.time ) {
			if( statsDebugTextWidth[i] > textWidth )
				textWidth = statsDebugTextWidth[i];
		}
	}

	w = textWidth + 6;
	h = 9;
	x = Ccg_WideX(SCREEN_WIDTH) - w;
	y = (SCREEN_HEIGHT - 5 * ( 12 + 2 ) + 6 - 4) - 6 - h;	// don't ask

	i = statsDebugPos;

	do {
		vec4_t colour;

		if( statsDebugTime[i] + 9000 <= cg.time ) {
			break;
		}

        colour[0] = colour[1] = colour[2] = .5f;
		if( cg.time - statsDebugTime[i] > 5000 )
			colour[3] = .5f - .5f * ( ( cg.time - statsDebugTime[i] - 5000 ) / 4000.f );
		else
			colour[3] = .5f ;
		CG_FillRect( x, y, w, h, colour );

		colour[0] = colour[1] = colour[2] = 1.f;
		if( cg.time - statsDebugTime[i] > 5000 )
			colour[3] = 1.f - ( ( cg.time - statsDebugTime[i] - 5000 ) / 4000.f );
		else
			colour[3] = 1.f ;
		CG_Text_Paint_Ext( (float)Ccg_WideX(SCREEN_WIDTH) - 3 - statsDebugTextWidth[i], y + h - 2, .15f, .15f, colour, statsDebugStrings[i], 0, 0, ITEM_TEXTSTYLE_NORMAL, &cgs.media.limboFont2 );

		y -= h;

		i--;
		if( i < 0 )
			i = 6 - 1;
	} while( i != statsDebugPos );
}

//bani
void CG_DrawDemoRecording( void ) {
    XmodHud::ComponentScope hudScope("demo");
	char status[1024];
	char demostatus[128];
	char wavestatus[128];

	if( !cl_demorecording.integer && !cl_waverecording.integer && !(LegacyMeter()&&cg.demoPlayback) ) {
		return;
	}

	if( !cg_recording_statusline.integer && !LegacyMeter() ) {
		return;
	}

	if( cl_demorecording.integer ) {
		Com_sprintf( demostatus, sizeof( demostatus ), " demo %s: %ik ", cl_demofilename.string, cl_demooffset.integer / 1024 );
	} else {
		strncpy( demostatus, "", sizeof( demostatus ) );
	}

	if( cl_waverecording.integer ) {
		Com_sprintf( wavestatus, sizeof( demostatus ), " audio %s: %ik ", cl_wavefilename.string, cl_waveoffset.integer / 1024 );
	} else {
		strncpy( wavestatus, "", sizeof( wavestatus ) );
	}

    const char *state=LegacyMeter()?CG_TranslateString(cg.demoPlayback?"REPLAY":"RECORD"):"RECORDING";
    if(WidgetStyle("demo",1)&1)Com_sprintf(status,sizeof(status),"%s%s%s",state,demostatus,wavestatus);
    else Q_strncpyz(status,state,sizeof(status));

    if(DrawFrameText("demo",status,.22f,colorWhite))return;
	CG_Text_Paint_Ext( 5, cg_recording_statusline.integer, 0.2f, 0.2f, colorWhite, status, 0, 0, 0, &cgs.media.limboFont2 );
}

static void CG_DrawWoundedNames() {
    if(XmodHud::EditorActive())return;
	const playerState_t &ps = cg.snap->ps;
	const int team = ps.persistant[PERS_TEAM];
	if (cgs.gametype == GT_WOLF_DM || !cg_woundedNames.integer || cg.demoPlayback || cg.cameraMode || cg.showGameView ||
	    (ps.pm_flags & (PMF_FOLLOW | PMF_LIMBO)) || ps.clientNum != cg.clientNum ||
	    (team != TEAM_AXIS && team != TEAM_ALLIES)) return;

	const bool wounded = ps.stats[STAT_HEALTH] <= 0;
	if (!wounded && ps.stats[STAT_PLAYER_CLASS] != PC_MEDIC) return;
	for (int i = 0; i < MAX_CLIENTS; ++i) {
		centity_t &ent = cg_entities[i];
		const clientInfo_t &ci = cgs.clientinfo[i];
		if (i == ps.clientNum || !ci.infoValid || ci.team != team || !ci.name[0] || !ent.currentValid ||
		    ent.currentState.eType != ET_PLAYER || ent.currentState.clientNum != i) continue;
		const bool targetDead = (ent.currentState.eFlags & EF_DEAD) != 0;
		if (wounded ? (targetDead || ci.cls != PC_MEDIC) : !targetDead) continue;

		vec3_t position;
		VectorCopy(ent.lerpOrigin, position);
		if (!wounded) {
			float distance = Distance(position, cg.predictedPlayerState.origin);
			if (distance < 64 || distance > 1600) continue;
		}
		position[2] += wounded ? 48.f : 8.f;
		float x, y;
		if (!CG_WorldCoordToScreenCoordFloat(position, &x, &y) ||
		    x < 0 || x > Ccg_WideX(SCREEN_WIDTH) || y < 0 || y > SCREEN_HEIGHT) continue;

		trace_t trace;
		CG_Trace(&trace, cg.refdef.vieworg, NULL, NULL, position, ps.clientNum, MASK_SOLID);
		if (trace.fraction < 1.f || trace.startsolid) continue;
		float width = CG_Text_Width_Ext(ci.name, .18f, 0, &cgs.media.limboFont2);
		CG_Text_Paint_Ext(x - width * .5f, y, .18f, .18f, colorWhite, ci.name,
		                  0, 0, ITEM_TEXTSTYLE_SHADOWED, &cgs.media.limboFont2);
	}
}

/*
=================
CG_Draw2D
=================
*/
static const char *LegacyWarmupTitle(){
    if(cg.serverRespawning)return CG_TranslateString("^3Server Restarting");
    if(cgs.gamestate==GS_WARMUP_COUNTDOWN){
        const int seconds=(cg.warmupEndTime-cg.time)/1000;
        if(seconds<=0)return CG_TranslateString("^3WARMUP:^* Match begins now!");
        return va("%s %s%d",CG_TranslateString("^3WARMUP:^* Match begins in"),seconds<4?"^1":"^2",seconds);
    }
    if(cgs.gamestate!=GS_WARMUP && cgs.gamestate!=GS_WAITING_FOR_PLAYERS)return nullptr;
    if(cgs.minclients<1)return CG_TranslateString("^3WARMUP:^* All players ready!");
    return va(CG_TranslateString("^3WARMUP:^* Waiting on ^2%i^* %s"),cgs.minclients,
              CG_TranslateString(cgs.minclients==1?"player":"players"));
}

// Shoutcaster elements share frame-local geometry. Axis reads from the
// left edge, Allies from the right. The editor supplies its own sample rows.
static void CasterText(float x,float y,float width,float height,const char *text,float scale,
                       vec4_t color,float align=.5f) {
    if(width<=0 || height<=0 || !text || !*text)return;
    auto *font=&cgs.media.legacyHudMono;
    scale*=min(1.f,min(width/max(1,CG_Text_Width_Ext(text,scale,0,font)),
                       height/max(1,CG_Text_Height_Ext("Ag",scale,0,font))));
    const float left=x+align*(width-CG_Text_Width_Ext(text,scale,0,font));
    const float baseline=y+(height+CG_Text_Height_Ext("A",scale,0,font))*.5f;
    CG_Text_Paint_Ext(left,baseline,scale,scale,color,text,0,0,0,font);
}

static void CasterHealth(float x,float y,float w,float h,int hp,float scale) {
    if(hp>0){
        vec4_t ink;
        CG_GetColorForHealth(hp,ink);
        CasterText(x,y,w,h,va("%d",hp),scale,ink);
    }else{
        const float side=.72f*min(w,h);
        CG_DrawPic(x+(w-side)*.5f,y+(h-side)*.5f,side,side,
                   hp==0?cgs.media.medicIcon:cgs.media.scoreEliminatedShader);
    }
}

static void CasterClasses(float x,float y,float w,float h,const clientInfo_t &ci,bool mirror){
    if(ci.cls<PC_SOLDIER||ci.cls>=NUM_PLAYER_CLASSES)return;
    const float side=min(h,w/3.f);
    const float top=y+(h-side)*.5f;
    CG_DrawPic(mirror?x+w-side:x,top,side,side,cgs.media.skillPics[BG_ClassSkillForClass(ci.cls)]);
    if(ci.latchedClass==ci.cls||ci.latchedClass<PC_SOLDIER||ci.latchedClass>=NUM_PLAYER_CLASSES)return;
    CasterText(x+side,y,w-2*side,h,mirror?"<-":"->",side*.016f,colorYellow);
    CG_DrawPic(mirror?x:x+w-side,top,side,side,cgs.media.skillPics[BG_ClassSkillForClass(ci.latchedClass)]);
}

// Build the editor examples locally. Never replace the live client table,
// change follow targets, or consult player entities to populate a sample.
static void CasterExample(clientInfo_t &ci,int team,int row){
    static const int hp[]={110,82,57,25,0,-1};
    ci.team=team_t(team);
    ci.cls=row%NUM_PLAYER_CLASSES;
    ci.latchedClass=row==1?PC_ENGINEER:ci.cls;
    ci.health=hp[row];
    ci.ammo=60;
    ci.ammoclip=30-row*3;
    ci.weapon=team==TEAM_AXIS?WP_MP40:WP_THOMPSON;
    ci.powerups=row==0?1<<PW_INVULNERABLE:row==2?1<<PW_BLUEFLAG:0;
    ci.kills=18;
    ci.deaths=7;
    Com_sprintf(ci.name,sizeof(ci.name),"Player %02d",row+(team==TEAM_AXIS?1:7));
}

struct CasterLoadout {
    int team,weapon,ammo,reserve,powerups;
};

static CasterLoadout CasterEquipment(const clientInfo_t &ci,int client){
    CasterLoadout data={ci.team,ci.weapon,ci.ammoclip,ci.ammo,ci.powerups};
    if(client<0)return data; // editor sample
    const auto &ps=cg.snap->ps;
    if(client==ps.clientNum){
        int second=-1;
        data.ammo=data.reserve=-1;
        data.weapon=CG_PlayerAmmoValue(&data.ammo,&data.reserve,&second);
        if(data.weapon==WP_NONE)data.weapon=ps.weapon;
        data.powerups=0;
        for(int power : {PW_REDFLAG,PW_BLUEFLAG,PW_OPS_DISGUISED,PW_INVULNERABLE})
            if(ps.powerups[power])data.powerups|=1<<power;
    }else{
        if(cg_entities[client].currentValid)data.weapon=cg_entities[client].currentState.weapon;
        if(client>=MAX_MVCLIENTS || !(cg.mvClientList&(1u<<client)))data.ammo=data.reserve=-1;
    }
    return data;
}

static void CasterPowerups(float edge,float top,float size,const CasterLoadout &data,bool growRight) {
    const auto has=[&](int power){return (data.powerups&(1<<power))!=0;};
    const auto icon=[&](qhandle_t texture){
        CG_DrawPic(growRight?edge:edge-size,top,size,size,texture);
        edge+=(growRight?1.f:-1.f)*size*1.1f;
    };
    if(has(PW_REDFLAG)||has(PW_BLUEFLAG))icon(cgs.media.objectiveShader);
    if(has(PW_OPS_DISGUISED))icon(data.team==TEAM_AXIS?cgs.media.alliedUniformShader:cgs.media.axisUniformShader);
    if(has(PW_INVULNERABLE))icon(cgs.media.spawnInvincibleShader);
}

static void CasterWeapon(float x,float y,float w,float h,const CasterLoadout &data,bool mirror,float scale,vec4_t ink){
    const int weapon=data.weapon,ammo=data.ammo,reserve=data.reserve;
    const float iw=min(w*.38f,h*2.f);
    if(weapon>WP_NONE&&weapon<WP_NUM_WEAPONS){
        const auto &icons=cg_weapons[weapon].weaponIcon;
        const qhandle_t icon=icons[0]?icons[0]:icons[1];
        if(icon)CG_DrawPic(mirror?x+w-iw:x,y+(h-iw*.5f)*.5f,mirror?iw:-iw,iw*.5f,icon);
    }
    if(ammo>0 || reserve>0){
        const char *label=reserve<0?va("%d",ammo):va("%d/%d",max(0,ammo),reserve);
        CasterText(mirror?x:x+iw,y,w-iw,h,label,scale,ink);
    }
}

// Use the very same slot order for rendering and input. Rebuild on
// demand so a departed player cannot leave an old (or implicit zero) slot.
int CG_CasterPlayer(int team,int row){
    if(row<0||row>=6||(team!=TEAM_AXIS&&team!=TEAM_ALLIES))return -1;
    for(int i=0;i<MAX_CLIENTS;++i){
        const auto &ci=cgs.clientinfo[i];
        if(ci.infoValid&&ci.team==team&&row--==0)return i;
    }
    return -1;
}

static bool DrawCasterTeam(const char *id,int team,XmodHud::Properties &p,bool sample=false){
    const bool title=strstr(id,"_name")!=NULL;
    if(!sample&&(title?cgs.gamestats.show:cgs.topshots.show)==SHOW_ON)return false;
    XmodHud::ComponentScope scope(id);
    XmodHud::Rect r;
    if(!XmodHud::BeginComponentFrame(id,r))return false;
    const bool right=team==TEAM_ALLIES;
    if(title){
        const int flags=WidgetStyle(id,right?3:1);
        const char *label=sample?"":right?cg_shoutcastTeamNameBlue.string:cg_shoutcastTeamNameRed.string;
        if(!Q_PrintStrlen(label))label=right?"Allies":"Axis";
        const int score=sample?(right?2:1):right?cg_shoutcastTeamScoreBlue.integer:cg_shoutcastTeamScoreRed.integer;
        if(flags&1)label=(flags&2)?va("%d %s",score,label):va("%s %d",label,score);
        // The fixed 4:3 caster layout places the upper-right map over the
        // end of the blue banner. Keep long custom team names inside it.
        if(right && !Q_stricmp(XmodHud::ActiveProfile().name,"Xmod_Shoutcaster")){
            XmodHud::Rect map,titleBox;
            const int compass=XmodHud::FindComponent("compass");
            if(XmodHud::ResolvedRect(compass,map) && XmodHud::ActiveProfile().items[compass].visible &&
               XmodHud::ResolvedRect(XmodHud::ActiveComponent(),titleBox) &&
               map.x>titleBox.x && map.y<titleBox.y+titleBox.h && map.y+map.h>titleBox.y){
                const float textWidth=CG_Text_Width_Ext(label,.30f*p.scale,0,&cgs.media.legacyHudMono);
                const float available=(map.x-titleBox.x)*r.w/max(1.f,titleBox.w)-3.f;
                if((r.w+textWidth)*.5f>available)r.w=max(1.f,available);
            }
        }
        const float offset=min(r.h*.045f,r.w*.02f);
        CasterText(2*offset,2*offset,r.w-2*offset,r.h-2*offset,label,.30f*p.scale,p.secondaryColor);
        CasterText(offset,offset,r.w-2*offset,r.h-2*offset,label,.30f*p.scale,p.mainColor);
        return true;
    }
    const int limit=6;
    int maximum=sample?110:100;
    for(int j=0;!sample&&j<MAX_CLIENTS&&maximum<125;++j){
        const auto &member=cgs.clientinfo[j];
        if(member.infoValid&&member.team==team&&member.cls==PC_MEDIC)maximum=min(125,maximum+10);
    }
    const float step=r.h/limit;
    const float gap=min(1.f,step*.05f);
    const float h=step-gap,half=h*.5f;
    const float sw=r.w*.2f,body=r.w-sw;
    const float x=right?0:sw,hpX=right?body:0;
    const int edge=max(1,min(2,int(min(sw,half)*.15f)));
    clientInfo_t example={};
    const int shown=sample&&XmodHud::CompactSample(id)?1:limit;
    for(int row=0;row<shown;++row){
        const int j=sample?-1:CG_CasterPlayer(team,row);
        if(!sample&&j<0)break;
        if(sample)CasterExample(example,team,row);
        const auto &ci=sample?example:cgs.clientinfo[j];
        const float y=row*step;
        const bool current=sample?(row==0&&!right):cg.snap->ps.clientNum==j;
        const int hp=!sample&&current?cg.snap->ps.stats[STAT_HEALTH]:ci.health;
        int maxHp=maximum+(ci.skill[SK_BATTLE_SENSE]>=3?15:0);
        if(!sample&&current&&cg.snap->ps.stats[STAT_MAX_HEALTH]>0)maxHp=cg.snap->ps.stats[STAT_MAX_HEALTH];
        if(ci.cls==PC_MEDIC)maxHp=int(maxHp*1.12f);
        const float fraction=Com_Clamp(0,1,float(hp)/maxHp);
        if(p.background==1)CG_FillRect(0,y,r.w,h,p.backgroundColor);
        CG_FillRect(hpX,y,sw,h,p.secondaryColor);
        if(fraction>0)CG_FillRect(x+(right?body*(1-fraction):0),y,body*fraction,half,p.secondaryColor);
        float *border=hp>0?colorLtGrey:p.borderColor;
        CG_DrawRect_FixedBorder(x,y,body,half,edge,border);
        CG_DrawRect_FixedBorder(hpX,y,sw,h,edge,border);
        CG_DrawRect_FixedBorder(0,y,r.w,h,edge,current?colorYellow:border);
        CasterHealth(hpX+edge,y,sw-2*edge,h,hp,.27f*p.scale);
        char name[sizeof(ci.name)];Q_strncpyz(name,ci.name,sizeof(name));Q_CleanStr(name);
        const int functionKey=row+(right?7:1);
        const bool bound=sample || (!cg.demoPlayback && (functionKey>2 || !CG_CasterVotePending()));
        const float keyWidth=bound?body*.2f:0;
        CasterText(x+edge+(right?keyWidth:0),y,body-2*edge-keyWidth,half,name,.16f*p.scale,
                   hp<0?colorMdGrey:p.mainColor,right?1.f:0.f);
        if(bound)CasterText(right?x+edge:x+body-keyWidth-edge,y,keyWidth,half,va("(F%d)",functionKey),
                           .12f*p.scale,hp<0?colorMdGrey:colorWhite,right?0.f:1.f);
        const float top=y+half;
        CasterClasses(x+(right?.70f:0.f)*body,top,.30f*body,half,ci,right);
        const auto equipment=CasterEquipment(ci,j);
        CasterWeapon(x+(right?.28f:.30f)*body,top,.42f*body,half,equipment,right,.15f*p.scale,p.mainColor);
        const float side=min(half*.84f,body*.084f);
        CasterPowerups(right?x+edge:x+body-edge,top+(half-side)*.5f,side,equipment,right);
    }
    return true;
}

static bool DrawCasterStatus(const char *id,XmodHud::Properties &p,bool sample=false){
    const auto *ps=sample?nullptr:&cg.snap->ps;
    if(!sample&&(cgs.topshots.show==SHOW_ON||!(ps->pm_flags&PMF_FOLLOW)||
       (!cgs.clientinfo[cg.clientNum].shoutcaster&&!cg.demoPlayback)))return false;
    const int client=sample?-1:ps->clientNum;
    if(!sample&&(client<0||client>=MAX_CLIENTS))return false;
    clientInfo_t example={};
    if(sample)CasterExample(example,TEAM_AXIS,0);
    const auto &ci=sample?example:cgs.clientinfo[client];
    if(!sample&&(!ci.infoValid || (ci.team!=TEAM_AXIS && ci.team!=TEAM_ALLIES)))return false;
    XmodHud::ComponentScope scope(id);
    XmodHud::Rect r;
    if(!XmodHud::BeginComponentFrame(id,r))return false;
    const float nameW=r.w/1.5f,left=(r.w-nameW)*.5f;
    const float top=r.h/2.25f,h=r.h-top;
    const int edge=max(1,min(2,int(min(top,nameW)*.125f)));
    if(p.background==1){
        CG_FillRect(left,0,nameW,top,p.backgroundColor);
        CG_FillRect(0,top,r.w,h,p.backgroundColor);
    }
    if(p.border==1){
        CG_DrawRect_FixedBorder(left,0,nameW,top,edge,p.borderColor);
        CG_DrawRect_FixedBorder(0,top,r.w,h,edge,p.borderColor);
    }
    trap_R_SetColor(NULL);
    const float flag=min(top*.85f,nameW*.11f);
    CG_DrawPic(left+edge,(top-flag*.65f)*.5f,flag,flag*.65f,
               ci.team==TEAM_AXIS?cgs.media.axisFlag:cgs.media.alliedFlag);
    const char *country=sample?"1":Info_ValueForKey(CG_ConfigString(CS_PLAYERS+client),"u");
    const int number=atoi(country);
    if(*country&&number>=0&&number<MAX_COUNTRY_NUM){
        const float u=(number%16)/16.f,v=(number/16)/16.f;
        CG_DrawPicST(left+nameW-edge-flag,(top-flag)*.5f,flag,flag,u,v,u+1/16.f,v+1/16.f,cgs.media.countryFlags);
    }
    const float scale=.19f*p.scale;
    char name[sizeof(ci.name)];Q_strncpyz(name,ci.name,sizeof(name));Q_CleanStr(name);
    CasterText(left+flag+edge,0,nameW-2*(edge+flag),top,name,scale,p.mainColor);
    const int health=sample?ci.health:(ps->pm_flags&PMF_LIMBO)?-1:ps->stats[STAT_HEALTH];
    CasterHealth(0,top,.09f*r.w,h,health,scale);
    CasterClasses(.09f*r.w,top,.16f*r.w,h,ci,false);
    const auto equipment=CasterEquipment(ci,client);
    CasterWeapon(.76f*r.w,top,.23f*r.w,h,equipment,false,scale,p.mainColor);
    CasterPowerups(r.w+edge,top,h,equipment,true);
    const char *labels[]={"K","D","SK","DG","DR"};
    const int values[]={ci.kills,ci.deaths,sample?1:ps->persistant[PERS_HUD_SUICIDES],
                        sample?1920:ps->persistant[PERS_HUD_DAMAGE_GIVEN],
                        sample?840:ps->persistant[PERS_HUD_DAMAGE_TAKEN]};
    float x=.26f*r.w;
    for(int j=0;j<5;++j){
        const float w=r.w*(j<3?.08f:.125f);
        CasterText(x,top,w,h*.5f,labels[j],scale*.842f,p.secondaryColor);
        CasterText(x,top+h*.5f,w,h*.5f,va("%d",values[j]),scale,
                   j==3?colorMdGreen:j==4?colorRed:colorWhite);
        x+=w;
    }
    float charge=.75f,stamina=.6f;
    if(!sample){
        const int t=ci.team-TEAM_AXIS;
        const int duration=ci.cls==PC_ENGINEER?cg.engineerChargeTime[t]:ci.cls==PC_MEDIC?cg.medicChargeTime[t]:
            ci.cls==PC_FIELDOPS?cg.ltChargeTime[t]:ci.cls==PC_COVERTOPS?cg.covertopsChargeTime[t]:cg.soldierChargeTime[t];
        charge=duration>0?Com_Clamp(0,1,float(cg.time-ps->classWeaponTime)/duration):1.f;
        stamina=Com_Clamp(0,1,cg.pmext.sprintTime/float(SPRINTTIME));
    }
    if(p.background==1)CG_FillRect(0,r.h,r.w,edge,p.backgroundColor);
    if(charge>0)CG_FillRect(r.w*.5f*(1-charge),r.h,r.w*.5f*charge,edge,colorWhite);
    if(stamina>0)CG_FillRect(r.w*.5f,r.h,r.w*.5f*stamina,edge,stamina<.25f?colorRed:colorGreen);
    return true;
}

bool CG_DrawCasterSample(const char *id){
    if(!id||!XmodHud::IsSamplePass())return false;
    const bool axis=!strcmp(id,"sc_axis")||!strcmp(id,"sc_axis_name");
    const bool allies=!strcmp(id,"sc_allies")||!strcmp(id,"sc_allies_name");
    if(!axis&&!allies&&strcmp(id,"player_stats"))return false;
    const int index=XmodHud::FindComponent(id);
    if(index<0)return false;
    auto &p=XmodHud::ActiveProfile().items[index];
    if(!p.placement.legacyFrame)return false;
    if(axis||allies)return DrawCasterTeam(id,axis?TEAM_AXIS:TEAM_ALLIES,p,true);
    return DrawCasterStatus(id,p,true);
}

static bool DrawLegacyGain(const XmodHud::Rect &r,float &edge,int flags,int value,
                           const char *reason,int skill,int count,float alpha) {
    const auto &gain=XmodHud::ActiveProfile().items[XmodHud::ActiveComponent()];
    const float scale=.22f*gain.scale;
    const float height=max(1.f,float(CG_Text_Height_Ext("A",scale,0,&cgs.media.legacyHudMono)));
    const float step=height*1.75f;
    char amount[32],detail[128]={};
    Com_sprintf(amount,sizeof(amount)," %2d XP ",value);
    if(!(flags&2)&&*reason){
        const char *translated=CG_TranslateString(reason);
        if(count>1)
            Com_sprintf(detail,sizeof(detail),"%s (x%d)",translated,count);
        else Q_strncpyz(detail,translated,sizeof(detail));
    }
    auto *numbers=&cgs.media.legacyHudFont;
    auto *body=&cgs.media.legacyHudMono;
    const qhandle_t icon=skill>=0&&skill<SK_NUM_SKILLS?cgs.media.skillPics[skill]:0;
    const float side=icon?2*height:0.f;
    const float available=r.w-side;
    if(available<=0)return false;
    const float numWidth=CG_Text_Width_Ext(amount,scale,0,numbers);
    const float detailWidth=CG_Text_Width_Ext(detail,scale*.75f,0,body);
    const bool split=*detail&&numWidth+detailWidth>available-side;
    hudLine_t lines[6];
    const int extra=split?CG_WrapHudText(detail,available,scale*.75f,body,lines,6):0;
    const float advance=step*(1.25f+extra);
    if((flags&1)?edge+advance>r.h:edge<advance)return false;
    const float fit=min(1.f,available/max(1.f,numWidth));
    const float width=split?max(numWidth*fit,min(available,detailWidth)):numWidth+detailWidth;
    const float x=gain.alignment==2?available-width:side+(gain.alignment?(available-width)*.5f:0);
    const float y=(flags&1)?edge+step:edge-extra*step;
    vec4_t mainInk,detailInk;
    Vector4Copy(gain.mainColor,mainInk);
    Vector4Copy(gain.secondaryColor,detailInk);
    mainInk[3]*=alpha;
    detailInk[3]*=alpha;
    if(icon){
        trap_R_SetColor(mainInk);
        CG_DrawPic(gain.alignment==2?r.w-side:0,y-side,side,side,icon);
        trap_R_SetColor(NULL);
    }
    CG_Text_Paint_Ext(x,y-step*.25f,scale*fit,scale*fit,mainInk,amount,0,0,0,numbers);
    if(*detail){
        const float dx=x+(split?0:numWidth);
        const float dy=y-step*.375f;
        if(!split)CG_Text_Paint_Ext(dx,dy,scale*.75f,scale*.75f,detailInk,detail,0,0,0,body);
        for(int k=0;k<extra;++k)
            CG_Text_Paint_Ext(dx,dy+(k+1)*step,scale*.75f,scale*.75f,detailInk,lines[k].text,0,0,0,body);
    }
    edge+=(flags&1)?advance:-advance;
    return true;
}

// Independent optional HUD fields use the same snapshot as the stock gauges.
static void CG_DrawExtraWidgets() {
    static const int first=XmodHud::FindComponent("sprint_text");
    const auto &hud=XmodHud::ActiveProfile();
    const auto &ps=cg.snap->ps;
    const auto &ci=cgs.clientinfo[ps.clientNum];
    size_t count;const auto *d=XmodHud::Components(count);
    for(int i=first;i>=0&&i<int(count);++i){
        if(!hud.items[i].visible)continue;
        const char *id=d[i].id;
        if((!strcmp(id,"reinforcement") || !strcmp(id,"spawn_timer")) && InlineTimerField(id))continue;
        XmodHud::Rect r;if(!XmodHud::InitialRect(i,r))continue;
        const char *text=nullptr;
        float frac=-1;float *textColor=colorWhite;
        if(d[i].kind==XmodHud::Kind::Feed)continue;
        if(!strncmp(id,"sc_",3)){
            const auto &viewer=cgs.clientinfo[cg.clientNum];
            if(viewer.team!=TEAM_SPECTATOR||!viewer.shoutcaster)continue;
            const int team=strstr(id,"axis")?TEAM_AXIS:TEAM_ALLIES;
            if(hud.items[i].placement.legacyFrame){
                DrawCasterTeam(id,team,XmodHud::ActiveProfile().items[i]);
                continue;
            }
            XmodHud::ComponentScope scope(id);
            XmodHud::SetCaptureHint(id,r);
            if(strstr(id,"_name")){
                const int flags=WidgetStyle(id);
                const char *name=team==TEAM_AXIS?"AXIS":"ALLIES";
                int score=cg.teamScores[team-TEAM_AXIS];
                if(flags&1)name=(flags&2)?va("%d  %s",score,name):va("%s  %d",name,score);
                CG_DrawHudText(r.x,r.y,name,.2f,colorWhite,qtrue);
            }else{
                int n=0;
                for(int j=0;j<MAX_CLIENTS;j++){
                    const auto &player=cgs.clientinfo[j];
                    if(player.infoValid&&player.team==team)++n;
                }
                const float step=min(15.f,r.h/max(n,1));
                float y=r.y;
                for(int j=0;j<MAX_CLIENTS;j++){
                    const auto &player=cgs.clientinfo[j];
                    if(!player.infoValid||player.team!=team)continue;
                    const bool followed=ps.clientNum==j;
                    const int hp=followed?ps.stats[STAT_HEALTH]:player.health;
                    const float size=step*.8f;
                    if(player.cls>=0&&player.cls<NUM_PLAYER_CLASSES)
                        CG_DrawPic(r.x,y,size,size,cgs.media.limboClassButtons[player.cls]);
                    CG_DrawHudText(r.x+size+2,y,player.name,step*.013f,colorWhite,qfalse,false,22,r.w*.45f);
                    CG_DrawHudText(r.x+r.w*.57f,y,hp<0?"--":va("%d",hp),step*.013f,hp>50?colorWhite:colorYellow,qtrue);
                    const int weapon=followed?ps.weapon:cg_entities[j].currentValid?cg_entities[j].currentState.weapon:player.weapon;
                    if(weapon>WP_NONE&&weapon<WP_NUM_WEAPONS&&cg_weapons[weapon].weaponIcon[0])
                        CG_DrawPic(r.x+r.w*.71f,y,r.w*.13f,size,cg_weapons[weapon].weaponIcon[0]);
                    int clip=-1,reserve=-1,second=-1;
                    if(followed)CG_PlayerAmmoValue(&clip,&reserve,&second);
                    else if(j<MAX_MVCLIENTS && (cg.mvClientList&(1u<<j))){
                        clip=player.ammoclip;reserve=player.ammo;
                    }
                    if(clip>=0)CG_DrawHudText(r.x+r.w*.85f,y,va("%d/%d",clip,max(0,reserve)),step*.011f,colorWhite,qtrue,false,10,r.w*.15f);
                    y+=step;
                }
            }
            continue;
        }
        if(!strcmp(id,"hud_head")){
            if(ci.team!=TEAM_AXIS&&ci.team!=TEAM_ALLIES)continue;
            const bool legacy = hud.items[i].placement.legacyFrame;
            if(legacy && (ps.stats[STAT_HEALTH]<=0 || cgs.clientinfo[cg.clientNum].shoutcaster))continue;
            if(!ci.character||!XmodHud::ResolveSceneRect(i,r,4.f))continue;
            rectDef_t rect={r.x,r.y,r.w,r.h};
            bg_character_t *character = legacy ? CG_CharacterForPlayerstate(&cg.snap->ps) : ci.character;
            hudHeadAnimNumber_t anim = HD_IDLE4;
            qhandle_t damage = 0;
            if (legacy) {
                const int hp = ps.stats[STAT_HEALTH];
                const auto duration = [&](int n) {
                    const auto &a = ci.character->hudheadanimations[n];
                    return a.numFrames * a.frameLerp;
                };
                if (cg.weaponFireTime > 500) anim = HD_ATTACK;
                else if (cg.lastFiredWeaponTime && cg.time - cg.lastFiredWeaponTime < 500) anim = HD_ATTACK_END;
                else if (cg.painTime && cg.time - cg.painTime < duration(HD_PAIN)) anim = HD_PAIN;
                else {
                    if (cg.time > cg.nextIdleTime) {
                        cg.nextIdleTime = cg.time + 7000 + rand() % 1000;
                        cg.idleAnim = hp < 40 ? HD_DAMAGED_IDLE2 + rand() % 2 : HD_IDLE2 + rand() % 7;
                        cg.lastIdleTimeEnd = cg.time + duration(cg.idleAnim);
                    }
                    if (cg.time >= cg.lastIdleTimeEnd) cg.idleAnim = hp < 40 ? HD_DAMAGED_IDLE1 : HD_IDLE1;
                    anim = static_cast<hudHeadAnimNumber_t>(cg.idleAnim);
                }
                if (hp < 60) damage = cgs.media.hudDamagedStates[hp < 5 ? 3 : hp < 20 ? 2 : hp < 40 ? 1 : 0];
            }
            CG_DrawPlayerHead(&rect,character ? character : ci.character,ci.character,180,0,
                ps.eFlags&EF_HEADSHOT?qfalse:qtrue,anim,damage,ci.rank,qfalse);
            continue;
        }
        if(!strcmp(id,"player_stats")){
            if(ci.team!=TEAM_AXIS&&ci.team!=TEAM_ALLIES)continue;
            if(hud.items[i].placement.legacyFrame){
                DrawCasterStatus(id,XmodHud::ActiveProfile().items[i]);
                continue;
            }
            if(cgs.clientinfo[cg.clientNum].shoutcaster){
                XmodHud::ComponentScope scope(id);
                XmodHud::SetCaptureHint(id,r);
                CG_DrawHudText(r.x,r.y,va("%s   K %d   D %d   SK %d",ci.name,ci.kills,ci.deaths,ps.persistant[PERS_HUD_SUICIDES]),.14f,colorWhite,qfalse,false,64,r.w);
                CG_DrawHudText(r.x,r.y+r.h*.5f,va("HP %d   DMG %d / %d",ps.stats[STAT_HEALTH],ps.persistant[PERS_HUD_DAMAGE_GIVEN],ps.persistant[PERS_HUD_DAMAGE_TAKEN]),.14f,colorWhite,qtrue,false,64,r.w);
                continue;
            }
            text=va("K %d   D %d   K/D %.2f",ci.kills,ci.deaths,float(ci.kills)/max(1,ci.deaths));
        }else if(!strcmp(id,"spawn_timer")||!strcmp(id,"reinforcement")){
            const bool enemy=!strcmp(id,"spawn_timer");
            const int seconds=HudSpawnSeconds(enemy),style=WidgetStyle(id);
            if(seconds<=0)continue;
            text=va(style&1?"%02d":"%d",seconds);
            if(enemy)textColor=colorRed;
            else if((style&2)&&HudWaveWarning(seconds))textColor=colorYellow;
        }else if(!strcmp(id,"spectator_status")){
            if(cgs.clientinfo[cg.clientNum].team!=TEAM_SPECTATOR)continue;
            text=CG_TranslateString(ps.pm_flags&PMF_FOLLOW?"Following":"Free spectator");
        }else if(!strcmp(id,"warmup_title")){
            if(hud.items[i].placement.legacyFrame){
                if(const char *title=LegacyWarmupTitle()){
                    XmodHud::ComponentScope scope(id);
                    DrawFrameText(id,title,.35f,colorWhite);
                }
                continue;
            }
            if(cgs.gamestate!=GS_WARMUP&&cgs.gamestate!=GS_WARMUP_COUNTDOWN)continue;
            text=CG_TranslateString("Warmup");
        }else{
            if(ci.team!=TEAM_AXIS&&ci.team!=TEAM_ALLIES)continue;
            if(!strcmp(id,"rank_text")){
                int rank=max(0,min(ci.rank,NUM_EXPERIENCE_LEVELS-1));
                if(cgs.gametype==GT_WOLF_LMS || ps.stats[STAT_HEALTH]<=0)continue;
                text=ci.team==TEAM_ALLIES?miniRankNames_Allies[rank]:miniRankNames_Axis[rank];
            }else if(!strcmp(id,"xp_gain")){
                if(ps.clientNum!=cg.clientNum||cg.hudXpGain<=0)continue;
                const auto &gain=hud.items[i];
                const bool legacy=gain.placement.legacyFrame;
                const float hold=XmodHud::CustomFeedTime(id,0,legacy?200:2000)+XmodHud::CustomFeedTime(id,1,legacy?1000:0);
                const float fade=XmodHud::CustomFeedTime(id,2,legacy?250:0);
                const int flags=WidgetStyle(id,legacy?1:14);
                vec4_t ink={1,1,1,1};
                XmodHud::ComponentScope scope(id);
                const bool framed=legacy&&XmodHud::BeginComponentFrame(id,r);
                float edge=(flags&1)?0.f:r.h;
                int rows=0;
                bool consumed[6]={};
                for(int j=0;j<6;++j){
                    float elapsed=cg.time-cg.hudGainTimes[j];
                    if(!cg.hudGainValues[j]||elapsed>=hold+fade)break;
                    if(elapsed<0||consumed[j])continue;
                    int value=cg.hudGainValues[j];
                    const char *reason=cg.hudGainReasons[j];
                    if(!legacy&&!(flags&4)){
                        for(int k=j+1;k<6;++k){
                            if(!cg.hudGainValues[k]||cg.time-cg.hudGainTimes[k]>=hold+fade)break;
                            if(!strcmp(reason,cg.hudGainReasons[k]) && (!(flags&8)||value==cg.hudGainValues[k])){
                                consumed[k]=true;
                                if (!(flags & 8)) {
                                    const int amount = cg.hudGainValues[k];
                                    value = value > INT_MAX - amount ? INT_MAX : value + amount;
                                }
                            }
                        }
                    }
                    ink[3]=elapsed>hold&&fade>0?1-(elapsed-hold)/fade:1;
                    if(framed){
                        if(!DrawLegacyGain(r,edge,flags,value,reason,cg.hudGainSkills[j],cg.hudGainCounts[j],ink[3]))break;
                        continue;
                    }
                    const char *line=(flags&2)||!*reason?va("+%d XP",value):va("+%d XP  %s",value,reason);
                    CG_DrawHudText(r.x,r.y+((flags&1)?1:-1)*rows*r.h,line,.18f,ink,qtrue);
                    ++rows;
                }
                if(rows&&!framed)XmodHud::SetCaptureHint(id,{r.x,r.y-((flags&1)?0:rows-1)*r.h,r.w,r.h*rows});
                continue;
            }else if(ps.stats[STAT_HEALTH]<=0)continue;
            else if(!strcmp(id,"clip_bar")){
                if(hud.items[i].placement.legacyFrame && cgs.clientinfo[cg.clientNum].shoutcaster)continue;
                int ammo,reserve,second;
                const int weapon=CG_PlayerAmmoValue(&ammo,&reserve,&second);
                frac=HudClipFraction(weapon,ammo,reserve,second);
                if(frac<0)continue;
            }else if(!strcmp(id,"sprint_text")){
                if(HudUnderwater())continue;
                if(ps.powerups[PW_ADRENALINE]>cg.time){
                    text=va(WidgetStyle(id,1)&1?"%d s":"%d",(ps.powerups[PW_ADRENALINE]-cg.time)/1000);
                }else frac=cg.pmext.sprintTime/float(SPRINTTIME);
            }else if(!strcmp(id,"breath_text")){
                if(!HudUnderwater())continue;
                frac=(cg.waterundertime-cg.time)/float(HOLDBREATHTIME);
            }else if(!strcmp(id,"charge_text")){
                int t=ci.team-1;
                int duration=ps.stats[STAT_PLAYER_CLASS]==PC_ENGINEER?cg.engineerChargeTime[t]:
                    ps.stats[STAT_PLAYER_CLASS]==PC_MEDIC?cg.medicChargeTime[t]:
                    ps.stats[STAT_PLAYER_CLASS]==PC_FIELDOPS?cg.ltChargeTime[t]:
                    ps.stats[STAT_PLAYER_CLASS]==PC_COVERTOPS?cg.covertopsChargeTime[t]:cg.soldierChargeTime[t];
                frac=duration>0?(cg.time-ps.classWeaponTime)/float(duration):1.f;
            }else continue;
        }
        XmodHud::ComponentScope scope(id);
        if (hud.items[i].placement.legacyFrame) {
            if(!strcmp(id,"reinforcement") || !strcmp(id,"spawn_timer")){
                if(XmodHud::BeginComponentFrame(id,r))
                    DrawFrameLines(r,text,.19f,textColor,&cgs.media.legacyHudFont);
                continue;
            }
            if((!strcmp(id,"rank_text") || !strcmp(id,"charge_text") ||
                !strcmp(id,"sprint_text") || !strcmp(id,"breath_text")) && LegacyCounterFrame(id,r)){
                if(!strcmp(id,"charge_text")||!strcmp(id,"sprint_text"))ClearCompetitorMap(r);
                if(!text)text=va(WidgetStyle(id,1)&1?"%d %%":"%d",int(Com_Clamp(0,1,frac)*100+.5f));
                CG_DrawLegacyCounter(r,text,!strcmp(id,"rank_text")?.20f:.25f,textColor);
                continue;
            }
        }
        XmodHud::SetCaptureHint(id,r);
        frac=Com_Clamp(0,1,frac);
        if(d[i].kind==XmodHud::Kind::Bar){
            vec4_t bg={0,0,0,.5f},fill={.68f,.86f,.76f,1};
            if(!strcmp(id,"clip_bar")&&(WidgetStyle(id)&1)){
                if (hud.items[i].placement.legacyFrame) Vector4Copy(hud.items[i].mainColor,fill);
                float *ink=HudClipColor(frac,fill);
                Vector4Copy(ink,fill);
            }
            CG_FilledBar(r.x,r.y,r.w,r.h,fill,fill,bg,frac,16|64);
        }else CG_DrawHudText(r.x,r.y,text?text:va(WidgetStyle(id,1)&1?"%d %%":"%d",int(frac*100+.5f)),.18f,textColor,qtrue);
    }
}

static void CG_Draw2D( void ) {
    UpdateWaveWarning();
    XmodHud::BeginFrame(cgs.glconfig.vidWidth, cgs.glconfig.vidHeight);
    XmodHud::RuntimeBeginFrame(cgs.glconfig.vidWidth, cgs.glconfig.vidHeight);
	CG_ScreenFade();
    XmodHud::EditorDrawBackground();

	// Arnout: no 2d when in esc menu
	// FIXME: do allow for quickchat (bleh)
	// Gordon: Removing for now
/*	if( trap_Key_GetCatcher() & KEYCATCH_UI ) {
		return;
	}*/

	if( cg.snap->ps.pm_type == PM_INTERMISSION ) {
        XmodHud::EditorClose(true);
		CG_DrawIntermission();
		return;
	} else {
		if( cgs.dbShowing ) {
			CG_Debriefing_Shutdown();
		}
	}

	if( cg.editingSpeakers ) {
		CG_SpeakerEditorDraw();
		return;
	}

	//bani - #127 - no longer cheat protected, we draw crosshair/reticle in non demoplayback
	if ( cg_draw2D.integer == 0 && !XmodHud::EditorActive() ) {
		if( cg.demoPlayback ) {
			return;
		}
		// Jaybird - do not draw crosshair if on spectator
		if( cg.snap->ps.persistant[PERS_TEAM] != TEAM_SPECTATOR )
			CG_DrawCrosshair();
		CG_DrawFlashFade();
		return;
	}

	if( !cg.cameraMode ) {
        // World markers are a background HUD layer. Menus, portraits, medals,
        // text and all other HUD elements must be painted over them.
        if (cg_drawObjectiveIndicators.integer && !cg.showScores &&
            !CG_FadeColor(cg.scoreFadeTime, FADE_TIME) &&
            cg.snap->ps.persistant[PERS_TEAM] != TEAM_SPECTATOR &&
            (cg.snap->ps.stats[STAT_HEALTH] > 0 || (cg.snap->ps.pm_flags & PMF_FOLLOW))) {
            CG_DrawObjectiveIndicators();
        }
		CG_DrawFlashBlendBehindHUD();

		if ( cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR ) {
			CG_DrawSpectator();
			CG_DrawCrosshair();
			CG_DrawCrosshairNames();

			// NERVE - SMF - we need to do this for spectators as well
			CG_DrawTeamInfo();
		} else {
    		CG_DrawCrosshairNames();

			// don't draw any status if dead
			if ( cg.snap->ps.stats[STAT_HEALTH] > 0 || (cg.snap->ps.pm_flags & PMF_FOLLOW) ) {

				CG_DrawCrosshair();

				CG_DrawNoShootIcon();
			}

			CG_DrawTeamInfo();

			if ( cg_drawStatus.integer ) {
				Menu_PaintAll();
				CG_DrawTimedMenus();
			}
		}

		CG_DrawVote();
	}

	// don't draw center string if scoreboard is up
	if ( !CG_DrawScoreboard() ) {
		CG_DrawDeathmatchHUD();
		CG_DrawWoundedNames();
		// World-space player labels belong to the live HUD.
		const clientInfo_t &viewer = cgs.clientinfo[cg.snap->ps.clientNum];
		if (viewer.team == TEAM_SPECTATOR && (viewer.shoutcaster || cgs.spectatorNames)) {
			CG_ShoutcasterItems();
		}
        CG_DrawExtraWidgets();
		if( cg.snap->ps.persistant[PERS_TEAM] != TEAM_SPECTATOR ) {
			rectDef_t rect;

			if( cg.snap->ps.stats[STAT_HEALTH] > 0 ) {
				CG_DrawPlayerStatus();
				CG_DrawObjectiveStatus();
				CG_DrawPlayerStats();
			}

			CG_DrawLivesLeft();

			// Cursor hint
			rect.w = rect.h = 48;
			rect.x = .5f * Ccg_WideX(SCREEN_WIDTH) - .5f * rect.w;
			rect.y = 260;
			CG_DrawCursorhint( &rect );

			// Stability bar
			rect.x = 50;
			rect.y = 208;
			rect.w = 10;
			rect.h = 64;
			CG_DrawWeapStability( &rect );

			// Stats Debugging
			CG_DrawStatsDebug();
		}

		if (!cg_paused.integer) {
			CG_DrawUpperRight();

		}

		CG_DrawLagometer();
		CG_DrawDisconnect();
        if (!cg_paused.integer) CG_DrawRoundStats(0);

		CG_DrawCenterString();
		CG_DrawBCenterString();
		CG_DrawArtilleryHint();
		CG_DrawKillSpreeMessages();
		CG_DrawKillNotifications();  // Custom kill/death notifications
		CG_DrawPMItems();
		CG_DrawPMItemsBig();

		CG_DrawFollow();
		CG_DrawWarmup();

		CG_DrawNotify();

		if ( cg_drawCompass.integer || cgs.autoMapExpanded || cg.time-cgs.autoMapExpandTime<250 ) {
			CG_DrawNewCompass();
		}


		CG_DrawObjectiveInfo();

		CG_DrawSpectatorMessage();

		CG_DrawLimboMessage();
	} else {
		if(cgs.eventHandling != (qboolean)CGAME_EVENT_NONE) {
//			qboolean old = cg.showGameView;

//			cg.showGameView = qfalse;
			// draw cursor
			trap_R_SetColor( NULL );
			CG_DrawPic( cgDC.cursorx-14, cgDC.cursory-14, 32, 32, cgs.media.cursorIcon);
//			cg.showGameView = old;
		}
	}

	if( cg.showFireteamMenu ) {
		CG_Fireteams_Draw();
	}

	// Info overlays
	CG_DrawOverlays();

	// OSP - window updates
	CG_windowDraw();

	// Ridah, draw flash blends now
	CG_DrawFlashBlend();

	CG_DrawDemoRecording();
    CG_DrawMissileCamera();
    XmodHud::EditorDraw();
}

// NERVE - SMF
void CG_StartShakeCamera( float p ) {
	cg.cameraShakeScale = p;

	cg.cameraShakeLength = 1000 * (p*p);
	cg.cameraShakeTime = int(cg.time + cg.cameraShakeLength);
	cg.cameraShakePhase = crandom()*M_PI; // start chain in random dir
}

void CG_ShakeCamera() {
	float x, val;

	if ( cg.time > cg.cameraShakeTime ) {
		cg.cameraShakeScale = 0; // JPW NERVE all pending explosions resolved, so reset shakescale
		return;
	}
	
	// JPW NERVE starts at 1, approaches 0 over time
	x = (cg.cameraShakeTime - cg.time) / cg.cameraShakeLength;

	// ydnar: move the camera
	#if 0
		// up/down
		val = sin(M_PI * 8 * x + cg.cameraShakePhase) * x * 18.0f * cg.cameraShakeScale;
		cg.refdefViewAngles[0] += val; 

		// left/right
		val = sin(M_PI * 15 * x + cg.cameraShakePhase) * x * 16.0f * cg.cameraShakeScale;
		cg.refdefViewAngles[1] += val;
	#else
		// move
		val = sin( M_PI * 7 * x + cg.cameraShakePhase ) * x * 4.0f * cg.cameraShakeScale;
		cg.refdef.vieworg[ 2 ] += val;
		val = sin( M_PI * 13 * x + cg.cameraShakePhase ) * x * 4.0f * cg.cameraShakeScale;
		cg.refdef.vieworg[ 1 ] += val;
		val = cos( M_PI * 17 * x + cg.cameraShakePhase ) * x * 4.0f * cg.cameraShakeScale;
		cg.refdef.vieworg[ 0 ] += val;
	#endif

	AnglesToAxis( cg.refdefViewAngles, cg.refdef.viewaxis );
}
// -NERVE - SMF

void CG_DrawMiscGamemodels( void ) {
	int i, j;
	refEntity_t ent;
	int drawn = 0;

	memset( &ent, 0, sizeof( ent ) );

	ent.reType = RT_MODEL;
	ent.nonNormalizedAxes =	qtrue;
	
	// ydnar: static gamemodels don't project shadows
	ent.renderfx = RF_NOSHADOW;
	
	for( i = 0; i < cg.numMiscGameModels; i++ ) {
		const auto &model = cgs.miscGameModels[i];
		if (!model.model) continue;
		if( model.radius ) {
			// Small margin for camera shake applied after the frustum was set up.
			if( CG_CullPointAndRadius( model.org, model.radius + 8.0f ) ) {
				++cgRenderBudget.miscCull;
				continue;
			}
		}

		if (!trap_R_inPVS(cg.refdef_current->vieworg, model.org)) {
			// Only static decoration can use bounds as a fallback. Never resurrect
			// hidden snapshot entities, players, or destroyed objectives.
			bool visible = false;
			const float range = 1024.0f + model.radius;
			if (model.radius > 0 && DistanceSquared(cg.refdef_current->vieworg, model.org) <= range * range) {
				for (const auto &point : model.visibilityPoints) {
					if (trap_R_inPVS(cg.refdef_current->vieworg, point)) {
						visible = true;
						break;
					}
				}
			}
			if (!visible) {
				++cgRenderBudget.miscPvs;
				continue;
			}
			++cgRenderBudget.miscSaved;
		}

		VectorCopy( cgs.miscGameModels[i].org, ent.origin );
		VectorCopy( cgs.miscGameModels[i].org, ent.oldorigin );
		VectorCopy( cgs.miscGameModels[i].org, ent.lightingOrigin );

/*		{
			vec3_t v;
			vec3_t vu = { 0.f, 0.f, 1.f };
			vec3_t vl = { 0.f, 1.f, 0.f };
			vec3_t vf = { 1.f, 0.f, 0.f };

			VectorCopy( cgs.miscGameModels[i].org, v );
			VectorMA( v, cgs.miscGameModels[i].radius, vu, v );
			CG_RailTrail2( NULL, cgs.miscGameModels[i].org, v );

			VectorCopy( cgs.miscGameModels[i].org, v );
			VectorMA( v, cgs.miscGameModels[i].radius, vf, v );
			CG_RailTrail2( NULL, cgs.miscGameModels[i].org, v );

			VectorCopy( cgs.miscGameModels[i].org, v );
			VectorMA( v, cgs.miscGameModels[i].radius, vl, v );
			CG_RailTrail2( NULL, cgs.miscGameModels[i].org, v );

			VectorCopy( cgs.miscGameModels[i].org, v );
			VectorMA( v, -cgs.miscGameModels[i].radius, vu, v );
			CG_RailTrail2( NULL, cgs.miscGameModels[i].org, v );

			VectorCopy( cgs.miscGameModels[i].org, v );
			VectorMA( v, -cgs.miscGameModels[i].radius, vf, v );
			CG_RailTrail2( NULL, cgs.miscGameModels[i].org, v );

			VectorCopy( cgs.miscGameModels[i].org, v );
			VectorMA( v, -cgs.miscGameModels[i].radius, vl, v );
			CG_RailTrail2( NULL, cgs.miscGameModels[i].org, v );
		}*/

		for( j = 0; j < 3; j++ ) {
			VectorCopy( cgs.miscGameModels[i].axes[j], ent.axis[j] );
		}
		ent.hModel = cgs.miscGameModels[i].model;
		
		trap_R_AddRefEntityToScene( &ent );

		drawn++;
	}
	cgRenderBudget.misc += drawn;
}

/*
=====================
CG_DrawMissileCamera

Draws a picture-in-picture view from a missile's perspective.
Controlled by server cvar g_missileCams and client cvar cg_drawCam.
=====================
*/
static void DrawMissileOverlay(float x,float y,float w,float h,int weapon) {
	// Draw standard white crosshair in center of camera window
	{
		float chSize = min(64.f,min(w,h));
		float cx = x + w * 0.5f - chSize * 0.5f;
		float cy = y + h * 0.5f - chSize * 0.5f;
		trap_R_SetColor( colorWhite );
		CG_DrawPic( cx, cy, chSize, chSize, cgs.media.crosshairShader[0] );
		trap_R_SetColor( NULL );
	}

	// Draw label text
    if(w<110||y<16)return;
	const char *label;
	if ( weapon == WP_PANZERFAUST ) {
		label = "MISSILE CAM";
	} else if ( weapon == WP_GPG40 || weapon == WP_M7 ) {
		label = "RIFLENADE CAM";
	} else {
		label = "MORTAR CAM";
	}

	vec4_t colorShade = { 0, 0, 0, 0.8f };
	vec4_t color = { 1, 1, 1, 0.8f };
    if (cg_uiStyle.integer)
        CG_DrawHudText(x+33, y-15, label, .18f, color, qtrue);
    else {
        CG_DrawSmallStringColor((int)x+32, (int)y-14, label, colorShade);
        CG_DrawSmallStringColor((int)x+33, (int)y-15, label, color);
    }
}

void CG_DrawMissileCamera( void ) {
	if ( !cg.latestMissile || !cg_drawCam.integer || !cgs.sv_missileCams ) {
		return;
	}

	if ( cg.showGameView || cg.intermissionStarted ) {
		return;
	}

	// Skip when spectating other players
	if ( cg.snap->ps.pm_flags & PMF_FOLLOW ) {
		return;
	}

	centity_t *cent = cg.latestMissile;
	const entityState_t *s1 = &cent->currentState;
	float x, y, w, h;
	refdef_t refdef;
	vec3_t forward;

	// Save state that CG_AddPacketEntities modifies
	centity_t *savedMissile = cg.latestMissile;
	centity_t *savedSatchel = cg.satchelCharge;

    static const int camera=XmodHud::FindComponent("missile_camera");
    XmodHud::Rect rect;
    if(!XmodHud::ResolveSceneRect(camera,rect,8.f))return;
    const auto view=XmodHud::CurrentViewport();
    x=rect.x;y=rect.y;w=rect.w;h=rect.h;
    const auto pixels=view.ToPixels(rect);
    float ax=pixels.x,ay=pixels.y,aw=pixels.w,ah=pixels.h;
    trap_R_SaveViewParms();

	memset( &refdef, 0, sizeof( refdef ) );
	memcpy( refdef.areamask, cg.snap->areamask, sizeof( refdef.areamask ) );
	AxisClear( refdef.viewaxis );

	refdef.fov_x = cg.refdef_current->fov_x;
	refdef.fov_y = cg.refdef_current->fov_y;
	refdef.x = (int)ax;
	refdef.y = (int)ay;
	refdef.width = (int)aw;
	refdef.height = (int)ah;
	refdef.time = cg.time;

	// Position camera at missile location
	VectorCopy( cent->lerpOrigin, refdef.vieworg );

	// Compute camera angles from missile's current velocity (flight direction)
	vec3_t velocity;
	vec3_t angles;
	BG_EvaluateTrajectoryDelta( &s1->pos, cg.time, velocity, qfalse, s1->effect2Time );
	vectoangles( velocity, angles );
	angles[ROLL] = 0;
	AnglesToAxis( angles, refdef.viewaxis );

	// Push camera forward a bit for rockets (not rifle grenades which tumble)
	if ( s1->weapon != WP_GPG40 && s1->weapon != WP_M7 ) {
		AngleVectors( angles, forward, NULL, NULL );
		VectorMA( refdef.vieworg, 32.0f, forward, refdef.vieworg );
	}

	refdef_t *savedRefdef = cg.refdef_current;
	cg.refdef_current = &refdef;

	trap_R_ClearScene();

	CG_SetupFrustum();

	if ( !cg.hyperspace ) {
		CG_AddPacketEntities();
		CG_AddMarks();
		CG_AddParticles();
		CG_AddLocalEntities();
		CG_AddSmokeSprites();
		CG_AddFlameChunks();
		CG_AddTrails();
	}

	refdef.time = cg.time;
	trap_SetClientLerpOrigin( refdef.vieworg[0], refdef.vieworg[1], refdef.vieworg[2] );
	trap_R_RenderScene( &refdef );

	cg.refdef_current = savedRefdef;

	// Restore state
	cg.latestMissile = savedMissile;
	cg.satchelCharge = savedSatchel;

	// Restore render state
	trap_R_RestoreViewParms();

    DrawMissileOverlay(x,y,w,h,s1->weapon);
}

/*
=====================
CG_DrawActive

Perform all drawing needed to completely fill the screen
=====================
*/
void CG_DrawActive( stereoFrame_t stereoView ) {
	float		separation;
	vec3_t		baseOrg;

	// optionally draw the info screen instead
	if ( !cg.snap ) {
		CG_DrawInformation( qfalse );
		return;
	}

	// optionally draw the tournement scoreboard instead
	/*if ( cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR &&
		( cg.snap->ps.pm_flags & PMF_SCOREBOARD ) ) {
		CG_DrawTourneyScoreboard();
		return;
	}*/

	switch ( stereoView ) {
	case STEREO_CENTER:
		separation = 0;
		break;
	case STEREO_LEFT:
		separation = -cg_stereoSeparation.value / 2;
		break;
	case STEREO_RIGHT:
		separation = cg_stereoSeparation.value / 2;
		break;
	default:
		separation = 0;
		CG_Error( "CG_DrawActive: Undefined stereoView" );
	}


	// clear around the rendered view if sized down
	CG_TileClear();

	// offset vieworg appropriately if we're doing stereo separation
	VectorCopy( cg.refdef_current->vieworg, baseOrg );
	if ( separation != 0 ) {
		VectorMA( cg.refdef_current->vieworg, -separation, cg.refdef_current->viewaxis[1], cg.refdef_current->vieworg );
	}

	cg.refdef_current->glfog.registered = qfalse;	// make sure it doesn't use fog from another scene

	CG_ActivateLimboMenu();

//	if( cgs.ccCurrentCamObjective == -1 ) {
//		if( cg.showGameView ) {
//			CG_FillRect( 0, 0, 640, 480, colorBlack );
//			CG_LimboPanel_Draw();
//			return;
//		}
//	}

	// Jaybird - just a note, this is the movie rendering part of the limbo panel.  It needs to be drawn on a 640x480 grid (at least for now)
	if (cg.showGameView) {
		CG_LimboPanel_SetCameraViewport(*cg.refdef_current);
	}

	CG_ShakeCamera();		// NERVE - SMF

    molotov::populatePolyBuffers();
	CG_PB_RenderPolyBuffers(); // Gordon

	// Gordon
	if (!cgRenderBudget.miscSubmitted) CG_DrawMiscGamemodels();

	if( !(cg.limboEndCinematicTime > cg.time && cg.showGameView) ) {
        if(XmodHud::EditorActive() && !cg.showGameView){
            // Preserve the main view's FOV and offsets in the editor canvas.
            const auto canvas=XmodHud::EditorCanvas();
            const float factor=canvas.w/Ccg_WideX(SCREEN_WIDTH);
            refdef_t preview=*cg.refdef_current;
            preview.x=int(preview.x*factor);
            preview.y=int(preview.y*factor);
            preview.width=int(preview.width*factor+.5f);
            preview.height=int(preview.height*factor+.5f);
            trap_R_RenderScene(&preview);
        }else trap_R_RenderScene(cg.refdef_current);
	}

	// restore original viewpoint if running stereo
	if ( separation != 0 ) {
		VectorCopy( baseOrg, cg.refdef_current->vieworg );
	}

	if( !cg.showGameView ) {
		// draw status bar and other floating elements
		CG_Draw2D();
        CG_DrawGameState();
        console.draw();
		
	} else {
		CG_LimboPanel_Draw();
	}
}

/*
=============================
CG_SCSortDistance
=============================
*/
int QDECL CG_SCSortDistance( const void *a, const void *b ) {
	scItem_t *A = (scItem_t *)a;
	scItem_t *B = (scItem_t *)b;

	if( A->dist < B->dist ) {
		return 1;
	}
	else {
		return -1;
	}
}

/*
=============================
CG_ShoutcasterItems
=============================
*/
void CG_ShoutcasterItems() {
    if(XmodHud::EditorActive())return;
	int			i;
	centity_t	*cent;

	// Jaybird - Shoutcaster Items
	memset( cg.scItems, 0, MAX_SCITEMS * sizeof( cg.scItems[0] ));
	cg.numSCItems = 0;

	for( i = 0; i < MAX_ENTITIES && cg.numSCItems < MAX_SCITEMS; i++ ) {
		cent = &cg_entities[i];

		if( !cent->currentValid )
			continue;

		switch( cent->currentState.eType ) {
			case ET_MISSILE:
				CG_ShoutcasterDynamite( i );
				break;
			case ET_PLAYER:
				if (cg_drawSpectatorNames.integer && i < MAX_CLIENTS) CG_ShoutcasterPlayer(i);
				break;
			default:
				break;
		}
	}

	// Sort
	qsort( cg.scItems, cg.numSCItems, sizeof( cg.scItems[0] ), CG_SCSortDistance );

	// Draw
    auto *font = LegacyMeter() ? &cgs.media.legacyHudMono : &cgs.media.limboFont1;
	for( i = 0; i < cg.numSCItems; i++ ) {
        auto &item=cg.scItems[i];
        const float left=item.position[0]-.5f*CG_Text_Width_Ext(item.text,item.scale,0,font);
        CG_Text_Paint_Ext(left,item.position[1],item.scale,item.scale,item.color,item.text,0,0,ITEM_TEXTSTYLE_NORMAL,font);
	}
}
/*
=============================
CG_Shoutcaster_Dynamite
=============================
*/
void CG_ShoutcasterDynamite( int num ) {
	centity_t	*cent;
	vec3_t		origin;
	vec_t		position[2];

	cent = &cg_entities[num];
	if( cent->currentState.eType != ET_MISSILE || cent->currentState.weapon != WP_DYNAMITE || cent->currentState.teamNum >= 4)
		return;

	if( !cent->currentValid )
		return;

	// Ent visible?
	if (PointVisible(cent->lerpOrigin))
		cent->lastSeenTime = cg.time;

	// Break if no action
	if (!cent->lastSeenTime || cg.time - cent->lastSeenTime >= 1000)
		return;

	// Ent position
	VectorCopy(cent->lerpOrigin, origin);

	// Add height, plus a little
	origin[2] += 20;

	if ( !WorldToScreen(origin , position) ) {
		return;
	}

	cg.scItems[cg.numSCItems].position[0] = Ccg_Is43Screen() ? position[0] / cgs.screenXScale : position[0] / (cgs.screenXScale * cgs.r43da);
	cg.scItems[cg.numSCItems].position[1] = position[1] / cgs.screenYScale;

	// Distance to player
	cg.scItems[cg.numSCItems].dist = VectorDistance(cg.predictedPlayerState.origin, origin);
	cg.scItems[cg.numSCItems].scale = 120.f / max(1.f,cg.scItems[cg.numSCItems].dist);

	// Figure out color
	const DynamiteCountdown timer = CG_DynamiteCountdown(cent->currentState);
	CG_ColorForPercent(100.f * timer.fraction, cg.scItems[cg.numSCItems].color);
	cg.scItems[cg.numSCItems].color[3] = 1 - ((float)(cg.time - cent->lastSeenTime)/1000.f);

	// Center text
	cg.scItems[cg.numSCItems].text = va("%i", timer.seconds);

	// Paint the text.
	//CG_Text_Paint_Ext( position[0], position[1], scale, scale, color, str, 0, 0, ITEM_TEXTSTYLE_NORMAL, &cgs.media.limboFont1 );

	// Increment number of items
	cg.numSCItems++;
}

/*
=============================
CG_ShoutcasterPlayer
=============================
*/
void CG_ShoutcasterPlayer( int num ) {
	vec3_t	origin;
	vec_t	position[2];
	centity_t	*cent;

	cent = &cg_entities[num];

	// Do nothing if not on a team
	if( cgs.clientinfo[num].team != TEAM_ALLIES && cgs.clientinfo[num].team != TEAM_AXIS )
		return;

	if( !cent->currentValid )
		return;;

	// Player position
	VectorCopy(cent->lerpOrigin, origin);

	// Player visible?
	origin[2] += 24;
	if (PointVisible(origin))
		cent->lastSeenTime = cg.time;

	// Break if no action
	if (!cent->lastSeenTime || cg.time - cent->lastSeenTime >= 1000)
		return;

	// Add player height, plus a little
	// Remainder from what was not added above
	origin[2] += 32;

	if ( !WorldToScreen(origin , position) ) {
		return;
	}

	// Set up the Shoutcaster item
	cg.scItems[cg.numSCItems].position[0] = Ccg_Is43Screen() ? position[0] / cgs.screenXScale : position[0] / (cgs.screenXScale * cgs.r43da);
	cg.scItems[cg.numSCItems].position[1] = position[1] / cgs.screenYScale;

	// Distance to player
	cg.scItems[cg.numSCItems].dist = VectorDistance(cg.predictedPlayerState.origin, origin);
	cg.scItems[cg.numSCItems].scale = 120.f / max(1.f,cg.scItems[cg.numSCItems].dist);

	// Figure out color
	cg.scItems[cg.numSCItems].color[0] = cg.scItems[cg.numSCItems].color[1] = cg.scItems[cg.numSCItems].color[2] = 1.f;
	cg.scItems[cg.numSCItems].color[3] = 1 - ((float)(cg.time - cent->lastSeenTime)/1000.f);

	// Center text
	cg.scItems[cg.numSCItems].text = cgs.clientinfo[num].name;

	// Paint the text.
	//CG_Text_Paint_Ext( position[0], position[1], scale, scale, color, str, 0, 0, ITEM_TEXTSTYLE_NORMAL, &cgs.media.limboFont1 );

	// Increment number of items
	cg.numSCItems++;
}

//is point visible from camera viewpoint?
qboolean PointVisible( vec3_t point ) {
	trace_t trace;

	CG_Trace_World( &trace, cg.refdef_current->vieworg, NULL, NULL, point, 0, MASK_SOLID );

	if ( trace.fraction != 1.0 ) {
		return qfalse;
	}
	return qtrue;
}

// Preview transient fields through the same component frame and font path as
// live events. No temporary snapshot, command, timer or queue changes.
bool CG_DrawHudEventSample(const char *id) {
    if(!id || !XmodHud::IsSamplePass())return false;
    if(!strcmp(id,"artillery_hint")){CG_DrawArtilleryHint();return true;}
    if(!strcmp(id,"banner")){
        DrawBanner(XmodHud::CompactSample(id)?"Welcome to ET!":
                   "Welcome to Enemy Territory! Join your squad and prepare to escort the tank.",colorWhite);
        return true;
    }
    if(!cg.snap)return false;
    const int slot=XmodHud::FindComponent(id);
    if(slot<0)return false;
    const auto is=[id](const char *key){return !strcmp(id,key);};
    const auto &props=XmodHud::ActiveProfile().items[slot];
    const bool legacy=props.placement.legacyFrame;
    if(is("missile_camera")){
        // Render the map from a copy of the current view. Do not synthesize
        // a missile or run entity/particle simulation a second time.
        XmodHud::Rect rect;
        if(!cg.refdef_current||!XmodHud::ResolveSceneRect(slot,rect,8.f))return false;
        const auto pixels=XmodHud::CurrentViewport().ToPixels(rect);
        refdef_t view=*cg.refdef_current;
        view.x=int(pixels.x);view.y=int(pixels.y);
        view.width=int(pixels.w);view.height=int(pixels.h);
        view.time=cg.time;
        trap_R_SaveViewParms();
        trap_R_ClearScene();
        trap_R_RenderScene(&view);
        trap_R_RestoreViewParms();
        DrawMissileOverlay(rect.x,rect.y,rect.w,rect.h,WP_PANZERFAUST);
        return true;
    }
    if(is("lives")){CG_DrawLivesLeft();return true;}
    if(is("spectator")){CG_DrawSpectator();return true;}
    if(is("crosshair_name")){
        XmodHud::ComponentScope scope(id);
        CG_DrawCrosshairLabel(legacy?"^3Example_Player":"[E] General ^3Example_Player",colorWhite,
                              WidgetStyle(id,3)&1?qfalse:qtrue);
        return true;
    }
    if(is("objective_status")){CG_DrawObjectiveStatus();return true;}
    if(is("crosshair_bar")){
        vec4_t bg={.05f,.05f,.05f,.6f};
        CG_DrawCrosshairMeter(.65f+.25f*sinf(cg.time*.001f),colorGreen,bg);
        return true;
    }
    if (is("health")) { DrawHudHealth(120); return true; }
    if (is("xp")) { DrawHudXP(12345, false); return true; }
    if (is("ammo")) { DrawHudAmmo(true); return true; }
    if (is("weapon_icon")) { DrawHudWeaponIcon(true); return true; }
    if (is("skills")) {
        clientInfo_t sample = {};
        sample.cls = PC_MEDIC;
        for (int j = 0; j < SK_NUM_SKILLS; ++j) sample.skill[j] = 1 + j % 4;
        DrawHudSkills(&sample);
        return true;
    }
    if(is("health_bar")||is("stamina_bar")||
       is("charge_bar")||is("breath_bar")||is("weapon_heat")||is("weapon_stability")||is("clip_bar")){
        XmodHud::ComponentScope scope(id);
        XmodHud::Rect r;
        if(!(legacy&&XmodHud::BeginComponentFrame(id,r))){
            if(!XmodHud::RealBaseRect(slot,r)&&!XmodHud::InitialRect(slot,r))return false;
            XmodHud::SetCaptureHint(id,r);
        }
        {
            const float fraction=.55f+.34f*sinf(cg.time*.0011f+slot);
            vec4_t bg;statusGaugeTrack(bg,.3f);
            if(is("health_bar")||is("stamina_bar")||is("charge_bar")||is("breath_bar")){
                rectDef_t box={r.x,r.y,r.w,r.h};
                float *fill=is("health_bar")?((WidgetStyle(id,1)&1)&&fraction<.4f?colorRed:colorGreen):
                            is("charge_bar")?colorWhite:is("breath_bar")?colorBlue:colorYellow;
                if(!legacy && box.w>box.h)CG_FilledBar(r.x,r.y,r.w,r.h,fill,NULL,bg,fraction,16|64);
                else drawStatusGauge(&box,fraction,fill,bg,is("charge_bar"));
            }else{
                const int flags=XmodHud::DefaultBarFlags(id,0);
                if(is("clip_bar")){
                    float *fill=WidgetStyle(id)&1?HudClipColor(fraction,colorWhite):colorWhite;
                    CG_FilledBar(r.x,r.y,r.w,r.h,fill,NULL,bg,fraction,flags);
                }else CG_FilledBar(r.x,r.y,r.w,r.h,colorGreen,colorRed,bg,fraction,flags);
            }
        }
        return true;
    }
    if(!legacy)return false;
    if(is("disconnect")||is("powerups")){
        XmodHud::ComponentScope scope(id);
        XmodHud::Rect frame;
        if(!XmodHud::BeginComponentFrame(id,frame))return false;
        trap_R_SetColor(nullptr);
        CG_DrawPic(0,0,frame.w,frame.h,is("powerups")?cgs.media.objectiveShader:cgs.media.disconnectIcon);
        if(is("disconnect")&&!(WidgetStyle(id,0)&1)){
            XmodHud::Rect position;
            if(XmodHud::ResolvedRect(slot,position)){
                const auto &p=XmodHud::ActiveProfile().items[slot];
                // A preview must not be mistaken for an actual network failure.
                const char *s=va("[Sample] %s",CG_TranslateString("Connection Interrupted"));
                const float scale=.35f*p.scale;
                auto *font=&cgs.media.legacyHudMono;
                const float unit=frame.w/max(1.f,position.w);
                const float left=(Ccg_WideX(SCREEN_WIDTH)*.5f-position.x)*unit-CG_Text_Width_Ext(s,scale,0,font)*.5f;
                CG_Text_Paint_Ext(left,(100-position.y)*unit,scale,scale,colorWhite,s,0,0,0,font);
            }
        }
        return true;
    }
    const bool percent=is("charge_text")||is("sprint_text")||is("breath_text");
    const bool counter=percent||is("rank_text");
    if(!counter && !is("xp_gain") && !is("reinforcement") && !is("spawn_timer") &&
       !is("center") && !is("objective_text") && !is("spectator_hint") &&
       !is("limbo_hint") && !is("follow") && !is("warmup") &&
       !is("warmup_title") && !is("demo"))return false;

    XmodHud::ComponentScope scope(id);
    XmodHud::Rect frame;
    if(!XmodHud::BeginComponentFrame(id,frame))return false;
    if(counter){
        const char *text = percent ? ((WidgetStyle(id,1)&1)?"85 %":"85") :
                                     miniRankNames_Allies[NUM_EXPERIENCE_LEVELS-1];
        CG_DrawLegacyCounter(frame,text,is("rank_text")?.20f:.25f,colorWhite);
    }else if(is("xp_gain")){
        const int flags=WidgetStyle(id,1);
        float edge=(flags&1)?0.f:frame.h;
        const int count=(flags&4)?1:1+(cg.time/1000)%3;
        const int value=(flags&8)?3:count*3;
        const char *reason=skillNames[SK_LIGHT_WEAPONS];
        if(DrawLegacyGain(frame,edge,flags,value,reason,SK_LIGHT_WEAPONS,count,1.f))
            DrawLegacyGain(frame,edge,flags,3,flags&4?reason:skillNames[SK_BATTLE_SENSE],
                           flags&4?SK_LIGHT_WEAPONS:SK_BATTLE_SENSE,1,1.f);
    }else if(is("reinforcement")||is("spawn_timer")){
        const int flags=WidgetStyle(id);
        const bool enemy=is("spawn_timer");
        DrawFrameLines(frame,(flags&1)?"03":"3",.19f,enemy?colorRed:(flags&2)?colorYellow:colorWhite,
                       &cgs.media.legacyHudFont);
    }else if(is("spectator_hint")){
        const char *key=BindingFromName("openlimbomenu");
        DrawLegacySpectatorHint(frame,Q_stricmp(key,"(openlimbomenu)")?key:"ESCAPE");
    }else if(is("limbo_hint")){
        DrawLegacyLimboHint(frame,true);
    }else if(is("follow")){
        clientInfo_t subject={};
        subject.infoValid=qtrue;
        subject.team=TEAM_ALLIES;
        subject.cls=PC_MEDIC;
        subject.rank=1;
        Q_strncpyz(subject.name,"^3Example_Player",sizeof(subject.name));
        DrawFramedFollow(frame,&subject);
    }else if(is("warmup")){
        DrawLegacyReadyPrompt(true);
    }else if(is("warmup_title")){
        const int seconds=10-(cg.time/1000)%10;
        DrawFrameLines(frame,va("%s %s%d",CG_TranslateString("^3WARMUP:^* Match begins in"),
                              seconds<4?"^1":"^2",seconds),.35f,colorWhite);
    }else if(is("demo")){
        const char *state=CG_TranslateString("RECORD");
        DrawFrameLines(frame,(WidgetStyle(id,1)&1)?va("%s demo test: 1024k ",state):state,.22f,colorWhite);
    }else if(is("objective_text")){
        DrawFrameLines(frame,CG_TranslateString("Escort the Tank to the Bank."),.22f,colorWhite);
    }else{
        DrawFrameLines(frame,"The Allies have stolen the tank!\nEscort it to the bank.",.22f,colorWhite);
    }
    return true;
}
