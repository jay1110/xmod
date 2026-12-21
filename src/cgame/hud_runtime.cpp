#include <bgame/impl.h>
#include "hud_runtime.h"
#include "hud_profile.h"
#include "hud_editor.h"
#include "hud_paint.h"
#include <cstring>
#include <cmath>
namespace XmodHud {
static Profile active;
static float fractions[MaxComponents];

static bool needMeasurements=false;
static bool initialized=false, replaying=false;
static Viewport viewport={640,1,1};
static Rect bases[2][MaxComponents], sampleBases[2][MaxComponents], displays[MaxComponents];
static bool known[2][MaxComponents], sampleKnown[2][MaxComponents], liveDisplayed[MaxComponents], displayed[MaxComponents], previousDisplayed[MaxComponents];
static int activeIndex=-1, commandCount=0;
static unsigned revision=1, cachedRevision=0;
static float cachedWidth=0;
static Layout positionedModel;
static Rect bounds, hint;
static bool hasBounds=false, hasHint=false, buffering=false;
static float currentColor[4]={1,1,1,1};
struct Quad {
    Rect r; float uv[4], color[4], gradient[4], angle;
    int shader,type,gradientType;
    PaintRole role;
};
static const int MaxQuads=32768;
static Quad commands[MaxQuads];
// The profile owns per-component switches. Shared legacy controls stay on
// until the last member is hidden. Never use global draw2D/status as a proxy.
struct VisibilityBinding {
    vmCvar_t *cv;
    const char *name;
    int fallback;
    int ids[5], count, last, remembered, before, mask, previousMask, previousMode;
};
#define VIS(cv, fallback) {&cv,#cv,fallback,{},0,0,0,0,0,0,0}
static VisibilityBinding bindings[]={
    VIS(cg_drawCompass,1),
    VIS(cg_drawFireteamOverlay,1),
    VIS(cg_drawRoundTimer,1),
    VIS(cg_drawClock,1),
    VIS(cg_drawSpeed,1),
    VIS(cg_drawFPS,1),
    VIS(cg_drawSnapshot,1),
    VIS(cg_drawPing,1),
    VIS(cg_drawSpawnShieldTimer,1),
    VIS(cg_lagometer,1),
    VIS(cg_drawRoundStats,1),
    VIS(cg_teamChatHeight,8),
    VIS(cg_drawNotifyText,1),
    VIS(cg_numPopups,10),
    VIS(cg_drawKillNotifications,1),
    VIS(cg_drawCrosshair,1),
    VIS(cg_drawCrosshairNames,1),
    VIS(cg_cursorHints,1),
    VIS(cg_drawSpreadScale,1),
    VIS(cg_artilleryHints,1),
    VIS(cg_drawCam,1),
    VIS(cg_drawReinforcementTime,1),
};
#undef VIS
static bool Enabled(const VisibilityBinding &b,int value){
    if(b.cv==&cg_drawCrosshair)return value>=0;
    if(b.cv==&cg_teamChatHeight || b.cv==&cg_numPopups)return value>0;
    return value!=0;
}
static int VisibleMask(const Profile &p,const VisibilityBinding &b){
    int mask=0;
    for(int i=0;i<b.count;++i)if(p.items[b.ids[i]].visible)mask|=1<<i;
    return mask;
}
static void SetMask(Profile &p,const VisibilityBinding &b,int mask){
    for(int i=0;i<b.count;++i){
        const int id=b.ids[i];
        const bool visible=(mask&(1<<i))!=0;
        if(p.items[id].visible!=visible){p.items[id].visible=visible;p.inherit[id]=false;}
    }
}
static void StoreModes(){
    // One small preference, including the selected crosshair (zero is valid).
    char modes[512]={};
    for(const auto &b:bindings)Q_strcat(modes,sizeof(modes),va("%d:%d ",b.remembered,b.mask));
    trap_Cvar_Set("cg_hudLastModes",modes);
}
static void InitVisibility(){
    trap_Cvar_Register(nullptr,"cg_hudLastModes","",CVAR_ARCHIVE);
    char modes[512];trap_Cvar_VariableStringBuffer("cg_hudLastModes",modes,sizeof(modes));
    const char *next=modes;
    size_t count;const Descriptor *d=Components(count);
    for(auto &b:bindings){
        b.count=0;
        for(int i=0;i<(int)count;++i)
            if(Editable(i) && !strcmp(d[i].cvar,b.name) && b.count<5)b.ids[b.count++]=i;
        b.last=b.cv->integer;
        b.mask=VisibleMask(active,b);
        int mode=b.fallback,mask=0;
        if(next && sscanf(next,"%d:%d",&mode,&mask)==2){
            if(mask>0 && mask<(1<<b.count))b.mask=mask;
        }
        if(next){next=strchr(next,' ');if(next)++next;}
        b.remembered=Enabled(b,b.last)?b.last:Enabled(b,mode)?mode:b.fallback;
        if(!b.mask)b.mask=1;
        SetMask(active,b,Enabled(b,b.last)?b.mask:0);
    }
}
static void WriteValue(VisibilityBinding &b,int value){
    if(b.cv->integer!=value){
        trap_Cvar_Set(b.name,va("%d",value));
        trap_Cvar_Update(b.cv);
    }
    b.last=b.cv->integer;
}
static void ApplyVisibility(){
    bool changed=false;
    for(auto &b:bindings){
        const int mask=VisibleMask(active,b);
        const bool on=Enabled(b,b.cv->integer);
        if(on)b.remembered=b.cv->integer;
        if(mask && mask!=b.mask){b.mask=mask;changed=true;}
        if(on!=(mask!=0)){
            WriteValue(b,mask?b.remembered:b.cv==&cg_drawCrosshair?-1:0);
            changed=true;
            if(Enabled(b,b.last)!=(mask!=0))SetMask(active,b,on?b.mask:0);
        }
    }
    if(changed)StoreModes();
}
void SnapshotVisibility(){
    for(auto &b:bindings){b.before=b.cv->integer;b.previousMask=b.mask;b.previousMode=b.remembered;}
}
void RestoreVisibility(){
    for(auto &b:bindings){
        WriteValue(b,b.before);
        b.mask=b.previousMask;b.remembered=b.previousMode;
        if(Enabled(b,b.last))b.remembered=b.last;
    }
    StoreModes();
}
void SyncVisibility(bool refresh){
    if(!initialized)return;
    bool changed=false;
    for(auto &b:bindings){
        if(refresh)trap_Cvar_Update(b.cv);
        const int value=b.cv->integer;
        if(value==b.last)continue;
        const bool on=Enabled(b,value);
        if(on)b.remembered=value;
        if(on!=Enabled(b,b.last)){
            SetMask(active,b,on?b.mask:0);
            changed=true;
        }
        b.last=value;
    }
    if(!changed)return;
    ++revision;StoreModes();
    if(EditorActive())EditorImportVisibility();
    else {
        char selector[64],sessionCount[16],secondCount[16];
        trap_Cvar_VariableStringBuffer("cg_hudProfile",selector,sizeof(selector));
        trap_Cvar_VariableStringBuffer("cg_hudSession_session_a_dat_count",sessionCount,sizeof(sessionCount));
        trap_Cvar_VariableStringBuffer("cg_hudSession_session_b_dat_count",secondCount,sizeof(secondCount));
        if(*selector || atoi(sessionCount)>0 || atoi(secondCount)>0){
            std::string error;
            if(!KeepSession(error))CG_Printf("[skipnotify]HUD: %s\n",error.c_str());
        }
    }
}
Profile &ActiveProfile() { if(!initialized) InitializeRuntime();return active; }
void SetActiveProfile(const Profile &p) { if(ValidateProfile(p)) {active=p;initialized=true;ApplyVisibility();
    needMeasurements=false;
    for(const auto &item:p.items)if(item.positioned){needMeasurements=true;break;}
    ++revision;} }
void InitializeRuntime() { active=DefaultProfile(cg_althud.integer);InitVisibility(); needMeasurements=false;initialized=true;activeIndex=-1;commandCount=0;replaying=false;++revision; }
Viewport CurrentViewport() { return viewport; }
void RuntimeBeginFrame(int width,int height) {
    if(!initialized) InitializeRuntime();
    static int lastStyle=-1;
    const Viewport next=Viewport::FromPixels(width,height);
    if(next.width!=viewport.width||lastStyle!=cg_uiStyle.integer){
        std::memset(known,0,sizeof(known));std::memset(sampleKnown,0,sizeof(sampleKnown));
        lastStyle=cg_uiStyle.integer;
    }
    viewport=next;std::memcpy(previousDisplayed,displayed,sizeof(displayed));std::memset(displayed,0,sizeof(displayed));std::memset(liveDisplayed,0,sizeof(liveDisplayed));
    activeIndex=-1;commandCount=0;hasBounds=hasHint=false;
}
bool LiveComponent(int i){return i>=0&&i<MaxComponents&&liveDisplayed[i];}
// HUD units. Negative x is relative to the right edge, zero centers the item.
struct HudSlot { const char *id,*legacy; Rect rect; };
static const HudSlot *Slot(int index) {
    static const HudSlot slots[]={
        {"popup_2","popupmessages2",{6,270,185,36}},
        {"popup_3","popupmessages3",{6,230,185,36}},
        {"popup_4","popupmessages4",{6,190,185,36}},
        {"icon_feed","iconfeed",{6,163,120,21}},
        {"sc_axis","scPlayerListAxis",{8,105,125,320}},
        {"sc_allies","scPlayerListAllies",{-133,105,125,320}},
        {"sc_axis_name","scTeamNamesAxis",{8,89,125,15}},
        {"sc_allies_name","scTeamNamesAllies",{-133,89,125,15}},
        {"player_stats","stats",{0,377,128,14}},
        {"missile_camera","missilecamera",{16,160,160,120}},
        {"compass","compass",{63,391,84.4f,84.4f}},
        {"health_bar","healthbar",{22,392,10,70}},
        {"stamina_bar","staminabar",{4,392,10,70}},
        {"breath_bar","breathbar",{4,367,82,10}},
        {"charge_bar","weaponchargebar",{-16,392,10,70}},
        {"weapon_heat","weaponheatbar",{-96,450,62,5}},
        {"health","healthtext",{-94,355,62,15}},
        {"xp","xptext",{40,463,55,15}},
        {"skills","statsdisplay",{40,393,48,62}},
        {"equipment",nullptr,{-94,380,64,18}},
        {"weapon_icon","weaponicon",{-94,401,64,44}},
        {"ammo","weaponammo",{-94,460,64,16}},
        {"objective_status","objectives",{189,413,25,25}},
        {"lives","livesleft",{189,445,25,20}},
        {"fireteam","fireteam",{6,6,182,68}},
        {"timer","roundtimer",{-75,5,70,14}},
        {"clock","localtime",{-75,21,70,14}},
        {"speed","speed",{-115,37,110,14}},
        {"fps","fps",{-75,53,70,14}},
        {"snapshot","snapshot",{-115,69,110,14}},
        {"ping","ping",{-75,85,70,14}},
        {"spawn_shield",nullptr,{-75,101,70,15}},
        {"lagometer","lagometer",{-62,137,56,56}},
        {"round_stats",nullptr,{-70,202,64,49}},
        {"disconnect","disconnect",{-46,258,32,32}},
        {"chat","chat",{190,400,234,64}},
        {"notify",nullptr,{6,80,192,40}},
        {"killfeed","popupmessages",{6,308,238,48}},
        {"pickup_feed","pmitemsbig",{6,254,166,42}},
        {"spree",nullptr,{6,209,170,40}},
        {"kill_notification",nullptr,{0,311,140,38}},
        {"vote","votetext",{6,179,167,20}},
        {"spectator","spectatortext",{0,466,96,13}},
        {"spectator_hint",nullptr,{6,138,194,36}},
        {"follow","followtext",{6,120,190,16}},
        {"limbo_hint","limbotext",{0,374,182,18}},
        {"warmup","warmuptext",{0,56,218,20}},
        {"crosshair","crosshair",{0,228,24,24}},
        {"crosshair_name","crosshairtext",{0,190,130,23}},
        {"cursor_hint","cursorhints",{0,261,30,30}},
        {"weapon_stability","weaponstability",{0,217,50,6}},
        {"no_shoot",nullptr,{274,229,22,22}},
        {"center","centerprint",{0,150,182,22}},
        {"priority_center",nullptr,{0,121,195,22}},
        {"artillery_hint",nullptr,{0,294,130,14}},
        {"objective_text","objectivetext",{0,84,200,26}},
        {"banner","banner",{0,9,222,26}},
        {"demo","demotext",{-184,9,72,16}},
        {"deathmatch",nullptr,{-193,265,122,42}},
        {"powerups","powerups",{-152,390,40,40}},
        {"sprint_text","sprinttext",{4,345,44,13}},
        {"breath_text","breathtext",{52,345,44,13}},
        {"charge_text","weaponchargetext",{-60,325,44,13}},
        {"clip_bar","clipbar",{-94,452,64,5}},
        {"rank_text","ranktext",{-148,329,72,14}},
        {"reinforcement","reinforcement",{-115,113,35,14}},
        {"xp_gain","xpgain",{102,361,65,14}},
        {"cursor_bar","cursorhintsbar",{0,312,48,8}},
        {"cursor_text","cursorhintstext",{0,321,42,13}},
        {"crosshair_bar","crosshairbar",{0,184,90,6}},
        {"warmup_title","warmuptitle",{0,38,172,14}},
        {"hud_head","hudhead",{237,393,48,60}},
        {"spectator_status","spectatorstatus",{0,448,154,14}},
        {"spawn_timer","spawntimer",{-153,113,34,14}},
    };
    size_t count;const Descriptor *d=Components(count);
    if(index<0||static_cast<size_t>(index)>=count)return nullptr;
    for(const auto &slot:slots)if(!strcmp(slot.id,d[index].id))return &slot;
    return nullptr;
}
const char *LegacyName(int i){const HudSlot *s=Slot(i);return s?s->legacy:nullptr;}
bool InitialRect(int i,Rect &r){
    const HudSlot *s=Slot(i);if(!s)return false;
    r=s->rect;
    if(r.x<0)r.x+=viewport.width;
    else if(!r.x)r.x=(viewport.width-r.w)*.5f;
    if(!cg_althud.integer && !strcmp(s->id,"compass"))r={viewport.width-132,8,124,124};
    if(!cg_althud.integer && r.y<130 && r.x>viewport.width-195 && strcmp(s->id,"compass"))r.x-=134;
    return true;
}
bool RealBaseRect(int i,Rect &r) {
    if(i<0 || i>=MaxComponents || !known[cg_althud.integer?1:0][i]) return false;
    r=bases[cg_althud.integer?1:0][i];return true;
}
bool BaseRect(int i,Rect &r) {
    if(i<0 || i>=MaxComponents)return false;
    const int layout=cg_althud.integer?1:0;
    if(EditorSamples() && sampleKnown[layout][i]){r=sampleBases[layout][i];return true;}
    return RealBaseRect(i,r);
}
bool DisplayRect(int i,Rect &r) {if(i<0 || i>=MaxComponents || !displayed[i]) return false;r=displays[i];return true;}
void ObserveColor(const float *c) { if(replaying) return;for(int i=0;i<4;++i)currentColor[i]=c?c[i]:1.f; }
static void Enclose(Rect r) {
    if(r.w<0){r.x+=r.w;r.w=-r.w;}if(r.h<0){r.y+=r.h;r.h=-r.h;}
    if(r.w<=0 || r.h<=0) return;
    if(!hasBounds){bounds=r;hasBounds=true;return;}
    const float right=max(bounds.x+bounds.w,r.x+r.w), bottom=max(bounds.y+bounds.h,r.y+r.h);
    bounds.x=min(bounds.x,r.x);bounds.y=min(bounds.y,r.y);bounds.w=right-bounds.x;bounds.h=bottom-bounds.y;
}
static bool Modified(const Properties &p) {
    return p.hideWhen || p.gauge.mode || p.stats.order[0] || p.circular || p.positioned || !p.visible || p.scale!=1 || p.secondaryTint || p.tint || p.background!=-1 || p.border!=-1 || p.shadow!=-1 || p.alignment!=0;
}
// Conditions can only suppress an existing draw. Never synthesize live data.
static bool Allowed(const Properties &p){
    if(!p.visible)return false;
    if(!p.hideWhen || EditorSamples() || !cg.snap)return true;
    const auto &ps=cg.snap->ps;
    const int state=(ps.pm_flags&PMF_FOLLOW)?2:
        ps.persistant[PERS_TEAM]==TEAM_SPECTATOR?4:
        (ps.pm_flags&PMF_LIMBO)||ps.stats[STAT_HEALTH]<=0?8:1;
    return !(p.hideWhen&state);
}
static Rect Target(int id,Rect base) {
    const Properties &p=active.items[id];Rect result=base;
    if(!p.positioned){result.w*=p.scale;result.h*=p.scale;return result;}
    size_t count;Components(count);
    if(cachedRevision!=revision || cachedWidth!=viewport.width) {
        Placement positions[MaxComponents];
        for(size_t i=0;i<count;++i){
            positions[i]=active.items[i].positioned?active.items[i].placement:ScreenPlacement({0,0,1,1},viewport.width);
            if(active.items[i].positioned && positions[i].widthMode==WidthMode::Fixed){positions[i].offset.w*=active.items[i].scale;positions[i].offset.h*=active.items[i].scale;}
        }
        positionedModel.Reset(viewport.width);
        if(!positionedModel.Configure(positions,count))return base;
        cachedRevision=revision;cachedWidth=viewport.width;
    }
    Layout &model=positionedModel;
    for(size_t i=0;i<count;++i){Rect r;bool measured=BaseRect(static_cast<int>(i),r);
        if(!measured && Editable(static_cast<int>(i)) && active.items[i].positioned){measured=InitialRect(static_cast<int>(i),r);}
        if(measured)model.Measure(static_cast<int>(i),r.w*active.items[i].scale,r.h*active.items[i].scale,Allowed(active.items[i]) && (EditorSamples() || displayed[i] || previousDisplayed[i]));}
    model.Measure(id,base.w*p.scale,base.h*p.scale,true);
    if(!model.Resolve(id,result))return base;
    return result;
}
bool ResolvedRect(int i,Rect &r){
    size_t count;Components(count);if(i<0||static_cast<size_t>(i)>=count)return false;
    Rect base;if(!BaseRect(i,base)){if(!Editable(i)||!InitialRect(i,base))return false;}
    r=Editable(i)?Target(i,base):base;return true;
}
static void DrawQuad(const Quad &q) {
    trap_R_SetColor(q.color);
    if(q.type==1)trap_R_DrawRotatedPic(q.r.x,q.r.y,q.r.w,q.r.h,q.uv[0],q.uv[1],q.uv[2],q.uv[3],q.shader,q.angle);
    else if(q.type==2)trap_R_DrawStretchPicGradient(q.r.x,q.r.y,q.r.w,q.r.h,q.uv[0],q.uv[1],q.uv[2],q.uv[3],q.shader,q.gradient,q.gradientType);
    else trap_R_DrawStretchPic(q.r.x,q.r.y,q.r.w,q.r.h,q.uv[0],q.uv[1],q.uv[2],q.uv[3],q.shader);
}
void ObserveBar(float fraction){
    if(activeIndex>=0)fractions[activeIndex]=fraction;
}
static void DrawArc(const Properties &p,Rect r,float fraction){
    const int count=static_cast<int>(p.arc[0]);
    const float diameter=min(r.w,r.h);
    const float dot=min(diameter*.5f,p.arc[3]*(EditorActive()?EditorCanvas().w/viewport.width:1.f));
    const float radius=(diameter-dot)*.5f;
    vec4_t main={.33f,.83f,.48f,1},empty={.25f,.28f,.3f,.6f};
    if(p.tint)std::memcpy(main,p.mainColor,sizeof(main));
    if(p.secondaryTint)std::memcpy(empty,p.secondaryColor,sizeof(empty));
    for(int i=0;i<count;i++){
        float t=static_cast<float>(i)/count;
        float angle=(p.arc[1]+(p.arc[2]-p.arc[1])*t)*.017453293f;
        CG_FillRect(r.x+(r.w-dot)*.5f+radius*std::sin(angle),
                    r.y+(r.h-dot)*.5f-radius*std::cos(angle),dot,dot,t<fraction?main:empty);
    }
}
// Render directly in the resolved box. The original component supplies the live fraction.
static void DrawGauge(const Properties &p,Rect r,float fraction,const char *id){
    const GaugeStyle &g=p.gauge;
    const bool vertical=g.mode==1 || g.mode==3, ring=g.mode>=5;
    const float unit=p.scale*(EditorActive()?EditorCanvas().w/viewport.width:1.f);
    const float f=Com_Clamp(0.f,1.f,fraction);
    vec4_t color={.33f,.83f,.48f,1}, low={1,.24f,.16f,1}, track={.06f,.09f,.12f,.8f};
    if(p.tint)std::memcpy(color,p.mainColor,sizeof(color));
    if(p.secondaryTint)std::memcpy(low,p.secondaryColor,sizeof(low));
    if(p.background==1)std::memcpy(track,p.backgroundColor,sizeof(track));
    if(g.gradient)for(int j=0;j<4;++j)color[j]=low[j]+(color[j]-low[j])*f;
    if(g.warning && f*100<=g.warning)std::memcpy(color,low,sizeof(color));
    if(g.icon){
        const float side=min(10.f*unit,min(r.h,r.w)*.5f);
        const int shader=!strcmp(id,"health_bar")?cgs.media.hudHealthIcon:
            !strcmp(id,"charge_bar")?cgs.media.hudPowerIcon:cgs.media.hudSprintIcon;
        trap_R_SetColor(nullptr);
        if(!strcmp(id,"charge_bar"))for(int i=commandCount-1;i>=0;--i)
            if(commands[i].shader==shader){trap_R_SetColor(commands[i].color);break;}
        CG_DrawPic(r.x,r.y+(r.h-side)*.5f,side,side,shader);
        trap_R_SetColor(nullptr);r.x+=side*1.2f;r.w-=side*1.2f;
    }
    if(g.number==2){
        const char *label=va("%d%%",int(f*100+.5f));
        const float area=min(23.f*unit,r.w*.45f);
        const float size=min(.17f*unit,min(.009f*area,.017f*r.h));
        const float tw=CG_Text_Width_Ext(label,size,0,&cgs.media.roundStatsFont);
        const float tx=r.x+r.w-(area+tw)*.5f;
        r.w-=area;
        CG_Text_Paint_Ext(tx,r.y+r.h*.5f+size*17,size,size,colorWhite,label,0,0,0,&cgs.media.roundStatsFont);
    }
    if(ring){
        const float diameter=min(r.w,r.h),dot=min(diameter*.5f,p.arc[3]*unit);
        // Reserve the footprint of the end dots before sampling each arc.
        const float sweep=(p.arc[2]-p.arc[1])*.017453293f;
        const float span=max(.001f,fabsf(sweep)*(diameter-dot)*.5f/g.segments);
        const float gap=g.segments>1 && g.gap?min(.75f,(g.gap*unit+dot*1.25f)/span):0.f;
        const int points=max(1,(int)p.arc[0]/g.segments);
        for(int segment=0;segment<g.segments;segment++)for(int i=0;i<points;i++){
            const float t=(segment+float(i)/points)/g.segments;
            if(t>=f && p.background==0)continue;
            const float u=gap && points>1?float(i)/(points-1):float(i)/points;
            const float pos=(segment+gap*.5f+(1-gap)*u)/g.segments;
            const float a=p.arc[1]*.017453293f+sweep*pos*(g.mode==6?-1:1);
            CG_FillRect(r.x+(r.w-dot)*.5f+(diameter-dot)*.5f*std::sin(a),
                        r.y+(r.h-dot)*.5f-(diameter-dot)*.5f*std::cos(a),dot,dot,t<f?color:track);
        }
    }else{
        const float length=vertical?r.h:r.w, gap=min(g.gap*unit,length*.65f/g.segments);
        const float part=(length-gap*(g.segments-1))/g.segments;
        for(int i=0;i<g.segments;++i){
            const float offset=i*(part+gap), fill=part*Com_Clamp(0.f,1.f,f*g.segments-i);
            const bool reverse=g.mode==1||g.mode==4;
            const float start=reverse?length-offset-part:offset;
            if(p.background!=0)CG_FillRect(r.x+(vertical?0:start),r.y+(vertical?start:0),vertical?r.w:part,vertical?part:r.h,track);
            const float pos=reverse?length-offset-fill:offset;
            if(fill>0)CG_FillRect(r.x+(vertical?0:pos),r.y+(vertical?pos:0),vertical?r.w:fill,vertical?fill:r.h,color);
        }
    }
    if(g.number==1){
        const char *label=va("%d%%",int(f*100+.5f));
        const float size=min(.17f*unit,min(.009f*r.w,.017f*r.h));
        float x=r.x+(r.w-CG_Text_Width_Ext(label,size,0,&cgs.media.roundStatsFont))*.5f;
        CG_Text_Paint_Ext(x,r.y+r.h*.5f+size*17,size,size,colorWhite,label,0,0,ITEM_TEXTSTYLE_SHADOWED,&cgs.media.roundStatsFont);
    }
}
// Decorations sit outside the measured content. They never feed back into its anchor.
static void Flush() {
    if(activeIndex<0 || !hasBounds){commandCount=0;return;}
    const int id=activeIndex;const Rect base=hasHint?hint:viewport.FromPixels(bounds);
    if(base.w<1 || base.h<1){commandCount=0;return;}
    const int layout=cg_althud.integer?1:0;
    if(IsSamplePass()){sampleBases[layout][id]=base;sampleKnown[layout][id]=true;}
    else{bases[layout][id]=base;known[layout][id]=true;liveDisplayed[id]=true;}
    const Properties &p=active.items[id];Rect target=Editable(id)?Target(id,base):base;
    displays[id]=target;displayed[id]=Allowed(p);
    size_t count;const Descriptor *d=Components(count);
    if(EditorActive()){
        const Rect canvas=EditorCanvas();const float s=canvas.w/viewport.width;
        target={canvas.x+target.x*s,canvas.y+target.y*s,target.w*s,target.h*s};
    }
    RecordDraw(d[id].id,target);
    if(EditorSamples() && !IsSamplePass()){commandCount=0;return;}
    if(!buffering){commandCount=0;return;}
    float restore[4];std::memcpy(restore,currentColor,sizeof(restore));replaying=true;
    if(displayed[id]) {
        float scale=min(target.w/base.w,target.h/base.h);
        float dx=(target.w-base.w*scale)*(p.alignment==1?.5f:p.alignment==2?1.f:0.f);
        if(!p.gauge.mode && p.background==1)CG_FillRect(target.x,target.y,target.w,target.h,const_cast<float *>(p.backgroundColor));
        if(p.gauge.mode)DrawGauge(p,target,fractions[id],d[id].id);
        else if(p.circular)DrawArc(p,target,fractions[id]);
        else for(int i=0;i<commandCount;++i) {
            Quad q=commands[i];Rect v=viewport.FromPixels(q.r);
            const bool solid=q.shader==cgs.media.whiteShader;
            const bool background=solid && d[id].kind!=Kind::Bar && v.w>=base.w*.95f && v.h>=base.h*.85f;
            const bool border=solid && d[id].kind!=Kind::Bar && ((v.w>=base.w*.9f && v.h<=2.1f)||(v.h>=base.h*.9f && v.w<=2.1f));
            if((background && p.background>=0)||(border && p.border>=0))continue;
            const bool text=q.role==PaintRole::Text;
            const bool shadow=q.role==PaintRole::Shadow;
            if(shadow && p.shadow>=0)continue;
            v={target.x+dx+(v.x-base.x)*scale,target.y+(v.y-base.y)*scale,v.w*scale,v.h*scale};q.r=viewport.ToPixels(v);
            const bool secondary=p.secondaryTint && (q.color[0]!=q.color[1] || q.color[1]!=q.color[2]);
            if((secondary || (p.tint && (!p.stats.order[0] || q.color[0]==q.color[1]))) && !background && !border && !shadow){
                const float alpha=q.color[3];std::memcpy(q.color,secondary?p.secondaryColor:p.mainColor,sizeof(q.color));q.color[3]*=alpha;
            }
            if(text && !solid && p.shadow>0){
                if(p.shadow==2 && (cg.time/500)%2)continue;
                if(p.shadow==3)q.color[3]*=.7f+.3f*sinf(cg.time*.006f);
                Quad sh=q;sh.color[0]=sh.color[1]=sh.color[2]=0;
                if(p.shadow==4 || p.shadow==5){
                    for(int n=0;n<4;++n){
                        sh.r=q.r;
                        sh.r.x+=(n==0?-1:n==1?1:0);
                        sh.r.y+=(n==2?-1:n==3?1:0);
                        DrawQuad(sh);
                    }
                }
                if(p.shadow==1 || p.shadow==5 || p.shadow==6){
                    const float offset=p.shadow==1?1.f:2.f;
                    sh.r=q.r;sh.r.x+=viewport.scaleX*offset;sh.r.y+=viewport.scaleY*offset;
                    DrawQuad(sh);
                }
            }
            DrawQuad(q);
        }
        if(p.border==1)CG_DrawRect_FixedBorder(target.x,target.y,target.w,target.h,1,const_cast<float *>(p.borderColor));
    }
    trap_R_SetColor(restore);replaying=false;commandCount=0;
}
bool CaptureQuad(float x,float y,float w,float h,float s,float t,float s2,float t2,int shader,int type,float angle,const float *grad,int gt) {
    if(replaying || activeIndex<0)return false;
    if(!buffering&&!needMeasurements)return false;
    if(EditorSamples() && !IsSamplePass()){Enclose({x,y,w,h});return true;}
    Enclose({x,y,w,h});
    if(!buffering)return false;
    if(commandCount==MaxQuads){Flush();hasBounds=hasHint=false;}
    Quad &q=commands[commandCount++];q.r={x,y,w,h};q.uv[0]=s;q.uv[1]=t;q.uv[2]=s2;q.uv[3]=t2;q.shader=shader;q.type=type;q.angle=angle;q.gradientType=gt;
    q.role=CurrentPaintRole();
    std::memcpy(q.color,currentColor,sizeof(q.color));for(int i=0;i<4;++i)q.gradient[i]=grad?grad[i]:1;
    return true;
}
ComponentScope::ComponentScope(const char *id) {
    if(!initialized)InitializeRuntime();previous_=activeIndex;if(previous_>=0)Flush();
    activeIndex=FindComponent(id);
    if(!std::strcmp(id,"compass") && (cgs.autoMapExpanded || cg.time-cgs.autoMapExpandTime<250))activeIndex=-1;
    hasBounds=hasHint=false;commandCount=0;
    buffering=activeIndex>=0 && Editable(activeIndex) && (Modified(active.items[activeIndex]) || EditorActive());
}
ComponentScope::~ComponentScope(){Flush();activeIndex=previous_;hasBounds=hasHint=false;commandCount=0;buffering=activeIndex>=0 && (Modified(active.items[activeIndex]) || EditorActive());}
Rect MeasureComponent(const char *id,Rect r){SetCaptureHint(id,r);return RecordDraw(id,r);}
void SetCaptureHint(const char *id,Rect r){if(!replaying && FindComponent(id)==activeIndex){hint=r;hasHint=true;}}
int ActiveComponent(){return activeIndex;}
int CustomBarFlags(int original){return activeIndex>=0 && active.items[activeIndex].barFlags>=0 ? active.items[activeIndex].barFlags:original;}
float CustomFeedTime(const char *id,int field,float original){int i=FindComponent(id);if(i<0)return original;const Properties &p=ActiveProfile().items[i];const float v=field==0?p.feedTime:field==1?p.feedStay:p.feedFade;return v>0?v*1000.f:original;}
}
