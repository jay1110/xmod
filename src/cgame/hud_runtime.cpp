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
// Capture the original meter before CG_FilledBar shrinks it by its live value.
// In particular, an empty bar can have no quad to measure at all.
struct BarSample {
    bool valid;
    float low[4], high[4], background[4];
    int flags;
};
static BarSample bar;

static bool needMeasurements=false;
static bool initialized=false, replaying=false;
static Viewport viewport={640,1,1};
static HudScale displayScale={1,1};
HudScale DisplayScale(){return displayScale;}
static Rect bases[2][MaxComponents], sampleBases[2][MaxComponents], displays[MaxComponents];
static bool known[2][MaxComponents], sampleKnown[2][MaxComponents], liveDisplayed[MaxComponents], displayed[MaxComponents], previousDisplayed[MaxComponents];
static int activeIndex=-1, commandCount=0;
// Only scoped HUD content uses the extra type scale. Menus, scoreboard,
// world labels and the editor's controls have independent layout metrics.
float TextFactor(){return activeIndex>=0 ? displayScale.font : 1.f;}
static unsigned revision=1, cachedRevision=0;
static float cachedWidth=0;
static Layout positionedModel;
static Rect bounds, hint;
static bool hasBounds=false, hasHint=false, frameLayout=false, buffering=false;
static float currentColor[4]={1,1,1,1};
static float textBase[3];
static bool hasTextBase=false,inlineColor=false;
struct Quad {
    Rect r; float uv[4], color[4], gradient[4], angle, glyphX, glyphY;
    int shader,type,gradientType;
    PaintRole role;
    bool inlineColor;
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
    VIS(cg_numPopups,10), // Keep the slot in the positional cg_hudLastModes archive.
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
        // Popup visibility belongs to the four channels. The global line
        // count is an independent preference, including zero (all off).
        if(b.cv!=&cg_numPopups)SetMask(active,b,Enabled(b,b.last)?b.mask:0);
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
        if(b.cv==&cg_numPopups)continue;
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
        if(b.cv==&cg_numPopups)continue;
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
        if(b.cv!=&cg_numPopups && on!=Enabled(b,b.last)){
            SetMask(active,b,on?b.mask:0);
            changed=true;
        }
        b.last=value;
    }
    if(!changed)return;
    ++revision;StoreModes();
    if(EditorActive())EditorImportVisibility();
    else if(!BuiltinProfile(active.name)){
        std::string error;
        if(!KeepSession(error))CG_Printf("[skipnotify]HUD: %s\n",error.c_str());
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
    const HudScale scale=HudScale::ForDisplay(height,cg_hudScaleMode.integer,cg_hudScale.integer,cg_hudFontScale.integer);
    if(next.width!=viewport.width || next.scaleX!=viewport.scaleX || next.scaleY!=viewport.scaleY ||
       lastStyle!=cg_uiStyle.integer || displayScale.size!=scale.size || displayScale.font!=scale.font){
        displayScale=scale;
        ++revision;
        std::memset(displayed,0,sizeof(displayed));
        std::memset(known,0,sizeof(known));std::memset(sampleKnown,0,sizeof(sampleKnown));
        lastStyle=cg_uiStyle.integer;
    }
    viewport=next;std::memcpy(previousDisplayed,displayed,sizeof(displayed));std::memset(displayed,0,sizeof(displayed));std::memset(liveDisplayed,0,sizeof(liveDisplayed));
    activeIndex=-1;commandCount=0;hasBounds=hasHint=frameLayout=bar.valid=false;
}
bool LiveComponent(int i){return i>=0&&i<MaxComponents&&liveDisplayed[i];}
// HUD units. Negative x is relative to the right edge, zero centers the item.
struct HudSlot { const char *id,*legacy; Rect rect; };
static const HudSlot *Slot(int index) {
    static const HudSlot slots[]={
        {"popup_2","popupmessages2",{6,270,185,36}},
        {"popup_3","popupmessages3",{6,230,185,36}},
        {"popup_4","popupmessages4",{6,190,185,36}},
        {"icon_feed","iconfeed",{0,351,422,24}},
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
        {"health","healthtext",{-78,388,54,13}},
        {"xp","xptext",{44,465,46,13}},
        {"skills","statsdisplay",{44,386,46,72}},
        {"equipment",nullptr,{-94,380,64,18}},
        {"weapon_icon","weaponicon",{-82,432,60,24}},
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
        {"spectator","spectatorstatus",{0,466,96,13}},
        {"spectator_hint","spectatortext",{6,138,194,36}},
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
        {"artillery_hint",nullptr,{}}, // Font-dependent bounds in InitialRect.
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
        {"spectator_status",nullptr,{0,448,154,14}},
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
    if(!strcmp(s->id,"artillery_hint")){
        const auto box=CG_ArtilleryHintBounds(ActiveProfile().items[i].placement.legacyFrame);
        r={box.x,box.y,box.w,box.h};
        return true;
    }
    r=s->rect;
    if(r.x<0)r.x+=viewport.width;
    else if(!r.x)r.x=(viewport.width-r.w)*.5f;
    if(cg_althud.integer && !strcmp(s->id,"xp"))r={viewport.width-86,402,62,11};
    if(!strcmp(s->id,"skills") && (Options("skills",StyleDefault("skills"))&1))r={44,388,15,72};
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
    if(EditorSamples() && !liveDisplayed[i] && sampleKnown[layout][i]){r=sampleBases[layout][i];return true;}
    return RealBaseRect(i,r);
}
bool DisplayRect(int i,Rect &r) {if(i<0 || i>=MaxComponents || !displayed[i]) return false;r=displays[i];return true;}
void ObserveColor(const float *c) {
    if(replaying)return;
    for(int i=0;i<4;++i)currentColor[i]=c?c[i]:1.f;
    if(!buffering || activeIndex<0)return;
    if(!c){hasTextBase=inlineColor=false;return;}
    // The font renderer sets the base ink once, then switches on ^ codes.
    // Shadow draws temporarily change the renderer color, not the text ink.
    if(CurrentPaintRole()!=PaintRole::Text)return;
    if(!hasTextBase){std::memcpy(textBase,c,sizeof(textBase));hasTextBase=true;}
    inlineColor=c[0]!=textBase[0] || c[1]!=textBase[1] || c[2]!=textBase[2];
}
static void Enclose(Rect r) {
    if(r.w<0){r.x+=r.w;r.w=-r.w;}if(r.h<0){r.y+=r.h;r.h=-r.h;}
    if(r.w<=0 || r.h<=0) return;
    if(!hasBounds){bounds=r;hasBounds=true;return;}
    const float right=max(bounds.x+bounds.w,r.x+r.w), bottom=max(bounds.y+bounds.h,r.y+r.h);
    bounds.x=min(bounds.x,r.x);bounds.y=min(bounds.y,r.y);bounds.w=right-bounds.x;bounds.h=bottom-bounds.y;
}
static bool Modified(const Properties &p) {
    return p.barFlags>=0 || p.barExtras || p.hideWhen || p.gauge.mode || p.stats.order[0] || p.circular || p.positioned || !p.visible || p.scale!=1 || p.secondaryTint || p.tint || p.background!=-1 || p.border!=-1 || p.shadow!=-1 || p.alignment!=0;
}
// Conditions can only suppress an existing draw. Never synthesize live data.
static bool Allowed(const Properties &p){
    // Sample draws are scoped by the editor to the selected or explicitly
    // enabled preview. A hidden selection must remain previewable.
    if(IsSamplePass())return true;
    if(!p.visible)return false;
    if(!p.hideWhen || EditorSamples() || !cg.snap)return true;
    const auto &ps=cg.snap->ps;
    const int state=(ps.pm_flags&PMF_FOLLOW)?2:
        ps.persistant[PERS_TEAM]==TEAM_SPECTATOR?4:
        (ps.pm_flags&PMF_LIMBO)||ps.stats[STAT_HEALTH]<=0?8:1;
    return !(p.hideWhen&state);
}
// 3D scenes bypass CaptureQuad. Keep hit testing in HUD coordinates and
// report the actual canvas rectangle without treating it as a new base.
bool ResolveSceneRect(int index,Rect &rect,float minimum) {
    size_t count;
    const auto *components=Components(count);
    if(index<0 || size_t(index)>=count || !EditorShows(index) ||
       !Allowed(active.items[index]) || !ResolvedRect(index,rect))return false;
    const Rect logical=rect;
    if(EditorActive()){
        const Rect canvas=EditorCanvas();
        const float scale=canvas.w/viewport.width;
        rect={canvas.x+rect.x*scale,canvas.y+rect.y*scale,rect.w*scale,rect.h*scale};
    }
    if(rect.w<minimum || rect.h<minimum || rect.x<0 || rect.y<0 ||
       rect.x+rect.w>viewport.width+.01f || rect.y+rect.h>480.01f)return false;
    displays[index]=logical;
    displayed[index]=true;
    if(!IsSamplePass())liveDisplayed[index]=true;
    RecordDraw(components[index].id,rect);
    return true;
}
static Rect Target(int id,Rect base) {
    const Properties &p=active.items[id];Rect result=base;
    if(!p.positioned){result.w*=p.scale;result.h*=p.scale;return result;}
    size_t count;Components(count);
    if(cachedRevision!=revision || cachedWidth!=viewport.width) {
        Placement positions[MaxComponents];
        for(size_t i=0;i<count;++i){
            positions[i]=active.items[i].positioned?ProfilePlacement(active,int(i)):ScreenPlacement({0,0,1,1},viewport.width);
            if(active.items[i].positioned && positions[i].HasFrame()){
                auto &v=positions[i];
                // Scale within the declared bounds. A sub-unit line must not
                // invalidate the anchor graph for every other HUD element.
                v.offset.w=Com_Clamp(v.minWidth,v.maxWidth,v.offset.w*active.items[i].scale);
                v.offset.h=Com_Clamp(v.minHeight,v.maxHeight,v.offset.h*active.items[i].scale);
            }
        }
        positionedModel.Reset(viewport.width);
        if(!positionedModel.Configure(positions,count))return base;
        cachedRevision=revision;cachedWidth=viewport.width;
    }
    Layout &model=positionedModel;
    // Only the current item's ancestors can affect its coordinates. Respect
    // size limits even for content temporarily wider than its fixed frame.
    for(int i=id;i>=0;i=active.items[i].placement.parent){
        const auto &v=active.items[i];
        const auto &a=v.placement;
        Rect r=base;
        if(i!=id && !BaseRect(i,r) && !InitialRect(i,r))r=a.offset;
        if(a.HasFrame())r=a.offset;
        const float w=Com_Clamp(a.minWidth,a.maxWidth,r.w*v.scale);
        const float h=Com_Clamp(a.minHeight,a.maxHeight,r.h*v.scale);
        model.Measure(i,w,h,Allowed(v)&&(i==id||EditorSamples()||displayed[i]||previousDisplayed[i]));
    }
    if(!model.Resolve(id,result))return base;
    return result;
}
bool ProfileRect(int i,Rect &r){
    size_t count;Components(count);if(i<0||static_cast<size_t>(i)>=count)return false;
    Rect base;if(!BaseRect(i,base)){if(!Editable(i)||!InitialRect(i,base))return false;}
    r=Editable(i)?Target(i,base):base;return true;
}
// Project an entire anchor tree once. Children share the same translation
// and scale as the root, including inherited gaps and collapsed rows.
static float ComponentScale(int i){
    static const int reticle=FindComponent("crosshair");
    return i==reticle?1.f:displayScale.size;
}
static Rect ProjectTarget(int i,Rect r){
    const float s=ComponentScale(i);
    if(s==1.f || r.w<=0 || r.h<=0 || !Editable(i))return r;
    int root=i;
    while(active.items[root].positioned && active.items[root].placement.parent>=0)
        root=active.items[root].placement.parent;
    Rect base=r;
    if(root!=i && !ProfileRect(root,base))return r;
    // A longer message may move the measured centre into a different
    // scaling region. Keep the pivot tied to the saved frame, including
    // for children attached to content-sized parents.
    const Properties &p=active.items[root];
    if(p.positioned && !p.placement.HasFrame()){
        const Placement a=ProfilePlacement(active,root);
        base=ContentReference(base,a.self,a.offset.w*p.scale,a.offset.h*p.scale);
    }else if(!p.positioned){
        const HudSlot *slot=Slot(root);
        if(slot && TimedFeed(slot->id) && strcmp(slot->id,"xp_gain")){
            const bool down=p.newestFirst || (p.style>=0 && (p.style&1024));
            base=ContentReference(base,down?Anchor::TopLeft:Anchor::BottomLeft,
                                  slot->rect.w*p.scale,slot->rect.h*p.scale);
        }
    }
    const Rect dest=displayScale.Project(base,viewport.width);
    Rect out={dest.x+(r.x-base.x)*s,dest.y+(r.y-base.y)*s,r.w*s,r.h*s};
    // Keep an oversized custom frame on the screen without stretching icons.
    const float fit=min(1.f,min(viewport.width/out.w,480.f/out.h));
    out.w*=fit;out.h*=fit;
    out.x=Com_Clamp(0.f,viewport.width-out.w,out.x);
    out.y=Com_Clamp(0.f,480.f-out.h,out.y);
    return out;
}
bool ResolvedRect(int i,Rect &r){
    if(!ProfileRect(i,r))return false;
    r=ProjectTarget(i,r);
    return true;
}
Rect ToProfileRect(int i,Rect r,int parent){
    const float s=ComponentScale(i);
    if(s==1.f)return r;
    Rect base;
    if(parent>=0 && ProfileRect(parent,base)){
        const Rect dest=ProjectTarget(parent,base);
        return {base.x+(r.x-dest.x)/s,base.y+(r.y-dest.y)/s,r.w/s,r.h/s};
    }
    return displayScale.Unproject(r,viewport.width);
}
static void DrawQuad(const Quad &q, bool decoration=false) {
    // Replay the captured role, including synthetic outline/shadow copies.
    // A black glyph is still text and must never be treated as an effect.
    PaintScope paint(decoration ? PaintRole::Shadow : q.role);
    trap_R_SetColor(q.color);
    if(q.type==1)trap_R_DrawRotatedPic(q.r.x,q.r.y,q.r.w,q.r.h,q.uv[0],q.uv[1],q.uv[2],q.uv[3],q.shader,q.angle);
    else if(q.type==2)trap_R_DrawStretchPicGradient(q.r.x,q.r.y,q.r.w,q.r.h,q.uv[0],q.uv[1],q.uv[2],q.uv[3],q.shader,q.gradient,q.gradientType);
    else trap_R_DrawStretchPic(q.r.x,q.r.y,q.r.w,q.r.h,q.uv[0],q.uv[1],q.uv[2],q.uv[3],q.shader);
}
void ObserveBar(float fraction){
    if(activeIndex>=0)fractions[activeIndex]=fraction;
}
// The Legacy border bits live in barExtras: Xmod's original CG_FilledBar
// already uses bit 8 for interpolation instead of bit 7.
enum MeterFlag { Reverse=1, CenterFill=2, Vertical=4, Opaque=8, Track=16,
                 PadY=32, NoPad=64, Blend=256 };
enum MeterExtra { Edge=256, Thin=512, Decor=1024, Symbol=2048, Needle=4096 };
static bool StyledBar(const Properties &p){
    return !p.gauge.mode && (p.barFlags>=0 || p.barExtras || p.circular || p.tint || p.secondaryTint);
}
void ObserveBar(float fraction,Rect rect,const float *start,const float *end,
                const float *background,int flags){
    if(activeIndex<0 || replaying)return;
    size_t count;
    if(Components(count)[activeIndex].kind!=Kind::Bar)return;
    ObserveBar(fraction);
    if(!buffering || !StyledBar(active.items[activeIndex]))return;
    if(!hasHint){hint=rect;hasHint=true;}
    Enclose(viewport.ToPixels(hint));
    bar.valid=true;
    bar.flags=flags;
    const float fallback[]={1,1,1,.25f};
    std::memcpy(bar.low,start,sizeof(bar.low));
    std::memcpy(bar.high,end&&(flags&Blend)?end:start,sizeof(bar.high));
    std::memcpy(bar.background,background?background:fallback,sizeof(bar.background));
}

static int MeterIcon(const char *id){
    if(!strcmp(id,"stamina_bar"))return cgs.media.hudSprintIcon;
    if(!strcmp(id,"breath_bar"))return cgs.media.waterHintShader;
    if(!strcmp(id,"health_bar")||!strcmp(id,"crosshair_bar"))return cgs.media.hudHealthIcon;
    if(!strcmp(id,"charge_bar"))return cgs.media.hudPowerIcon;
    if(!strcmp(id,"cursor_bar"))return cgs.media.usableHintShader;
    return !strcmp(id,"weapon_heat")?cgs.media.cautionHintShader:cgs.media.mg42HintShader;
}

static void DrawMeterSymbol(const char *id,Rect r,int flags,bool circle,float unit,bool legacy,const float *tint){
    if(legacy&&(!strcmp(id,"weapon_heat")||!strcmp(id,"weapon_stability")))return;
    const int icon=legacy&&!strcmp(id,"clip_bar")
        ? (circle?cgs.media.hudClipCircleIcon:cgs.media.skillPics[SK_SIGNALS])
        : MeterIcon(id);
    if(!icon)return;
    const float side=circle&&legacy?r.w*.125f:min(r.w,r.h)*(circle?.125f:1.f);
    const float w=icon==cgs.media.hudPowerIcon?side*.5f:side;
    float x=r.x+(r.w-w)*.5f,y=r.y+(r.h-side)*.5f;
    if(!circle){
        if(flags&Vertical)y=r.y+((flags&Reverse)?r.h+4*unit:-side-4*unit);
        else x=r.x+((flags&Reverse)?r.w+4*unit:-w-4*unit);
    }
    trap_R_SetColor(tint);
    // Keep availability warnings on the original recharge icon.
    if(!tint || (icon==cgs.media.hudPowerIcon && cg.snap && cg.snap->ps.stats[STAT_PLAYER_CLASS]==PC_FIELDOPS)){
        for(int i=commandCount-1;i>=0;--i)
            if(commands[i].shader==icon){trap_R_SetColor(commands[i].color);break;}
    }
    CG_DrawPic(x,y,w,side,icon);
    trap_R_SetColor(nullptr);
}

// These are the firing gates in bg_pmove.cpp, not the amount deducted after
// firing (which can include a separate level-five discount).
static float ChargeThreshold(const playerState_t &ps,const clientInfo_t &ci,int team){
    if(cvars::g_noCharge.ivalue)return 0;
    const int cls=ps.stats[STAT_PLAYER_CLASS];
    const auto duration=[&](int playerClass){
        switch(playerClass){
        case PC_SOLDIER:return cg.soldierChargeTime[team];
        case PC_MEDIC:return cg.medicChargeTime[team];
        case PC_ENGINEER:return cg.engineerChargeTime[team];
        case PC_FIELDOPS:return cg.ltChargeTime[team];
        case PC_COVERTOPS:return cg.covertopsChargeTime[team];
        default:return 0;
        }
    };
    const int full=duration(cls);
    if(full<=0)return 0;
    const auto cost=[&](int owner,float fraction){
        return Com_Clamp(0.f,1.f,duration(owner)*fraction/full);
    };
    const auto has=[&](int w){return COM_BitCheck(ps.weapons,w)!=0;};
    const int w=(ps.pm_flags&PMF_FOLLOW)?ps.weapon:cg.predictedPlayerState.weapon;
    const bool heavy=ci.skill[SK_HEAVY_WEAPONS]>=1;
    const bool engineer=ci.skill[SK_EXPLOSIVES_AND_CONSTRUCTION]>=3;
    const auto forWeapon=[&](int weapon)->float{
        switch(weapon){
        case WP_PANZERFAUST:return cvars::bg_panzerWar.ivalue?0.f:cost(PC_SOLDIER,heavy?.66f:1.f);
        case WP_MORTAR:case WP_MORTAR_SET:return cost(PC_SOLDIER,heavy?.33f:.5f);
        case WP_GPG40:case WP_M7:return cost(PC_ENGINEER,.5f);
        case WP_DYNAMITE:return cost(PC_ENGINEER,engineer?.66f:1.f);
        case WP_LANDMINE:case WP_LANDMINE_BBETTY:case WP_LANDMINE_PGAS:case WP_TRIPMINE:
            return cost(PC_ENGINEER,engineer?.33f:.5f);
        case WP_POISON_GAS:case WP_SATCHEL:case WP_SMOKE_BOMB:
            return cost(PC_COVERTOPS,ci.skill[SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS]>=2?.66f:1.f);
        case WP_AMMO:return cost(PC_FIELDOPS,ci.skill[SK_SIGNALS]>=1?.15f:.25f);
        case WP_MEDKIT:return cost(PC_MEDIC,ci.skill[SK_FIRST_AID]>=2?.15f:.25f);
        case WP_SMOKE_MARKER:case WP_ARTY:return cost(PC_FIELDOPS,ci.skill[SK_SIGNALS]>=2?.66f:1.f);
        case WP_ADRENALINE_SHARE:case WP_MEDIC_ADRENALINE:return 1.f;
        default:return -1;
        }
    };
    const float current=forWeapon(w);
    if(current>=0)return current;
    // When holding a regular weapon, show the class ability as in ETLegacy.
    switch(cls){
    case PC_SOLDIER:
        if(has(WP_PANZERFAUST))return forWeapon(WP_PANZERFAUST);
        if(has(WP_MORTAR)||has(WP_MORTAR_SET))return forWeapon(WP_MORTAR_SET);
        break;
    case PC_MEDIC:if(has(WP_MEDKIT))return forWeapon(WP_MEDKIT);break;
    case PC_FIELDOPS:return forWeapon(WP_ARTY);
    case PC_COVERTOPS:if(has(WP_SATCHEL))return forWeapon(WP_SATCHEL);break;
    case PC_ENGINEER:
        if(w==WP_CARBINE||w==WP_KAR98||has(WP_M7)||has(WP_GPG40))return forWeapon(WP_GPG40);
        break;
    }
    return 0;
}

static float MeterThreshold(const char *id){
    if(!cg.snap)return 0;
    const auto &ps=cg.snap->ps;
    const int team=ps.persistant[PERS_TEAM];
    if((team!=TEAM_AXIS&&team!=TEAM_ALLIES)||ps.clientNum<0||ps.clientNum>=MAX_CLIENTS)return 0;
    const auto &ci=cgs.clientinfo[ps.clientNum];
    if(!strcmp(id,"charge_bar"))return ChargeThreshold(ps,ci,team-TEAM_AXIS);
    if(strcmp(id,"health_bar")||cgs.sv_customClassMaxHP||cgs.gametype==GT_WOLF_DM)return 0;
    // AddMedicTeamBonus includes battle sense in STAT_MAX_HEALTH. Xmod
    // applies the medic multiplier later, when displaying the health meter.
    const int hp=ps.stats[STAT_MAX_HEALTH];
    const int bonus=hp-100-(ci.skill[SK_BATTLE_SENSE]>=3?15:0);
    if(bonus<=0||bonus>25)return 0;
    const float full=ci.cls==PC_MEDIC?hp*1.12f:float(hp);
    return 1.f-bonus/full;
}

static void DrawStyledBar(const Properties &p,Rect box,float f,const char *id){
    const int flags=bar.flags;
    const bool vertical=(flags&Vertical)!=0, reverse=(flags&Reverse)!=0;
    const bool legacy=p.placement.legacyFrame;
    const float unit=(legacy?1.f:p.scale)*(EditorActive()?EditorCanvas().w/viewport.width:1.f);
    int extras=p.barExtras;
    if(p.barFlags<0 && !p.circular &&
       (!strcmp(id,"health_bar")||!strcmp(id,"stamina_bar")||!strcmp(id,"charge_bar")||!strcmp(id,"breath_bar"))){
        extras|=Symbol;
        if(!cg_uiStyle.integer)extras|=Decor;
    }
    const float threshold=(extras&Needle)?MeterThreshold(id):0;
    const bool noPower=threshold>f && !strcmp(id,"charge_bar");
    const bool warn=p.style>0 && (p.style&1) && (!strcmp(id,"health_bar")||!strcmp(id,"clip_bar")||
                    (!strcmp(id,"stamina_bar")&&f<.25f));
    const bool dynamic=warn || (p.style>0 && (p.style&4) && !strcmp(id,"crosshair_bar"));
    const float *high=p.tint&&!dynamic?p.mainColor:bar.high;
    const float *low=p.secondaryTint?p.secondaryColor:bar.low;
    // Preserve the live adrenaline pulse even with explicit profile colours.
    vec4_t boosted;
    if(legacy&&!strcmp(id,"cursor_bar")){
        const float alpha=high[3]*Com_Clamp(0.f,1.f,cg_cursorHintsAlpha.value);
        if(flags&Blend)Vector4Copy(high,boosted);
        else boosted[0]=boosted[1]=boosted[2]=alpha;
        boosted[3]=alpha;
        high=boosted;
    }else if(legacy&&!strcmp(id,"stamina_bar")&&cg.snap&&cg.snap->ps.powerups[PW_ADRENALINE]){
        const bool follow=(cg.snap->ps.pm_flags&PMF_FOLLOW)!=0;
        const int remaining=cg.snap->ps.powerups[PW_ADRENALINE]-cg.time;
        if(follow||remaining>=0){
            const float pulse=follow?sinf(cg.time*.005f):.5f+.5f*sinf(.4f*M_PI*sqrtf(float(remaining)));
            const float *accent=follow?colorWhite:colorMdRed;
            for(int i=0;i<4;i++)boosted[i]=high[i]+(accent[i]-high[i])*pulse;
            high=boosted;
        }
    }else if(legacy&&!strcmp(id,"weapon_heat")&&(flags&Blend)){
        low=p.tint?p.mainColor:bar.low;
        high=p.secondaryTint?p.secondaryColor:bar.high;
    }else if(legacy&&!strcmp(id,"weapon_stability")){
        low=bar.low;
        high=bar.high;
    }
    vec4_t color;
    const auto mix=[&](float t){
        if(!(flags&Blend)||dynamic)t=1;
        for(int i=0;i<4;i++)color[i]=low[i]+(high[i]-low[i])*t;
        if(dynamic&&p.tint)color[3]=p.mainColor[3];
        if(noPower){color[0]=1; color[1]=color[2]=.1f; color[3]=.5f;}
        if(flags&Opaque)color[3]=1;
    };
    f=Com_Clamp(0,1,f);
    if(p.circular&&legacy){
        // Legacy measures thickness in rotated white-shader squares and
        // includes the endpoint, even for an incomplete arc.
        const float tau=2.f*M_PI, steps=p.arc[0];
        const float dot=3.2f*p.arc[3]*unit;
        const float rx=(box.w-dot)*.5f,ry=(box.h-dot)*.5f;
        const float start=.25f*tau+(reverse?p.arc[1]:360.f-p.arc[1])*tau/360.f;
        const float slice=(tau-(360.f-p.arc[2])*tau/360.f)/steps*(vertical?1.f:-1.f);
        for(int i=0;i<=steps*f;++i){
            const float theta=slice*i-start,angle=(theta+.125f*tau)/tau;
            const float x=box.x+rx+rx*cosf(theta),y=box.y+ry+ry*sinf(theta);
            if(flags&Blend)mix(i/steps);
            else for(int k=0;k<4;++k)color[k]=high[k]*f;
            if(extras&Edge){
                trap_R_SetColor(p.borderColor);
                CG_DrawRotatedPic(x+.5f*unit,y+.5f*unit,dot,dot,cgs.media.whiteShader,angle);
            }
            trap_R_SetColor(color);
            CG_DrawRotatedPic(x,y,dot,dot,cgs.media.whiteShader,angle);
        }
        trap_R_SetColor(nullptr);
    }else if(p.circular){
        const int steps=int(p.arc[0]);
        const float dot=min(min(box.w,box.h)*.5f,p.arc[3]*unit);
        const float rx=(box.w-dot)*.5f,ry=(box.h-dot)*.5f;
        const float start=p.arc[1]*(p.barFlags>=0&&reverse?-1.f:1.f);
        const float sweep=p.barFlags<0?p.arc[2]-p.arc[1]:p.arc[2]*(vertical?1.f:-1.f);
        const auto point=[&](float t,float &x,float &y){
            const float a=(start+t*sweep)*.017453293f;
            x=box.x+rx*(1+std::sin(a));y=box.y+ry*(1-std::cos(a));
        };
        for(int i=0;i<steps;i++){
            const float t=float(i)/steps;
            if(t>=f && !(flags&Track))break;
            float x,y;point(t,x,y);mix(t);
            if(extras&(Edge|Thin))CG_FillRect(x+.5f*unit,y+.5f*unit,dot,dot,p.borderColor);
            CG_FillRect(x,y,dot,dot,t<f?color:p.backgroundColor);
        }
        if(threshold>0){
            float x,y;point(threshold,x,y);
            CG_FillRect(x,y,dot,dot,colorWhite);
        }
    }else{
        Rect r=box;
        if(extras&Decor){
            if(vertical){r.y+=r.h*.1f;r.h*=.84f;}
            else {r.x+=r.w*.1f;r.w*=.84f;}
        }
        const bool edge=(extras&(Edge|Thin))!=0&&(!legacy||!(flags&Track));
        const int line=(extras&Thin)?1:2;
        if(flags&Track){
            const float *bg=p.background>=0||p.barFlags>=0?p.backgroundColor:bar.background;
            CG_FillRect(r.x,r.y,r.w,r.h,bg);
        }
        if(edge)CG_DrawRect_FixedBorder(r.x,r.y,r.w,r.h,line,p.borderColor);
        // Keep the fill positive on narrow gauges, even for the 6-unit heat inset.
        float inset=(flags&Track)&&!(flags&NoPad)?2*unit:0;
        const bool yOnly=inset>0&&(flags&PadY);
        const float border=edge?(legacy?line*unit:line/viewport.scaleY):0;
        float px=min(r.w*.4f,max(border,yOnly?0.f:inset));
        float py=min(r.h*.4f,max(border,yOnly?3*inset:inset));
        r={r.x+px,r.y+py,r.w-2*px,r.h-2*py};
        const bool centered=!reverse&&(flags&CenterFill);
        const float offset=reverse?1-f:centered?(1-f)*.5f:0;
        mix(f);
        if(f>0){
            if(vertical)CG_FillRect(r.x,r.y+r.h*offset,r.w,r.h*f,color);
            else CG_FillRect(r.x+r.w*offset,r.y,r.w*f,r.h,color);
        }
        if(threshold>0){
            const float width=min(min(r.w,r.h),unit);
            const auto mark=[&](float t){
                if(vertical)CG_FillRect(r.x,r.y+(r.h-width)*t,r.w,width,colorWhite);
                else CG_FillRect(r.x+(r.w-width)*t,r.y,width,r.h,colorWhite);
            };
            if(centered&&!legacy){mark(.5f-.5f*threshold);mark(.5f+.5f*threshold);}
            else mark(reverse?1-threshold:threshold);
        }
        if(extras&Decor){
            trap_R_SetColor(nullptr);
            if(vertical)CG_DrawPic(box.x,box.y,box.w,box.h,cgs.media.hudSprintBar);
            else if(legacy&&cgs.media.hudSprintBarHorizontal)
                CG_DrawPic(box.x,box.y,box.w,box.h,cgs.media.hudSprintBarHorizontal);
            else {
                // ET's rotated-pic syscall forces a square. Use slim rails
                // and end caps within the requested horizontal footprint.
                const float cap=min(box.w*.06f,box.h*.5f);
                const float rim=min(unit,box.h*.25f);
                CG_FillRect(box.x,box.y,box.w,rim,p.borderColor);
                CG_FillRect(box.x,box.y+box.h-rim,box.w,rim,p.borderColor);
                CG_FillRect(box.x,box.y,cap,box.h,p.borderColor);
                CG_FillRect(box.x+box.w-cap,box.y,cap,box.h,p.borderColor);
            }
        }
    }
    if(extras&Symbol)DrawMeterSymbol(id,box,flags,p.circular,unit,legacy,p.circular&&legacy?color:nullptr);
}
// Render directly in the resolved box. The original component supplies the live fraction.
static Rect DrawGauge(const Properties &p,Rect r,float fraction,const char *id){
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
    return r;
}
// Measure only glyphs. A fixed background often covers the entire component
// even when the line itself is short. Keep the original shadow with its row.
struct TextRow { int first; float left,right,top,bottom; };
static int TextRows(TextRow (&rows)[32]){
    int n=0;
    for(int i=0;i<commandCount;++i){
        if(commands[i].role!=PaintRole::Text)continue;
        const auto r=viewport.FromPixels(commands[i].r);
        if(r.w<=0 || r.h<=0)continue;
        if(!n || r.y>=rows[n-1].bottom || r.y+r.h<=rows[n-1].top){
            if(n==32)return 0;
            const int first=i>0&&commands[i-1].role==PaintRole::Shadow?i-1:i;
            rows[n++]={first,r.x,r.x+r.w,r.y,r.y+r.h};
        }else{
            auto &row=rows[n-1];
            row.left=min(row.left,r.x);row.right=max(row.right,r.x+r.w);
            row.top=min(row.top,r.y);row.bottom=max(row.bottom,r.y+r.h);
        }
    }
    return n;
}
// Secondary ink refers to a particular part of a widget. It must not replace
// every non-gray RGB value (names, teams, warning graphs, health and icons).
struct InkRules {
    bool crosshair,fireteam,roster,popup,keepIcons,health,warning,stats;
    int crossFlags;
    explicit InkRules(const Descriptor &d,const Properties &p){
        const auto is=[&](const char *id){return !strcmp(d.id,id);};
        const int flags=p.style<0?0:p.style;
        crosshair=is("crosshair");
        crossFlags=crosshair&&p.style<0?StyleDefault(d.id):flags;
        fireteam=is("fireteam");
        roster=fireteam||is("sc_axis")||is("sc_allies");
        popup=(flags&512)&&(is("killfeed")||!strncmp(d.id,"popup_",6));
        keepIcons=roster||d.kind==Kind::Feed||is("lagometer")||is("compass")||
                  is("skills")||is("follow")||is("crosshair_name")||is("player_stats");
        health=(flags&1)&&is("health");
        warning=((flags&1)&&is("ammo"))||is("no_shoot")||is("lagometer")||is("xp")||
                (is("weapon_icon")&&((flags&1)||(p.style<0&&cg_drawWeaponIconFlash.integer)))||
                ((flags&2)&&is("reinforcement"));
        stats=is("round_stats");
    }
    void Apply(Quad &q,const Properties &p,bool header)const{
        if(!p.tint&&!p.secondaryTint)return;
        const bool text=q.role==PaintRole::Text;
        const float *paint=p.tint?p.mainColor:nullptr;
        bool preserve=q.inlineColor||health||(popup&&text);
        const bool colored=q.color[0]!=q.color[1]||q.color[1]!=q.color[2];
        if(crosshair){
            // Either layer may be hidden. Its shader, not its draw order or
            // previous RGB, identifies the alternate crosshair.
            const bool alt=cg_drawCrosshair.integer>=0 && q.shader &&
                q.shader==cg.crosshairShaderAlt[cg_drawCrosshair.integer%NUM_CROSSHAIRS];
            if(alt)paint=p.secondaryTint?p.secondaryColor:nullptr;
            preserve=(crossFlags&(alt?8:4))!=0;
        }else if(header){
            if(p.secondaryTint)std::memcpy(q.color,p.secondaryColor,sizeof(q.color));
            return;
        }else if(!text&&keepIcons){
            return;
        }else if(roster||warning){
            // Xmod's normal Modern labels are slightly blue. Ignore this
            // small variation while preserving saturated status colors.
            const float lo=min(q.color[0],min(q.color[1],q.color[2]));
            const float hi=max(q.color[0],max(q.color[1],q.color[2]));
            if(hi-lo>.08f)preserve=true;
        }else if(stats&&colored){
            paint=p.secondaryTint?p.secondaryColor:nullptr;
        }
        if(!paint)return;
        if(!preserve)std::memcpy(q.color,paint,sizeof(float)*3);
        q.color[3]*=paint[3];
    }
};
// Legacy allocates the class and rank squares *inside* the health bar.
static Rect DrawCrosshairIcons(const Properties &p,Rect r){
    if(!p.placement.legacyFrame||p.circular||p.gauge.mode||!cg.snap||cg.crosshairDynamiteEntity||
       cg.crosshairClientNum<0||cg.crosshairClientNum>=MAX_CLIENTS||
       (cg.snap->ps.stats[STAT_HEALTH]<=0&&!(cg.snap->ps.pm_flags&PMF_FOLLOW)))return r;
    const auto &ci=cgs.clientinfo[cg.crosshairClientNum];
    if(!ci.infoValid||ci.team!=cgs.clientinfo[cg.snap->ps.clientNum].team)return r;
    const int flags=p.style<0?7:p.style;
    const bool cls=(flags&1)&&ci.cls>=PC_SOLDIER&&ci.cls<NUM_PLAYER_CLASSES;
    const bool rank=(flags&2)&&ci.rank>0&&ci.rank<NUM_EXPERIENCE_LEVELS;
    const float size=min(r.h,r.w/(1+cls+rank)), y=r.y+(r.h-size)*.5f;
    if(size<1)return r;
    trap_R_SetColor(NULL);
    if(cls){
        CG_DrawPic(r.x,y,size,size,cgs.media.skillPics[BG_ClassSkillForClass(ci.cls)]);
        r.x+=size;r.w-=size;
    }
    if(rank){
        r.w-=size;
        CG_DrawPic(r.x+r.w,y,size,size,rankicons[ci.rank][0].shader);
    }
    return r;
}

// Decorations sit outside the measured content. They never feed back into its anchor.
static void Flush() {
    if(activeIndex<0 || !hasBounds){commandCount=0;return;}
    const int id=activeIndex;const Rect base=hasHint?hint:viewport.FromPixels(bounds);
    if(base.w<1 || base.h<1){commandCount=0;return;}
    const int layout=cg_althud.integer?1:0;
    if(IsSamplePass()){sampleBases[layout][id]=base;sampleKnown[layout][id]=true;}
    else{bases[layout][id]=base;known[layout][id]=true;liveDisplayed[id]=true;}
    const Properties &p=active.items[id];Rect target=Editable(id)?ProjectTarget(id,Target(id,base)):base;
    displays[id]=target;displayed[id]=Allowed(p);
    size_t count;const Descriptor *d=Components(count);
    if(EditorActive()){
        const Rect canvas=EditorCanvas();const float s=canvas.w/viewport.width;
        target={canvas.x+target.x*s,canvas.y+target.y*s,target.w*s,target.h*s};
    }
    RecordDraw(d[id].id,target);

    if(!buffering){commandCount=0;return;}
    float restore[4];std::memcpy(restore,currentColor,sizeof(restore));replaying=true;
    if(displayed[id]&&EditorShows(id)) {
        // On 4:3 the inherited lower centre frames extend into both caster
        // rosters. Fit the content between the cards, keeping the original
        // anchors, editor hit area and user-defined profiles untouched.
        if(frameLayout && (!strcmp(d[id].id,"chat") || !strcmp(d[id].id,"player_stats")) &&
           !Q_stricmp(active.name,"Xmod_Shoutcaster") && cgs.clientinfo[cg.clientNum].shoutcaster){
            Rect team;
            const int slot=FindComponent("sc_axis");
            if(ResolvedRect(slot,team) && active.items[slot].visible){
                const float safe=viewport.width-2.f*(team.x+team.w+2.f);
                const float width=safe*(EditorActive()?EditorCanvas().w/viewport.width:1.f);
                if(width>1 && width<target.w){
                    const float height=target.h*width/target.w;
                    target.x+=(target.w-width)*.5f;
                    target.y+=target.h-height;
                    target.w=width;
                    target.h=height;
                }
            }
        }
        const bool fixed=p.positioned && p.placement.HasFrame();
        const bool fitContent=fixed && p.placement.widthMode==WidthMode::Content;
        const float canvasScale=EditorActive()?EditorCanvas().w/viewport.width:1.f;
        const float fit=min(target.w/base.w,target.h/base.h);
        const bool textBox=fixed && (d[id].kind==Kind::Text || fitContent);
        // A fixed text frame controls alignment and clipping, not glyph aspect.
        // CENTER2 centers the entire multiline block and retains its row offsets.
        const float scale=textBox&&!frameLayout?min(fit,p.scale*canvasScale*ComponentScale(id)):fit;
        const float align=p.alignment==1||p.alignment==3?.5f:p.alignment==2?1.f:0.f;
        const float dx=(target.w-base.w*scale)*align;
        const float dy=textBox?(target.h-base.h*scale)*.5f:0;
        TextRow lines[32];
        const int rows=!frameLayout&&d[id].kind==Kind::Text&&p.alignment?TextRows(lines):0;
        int row=0;
        float widest=0;
        for(int i=0;i<rows;++i)widest=max(widest,lines[i].right-lines[i].left);
        Rect paint=target;
        if(fitContent){
            const float padding=min(8.f*canvasScale,base.h*scale*.5f);
            const Rect ink=frameLayout?viewport.FromPixels(bounds):base;
            paint.w=min(target.w,ink.w*scale+padding);
            paint.h=min(target.h,ink.h*scale+padding);
            paint.x+=(target.w-paint.w)*align;
            paint.y+=(target.h-paint.h)*.5f;
        }
        const char *name=d[id].id;
        // Rosters paint their own rows. A full-size backdrop would fill
        // unoccupied rows, and generic tinting would erase status colours.
        const bool caster=frameLayout && p.placement.legacyFrame &&
            (!strncmp(name,"sc_",3) || !strcmp(name,"player_stats"));
        const bool fireteam=frameLayout && p.placement.legacyFrame && !strcmp(name,"fireteam");
        const bool cards=fireteam || (caster && !strstr(name,"_name"));
        const bool xpGain=p.placement.legacyFrame && !strcmp(name,"xp_gain");
        vec4_t bgColor,edgeColor;
        Vector4Copy(p.backgroundColor,bgColor);
        Vector4Copy(p.borderColor,edgeColor);
        if(frameLayout && p.placement.legacyFrame && !strcmp(name,"pickup_feed") && commandCount){
            const float alpha=p.tint?p.mainColor[3]:1.f;
            const float fade=alpha>0?Com_Clamp(0.f,1.f,commands[0].color[3]/alpha):0;
            bgColor[3]*=fade;
            edgeColor[3]*=fade;
        }
        if(!cards && !p.gauge.mode && p.background==1){
            if(caster && cgDC.Assets.gradientBar){
                trap_R_SetColor(p.backgroundColor);
                CG_DrawPic(paint.x,paint.y,paint.w,paint.h,cgDC.Assets.gradientBar);
                trap_R_SetColor(NULL);
            }else CG_FillRect(paint.x,paint.y,paint.w,paint.h,bgColor);
        }
        const InkRules ink(d[id],p);
        Rect track=target;
        if(p.gauge.mode)track=DrawGauge(p,target,fractions[id],d[id].id);
        else if(bar.valid){
            if(!strcmp(name,"crosshair_bar"))track=DrawCrosshairIcons(p,target);
            DrawStyledBar(p,track,fractions[id],name);
        }
        else for(int i=0;i<commandCount;++i) {
            Quad q=commands[i];Rect v=viewport.FromPixels(q.r);
            const bool solid=q.shader==cgs.media.whiteShader;
            // Vote prompts have one rectangle per line. A text tint must never
            // recolor those smaller backgrounds along with the glyphs.
            const bool background=solid && d[id].kind!=Kind::Bar &&
                ((!strcmp(name,"vote")&&v.h>2.1f)||(v.w>=base.w*.95f&&v.h>=base.h*.85f));
            const bool border=solid && d[id].kind!=Kind::Bar && ((v.w>=base.w*.9f && v.h<=2.1f)||(v.h>=base.h*.9f && v.w<=2.1f));
            const bool header=ink.fireteam && !(p.style>0&&(p.style&2)) && solid &&
                              v.w>=base.w*.9f && v.y<=base.y+3.f && v.h>2.1f;
            if(!cards && ((background && p.background>=0)||(border && p.border>=0)))continue;
            const bool text=q.role==PaintRole::Text;
            const bool shadow=q.role==PaintRole::Shadow;
            if(shadow && p.shadow>=0)continue;
            if(fixed&&(d[id].kind==Kind::Bar || (textBox&&(background||border)))){
                const float sx=target.w/base.w,sy=target.h/base.h;
                v={target.x+(v.x-base.x)*sx,target.y+(v.y-base.y)*sy,v.w*sx,v.h*sy};
            }else{
                float x=target.x+dx+(v.x-base.x)*scale;
                if(rows&&(text||shadow)){
                    while(row+1<rows && lines[row+1].first<=i)++row;
                    const auto &line=lines[row];
                    const float w=p.alignment==3?widest:line.right-line.left;
                    x=target.x+(target.w-w*scale)*align+(v.x-line.left)*scale;
                }
                v={x,target.y+dy+(v.y-base.y)*scale,v.w*scale,v.h*scale};
            }
            q.r=viewport.ToPixels(v);
            if(!caster&&!fireteam&&!xpGain&&!shadow&&!background&&!border)ink.Apply(q,p,header);
            if(text && !solid && p.shadow>0 && p.placement.legacyFrame && q.glyphX>0){
                // In Legacy the offset is a fraction of the scaled glyph,
                // and an outline is a second pass in the glyph's own colour.
                const float ox=3.5f*q.glyphX*scale*viewport.scaleX;
                const float oy=3.5f*q.glyphY*scale*viewport.scaleY;
                if(p.shadow==2)q.color[3]=fabsf(sinf(float(cg.time/200)));
                if(p.shadow==3)q.color[3]=fabsf(sinf(cg.time/75.f));
                if(p.shadow==1||p.shadow==5||p.shadow==6){
                    const float n=p.shadow==1?1.f:2.f;
                    Quad sh=q;
                    sh.color[0]=sh.color[1]=sh.color[2]=0;
                    sh.r.x+=ox*n;sh.r.y+=oy*n;
                    DrawQuad(sh,true);
                }
                DrawQuad(q);
                if(p.shadow==4||p.shadow==5){
                    q.r.x-=ox;q.r.y-=oy;
                    DrawQuad(q,true);
                }
                continue;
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
                        DrawQuad(sh,true);
                    }
                }
                if(p.shadow==1 || p.shadow==5 || p.shadow==6){
                    const float offset=p.shadow==1?1.f:2.f;
                    sh.r=q.r;sh.r.x+=viewport.scaleX*offset*scale;sh.r.y+=viewport.scaleY*offset*scale;
                    DrawQuad(sh,true);
                }
            }
            DrawQuad(q);
        }
        if(p.barExtras && !bar.valid){
            const auto &r=track;
            const int mode=p.gauge.mode;
            const bool vertical=mode ? mode==1||mode==3 : p.barFlags<0 ? r.h>r.w : (p.barFlags&4)!=0;
            const float size=min(r.w,r.h);
            const float threshold=(p.barExtras&Needle)?MeterThreshold(name):0;
            vec4_t ink={1,1,1,.85f};
            if(p.barExtras&256)CG_DrawRect_FixedBorder(r.x,r.y,r.w,r.h,(p.barExtras&512)?1:2,const_cast<float *>(p.borderColor));
            if(p.barExtras&1024)for(int j=1;j<5;++j){
                if(vertical)CG_FillRect(r.x,r.y+j*r.h/5,r.w*.33f,1,ink);
                else CG_FillRect(r.x+j*r.w/5,r.y,1,r.h*.33f,ink);
            }
            if((p.barExtras&2048)&&!(mode&&p.gauge.icon)){
                const int icon=MeterIcon(name);
                CG_DrawPic(r.x,r.y,size,size,icon);
            }
            if(threshold>0){
                if(mode>=5 || (!mode&&p.circular)){
                    const float a=(p.arc[1]+(mode==6?-1:1)*(p.arc[2]-p.arc[1])*threshold)*.017453293f;
                    const float dot=min(size*.5f,p.arc[3]*p.scale*(EditorActive()?EditorCanvas().w/viewport.width:1.f));
                    for(int n=0;n<6;++n){
                        const float radius=(size-dot)*(.5f-.04f*n);
                        CG_FillRect(r.x+r.w*.5f+radius*std::sin(a)-.75f,r.y+r.h*.5f-radius*std::cos(a)-.75f,1.5f,1.5f,ink);
                    }
                }else{
                    const bool reverse=mode ? mode==1||mode==4 : p.barFlags<0 ? vertical : (p.barFlags&1)!=0;
                    const bool center=!mode&&p.barFlags>=0&&!reverse&&(p.barFlags&2);
                    const auto needle=[&](float t){
                        if(vertical)CG_FillRect(r.x,r.y+(r.h-1)*t,r.w,1,ink);
                        else CG_FillRect(r.x+(r.w-1)*t,r.y,1,r.h,ink);
                    };
                    if(center){needle(.5f-.5f*threshold);needle(.5f+.5f*threshold);}
                    else needle(reverse?1-threshold:threshold);
                }
            }
        }
        if(!cards && p.border==1)CG_DrawRect_FixedBorder(paint.x,paint.y,paint.w,paint.h,1,edgeColor);
    }
    trap_R_SetColor(restore);replaying=false;commandCount=0;
}
bool CaptureQuad(float x,float y,float w,float h,float s,float t,float s2,float t2,int shader,int type,float angle,const float *grad,int gt) {
    if(replaying || activeIndex<0)return false;
    if(!buffering&&!needMeasurements)return false;

    Enclose({x,y,w,h});
    if(!buffering)return false;
    if(commandCount==MaxQuads){Flush();hasBounds=hasHint=false;}
    Quad &q=commands[commandCount++];q.r={x,y,w,h};q.uv[0]=s;q.uv[1]=t;q.uv[2]=s2;q.uv[3]=t2;q.shader=shader;q.type=type;q.angle=angle;q.gradientType=gt;
    q.role=CurrentPaintRole();
    if(q.role==PaintRole::Text){q.glyphX=PaintGlyphScaleX();q.glyphY=PaintGlyphScaleY();}
    q.inlineColor=q.role==PaintRole::Text&&inlineColor;
    std::memcpy(q.color,currentColor,sizeof(q.color));for(int i=0;i<4;++i)q.gradient[i]=grad?grad[i]:1;
    return true;
}
ComponentScope::ComponentScope(const char *id) {
    if(!initialized)InitializeRuntime();previous_=activeIndex;if(previous_>=0)Flush();
    activeIndex=FindComponent(id);

    hasBounds=hasHint=frameLayout=bar.valid=hasTextBase=inlineColor=false;commandCount=0;
    buffering=activeIndex>=0 && Editable(activeIndex) && (Modified(active.items[activeIndex]) || EditorActive() || ComponentScale(activeIndex)!=1.f);
}
ComponentScope::~ComponentScope(){Flush();activeIndex=previous_;hasBounds=hasHint=frameLayout=bar.valid=hasTextBase=inlineColor=false;commandCount=0;buffering=activeIndex>=0 && Editable(activeIndex) && (Modified(active.items[activeIndex]) || EditorActive() || ComponentScale(activeIndex)!=1.f);}
Rect MeasureComponent(const char *id,Rect r){SetCaptureHint(id,r);return RecordDraw(id,r);}
bool BeginComponentFrame(const char *id,Rect &base){
    const int i=FindComponent(id);
    if(i<0 || i!=activeIndex || replaying)return false;
    const auto &p=active.items[i];
    if(!p.positioned || !p.placement.HasFrame())return false;
    const Rect r=Target(i,p.placement.offset);
    if(r.w<1 || r.h<1)return false;
    base={0,0,r.w,r.h};
    SetCaptureHint(id,base);
    frameLayout=true;
    return true;
}
void SetCaptureHint(const char *id,Rect r){if(!replaying && FindComponent(id)==activeIndex){hint=r;hasHint=true;}}
int ActiveComponent(){return activeIndex;}
int DefaultBarFlags(const char *id,int original){
    if(!strcmp(id,"crosshair_bar"))return Track;
    if(!strcmp(id,"charge_bar"))return Reverse|Vertical|Track;
    if(!strcmp(id,"stamina_bar")||!strcmp(id,"health_bar")||!strcmp(id,"breath_bar"))
        return Reverse|Vertical|Track|NoPad;
    if(!strcmp(id,"clip_bar"))return Track|NoPad;
    if(!strcmp(id,"cursor_bar"))return 0;
    if(!strcmp(id,"weapon_stability"))return CenterFill|Vertical|Blend;
    if(!strcmp(id,"weapon_heat"))return Reverse|Track|Blend|(original>=0?(original&Vertical):0);
    return original;
}
int CustomBarFlags(int original){
    if(activeIndex<0||replaying)return original;
    const auto &p=active.items[activeIndex];
    if(p.barFlags>=0)return p.barFlags;
    if(!StyledBar(p))return original;
    // Modern meters normally bypass CG_FilledBar. Route styled meters through
    // the same adapter in both views without modifying the stock render path.
    size_t count;
    return DefaultBarFlags(Components(count)[activeIndex].id,original);
}
int Options(const char *id,int fallback){
    int i=FindComponent(id);
    int flags=i<0?-1:ActiveProfile().items[i].style;
    return flags<0?fallback:flags;
}
float CustomFeedTime(const char *id,int field,float original){
    const int i=FindComponent(id);
    if(i<0)return original;
    const Properties &p=ActiveProfile().items[i];
    const float v=field==0?p.feedTime:field==1?p.feedStay:p.feedFade;
    // Zero queue delay is intentional in Legacy's popup channels. Chat
    // instead uses the client's chat timer even with all three fields zero.
    const bool timed=p.placement.legacyFrame && (!strcmp(id,"killfeed") ||
        !strncmp(id,"popup_",6) || !strcmp(id,"pickup_feed") || !strcmp(id,"xp_gain"));
    return v>0 || timed?v*1000.f:original;
}
}
