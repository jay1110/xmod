#include "hud_editor.h"
#include "hud_runtime.h"
#include <bgame/impl.h> 

int CG_DrawField (int x, int y, int width, int value, int charWidth, int charHeight, qboolean dodrawpic, qboolean leftAlign );		// NERVE - SMF

/*void CG_FitTextToWidth( char* instr, int w, int size) {
	char buffer[1024];
	char	*s, *p, *c, *ls;
	int		l;
	
	strcpy(buffer, instr);
	memset(instr, 0, size);

	c = s = instr;
	p = buffer;
	ls = NULL;
	l = 0;
	while(*p) {
		*c = *p++;
		l++;

		if(*c == ' ') {
			ls = c;
		} // store last space, to try not to break mid word

		c++;

		if(*p == '\n') {
			s = c+1;
			l = 0;
		} else if(l > w) {
			if(ls) {
				*ls = '\n';
				l = strlen(ls+1);
			} else {
				*c = *(c-1);
				*(c-1) = '\n';
				s = c++;
				l = 0;
			}

			ls = NULL;
		}
	}

	if(c != buffer && (*(c-1) != '\n')) {
		*c++ = '\n';
	}
	
	*c = '\0';
}*/

int CG_TrimLeftPixels( char* instr, float scale, float w, int size) {
	char buffer[1024];
	char *p, *s;
	int tw;
	int i;

	Q_strncpyz(buffer, instr, 1024);
	memset(instr, 0, size);

	for( i = 0, p = buffer; *p; p++, i++) {
		instr[i] = *p;
		tw = CG_Text_Width( instr, scale, 0 );
		if(tw >= w) {
			memset(instr, 0, size);
			for(s = instr, p = &buffer[i+1]; *p && ((s - instr) < size); p++, s++) {
				*s = *p;
			}
			return tw - int(w);
		}
	}

	return -1;
}


void CG_FitTextToWidth_Ext( char* instr, float scale, float w, int size, fontInfo_t* font ) {
	char buffer[1024];
	char	*s, *p, *c, *ls;
	int		l;
	
	Q_strncpyz(buffer, instr, 1024);
	memset(instr, 0, size);

	c = s = instr;
	p = buffer;
	ls = NULL;
	l = 0;
	while(*p) {
		*c = *p++;
		l++;

		if(*c == ' ') {
			ls = c;
		} // store last space, to try not to break mid word

		c++;

		if(*p == '\n') {
			s = c+1;
			l = 0;
		} else if(CG_Text_Width_Ext( s, scale, 0, font ) > w) {
			if(ls) {
				*ls = '\n';
				s = ls+1;
			} else {
				*c = *(c-1);
				*(c-1) = '\n';
				s = c++;
			}

			ls = NULL;
			l = 0;
		}
	}

	if(c != buffer && (*(c-1) != '\n')) {
		*c++ = '\n';
	}
	
	*c = '\0';
}

void CG_FitTextToWidth2( char* instr, float scale, float w, int size ) {
	char buffer[1024];
	char	*s, *p, *c, *ls;
	int		l;
	
	Q_strncpyz(buffer, instr, 1024);
	memset(instr, 0, size);

	c = s = instr;
	p = buffer;
	ls = NULL;
	l = 0;
	while(*p) {
		*c = *p++;
		l++;

		if(*c == ' ') {
			ls = c;
		} // store last space, to try not to break mid word

		c++;

		if(*p == '\n') {
			s = c+1;
			l = 0;
		} else if(CG_Text_Width( s, scale, 0 ) > w) {
			if(ls) {
				*ls = '\n';
				s = ls+1;
			} else {
				*c = *(c-1);
				*(c-1) = '\n';
				s = c++;
			}

			ls = NULL;
			l = 0;
		}
	}

	if(c != buffer && (*(c-1) != '\n')) {
		*c++ = '\n';
	}
	
	*c = '\0';
}

void CG_FitTextToWidth_SingleLine( char* instr, float scale, float w, int size) {
	char	*s, *p;
	char	buffer[1024];

	Q_strncpyz(buffer, instr, 1024);
	memset(instr, 0, size);
	p = instr;
	
	for( s = buffer; *s; s++, p++ ) {
		*p = *s;
		if(CG_Text_Width( instr, scale, 0 ) > w) {
			*p = '\0';
			return;
		}
	}
}

/*
==============
weapIconDrawSize
==============
*/
static int weapIconDrawSize(int weap) {
	switch(weap) {

		// weapons to not draw
//		case WP_KNIFE:
//			return 0;

		// weapons with 'wide' icons
		case WP_THOMPSON:
		case WP_M97:
		case WP_PPSH:
		case WP_MP40:
		case WP_STEN:
		case WP_PANZERFAUST:
		case WP_FLAMETHROWER:
//		case WP_SPEARGUN:
		case WP_GARAND:
		case WP_FG42:
		case WP_FG42SCOPE:
		case WP_KAR98:
		case WP_GPG40:
		case WP_CARBINE:
		case WP_M7:
		case WP_MOBILE_MG42:
		case WP_MOBILE_MG42_SET:
		case WP_K43:
		case WP_GARAND_SCOPE:
		case WP_K43_SCOPE:
		case WP_MORTAR:
		case WP_MORTAR_SET:
			return 2;
	}

	return 1;
}


/*
==============
CG_DrawPlayerWeaponIcon
==============
*/
void CG_DrawPlayerWeaponIcon( rectDef_t *rect, qboolean drawHighlighted, int align, vec4_t *refcolor ) {
	int			size;
	int			realweap;			// DHM - Nerve
	qhandle_t	icon;
	float		scale,halfScale;
	vec4_t		hcolor;
	
	VectorCopy(*refcolor, hcolor);
	hcolor[3] = 1.f;

    // A sample must never tick an armed grenade or update cg.grenLastTime.
    const bool preview=XmodHud::IsSamplePass();
    const int mounted = preview?0:cg.predictedPlayerEntity.currentState.eFlags;
    const bool legacy = XmodHud::ActiveComponent() >= 0 &&
                        XmodHud::ActiveProfile().items[XmodHud::ActiveComponent()].placement.legacyFrame;
    if ((mounted & (EF_MG42_ACTIVE | EF_MOUNTEDTANK)) || (legacy && (mounted & EF_AAGUN_ACTIVE)))
		realweap = WP_MOBILE_MG42;
	else
		realweap = preview?((XmodHud::Options("weapon_icon")&2)?WP_GRENADE_LAUNCHER:WP_MP40)
                          :cg.predictedPlayerState.weapon;

	size = weapIconDrawSize(realweap);

	if(!size)
		return;

    // A snapshot can arrive before both links of the tank attachment are valid.
    const int tag = (mounted & EF_MOUNTEDTANK) ? cg_entities[cg.snap->ps.clientNum].tagParent : -1;
    const int tank = tag >= 0 && tag < MAX_GENTITIES ? cg_entities[tag].tankparent : -1;
    if (tank >= 0 && tank < MAX_GENTITIES && (cg_entities[tank].currentState.density & 8)) {
		icon = cgs.media.browningIcon;
	} else {
		if( drawHighlighted ) {
			//icon = cg_weapons[ realweap ].weaponIcon[1];
			icon = cg_weapons[ realweap ].weaponIcon[1];	// we don't have icon[0];
		} else {
			icon = cg_weapons[ realweap ].weaponIcon[1];
		}
	}

	if (preview) {
        if(!icon)icon=cg_weapons[WP_MP40].weaponIcon[0];
        if(!icon)icon=cgs.media.browningIcon;
        scale=realweap==WP_GRENADE_LAUNCHER?(cg.time%1000)*.01f:0.f;
        halfScale=scale*.5f;
    }
    else if (realweap == WP_KNIFE && cg.pmext.a2_throwingKnife.state == A2_THROWINGKNIFE_ARMING) {
		float f;
		int delta = cg.time - cg.pmext.a2_throwingKnife.depressedTime;
		if (delta < 0)
			delta = 0;
		else if (delta > 1000)
			delta = 1000;

		f = (float)delta;
		hcolor[0] = 1.0f - min(1.0f, (max(0.0f, f - 500.0f) / 500.0f));
		hcolor[1] = 1.0f;
		hcolor[2] = 1.0f - min(1.0f, f / 500.0f);

		if (delta < 1000) {
			// grow
			scale = (float)delta / 100.0f;
			halfScale = scale * 0.5f;
		}
		else {
			// pulse
			scale = (((cg.time - cg.pmext.a2_throwingKnife.depressedTime) % 1000) + 1) / 100.0f;
			halfScale = scale * 0.5f;
		}
	}
    else if (realweap == WP_MOLOTOV && cg.pmext.a2_molotov.state == A2_MOLOTOV_ARMING) {
        float f;
        int delta = cg.time - cg.pmext.a2_molotov.depressedTime;
        if (delta < 0)
            delta = 0;
        else if (delta > 1000)
            delta = 1000;

        f = (float)delta;
        hcolor[0] = 1.0f - min(1.0f, (max(0.0f, f - 500.0f) / 500.0f));
        hcolor[1] = 1.0f;
        hcolor[2] = 1.0f - min(1.0f, f / 500.0f);

        if (delta < 1000) {
            // grow
            scale = (float)delta / 100.0f;
            halfScale = scale * 0.5f;
        }
        else {
            // pulse
            scale = (((cg.time - cg.pmext.a2_molotov.depressedTime) % 1000) + 1) / 100.0f;
            halfScale = scale * 0.5f;
        }
    }
	else if (cg.predictedPlayerState.grenadeTimeLeft) {
		// grenades and dynamite set this
		// pulsing grenade icon to help the player 'count' in their head

		// these time differently 
		if( realweap == WP_DYNAMITE ) {
			if(((cg.grenLastTime)%1000)>((cg.predictedPlayerState.grenadeTimeLeft)%1000)) {
				trap_S_StartLocalSound(cgs.media.grenadePulseSound4, CHAN_LOCAL_SOUND );
			}
		} else {
			if(((cg.grenLastTime)%1000)<((cg.predictedPlayerState.grenadeTimeLeft)%1000)) {
				switch( cg.predictedPlayerState.grenadeTimeLeft/1000) {
					case 3:
						trap_S_StartLocalSound(cgs.media.grenadePulseSound4, CHAN_LOCAL_SOUND );
						break;
					case 2:
						trap_S_StartLocalSound(cgs.media.grenadePulseSound3, CHAN_LOCAL_SOUND );
						break;
					case 1:
						trap_S_StartLocalSound(cgs.media.grenadePulseSound2, CHAN_LOCAL_SOUND );
						break;
					case 0:
						trap_S_StartLocalSound(cgs.media.grenadePulseSound1, CHAN_LOCAL_SOUND );
						break;
				}
			}
		}

		scale = (float)((cg.predictedPlayerState.grenadeTimeLeft)%1000) / 100.0f;
		halfScale = scale * 0.5f;

		cg.grenLastTime = cg.predictedPlayerState.grenadeTimeLeft;
	}
	else {
		scale = halfScale = 0;
	}


	if ( icon ) {
		float x, y, w, h;

		if(size == 1) {	// draw half width to match the icon asset

			// start at left
			x = rect->x - halfScale;
			y = rect->y - halfScale;
			w = rect->w/2 + scale;
			h = rect->h + scale;

			switch(align) {
				case ITEM_ALIGN_CENTER:
					x += rect->w/4;
					break;
				case ITEM_ALIGN_RIGHT:
					x += rect->w/2;
					break;
				case ITEM_ALIGN_LEFT:
				default:
					break;
			}

		} else {
			x = rect->x - halfScale;
			y = rect->y - halfScale;
			w = rect->w + scale;
			h = rect->h + scale;
		}


		trap_R_SetColor( hcolor ); // JPW NERVE
		CG_DrawPic( x, y, w, h, icon );
	}
}

#define CURSORHINT_SCALE	10

/*
==============
CG_DrawCursorHints

  cg_cursorHints.integer == 
	0:	no hints
	1:	sin size pulse
	2:	one way size pulse
	3:	alpha pulse
	4+:	static image

==============
*/
void CG_DrawLegacyCounter(const XmodHud::Rect &frame,const char *text,float hardScale,vec4_t color);
void CG_DrawCursorhint(rectDef_t *rect,const char *sampleId) {
    if(!sampleId){
        if(!cg_cursorHints.integer)return;
        CG_CheckForCursorHints();
    }

    // Keep sample data local. A preview must not leave a stale interaction
    // icon or progress value on screen after leaving the editor.
    const int hintTime=sampleId?cg.time:cg.cursorHintTime;
    const int value=sampleId?32+int((cg.time%5000)*.044f):cg.cursorHintValue;
    if(!sampleId&&(!hintTime||cg.time<hintTime||
        cg.time-hintTime>=max(cg.cursorHintFade,cg_cursorHintsFade.integer)))return;
    const auto &hud=XmodHud::ActiveProfile();
    const auto &hint=hud.items[XmodHud::FindComponent("cursor_hint")];
    qhandle_t icon;
    qboolean yellowbar=qfalse;
	switch(sampleId?HINT_BREAKABLE:cg.cursorHintIcon) {

		case HINT_NONE:
		case HINT_FORCENONE:
			icon = 0;
			break;
		case HINT_DOOR:
			icon = cgs.media.doorHintShader;
			break;
		case HINT_DOOR_ROTATING:
			icon = cgs.media.doorRotateHintShader;
			break;
		case HINT_DOOR_LOCKED:
			icon = cgs.media.doorLockHintShader;
			break;
		case HINT_DOOR_ROTATING_LOCKED:
			icon = hint.placement.legacyFrame
                ? cgs.media.doorLockHintShader : cgs.media.doorRotateLockHintShader;
			break;
		case HINT_MG42:
			icon = cgs.media.mg42HintShader;
			break;
		case HINT_BREAKABLE:
			icon = cgs.media.breakableHintShader;
			break;
		case HINT_BREAKABLE_DYNAMITE:
			icon = cgs.media.dynamiteHintShader;
			break;
		case HINT_TANK:
			icon = cgs.media.tankHintShader;
			break;
		case HINT_SATCHELCHARGE:
			icon = cgs.media.satchelchargeHintShader;
			break;
		case HINT_CONSTRUCTIBLE:
			icon = cgs.media.buildHintShader;
			break;
		case HINT_UNIFORM:
			icon = cgs.media.uniformHintShader;
			break;
		case HINT_LANDMINE:
			icon = cgs.media.landmineHintShader;
			break;
		case HINT_CHAIR:
			icon = cgs.media.notUsableHintShader;

			// only show 'pickupable' if you're not armed, or are armed with a single handed weapon

			// rain - WEAPS_ONE_HANDED isn't valid anymore, because
			// WP_SILENCED_COLT uses a bit >31 (and, therefore, is too large
			// to be shifted in the way WEAPS_ONE_HANDED does on a 32-bit
			// system.) If you want to use HINT_CHAIR, you'll need to fix
			// this.
#if 0
			if( !(cg.predictedPlayerState.weapon) ||
				WEAPS_ONE_HANDED & (1<<(cg.predictedPlayerState.weapon))
				)
			{
				icon = cgs.media.chairHintShader;
			}
#endif
			break;
		case HINT_ALARM:
			icon = cgs.media.alarmHintShader;
			break;
		case HINT_HEALTH:
			icon = cgs.media.healthHintShader;
			break;
		case HINT_TREASURE:
			icon = cgs.media.treasureHintShader;
			break;
		case HINT_KNIFE:
			icon = cgs.media.knifeHintShader;
			break;
		case HINT_LADDER:
			icon = cgs.media.ladderHintShader;
			break;
		case HINT_BUTTON:
			icon = cgs.media.buttonHintShader;
			break;
		case HINT_WATER:
			icon = cgs.media.waterHintShader;
			break;
		case HINT_CAUTION:
			icon = cgs.media.cautionHintShader;
			break;
		case HINT_DANGER:
			icon = cgs.media.dangerHintShader;
			break;
		case HINT_SECRET:
			icon = cgs.media.secretHintShader;
			break;
		case HINT_QUESTION:
			icon = cgs.media.qeustionHintShader;
			break;
		case HINT_EXCLAMATION:
			icon = cgs.media.exclamationHintShader;
			break;
		case HINT_CLIPBOARD:
			icon = cgs.media.clipboardHintShader;
			break;
		case HINT_WEAPON:
			icon = cgs.media.weaponHintShader;
			break;
		case HINT_AMMO:
			icon = cgs.media.ammoHintShader;
			break;
		case HINT_ARMOR:
			icon = cgs.media.armorHintShader;
			break;
		case HINT_POWERUP:
			icon = cgs.media.powerupHintShader;
			break;
		case HINT_HOLDABLE:
			icon = cgs.media.holdableHintShader;
			break;
		case HINT_INVENTORY:
			icon = cgs.media.inventoryHintShader;
			break;
		case HINT_PLYR_FRIEND:
			icon = cgs.media.hintPlrFriendShader;
			break;
		case HINT_PLYR_NEUTRAL:
			icon = cgs.media.hintPlrNeutralShader;
			break;
		case HINT_PLYR_ENEMY:
			icon = cgs.media.hintPlrEnemyShader;
			break;
		case HINT_PLYR_UNKNOWN:
			icon = cgs.media.hintPlrUnknownShader;
			break;

		// DHM - Nerve :: multiplayer hints
		case HINT_BUILD:
			icon = cgs.media.buildHintShader;
			break;
		case HINT_DISARM:
			icon = cgs.media.disarmHintShader;
			break;
		case HINT_REVIVE:
			icon = cgs.media.reviveHintShader;
			break;
		case HINT_DYNAMITE:
			icon = cgs.media.dynamiteHintShader;
			break;
		// dhm - end

		// Mad Doc - TDF
		case HINT_LOCKPICK:
			icon = cgs.media.doorLockHintShader;		// TAT 1/30/2003 - use the locked door hint cursor
			yellowbar = qtrue;	// draw the status bar in yellow so it shows up better
			break;

		case HINT_ACTIVATE:
		case HINT_PLAYER:
		default:
			icon = cgs.media.usableHintShader;
			break;
	}


    const auto &bar=hud.items[XmodHud::FindComponent("cursor_bar")];
    const auto &label=hud.items[XmodHud::FindComponent("cursor_text")];
    // Legacy uses a visibility window with constant alpha. Native Xmod
    // keeps the original timer and fade, including in mixed custom HUDs.
    const bool legacyActive=hintTime&&cg_cursorHintsFade.integer>0&&
        cg.time-hintTime<cg_cursorHintsFade.integer&&cg.snap->ps.persistant[PERS_TEAM]!=TEAM_SPECTATOR;
    const float alpha=Com_Clamp(0.f,1.f,cg_cursorHintsAlpha.value);
    const float *fade=sampleId?colorWhite:CG_FadeColor(hintTime,cg.cursorHintFade);
    const auto draw=[&](const char *id,const XmodHud::Properties &part,bool progress){
        if(sampleId)return !strcmp(sampleId,id);
        if(!part.visible)return false;
        if(!part.placement.legacyFrame)return icon&&fade;
        return legacyActive&&(!progress||(!cgs.clientinfo[cg.clientNum].shoutcaster&&cg.snap->ps.stats[STAT_HEALTH]>0));
    };
    if(icon&&draw("cursor_hint",hint,false)){
        XmodHud::ComponentScope scope("cursor_hint");
        XmodHud::Rect frame={rect->x,rect->y,rect->w,rect->h};
        if(hint.placement.legacyFrame)XmodHud::BeginComponentFrame("cursor_hint",frame);
        vec4_t color={1,1,1,hint.placement.legacyFrame?alpha:fade[3]};
        const int pulse=XmodHud::Options("cursor_hint",XmodHud::StyleDefault("cursor_hint"));
        const float wave=.5f+.5f*sinf(cg.time/150.f);
        if(pulse&4)color[3]*=wave;
        const float extra=(pulse&2)?(hintTime%1000)/100.f:(pulse&1)?CURSORHINT_SCALE*wave:0.f;
        trap_R_SetColor(color);
        CG_DrawPic(frame.x-extra*.5f,frame.y-extra*.5f,frame.w+extra,frame.h+extra,icon);
        trap_R_SetColor(NULL);
    }
    if(!value)return;
    const float fraction=Com_Clamp(0.f,1.f,value/255.f);
    if(draw("cursor_bar",bar,true)){
        XmodHud::ComponentScope scope("cursor_bar");
        XmodHud::Rect frame={rect->x,rect->y+rect->h+4,rect->w,8};
        vec4_t color={0,0,1,.5f};
        if(bar.placement.legacyFrame){
            XmodHud::BeginComponentFrame("cursor_bar",frame);
            Vector4Set(color,1,1,1,1);
        }else if(yellowbar){
            Vector4Set(color,1,1,0,1);
        }
        XmodHud::SetCaptureHint("cursor_bar",frame);
        CG_FilledBar(frame.x,frame.y,frame.w,frame.h,color,NULL,NULL,fraction,0);
    }
    if(draw("cursor_text",label,true)){
        XmodHud::ComponentScope scope("cursor_text");
        XmodHud::Rect frame;
        if(label.placement.legacyFrame&&XmodHud::BeginComponentFrame("cursor_text",frame)){
            vec4_t color={1,1,1,alpha};
            CG_DrawLegacyCounter(frame,va("%.0f%s",fraction*100,(label.style&1)?" %":""),.19f,color);
        }else{
            CG_DrawHudText(rect->x+rect->w+3,rect->y+rect->h-12,
                va(label.style&1?"%d%%":"%d",int(fraction*100+.5f)),.18f,colorWhite,qtrue);
        }
    }
}

float CG_GetValue(int ownerDraw, int type) {
	return -1;
}

qboolean CG_OtherTeamHasFlag() {
	return qfalse;
}

qboolean CG_YourTeamHasFlag() {
	return qfalse;
}

// THINKABOUTME: should these be exclusive or inclusive.. 
// 
qboolean CG_OwnerDrawVisible(int flags) {
	return qfalse;
}

#define PIC_WIDTH 12

/*
==============
CG_DrawWeapStability
	draw a bar showing current stability level (0-255), max at current weapon/ability, and 'perfect' reference mark

	probably only drawn for scoped weapons
==============
*/
void CG_DrawWeapStability( rectDef_t *rect ) {
    XmodHud::ComponentScope hudScope("weapon_stability");
	vec4_t goodColor = {0, 1, 0, 0.5f}, badColor = {1, 0, 0, 0.5f};

	if(!cg_drawSpreadScale.integer)
		return;

    if (XmodHud::ActiveProfile().items[XmodHud::FindComponent("weapon_stability")].placement.legacyFrame) {
        const auto &ps = cg.snap->ps;
        const int anim = ps.weapAnim & ~ANIM_TOGGLEBIT;
        if (ps.persistant[PERS_TEAM] == TEAM_SPECTATOR || cg.renderingThirdPerson ||
            (!(XmodHud::Options("weapon_stability", 0) & 1) && !cg.zoomed) ||
            anim == WEAP_ALTSWITCHFROM || anim == WEAP_ALTSWITCHTO) return;
        const float spread = cg.predictedPlayerState.groundEntityNum == ENTITYNUM_NONE ?
                             1.f : ps.aimSpreadScale / 255.f;
        CG_FilledBar(rect->x, rect->y, rect->w, rect->h, goodColor, badColor, NULL, spread, 2|4|256);
        return;
    }

	// Use the original cvar mode until the profile explicitly sets the Always option.
	if (!(XmodHud::Options("weapon_stability", cg_drawSpreadScale.integer > 1 ? 1 : 0) & 1)
	    && !BG_IsScopedWeapon(cg.predictedPlayerState.weapon)) {
		return;
	}

	if( cg.predictedPlayerState.weaponstate != WEAPON_READY ) {
		return;
	}

	if(!(cg.snap->ps.aimSpreadScale)) {
		return;
	}

	if( cg.renderingThirdPerson ) {
		return;
	}

	CG_FilledBar(rect->x, rect->y, rect->w, rect->h, goodColor, badColor, NULL, (float)cg.snap->ps.aimSpreadScale / 255.0f, 2|4|256); // flags (BAR_CENTER|BAR_VERT|BAR_LERP_COLOR)
}


/*
==============
CG_DrawWeapHeat
==============
*/
void CG_DrawWeapHeat(rectDef_t *rect, int align) {
    XmodHud::ComponentScope hudScope("weapon_heat");
    if (XmodHud::ActiveProfile().items[XmodHud::FindComponent("weapon_heat")].placement.legacyFrame &&
        (cgs.clientinfo[cg.clientNum].shoutcaster || cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR ||
         cg.snap->ps.stats[STAT_HEALTH] <= 0)) return;
	vec4_t	color = {1, 0, 0, 0.2f}, color2 = {1, 0, 0, 0.5f};
	int flags = 0;

	if(!(cg.snap->ps.curWeapHeat))
		return;

	if( align != HUD_HORIZONTAL ) {
		flags|=4;	// BAR_VERT
	}

	flags|=1;		// BAR_LEFT			- this is hardcoded now, but will be decided by the menu script
	flags|=16;		// BAR_BG			- draw the filled contrast box
//	flags|=32;		// BAR_BGSPACING_X0Y5	- different style

	flags|=256;		// BAR_COLOR_LERP

	CG_FilledBar(rect->x, rect->y, rect->w, rect->h, color, color2, NULL, (float)cg.snap->ps.curWeapHeat / 255.0f, flags);
}

/*
==============
CG_OwnerDraw
==============
*/
void CG_OwnerDraw(float x, float y, float w, float h, float text_x, float text_y, int ownerDraw, int ownerDrawFlags, int align, float special, float scale, vec4_t color, qhandle_t shader, int textStyle) {
	rectDef_t rect;

	if( cg_drawStatus.integer == 0 ) {
		return;
	}

	rect.x = x;
	rect.y = y;
	rect.w = w;
	rect.h = h;
}

// This is an input overlay, not a binding change. With mouse bypass set,
// the engine asks CG_CHECKEXECKEY before routing a key to cgame. Unclaimed
// keys (including empty slots and Shift+Fn) still run their usual bindings.
static char casterPreviousBypass[32];
static unsigned casterKeyDown;

bool CG_CasterVotePending(){
    return (cgs.voteTime>0 && cg.time-cgs.voteTime<VOTE_TIME) ||
           cgs.complaintEndTime>cg.time || cgs.applicationEndTime>cg.time ||
           cgs.invitationEndTime>cg.time || cgs.propositionEndTime>cg.time ||
           cgs.autoFireteamEndTime>cg.time || cgs.autoFireteamCreateEndTime>cg.time ||
           cgs.autoFireteamJoinEndTime>cg.time;
}

static bool CasterCanFollow(){
    if(!cg.snap||cg.demoPlayback||cg.snap->ps.pm_type==PM_INTERMISSION||cg.intermissionStarted||
       cg.showScores||cg.showGameView||cg.showFireteamMenu||cg.editingSpeakers||
       XmodHud::EditorActive()||cgs.topshots.show==SHOW_ON||!cg_draw2D.integer)return false;
    const auto &viewer=cgs.clientinfo[cg.clientNum];
    return viewer.team==TEAM_SPECTATOR&&viewer.shoutcaster;
}

static bool CasterListShown(int team){
    const int id=XmodHud::FindComponent(team==TEAM_AXIS?"sc_axis":"sc_allies");
    XmodHud::Rect rect;
    return id>=0 && XmodHud::ActiveProfile().items[id].placement.legacyFrame &&
           XmodHud::LiveComponent(id) && XmodHud::DisplayRect(id,rect);
}

void CG_UpdateCasterInput(){
    if(cgs.eventHandling!=CGAME_EVENT_NONE&&cgs.eventHandling!=CGAME_EVENT_SHOUTCAST)return;
    const bool active=cgs.eventHandling==CGAME_EVENT_SHOUTCAST;
    if(!active&&!CasterCanFollow())return;
    const int catcher=trap_Key_GetCatcher();
    const bool wanted=catcher==(active?KEYCATCH_CGAME:0) && CasterCanFollow() &&
                      (CasterListShown(TEAM_AXIS)||CasterListShown(TEAM_ALLIES));
    if(wanted==active)return;
    if(wanted){
        trap_Cvar_VariableStringBuffer("cl_bypassMouseInput",casterPreviousBypass,sizeof(casterPreviousBypass));
        casterKeyDown=0;
        cgs.eventHandling=CGAME_EVENT_SHOUTCAST;
        trap_Cvar_Set("cl_bypassMouseInput","1");
        trap_Key_SetCatcher(KEYCATCH_CGAME);
    }else{
        // Preserve the key catcher if the debriefing took it over this frame.
        const bool debrief=cg.snap&&cg.snap->ps.pm_type==PM_INTERMISSION;
        CG_EventHandling(CGAME_EVENT_NONE,qfalse);
        if(debrief&&catcher&KEYCATCH_CGAME)trap_Key_SetCatcher(catcher);
    }
}

static int CasterKeyTarget(int key){
    if(key<K_F1||key>K_F12||!CasterCanFollow()||trap_Key_GetCatcher()!=KEYCATCH_CGAME||
       trap_Key_IsDown(K_SHIFT)||(key<=K_F2&&CG_CasterVotePending()))return -1;
    const int slot=key-K_F1;
    const int team=slot<6?TEAM_AXIS:TEAM_ALLIES;
    return CasterListShown(team)?CG_CasterPlayer(team,slot%6):-1;
}

qboolean CG_CasterExecKey(int key){
    return CasterKeyTarget(key)>=0?qtrue:qfalse;
}

static void CasterKeyEvent(int key,qboolean down){
    if(key<K_F1||key>K_F12)return;
    const unsigned bit=1u<<(key-K_F1);
    if(!down){casterKeyDown&=~bit;return;}
    if(casterKeyDown&bit)return;
    const int target=CasterKeyTarget(key);
    if(target<0)return;
    casterKeyDown|=bit;
    trap_SendClientCommand(va("follow %d",target));
}

void CG_MouseEvent(int x, int y) {
    if(cgs.eventHandling==CGAME_EVENT_SHOUTCAST)return;
    if(XmodHud::EditorActive()) {
        XmodHud::EditorMouseDelta(x,y);return;
    }
	// Widescreen cursor bounds: use expanded width for proper limbopanel/debriefing interaction
	int maxCursorX = (int)Ccg_WideX(640);
	
	switch( cgs.eventHandling ) {
		case CGAME_EVENT_SPEAKEREDITOR:
		case CGAME_EVENT_GAMEVIEW:
		case CGAME_EVENT_CAMPAIGNBREIFING:
		case CGAME_EVENT_FIRETEAMMSG:
			cgs.cursorX += x;
			if( cgs.cursorX < 0 ) {
				cgs.cursorX = 0;
			} else if( cgs.cursorX > maxCursorX ) {
				cgs.cursorX = maxCursorX;
			}

			cgs.cursorY += y;
			if( cgs.cursorY < 0 ) {
				cgs.cursorY = 0;
			} else if( cgs.cursorY > 480 ) {
				cgs.cursorY = 480;
			}

			if( (cgameEvent_e)cgs.eventHandling == CGAME_EVENT_SPEAKEREDITOR ) {
				CG_SpeakerEditorMouseMove_Handling( x, y );
			}

			break;
		case CGAME_EVENT_DEMO:
			cgs.cursorX += x;
			if( cgs.cursorX < 0 ) {
				cgs.cursorX = 0;
			} else if( cgs.cursorX > maxCursorX ) {
				cgs.cursorX = maxCursorX;
			}

			cgs.cursorY += y;
			if( cgs.cursorY < 0 ) {
				cgs.cursorY = 0;
			} else if( cgs.cursorY > 480 ) {
				cgs.cursorY = 480;
			}

			if( x != 0 || y != 0 ) {
				cgs.cursorUpdate = cg.time + 5000;
			}
			break;


		default:
			if( cg.snap->ps.pm_type == PM_INTERMISSION ) {
				CG_Debriefing_MouseEvent( x, y );
				return;
			}

			// default handling
			if ( (cg.predictedPlayerState.pm_type == PM_NORMAL ||
				cg.predictedPlayerState.pm_type == PM_SPECTATOR) &&
				cg.showScores == qfalse ) {
				trap_Key_SetCatcher( trap_Key_GetCatcher() & ~KEYCATCH_CGAME );
				return;
			}
			break;
	}
}

/*
==================
CG_EventHandling
==================
*/
void CG_EventHandling( int type, qboolean fForced )
{
    if(cgs.eventHandling==CGAME_EVENT_SHOUTCAST){
        casterKeyDown=0;
        cgs.eventHandling=CGAME_EVENT_NONE;
        trap_Cvar_Set("cl_bypassMouseInput",casterPreviousBypass);
    }
	// Original clients route Escape here before CG_KeyEvent. Keep the editor's
	// field/drag/unsaved-change handling instead of silently discarding edits.
	if(XmodHud::EditorActive() && type==CGAME_EVENT_NONE && !cg.demoPlayback){
		XmodHud::EditorKey(K_ESCAPE,true);
		if(XmodHud::EditorActive())trap_Key_SetCatcher(trap_Key_GetCatcher()|KEYCATCH_CGAME);
		return;
	}
	if(XmodHud::EditorActive() && type!=CGAME_EVENT_HUDEDITOR)XmodHud::EditorInterrupted();
    const bool intermission = cg.snap && cg.snap->ps.pm_type == PM_INTERMISSION;
	if (intermission && (type == CGAME_EVENT_GAMEVIEW || type == CGAME_EVENT_CAMPAIGNBREIFING))
		return;

	if( cg.demoPlayback && type == CGAME_EVENT_NONE && !fForced && !intermission ) {
		type = CGAME_EVENT_DEMO;
	}

	if( type != CGAME_EVENT_NONE ) {
		trap_Cvar_Set( "cl_bypassMouseInput", "0" );
	}

	switch( type ) {
		// OSP - Demo support
		case CGAME_EVENT_DEMO:
			cgs.fResize = qfalse;
			cgs.fSelect = qfalse;
			cgs.cursorUpdate = cg.time + 10000;
			cgs.timescaleUpdate = cg.time + 4000;
			CG_ScoresUp_f();
			break;

		case CGAME_EVENT_SPEAKEREDITOR:
		case CGAME_EVENT_GAMEVIEW:
		case CGAME_EVENT_NONE:
		case CGAME_EVENT_CAMPAIGNBREIFING:
		case CGAME_EVENT_FIRETEAMMSG:
		default:
			// default handling (cleanup mostly)
			if( (cgameEvent_e)cgs.eventHandling == CGAME_EVENT_GAMEVIEW || cg.showGameView ) {
				BG_PanelButtons_SetFocusButton(NULL);
				cg.showGameView = qfalse;
				CG_LimboPanel_UpdateUI(false);
				trap_S_FadeBackgroundTrack( 0.0f, 500, 0 );

				trap_S_StopStreamingSound( -1 );
				cg.limboEndCinematicTime = 0;

				if( fForced ) {
					if( cgs.limboLoadoutModified ) {
						trap_SendClientCommand( "rs" );

						cgs.limboLoadoutSelected = qfalse;
					}
				}
			} else if( (cgameEvent_e)cgs.eventHandling == CGAME_EVENT_SPEAKEREDITOR ) {
				if( type == -CGAME_EVENT_SPEAKEREDITOR ) {
					type = CGAME_EVENT_NONE;
				} else {
					trap_Key_SetCatcher( KEYCATCH_CGAME );
					return;
				}
			} else if( (cgameEvent_e)cgs.eventHandling == CGAME_EVENT_CAMPAIGNBREIFING ) {
				BG_PanelButtons_SetFocusButton(NULL);
				type = intermission ? CGAME_EVENT_NONE : CGAME_EVENT_GAMEVIEW;
			} else if( (cgameEvent_e)cgs.eventHandling == CGAME_EVENT_FIRETEAMMSG ) {
				cg.showFireteamMenu = qfalse;								
				trap_Cvar_Set( "cl_bypassmouseinput", "0" );
			} else if( cg.snap && cg.snap->ps.pm_type == PM_INTERMISSION && fForced ) {
				trap_UI_Popup( UIMENU_INGAME );
			}


			break;
	}


	cgs.eventHandling = type;

	if(type == CGAME_EVENT_NONE) {
		trap_Key_SetCatcher(trap_Key_GetCatcher() & ~KEYCATCH_CGAME);
		if(cg.demoPlayback && cg.demohelpWindow != SHOW_OFF) {
			CG_ShowHelp_Off(&cg.demohelpWindow);
		}
	} else if( type == CGAME_EVENT_GAMEVIEW ) {
		cg.showGameView = qtrue;
		CG_LimboPanel_Setup(true);
		CG_LimboPanel_UpdateUI(true);
		trap_Key_SetCatcher(KEYCATCH_CGAME);
		// Dismiss scoreboard when ESC opens the limbo panel
		CG_ScoresUp_f();
	} else if( type == CGAME_EVENT_FIRETEAMMSG ) {
		cgs.ftMenuPos = -1;
		cgs.ftMenuMode = 0;
		cg.showFireteamMenu = qtrue;
		trap_Cvar_Set( "cl_bypassmouseinput", "1" );
		trap_Key_SetCatcher(KEYCATCH_CGAME);
	} else {
		trap_Key_SetCatcher(KEYCATCH_CGAME);
	}
}

void CG_KeyEvent(int key, qboolean down) {
    if(XmodHud::EditorActive()){XmodHud::EditorKey(key,down!=0);return;}
    if(cgs.eventHandling==CGAME_EVENT_SHOUTCAST){CasterKeyEvent(key,down);return;}
	switch(cgs.eventHandling) {
		// Demos get their own keys
		case CGAME_EVENT_DEMO:
			CG_DemoClick(key, down);
			return;

		case CGAME_EVENT_CAMPAIGNBREIFING:
			CG_LoadPanel_KeyHandling( key, down );
			break;

		case CGAME_EVENT_FIRETEAMMSG:
			CG_Fireteams_KeyHandling( key, down );
			break;

		case CGAME_EVENT_GAMEVIEW:
			CG_LimboPanel_KeyHandling( key, down );
			break;

		case CGAME_EVENT_SPEAKEREDITOR:
			CG_SpeakerEditor_KeyHandling( key, down );
			break;

		default:
			if( cg.snap->ps.pm_type == PM_INTERMISSION ) {
				CG_Debriefing_KeyEvent( key, down );
				return;
			}

			// default handling
			if( !down ) {
				return;
			}

			if ( ( cg.predictedPlayerState.pm_type == PM_NORMAL ||
				(cg.predictedPlayerState.pm_type == PM_SPECTATOR && cg.showScores == qfalse))) {

				CG_EventHandling(CGAME_EVENT_NONE, qfalse);
				return;
			}
			break;
	}
}

int CG_ClientNumFromName(const char *p) {
	int i;
	for (i = 0; i < cgs.maxclients; i++) {
		if (cgs.clientinfo[i].infoValid && Q_stricmp(cgs.clientinfo[i].name, p) == 0) {
			return i;
		}
	}
	return -1;
}

void CG_GetTeamColor(vec4_t *color) {
	if( cg.snap->ps.persistant[PERS_TEAM] == TEAM_AXIS ) {
		(*color)[0] = 1;
		(*color)[3] = .25f;
		(*color)[1] = (*color)[2] = 0;
	} else if (cg.snap->ps.persistant[PERS_TEAM] == TEAM_ALLIES) {
		(*color)[0] = (*color)[1] = 0;
		(*color)[2] = 1;
		(*color)[3] = .25f;
	} else {
		(*color)[0] = (*color)[2] = 0;
		(*color)[1] = .17f;
		(*color)[3] = .25f;
	}
}

void CG_RunMenuScript( char **args ) {
}
