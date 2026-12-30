#include <bgame/impl.h>
#include "hud_editor.h"
#include "hud_render_budget.h"
#include "hud_editor_model.h"
#include "hud_profile.h"
#include <cstring>
#include <cstdlib>
#include <cmath>
void CG_HudPerfProbe();
namespace XmodHud {
static int holdAction=0,holdStart=0;
static Rect holdButton;
static int slider=-1,profileScroll=0,exchangeIndex=0,exchangeVersion=8;
static Rect track;
static std::vector<std::string> profiles;
static int resizeX=0,resizeY=0;
static bool snap=false, microGrid=false,showHelp=false;
static bool solo=false, moved=false;
static int clickNext=-1;
static int outlines=0,grid=0;
static int gridSpacing=4;
static bool fieldEdited=false,selectAll=false,resizing=false,fullPreview=false,dragReleasePending=false;
static bool opened=false,samples=false,samplePass=false,all=true,dragging=false,unsaved=false;
static int keyEvents=0,lastKey=0,mouseEvents=0;
static char previousMouseBypass[16]="0";
static int selected=-1,tab=0,scroll=0,colorTarget=0,modal=0,focus=-1;
static float mouseX=0,mouseY=0,dragX=0,dragY=0;
static Rect dragRect;
static Profile before,dragProfile;
static EditorModel model;
static char profileName[40]="MyHUD",filter[40]="",input[80]="",status[192]="";
struct Widget {Rect rect;int action;char text[80];};
static Widget widgets[160];static int widgetCount=0;
static vec4_t ink={.88f,.91f,.93f,1},muted={.58f,.64f,.68f,1},accent={.95f,.72f,.24f,1};
static vec4_t panel={.04f,.06f,.08f,.96f},button={.11f,.16f,.19f,.96f},line={.24f,.31f,.34f,1};
bool EditorActive(){return opened;}bool EditorSamples(){return opened&&samples;}bool IsSamplePass(){return samplePass;}
static bool original260b=false,consoleOpen=false;
static unsigned consoleClosedAt=0,consoleSlideMs=0;
bool EditorConsolePaused(){return opened&&(consoleOpen||consoleSlideMs!=0);}
bool EditorShows(int i){return !opened||!solo||selected<0||selected==i;}
// The Legacy preview is anchored at the top left. Use the same dimensions
// for the scene, HUD replay, overlays and pointer transforms at every aspect.
Rect EditorCanvas(){
    const float fraction=(fullPreview||EditorConsolePaused())?1.f:.78f;
    return {0,0,CurrentViewport().width*fraction,480.f*fraction};
}
// Sidebar controls are authored on a 204-unit strip. A single conversion for
// painting and hit testing also keeps the right column usable at 4:3.
static bool panelPass=false;
// ET 2.60b drops the tail of a busy frame when the renderer command buffer
// fills. Hundreds of per-letter shadows for panel labels can cost more than
// the entire live preview. Keep the actual HUD and interactive controls intact.
static bool compactPanel=false, denseSamples=false;
bool CompactSample(const char *id){
    return samplePass && denseSamples && FindComponent(id)!=selected;
}
static float panelLeft=0,panelUnit=1,panelShift=0;
static Rect ControlRect(Rect r){
    if(panelPass){
        r.x=panelLeft+r.x*panelUnit;
        r.w*=panelUnit;
        r.y+=panelShift;
    }
    return r;
}
static bool Inside(Rect r,float x,float y){return x>=r.x&&y>=r.y&&x<r.x+r.w&&y<r.y+r.h;}
static void Label(Rect r,const char *s,float scale,vec4_t color,int align=1,bool shadow=true){
    if(!s||!*s||r.w<=0)return;
    if(compactPanel)shadow=false;
    // Use the same style-specific glyphs for preset labels and the live HUD.
    if(model.Current().items[FindComponent("chat")].placement.legacyFrame){
        auto *font=&cgs.media.legacyHudMono;
        const float width=CG_Text_Width_Ext(s,scale,0,font);
        if(width>r.w)scale*=r.w/width;
        const float x=r.x+(r.w-min(width,r.w))*(align==2?1.f:align==1?.5f:0.f);
        const float h=CG_Text_Height_Ext("A",scale,0,font);
        CG_Text_Paint_Ext(x,r.y+(r.h+h)*.5f,scale,scale,color,s,0,0,shadow?ITEM_TEXTSTYLE_SHADOWED:0,font);
        return;
    }
    const float w=CG_HudTextWidth(s,scale);
    if(w>r.w)scale*=r.w/w;
    const float x=r.x+(r.w-min(w,r.w))*(align==2?1.f:align==1?.5f:0.f);
    const float height=CG_Text_Height_Ext("Hg",scale,0,cg_uiStyle.integer?&cgs.media.popupFont:&cgs.media.spectatorFont);
    CG_DrawHudText(x,r.y+max(0.f,(r.h-height)*.5f),s,scale,color,qtrue,false,0,r.w,shadow?qtrue:qfalse);
}
static void Text(float x,float y,const char *s,float scale=.16f,vec4_t color=ink,float width=0){
    if(panelPass){
        Label(ControlRect({x,y,width>0?width:204-x,10}),s,scale+.04f,color,0);
        return;
    }
    if(!samplePass)scale+=.04f;
    char text[256];Q_strncpyz(text,s,sizeof(text));
    if(width>0 && CG_HudTextWidth(text,scale)>width){
        int n=static_cast<int>(std::strlen(text));while(n>0&&CG_HudTextWidth(va("%s...",text),scale)>width)text[--n]=0;
        if(n>0)Q_strcat(text,sizeof(text),"...");else text[0]=0;
    }
    CG_DrawHudText(x,y,text,scale,color,qtrue,false,0,0,qfalse);
}
static void Box(Rect r,const char *text,int action,bool field=false,const float *swatch=nullptr) {
    r=ControlRect(r);
    const bool active=action==20+tab || action==160+colorTarget || action==1000+selected;
    const bool hover=focus==action||Inside(r,mouseX,mouseY);
    const bool dropdown=action==48||action==49;
    vec4_t menu={.43f,.48f,.45f,1},help={.35f,.31f,.39f,1},frame={.2f,.22f,.2f,1};
    CG_FillRect(r.x,r.y,r.w,r.h,dropdown?menu:action==40?help:field?panel:button);
    CG_DrawRect_FixedBorder(r.x,r.y,r.w,r.h,1,hover?accent:field||dropdown?colorBlack:frame);
    const float inset=field?3.f:2.f;
    Label({r.x+inset,r.y,r.w-inset*2-(swatch?13.f:0.f),r.h},text,.19f,active||hover?accent:ink,field?0:1);
    if(swatch){
        // Keep partial alpha and fully transparent colors visible.
        const float x=r.x+r.w-14,y=r.y+(r.h-6)*.5f;
        for(int i=0;i<4;i++)for(int j=0;j<2;j++)
            CG_FillRect(x+3*i,y+3*j,3,3,(i+j)%2?ink:line);
        CG_FillRect(x,y,12,6,swatch);
    }
    if(widgetCount<160){Widget &w=widgets[widgetCount++];w.rect=r;w.action=action;Q_strncpyz(w.text,text,sizeof(w.text));}
}
static void Check(float x,float y,const char *label,int state,int action){
    const Rect r=ControlRect({x,y,96,15});
    const float right=r.x+r.w-3,top=r.y+1;
    Label({r.x,top,r.w-21,12},label,.185f,Inside(r,mouseX,mouseY)?accent:ink,2);
    CG_DrawRect_FixedBorder(right-12,top,12,12,1,colorBlack);
    if(state>0){
        for(int j=0;j<4;++j)CG_FillRect(right-11+j,top+5+j,1.5f,1.5f,colorGreen);
        for(int j=0;j<7;++j)CG_FillRect(right-8+j,top+8-j,1.5f,1.5f,colorGreen);
    }else if(state<0)CG_FillRect(right-9,top+5,6,1.5f,muted);
    if(widgetCount<160)widgets[widgetCount++]={r,action,{}};
}
static int statusTime=0;
static void Note(const char *s){Q_strncpyz(status,s,sizeof(status));statusTime=trap_Milliseconds();}
static void Publish(){SetActiveProfile(model.Current());}
static bool Protected(){return BuiltinProfile(model.Current().name);}
static const char *DisplayName(const char *id){
    switch(BuiltinIndex(id)){
        case 0:return "Classic HUD";
        case 1:return "Xmod HUD";
        case 2:return "Alternate Hud 2";
        case 3:return "Alternate Hud 3";
        case 4:return "Competitor";
        case 5:return "Shoutcaster";
        case 6:return "ETmain";
        case 7:return "Alternate Hud 1";
        case 8:return "Xmod Jay1";
        case 9:return "Apex";
        case 10:return "Relay";
    }
    return id;
}
static void AdoptProfile(){
    before=ActiveProfile();
    model.Begin(before);
    SnapshotVisibility();
    unsaved=false;
    Q_strncpyz(profileName,before.name,sizeof(profileName));
    profiles=EditorProfiles();
    if(dragging)dragProfile=before;
}
static bool CloneCurrent(const char *target=nullptr){
    std::string error;
    if(!CloneProfile(model.Current(),target,error)){Note(error.c_str());return false;}
    AdoptProfile();
    Note(va("Editing %s. The source HUD is unchanged.",profileName));
    CG_Printf("[skipnotify]HUD clone: %s (parent %s)\n",profileName,before.parentName);
    return true;
}
static bool EnsureEditable(){return !Protected()||CloneCurrent();}
void EditorImportVisibility(){
    const Profile source=ActiveProfile();
    if(!EnsureEditable()){Publish();return;}
    Profile next=model.Current();
    for(int i=0;i<MaxComponents;++i){
        next.items[i].visible=source.items[i].visible;
        next.inherit[i]=source.inherit[i];
        if(dragging)dragProfile.items[i].visible=source.items[i].visible;
    }
    model.Replace(next);
    Publish();
}
static bool CommitChange(const Properties &p){
    if(!Editable(selected))return false;
    if(SameProperties(model.Current().items[selected],p))return true;
    Profile candidate=model.Current();
    candidate.items[selected]=p;
    if(!ValidateProfile(candidate)){Note("Invalid value or anchor dependency.");return false;}
    if(!EnsureEditable()||!model.Change(selected,p))return false;
    Publish();Note("Preview updated. Apply for this session or Save to keep it.");
    return true;
}
static void Change(const Properties &p){CommitChange(p);}
// One sorted component order for the picker, Tab and repeated clicks through overlaps.
struct Picker {
    int count=0,order[MaxComponents]={},rank[MaxComponents]={};
    const char *names[MaxComponents]={};
    Picker(){
        size_t n;const Descriptor *d=Components(n);
        for(int i=0;i<int(n);++i){
            if(!Editable(i))continue;
            const char *alias=LegacyName(i);
            names[i]=!strcmp(d[i].id,"killfeed")?"popupmessages1":alias?alias:d[i].id;
            int k=count++;
            while(k>0&&Q_stricmp(names[order[k-1]],names[i])>0){order[k]=order[k-1];--k;}
            order[k]=i;
        }
        for(int i=0;i<count;++i)rank[order[i]]=i;
    }
};
static const Picker &EditorPicker(){
    static const Picker picker;
    return picker;
}
static bool MatchesFilter(const char *s){
    const int n=static_cast<int>(std::strlen(filter));
    for(;*s;++s)if(!Q_stricmpn(s,filter,n))return true;
    return false;
}
// A component may be enabled but currently have no game data (fireteam,
// popups, etc.). Legacy uses its layout frame even when no quad was drawn.
// Paint and pick in the same pass, starting with the current selection so
// dragging keeps it while a stationary click selects the next overlap.
struct CanvasPick {int id=-1,next=-1;Rect rect={};};
static CanvasPick CanvasHit(float x,float y,const Rect *canvas=nullptr){
    CanvasPick hit;
    const auto &picker=EditorPicker();
    const bool pointer=!canvas||(!modal&&!dragging&&!showHelp&&Inside(*canvas,mouseX,mouseY));
    if(!pointer&&!outlines)return hit;
    const float ratio=canvas?canvas->w/CurrentViewport().width:1.f;
    // Check enabled frames against the selection, including inactive event
    // widgets. Overlap can be intentional: flag it, never edit the profile.
    Rect focus={};
    const bool check=canvas && outlines && Editable(selected) && ResolvedRect(selected,focus);
    vec4_t overlap={1.f,.55f,.08f,1.f};
    const int start=Editable(selected)?picker.rank[selected]:0;
    for(int k=0;k<picker.count;++k){
        const int i=picker.order[(start+k)%picker.count];
        const bool enabled=model.Current().items[i].visible;
        if(!EditorShows(i)||(!enabled&&outlines!=2&&i!=selected))continue;
        Rect box;
        if(!ResolvedRect(i,box))continue;
        const bool hover=pointer&&Inside(box,x,y);
        if(canvas&&i!=selected&&(outlines||hover)){
            const bool touches=check && enabled &&
                min(box.x+box.w,focus.x+focus.w)-max(box.x,focus.x)>.5f &&
                min(box.y+box.h,focus.y+focus.h)-max(box.y,focus.y)>.5f;
            const bool outside=box.x<-.01f || box.y<-.01f ||
                box.x+box.w>CurrentViewport().width+.01f || box.y+box.h>480.01f;
            CG_DrawRect_FixedBorder(canvas->x+box.x*ratio-1,canvas->y+box.y*ratio-1,
                                    box.w*ratio+2,box.h*ratio+2,2,
                                    !enabled||outside?colorMdRed:touches?overlap:colorMdGreen);
        }
        if(!hover)continue;
        if(hit.id<0){hit.id=i;hit.rect=box;}
        else if(hit.id==selected&&hit.next<0)hit.next=i;
        if(!canvas&&(hit.id!=selected||hit.next>=0))break;
    }
    return hit;
}
// Use the same grab area for the highlight and the start of a drag.
// Coordinates here are in HUD units, even on a scaled editor canvas.
static bool ResizeAt(Rect r,float x,float y,float ratio,int &sx,int &sy){
    sx=sy=0;
    const float grab=4.f/ratio;
    if(x<r.x-grab||x>r.x+r.w+grab||y<r.y-grab||y>r.y+r.h+grab)return false;
    const float ex=min(grab,r.w*.25f),ey=min(grab,r.h*.25f);
    sx=x<=r.x+ex?-1:x>=r.x+r.w-ex?1:0;
    sy=y<=r.y+ey?-1:y>=r.y+r.h-ey?1:0;
    return sx!=0||sy!=0;
}
static bool GridActive(){return snap&&(grid||microGrid);}
static float GridStep(float side){return side/(gridSpacing*gridSpacing);}
static float SnapValue(float value,float step){return std::floor(value/step+.5f)*step;}
static bool ResizeModifier(){
#ifdef __APPLE__
    return trap_Key_IsDown(K_COMMAND)!=0;
#else
    return trap_Key_IsDown(K_ALT)!=0;
#endif
}
static Rect SelectionRect(){Rect r;if(ResolvedRect(selected,r)||BaseRect(selected,r))return r;return {};}
static bool PopupList(const char *id);
static Properties Positioned(Properties p,Rect r,bool automatic=true){
    const float width=CurrentViewport().width;
    auto &a=p.placement;
    Rect parent={0,0,width,480},visible;
    if(a.parent>=0 && !ProfileRect(a.parent,parent))return p;
    r=ToProfileRect(selected,r,a.parent);
    // Keep an explicitly selected parent/stack. Free dragging snaps the
    // anchor pair to the nearest screen points, never to another component.
    AnchorPlacement(a,r,parent,width,automatic && a.parent<0,
                    a.parent<0 || DisplayRect(a.parent,visible));
    if(automatic && a.parent<0 && !a.HasFrame()){
        size_t count;
        const Descriptor *d=Components(count);
        if(selected>=0 && size_t(selected)<count && PopupList(d[selected].id)){
            // New content grows away from the first line. A nearest-centre
            // self anchor would otherwise move a left-aligned feed on update.
            const bool down=p.newestFirst || (p.style>=0 && (p.style&1024));
            a.self=down?Anchor::TopLeft:Anchor::BottomLeft;
            AnchorPlacement(a,r,parent,width,false);
        }
    }
    p.positioned=true;
    a.offset.w=Com_Clamp(a.minWidth,a.maxWidth,r.w/p.scale);
    a.offset.h=Com_Clamp(a.minHeight,a.maxHeight,r.h/p.scale);
    return p;
}
static std::vector<int> selection;
static bool locks[MaxComponents],edges;
static Properties copiedStyle;
static int copiedId=-1,resetField;
static const char *resetNames[]={"Scale","Text","Style","Colors","Background","Border","Alignment","Filters","Layout","Bar","Statistics","Messages","Symbols","Compass"};
static void Action(int id);
static void FinishDrag(){
    if(!dragging)return;
    const bool changed=slider>=0||moved;
    dragging=false;slider=-1;dragReleasePending=false;
    if(changed){model.Replace(ActiveProfile());Publish();}
    else if(clickNext>=0)Action(1000+clickNext);
    clickNext=-1;
}
// ET 2.60b draws the console last in a shared 256 KiB command buffer.
// Suspend the editor layers before sizing the scene. Keep the edit session
// and the samples flag intact, including the suppression of live feeds.
void EditorBeginFrame(){
    if(!opened||!original260b)return;
    if(trap_Key_GetCatcher()&KEYCATCH_CONSOLE){
        if(!consoleOpen){
            holdAction=0;
            clickNext=-1;
            FinishDrag();
            consoleOpen=true;
            consoleSlideMs=0;
        }
        return;
    }
    if(consoleOpen){
        // The catcher clears at the start of the half-screen slide.
        char value[32]={};
        trap_Cvar_VariableStringBuffer("scr_conspeed",value,sizeof(value));
        const float speed=static_cast<float>(std::atof(value));
        consoleSlideMs=static_cast<unsigned>(std::ceil(500.f/(speed>0.f?max(.1f,speed):3.f)));
        consoleClosedAt=static_cast<unsigned>(trap_Milliseconds());
        consoleOpen=false;
    }else if(consoleSlideMs&&static_cast<unsigned>(trap_Milliseconds())-consoleClosedAt>=consoleSlideMs){
        consoleSlideMs=0;
    }
}
static void FinishClose(bool restore){if(restore){RestoreVisibility();SetActiveProfile(before);}opened=false;holdAction=0;dragging=false;slider=-1;dragReleasePending=false;showHelp=false;focus=-1;modal=0;CG_EventHandling(CGAME_EVENT_NONE,qtrue);trap_Cvar_Set("cl_bypassMouseInput",previousMouseBypass);}
void EditorClose(bool restore){if(opened)FinishClose(restore);}
void EditorInterrupted(){if(opened){RestoreVisibility();SetActiveProfile(before);opened=false;holdAction=0;dragging=false;slider=-1;dragReleasePending=false;showHelp=false;focus=-1;modal=0;trap_Cvar_Set("cl_bypassMouseInput",previousMouseBypass);}}
void EditorToggle() {
    if(opened){holdAction=0;FinishDrag();if(model.Dirty()||unsaved)modal=1;else FinishClose(false);return;}
    if(!cg.snap||cg.snap->ps.pm_type==PM_INTERMISSION||cg.editingSpeakers){CG_Printf("[skipnotify]HUD editor is available during a game or demo.\n");return;}
    char engine[128];
    trap_Cvar_VariableStringBuffer("etVersion",engine,sizeof(engine));
    compactPanel=Q_stricmpn(engine,"ET Legacy",9)!=0;
    // Legacy also advertises a 2.60b-compatible "version".
    if(!engine[0])trap_Cvar_VariableStringBuffer("version",engine,sizeof(engine));
    original260b=!Q_stricmpn(engine,"ET 2.60b",8)&&(engine[8]==' '||engine[8]=='\0');
    consoleOpen=false;
    consoleSlideMs=0;
    trap_Cvar_VariableStringBuffer("cl_bypassMouseInput",previousMouseBypass,sizeof(previousMouseBypass));
    trap_SendConsoleCommand("-attack\n-attack2\n-forward\n-back\n-moveleft\n-moveright\n-moveup\n-movedown\n-left\n-right\n-sprint\n");
    CG_EventHandling(CGAME_EVENT_NONE,qtrue);SyncVisibility(true);SnapshotVisibility();before=ActiveProfile();model.Begin(before);selection.clear();std::memset(locks,0,sizeof(locks));opened=true;solo=false;unsaved=false;samples=false;fullPreview=false;samplePass=false;dragging=false;slider=-1;dragReleasePending=false;showHelp=false;focus=-1;modal=0;
    if(SafeProfileName(before.name))Q_strncpyz(profileName,before.name,sizeof(profileName));else Q_strncpyz(profileName,"MyHUD",sizeof(profileName));
    CG_ScoresUp_f();cgs.autoMapExpanded=qfalse;cgs.autoMapExpandTime=0;CG_EventHandling(CGAME_EVENT_HUDEDITOR,qfalse);
    cgs.cursorX=static_cast<int>(CurrentViewport().width*.5f);cgs.cursorY=240;mouseX=cgs.cursorX;mouseY=cgs.cursorY;Note(cg.demoPlayback?"Demo: Escape ends playback. Use Save or X before leaving.":"");
}
static float *Colors(Properties &p){return colorTarget==3?p.secondaryColor:colorTarget==1?p.backgroundColor:colorTarget==2?p.borderColor:p.mainColor;}
static void SetChannel(Properties &p,int channel,float value){
    Colors(p)[channel]=value;
    if(colorTarget==0)p.tint=true;
    if(colorTarget==1&&p.background<0)p.background=1;
    if(colorTarget==2&&p.border<0)p.border=1;
    if(colorTarget==3)p.secondaryTint=true;
}
static void Slider(Rect r,int id,float fraction){
    r=ControlRect(r);
    if(id>=0&&id<4){
        vec4_t channel={0,0,0,1};
        if(id==3)channel[0]=channel[1]=channel[2]=1;
        else channel[id]=1;
        CG_FillRect(r.x,r.y+1,r.w,12,muted);
        CG_FillRect(r.x+1,r.y+2,r.w-2,10,line);
        CG_FillRect(r.x+1,r.y+2,(r.w-2)*fraction,10,channel);
    }else{
    CG_FillRect(r.x,r.y+6,r.w,3,line);
    CG_FillRect(r.x,r.y+6,r.w*fraction,3,accent);
    }
    if(id>=4)CG_FillRect(r.x+fraction*(r.w-4),r.y+1,4,13,ink);
    if(widgetCount<160)widgets[widgetCount++]={r,200+id,{}};
}
static void Slide(){
    float f=Com_Clamp(0,1,(mouseX-track.x)/track.w);
    Profile next=dragProfile;
    Properties &p=next.items[selected];
    if(slider<4)SetChannel(p,slider,f);
    else if(slider==4){
        p.placement=ProfilePlacement(model.Current(),selected);
        p.scale=.25f+3.75f*f;
    }
    else if(slider==5)p.feedTime=f*30;
    else if(slider==6)p.feedStay=f*30;
    else if(slider==7)p.feedFade=f*30;
    else if(slider==8)p.arc[0]=std::floor(3+253*f+.5f);
    else if(slider==11)p.arc[3]=1+31*f;
    else p.arc[slider-8]=360*f;
    if(!ValidateProfile(next)||SameProperties(model.Current().items[selected],p)){
        Publish();return;
    }
    if(!EnsureEditable()){dragging=false;slider=-1;return;}
    Profile edited=dragProfile;
    edited.items[selected]=p;
    SetActiveProfile(edited);
}
static void ArcFields(float x,float top,float spacing,const Properties &p){
    const char *names[]={"Points","Start","End","Width"};
    const float fractions[]={(p.arc[0]-3)/253,p.arc[1]/360,p.arc[2]/360,(p.arc[3]-1)/31};
    for(int i=0;i<4;i++){
        const float y=top+spacing*i;
        Text(x,y+2,names[i],.14f,ink,43);
        Box({x+44,y,48,15},focus==144+i?input:va(i?"%.1f":"%.0f",p.arc[i]),144+i,true);
        Slider({x+98,y,96,15},8+i,fractions[i]);
    }
}
static void Field(float x,float y,const char *label,int id,float value,float width=90) {
    Text(x,y+3,label,.15f,muted,80);Box({x+84,y,width,17},focus==id?input:va("%.2f",value),id,true);
}
static void BeginInput(int id) {
    if(id!=150 && id!=151 && !Editable(selected))return;
    focus=id;fieldEdited=false;selectAll=true;if(id==150){Q_strncpyz(input,profileName,sizeof(input));return;}if(id==151){Q_strncpyz(input,filter,sizeof(input));return;}
    const Properties &p=model.Current().items[selected];Rect r=SelectionRect();float v=0;
    if(id>=320 && id<325){Q_strncpyz(input,p.stats.labels[id-320],sizeof(input));return;}
    switch(id){case 100:v=r.x;break;case 101:v=r.y;break;case 102:v=r.w;break;case 103:v=r.h;break;case 104:v=p.scale;break;case 105:v=p.placement.gap;break;
    case 140:v=p.feedTime;break;case 141:v=p.feedStay;break;case 142:v=p.feedFade;break;
    default:
        if(id>=130&&id<=133){Properties c=p;v=Colors(c)[id-130]*255;}
        else if(id>=144&&id<=147)v=p.arc[id-144];
        break;}
    Com_sprintf(input,sizeof(input),"%.2f",v);
}
static bool CommitInput() {
    if(focus<0)return true;const int field=focus;
    if(field==150){if(!SafeProfileName(input)){Note("Profile name: 1-32 letters, digits, _ or -; Default is protected.");return false;}Q_strncpyz(profileName,input,sizeof(profileName));focus=-1;return true;}
    if(field==151){Q_strncpyz(filter,input,sizeof(filter));scroll=0;focus=-1;return true;}
    if(field>=320 && field<325){
        Properties p=model.Current().items[selected];
        if(strlen(input)>12 || strchr(input,'^')){Note("Use up to 12 printable ASCII characters without ^.");return false;}
        Q_strncpyz(p.stats.labels[field-320],input,sizeof(p.stats.labels[0]));
        focus=-1;Change(p);return true;
    }
    char *end=nullptr;float value=std::strtof(input,&end);unsigned bits;std::memcpy(&bits,&value,4);
    if(end==input || *end || (bits&0x7f800000u)==0x7f800000u){Note("Enter a finite number.");return false;}
    Properties p=model.Current().items[selected];Rect r=SelectionRect();
    switch(field){case 100:r.x=value;p=Positioned(p,r);break;case 101:r.y=value;p=Positioned(p,r);break;
    case 102:case 103:
        if(value<1||value>4096){Note("Size must be between 1 and 4096 units.");return false;}
        if(field==102)r.w=value;else r.h=value;
        p=Positioned(p,r);p.placement.widthMode=WidthMode::Fixed;break;
    case 104:p.placement=ProfilePlacement(model.Current(),selected);p.scale=value;break;case 105:p.placement.gap=value;break;
    case 140:p.feedTime=value;break;case 141:p.feedStay=value;break;case 142:p.feedFade=value;break;
    default:
        if(field>=130&&field<=133){
            if(value<0||value>255){Note("Enter a channel value from 0 to 255.");return false;}
            SetChannel(p,field-130,value/255.f);
        }else if(field>=144&&field<=147){
            const int i=field-144;
            if(i==0 && (value<3||value>256||value!=std::floor(value))){Note("Enter 3 to 256 whole points.");return false;}
            if((i==1||i==2) && (value<0||value>360)){Note("Enter an angle from 0 to 360 degrees.");return false;}
            if(i==3 && (value<1||value>32)){Note("Enter a width from 1 to 32.");return false;}
            p.arc[i]=value;
        }
        break;}
    if(!CommitChange(p))return false;
    focus=-1;return true;
}
static bool Save() {
    if(focus>=0&&!CommitInput())return false;Publish();std::string error;
    if(!SaveProfile(profileName,error)){Note(error.c_str());return false;}
    if(tab==3)profiles=EditorProfiles();before=ActiveProfile();model.Begin(before);SnapshotVisibility();unsaved=false;Note("Profile saved and verified. Previous generation retained.");return true;
}
static bool MessageList(const char *id){
    return !strcmp(id,"chat") || !strcmp(id,"killfeed") || !strcmp(id,"popup_2") ||
           !strcmp(id,"popup_3") || !strcmp(id,"popup_4");
}
static bool PopupList(const char *id){
    return !strcmp(id,"killfeed") || !strncmp(id,"popup_",6);
}
struct OptionSet{const char *id;int initial;const char *labels[17];};
static const OptionSet *OptionsFor(const char *id){
    static const OptionSet popup={"killfeed",65536,{"No connect","No join","No mission","No pickup","No deaths","No echo","Weapon","Alt icon","Swap names","Force colors","Scroll down","No notice","No enemy","No allies","No self","No suicide","Custom-msgs"}};
    if(!strcmp(id,"killfeed")||!strncmp(id,"popup_",6))return &popup;
    static const OptionSet sets[]={
        {"fireteam",256,{"Next class","No header","Plain name","Status name","Status row","Spawn #","Spawn location","Minor spawn","HP text","Mini bar"}},
        {"sc_axis_name",0,{"Score","Score first"}},
        {"sc_allies_name",0,{"Score","Score first"}},
        {"crosshair",0,{"Pulse","Alt pulse","Health color","Alt health","Hide main","Hide alt"}},
        {"crosshair_name",3,{"Full color","Owner"}},
        {"crosshair_bar",7,{"Class","Rank","Dynamic"}},
        {"weapon_icon",0,{"Flash","Only ticking"}},
        {"weapon_stability",0,{"Always"}},
        {"cursor_hint",0,{"Size pulse","Strobe","Alpha"}},
        {"timer",0,{"Simple","Two digits","Warning"}},
        {"health",2,{"Dynamic color","Draw suffix"}},
        {"ammo",0,{"Dynamic color"}},
        {"clip_bar",0,{"Dynamic color"}},
        {"reinforcement",0,{"Double digits","Warning"}},
        {"speed",2,{"Max speed","Draw suffix"}},
        {"ping",0,{"Draw prefix"}},
        {"clock",3,{"Seconds","12 hours"}},
        {"spawn_timer",0,{"Double digits"}},
        {"fps",1,{"Draw suffix"}},
        {"xp",1,{"Draw suffix"}},
        {"sprint_text",1,{"Draw suffix"}},
        {"breath_text",1,{"Draw suffix"}},
        {"charge_text",1,{"Draw suffix"}},
        {"cursor_text",1,{"Draw suffix"}},
        {"vote",5,{"Complaint","No stack","No animation","Classic"}},
        {"limbo_hint",0,{"No wounded"}},
        {"follow",0,{"No timer"}},
        {"disconnect",0,{"No text"}},
        {"demo",1,{"Details"}},
        {"stamina_bar",1,{"Low warning"}},
        {"health_bar",1,{"Dynamic"}},
        {"skills",0,{"Column"}},
        {"xp_gain",14,{"Down","No reason","No stack","No sum"}},
        {"chat",0,{"No flag"}},
        {"pickup_feed",0,{"No skill","No rank"}},
        {"compass",62,{"Square","Items","Secondary","Primary","Decor","Direction","Cardinals","Always","North up","Inside","Dyn ticks","Dyn direction"}},
    };
    for(const auto &set:sets)if(!strcmp(id,set.id))return &set;
    return nullptr;
}
int StyleDefault(const char *id){
    // Materialize the native channel filters when toggling the first option.
    if(!strncmp(id,"popup_",6)){
        const int index=FindComponent(id);
        if(index>=0 && !ActiveProfile().items[index].placement.legacyFrame){
            if(!strcmp(id,"popup_2"))return 65536|1|2|4|8|32|2048;
            if(!strcmp(id,"popup_3"))return 65536|1|2|8|16|32|2048;
            if(!strcmp(id,"popup_4"))return 65536|4|16;
        }
    }
    if(!strcmp(id,"crosshair"))return (cg_crosshairPulse.integer?1:0)|(cg_crosshairHealth.integer?12:0);
    if(!strcmp(id,"cursor_hint"))return cg_cursorHints.integer==3?4:cg_cursorHints.integer==2?2:cg_cursorHints.integer==1?1:0;
    if(!strcmp(id,"weapon_icon"))return cg_drawWeaponIconFlash.integer?1:0;
    if(!strcmp(id,"skills"))return cg_althud.integer?1:0;
    if(!strcmp(id,"clock"))return cg_drawClock.integer==2?1:3;
    if(!strcmp(id,"speed"))return cg_drawSpeed.integer==2||cg_drawSpeed.integer==4||cg_drawSpeed.integer==6?3:2;
    if(const auto *set=OptionsFor(id))return set->initial;
    return 0;
}
static bool Marked(int id){
    for(int i:selection)if(id==i)return true;
    return false;
}
static bool Below(int i,int root){
    const Profile &p=model.Current();
    for(int n=0;i>=0&&n<=16;++n){
        if(i==root)return true;
        i=p.items[i].positioned?p.items[i].placement.parent:-1;
    }
    return false;
}
static bool Locked(int i){
    for(int j=0;j<MaxComponents;++j)if(locks[j]&&Below(j,i))return true;
    return false;
}
static void ChangePopup(Properties p){
    // Native feeds already grow with their content. For a fixed frame update
    // only its height, keeping the anchor, scale and parent in the same edit.
    auto &a=p.placement;
    const int rows=PopupRows(p.rows,cg_numPopups.integer);
    if(rows && p.positioned && a.HasFrame() && !Locked(selected)){
        const Rect old=ToProfileRect(selected,SelectionRect(),a.parent);
        const float h=PopupFrameHeight(p,rows);
        a.offset.h=Com_Clamp(a.minHeight,a.maxHeight,h/p.scale);
        const float fitted=Com_Clamp(a.minHeight,a.maxHeight,a.offset.h*p.scale);
        const bool bottom=a.self==Anchor::BottomLeft || a.self==Anchor::Bottom || a.self==Anchor::BottomRight;
        const bool middle=a.self==Anchor::Left || a.self==Anchor::Center || a.self==Anchor::Right;
        const float y=old.y+(old.h-fitted)*(a.stacked?0.f:bottom?1.f:middle?.5f:0.f);
        a.offset.y+=Com_Clamp(0.f,480.f-fitted,y)-y;
        if(CommitChange(p) && fitted+.001f<h)Note("Height limit reached. Reduce the font or icon size.");
        return;
    }
    Change(p);
    if(!rows)Note("Popups are off. Set cg_numPopups above zero to display them.");
}
static void SelectMore(int id){
    if(!Editable(id))return;
    if(selection.empty()&&Editable(selected))selection.push_back(selected);
    for(auto it=selection.begin();it!=selection.end();++it)if(*it==id){
        selection.erase(it);selected=selection.empty()?id:selection.back();return;
    }
    selection.push_back(id);selected=id;
}
static void Arrange(int action){
    auto ids=selection;
    if(action==410)ids={FindComponent("ping"),FindComponent("spawn_shield"),FindComponent("lagometer"),FindComponent("round_stats")};
    if(ids.empty())ids.push_back(selected);
    if(ids.size()<2&&action!=403){Note("Ctrl-click components first.");return;}
    Rect box[MaxComponents]={};
    for(int i:ids)if(!Editable(i)||Locked(i)||!ResolvedRect(i,box[i])){Note("Missing or locked position.");return;}
    Profile next=model.Current();
    const Rect first=box[ids.front()];
    const Rect rawFirst=ToProfileRect(ids.front(),first,-1);
    if(action==409){
        for(size_t j=1;j<ids.size();++j)
            for(size_t k=j;k&&box[ids[k]].y<box[ids[k-1]].y;--k)std::swap(ids[k],ids[k-1]);
        float y=box[ids.front()].y,space=box[ids.back()].y+box[ids.back()].h-y;
        for(int i:ids)space-=box[i].h;
        if(space<0){Note("Not enough vertical space.");return;}
        for(int i:ids){box[i].y=y;y+=box[i].h+space/(ids.size()-1);}
    }
    int previous=-1;
    for(int i:ids){
        Rect r=box[i];
        if(action==405)r.x=first.x;
        if(action==406)r.x=first.x+first.w-r.w;
        if(action==407)r.y=first.y;
        if(action==408)r.y=first.y+first.h-r.h;
        // Detach into unscaled space. New children inherit the root's
        // transform rather than computing a second independent anchor.
        if(action==402 && previous>=0){
            const float scale=first.w/rawFirst.w;
            r={rawFirst.x+(r.x-first.x)/scale,rawFirst.y+(r.y-first.y)/scale,r.w/scale,r.h/scale};
        }else r=ToProfileRect(i,r,-1);
        auto &v=next.items[i];auto &a=v.placement;
        const auto mode=a.widthMode;
        const bool legacy=a.legacyFrame;
        a=DetachedPlacement(i,r,CurrentViewport().width);a.widthMode=mode;a.legacyFrame=legacy;
        v.positioned=true;next.inherit[i]=false;
        a.offset.w=r.w/v.scale;a.offset.h=r.h/v.scale;
        if(action==404||action==410){
            a.self=a.target=Anchor::TopRight;
            a.offset.x=previous<0?(r.x+r.w-CurrentViewport().width)*640.f/CurrentViewport().width:0;
            a.offset.y=previous<0?r.y:0;
            a.parent=previous;a.stacked=previous>=0;a.gap=2;
        }else if(action==402&&previous>=0){
            a.self=a.target=Anchor::TopLeft;a.parent=ids.front();
            a.offset.x=(r.x-rawFirst.x)*640.f/CurrentViewport().width;a.offset.y=r.y-rawFirst.y;
        }
        previous=i;
    }
    if(SameProfile(next,model.Current())||!ValidateProfile(next)||!EnsureEditable())return;
    Profile adjusted=model.Current();
    for(int i:ids)adjusted.items[i]=next.items[i];
    if(model.Replace(adjusted)){Publish();Note("Layout updated.");}
    else Note("Invalid group, layer or dependency.");
}
static void DesignTool(int action){
    if(!Editable(selected))return;
    if(action==400){locks[selected]=!locks[selected];return;}
    if(action==401){edges=!edges;return;}
    if(action<=410){Arrange(action);return;}
    auto v=model.Current().items[selected];
    if(action==411){copiedStyle=v;copiedId=selected;Note("Style copied.");return;}
    if(action==412&&copiedId<0){Note("Copy a style first.");return;}
    if(action==413){resetField=(resetField+1)%14;return;}
    if(action==415){selection.clear();return;}
    const bool paste=action==412;
    const auto src=paste?copiedStyle:DefaultProperties();
    size_t count;const auto *d=Components(count);
    const int k=paste?-1:resetField;
    if(k==0&&!Locked(selected))v.scale=1;
    if(k==1||(paste&&d[selected].kind!=Kind::Bar&&d[selected].kind!=Kind::Icon))v.shadow=src.shadow;
    if(k==2||(paste&&selected==copiedId))v.style=src.style;
    if(k==3||paste){
        v.tint=src.tint;v.secondaryTint=src.secondaryTint;
        Vector4Copy(src.mainColor,v.mainColor);Vector4Copy(src.secondaryColor,v.secondaryColor);
    }
    if(k==4||paste){v.background=src.background;Vector4Copy(src.backgroundColor,v.backgroundColor);}
    if(k==5||paste){v.border=src.border;Vector4Copy(src.borderColor,v.borderColor);}
    if(k==6)v.alignment=0;
    if(k==7)v.hideWhen=0;
    if(k==8){
        if(Locked(selected)){Note("Position locked.");return;}
        v.positioned=false;v.placement=src.placement;
    }
    if(k==9||(paste&&d[selected].kind==Kind::Bar&&d[copiedId].kind==Kind::Bar)){
        v.circular=src.circular;v.barExtras=src.barExtras;v.barFlags=src.barFlags;Vector4Copy(src.arc,v.arc);
        if(!paste||(SupportsGauge(selected)&&SupportsGauge(copiedId)))v.gauge=src.gauge;
    }
    if(k==10||(paste&&selected==copiedId))v.stats=src.stats;
    if(k==11||(paste&&MessageList(d[selected].id)&&MessageList(d[copiedId].id))){
        v.rows=src.rows;v.iconSize=src.iconSize;v.plainIcons=src.plainIcons;v.newestFirst=src.newestFirst;
    }
    if(k==11||(paste&&selected==copiedId)){v.feedTime=src.feedTime;v.feedStay=src.feedStay;v.feedFade=src.feedFade;}
    if(k==12||(paste&&selected==copiedId))v.symbols=src.symbols;
    if(k==13||(paste&&selected==copiedId))v.compass=src.compass;
    Change(v);
}

// Keep inherited directions, padding and icons when the first custom flag is toggled.
static int EffectiveBarStyle(const char *id,const Properties &p){
    const int flags=p.barFlags<0?DefaultBarFlags(id,0):p.barFlags;
    int extras=p.barExtras;
    if(p.barFlags<0&&!p.circular&&!p.gauge.mode&&(!strcmp(id,"health_bar")||!strcmp(id,"stamina_bar")||
       !strcmp(id,"charge_bar")||!strcmp(id,"breath_bar"))){
        extras|=2048;
        if(!cg_uiStyle.integer)extras|=1024;
    }
    // Xmod stores gradient at bit 8. Legacy uses bit 7 and reserves bit 8 for borders.
    return (flags&127)|((flags&256)>>1)|extras|(p.circular?8192:0);
}
static const int barActions[]={171,172,125,173,127,174,175,126,720,721,722,723,724,170};
static const char *const barLabels[]={"Reverse","Center","Vertical","Opaque","Bar background","Pad Y","No padding",
                                     "Gradient","Bar border","Thin border","Decor","Icon","Needle","Circular"};

// Keep the ETLegacy menu order while preserving Xmod's saved shadow values.
static const int textStyles[]={0,2,3,1,4,5,6};
static const char *const styleNames[]={"DEFAULT","NORMAL","SHADOWED","BLINK","PULSE","OUTLINED","OUTLINE + SHADOW","HEAVY SHADOW"};
static const char *const alignNames[]={"LEFT","CENTER","RIGHT","CENTER2"};

static void Action(int id) {
    if((modal==7 && id>=730 && id<=737)||(modal==8 && id>=740 && id<=743)){
        modal=0;
        if(!Editable(selected))return;
        Properties p=model.Current().items[selected];
        if(id>=740)p.alignment=id-740;
        else p.shadow=id==730?-1:textStyles[id-731];
        Change(p);return;
    }
    if((id>=125&&id<=127)||(id>=171&&id<=175)||(id>=720&&id<725)){
        size_t count;
        if(!Editable(selected)||Components(count)[selected].kind!=Kind::Bar)return;
        auto p=model.Current().items[selected];
        if(p.gauge.mode){
            if(id>=720&&id<725){p.barExtras^=1<<(8+id-720);Change(p);}
            return;
        }
        int flags=EffectiveBarStyle(Components(count)[selected].id,p);
        for(int i=0;i<13;++i)if(barActions[i]==id)flags^=1<<i;
        if(id==171&&(flags&1))flags&=~2;
        if(id==172&&(flags&2))flags&=~1;
        if(id==174&&(flags&32))flags&=~64;
        if(id==175&&(flags&64))flags&=~32;
        p.barFlags=(flags&127)|((flags&128)<<1);
        p.barExtras=flags&0x1f00;
        Change(p);return;
    }
    if(id==717&&Editable(selected)){auto p=model.Current().items[selected];p.style=-1;if(selected==FindComponent("chat"))p.plainIcons=false;Change(p);return;}
    if(id==27){tab=7;return;}
    if(id>=700&&id<717&&Editable(selected)){
        size_t count;const auto *set=OptionsFor(Components(count)[selected].id);
        if(!set||!set->labels[id-700])return;
        auto p=model.Current().items[selected];
        const bool chat=selected==FindComponent("chat");
        const int base=chat&&p.plainIcons?1:p.style<0?StyleDefault(Components(count)[selected].id):p.style;
        p.style=base^(1<<(id-700));
        if(chat)p.plainIcons=false;
        Change(p);return;
    }
    if(id==26){tab=6;return;}
    // These are display preferences, including on read-only presets. They
    // must not clone the active HUD or become part of its undo history.
    if(id>=420 && id<=426){
        if(focus>=0 && !CommitInput())return;
        if(id==420){tab=8;return;}
        if(id==421)trap_Cvar_Set("cg_hudScaleMode",va("%d",(cg_hudScaleMode.integer+1)%3));
        if(id==422||id==423){
            const int percent=int(DisplayScale().size*100.f+.5f)+(id==422?-5:5);
            trap_Cvar_Set("cg_hudScale",va("%d",max(60,min(140,percent))));
            trap_Cvar_Set("cg_hudScaleMode","2");
        }
        if(id==424||id==425){
            const int percent=int(DisplayScale().font*100.f+.5f)+(id==424?-5:5);
            trap_Cvar_Set("cg_hudFontScale",va("%d",max(75,min(125,percent))));
        }
        if(id==426){
            trap_Cvar_Set("cg_hudScaleMode","1");
            trap_Cvar_Set("cg_hudScale","100");
            trap_Cvar_Set("cg_hudFontScale","100");
        }
        return;
    }
    if(id>=400&&id<=415){DesignTool(id);return;}
    if(Editable(selected)&&Locked(selected)&&(id==15||(id>=100&&id<=105)||(id>=111&&id<=115))){Note("Position locked.");return;}
    if(id>=360&&id<=365&&selected==FindComponent("compass")){
        auto p=model.Current().items[selected];auto &c=p.compass;
        if(id==360)c.ring=!c.ring;
        if(id==361)c.needle=!c.needle;
        if(id==362)c.markers=!c.markers;
        if(id==363)c.radius=trap_Key_IsDown(K_SHIFT)?(c.radius<=40?100:c.radius-1):(c.radius>=100?40:c.radius+1);
        if(id==364)c.zoom=trap_Key_IsDown(K_SHIFT)?(c.zoom<60?200:c.zoom-10):(c.zoom>190?50:c.zoom+10);
        if(id==365){c=DefaultProperties().compass;p.symbols.size=0;}
        Change(p);return;
    }
    if((id>=320&&id<325)||id==150||id==151||(id>=100&&id<=105)||(id>=130&&id<=133)||(id>=140&&id<=142)||(id>=144&&id<=147)){if(focus>=0&&!CommitInput())return;BeginInput(id);return;}
    if(focus>=0&&!CommitInput())return;
    if(id==45){exchangeIndex=max(0,exchangeIndex-1);return;}
    if(id==46){exchangeIndex=min(255,exchangeIndex+1);return;}
    if(id==47){exchangeVersion=exchangeVersion==8?9:8;return;}
    if(id==43||id==44){
        std::string e;
        if(id==43){
            if(model.Dirty()||unsaved){Note("Save or discard changes before import.");return;}
            Profile imported;
            if(!ImportLegacy(profileName,exchangeIndex,imported,e)){Note(e.c_str());return;}
            model.Begin(imported);Publish();unsaved=true;tab=0;Note("Legacy HUD imported. Save under a new name.");
        }else Note(ExportLegacy(profileName,e,exchangeVersion)?"Legacy exchange file verified.":e.c_str());
        return;
    }
    if(id==48||id==49){
        profiles=EditorProfiles();profileScroll=0;modal=id==48?5:6;
        if(modal==6){
            for(auto it=profiles.begin();it!=profiles.end();++it)if(!Q_stricmp(it->c_str(),model.Current().name)){
                profiles.erase(it);break;
            }
        }
        return;
    }
    if(id==40){showHelp=!showHelp;return;}
    if(id>=1000){
        selection.clear();selected=id-1000;
        if(selected==FindComponent("compass")){tab=5;return;}
        if(selected==FindComponent("round_stats"))tab=2;
        else if(SupportsGauge(selected))tab=5;
        else if(tab==3)tab=0;
        return;
    }
    if(id>=20&&id<=25){
        tab=id-20;
        if(tab==3){profiles=EditorProfiles();profileScroll=0;}
        return;
    }
    if(id>=160&&id<=163){colorTarget=id-160;return;}
    if(id>=500&&id<500+static_cast<int>(profiles.size())){
        Q_strncpyz(profileName,profiles[id-500].c_str(),sizeof(profileName));
        if(modal==5||modal==6){int choice=modal;modal=0;Action(choice==5?11:41);}
        return;
    }
    if(id==41){
        const std::string parentId=profileName;
        Q_strncpyz(profileName,model.Current().name,sizeof(profileName));
        if(!Q_stricmp(model.Current().name,parentId.c_str())){Note("A HUD cannot inherit itself.");return;}
        if(!Q_stricmp(model.Current().parentName,parentId.c_str()))return;
        Profile parent;std::string error;
        if(!ParentLayout(parentId.c_str(),Protected()?"":model.Current().name,parent,error)){
            Note(error.c_str());return;
        }
        if(!EnsureEditable())return;
        Profile next=model.Current();
        Profile previous=DefaultProfile(next.baseLayout);
        if(*next.parentName&&!ParentLayout(next.parentName,next.name,previous,error)){
            Note(error.c_str());return;
        }
        for(int i=0;i<MaxComponents;i++){
            ReparentComponent(next.items[i],previous.items[i],parent.items[i]);
            next.inherit[i]=SameProperties(next.items[i],parent.items[i]);
        }
        Q_strncpyz(next.parentName,parentId.c_str(),sizeof(next.parentName));
        if(!model.Replace(next)){Q_strncpyz(profileName,next.name,sizeof(profileName));Note("Invalid inherited anchors");return;}
        Publish();Q_strncpyz(profileName,SafeProfileName(next.name)?next.name:"MyHUD",sizeof(profileName));
        Note("Parent changed. Save to keep the new relationship.");return;
    }
    if(id==42){
        modal=0;
        if(!*model.Current().parentName||!EnsureEditable())return;
        Profile next=model.Current();next.parentName[0]=0;
        for(auto &flag:next.inherit)flag=false;
        if(model.Replace(next))Publish();
        return;
    }
    if(id==16){snap=!snap;return;}
    if(id==17){outlines=(outlines+1)%3;return;}
    if(id==18){gridSpacing=gridSpacing==4?8:gridSpacing==8?10:4;return;}
    if(id==19){microGrid=!microGrid;return;}
    if(id==1||id==4){holdAction=0;FinishDrag();if(model.Dirty()||unsaved)modal=1;else FinishClose(id==4);return;}
    if(id==2){Save();return;}
    if(id==3){if(Protected())return;Publish();std::string error;if(!KeepSession(error)){Note(error.c_str());return;}model.Replace(ActiveProfile());before=model.Current();SnapshotVisibility();model.MarkApplied();unsaved=true;Note("Applied for this session, including renderer restarts. Save keeps it on disk.");return;}
    if(id==5){modal=2;return;}if(id==6){if(model.Undo())Publish();return;}if(id==7){if(model.Redo())Publish();return;}
    if(id==8){grid=(grid+1)%4;return;}if(id==9){samples=!samples;return;}if(id==10){all=!all;scroll=0;return;}
    if(id==11){
        if(!Q_stricmp(model.Current().name,profileName)&&!model.Dirty()&&!unsaved){tab=0;return;}
        if(model.Dirty()||unsaved){modal=3;return;}
        Profile p;std::string error;
        if(!LoadProfile(profileName,p,error)){Note(error.c_str());return;}
        ActivateProfile(p);AdoptProfile();tab=0;
        Note(Protected()?"Read-only HUD. Changes will clone it.":"HUD loaded.");return;
    }
    if(id==12){
        if(Protected()){Note("Built-in HUDs cannot be deleted.");return;}
        if(Q_stricmp(profileName,model.Current().name)){Note("Load the HUD before deleting it.");return;}
        Q_strncpyz(profileName,model.Current().name,sizeof(profileName));modal=4;return;
    }
    if(id==13){
        if(tab==3&&Q_stricmp(profileName,model.Current().name)){
            if(model.Dirty()||unsaved){Note("Save or discard changes before duplicating another HUD.");return;}
            Profile source;std::string error;
            if(!LoadProfile(profileName,source,error)||!CloneProfile(source,nullptr,error)){Note(error.c_str());return;}
            AdoptProfile();Note("Copy selected.");return;
        }
        CloneCurrent();return;
    }
    if(id==14){
        std::string error;
        if(!RenameProfile(model.Current(),profileName,error)){Note(error.c_str());return;}
        AdoptProfile();Note("HUD renamed.");return;
    }
    if(id==15&&Editable(selected)){
        if(!Protected())Change(BasePreset(cg_althud.integer).items[selected]);
        return;
    }
    if(id==30){if(Save())FinishClose(false);return;}if(id==31){Publish();std::string error;if(KeepSession(error))FinishClose(false);else Note(error.c_str());return;}if(id==32){FinishClose(true);return;}if(id==33){if(modal==3)Q_strncpyz(profileName,model.Current().name,sizeof(profileName));modal=0;return;}
    if(id==34){
        if(EnsureEditable()){
            Profile p=BasePreset(cg_althud.integer);
            Q_strncpyz(p.name,model.Current().name,sizeof(p.name));
            if(model.Replace(p))Publish();
        }
        modal=0;return;
    }
    if(id==35){modal=0;unsaved=false;model.Begin(before);Publish();Action(11);return;}
    if(id==36){
        std::string error;
        if(!DeleteProfile(profileName,error)){Note(error.c_str());modal=0;return;}
        AdoptProfile();modal=0;Note("Deleted. Restored HUD 0.");return;
    }
    if(!Editable(selected)){Note(Exclusion(selected));return;}
    Properties p=model.Current().items[selected];Rect r=SelectionRect();
    if(id>=348 && id<=351){p.hideWhen^=1<<(id-348);Change(p);return;}
    if(id>=344 && id<=347){
        auto &sym=p.symbols;
        if(id==344)sym.size=sym.size>=48?0:(sym.size?sym.size+1:6);
        if(id==345)sym.gap=(sym.gap+1)%25;
        if(id==346)sym.vertical=!sym.vertical;
        if(id==347)sym.reverse=!sym.reverse;
        Change(p);return;
    }
    if((id>=340 && id<=343) || id==352){
        size_t count; const char *name=Components(count)[selected].id;
        if(!MessageList(name))return;
        if(id==340)p.rows=(p.rows+1)%(MaxPopupRows+1);
        if(id==341)p.iconSize=p.iconSize>=32?0:(p.iconSize?p.iconSize+1:6);
        if(id==342)p.newestFirst=!p.newestFirst;
        if(id==343)p.plainIcons=!p.plainIcons;
        if(PopupList(name) && (id==340 || id==341 || id==352)){ChangePopup(p);return;}
        Change(p);return;
    }
    if(id>=330 && id<=339 && SupportsGauge(selected)){
        GaugeStyle &g=p.gauge;
        if(id==339){g=GaugeStyle{};Change(p);return;}
        if(!g.mode)g=GaugeStyle{1,1,1,25,0,0,0};
        if(id==331){
            g.mode=g.mode%6+1;
            const float length=max(r.w,r.h), thickness=min(16.f*p.scale,min(r.w,r.h));
            const bool ring=g.mode>=5, vertical=g.mode==1||g.mode==3;
            r.w=ring||!vertical?length:thickness;r.h=ring||vertical?length:thickness;
            r.x=max(0.f,min(r.x,CurrentViewport().width-r.w));r.y=max(0.f,min(r.y,480.f-r.h));
            p=Positioned(p,r);p.placement.widthMode=WidthMode::Fixed;
        }
        if(id==332)g.segments=g.segments%32+1;
        if(id==333)g.gap=(g.gap+1)%9;
        if(id==334)g.warning=g.warning>=100?0:min(100,g.warning+5);
        if(id==335)g.number=(g.number+1)%3;
        if(id==336)g.icon=!g.icon;
        if(id==337)g.gradient=!g.gradient;
        Change(p);return;
    }
    if(id>=300 && id<=317){
        if(selected!=FindComponent("round_stats"))return;
        StatsStyle &s=p.stats;
        if(!s.order[0]){
            s=StatsStyle{"01234",{"Spree:","BS:","HS:","K:","D:"},1,100,3,0,0,0};
            p.placement.widthMode=WidthMode::Content;
        }
        if(id==301)s=StatsStyle{};
        if(id==302)s.columns=s.columns%5+1;
        if(id==303)s.font=1-s.font;
        if(id==304)s.size=s.size>=180?70:min(180,s.size+10);
        if(id==305)s.padding=s.padding%12+1;
        if(id==306)s.spacing=(s.spacing+1)%13;
        if(id==307)s.minimum=s.minimum>=320?0:min(320,s.minimum+20);
        if(id>=308){
            std::string order=s.order;
            const char key='0'+(id-308)%5;
            const auto index=order.find(key);
            if(id<313){
                if(index==std::string::npos)order+=key;
                else if(order.size()>1)order.erase(index,1);
            }else if(index!=std::string::npos && index>0){
                order.erase(index,1);order.insert(index-1,1,key);
            }
            Q_strncpyz(s.order,order.c_str(),sizeof(s.order));
        }
        Change(p);return;
    }
    switch(id) {
    case 110:p.visible=!p.visible;break;
    case 111:{const bool fixed=p.placement.widthMode==WidthMode::Content;p=Positioned(p,r);
        p.placement.widthMode=fixed?WidthMode::Fixed:WidthMode::Content;
        break;}
    case 112:case 113:{
        if(!p.positioned)p=Positioned(p,r);
        else p.placement=ProfilePlacement(model.Current(),selected);
        const int n=(static_cast<int>(id==112?p.placement.self:p.placement.target)+1)%9;
        if(id==112)p.placement.self=static_cast<Anchor>(n);else p.placement.target=static_cast<Anchor>(n);
        p=Positioned(p,r,false);break;}
    case 114:{
        if(!p.positioned)p=Positioned(p,r);size_t count;Components(count);int next=p.placement.parent;
        for(size_t n=0;n<=count;++n){next=(next+2)%static_cast<int>(count+1)-1;if(next<0|| (next!=selected&&Editable(next)&&model.Current().items[next].positioned))break;}
        p.placement.parent=next;p.placement.stacked=false;p=Positioned(p,r,false);break;}
    case 115:if(!p.positioned)p=Positioned(p,r);if(p.placement.parent<0){Note("Choose a positioned parent before enabling stack mode.");return;}p.placement.stacked=!p.placement.stacked;break;
    case 120:p.background=p.background==1?-1:p.background+1;break;
    case 121:p.border=p.border==1?-1:p.border+1;break;
    case 122:modal=7;return;
    case 123:p.tint=!p.tint;break;
    case 124:modal=8;return;
    case 176:p.barFlags=-1;p.barExtras=0;p.circular=false;std::memcpy(p.arc,DefaultProperties().arc,sizeof(p.arc));break;
    case 170:
        p.circular=!p.circular;
        if(p.circular){
            float side=max(36.f,min(120.f,max(r.w,r.h)));
            r.w=r.h=side;
            p=Positioned(p,r);p.placement.widthMode=WidthMode::Fixed;
        }
        break;
    case 129:p.secondaryTint=!p.secondaryTint;break;
    case 128:colorTarget=(colorTarget+1)%4;return;
    default:return;
    }
    Change(p);
}
void EditorDrawBackground() {
    if(!opened||EditorConsolePaused())return;
    Rect c=EditorCanvas();vec4_t bg={.015f,.025f,.035f,.12f};CG_FillRect(c.x,c.y,c.w,c.h,bg);
}
static const char *SampleText(const char *id) {
    const auto is=[id](const char *name){return !strcmp(id,name);};
    const int tick=cg.time/1000;
    if(is("charge_text")||is("sprint_text")||is("breath_text"))
        return va(Options(id,1)&1?"%d%%":"%d",50+tick%40);
    if(is("xp_gain"))return Options(id,14)&2?"+12 XP":"+12 XP  Light Weapons";
    if(is("rank_text"))return "Gen";
    if(is("reinforcement")||is("spawn_timer"))return va(Options(id)&1?"%02d":"%d",15-tick%15);
    if(is("warmup_title"))return CG_TranslateString("Warmup");
    if(is("health"))return Options(id,2)&2?"120 HP":"120";
    if(is("xp"))return Options(id,1)&1?"12345 XP":"12345";
    if(is("ammo"))return va("%02d/90",30-tick%30);
    if(is("timer"))return va("1 29:%02d",59-tick%60);
    if(is("clock"))return va("23:59:%02d",tick%60);
    if(is("fps"))return va(Options(id,1)&1?"%d FPS":"%d",120+tick%4);
    if(is("snapshot"))return va("t:%d sn:%d",cg.time,cg.latestSnapshotNum);
    if(is("ping"))return va(Options(id)&1?"Ping: %d ms":"%d ms",30+tick%5);
    if(is("speed"))return va("%d UPS",310+tick%10);
    if(is("follow"))return "Following General ^3Example_Player";
    if(is("spectator_hint"))return "Press L to open Limbo Menu";
    if(is("limbo_hint"))return va("Deploying in ^3%d ^7seconds",15-tick%15);
    if(is("spectator_status"))return CG_TranslateString("Free spectator");
    if(is("vote"))return va("Vote: next map? YES: %d / NO: 2",3+tick%8);
    if(is("warmup"))return va("Match begins in %d seconds",10-tick%10);
    if(is("center"))return CG_TranslateString("The Allies have stolen the Tank!");
    if(is("priority_center"))return CG_TranslateString("Allies have captured the flag!");
    if(is("banner"))return CG_TranslateString("Welcome to Enemy Territory");
    if(is("objective_text"))return CG_TranslateString("Escort the Tank to the Bank.");
    if(is("demo"))return Options(id,1)&1?"RECORD demo test: 1024k":"RECORD";
    if(is("kill_notification"))return "You killed ^3Example_Player";
    if(is("deathmatch"))return "TDM   /   FIRST TO 500";
    if(is("player_stats"))return "K: 12    D: 3    HS: 8";
    if(is("sc_axis_name")||is("sc_allies_name")){
        const char *team=is("sc_axis_name")?"AXIS":"ALLIES";
        const int flags=Options(id);
        if(flags&1)return flags&2?va("42  %s",team):va("%s  42",team);
        return team;
    }
    return "";
}

static void DrawSamplePanel(const char *id,const Rect &r){
    const auto is=[id](const char *name){return !strcmp(id,name);};
    vec4_t bg,border;
    CG_GetHudBackgroundColor(bg);
    CG_GetHudBorderColor(border);
    if(is("spawn_shield")){
        const int time=9999-(cg.time%10000);
        const float side=Com_Clamp(1.f,20.f,r.h-2);
        vec4_t pulse={1,1,1,.67f+.33f*sinf(cg.time*.005f)};
        CG_FillRect(r.x,r.y,r.w,r.h,bg);
        CG_DrawRect_FixedBorder(r.x,r.y,r.w,r.h,1,border);
        trap_R_SetColor(pulse);
        CG_DrawPic(r.x+2,r.y+1,side,side,cgs.media.spawnInvincibleShader);
        trap_R_SetColor(NULL);
        CG_Text_Paint_Ext(r.x+side+6,r.y+r.h*.5f+3,.19f,.19f,ink,va("%d.%ds",time/1000,(time%1000)/100),0,0,0,&cgs.media.roundStatsFont);
    }else if(is("lagometer")){
        CG_FillRect(r.x,r.y,r.w,r.h,bg);
        CG_DrawRect_FixedBorder(r.x,r.y,r.w,r.h,1,border);
        if(r.w<=2 || r.h<=2)return;
        const int phase=cg.time/50;
        const int bars=min(CompactSample(id)?16:64,max(1,int(r.w-2)));
        for(int n=0;n<bars;++n){
            const float dx=(r.w-2)/bars;
            const float d=sinf((n+phase)*.31f)*r.h*.1f;
            const float lag=(1+((n+phase)%5))*r.h*.02f;
            CG_FillRect(r.x+1+n*dx,r.y+r.h*.4f-max(0.f,d),dx,fabsf(d),d>0?colorYellow:colorBlue);
            CG_FillRect(r.x+1+n*dx,r.y+r.h-1-lag,dx,lag,colorGreen);
        }
        Text(r.x+3,r.y+2,"32",.15f,ink);
    }else if(is("spree")){
        const float pulse=5.f*sinf(cg.time/300.f);
        trap_R_SetColor(colorGreen);
        CG_DrawPic(r.x-pulse*.5f,r.y-pulse*.5f,18+pulse,24+pulse,cgs.media.numberShaders[5]);
        trap_R_SetColor(NULL);
        CG_DrawHudText(r.x+22,r.y,"Killing spree!",.18f,colorGreen);
        CG_DrawHudText(r.x+22,r.y+12,"Example_Player",.18f,ink);
    }else if(is("notify")){
        CG_DrawHudText(r.x,r.y,"Example_Player joined the Allies.",.16f,ink,qfalse,false,0,r.w);
        CG_DrawHudText(r.x,r.y+11,"Command post constructed.",.16f,ink,qfalse,false,0,r.w);
    }else if(is("sc_axis")||is("sc_allies")){
        const float step=min(15.f,r.h/6);
        for(int row=0;row<6;++row){
            const float y=r.y+row*step;
            const int hp=100-((cg.time/1000+row*19)%95);
            CG_DrawPic(r.x,y,step*.8f,step*.8f,cgs.media.limboClassButtons[row%NUM_PLAYER_CLASSES]);
            CG_DrawHudText(r.x+step,y,va("Player %02d",row+(is("sc_axis")?1:7)),step*.013f,ink,qtrue,false,0,r.w*.45f);
            CG_DrawHudText(r.x+r.w*.57f,y,va("%d",hp),step*.013f,hp>50?colorWhite:colorYellow,qtrue);
            CG_DrawHudText(r.x+r.w*.8f,y,"30/60",step*.011f,ink,qtrue,false,0,r.w*.2f);
        }
    }else if(is("crosshair")){
        const int index=max(0,cg_drawCrosshair.integer)%NUM_CROSSHAIRS;
        const int flags=Options(id,StyleDefault(id));
        const float pulse=1.f+sinf(cg.time/120.f)*.08f;
        const auto layer=[&](qhandle_t shader,int bits){
            if(!shader || flags&(16<<bits))return;
            const float scale=(flags&(1<<bits))?pulse:1.f;
            trap_R_SetColor((flags&(4<<bits))?colorYellow:colorWhite);
            CG_DrawPic(r.x+r.w*(1-scale)*.5f,r.y+r.h*(1-scale)*.5f,r.w*scale,r.h*scale,shader);
            trap_R_SetColor(NULL);
        };
        layer(cgs.media.crosshairShader[index],0);
        layer(cg.crosshairShaderAlt[index],1);
    }else if(is("disconnect")||is("powerups")||is("no_shoot")){
        const auto shader=is("disconnect")?cgs.media.disconnectIcon:is("powerups")?cgs.media.objectiveShader:cgs.media.friendShader;
        CG_DrawPic(r.x,r.y,r.w,r.h,shader);
    }else{
        const char *text=SampleText(id);
        if(!*text)return;
        if(is("deathmatch")||is("vote")||is("follow")||is("limbo_hint"))CG_FillRect(r.x,r.y,r.w,r.h,bg);
        CG_DrawHudText(r.x+2,r.y+2,text,.18f,ink,qfalse,false,0,max(8.f,r.w-4));
    }
}

// Fill only missing widgets; the game keeps ownership of each live drawing
// and queue. A hidden widget is previewed only when selected explicitly.
static void DrawSamples() {
    if(!samples)return;size_t count;const Descriptor *d=Components(count);samplePass=true;
    // With nearly the entire registry in view ET 2.60b cannot submit six
    // players on both example teams plus all messages. Prefer short examples
    // to dropping a widget. The selected sample and the live HUD stay full.
    int visible=0;
    if(compactPanel && !fullPreview)
        for(size_t i=0;i<count;++i)
            if(Editable(int(i)) && EditorShows(int(i)) && ActiveProfile().items[i].visible)++visible;
    denseSamples=visible>=56;
    // The camera is an opaque scene. Draw it before overlapping preview text.
    const int camera=FindComponent("missile_camera");
    BeginEditorSample(camera);
    const bool cameraPreview=camera>=0&&EditorShows(camera)&&!LiveComponent(camera)&&
        (ActiveProfile().items[camera].visible||(camera==selected&&selection.size()<=1))&&
        CG_DrawHudEventSample("missile_camera");
    // Finish both 3D scenes before collecting the 2D layers. Otherwise
    // rendering the portrait splits the budget before the panel is known.
    const int head=FindComponent("hud_head");
    if(head>=0&&Editable(head)&&EditorShows(head)&&cg.snap){
        const auto &p=ActiveProfile().items[head];
        Rect r;
        if((p.visible?!LiveComponent(head):(head==selected&&selection.size()<=1))&&ResolveSceneRect(head,r,4.f)){
            BeginEditorSample(head);
            const auto &ci=cgs.clientinfo[cg.snap->ps.clientNum];
            rectDef_t box={r.x,r.y,r.w,r.h};
            auto *character=ci.character&&ci.character->hudhead?ci.character:BG_GetCharacter(TEAM_ALLIES,PC_MEDIC);
            if(character&&character->hudhead)CG_DrawPlayerHead(&box,character,character,180,0,qtrue,HD_IDLE4,0,ci.rank,qfalse);
        }
    }
    // Mutually exclusive states often share a position. Paint the focused
    // 2D sample last without reordering the profile or its hit-test list.
    const bool focus=selected>=0&&size_t(selected)<count;
    for(size_t n=0;n<count+size_t(focus);++n) {
        if(focus&&n==size_t(selected))continue;
        const size_t i=n==count?size_t(selected):n;
        if((cameraPreview&&int(i)==camera)||int(i)==head)continue;
        if(!Editable(int(i))||!EditorShows(int(i)))continue;
        Rect r;
        const auto &p=ActiveProfile().items[i];
        if(p.visible&&LiveComponent(int(i)))continue;
        if(!p.visible && (int(i)!=selected || selection.size()>1))continue;
        BeginEditorSample(int(i));
        if(!strcmp(d[i].id,"vote")&&CG_DrawVoteSample())continue;
        if((!strncmp(d[i].id,"sc_",3)||!strcmp(d[i].id,"player_stats"))&&CG_DrawCasterSample(d[i].id))continue;
        if(CG_DrawHudEventSample(d[i].id))continue;
        if(!strcmp(d[i].id,"icon_feed")){CG_DrawIconFeed(true);continue;}
        if(!strcmp(d[i].id,"fireteam")){
            rectDef_t rect={10,10,100,100};
            CG_DrawFireTeamOverlay(&rect);
            continue;
        }
        if(!strcmp(d[i].id,"pickup_feed")){CG_DrawPopupSample(d[i].id);continue;}
        if(!strcmp(d[i].id,"cursor_hint")||!strcmp(d[i].id,"cursor_bar")||!strcmp(d[i].id,"cursor_text")){
            rectDef_t rect={CurrentViewport().width*.5f-24,260,48,48};
            CG_DrawCursorhint(&rect,d[i].id);
            continue;
        }
        if(!strcmp(d[i].id,"chat")){CG_DrawChatSample();continue;}
        if(!strcmp(d[i].id,"killfeed")||!strncmp(d[i].id,"popup_",6)){
            CG_DrawPopupSample(d[i].id);continue;
        }
        if(!RealBaseRect(int(i),r) && !InitialRect(int(i),r))continue;
        if(d[i].kind==Kind::Feed)r.h=max(r.h,35.f);
        if(!strcmp(d[i].id,"equipment")){
            const auto &s=ActiveProfile().items[i].symbols;
            const float size=s.size?s.size:18,span=3*size+2*s.gap;
            r.w=s.vertical?size:span;r.h=s.vertical?span:size;
            r.x=CurrentViewport().width-28-r.w;r.y=430-r.h;
        }
        const bool meter=!strcmp(d[i].id,"timer")||!strcmp(d[i].id,"clock")||!strcmp(d[i].id,"speed")||!strcmp(d[i].id,"fps")||!strcmp(d[i].id,"ping")||!strcmp(d[i].id,"snapshot");
        if(meter){const float w=CG_Text_Width_Ext(SampleText(d[i].id),.19f,0,&cgs.media.roundStatsFont)+5.f;r.x+=r.w-w;r.w=w;r.h=14;}
        if(!strcmp(d[i].id,"round_stats") && ActiveProfile().items[i].stats.order[0]){
            ComponentScope scope(d[i].id);
            const int sample[]={9,154,48,65,21};
            DrawStatsGrid(r.x+r.w,r.y,sample);
            continue;
        }
        if(!strcmp(d[i].id,"round_stats")){const float w=CG_Text_Width_Ext("Spree:999",.17f,0,&cgs.media.roundStatsFont)+6.f;r.x+=r.w-w;r.w=w;r.h=49;}
        ComponentScope scope(d[i].id);SetCaptureHint(d[i].id,r);
        vec4_t bg={.04f,.07f,.09f,.8f};
        if(meter){CG_GetHudBackgroundColor(bg);CG_FillRect(r.x,r.y,r.w,r.h,bg);CG_Text_Paint_Ext(r.x+2,r.y+11,.19f,.19f,ink,SampleText(d[i].id),0,0,0,&cgs.media.roundStatsFont);}
        else if(!strcmp(d[i].id,"round_stats")){CG_FillRect(r.x,r.y,r.w,r.h,bg);const char *v[]={"Spree:999","BS:999","HS:999","K:999","D:999"};for(int n=0;n<5;++n)CG_Text_Paint_Ext(r.x+3,r.y+9+n*9,.17f,.17f,ink,v[n],0,0,0,&cgs.media.roundStatsFont);}
        else if(!strcmp(d[i].id,"equipment")){const char *icons[]={"icons/iconw_binoculars_1_select","ui/assets/filter_lives.tga","gfx/flakjacket_axis"};const auto &s=ActiveProfile().items[i].symbols;
            const float size=s.size?s.size:18;
            for(int n=0;n<3;++n){
                const float pos=(s.reverse?2-n:n)*(size+s.gap);
                CG_DrawPic(r.x+(s.vertical?0:pos),r.y+(s.vertical?pos:0),size,size,trap_R_RegisterShaderNoMip(icons[n]));
            }
        }
        else if(!strcmp(d[i].id,"compass")){
            const auto &v=ActiveProfile().items[i];
            if(v.compass.ring)CG_DrawPic(r.x,r.y,r.w,r.h,cgs.media.compassShader);
            if(v.compass.needle)CG_DrawPic(r.x,r.y,r.w,r.h,cgs.media.compass2Shader);
            if(v.compass.markers){
                const float size=v.symbols.size?v.symbols.size:14;
                CG_DrawPic(r.x+r.w*.5f-size*.5f,r.y+r.h*(.5f-v.compass.radius*.005f)-size*.5f,size,size,cgs.media.medicReviveShader);
            }
        }
        else DrawSamplePanel(d[i].id,r);
    }
    samplePass=false;
}
static CanvasPick DrawCanvasOverlay(Rect canvas,float ratio){
    if(grid||microGrid){
        vec4_t g={1,1,1,.5f};
        auto drawGrid=[&](int n,float weight){
            for(int i=1;i<n;i++){
                const float f=static_cast<float>(i)/n;
                CG_FillRect(canvas.x+canvas.w*f,canvas.y,weight,canvas.h,g);
                CG_FillRect(canvas.x,canvas.y+canvas.h*f,canvas.w,weight,g);
            }
        };
        if(microGrid)drawGrid(gridSpacing*gridSpacing,.1f);
        if(grid==3)for(int i=1;2*i<gridSpacing;i++){
            const float f=static_cast<float>(i)/gridSpacing;
            CG_DrawRect_FixedBorder(canvas.x+canvas.w*f,canvas.y+canvas.h*f,canvas.w*(1-2*f),canvas.h*(1-2*f),1.25f,g);
        }
        if(grid>=2)drawGrid(2*gridSpacing,.25f);
        if(grid)drawGrid(gridSpacing,.5f);
    }
    const CanvasPick hovered=CanvasHit((mouseX-canvas.x)/ratio,(mouseY-canvas.y)/ratio,&canvas);
    Rect selectedRect;
    if(Editable(selected)&&ResolvedRect(selected,selectedRect)){
        Rect r={canvas.x+selectedRect.x*ratio,canvas.y+selectedRect.y*ratio,selectedRect.w*ratio,selectedRect.h*ratio};
        CG_DrawRect_FixedBorder(r.x-1,r.y-1,r.w+2,r.h+2,2,accent);
        if(!Locked(selected)){
            int hx=0,hy=0;
            if(dragging&&resizing&&slider<0){hx=resizeX;hy=resizeY;}
            else if(!dragging&&!modal&&Inside(canvas,mouseX,mouseY))ResizeAt(selectedRect,(mouseX-canvas.x)/ratio,(mouseY-canvas.y)/ratio,ratio,hx,hy);
            for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
                if(!dx&&!dy)continue;
                const float x=r.x+r.w*(dx+1)*.5f,y=r.y+r.h*(dy+1)*.5f;
                CG_FillRect(x-3,y-3,6,6,colorBlack);
                CG_FillRect(x-2,y-2,4,4,dx==hx&&dy==hy?colorWhite:accent);
            }
        }
    }
    return hovered;
}
static void CanvasTooltip(const CanvasPick &hovered,Rect canvas){
    int id=hovered.id;
    if(id>=0&&outlines!=2&&!model.Current().items[id].visible)id=hovered.next;
    if(id<0)return;
    const bool enabled=model.Current().items[id].visible;
    const char *name=EditorPicker().names[id];
    auto *font=&cgs.media.limboFont1;
    const float w=CG_Text_Width_Ext(name,.20f,0,font);
    const float x=mouseX+10+w<canvas.x+canvas.w?mouseX+10:mouseX-10-w;
    const float y=max(canvas.y+CG_Text_Height_Ext(name,.22f,0,font)+1.f,mouseY);
    CG_Text_Paint_Ext(x,y,.20f,.22f,enabled?colorGreen:colorRed,name,0,0,ITEM_TEXTSTYLE_SHADOWED,font);
}
void EditorDraw() {
    if(!opened||EditorConsolePaused())return;
    // Win32 engines may queue the release before the final motion in a frame.
    if(dragReleasePending)FinishDrag();
    if(holdAction && trap_Milliseconds()-holdStart>=500){
        int action=holdAction;holdAction=0;
        Action(action);
    }
    Vector4Set(panel,.16f,.2f,.17f,1);
    Vector4Set(button,.23f,.25f,.235f,1);
    Vector4Set(line,.11f,.13f,.12f,1);
    Vector4Set(accent,1,1,0,1);
    if(modal)fullPreview=false;
    widgetCount=0;
    panelPass=false;panelShift=0;
    const float width=CurrentViewport().width;
    const float px=4,pw=196;
    const Rect canvas=EditorCanvas();
    panelLeft=canvas.w;
    panelUnit=(width-panelLeft)/204.f;
    // A 3D head or camera can force an early submission before the exact
    // control cost is known. Allow extra space for dense grids and dialogs.
    const int reserveKiB = (fullPreview ? 8 : 108) + (showHelp || modal ? 32 : 0)
        + (microGrid ? 12 : 0) + (grid ? 4 : 0) + (outlines ? 20 : 0);
    BeginEditorSamples(selected, reserveKiB * 1024);
    DrawSamples();
    BeginEditorControls();
    if(fullPreview){
        const auto hovered=DrawCanvasOverlay(canvas,1.f);
        Text(8,8,"HUD PREVIEW 1:1 - F returns to the editor",.18f,accent,width-16);
        CanvasTooltip(hovered,canvas);
        CG_DrawPic(mouseX,mouseY,20,20,cgs.media.cursorIcon);
        return;
    }
    CG_FillRect(canvas.w,0,width-canvas.w,480,panel);
    CG_FillRect(0,canvas.h,canvas.w,480-canvas.h,panel);
    const float ratio=canvas.w/width;
    const auto hovered=DrawCanvasOverlay(canvas,ratio);

    // Keep the Legacy names underneath the preview. Xmod-only controls retain
    // their native id and the filter accepts either spelling.
    size_t count;const Descriptor *d=Components(count);
    const auto &picker=EditorPicker();
    const int rows=10,columns=max(1,(picker.count+rows-1)/rows);
    const float cell=(canvas.w-2)/columns,pitch=(480.f-canvas.h-4)/rows;
    vec4_t picked={.55f,.56f,.085f,1},over={.29f,.34f,.30f,1};
    int total=0;
    for(int n=0;n<picker.count;n++){
        const int i=picker.order[n];
        if(!all&&!model.Current().items[i].visible)continue;
        if(*filter&&!MatchesFilter(d[i].id)&&!MatchesFilter(picker.names[i]))continue;
        const Rect slot={2+(total/rows)*cell,canvas.h+2+(total%rows)*pitch,cell-1,pitch-1};
        ++total;
        const bool hover=Inside(slot,mouseX,mouseY);
        float *color=model.Current().items[i].visible?colorGreen:colorRed;
        CG_FillRect(slot.x,slot.y,slot.w,slot.h,selected==i?picked:hover?over:button);
        if(Marked(i)||locks[i])CG_DrawRect_FixedBorder(slot.x,slot.y,slot.w,slot.h,1,accent);
        Label({slot.x+1,slot.y,slot.w-2,slot.h},picker.names[i],.17f,color);
        if(widgetCount<160)widgets[widgetCount++]={slot,1000+i,{}};
        Rect r;
        if(!modal&&!showHelp&&!dragging&&hover&&i!=selected&&ResolvedRect(i,r))
            CG_DrawRect_FixedBorder(canvas.x+r.x*ratio-1,canvas.y+r.y*ratio-1,r.w*ratio+2,r.h*ratio+2,2,color);
    }

    panelPass=true;
    const bool builtin=Protected();
    Label(ControlRect({px,4,35,13}),"HUD:",.215f,ink);
    Box({43,4,141,13},DisplayName(model.Current().name),48);
    Box({184,4,14,13},"v",48);
    if(!builtin){
        Box({px,23,62,13},"Save",2);
        Box({138,23,62,13},"Delete",12);
        if(Editable(selected))Box({px,39,196,13},"Reset component",15);
    }
    Box({71,23,62,13},"Clone",13);
    if(builtin&&tab!=3){
        Label(ControlRect({3,38,198,14}),"CANNOT MODIFY DEFAULT HUDS",.22f,colorRed,1,false);
        Label(ControlRect({4,55,196,12}),"EDITING CREATES A CLONE",.18f,colorRed,1,false);
    }else{
        Label(ControlRect({px,55,53,13}),"Name:",.19f,ink);
        Box({60,55,136,13},focus==150?input:profileName,150,true);
    }
    Label(ControlRect({px,70,62,13}),"Parent:",.212f,ink);
    Box({69,70,111,13},*model.Current().parentName?DisplayName(model.Current().parentName):"None",49);
    Box({180,70,14,13},"v",49);
    Label(ControlRect({px,88,196,13}),tab==3?"HUD Profiles":"Position & Size",.228f,ink);
    if(selected>=0&&((tab==5&&d[selected].kind!=Kind::Bar&&strcmp(d[selected].id,"compass"))||(tab==2&&!TimedFeed(d[selected].id)&&strcmp(d[selected].id,"round_stats"))))tab=0;
    if(tab==3){
        panelShift=-54;
        Box({px,190,196,18},"BACK TO COMPONENTS",20);
        profileScroll=min(profileScroll,max(0,static_cast<int>(profiles.size())-6));
        for(int i=profileScroll;i<static_cast<int>(profiles.size())&&i<profileScroll+6;++i)
            Box({px,212.f+18*(i-profileScroll),196,17},DisplayName(profiles[i].c_str()),500+i);
        Box({px,322,24,17},"-",45);Box({px+72,322,24,17},"+",46);
        Text(px+28,325,va("ID %d",exchangeIndex),.13f,ink,43);
        Box({px+100,322,96,17},va("EXPORT V%d",exchangeVersion),47);
        Box({px,346,96,20},"LOAD",11);Box({px+100,346,96,20},"DUPLICATE",13);
        if(!builtin){Box({px,369,96,20},"RENAME",14);Box({px+100,369,96,20},"DELETE",12);}
        Box({px,393,96,18},"SET PARENT",41);Box({px+100,393,96,18},"DETACH",42);
        Box({px,422,96,14},"IMPORT ETL",43);Box({px+100,422,96,14},"EXPORT ETL",44);
        Text(px,411,va("Parent: %s",*model.Current().parentName?DisplayName(model.Current().parentName):"None"),.15f,muted,pw);
    }else if(!Editable(selected))Text(px,195,"Select a component",.17f,accent,pw);
    else {
        const Properties &p=ActiveProfile().items[selected];Rect r=SelectionRect();
        const float values[]={r.x,r.y,r.w,r.h};
        const char *labels[]={"X:","Y:","W:","H:"};
        for(int i=0;i<4;i++){
            const float x=100.f*(i%2),y=104.f+15.6f*(i/2);
            Label(ControlRect({x+6,y,20,13}),labels[i],.19f,ink,2);
            Box({x+30,y,57,13},focus==100+i?input:va("%.1f",values[i]),100+i,true);
        }
        Check(px,135,"Visible",p.visible,110);
        Check(px+100,135,"AutoAdj",p.placement.widthMode==WidthMode::Content,111);
        Check(px,151,"Background",p.background,120);
        Check(px+100,151,"Border",p.border,121);
        const auto *set=OptionsFor(d[selected].id);
        if(!set&&tab==7)tab=0;
        Box({px,170,96,13},"Color",20);
        Box({px+100,170,96,13},set?"Style":"Layout",set?27:24);
        const bool hasFont=d[selected].kind!=Kind::Bar&&d[selected].kind!=Kind::Icon;
        Box({px,186,96,13},hasFont?"Font":"Display",21);
        const bool feed=TimedFeed(d[selected].id);
        if(d[selected].kind==Kind::Bar){
            if(tab==5&&!p.gauge.mode){
                Box({px+100,186,43,13},"Bar",25);
                Box({px+145,186,51,13},"Reset",176);
            }else Box({px+100,186,96,13},"Bar",25);
        }
        if(feed)Box({px+100,186,96,13},"Feed",22);
        if(!strcmp(d[selected].id,"round_stats"))Box({px+100,186,96,13},"Stats",22);
        if(!strcmp(d[selected].id,"compass"))Box({px+100,186,96,13},"Compass",25);
        panelShift=-54;
        if(tab==7&&set){
            const int flags=selected==FindComponent("chat")&&p.plainIcons?1:p.style<0?StyleDefault(d[selected].id):p.style;
            for(int j=0;j<17;++j)if(set->labels[j])
                Check(px+100*(j%2),261+17*(j/2),set->labels[j],(flags>>j)&1,700+j);
            Box({px,415,196,16},"Reset options",717);
        }else if(tab==6){
            const char *names[]={locks[selected]?"Unlock":"Lock",edges?"Edges ON":"Edges OFF","Group","Detach","Stack","Left","Right","Top","Bottom","Distribute Y","Ping stack","Copy style","Paste style",resetNames[resetField],"Reset field","Clear group"};
            for(int j=0;j<16;++j)Box({px+100*(j%2),259.f+19*(j/2),96,17},names[j],400+j);
            Box({px,412,196,17},"HUD scaling",420);
        }else if(tab==8){
            const int m=cg_hudScaleMode.integer;
            const auto scale=DisplayScale();
            Box({px,261,196,18},m==1?"Automatic":m==2?"Custom":"Original",421);
            for(int j=0;j<2;++j){
                const float y=285.f+j*24.f;
                Box({px,y,28,18},"-",422+j*2);
                Label(ControlRect({px+30,y,136,18}),va("%s %.0f%%",j?"Font":"HUD",(j?scale.font:scale.size)*100.f),.19f,ink);
                Box({px+168,y,28,18},"+",423+j*2);
            }
            Text(px,335,"Applies to all profiles",.15f,ink,196);
            Text(px,354,"Boxes: orange marks overlap",.15f,ink,196);
            Box({px,386,196,17},"Reset scaling",426);
            Box({px,409,196,17},"Back to tools",26);
        }else if(tab==5&&!strcmp(d[selected].id,"compass")){
            const auto &c=p.compass;
            Box({px,261,96,19},c.ring?"Ring ON":"Ring OFF",360);
            Box({px+100,261,96,19},c.needle?"Dial ON":"Dial OFF",361);
            Box({px,285,96,19},c.markers?"Markers ON":"Markers OFF",362);
            Box({px+100,285,96,19},p.symbols.size?va("Size %d",p.symbols.size):"Size AUTO",344);
            Box({px,309,96,19},va("Radius %d%%",c.radius),363);
            Box({px+100,309,96,19},va("Zoom %d%%",c.zoom),364);
            Box({px,334,196,18},"Default compass",365);
        }else if(tab==0){
            Box({px,259,96,13},"Main",160,true,p.mainColor);
            Box({px+100,259,96,13},"Second",163,true,p.secondaryColor);
            Box({px,275,96,13},"Backgrnd",161,true,p.backgroundColor);
            Box({px+100,275,96,13},"Border",162,true,p.borderColor);
            Properties copy=p;float *rgba=Colors(copy);
            const char *channels[]={"Red:","Green:","Blue:","Alpha:"};
            for(int i=0;i<4;i++){
                const float y=290.f+i*31.2f;
                Label(ControlRect({px,y,132,13}),channels[i],.19f,ink,2);
                Box({px+138,y,58,13},focus==130+i?input:va("%.1f",rgba[i]*255),130+i,true);
                Slider({px,y+15,196,14},i,rgba[i]);
            }
            Check(px,418,"Main",p.tint,123);
            Check(px+100,418,"Second",p.secondaryTint,129);
        }else if(tab==1){
            Field(px,292,"Scale",104,p.scale,108);
            Slider({px+2,315,190,16},4,(p.scale-.25f)/3.75f);
            if(hasFont){
                Box({px,339,196,18},va("ALIGN: %s  v",alignNames[p.alignment]),124);
                Box({px,361,196,18},va("STYLE: %s  v",styleNames[p.shadow+1]),122);
            }
            const char *states[]={"PLAY","FOLLOW","SPEC","DOWN"};
            for(int j=0;j<4;++j)
                Box({px+(j%2)*100,383.f+(j/2)*21,96,18},va("%s %s",states[j],p.hideWhen&(1<<j)?"OFF":"ON"),348+j);
        }else if(tab==2&&!strcmp(d[selected].id,"round_stats")){
            const StatsStyle &s=p.stats;
            if(!s.order[0])Box({px,291,196,18},"CUSTOMIZE STATS",300);
            else{
                Box({px,290,96,15},va("Columns %d",s.columns),302);
                Box({px+100,290,96,15},s.font?"Barlow":"Condensed",303);
                Box({px,307,96,15},va("Font %d%%",s.size),304);
                Box({px+100,307,96,15},va("Padding %d",s.padding),305);
                Box({px,324,96,15},va("Gap %d",s.spacing),306);
                Box({px+100,324,96,15},va("Min W %d",s.minimum),307);
                const char *names[]={"Spree","BS","HS","Kills","Deaths"};
                for(int j=0;j<5;++j){
                    const char *at=strchr(s.order,'0'+j);
                    float y=341.f+j*15;
                    Box({px,y,70,14},va("%s  %s",names[j],at?va("#%d",int(at-s.order)+1):"OFF"),308+j);
                    Box({px+72,y,86,14},focus==320+j?input:s.labels[j],320+j,true);
                    if(at && at>s.order)Box({px+160,y,36,14},"UP",313+j);
                }
                Box({px,417,196,14},"DEFAULT STATS",301);
            }
        }else if(tab==2&&feed){
            if(MessageList(d[selected].id)){
                Box({px,261,96,17},p.rows?va("Lines %d",p.rows):"Lines AUTO",340);
                Box({px+100,261,96,17},p.iconSize?va("Icon %d",p.iconSize):"Icon AUTO",341);
                Box({px,281,96,17},p.newestFirst?"Newest top":"Newest bottom",342);
                if(strcmp(d[selected].id,"chat"))Box({px+100,281,96,17},p.plainIcons?"Plain icons":"Team colors",343);
                if(PopupList(d[selected].id)){
                    const int rows=PopupRows(p.rows,cg_numPopups.integer);
                    if(!rows)Text(px,419,"Off (cg_numPopups 0)",.16f,accent,196);
                    else if(p.positioned && p.placement.HasFrame() && !Locked(selected))
                        Box({px,419,196,16},va("Fit height (%d)",rows),352);
                    else Text(px,419,va("Line limit: %d",rows),.16f,muted,196);
                }
            }
            if(TimedFeed(d[selected].id)){
            const float times[]={p.feedTime,p.feedStay,p.feedFade};
            const char *names[]={"Show sec","Stay sec","Fade sec"};
            for(int i=0;i<3;i++){Field(px,301.f+41*i,names[i],140+i,times[i],108);Slider({px+2,319.f+41*i,190,16},5+i,times[i]/30);}
            }
        }else if(tab==5 && SupportsGauge(selected) && p.gauge.mode){
            const GaugeStyle &g=p.gauge;
            const char *modes[]={"","UP","RIGHT","DOWN","LEFT","RING CW","RING CCW"};
            const char *numbers[]={"OFF","INSIDE","OUTSIDE"};
            Box({px,261,196,17},va("FILL: %s",modes[g.mode]),331);
            Box({px,281,96,17},va("Segments %d",g.segments),332);
            Box({px+100,281,96,17},va("Gap %d",g.gap),333);
            Box({px,301,96,17},va("Warn %d%%",g.warning),334);
            Box({px+100,301,96,17},g.gradient?"BLEND ON":"BLEND OFF",337);
            Box({px,321,96,17},va("%% %s",numbers[g.number]),335);
            Box({px+100,321,96,17},g.icon?"ICON ON":"ICON OFF",336);
            if(g.mode>=5)ArcFields(px,342,18,p);
            Box({px,416,196,16},"RESTORE BASE BAR",339);
        }else if(tab==5&&d[selected].kind==Kind::Bar){
            const int flags=EffectiveBarStyle(d[selected].id,p);
            const float spacing=p.circular?15.5f:19.f;
            for(int i=0;i<14;++i)
                Check(px+100*(i%2),259.f+spacing*(i/2),barLabels[i],(flags>>i)&1,barActions[i]);
            if(p.circular)ArcFields(px,369,16,p);
            else if(SupportsGauge(selected))Box({px,398,196,20},"CUSTOMIZE BAR",330);
        }else{
            if(d[selected].kind==Kind::Bar&&p.gauge.mode){
                const char *names[]={"Edge","Thin","Decor","Icon","Needle"};
                for(int j=0;j<5;j++)Box({px+j*39.f,264,38,18},va("%s%s",p.barExtras&(256<<j)?"+":"",names[j]),720+j);
            }
            const char *anchors[]={"TL","Top","TR","Right","BR","Bottom","BL","Left","Center"};
            const Placement shown=ProfilePlacement(model.Current(),selected);
            Box({px,291,96,18},va("Self: %s",anchors[static_cast<int>(shown.self)]),112);
            Box({px+100,291,96,18},va("Target: %s",anchors[static_cast<int>(shown.target)]),113);
            Box({px,314,196,18},p.placement.parent<0?"PARENT: SCREEN":va("PARENT: %s",d[p.placement.parent].id),114);
            Box({px,337,196,18},p.placement.stacked?"STACK ON":"STACK OFF",115);
            Field(px,360,"Gap",105,p.placement.gap,108);
            const char *id=d[selected].id;
            if(!strcmp(id,"equipment")||!strcmp(id,"compass")||!strcmp(id,"weapon_icon")){
                const auto &s=p.symbols;
                Box({px,385,96,18},s.size?va("Size %d",s.size):"Size AUTO",344);
                if(!strcmp(id,"equipment")){
                    Box({px+100,385,96,18},va("Gap %d",s.gap),345);
                    Box({px,406,96,18},s.vertical?"Vertical":"Horizontal",346);
                    Box({px+100,406,96,18},s.reverse?"Reversed":"Normal",347);
                }
            }
        }
    }
    // Keep Xmod's extra controls separate from the Legacy property tabs.
    panelShift=0;
    const char *tools[]={va("Grid %d",grid),snap?"Snap +":"Snap",outlines==2?"All boxes":outlines?"Visible":"Boxes",va("1/%d",gridSpacing),samples?"Samples":"Live",all?"All":"Visible",microGrid?"Fine +":"Fine"};
    const int actions[]={8,16,17,18,9,10,19};
    for(int k=0;k<7;k++)Box({px+(k%4)*50,386.f+(k/4)*16,46,14},tools[k],actions[k]);
    if(Editable(selected))Box({px+150,402,46,14},"Tools",26);
    const bool layoutButton=Editable(selected)&&OptionsFor(d[selected].id);
    Box({px,418,layoutButton?126.f:196.f,14},focus==151?input:(*filter?filter:"Filter components..."),151,true);
    if(layoutButton)Box({px+130,418,66,14},"Layout",24);
    Box({px,435,builtin?196.f:60.f,14},"Profiles",23);
    if(!builtin){
        Box({px+62,435,46,14},"Apply",3);Box({px+110,435,42,14},"Undo",6);Box({px+154,435,42,14},"Redo",7);
    }
    if(Editable(selected))Label(ControlRect({px,451,196,13}),d[selected].id,.165f,accent);
    Box({0,467,146,13},"Toggle Help",40);Box({148,467,56,13},"Close",4);
    if(holdAction){
        const float fraction=Com_Clamp(0,1,(trap_Milliseconds()-holdStart)/500.f);
        CG_FillRect(holdButton.x,holdButton.y+holdButton.h-3,holdButton.w*fraction,3,accent);
    }
    if((modal==7||modal==8)&&Editable(selected)){
        widgetCount=0;
        const Properties &p=model.Current().items[selected];
        const bool styles=modal==7;
        const int rows=styles?8:4;
        const float top=styles?266.f:309.f;
        if(panel[3]==1.f)CoverEditorControls({panelLeft,top-3,width-panelLeft,rows*18.f+6});
        CG_FillRect(panelLeft,top-3,width-panelLeft,rows*18+6,panel);
        for(int i=0;i<rows;++i){
            const int v=styles?(i?textStyles[i-1]:-1):i;
            const bool active=v==(styles?p.shadow:p.alignment);
            const char *label=styles?styleNames[v+1]:alignNames[v];
            Box({px,top+i*18,196,17},va("%s%s",active?"* ":"",label),(styles?730:740)+i);
        }
    }else if(modal==5||modal==6){
        widgetCount=0;
        const int rows=min(19,int(profiles.size()));
        profileScroll=min(profileScroll,max(0,int(profiles.size())-rows));
        if(panel[3]==1.f)CoverEditorControls({panelLeft,1,width-panelLeft,40+rows*18.f});
        CG_FillRect(panelLeft,1,width-panelLeft,40+rows*18,panel);
        Box({px,3,196,16},modal==5?"Choose HUD   ^":"Choose parent   ^",33);
        if(modal==6)Box({px,22.f+rows*18,196,17},"No parent",42);
        for(int i=0;i<rows;i++){
            const int j=i+profileScroll;
            const char *name=profiles[j].c_str();
            Box({px,21.f+i*18,196,17},va("%s%s%s",!Q_stricmp(name,modal==6?model.Current().parentName:model.Current().name)?"* ":"",DisplayName(name),BuiltinProfile(name)?"  [locked]":""),500+j);
        }
    }else if(modal){panelPass=false;widgetCount=0;vec4_t shade={0,0,0,.8f};CG_FillRect(0,0,width,480,shade);const float x=width*.5f-170;CG_FillRect(x,170,340,132,panel);CG_DrawRect_FixedBorder(x,170,340,132,1,accent);
        Text(x+12,182,modal==1?"UNSAVED HUD CHANGES":modal==2?"RESTORE DEFAULT LAYOUT?":modal==3?"DISCARD CHANGES AND LOAD?":va("DELETE HUD %s?",profileName),.19f,accent,316);
        if(modal==1){Box({x+12,218,98,24},"SAVE & CLOSE",30);Box({x+120,218,98,24},"KEEP SESSION",31);Box({x+228,218,98,24},"DISCARD",32);Box({x+120,260,98,24},"BACK",33);}
        else {Box({x+45,224,112,26},"CONFIRM",modal==2?34:modal==3?35:36);Box({x+183,224,112,26},"BACK",33);}
    }
    panelPass=false;
    const auto hint=[&](const char *s){
        const float y=mouseY<30?canvas.h-15:0;
        CG_FillRect(0,y,canvas.w,15,panel);
        Label({4,y,canvas.w-8,15},s,.17f,ink,0);
    };
    if(*status&&!modal&&trap_Milliseconds()-statusTime<2800)hint(status);
    if(showHelp&&!modal){
        const char *tips[]={"HUD EDITOR   /   H to close","Drag edges to resize. Shift keeps proportions.","Wheel resizes. Alt + wheel scales.","Arrows move. Ctrl fine, Shift fast, Alt resizes.","Home / End / PgUp / PgDn align. Ins centers.","V toggles visibility. Ctrl + Shift + V shows all.","C grid, D spacing, O subdivisions, A snap","L boxes, T solo, N samples, F preview, S/R/M shape","Ctrl + Z / Y undo and redo. Right click deselects."};
        CG_FillRect(canvas.x+10,45,canvas.w-20,210,panel);
        for(int i=0;i<9;i++)Text(canvas.x+20,55.f+21*i,tips[i],.16f,i?ink:accent,canvas.w-40);
    }
    if(!modal && !dragging && !showHelp){
        size_t count;const Descriptor *descriptors=Components(count);
        CanvasTooltip(hovered,canvas);
        for(int i=0;i<widgetCount;++i)if(Inside(widgets[i].rect,mouseX,mouseY)){
            const int a=widgets[i].action;const char *help=nullptr;
            if(a==2)help="Save and verify on disk. Keep the previous valid generation.";
            else if(a==3)help="Apply for this session. Use Save to keep changes after restart.";
            else if(a==4)help="Close with a choice to save, keep the session or discard changes.";
            else if(a==12)help="Hold for 0.5 s, then confirm to delete the active HUD.";
            else if(a==13)help="Hold for 0.5 s to create and select a copy.";
            else if(a==15)help="Hold for 0.5 s to reset this component to HUD 0.";
            else if(a==48)help="Choose a HUD. Editing a locked HUD creates a copy.";
            else if(a==49)help="Change parent. Unmodified settings follow the new parent.";
            else if(a>=1000)help=va("%s  |  Click to select, V toggles visibility.",descriptors[a-1000].id);
            else if(a==17)help="Orange marks overlap with your selection. Red marks hidden or out-of-bounds frames.";
            else if(a==26)help="Group, stack or align components. Ctrl-click to select several. Change HUD scaling.";
            else if(a==8)help="C cycles grid levels, O toggles the fine grid. A snaps to either grid.";
            else if(a==9)help="Switch isolated example data on/off. Actual game state stays untouched.";
            else if(a>=100&&a<=105)help="Enter a number; Enter confirms, Escape cancels the field.";
            else if(a>=144&&a<=147)help=a==144?"Circle points: 3 to 256.":a==147?"Thickness: 1 to 32 units.":"Angle: 0 to 360 degrees.";
            else if(a==120||a==121)help="A dash keeps the component default. Click to switch between off, on and default.";
            else if(a>=160&&a<=163)help="Choose a color target. RGB and opacity use 0 to 255. The swatches show transparency.";
            else if(a==176)help="Reset bar flags and arc settings. The current position and size stay unchanged.";
            else if(a==124)help="CENTER2 centers a group of lines while preserving their relative alignment.";
            else if(a==122)help="Choose a text style or use the component default.";
            else if(a==114)help="Cycle positioned parent components. Cyclic dependencies are rejected.";
            else if(a==115)help="Stack after the parent; hidden parent rows collapse.";
            else if(a==340 && selected>=0 && PopupList(descriptors[selected].id))help="AUTO uses cg_numPopups. Choose 1 to 20 per feed. A global zero hides all feeds.";
            else if(a==352)help="Fit the frame to single-line messages. Wrapped messages use extra space.";
            if(help)hint(help);break;
        }
    }
    // The arrow tip in ui/assets/3_cursor3 is at the top left.
    CG_DrawPic(mouseX,mouseY,20,20,cgs.media.cursorIcon);
}
void EditorMouseDelta(int dx,int dy) {
    if(!opened)return;
    // Multiview and other overlays also own cgs.cursorX/Y. Never accumulate from it.
    EditorMouse(static_cast<int>(Com_Clamp(0,CurrentViewport().width,mouseX+dx)),
                static_cast<int>(Com_Clamp(0,480,mouseY+dy)));
}
void EditorMouse(int x,int y) {
    if(EditorConsolePaused())return;
    ++mouseEvents;
    mouseX=static_cast<float>(x);mouseY=static_cast<float>(y);
    if(holdAction&&!Inside(holdButton,mouseX,mouseY))holdAction=0;
    if(!opened||!dragging)return;
    if(slider>=0){Slide();return;}
    if(!moved&&fabs(mouseX-dragX)<1.5f&&fabs(mouseY-dragY)<1.5f)return;
    clickNext=-1;
    if(!Editable(selected)||Locked(selected)||!EnsureEditable()){
        dragging=false;resizing=false;
        return;
    }
    moved=true;
    Rect c=EditorCanvas();const float s=c.w/CurrentViewport().width;Rect r=dragRect;
    const float stepX=GridStep(CurrentViewport().width),stepY=GridStep(480.f);
    if(resizing){
        if(resizeX){
            float edge=r.x+(resizeX>0?r.w:0.f)+(mouseX-dragX)/s;
            if(GridActive())edge=SnapValue(edge,stepX);
            r.w=max(2.f,resizeX>0?edge-r.x:r.x+r.w-edge);
        }
        if(resizeY){
            float edge=r.y+(resizeY>0?r.h:0.f)+(mouseY-dragY)/s;
            if(GridActive())edge=SnapValue(edge,stepY);
            r.h=max(2.f,resizeY>0?edge-r.y:r.y+r.h-edge);
        }
        if(trap_Key_IsDown(K_SHIFT)&&dragRect.w>0&&dragRect.h>0){
            const float sw=r.w/dragRect.w,sh=r.h/dragRect.h;
            const float factor=max(2.f/min(dragRect.w,dragRect.h),resizeX&&resizeY?max(sw,sh):resizeX?sw:sh);
            r.w=dragRect.w*factor;r.h=dragRect.h*factor;
            if(!resizeX)r.x+=(dragRect.w-r.w)*.5f;
            if(!resizeY)r.y+=(dragRect.h-r.h)*.5f;
        }
        if(resizeX<0)r.x+=dragRect.w-r.w;
        if(resizeY<0)r.y+=dragRect.h-r.h;
    }else{
        r.x+=(mouseX-dragX)/s;
        r.y+=(mouseY-dragY)/s;
        if(GridActive()){
            r.x=SnapValue(r.x,stepX);
            r.y=SnapValue(r.y,stepY);
        }
    }
    if(edges&&!resizing&&!GridActive()&&!ResizeModifier()){
        size_t count;Components(count);
        float dx=5,dy=5;
        for(int i=-1;i<int(count);++i){
            Rect a={0,0,CurrentViewport().width,480};
            if(i>=0&&(Below(i,selected)||!DisplayRect(i,a)))continue;
            const float xs[]={a.x-r.x,a.x+a.w-r.x-r.w,a.x+a.w-r.x,a.x-r.x-r.w,a.x-r.x+(a.w-r.w)*.5f};
            const float ys[]={a.y-r.y,a.y+a.h-r.y-r.h,a.y+a.h-r.y,a.y-r.y-r.h,a.y-r.y+(a.h-r.h)*.5f};
            for(float x:xs)if(std::fabs(x)<std::fabs(dx))dx=x;
            for(float y:ys)if(std::fabs(y)<std::fabs(dy))dy=y;
        }
        if(dx<5)r.x+=dx;if(dy<5)r.y+=dy;
    }
    r.x=Com_Clamp(0.f,max(0.f,CurrentViewport().width-r.w),r.x);
    r.y=Com_Clamp(0.f,max(0.f,480.f-r.h),r.y);
    Profile candidate=dragProfile;Properties p=Positioned(candidate.items[selected],r);
    if(resizing){p.placement.widthMode=WidthMode::Fixed;}
    candidate.items[selected]=p;if(ValidateProfile(candidate))SetActiveProfile(candidate);
}
void EditorKey(int key,bool down) {
    if(EditorConsolePaused())return;
    ++keyEvents;lastKey=key;
    if(!opened)return;
    if(!down){if(key==K_MOUSE1){holdAction=0;if(dragging)dragReleasePending=true;}return;}
    if(holdAction){if(key==K_ESCAPE||key==K_MOUSE2)holdAction=0;return;}
    if(dragReleasePending)FinishDrag();
    if(key==K_MOUSE2){
        solo=false;
        if(showHelp){showHelp=false;return;}
        if(modal){Action(33);return;}
        focus=-1;
        if(dragging){dragging=false;slider=-1;Publish();}
        selected=-1;selection.clear();clickNext=-1;tab=0;
        return;
    }
    if(focus>=0){
        // Merely visiting a field must not materialize an inherited style, round
        // a slider value or create a clone of a protected profile.
        const auto finishField=[](){
            if(fieldEdited)return CommitInput();
            focus=-1;
            return true;
        };
        if(key==K_MOUSE1){if(finishField())EditorKey(key,down);return;}
        if(key==K_TAB){
            const int old=focus;
            if(!finishField())return;
            // Navigate only the fields currently shown. Scale and gap are on different tabs.
            const int step=trap_Key_IsDown(K_SHIFT)?-1:1;
            for(int i=0;i<widgetCount;++i)if(widgets[i].action==old){
                for(int j=1;j<=widgetCount;++j){
                    int next=widgets[(i+step*j+widgetCount)%widgetCount].action;
                    if((next>=100&&next<=105)||(next>=130&&next<=133)||(next>=140&&next<=142)||
                       (next>=144&&next<=147)||next==150||next==151||(next>=320&&next<325)){
                        if(next>=100&&next<=105&&Locked(selected))continue;
                        BeginInput(next);return;
                    }
                }
                break;
            }
            return;
        }
        if(key=='a' && trap_Key_IsDown(K_CTRL)){selectAll=true;return;}
        if(key==K_ENTER||key==K_KP_ENTER){finishField();return;}if(key==K_ESCAPE){focus=-1;return;}
        if(key==K_BACKSPACE){fieldEdited=true;size_t n=std::strlen(input);if(selectAll){input[0]=0;selectAll=false;}else if(n)input[n-1]=0;return;}
        if(key & K_CHAR_FLAG){int c=key&~K_CHAR_FLAG;size_t n=std::strlen(input);if(c>=32&&c<=126&&n<sizeof(input)-1){fieldEdited=true;if(selectAll){input[0]=0;n=0;selectAll=false;}input[n]=static_cast<char>(c);input[n+1]=0;}return;}
        return;
    }
    if(key==K_ESCAPE&&fullPreview&&!dragging){fullPreview=false;return;}
    if(key==K_ESCAPE&&showHelp){showHelp=false;return;}
    if(key==K_ESCAPE && dragging){dragging=false;slider=-1;dragReleasePending=false;Publish();return;}
    if(key==K_ESCAPE){if(modal)Action(33);else Action(1);return;}
    int a=-1,b=-1;if(cgDC.getKeysForBinding)cgDC.getKeysForBinding("edithud",&a,&b);
    const EditorShortcut shortcut=ResolveEditorShortcut(key,a,b,modal);
    if(shortcut==EditorShortcut::Toggle){fullPreview=false;Action(1);return;}
    if(shortcut==EditorShortcut::Preview&&!dragging){fullPreview=!fullPreview;showHelp=false;return;}
    if(modal){
        if((modal==5||modal==6)&&(key==K_MWHEELUP||key==K_MWHEELDOWN))profileScroll=max(0,profileScroll+(key==K_MWHEELUP?-1:1));
        if(modal==1&&(key==K_ENTER||key==K_KP_ENTER)){Action(30);return;}
        if(key==K_MOUSE1){
            for(int i=0;i<widgetCount;++i)if(Inside(widgets[i].rect,mouseX,mouseY)){Action(widgets[i].action);return;}
            if(modal>=5)modal=0;
        }
        return;
    }
    if(dragging)return;
    if(key==K_F1||key=='h'){fullPreview=false;showHelp=!showHelp;return;}
    if(key=='v'&&trap_Key_IsDown(K_CTRL)&&trap_Key_IsDown(K_SHIFT)){
        bool changed=false;
        for(const auto &item:model.Current().items)if(!item.visible)changed=true;
        if(!changed||!EnsureEditable())return;
        Profile next=model.Current();
        for(auto &item:next.items)item.visible=true;
        if(model.Replace(next))Publish();
        return;
    }
    if(key=='v'&&Editable(selected)){Action(110);return;}
    if(key=='n'){Action(9);return;}
    if(key=='t'){solo=selected>=0&&!solo;Note(solo?"Solo preview":"All components");return;}
    if(key=='c'){Action(8);return;}
    if(key=='o'){Action(19);return;}
    if(key=='d'){Action(18);return;}
    if(key=='l'){outlines=(outlines+1)%3;return;}
    if(key=='a'){Action(16);Note(!snap?"Snap off":GridActive()?"Snap on":"Snap enabled. Show a grid with C or O.");return;}
    if(key==K_F2){fullPreview=false;if(Protected())Action(23);BeginInput(150);return;}if(key==K_F3){fullPreview=false;BeginInput(151);return;}
    if(key==K_ENTER||key==K_KP_ENTER){if(trap_Key_IsDown(K_CTRL))Action(3);else if(Editable(selected)&&!Locked(selected)){fullPreview=false;BeginInput(100);}return;}
    const bool ctrl=trap_Key_IsDown(K_CTRL);
    const bool shift=trap_Key_IsDown(K_SHIFT);
    if(ctrl&&(key=='z'||key=='Z')){Action(6);return;}if(ctrl&&(key=='y'||key=='Y')){Action(7);return;}
    if(Editable(selected)&&Locked(selected)&&(key==K_MWHEELUP||key==K_MWHEELDOWN||key==K_HOME||key==K_END||key==K_INS||key==K_PGUP||key==K_PGDN||key==K_LEFTARROW||key==K_RIGHTARROW||key==K_UPARROW||key==K_DOWNARROW))return;
    if(Editable(selected)&&!Locked(selected)&&!ctrl&&(key=='s'||key=='r'||key=='m')){
        Rect r=SelectionRect();float side=max(r.w,r.h);
        if(key=='s')r.w=r.h=side;
        else if(key=='m'){float w=r.w;r.w=r.h;r.h=w;}
        else if(r.w>r.h)r.h=max(1.f,side*.2f);
        else r.w=max(1.f,side*.2f);
        Properties p=Positioned(model.Current().items[selected],r);
        p.placement.widthMode=WidthMode::Fixed;
        Change(p);return;
    }
    if(key==K_MWHEELUP||key==K_MWHEELDOWN){
        if(!fullPreview&&mouseX>=EditorCanvas().w){
            if(tab==3&&mouseY>=158&&mouseY<266)profileScroll=max(0,profileScroll+(key==K_MWHEELUP?-1:1));
            return;
        }
        if(!Editable(selected)||!Inside(EditorCanvas(),mouseX,mouseY))return;
        Properties p=model.Current().items[selected];
        const float delta=(key==K_MWHEELUP?1.f:-1.f)*(GridActive()?GridStep(480.f):ctrl?.1f:shift?5.f:1.f);
        if(ResizeModifier()){
            p.placement=ProfilePlacement(model.Current(),selected);
            p.scale=Com_Clamp(.25f,4,p.scale+delta*.01f);
        }
        else {
            Rect r=SelectionRect();
            if(r.w+delta<1||r.h+delta<1)return;
            r.x-=delta*.5f;r.y-=delta*.5f;r.w+=delta;r.h+=delta;
            p=Positioned(p,r);p.placement.widthMode=WidthMode::Fixed;
        }
        Change(p);return;
    }
    if(Editable(selected)&&(key==K_HOME||key==K_END||key==K_INS||key==K_PGUP||key==K_PGDN)){
        Rect r=SelectionRect();
        const float cx=(CurrentViewport().width-r.w)*.5f,cy=(480-r.h)*.5f;
        if(key==K_HOME)r.x=r.x<=cx+.001f?0:cx;
        if(key==K_END)r.x=r.x<cx-.001f?cx:2*cx;
        if(key==K_PGUP)r.y=r.y<=cy+.001f?0:cy;
        if(key==K_PGDN)r.y=r.y<cy-.001f?cy:2*cy;
        if(key==K_INS){r.x=cx;r.y=cy;}
        Change(Positioned(model.Current().items[selected],r));return;
    }
    if(key==K_TAB){
        if(ctrl){
            size_t count;const Descriptor *d=Components(count);
            int next=(tab+1)%8;if(next==7&&(selected<0||!OptionsFor(d[selected].id)))next=0;
            if(next==2&&(selected<0||(!TimedFeed(d[selected].id)&&strcmp(d[selected].id,"round_stats"))))next=3;
            if(next==5&&(selected<0||d[selected].kind!=Kind::Bar&&strcmp(d[selected].id,"compass")))next=6;
            Action(20+next);
        }
        else{
            const auto &picker=EditorPicker();
            int next=Editable(selected)?picker.rank[selected]:shift?0:-1;
            for(int j=0;j<picker.count;++j){
                next=(next+picker.count+(shift?-1:1))%picker.count;
                const int id=picker.order[next];
                if(!all&&!model.Current().items[id].visible)continue;
                size_t count;
                if(*filter&&!MatchesFilter(Components(count)[id].id)&&!MatchesFilter(picker.names[id]))continue;
                Action(1000+id);break;
            }
        }
        return;
    }

    if(key==K_MOUSE1){
        if(showHelp){showHelp=false;return;}
        for(int i=0;i<widgetCount;++i)if(Inside(widgets[i].rect,mouseX,mouseY)){
            int id=widgets[i].action;
            if(id==12||id==13||id==15){
                holdAction=id;holdButton=widgets[i].rect;holdStart=trap_Milliseconds();
                Note("Hold for half a second. Release or move away to cancel.");return;
            }
            if(id==204&&Editable(selected)&&Locked(selected))return;
            if(id>=200&&id<=211&&Editable(selected)){
                slider=id-200;track=widgets[i].rect;dragProfile=model.Current();
                dragging=true;Slide();return;
            }
            if(ctrl&&id>=1000){SelectMore(id-1000);return;}
            Action(id);return;
        }
        Rect c=EditorCanvas();if(Inside(c,mouseX,mouseY)) {
            const float s=c.w/CurrentViewport().width,vx=(mouseX-c.x)/s,vy=(mouseY-c.y)/s;
            const CanvasPick hit=CanvasHit(vx,vy);
            Rect r;
            resizing=!ctrl&&Editable(selected)&&!Locked(selected)&&ResolvedRect(selected,r)&&ResizeAt(r,vx,vy,s,resizeX,resizeY);
            // A press on an edge starts a resize only if the pointer moves.
            // Stationary clicks must still reach a smaller box under a handle.
            clickNext=resizing&&hit.id!=selected?hit.id:hit.next;
            if(!resizing){
                if(hit.id<0)return;
                if(ctrl){SelectMore(hit.id);return;}
                r=hit.rect;
                Action(1000+hit.id);
            }
            moved=false;dragging=true;dragReleasePending=false;
            dragX=mouseX;dragY=mouseY;dragRect=r;dragProfile=model.Current();return;
        }return;
    }
    if(Editable(selected)&&(key==K_LEFTARROW||key==K_RIGHTARROW||key==K_UPARROW||key==K_DOWNARROW)) {
        Rect r=SelectionRect();
        const bool horizontal=key==K_LEFTARROW||key==K_RIGHTARROW;
        const bool resize=ResizeModifier();
        const float step=GridActive()?GridStep(horizontal&&!resize?CurrentViewport().width:480.f):ctrl?.1f:shift?5.f:1.f;
        float &axis=resize?(horizontal?r.w:r.h):(horizontal?r.x:r.y);
        axis+=(key==K_LEFTARROW||key==K_UPARROW)?-step:step;
        if(GridActive())axis=SnapValue(axis,step);
        if(resize)axis=max(GridActive()?step:1.f,axis);
        Properties p=Positioned(model.Current().items[selected],r);
        if(resize){
            p.placement.widthMode=WidthMode::Fixed;
        }
        Change(p);
    }
}
void EditorCommand() {
    char action[32],arg[80],value[80];trap_Argv(1,action,sizeof(action));trap_Argv(2,arg,sizeof(arg));trap_Argv(3,value,sizeof(value));
    if(!Q_stricmp(action,"perf")){CG_HudPerfProbe();return;}
    if(!*action||!Q_stricmp(action,"open")){if(!opened)EditorToggle();return;}
    SyncVisibility(true);
    if(!opened){CG_Printf("[skipnotify]Open edithud first.\n");return;}
    if(dragging||holdAction||(modal&&Q_stricmp(action,"cancel")))return;
    if(!Q_stricmp(action,"clone")){CloneCurrent(arg);return;}
    if(!Q_stricmp(action,"parents")){Action(49);return;}
    if(!Q_stricmp(action,"profiles")){Action(48);return;}
    if(!Q_stricmp(action,"load")&&SafeProfileName(arg)){Q_strncpyz(profileName,arg,sizeof(profileName));Action(11);return;}
    if(!Q_stricmp(action,"mark")){SelectMore(FindComponent(arg));return;}
    if(!Q_stricmp(action,"tool")){
        const char *commands[]={"lock","edges","group","detach","stack","left","right","top","bottom","distribute","pingstack","copy","paste","field","reset","clear"};
        for(int n=0;n<16;++n)if(!Q_stricmp(arg,commands[n])){DesignTool(400+n);return;}
        return;
    }
    if(!Q_stricmp(action,"tab")){
        if(!Q_stricmp(arg,"options")){Action(27);return;}
        if(!Q_stricmp(arg,"style")){
            size_t count;
            Action(Editable(selected)&&OptionsFor(Components(count)[selected].id)?27:24);return;
        }
        if(!Q_stricmp(arg,"display")){Action(21);return;}
        if(!Q_stricmp(arg,"tools")){Action(26);return;}
        if(!Q_stricmp(arg,"scaling")){Action(420);return;}
        if(!Q_stricmp(arg,"stats") && selected==FindComponent("round_stats")){Action(22);return;}
        const char *names[]={"color","font","feed","profiles","layout","bar"};
        for(int i=0;i<6;i++)if(!Q_stricmp(arg,names[i])){Action(20+i);return;}
        return;
    }
    if(!Q_stricmp(action,"parent")){
        if(!Q_stricmp(arg,"none"))Action(42);
        else if(SafeProfileName(arg)){Q_strncpyz(profileName,arg,sizeof(profileName));Action(41);}
        return;
    }
    if(!Q_stricmp(action,"color")&&Editable(selected)){
        const char *names[]={"main","background","border","secondary"};
        for(int i=0;i<4;i++)if(!Q_stricmp(arg,names[i])){Action(160+i);return;}
        return;
    }
    if(!Q_stricmp(action,"bounds")){
        size_t count;const Descriptor *d=Components(count);
        for(int i=0;i<int(count);++i){
            Rect r;if(Editable(i)&&ResolvedRect(i,r))
                CG_Printf("[skipnotify]HUD rect %s %.1f %.1f %.1f %.1f\n",d[i].id,r.x,r.y,r.w,r.h);
        }
        return;
    }
    if(!Q_stricmp(action,"select")){focus=-1;int i=FindComponent(arg);if(i>=0)Action(1000+i);return;}
    if(!Q_stricmp(action,"set")){
        if(!Editable(selected))return;
        if(!Q_stricmp(arg,"lines")){
            size_t count;
            if(!PopupList(Components(count)[selected].id))return;
            char *end=nullptr;
            const long n=strtol(value,&end,10);
            if(!*value || *end || n<0 || n>MaxPopupRows){Note("Enter 0 for AUTO or 1 to 20 lines.");return;}
            Properties p=model.Current().items[selected];p.rows=int(n);ChangePopup(p);return;
        }
        if(selected==FindComponent("compass")){
            auto v=model.Current().items[selected];
            const char *names[]={"zoom","radius","markers","ring","needle","markerSize"};
            for(int i=0;i<6;++i)if(!Q_stricmp(arg,names[i])){
                const int n=atoi(value);
                switch(i){
                case 0:v.compass.zoom=n;break;
                case 1:v.compass.radius=n;break;
                case 2:v.compass.markers=n!=0;break;
                case 3:v.compass.ring=n!=0;break;
                case 4:v.compass.needle=n!=0;break;
                case 5:v.symbols.size=n;break;
                }
                Change(v);return;
            }
        }
        if(!Q_stricmp(arg,"segments") && SupportsGauge(selected)){
            const int count=atoi(value);if(count<1||count>32)return;
            Properties p=model.Current().items[selected];
            if(!p.gauge.mode)p.gauge=GaugeStyle{1,1,1,25,0,0,0};
            p.gauge.segments=count;Change(p);return;
        }
        if(!Q_stricmp(arg,"columns") && selected==FindComponent("round_stats")){
            const int columns=atoi(value);if(columns<1||columns>5)return;
            if(!model.Current().items[selected].stats.order[0])Action(300);
            Properties p=model.Current().items[selected];p.stats.columns=columns;Change(p);return;
        }
        if(!Q_stricmp(arg,"style")){
            Properties p=model.Current().items[selected];p.style=atoi(value);Change(p);return;
        }
        if(!Q_stricmp(arg,"textstyle")){
            int n=atoi(value);if(n>=0&&n<=6){Properties p=model.Current().items[selected];p.shadow=textStyles[n];Change(p);}
            return;
        }
        const char *channels[]={"red","green","blue","alpha"};
        for(int i=0;i<4;i++)if(!Q_stricmp(arg,channels[i])){focus=130+i;Q_strncpyz(input,value,sizeof(input));CommitInput();return;}
        if(!Q_stricmp(arg,"circular")){
            size_t count;const Descriptor *d=Components(count);
            if(d[selected].kind==Kind::Bar&&model.Current().items[selected].circular!=(atoi(value)!=0))Action(170);
            return;
        }
        const char *names[]={"x","y","width","height","scale","gap"};for(int i=0;i<6;++i)if(!Q_stricmp(arg,names[i])){if(Locked(selected))return;focus=100+i;Q_strncpyz(input,value,sizeof(input));CommitInput();return;}
        if(!Q_stricmp(arg,"visible")){Properties p=model.Current().items[selected];p.visible=atoi(value)!=0;Change(p);return;}
    }
    if(!Q_stricmp(action,"save")){if(*arg&&!SafeProfileName(arg))return;if(*arg)Q_strncpyz(profileName,arg,sizeof(profileName));Save();return;}
    if(!Q_stricmp(action,"undo")){Action(6);return;}if(!Q_stricmp(action,"redo")){Action(7);return;}
    if(!Q_stricmp(action,"samples")){samples=atoi(arg)!=0;return;}if(!Q_stricmp(action,"apply")){Action(3);return;}
    if(!Q_stricmp(action,"cancel")){FinishClose(true);return;}if(!Q_stricmp(action,"close")){Action(1);return;}
    char bypass[16];trap_Cvar_VariableStringBuffer("cl_bypassMouseInput",bypass,sizeof(bypass));
    CG_Printf("[skipnotify]HUD editor: selected=%d dirty=%d tab=%d samples=%d catcher=%d event=%d bypass=%s keys=%d last=%d mouse=%d cursor=%.0f,%.0f dragging=%d profile=%s status=%s\n",selected,model.Dirty()?1:0,tab,samples?1:0,trap_Key_GetCatcher(),cgs.eventHandling,bypass,keyEvents,lastKey,mouseEvents,mouseX,mouseY,dragging?1:0,model.Current().name,status);
}
#include "hud_legacy_command.inc"
}
