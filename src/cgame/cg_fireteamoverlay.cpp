/******************************************************************************
***** teh firetams! (sic)
****/

#include "hud_runtime.h"
#include "hud_editor.h"
#include <bgame/impl.h> 
#include "fireteam_members.h"

/******************************************************************************
***** Defines, constants, etc 
****/

static int sortedFireTeamClients[MAX_CLIENTS];

/******************************************************************************
***** Support Routines
****/

int QDECL CG_SortFireTeam( const void *a, const void *b ) {
	clientInfo_t	*ca, *cb;
	int				cna, cnb;

	cna = *(int*)a;
	cnb = *(int*)b;

	ca = &cgs.clientinfo[cna];
	cb = &cgs.clientinfo[cnb];

	if (cna == cnb) return 0;
	const bool memberA = CG_IsOnSameFireteam(cna, cg.clientNum) != NULL;
	const bool memberB = CG_IsOnSameFireteam(cnb, cg.clientNum) != NULL;
	if (memberA != memberB) return memberA ? -1 : 1;
	if (!memberA) return cna - cnb;

	// Leader comes first
	if ( CG_IsFireTeamLeader( cna ) ) {
		return -1;
	}
	if ( CG_IsFireTeamLeader( cnb ) ) {
		return 1;
	}

	// Then higher ranks
	if ( ca->rank > cb->rank ) {
		return -1;
	}
	if ( cb->rank > ca->rank ) {
		return 1;
	}

	// Then score
/*	if ( ca->score > cb->score ) {
		return -1;
	}
	if ( cb->score > ca->score ) {
		return 1;
	}*/ // not atm

	return 0;
}

// Sorts client's fireteam by leader then rank
void CG_SortClientFireteam() {
	int i;

	for(i = 0; i < MAX_CLIENTS; i++) {
		sortedFireTeamClients[i] = i;
	}

	qsort( sortedFireTeamClients, MAX_CLIENTS, sizeof(sortedFireTeamClients[0]), CG_SortFireTeam );

/*	for(i = 0; i < MAX_CLIENTS; i++) {
		CG_Printf( "%i ", sortedFireTeamClients[i] );
	}

	CG_Printf( "\n" );*/
}

void CG_AutoSelectFireteam() {
	if (!cg_FTAutoSelect.integer || !CG_IsOnFireteam(cg.clientNum)) return;
	for (int i = 0; i < MAX_FIRETEAM_MEMBERS; ++i) {
		clientInfo_t &member = cgs.clientinfo[sortedFireTeamClients[i]];
		if (member.fireteamData != CG_IsOnFireteam(cg.clientNum)) break;
		if (member.infoValid) member.selected = qtrue;
	}
}

// Parses fireteam servercommand
void CG_ParseFireteams() {
	int i, j;
	char* s;
	const char* p;
	int clnts[2];

	qboolean onFireteam2;
	qboolean isLeader2;

//	qboolean onFireteam =	CG_IsOnFireteam( cg.clientNum ) ? qtrue : qfalse;
//	qboolean isLeader =		CG_IsFireTeamLeader( cg.clientNum ) ? qtrue : qfalse;

	for(i = 0; i < MAX_CLIENTS; i++) {
		cgs.clientinfo[i].fireteamData = NULL;
	}

	for(i = 0; i < MAX_FIRETEAMS; i++) {
		memset(&cg.fireTeams[i], 0, sizeof(cg.fireTeams[i]));
		p = CG_ConfigString(CS_FIRETEAMS + i);
		if (!p || !*p) continue;
		
/*		s = Info_ValueForKey(p, "n");
		if(!s || !*s) {
			cg.fireTeams[i].inuse = qfalse;
			continue;
		} else {
			cg.fireTeams[i].inuse = qtrue;
		}*/

//		Q_strncpyz(cg.fireTeams[i].name, s, 32);
//		CG_Printf("Fireteam: %s\n", cg.fireTeams[i].name);

		s = Info_ValueForKey(p, "id");
		j = atoi(s);
		if(!*s || j < 0 || j >= MAX_FIRETEAMS / 2) {
			cg.fireTeams[i].inuse = qfalse;
			continue;
		} else {
			cg.fireTeams[i].inuse = qtrue;
			cg.fireTeams[i].ident = j;
		}

		s = Info_ValueForKey(p, "l");
		cg.fireTeams[i].leader = atoi(s);
		if (!*s || cg.fireTeams[i].leader < 0 || cg.fireTeams[i].leader >= MAX_CLIENTS) {
			cg.fireTeams[i].inuse = qfalse;
			continue;
		}

        cg.fireTeams[i].priv=atoi(Info_ValueForKey(p,"p"))?qtrue:qfalse;
		s = Info_ValueForKey(p, "c");
		if (!CG_DecodeFireteamMembers(s, clnts)) {
			cg.fireTeams[i].inuse = qfalse;
			continue;
		}

		for(j = 0; j < MAX_CLIENTS; j++) {
			if(COM_BitCheck(clnts, j)) {
				cg.fireTeams[i].joinOrder[j] = qtrue;
				cgs.clientinfo[j].fireteamData = &cg.fireTeams[i];
//				CG_Printf("%s\n", cgs.clientinfo[j].name);
			} else {
				cg.fireTeams[i].joinOrder[j] = qfalse;
			}
		}
	}

	CG_SortClientFireteam();

	onFireteam2 =	CG_IsOnFireteam( cg.clientNum ) ? qtrue : qfalse;
	isLeader2 =		CG_IsFireTeamLeader( cg.clientNum ) ? qtrue : qfalse;
}

// Fireteam that both specified clients are on, if they both are on the same team
fireteamData_t* CG_IsOnSameFireteam( int clientNum, int clientNum2 ) {
	if(CG_IsOnFireteam(clientNum) == CG_IsOnFireteam(clientNum2)) {
		return CG_IsOnFireteam(clientNum);
	}

	return NULL;
}

// Fireteam that specified client is leader of, or NULL if none
fireteamData_t* CG_IsFireTeamLeader( int clientNum ) {
	fireteamData_t* f;

	if(!(f = CG_IsOnFireteam(clientNum))) {
		return NULL;
	}

	if(f->leader != clientNum) {
		return NULL;
	}

	return f ;
}

// Client, not on a fireteam, not sorted, but on your team
clientInfo_t* CG_ClientInfoForPosition(int pos, int max) {
	int i, cnt = 0;

	for(i = 0; i < MAX_CLIENTS && cnt < max; i++) {
		if(cg.clientNum != i && cgs.clientinfo[i].infoValid && !CG_IsOnFireteam( i ) && cgs.clientinfo[cg.clientNum].team == cgs.clientinfo[i].team ) {
			if(cnt == pos) {
				return &cgs.clientinfo[i];
			}
			cnt++;
		}
	}

	return NULL;
}

// Fireteam, that's on your same team
fireteamData_t* CG_FireTeamForPosition( int pos, int max ) {
	int i, cnt = 0;

	for(i = 0; i < MAX_FIRETEAMS && cnt < max; i++) {
		if(cg.fireTeams[i].inuse && cgs.clientinfo[cg.fireTeams[i].leader].team == cgs.clientinfo[cg.clientNum].team) {
			if(cnt == pos) {				
				return &cg.fireTeams[i];
			}
			cnt++;
		}
	}

	return NULL;
}

// Client, not sorted by rank, on CLIENT'S fireteam
clientInfo_t* CG_FireTeamPlayerForPosition(int pos, int max) {
	int i, cnt = 0;
	fireteamData_t* f = CG_IsOnFireteam(cg.clientNum);

	if(!f) {
		return NULL;
	}

	for(i = 0; i < MAX_CLIENTS && cnt < max; i++) {
		if(cgs.clientinfo[i].infoValid && cgs.clientinfo[cg.clientNum].team == cgs.clientinfo[i].team ) {
			if(!(f == CG_IsOnFireteam(i))) {
				continue;
			}

			if(cnt == pos) {
				return &cgs.clientinfo[i];
			}
			cnt++;
		}
	}

	return NULL;
}

// Client, sorted by rank, on CLIENT'S fireteam
clientInfo_t* CG_SortedFireTeamPlayerForPosition(int pos, int max) {
	int i, cnt = 0;
	fireteamData_t* f = CG_IsOnFireteam(cg.clientNum);

	if(!f) {
		return NULL;
	}

	for(i = 0; i < MAX_CLIENTS && cnt < max; i++) {
		if(!(f == CG_IsOnFireteam(sortedFireTeamClients[i]))) {
			return NULL;
		}

		if(cnt == pos) {
			return &cgs.clientinfo[sortedFireTeamClients[i]];
		}
		cnt++;
	}

	return NULL;
}

/******************************************************************************
***** Main Functions
****/

#define FT_BAR_YSPACING 2.f
#define FT_BAR_HEIGHT 10.f
namespace {
enum FireteamStyle {
    NextClass=1, HideHeader=2, PlainName=4, StatusName=8, StatusRow=16,
    SpawnNumber=32, SpawnLocation=64, MinorSpawn=128, HealthNumber=256, HealthBar=512
};

// Keep fractional glyph metrics all the way through column layout. The stock
// integer measurement functions otherwise lose a fraction at every spacer.
struct FireteamFont {
    fontInfo_t *face;
    float scale;
    float width(const char *text, int pad=0) const {
        int n=0,advance=0;
        for(const char *s=text;*s;){
            if(Q_IsColorString(s)){s+=2;continue;}
            advance+=face->glyphs[(unsigned char)*s++].xSkip;
            ++n;
        }
        if(pad>n)advance+=(pad-n)*face->glyphs[' '].xSkip;
        return advance*scale*face->glyphScale*XmodHud::TextFactor();
    }
    float height(const char *text) const {
        int h=0;
        for(const char *s=text;*s;){
            if(Q_IsColorString(s)){s+=2;continue;}
            h=max(h,face->glyphs[(unsigned char)*s].height);
            ++s;
        }
        return h*scale*face->glyphScale*XmodHud::TextFactor();
    }
    void paint(float x,float baseline,float space,const char *label,vec4_t color,int align=0) const {
        float w=0;
        int n=0;
        for(const char *s=label;*s;){
            if(Q_IsColorString(s)){s+=2;continue;}
            const float dx=face->glyphs[(unsigned char)*s].xSkip*face->glyphScale*scale*XmodHud::TextFactor();
            if(w+dx>space+.01f)break;
            w+=dx;++n;++s;
        }
        if(!n)return;
        // ETLegacy retains the fractional cell but its alignment helpers
        // compute the rendered advance as a whole number of virtual pixels.
        if(align)x+=(space-int(w))*(align==2?1.f:.5f);
        CG_Text_Paint_Ext(x,baseline,scale,scale,color,label,0,n,0,face);
    }
};

static void FireteamPreview(rectDef_t *rect,int index){
    if(!XmodHud::IsSamplePass()||index<0)return;
    auto &p=XmodHud::ActiveProfile().items[index];
    XmodHud::Rect r;
    if(!XmodHud::BeginComponentFrame("fireteam",r)){
        r={rect->x,rect->y,182,68};
        XmodHud::SetCaptureHint("fireteam",r);
    }
    const char *info="Please join a real Fireteam!";
    FireteamFont text={&cgs.media.legacyHudMono,.2f*(p.placement.legacyFrame?p.scale:1.f)};
    FireteamFont title={&cgs.media.legacyHudFont,text.scale};
    CG_FillRect(r.x,r.y,r.w,r.h,p.backgroundColor);
    CG_DrawRect_FixedBorder(r.x,r.y,r.w,r.h,1,p.borderColor);
    // Native profiles default both text colors to white. A secondary
    // fill only exists in a Legacy frame or when explicitly configured.
    if(r.w>2&&r.h>2&&(p.placement.legacyFrame||p.secondaryTint))
        CG_FillRect(r.x+1,r.y+1,r.w-2,r.h-2,p.secondaryColor);
    text.paint(r.x+4,r.y+(r.h+int(title.height(info)))*.5f,r.w-8,info,p.mainColor);
}

static string FireteamLocation(const clientInfo_t &ci,int limit){
    if(!(cg_locations.integer&1))return "";
    vec3_t pos;
    VectorCopy(ci.location,pos);
    string text;
    bool coords=false;
    if(cg_locations.integer&32){
        const auto &self=cgs.clientinfo[cg.clientNum];
        vec3_t origin;VectorCopy(self.location,origin);
        text=&ci==&self?"^3     ":va("^3%7.2f",Distance(origin,pos));
    }else{
        const int mode=cg_locationMode.integer;
        if((!mode||(mode&FTLOC_NAMES)) && locationDB.getLocation(pos,text))
            text="^3"+text;
        else if((cg_locations.integer&8)||(mode&FTLOC_UNKWN))
            text="^3Unknown";
        else{
            text=va("^3(%s)",BG_GetLocationString(pos));
            coords=true;
        }
        if(limit>0)str::etTruncate(text,limit);
    }
    if(!coords&&((cg_locations.integer&16)||(cg_locationMode.integer&FTLOC_COORDS)))
        text+=va(" ^3(%s)",BG_GetLocationString(pos));
    return text;
}

struct FireteamRow {
    const clientInfo_t *ci;
    int hp,maximum;
    bool timeout,dim,silhouette;
    qhandle_t weapon;
    float aspect,spawnAge;
    string name,location,spawn,minor;
};

static void FireteamWeapon(FireteamRow &row,int client,bool self){
    const auto &ent=cg_entities[client];
    const int flags=self?cg.snap->ps.eFlags:ent.currentValid?ent.currentState.eFlags:0;
    int w=self?cg.snap->ps.weapon:ent.currentValid||!row.ci->weapon?ent.currentState.weapon:row.ci->weapon;
    row.dim=!self&&!ent.currentValid&&!row.ci->weapon;
    row.aspect=1;
    row.weapon=0;
    row.silhouette=false;
    if(flags&EF_MOUNTEDTANK){
        const int tag=ent.tagParent;
        const int tank=tag>=0&&tag<MAX_GENTITIES?cg_entities[tag].tankparent:-1;
        if(tank>=0&&tank<MAX_GENTITIES&&(cg_entities[tank].currentState.density&8)&&cgs.media.browningIcon){
            row.weapon=cgs.media.browningIcon;
            row.aspect=2;
            return;
        }
    }
    if(BG_PlayerMounted(flags))w=WP_MOBILE_MG42;
    if(w<=WP_NONE||w>=WP_NUM_WEAPONS)return;
    const auto &icons=cg_weapons[w].weaponIcon;
    row.silhouette=!icons[0]&&cgs.media.fireteamInvert;
    row.weapon=icons[0]?icons[0]:icons[1];
    if(!row.weapon)return;
    switch(w){
        case WP_MP40: case WP_THOMPSON: case WP_STEN: case WP_M97: case WP_PPSH:
        case WP_PANZERFAUST: case WP_FLAMETHROWER: case WP_GARAND: case WP_GARAND_SCOPE:
        case WP_FG42: case WP_FG42SCOPE: case WP_KAR98: case WP_GPG40: case WP_CARBINE:
        case WP_M7: case WP_K43: case WP_K43_SCOPE: case WP_MORTAR: case WP_MORTAR_SET:
        case WP_MOBILE_MG42: case WP_MOBILE_MG42_SET: case WP_SILENCER: case WP_SILENCED_COLT:
        case WP_AKIMBO_COLT: case WP_AKIMBO_LUGER: case WP_AKIMBO_SILENCEDCOLT: case WP_AKIMBO_SILENCEDLUGER:
            row.aspect=2;
            break;
    }
}

static void FireteamSpawn(FireteamRow &row,int client,int flags,int limit){
    struct Previous { int point,minor,changed,seen; };
    static Previous previous[MAX_CLIENTS]={};
    auto &last=previous[client];
    int point=row.ci->hudSpawn-1;
    const int minor=row.ci->hudMinorSpawn;
    // Older servers only report Auto Pick. Resolve it locally only when
    // there is exactly one active target for this team, never guess a spawn.
    if(point==0){
        for(int i=1;i<cg.spawnCount&&i<MAX_SPAWNPOINTS;++i){
            if(cg.spawnTeams[i]!=row.ci->team)continue;
            if(point){point=0;break;}
            point=i;
        }
    }
    if(!last.seen||cg.time<last.seen||cg.time-last.seen>2000)
        last.changed=cg.time-1500;
    else if(point!=last.point||minor!=last.minor)
        last.changed=cg.time;
    last.point=point;last.minor=minor;last.seen=cg.time;
    row.spawnAge=Com_Clamp(0.f,1.f,(cg.time-last.changed)/1500.f);
    if(point<0||point>=MAX_SPAWNPOINTS)return;
    if(flags&SpawnLocation){
        if(point>=cg.spawnCount)return;
        if(!point||!locationDB.getLocation(cg.spawnCoordsUntransformed[point],row.spawn))
            row.spawn=cg.spawnPoints[point];
        char clean[MAX_STRING_CHARS];
        Q_strncpyz(clean,row.spawn.c_str(),sizeof(clean));
        row.spawn=Q_CleanStr(clean);
        if(limit>0)str::etTruncate(row.spawn,limit);
    }else if(flags&SpawnNumber){
        row.spawn=va("%d",point);
        if((flags&MinorSpawn)&&minor>0)row.minor=va("%d",minor);
    }
}

static void FireteamMeter(float x,float y,float w,float h,float fraction,vec4_t color){
    if(w<=2||h<=2)return;
    CG_DrawRect_FixedBorder(x,y,w,h,1,color);
    if(fraction>0)CG_FillRect(x+1,y+1,(w-2)*fraction,h-2,color);
}

static void DrawFireteamFrame(XmodHud::Rect frame,fireteamData_t *team,int flags,int teamHealth) {
    auto &p=XmodHud::ActiveProfile().items[XmodHud::ActiveComponent()];
    const int nameLimit=max(0,min(MAX_NAME_LENGTH-1,cg_fireteamNameMaxChars.integer));
    const int locationLimit=max(0,min(64,cg_locationMaxChars.integer));
    const bool positions=(cg_locations.integer&1)!=0;
    const bool spawnText=(flags&SpawnLocation)!=0;
    const bool spawnNumber=!spawnText&&(flags&SpawnNumber);
    const bool heading=!(flags&HideHeader);
    FireteamRow rows[MAX_FIRETEAM_MEMBERS];
    int count=0;
    float bestAspect=1;
    for(int i=0;i<MAX_FIRETEAM_MEMBERS;++i){
        const clientInfo_t *ci=CG_SortedFireTeamPlayerForPosition(i,MAX_FIRETEAM_MEMBERS);
        if(!ci)break;
        if(!ci->infoValid)continue;
        auto &row=rows[count++];
        row.ci=ci;
        const int n=int(ci-cgs.clientinfo);
        const bool self=cg.snap&&n==cg.snap->ps.clientNum&&!(cg.snap->ps.pm_flags&PMF_LIMBO);
        row.hp=self?max(0,cg.snap->ps.stats[STAT_HEALTH]):ci->health;
        row.maximum=teamHealth+(ci->skill[SK_BATTLE_SENSE]>=3?15:0);
        if(self&&cg.snap->ps.stats[STAT_MAX_HEALTH]>0)row.maximum=cg.snap->ps.stats[STAT_MAX_HEALTH];
        if(ci->cls==PC_MEDIC)row.maximum=int(row.maximum*1.12f);
        row.timeout=false;
        if(flags&StatusName){
            for(int j=0;j<cg.numScores;++j){
                if(cg.scores[j].client==n){row.timeout=cg.scores[j].ping>=999;break;}
            }
        }
        const bool clean=(flags&PlainName)||((flags&StatusName)&&(row.timeout||row.hp<=0));
        row.name=clean?ci->cleanname:ci->name;
        if(nameLimit)str::etTruncate(row.name,nameLimit);
        row.location=FireteamLocation(*ci,locationLimit);
        FireteamWeapon(row,n,self);
        bestAspect=max(bestAspect,row.aspect);
        FireteamSpawn(row,n,flags,locationLimit);
    }
    if(!count)return;

    // Legacy has six member slots. Preserve its row pitch until Xmod's
    // extra members actually join, then fit all of them in the same frame.
    const float h=frame.h/(max(6,count)+1);
    FireteamFont font={&cgs.media.legacyRosterMetrics,.20f*p.scale};
    FireteamFont small={font.face,font.scale/1.5f};
    const float majorScale=(flags&MinorSpawn)?1.25f:1.f;
    float nameWidth=0,locWidth=0,spawnWidth=0;
    for(int i=0;i<count;++i){
        const auto &row=rows[i];
        nameWidth=max(nameWidth,font.width(row.name.c_str(),cg_fireteamNameAlign.integer?nameLimit:0));
        if(positions)locWidth=max(locWidth,font.width(row.location.c_str(),locationLimit));
        if(spawnText)spawnWidth=max(spawnWidth,font.width(row.spawn.c_str(),locationLimit));
        if(spawnNumber)spawnWidth=max(spawnWidth,font.width(row.spawn.c_str())*majorScale+small.width(row.minor.c_str()));
    }
    float outer=font.width("A"),cap=font.height("A");
    float icon=cap*2,gap=cap*1.5f;
    float arrow=font.width("->"),hpWidth=font.width("999");
    float fixed=outer*2+icon+gap+1.25f*icon+nameWidth+gap+bestAspect*icon;
    if(flags&NextClass)fixed+=icon+arrow;
    if(flags&HealthNumber)fixed+=hpWidth+gap;
    if(flags&HealthBar)fixed+=gap*7;
    if(positions)fixed+=gap;
    if(spawnNumber||spawnText)fixed+=gap;
    if(spawnNumber)fixed+=spawnWidth;
    // Keep numbers and icons fixed, reducing the flexible location columns
    // first. Only shrink the whole layout for an exceptionally narrow frame.
    const float fit=min(1.f,min(frame.w/max(1.f,fixed),h/max(1.f,icon)));
    fixed*=fit;outer*=fit;cap*=fit;gap*=fit;icon*=fit;arrow*=fit;hpWidth*=fit;
    nameWidth*=fit;locWidth*=fit;spawnWidth*=fit;font.scale*=fit;small.scale*=fit;
    const float width=min(frame.w,fixed+locWidth+(spawnText?spawnWidth:0));
    if(fixed+locWidth+(spawnText?spawnWidth:0)>width+.01f){
        // Legacy measures the usable frame and the remaining space in
        // integral virtual units before splitting two location columns.
        const bool pair=positions&&spawnText;
        const int room=int(width-outer*2);
        const int remaining=max(0,int(room-(fixed-outer*2-(pair?gap:0.f))));
        if(pair)locWidth=spawnWidth=max(0.f,(remaining-gap)*.5f);
        else if(spawnText)spawnWidth=float(remaining);
        else if(positions)locWidth=float(remaining);
    }
    const float height=h*(count+int(heading));
    // Keep the grid from the profile. Barlow is proportional, so use its
    // actual advances only when painting inside the measured cells.
    font.face=small.face=&cgs.media.legacyHudMono;
    if(p.background==1)CG_FillRect(0,0,width,height,p.backgroundColor);
    if(p.border==1)CG_DrawRect_FixedBorder(0,0,width,height,1,p.borderColor);
    float y=0;
    if(heading){
        static const char *const names[2][6]={
            {"Anton","Bruno","Casar","Dora","Emil","Fritz"},
            {"Able","Baker","Charlie","Dog","Easy","Fox"}
        };
        char label[96];
        Com_sprintf(label,sizeof(label),"%s: %s",CG_TranslateString(team->priv?"Private Fireteam":"Fireteam"),
                    names[cgs.clientinfo[cg.clientNum].team==TEAM_ALLIES][team->ident]);
        Q_strupr(label);
        if(width>2&&h>1)CG_FillRect(1,1,width-2,h-1,p.secondaryColor);
        FireteamFont title={&cgs.media.legacyHudFont,font.scale};
        title.paint(outer,(h+title.height(label))*.5f,width-2*outer,label,p.mainColor);
        y+=h;
    }
    const float alpha=p.mainColor[3];
    vec4_t white={1,1,1,alpha},yellow={1,1,0,alpha},dim={1,1,1,.5f*alpha};
    for(int i=0;i<count;++i,y+=h){
        const auto &row=rows[i];
        const auto &ci=*row.ci;
        const bool flash=cg.time%500>250;
        const float fraction=Com_Clamp(0.f,1.f,float(row.hp)/row.maximum);
        const float *status=row.hp>80?p.mainColor:row.hp>=1?colorYellow:row.hp==0&&flash?colorWhite:colorRed;
        vec4_t hp={status[0],status[1],status[2],p.backgroundColor[3]};
        if(flags&StatusRow){
            if(row.hp<=0){
                if(width>2&&h>2)CG_FillRect(1,y+1,width-2,h-2,hp);
            }else FireteamMeter(0,y,width,h,fraction,hp);
        }
        hp[3]=alpha;
        const float baseline=y+(h+cap)*.5f,top=y+(h-icon)*.5f;
        float x=outer;
        trap_R_SetColor(ci.selected?yellow:white);
        if(ci.cls>=PC_SOLDIER&&ci.cls<NUM_PLAYER_CLASSES)
            CG_DrawPic(x,top,icon,icon,cgs.media.skillPics[BG_ClassSkillForClass(ci.cls)]);
        x+=icon;
        if(flags&NextClass){
            if(ci.cls!=ci.latchedClass&&ci.latchedClass>=PC_SOLDIER&&ci.latchedClass<NUM_PLAYER_CLASSES){
                font.paint(x,baseline,arrow,"->",yellow);
                trap_R_SetColor(white);
                CG_DrawPic(x+arrow,top,icon,icon,cgs.media.skillPics[BG_ClassSkillForClass(ci.latchedClass)]);
            }
            x+=arrow+icon;
        }
        x+=gap;
        qhandle_t power=0;
        if(ci.powerups&((1<<PW_REDFLAG)|(1<<PW_BLUEFLAG)))power=cgs.media.objectiveShader;
        else if(ci.powerups&(1<<PW_OPS_DISGUISED))power=ci.team==TEAM_AXIS?cgs.media.alliedUniformShader:cgs.media.axisUniformShader;
        else if(ci.powerups&(1<<PW_INVULNERABLE))power=cgs.media.spawnInvincibleShader;
        else if(row.hp<=0)power=row.hp==0?cgs.media.medicReviveShader2:cgs.media.scoreEliminatedShader;
        trap_R_SetColor(white);
        if(power)CG_DrawPic(x,top,icon,icon,power);
        x+=icon*1.25f;
        vec4_t ink={1,1,1,alpha};
        if(flags&StatusName){
            const float *color=row.timeout?colorOrange:(ci.powerups&(1<<PW_INVULNERABLE))?colorMdCyan:
                               row.hp==0?colorYellow:row.hp<0?colorRed:colorWhite;
            VectorCopy(color,ink);
        }
        font.paint(x,baseline,nameWidth,row.name.c_str(),ink,cg_fireteamNameAlign.integer>0?2:0);
        x+=nameWidth+gap;
        if(row.weapon){
            const float left=x+(bestAspect-row.aspect)*icon*.5f;
            const auto draw=[&](qhandle_t shader){CG_DrawPic(left,top,row.aspect*icon,icon,shader);};
            if(row.silhouette){
                // Stock selected icons have a solid alpha mask but a dark
                // interior. Invert, blend black through the mask and invert
                // back so transparent pixels preserve the underlying row.
                vec4_t mask={0,0,0,row.dim?dim[3]:white[3]};
                trap_R_SetColor(nullptr);
                draw(cgs.media.fireteamInvert);
                trap_R_SetColor(mask);
                draw(row.weapon);
                trap_R_SetColor(nullptr);
                draw(cgs.media.fireteamInvert);
            }else{
                trap_R_SetColor(row.dim?dim:white);
                draw(row.weapon);
            }
        }
        trap_R_SetColor(NULL);
        x+=bestAspect*icon+gap;
        if(flags&HealthNumber){
            const char *n=row.hp==0?(flash?"*^10":"*^70"):va("%i",max(0,row.hp));
            // The health column advances by the integer part of its width.
            // Keep the full width for measurement and fitting three digits.
            const float edge=x+int(hpWidth);
            font.paint(edge-hpWidth,baseline,hpWidth,n,hp,2);
            x=edge+gap;
        }
        if(flags&HealthBar){
            FireteamMeter(x,y+(h-gap)*.5f,gap*6,gap,fraction,hp);
            x+=gap*7;
        }
        if(positions){
            font.paint(x,baseline,locWidth,row.location.c_str(),p.mainColor,p.alignment);
            x+=locWidth+gap;
        }
        vec4_t spawn={1,.6f+.4f*row.spawnAge,row.spawnAge,alpha};
        if(spawnText)font.paint(x,baseline,spawnWidth,row.spawn.c_str(),spawn,p.alignment);
        else if(spawnNumber){
            const float major=font.width(row.spawn.c_str())*majorScale;
            font.paint(x,baseline,major,row.spawn.c_str(),spawn);
            small.paint(x+major,baseline,spawnWidth-major,row.minor.c_str(),spawn);
        }
    }
    trap_R_SetColor(NULL);
}
} // namespace

void CG_DrawFireTeamOverlay( rectDef_t* rect ) {
    XmodHud::ComponentScope hudScope("fireteam");
	int x = int( rect->x );
	int y = int( rect->y ) + 1;	// +1, jitter it into place in 1024 :)
	float h;
	clientInfo_t* ci = NULL;
	char buffer[64];
	fireteamData_t* f = NULL;
	int i;
	vec4_t header = { .075f, .105f, .14f, .95f };
	vec4_t selection = { .42f, .32f, .14f, .75f };
	vec4_t tclr = { .94f, .96f, 1.f, 1.f };
	vec4_t plain = { 0.f, 0.f, 0.f, .2f };
	if (!cg_uiStyle.integer) {
		Vector4Set(header, .16f, .2f, .17f, .8f);
		Vector4Set(selection, .25f, 0.f, 0.f, .6f);
		Vector4Set(tclr, .6f, .6f, .6f, 1.f);
	}
	vec4_t bgColor;
	vec4_t borderColor;
	CG_GetHudBackgroundColor( bgColor );
	CG_GetHudBorderColor( borderColor );
    string locStrings[MAX_FIRETEAM_MEMBERS], spawnStrings[MAX_FIRETEAM_MEMBERS];
    int spawnWidth = 0;

    const int active=XmodHud::ActiveComponent();
    const bool legacy=active>=0 && XmodHud::ActiveProfile().items[active].placement.legacyFrame;
    f=CG_IsOnFireteam(cg.clientNum);
    // A spectator can receive the team change before the old roster is
    // cleared. Never label that stale list with the other team's names.
    const int localTeam=cgs.clientinfo[cg.clientNum].team;
    if((localTeam!=TEAM_AXIS&&localTeam!=TEAM_ALLIES)||!f || f->ident<0 || f->ident>=MAX_FIRETEAMS/2 ||
       ((legacy||XmodHud::IsSamplePass())&&cgs.clientinfo[cg.clientNum].shoutcaster)){
        FireteamPreview(rect,active);
        return;
    }

    int width = 174; // default width
    int extraWidth = (cg_locations.integer & 1) ? 30 : 0;

	const int flags=XmodHud::Options("fireteam",256);
    const int nextClassWidth = flags & 1 ? 20 : 0;
    width += nextClassWidth;
    int teamHealth = 100;
    if (flags & (16 | 512)) {
        for (int j = 0; j < MAX_CLIENTS && teamHealth < 125; ++j) {
            const clientInfo_t &member = cgs.clientinfo[j];
            if (member.infoValid && member.team == cgs.clientinfo[cg.clientNum].team && member.cls == PC_MEDIC)
                teamHealth = min(teamHealth + 10, 125);
        }
    }
    XmodHud::Rect frame;
    if(legacy&&XmodHud::BeginComponentFrame("fireteam",frame)){
        DrawFireteamFrame(frame,f,flags,teamHealth);
        return;
    }
    h = (flags&2)?4:16;

    // Figure out the dimensions
	for(i = 0; i < MAX_FIRETEAM_MEMBERS; i++) {
		ci = CG_SortedFireTeamPlayerForPosition( i, MAX_FIRETEAM_MEMBERS );
		if(!ci) {
			break;;
		}

		h += FT_BAR_HEIGHT + FT_BAR_YSPACING;

        string s;

        vec3_t origin;
        origin[0] = ci->location[0];
        origin[1] = ci->location[1];
        origin[2] = ci->location[2];

        // Set up the string
        if (!(cg_locations.integer & 1)) {
            s.clear();
        } else if (locationDB.isLoaded() && (!cg_locationMode.integer || (cg_locationMode.integer & FTLOC_NAMES))) {
            // Attempt to get the string location
            if (locationDB.getLocation(origin, s)) {
                // Found the location
                // Check whether to append coords
                if (cg_locationMode.integer & FTLOC_COORDS) {
                    s += " ^3(";
                    s += BG_GetLocationString( origin );
                    s += ")";
                }
            } else {
                // Couldn't find the location
                // Check whether to fall back on coords
                if (cg_locationMode.integer & FTLOC_UNKWN) {
                    // Keep the "Unknown" string, but see if they do want coords as well
                    if (cg_locationMode.integer & FTLOC_COORDS) {
                        s += " ^3(";
                        s += BG_GetLocationString( origin );
                        s += ")";
                    }
                } else {
                    // Don't want "Unknown", substitute coords
                    s =  "^3(";
                    s += BG_GetLocationString( origin );
                    s += ")";
                }
            }
        } else {
            // If the locationDB isn't loaded, just fall back on coords
            s =  "^3(";
            s += BG_GetLocationString( origin );
            s += ")";
        }

        // hudSpawn is one-based. Zero means no server data, spawn point 0 is Auto Pick.
        const int point = ci->hudSpawn - 1;
        if ((flags & (32 | 64)) && point >= 0 && point < MAX_SPAWNPOINTS) {
            string &spawn = spawnStrings[i];
            if ((flags & 64) && point < cg.spawnCount) {
                spawn = cg.spawnPoints[point];
                if (cg_locationMaxChars.integer > 0 && str::etLength(spawn) > (unsigned int)cg_locationMaxChars.integer)
                    str::etTruncate(spawn, cg_locationMaxChars.integer);
            } else if (flags & 32) {
                spawn = va("%d", point);
                if ((flags & 128) && ci->hudMinorSpawn > 0)
                    spawn += va(".%d", ci->hudMinorSpawn);
            }
            if (!spawn.empty()) {
                const int size = CG_Text_Width_Ext(spawn.c_str(), .2f, 0, &cgs.media.limboFont2) + 6;
                spawnWidth = max(spawnWidth, size);
            }
        }
        // Enforce maximum characters
        if (cg_locationMaxChars.integer>0 && str::etLength(s) > (unsigned int)cg_locationMaxChars.integer)
            str::etTruncate(s, cg_locationMaxChars.integer);

        // We have a string!  Store it.
        locStrings[i] = s;

        // Check width
        int strWidth = CG_Text_Width_Ext( s.c_str(), 0.2f, 0, &cgs.media.limboFont2 );
        if (strWidth > extraWidth)
            extraWidth = strWidth;
	}

    // Some modes have fixed width
    if ((cg_locations.integer & 1) && locationDB.isLoaded() && (cg_locationMode.integer == 0 || (cg_locationMode.integer & FTLOC_NAMES)) && cg_locationJustify.integer != 0 )
        extraWidth = max(extraWidth, cg_locationMaxChars.integer * 6);

    // Total width
    width += extraWidth + spawnWidth;

    // Draw the box
	CG_DrawRect( x, y, width, h, 1, borderColor);
	CG_FillRect( x + 1, y + 1, width - 2, h - 2, bgColor);

	x += 2;
	y += 2;

	if(!(flags&2)){
    CG_FillRect( x, y, width - 4, 12, header );

	Com_sprintf(buffer, sizeof(buffer), "Fireteam: %s", bg_fireteamNames[f->ident]);
	if (cg_uiStyle.integer) {
		CG_FillRect(x, y, 2, 12, borderColor);
	if(flags&256)CG_Text_Paint_Ext(x + 146 + nextClassWidth, y + FT_BAR_HEIGHT, .17f, .17f, tclr, "HP", 0, 0, 0, &cgs.media.limboFont1);
	}
	Q_strupr( buffer );
	CG_Text_Paint_Ext( x + (cg_uiStyle.integer ? 5 : 3), y + FT_BAR_HEIGHT, .19f, .19f, tclr, buffer, 0, 0, 0, &cgs.media.limboFont1 );

	x += 2;

    }else y-=int(FT_BAR_HEIGHT+FT_BAR_YSPACING);
    // Draw each fireteam member
	for(i = 0; i < MAX_FIRETEAM_MEMBERS; i++) {
        // Get clientinfo
		ci = CG_SortedFireTeamPlayerForPosition( i, MAX_FIRETEAM_MEMBERS );
		if(!ci) {
			break;;
		}

        // Set up coords
		y += int( FT_BAR_HEIGHT + FT_BAR_YSPACING );
		x =  int( rect->x ) + 2;

        // Name background
		if( ci->selected ) {
			CG_FillRect( x, y + FT_BAR_YSPACING, width - 4, FT_BAR_HEIGHT, selection );
		} else if (!cg_uiStyle.integer) {
			CG_FillRect(x, y + FT_BAR_YSPACING, width - 4, FT_BAR_HEIGHT, plain);
		} else if (i % 2) {
			CG_FillRect( x, y + FT_BAR_YSPACING, width - 4, FT_BAR_HEIGHT, header );
		}
		x += 4;
		
        // Keep the current class visible while a new class is queued.
        if (ci->cls >= 0 && ci->cls < NUM_PLAYER_CLASSES)
            CG_DrawPic(x - 2, y + 3, 8.f, 8.f, cgs.media.limboClassButtons[ci->cls]);
        x += 10;
        if ((flags & 1) && ci->latchedClass >= 0 && ci->latchedClass < NUM_PLAYER_CLASSES && ci->latchedClass != ci->cls) {
            CG_Text_Paint_Ext(x - 2, y + FT_BAR_HEIGHT, .16f, .16f, colorYellow, "->", 0, 0, 0, &cgs.media.limboFont2);
            CG_DrawPic(x + 8, y + 3, 8.f, 8.f, cgs.media.limboClassButtons[ci->latchedClass]);
        }
        x += nextClassWidth;

        // Draw Rank
        if (ci->rank > 0)
            CG_DrawPic( x - 2, y + 3, 8.f, 8.f, rankicons[ci->rank][0].shader);
		//CG_Text_Paint_Ext( x, y + FT_BAR_HEIGHT, .2f, .2f, tclr, ci->team == TEAM_AXIS ? miniRankNames_Axis[ci->rank] : miniRankNames_Allies[ci->rank], 0, 0, ITEM_TEXTSTYLE_SHADOWED, &cgs.media.limboFont2 );	
		x += 22;
		
        // Draw name
		char name[sizeof(ci->name)];Q_strncpyz(name,ci->name,sizeof(name));
        // A renderer restart clears cached tinfo. The server only sends changes.
        const int health = cg.snap && ci == &cgs.clientinfo[cg.snap->ps.clientNum] &&
                           !(cg.snap->ps.pm_flags & PMF_LIMBO)
                         ? max(0,cg.snap->ps.stats[STAT_HEALTH]) : ci->health;
        bool timeout = false;
        if (flags & 8) {
            for (int j = 0; j < cg.numScores; ++j) {
                if (cg.scores[j].client == ci - cgs.clientinfo) {
                    timeout = cg.scores[j].ping >= 999;
                    break;
                }
            }
        }
        if ((flags & 4) || ((flags & 8) && (health <= 0 || timeout)))
            Q_CleanStr(name);
        float *nameColor = tclr;
        if (flags & 8) {
            nameColor = timeout ? colorOrange : (ci->powerups & (1 << PW_INVULNERABLE)) ? colorMdCyan :
                        health == 0 ? colorYellow : health < 0 ? colorRed : colorWhite;
        }
        float *status = health <= 0 ? colorRed : health <= 80 ? colorYellow : tclr;
        if (flags & (16 | 512)) {
            int hpMax = teamHealth + (ci->skill[SK_BATTLE_SENSE] >= 3 ? 15 : 0);
            if (cg.snap && ci == &cgs.clientinfo[cg.snap->ps.clientNum] && cg.snap->ps.stats[STAT_MAX_HEALTH] > 0)
                hpMax = cg.snap->ps.stats[STAT_MAX_HEALTH];
            if (ci->cls == PC_MEDIC) hpMax = int(hpMax * 1.12f);
            const float fraction = Com_Clamp(0.f, 1.f, float(health) / hpMax);
            if (flags & 16) {
                vec4_t row = {status[0], status[1], status[2], .18f};
                CG_FillRect(rect->x + 2, y + FT_BAR_YSPACING, (width - 4) * (health <= 0 ? 1.f : fraction), FT_BAR_HEIGHT, row);
            }
            if (flags & 512) {
                CG_FillRect(x, y + FT_BAR_HEIGHT, 100.f, 1.5f, bgColor);
                CG_FillRect(x, y + FT_BAR_HEIGHT, 100.f * fraction, 1.5f, status);
            }
        }
        CG_Text_Paint_Ext(x, y + FT_BAR_HEIGHT, .2f, .2f, nameColor, name, 0, 17, ITEM_TEXTSTYLE_SHADOWED, &cgs.media.limboFont2);
        x += 110;

        if (flags & 256) {
            const char *hp = health == 0 ? ((cg.time % 500) > 250 ? "^1*0" : "^7*^10") : va("%i", max(0, health));
            CG_Text_Paint_Ext(x, y + FT_BAR_HEIGHT, .2f, .2f, status, hp, 0, 0, ITEM_TEXTSTYLE_SHADOWED, &cgs.media.limboFont2);
        }
        x += 22;

        // Draw location
        string& s = locStrings[i];

        // Justify 1 is right align
        if (cg_locationJustify.integer == 1)
			x = int( rect->x + ( width - 4 - spawnWidth - CG_Text_Width_Ext( s.c_str(), .2f, 0, &cgs.media.limboFont2 ) ) );

		CG_Text_Paint_Ext( x, y + FT_BAR_HEIGHT,  .2f, .2f, tclr, s.c_str(), 0, 0, ITEM_TEXTSTYLE_SHADOWED, &cgs.media.limboFont2 );
        if (!spawnStrings[i].empty())
            CG_Text_Paint_Ext(rect->x + width - spawnWidth, y + FT_BAR_HEIGHT, .2f, .2f, tclr, spawnStrings[i].c_str(), 0, 0, ITEM_TEXTSTYLE_SHADOWED, &cgs.media.limboFont2);
	}
}

qboolean CG_FireteamGetBoxNeedsButtons() {
	if ( cgs.applicationEndTime > cg.time ) {
		if( cgs.applicationClient < 0 ) {
			return qfalse;
		}
		return qtrue;
	}

	if ( cgs.invitationEndTime > cg.time ) {
		if( cgs.invitationClient < 0 ) {
			return qfalse;
		}
		return qtrue;
	}

	if ( cgs.propositionEndTime > cg.time ) {
		if( cgs.propositionClient < 0 ) {
			return qfalse;
		}
		return qtrue;
	}

	return qfalse;
}

const char* CG_FireteamGetBoxText() {
	if ( cgs.applicationEndTime > cg.time ) {
		if ( cgs.applicationClient == -1 ) {
			return "Sent";
		}

		if ( cgs.applicationClient == -2 ) {
			return "Failed";
		}

		if ( cgs.applicationClient == -3 ) {
			return "Accepted";
		}

		if ( cgs.applicationClient == -4 ) {
			return "Sent";
		}

		if( cgs.applicationClient < 0 ) {
			return NULL;
		}

		return va("Accept application from %s?", cgs.clientinfo[cgs.applicationClient].name);
	}

	if ( cgs.invitationEndTime > cg.time ) {
		if ( cgs.invitationClient == -1 ) {
			return "Sent";
		}

		if ( cgs.invitationClient == -2 ) {
			return "Failed";
		}

		if ( cgs.invitationClient == -3 ) {
			return "Accepted";
		}

		if ( cgs.invitationClient == -4 ) {
			return "Sent";
		}

		if( cgs.invitationClient < 0 ) {
			return NULL;
		}

		return va("Accept invitiation from %s?", cgs.clientinfo[cgs.invitationClient].name);
	}

	if ( cgs.propositionEndTime > cg.time ) {
		if ( cgs.propositionClient == -1 ) {
			return "Sent";
		}

		if ( cgs.propositionClient == -2 ) {
			return "Failed";
		}

		if ( cgs.propositionClient == -3 ) {
			return "Accepted";
		}

		if ( cgs.propositionClient == -4 ) {
			return "Sent";
		}

		if( cgs.propositionClient < 0 ) {
			return NULL;
		}

		return va( "Accept %s's proposition to invite %s to join your fireteam?", cgs.clientinfo[cgs.propositionClient2].name, cgs.clientinfo[cgs.propositionClient].name);
	}

	return NULL;
}

qboolean CG_FireteamHasClass( int classnum, qboolean selectedonly ) {
	fireteamData_t* ft;
	int i;

	if( !(ft = CG_IsOnFireteam( cg.clientNum )) ) {
		return qfalse;
	}

	for( i = 0; i < MAX_CLIENTS; i++ ) {
/*		if( i == cgs.clientinfo ) {
			continue;
		}*/

		if( !cgs.clientinfo[ i ].infoValid ) {
			continue;
		}

		if( ft != CG_IsOnFireteam( i ) ) {
			continue;
		}

		if( cgs.clientinfo[ i ].cls != classnum ) {
			continue;
		}

		if( selectedonly && !cgs.clientinfo[ i ].selected ) {
			continue;
		}

		return qtrue;
	}

	return qfalse;
}

const char* CG_BuildSelectedFirteamString( void ) {
	char buffer[256];
	clientInfo_t* ci;
	int cnt = 0;
	int i;

	*buffer = '\0';
	for( i = 0; i < MAX_FIRETEAM_MEMBERS; i++ ) {
		ci = CG_SortedFireTeamPlayerForPosition( i, MAX_FIRETEAM_MEMBERS );
		if( !ci ) {
			break;
		}

		if( !ci->selected ) {
			continue;
		}

		cnt++;

		Q_strcat( buffer, sizeof( buffer ), va( "%i ", ci->clientNum ) );
	}

	if( cnt == 0 ) {
		return "0";
	}

	if( !cgs.clientinfo[cg.clientNum].selected ) {
		Q_strcat( buffer, sizeof( buffer ), va( "%i ", cg.clientNum ) );
		cnt++;
	}
	
	return va( "%i %s", cnt, buffer );
}
