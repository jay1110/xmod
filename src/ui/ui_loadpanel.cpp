#include <bgame/impl.h>

qboolean	bg_loadscreeninited = qfalse;
fontInfo_t	bg_loadscreenfont1;
fontInfo_t	bg_loadscreenfont2;

void UI_LoadPanel_RenderHeaderText( panel_button_t* button );
void UI_LoadPanel_RenderLoadingText( panel_button_t* button );
void UI_LoadPanel_RenderPercentageMeter( panel_button_t* button );

// panel_button_text_t FONTNAME = { SCALEX, SCALEY, COLOUR, STYLE, FONT };

panel_button_text_t missiondescriptionTxt = {
	0.2f, 0.2f,
	{ .88f, .92f, .95f, 1.f },
	0, 0,
	&bg_loadscreenfont2,
};

panel_button_text_t missiondescriptionHeaderTxt = {
	0.2f, 0.2f,
	{ 1.f, .71f, .25f, 1.f },
	 0,ITEM_ALIGN_CENTER,
	&bg_loadscreenfont2,
};

panel_button_text_t campaignpheaderTxt = {
	0.2f, 0.2f,
	{ 1.f, .71f, .25f, 1.f },
	0, 0,
	&bg_loadscreenfont2,
};

panel_button_text_t campaignpTxt = {
	0.35f, 0.35f,
	{ 1.f, .71f, .25f, 1.f },
	0, 0,
	&bg_loadscreenfont2,
};

panel_button_t loadScreenMap = {
	"gfx/xmod_ui/background",
	NULL,
	{ 0, 0, 440, 480 },	// shouldn't this be square??
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	NULL,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/	
	BG_PanelButtonsRender_Img,
	NULL,
};

panel_button_t loadScreenBack = {
	"gfx/xmod_ui/panel",
	NULL,
	{ 440, 0, 200, 480 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	NULL,	/* font		*/
	NULL,	/* keyDown	*/
	NULL,	/* keyUp	*/	
	BG_PanelButtonsRender_Img,
	NULL,
};

/*panel_button_t loadingPanelHeaderText = {
	NULL,
	"***TOP SECRET***",
	{ 440, 72, 200, 32 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	&missiondescriptionHeaderTxt,
	NULL,
	NULL,
	BG_PanelButtonsRender_Text,
	NULL,
};*/

panel_button_t loadingPanelText = {
	NULL,
	NULL,
	{ 460, 72, 160, 244 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	&missiondescriptionTxt,	/* font		*/
	NULL,					/* keyDown	*/
	NULL,					/* keyUp	*/
	UI_LoadPanel_RenderLoadingText,
	NULL,
};

/*panel_button_t campaignheaderPanelText = {
	NULL,
	"Connecting to:",
	{ 456, 24, 152, 232 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	&campaignpheaderTxt,
	NULL,
	NULL,
	BG_PanelButtonsRender_Text,
	NULL,
};
*/
panel_button_t campaignPanelText = {
	NULL,
	NULL, //"CONNECTING...",
	{ 470, 33, 152, 232 },
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	&campaignpTxt,			/* font		*/
	NULL,					/* keyDown	*/
	NULL,					/* keyUp	*/
	UI_LoadPanel_RenderHeaderText,
	NULL,
};

panel_button_t* loadpanelButtons[] = {
	&loadScreenMap, &loadScreenBack,


	&loadingPanelText, /*&loadingPanelHeaderText,*/

	/*&campaignheaderPanelText,*/ &campaignPanelText,

	NULL,
};

/*
================
CG_DrawConnectScreen
================
*/

// TCE2 uses an 852x480 design canvas. Map it onto Xmod's virtual viewport.
static float panelScale() { return Com_Clamp(0, 1, Cui_WideX(640) / 852.f); }
static float panelX(float x) { return x * panelScale() + (Cui_WideX(640) - 852 * panelScale()) * .5f; }
static float panelY(float y) { return y * panelScale() + 240 * (1 - panelScale()); }
static vec4_t tceModernAmber={.96f,.73f,.27f,1}, tceModernWhite={.93f,.96f,.98f,1}, tceModernMuted={.55f,.64f,.72f,1};
static void TCE_ModernPanel(float x,float y,float w,float h,float alpha) {
    vec4_t fill={.035f,.055f,.075f,alpha};
    UI_FillRect(panelX(x),panelY(y),w*panelScale(),h*panelScale(),fill);
}
static void TCE_ModernImage(const char *name,float x,float y,float w,float h) {
    UI_DrawHandlePic(panelX(x),panelY(y),w*panelScale(),h*panelScale(),trap_R_RegisterShaderNoMip(name));
}
static void TCE_ModernText(float x,float y,float scale,float width,float *color,const char *text,int strong) {
    fontInfo_t *font=strong?&bg_loadscreenfont1:&bg_loadscreenfont2;
    scale *= panelScale();
    int ink=uiInfo.uiDC.textWidthExt(text,scale,0,font);
    if(ink>(width*panelScale())) scale*=(width*panelScale())/ink;
    Text_Paint_Ext(panelX(x),panelY(y),scale,scale,color,text,0,0,0,font);
}
static void TCE_ModernParagraph(float x,float y,float scale,float width,float step,int lines,float *color,const char *text) {
    char buffer[MAX_STRING_CHARS];
    Q_strncpyz(buffer,text,sizeof(buffer));
    char *line=buffer;
    while(*line && lines-->0) {
        char *end=line,*space=NULL;
        while(*end && *end!='\n') {
            if(*end==' ') space=end;
            if(uiInfo.uiDC.textWidthExt(line,scale*panelScale(),(int)(end-line+1),&bg_loadscreenfont2)>(width*panelScale()) && end>line) {
                if(space && space>line)end=space;
                break;
            }
            ++end;
        }
        char saved=*end; *end=0;
        TCE_ModernText(x,y,scale,width,color,line,0);
        if(!saved)break;
        *end=saved; line=end+(*end==' ' || *end=='\n');y+=step;
    }
}
static float TCE_ModernProgress(int used,int total) {
    return total>0?Com_Clamp(0,1,(float)used/total):-1;
}
static void TCE_ModernBar(float x,float y,float w,float h,float progress,int ms) {
    TCE_ModernPanel(x,y,w,h,1);
    float left=progress<0?(w*.8f)*(ms%2000)/2000.f:0;
    UI_FillRect(panelX(x+left),panelY(y),w*(progress<0?.2f:progress)*panelScale(),h*panelScale(),tceModernAmber);
}
static int UI_ModernCounter(const char *name)
{
    float value=trap_Cvar_VariableValue(name);
    if(!(value>0))return 0;
    if(value>=2147483000.f)return 2147483000;
    return (int)value;
}

static void UI_DrawModernLoadPanel(qboolean ownerdraw)
{
    uiClientState_t state;
    char serverinfo[MAX_INFO_STRING],download[MAX_INFO_VALUE],image[MAX_QPATH],map[MAX_QPATH];
    char summary[512],size[64],total[64],rateText[64],eta[64];
    const char *status="Preparing game",*mapTitle="CONNECTING";
    int used,expected,start,elapsed,rate=0;float progress=-1;
    trap_GetClientState(&state);
    trap_GetConfigString(CS_SERVERINFO,serverinfo,sizeof(serverinfo));
    trap_Cvar_VariableStringBuffer("cl_downloadName",download,sizeof(download));
    map[0]=0;
    /* Old gamestate configstrings can belong to the previous server while a
     * challenge/download is in progress. Never label that as the new map. */
    if(state.connState>=CA_LOADING)
    {
        Q_strncpyz(map,Info_ValueForKey(serverinfo,"mapname"),sizeof(map));
        if(*map)mapTitle=map;
    }
    UI_DrawHandlePic(0,0,Cui_WideX(640),480,trap_R_RegisterShaderNoMip("gfx/xmod_ui/background"));
    TCE_ModernPanel(0,0,852,480,.62f);
    TCE_ModernText(26,42,.23f,800,tceModernAmber,XMOD_title,1);
    TCE_ModernText(26,76,.42f,800,tceModernWhite,mapTitle,1);
    TCE_ModernPanel(24,96,516,284,.96f);
    Com_sprintf(image,sizeof(image),"levelshots/%s",*map?map:"unknownmap");
    if(!trap_R_RegisterShaderNoMip(image))Q_strncpyz(image,"levelshots/unknownmap",sizeof(image));
    TCE_ModernImage(image,30,102,504,252);
    TCE_ModernText(38,371,.17f,480,tceModernMuted,*map?map:"Map preview available after server gamestate",0);
    TCE_ModernPanel(556,96,272,284,.96f);
    TCE_ModernText(572,121,.16f,240,tceModernAmber,"SERVER CONNECTION",1);
    TCE_ModernParagraph(572,145,.22f,240,16,3,tceModernWhite,state.servername);
    TCE_ModernParagraph(572,199,.17f,240,13,7,tceModernMuted,Info_ValueForKey(state.updateInfoString,"motd"));
    if(state.connState<CA_CONNECTED && *state.messageString)
        TCE_ModernParagraph(572,300,.17f,240,12,6,tceModernAmber,state.messageString);
    switch(state.connState)
    {
    case CA_CONNECTING:status=va(trap_TranslateString("Awaiting connection...%i"),state.connectPacketCount);break;
    case CA_CHALLENGING:status=va(trap_TranslateString("Awaiting challenge...%i"),state.connectPacketCount);break;
    case CA_CONNECTED:status=trap_TranslateString("Awaiting gamestate...");break;
    case CA_LOADING:status="Loading map and game assets";break;
    case CA_PRIMED:status="Waiting for first snapshot";break;
    case CA_ACTIVE:status="Connected";break;
    default:status="Preparing connection";break;
    }
    summary[0]=0;
    if(!ownerdraw && *download)
    {
        used=UI_ModernCounter("cl_downloadCount");expected=UI_ModernCounter("cl_downloadSize");
        start=UI_ModernCounter("cl_downloadTime");elapsed=trap_Milliseconds()-start;
        progress=TCE_ModernProgress(used,expected);
        if(start>0 && elapsed>=1000)rate=(int)((double)used*1000.0/(double)elapsed);
        UI_ReadableSize(size,sizeof(size),used);UI_ReadableSize(total,sizeof(total),expected);
        UI_ReadableSize(rateText,sizeof(rateText),rate);
        if(rate>0 && expected>used)UI_PrintTime(eta,sizeof(eta),(expected-used)/rate);
        else Q_strncpyz(eta,"estimating",sizeof(eta));
        Com_sprintf(summary,sizeof(summary),"%s / %s  |  %s/s  |  %s %s",size,
                    expected>0?total:"unknown size",rate>0?rateText:"--",trap_TranslateString("Estimated time left:"),eta);
        status=download;
        TCE_ModernText(572,288,.17f,240,tceModernAmber,"DOWNLOADING CONTENT",1);
    }
    TCE_ModernPanel(24,394,804,70,.96f);
    TCE_ModernText(38,415,.19f,770,tceModernWhite,status,1);
    TCE_ModernBar(38,429,776,5,progress,trap_Milliseconds());
    TCE_ModernText(38,452,.15f,770,tceModernMuted,*summary?summary:"ESC / cancel connection",0);
}

static qboolean connect_ownerdraw;
void UI_DrawLoadPanel( qboolean forcerefresh, qboolean ownerdraw, qboolean uihack ) {
	static qboolean inside = qfalse;

	if( inside ) {
		if( !uihack && trap_Cvar_VariableValue( "ui_connecting" ) ) {
			trap_Cvar_Set( "ui_connecting", "0" );
		}
		return;
	}

	connect_ownerdraw = ownerdraw;

	inside = qtrue;

	if( !bg_loadscreeninited ) {
		trap_R_RegisterFont( "ariblk", 27, &bg_loadscreenfont1 );
		trap_R_RegisterFont( "courbd", 30, &bg_loadscreenfont2 );

		BG_PanelButtonsSetup( loadpanelButtons );
		C_PanelButtonsSetup( loadpanelButtons, Cui_WideXoffset() );  // widescreen offset

		bg_loadscreeninited = qtrue;
	}

	UI_DrawModernLoadPanel(ownerdraw);

	if( forcerefresh ) {
		//trap_UpdateScreen();
	}

	if( !uihack && trap_Cvar_VariableValue( "ui_connecting" ) ) {
		trap_Cvar_Set( "ui_connecting", "0" );
	}

	inside = qfalse;
}

#define STARTANGLE 40
void UI_LoadPanel_RenderPercentageMeter( panel_button_t* button ) {
	float hunkfrac;
	float w, h;
	vec2_t org;
	polyVert_t verts[4];

	org[0] =	button->rect.x;
	org[1] =	button->rect.y;
	w =			button->rect.w;
	h =			button->rect.h;

	hunkfrac = 0.f;
	AdjustFrom640( &org[0], &org[1], &w, &h );
	SetupRotatedThing( verts, org, w, h, DEG2RAD((180-STARTANGLE) - ((180-(2*STARTANGLE)) * hunkfrac)) );

	trap_R_Add2dPolys( verts, 4, button->hShaderNormal );
}
/*
void UI_LoadPanel_RenderCampaignNameText( panel_button_t* button ) {
	uiClientState_t	cstate;
	char *s;

	trap_GetClientState( &cstate );

	s = Q_strupr( cstate.servername );

	Text_Paint_Ext( button->rect.x, button->rect.y, button->font->scalex, button->font->scaley, button->font->colour, s, 0, 14, 0, button->font->font );
}*/

void MiniAngleToAxis( vec_t angle, vec2_t axes[2] ) {
	axes[0][0] = (vec_t)sin( -angle );
	axes[0][1] = -(vec_t)cos( -angle );

	axes[1][0] = -axes[0][1];
	axes[1][1] = axes[0][0];
}

void SetupRotatedThing( polyVert_t* verts, vec2_t org, float w, float h, vec_t angle ) {
	vec2_t axes[2];

	MiniAngleToAxis( angle, axes );

	verts[0].xyz[0] = org[0] - (w * 0.5f) * axes[0][0];
	verts[0].xyz[1] = org[1] - (w * 0.5f) * axes[0][1];
	verts[0].xyz[2] = 0;
	verts[0].st[0] = 0;
	verts[0].st[1] = 1;
	verts[0].modulate[0] = 255;
	verts[0].modulate[1] = 255;
	verts[0].modulate[2] = 255;
	verts[0].modulate[3] = 255;

	verts[1].xyz[0] = verts[0].xyz[0] + w * axes[0][0];
	verts[1].xyz[1] = verts[0].xyz[1] + w * axes[0][1];
	verts[1].xyz[2] = 0;
	verts[1].st[0] = 1;
	verts[1].st[1] = 1;
	verts[1].modulate[0] = 255;
	verts[1].modulate[1] = 255;
	verts[1].modulate[2] = 255;
	verts[1].modulate[3] = 255;

	verts[2].xyz[0] = verts[1].xyz[0] + h * axes[1][0];
	verts[2].xyz[1] = verts[1].xyz[1] + h * axes[1][1];
	verts[2].xyz[2] = 0;
	verts[2].st[0] = 1;
	verts[2].st[1] = 0;
	verts[2].modulate[0] = 255;
	verts[2].modulate[1] = 255;
	verts[2].modulate[2] = 255;
	verts[2].modulate[3] = 255;

	verts[3].xyz[0] = verts[2].xyz[0] - w * axes[0][0];
	verts[3].xyz[1] = verts[2].xyz[1] - w * axes[0][1];
	verts[3].xyz[2] = 0;
	verts[3].st[0] = 0;
	verts[3].st[1] = 0;
	verts[3].modulate[0] = 255;
	verts[3].modulate[1] = 255;
	verts[3].modulate[2] = 255;
	verts[3].modulate[3] = 255;
}

void UI_LoadPanel_RenderHeaderText( panel_button_t* button ) {
	uiClientState_t	cstate;
	char			downloadName[MAX_INFO_VALUE];

	trap_GetClientState( &cstate );

	trap_Cvar_VariableStringBuffer( "cl_downloadName", downloadName, sizeof(downloadName) );

	if( ( cstate.connState == CA_DISCONNECTED || cstate.connState == CA_CONNECTED ) && *downloadName ) {
		button->text = "DOWNLOADING...";
	} else {
		button->text = "CONNECTING...";
	}

	BG_PanelButtonsRender_Text( button );
}

#define ESTIMATES 80
const char *UI_DownloadInfo( const char *downloadName )
{
	static char dlText[]	= "Downloading:";
	static char etaText[]	= "Estimated time left:";
	static char xferText[]	= "Transfer rate:";
	static int	tleEstimates[ESTIMATES] = { 60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,
											60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,
											60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,
											60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60 };
	static int	tleIndex = 0;

	char dlSizeBuf[64], totalSizeBuf[64], xferRateBuf[64], dlTimeBuf[64];
	int downloadSize, downloadCount, downloadTime;
	int xferRate;
	const char *s, *ds;

	downloadSize  = int( trap_Cvar_VariableValue( "cl_downloadSize" ) );
	downloadCount = int( trap_Cvar_VariableValue( "cl_downloadCount" ) );
	downloadTime  = int( trap_Cvar_VariableValue( "cl_downloadTime" ) );

	if( downloadSize > 0 ) {
		ds = va( "%s (%d%%)", downloadName, (int)( (float)downloadCount * 100.0f / (float)downloadSize ) );
	} else {
		ds = downloadName;
	}

	UI_ReadableSize( dlSizeBuf,		sizeof dlSizeBuf,		downloadCount );
	UI_ReadableSize( totalSizeBuf,	sizeof totalSizeBuf,	downloadSize );

	if( downloadCount < 4096 || !downloadTime ) {
		s = va( "%s\n %s\n%s\n\n%s\n estimating...\n\n%s\n\n%s copied", dlText, ds, totalSizeBuf,
												etaText,
												xferText,
												dlSizeBuf );
		return s;
	} else {
		if( ( uiInfo.uiDC.realTime - downloadTime ) / 1000 ) {
			xferRate = downloadCount / ( ( uiInfo.uiDC.realTime - downloadTime ) / 1000 );
		} else {
			xferRate = 0;
		}
		UI_ReadableSize( xferRateBuf, sizeof xferRateBuf, xferRate );

		// Extrapolate estimated completion time
		if( downloadSize && xferRate ) {
			int n = downloadSize / xferRate; // estimated time for entire d/l in secs
			int timeleft = 0, i;

			// We do it in K (/1024) because we'd overflow around 4MB
			tleEstimates[ tleIndex ] = (n - (((downloadCount/1024) * n) / (downloadSize/1024)));
			tleIndex++;
			if( tleIndex >= ESTIMATES )
				tleIndex = 0;

			for( i = 0; i<ESTIMATES; i++ )
				timeleft += tleEstimates[ i ];

			timeleft /= ESTIMATES;

			UI_PrintTime( dlTimeBuf, sizeof dlTimeBuf, timeleft );
		} else {
			dlTimeBuf[0] = '\0';
		}

		if( xferRate ) {
			s = va( "%s\n %s\n%s\n\n%s\n %s\n\n%s\n %s/sec\n\n%s copied", dlText, ds, totalSizeBuf,
													etaText, dlTimeBuf,
													xferText, xferRateBuf,
													dlSizeBuf );
		} else {
			if( downloadSize ) {
				s = va( "%s\n %s\n%s\n\n%s\n estimating...\n\n%s\n\n%s copied", dlText, ds, totalSizeBuf,
																	   etaText,
																	   xferText,
																	   dlSizeBuf );
			} else {
				s = va( "%s\n %s\n\n%s\n estimating...\n\n%s\n\n%s copied", dlText, ds,
																 etaText,
																 xferText,
																 dlSizeBuf );
			}
		}

		return s;
	}

    return "";
}

void UI_LoadPanel_RenderLoadingText( panel_button_t* button )
{
	uiClientState_t	cstate;
	char			downloadName[MAX_INFO_VALUE];
	char			buff[2560];
	static connstate_t	lastConnState;
	char			*p, *s = "";
	float			y;

	trap_GetClientState( &cstate );

	Com_sprintf( buff, sizeof(buff), "Connecting to:\n %s^*\n\n%s", cstate.servername, Info_ValueForKey( cstate.updateInfoString, "motd" ) );

	//Com_sprintf( buff, sizeof(buff), "%s^*", cstate.servername, Info_ValueForKey( cstate.updateInfoString, "motd" ) );

	trap_Cvar_VariableStringBuffer( "cl_downloadName", downloadName, sizeof(downloadName) );

	if ( lastConnState > cstate.connState ) {
		// connection state reset
	}
	lastConnState = cstate.connState;

	if( !connect_ownerdraw ) {
		if( !trap_Cvar_VariableValue( "ui_connecting" ) ) {
			switch( cstate.connState ) {
			case CA_CONNECTING:
				s = va( trap_TranslateString( "Awaiting connection...%i" ), cstate.connectPacketCount );
				break; 
			case CA_CHALLENGING:
				s = va( trap_TranslateString( "Awaiting challenge...%i" ), cstate.connectPacketCount );
				break;
			case CA_DISCONNECTED:
			case CA_CONNECTED:
				if( *downloadName || cstate.connState == CA_DISCONNECTED ) {
					s = (char *)UI_DownloadInfo( downloadName );
				} else {
					s = trap_TranslateString( "Awaiting gamestate..." );
				}
				break;
			case CA_LOADING:
			case CA_PRIMED:
			default:
				break;
			}
		} else if ( trap_Cvar_VariableValue( "ui_dl_running" ) ) {
			// only toggle during a disconnected download
			s = (char *)UI_DownloadInfo( downloadName );
		}

		Q_strcat( buff, sizeof(buff), va( "\n\n%s^*", s ) );

		if( cstate.connState < CA_CONNECTED && *cstate.messageString ) {
			Q_strcat( buff, sizeof(buff), va( "\n\n%s^*", cstate.messageString ) );
		}
	}

	BG_FitTextToWidth_Ext( buff, button->font->scalex, button->rect.w, sizeof(buff), button->font->font );

	//UI_DrawRect( button->rect.x, button->rect.y, button->rect.w, button->rect.h, colorRed );

	y = button->rect.y + 12;

	s = p = buff;

	while( *p ) {
		if( *p == '\n' ) {
			*p++ = '\0';
			Text_Paint_Ext( button->rect.x + 4, y, button->font->scalex, button->font->scaley, button->font->colour, s, 0, 0, 0, button->font->font );
			y += 8;
			s = p;
		} else {
			p++; 
		}
	}
}

