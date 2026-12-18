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
	0.35f, 0.35f,
	{ 1.0f, 1.0f, 1.0f, 0.6f },
	0, 0,
	&bg_loadscreenfont2,
};

panel_button_t loadScreenMap = {
	"gfx/loading/camp_map",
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

static float loadPanelWidth() { return Cui_WideX(640); }
static float loadPanelHeight() { return uiInfo.uiDC.glconfig.vidHeight; }
static displayContextDef_t &loadPanelContext() { return uiInfo.uiDC; }
#include <bgame/loadpanel_layout.h>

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
    const char *status="Preparing game",*mapTitle="Connecting";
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

    }
    const char *motd = Info_ValueForKey(state.updateInfoString, "motd");
    const bool haveMessage = state.connState < CA_CONNECTED && *state.messageString;
    const float transferHeight = haveMessage || *summary ? 126.f : 64.f;
    // The handshake has less content than a mission briefing. Center its cards
    // as a group until the server supplies the full mission details.
    panelVerticalInset = (480.f - (300.f + transferHeight)) * .5f;
    TCE_LoadHeader(XMOD_title, mapTitle);
    Com_sprintf(image, sizeof(image), "levelshots/%s", *map ? map : "unknownmap");
    TCE_LoadMaps(trap_R_RegisterShaderNoMip(image));
    TCE_ModernText(586, 100, .18f, 226, tceModernAmber, "SERVER CONNECTION", 1);
    const float serverBottom=TCE_ModernParagraph(586, 127, .25f, 226, 17, 3, tceModernWhite, state.servername, 170);
    const float motdBaseline=max(185.f, serverBottom+4+panelTextBox(motd, .20f, 100000.f, 0).ascent);
    TCE_ModernParagraph(586, motdBaseline, .20f, 226, 14, 7, tceModernMuted, motd, 280);

    TCE_ModernPanel(24, 300, 804, transferHeight, .96f);
    const char *connectionHeading=*summary ? "CONTENT DOWNLOAD" : "CONNECTION STATUS";
    const panelTextBox_t headingBox=panelTextBox(connectionHeading, .18f, 459, 1);
    const panelTextBox_t statusBox=panelTextBox(status, .25f, 459, 1);
    const float headingBaseline=max(322.f, 302+headingBox.ascent);
    const float statusBaseline=max(347.f, headingBaseline+headingBox.descent+3+statusBox.ascent);
    TCE_ModernText(38, headingBaseline, .18f, 459, tceModernAmber, connectionHeading, 1);
    TCE_ModernText(38, statusBaseline, .25f, 459, tceModernWhite, status, 1);
    if (haveMessage || *summary) {
        const char *message=haveMessage ? state.messageString : summary;
        const float baseline=max(368.f, statusBaseline+statusBox.descent+4+
                                   panelTextBox(message, .20f, 100000.f, 0).ascent);
        TCE_ModernParagraph(38, baseline, .20f, 460, 13, 5, tceModernMuted,
                            message, 290+transferHeight);
    }
    TCE_ModernBar(526, 323, 286, 4, progress, trap_Milliseconds());
    const float cancelBaseline=max(347.f, 330+panelTextBox("ESC / cancel connection", .17f, 286, 0).ascent);
    TCE_ModernText(526, cancelBaseline, .17f, 286, tceModernMuted, "ESC / cancel connection", 0);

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

	const bool modern = trap_Cvar_VariableValue("cg_uiStyle") != 0;
	registerLoadPanelFonts(modern);
	if( !bg_loadscreeninited ) {

		BG_PanelButtonsSetup( loadpanelButtons );
		C_PanelButtonsSetup( loadpanelButtons, Cui_WideXoffset() );  // widescreen offset

		bg_loadscreeninited = qtrue;
	}

	if (modern) UI_DrawModernLoadPanel(ownerdraw);
	else BG_PanelButtonsRender(loadpanelButtons);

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

