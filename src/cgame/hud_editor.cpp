#include <bgame/impl.h>
#include "hud_editor.h"
#include "hud_editor_model.h"
#include "hud_profile.h"
#include <cstring>
#include <cstdlib>
#include <cmath>
void CG_HudPerfProbe();
namespace XmodHud {
static int slider=-1,profileScroll=0,exchangeIndex=0,exchangeVersion=8;
static Rect track;
static std::vector<std::string> profiles;
static int resizeX=0,resizeY=0;
static bool snap=false, microGrid=false,showHelp=false;
static int outlines=0,grid=0;
static int gridSpacing=4;
static bool selectAll=false,resizing=false,fullPreview=false,dragReleasePending=false;
static bool opened=false,samples=false,samplePass=false,all=true,dragging=false,unsaved=false;
static int keyEvents=0,lastKey=0,mouseEvents=0;
static char previousMouseBypass[16]="0";
static int selected=21,tab=0,scroll=0,colorTarget=0,modal=0,focus=-1;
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
Rect EditorCanvas(){const float width=CurrentViewport().width;if(fullPreview)return {0,0,width,480};const float s=min((width-212.f)/width,360.f/480.f);return {(width-212-width*s)*.5f,0,width*s,480*s};}
static bool Inside(Rect r,float x,float y){return x>=r.x&&y>=r.y&&x<r.x+r.w&&y<r.y+r.h;}
static void Text(float x,float y,const char *s,float scale= .16f,vec4_t color=ink,float width=0){
    if(!samplePass)scale+=.04f;
    char text[256];Q_strncpyz(text,s,sizeof(text));
    if(width>0 && CG_HudTextWidth(text,scale)>width){
        int n=static_cast<int>(std::strlen(text));while(n>0&&CG_HudTextWidth(va("%s...",text),scale)>width)text[--n]=0;
        if(n>0)Q_strcat(text,sizeof(text),"...");
    }
    CG_DrawHudText(x,y,text,scale,color,qtrue,false,0,0,qfalse);
}
static void Box(Rect r,const char *text,int action,bool field=false) {
    CG_FillRect(r.x,r.y,r.w,r.h,button);CG_DrawRect_FixedBorder(r.x,r.y,r.w,r.h,1,(focus==action || Inside(r,mouseX,mouseY) || action==20+tab || action==160+colorTarget || action==1000+selected)?accent:line);
    const float fontScale=r.h<=15?.135f:.15f;
    const float dx=field?4.f:max(3.f,(r.w-CG_HudTextWidth(text,fontScale+.04f))*.5f);
    Text(r.x+dx,r.y+(r.h-10)*.5f,text,fontScale,(action==20+tab||action==160+colorTarget)?accent:ink,r.w-6);
    if(widgetCount<160){Widget &w=widgets[widgetCount++];w.rect=r;w.action=action;Q_strncpyz(w.text,text,sizeof(w.text));}
}
static void Check(float x,float y,const char *label,int state,int action){
    const Rect r={x,y,96,15};
    Text(x+2,y+2,label,.14f,Inside(r,mouseX,mouseY)?accent:ink,76);
    CG_DrawRect_FixedBorder(x+81,y,14,14,1,line);
    vec4_t green={.2f,1,.28f,1};
    if(state>0){
        for(int j=0;j<4;++j)CG_FillRect(x+83+j,y+6+j,2,2,green);
        for(int j=0;j<7;++j)CG_FillRect(x+86+j,y+9-j,2,2,green);
    }else if(state<0)CG_FillRect(x+84,y+6,8,2,muted);
    if(widgetCount<160)widgets[widgetCount++]={r,action,{}};
}
static void Note(const char *s){Q_strncpyz(status,s,sizeof(status));}
static void Publish(){SetActiveProfile(model.Current());}
void EditorImportVisibility(){
    Profile next=model.Current();
    const Profile &source=ActiveProfile();
    for(int i=0;i<MaxComponents;++i){
        next.items[i].visible=source.items[i].visible;
        next.inherit[i]=source.inherit[i];
        if(dragging)dragProfile.items[i].visible=source.items[i].visible;
    }
    model.Replace(next);
}
static void Change(const Properties &p){if(model.Change(selected,p)){Publish();Note("Preview updated. Apply for this session or Save to keep it.");}else Note("Invalid value or anchor dependency; layout unchanged.");}
// Hidden elements still have a draggable selection frame. Use the same
// frame for pointer feedback and mouse-down, prioritizing the current item.
static int CanvasHit(float x,float y,Rect &r){
    size_t count;const Descriptor *d=Components(count);
    if(Editable(selected)&&ResolvedRect(selected,r)&&Inside(r,x,y))return selected;
    for(int i=int(count)-1;i>=0;--i){
        if(!Editable(i))continue;
        if(((outlines==2||(!strcmp(d[i].id,"hud_head")&&model.Current().items[i].visible))?ResolvedRect(i,r):DisplayRect(i,r))&&Inside(r,x,y))return i;
    }
    return -1;
}
static Rect SelectionRect(){Rect r;if(ResolvedRect(selected,r)||BaseRect(selected,r))return r;return {};}
static Properties Positioned(Properties p,Rect r){
    if(p.positioned&&p.placement.parent>=0){
        Rect parent;
        if(ResolvedRect(p.placement.parent,parent)){
            const float xs[]={0,.5f,1,1,1,.5f,0,0,.5f},ys[]={0,0,0,.5f,1,1,1,.5f,.5f};
            auto &a=p.placement;const int self=int(a.self),target=int(a.target);
            a.offset.x=r.x-parent.x-xs[target]*parent.w+xs[self]*r.w;
            Rect visible;
            a.offset.y=r.y-parent.y-(a.stacked?(DisplayRect(a.parent,visible)?parent.h+a.gap:0):ys[target]*parent.h-ys[self]*r.h);
            return p;
        }
    }
    const Placement old=p.placement;p.positioned=true;p.placement=DetachedPlacement(selected,r,CurrentViewport().width);
    p.placement.widthMode=old.widthMode;p.placement.gap=old.gap;
    p.placement.minWidth=old.minWidth;p.placement.maxWidth=old.maxWidth;
    p.placement.minHeight=old.minHeight;p.placement.maxHeight=old.maxHeight;
    if(old.widthMode==WidthMode::Fixed){p.placement.offset.w=r.w/p.scale;p.placement.offset.h=r.h/p.scale;}
    return p;
}
static std::vector<int> selection;
static bool locks[MaxComponents],edges;
static Properties copiedStyle;
static int copiedId=-1,resetField;
static const char *resetNames[]={"Scale","Text","Style","Colors","Background","Border","Alignment","Filters","Layout","Bar","Statistics","Messages","Symbols","Compass"};
static void FinishDrag(){if(!dragging)return;dragging=false;slider=-1;dragReleasePending=false;model.Replace(ActiveProfile());Publish();}
static void FinishClose(bool restore){if(restore){RestoreVisibility();SetActiveProfile(before);}opened=false;dragging=false;slider=-1;dragReleasePending=false;showHelp=false;focus=-1;modal=0;CG_EventHandling(CGAME_EVENT_NONE,qtrue);trap_Cvar_Set("cl_bypassMouseInput",previousMouseBypass);}
void EditorClose(bool restore){if(opened)FinishClose(restore);}
void EditorInterrupted(){if(opened){RestoreVisibility();SetActiveProfile(before);opened=false;dragging=false;slider=-1;dragReleasePending=false;showHelp=false;focus=-1;modal=0;trap_Cvar_Set("cl_bypassMouseInput",previousMouseBypass);}}
void EditorToggle() {
    if(opened){if(model.Dirty()||unsaved)modal=1;else FinishClose(false);return;}
    if(!cg.snap||cg.snap->ps.pm_type==PM_INTERMISSION||cg.editingSpeakers){CG_Printf("[skipnotify]HUD editor is available during a game or demo.\n");return;}
    trap_Cvar_VariableStringBuffer("cl_bypassMouseInput",previousMouseBypass,sizeof(previousMouseBypass));
    trap_SendConsoleCommand("-attack\n-attack2\n-forward\n-back\n-moveleft\n-moveright\n-moveup\n-movedown\n-left\n-right\n-sprint\n");
    CG_EventHandling(CGAME_EVENT_NONE,qtrue);SyncVisibility(true);SnapshotVisibility();before=ActiveProfile();model.Begin(before);selection.clear();std::memset(locks,0,sizeof(locks));opened=true;unsaved=false;samples=false;fullPreview=false;samplePass=false;dragging=false;slider=-1;dragReleasePending=false;showHelp=false;focus=-1;modal=0;
    if(SafeProfileName(before.name))Q_strncpyz(profileName,before.name,sizeof(profileName));else Q_strncpyz(profileName,"MyHUD",sizeof(profileName));
    CG_ScoresUp_f();cgs.autoMapExpanded=qfalse;cgs.autoMapExpandTime=0;CG_EventHandling(CGAME_EVENT_HUDEDITOR,qfalse);
    cgs.cursorX=static_cast<int>(CurrentViewport().width*.5f);cgs.cursorY=240;mouseX=cgs.cursorX;mouseY=cgs.cursorY;Note(cg.demoPlayback?"Demo: Escape ends playback. Use Save or X before leaving.":"Select an element, drag it, or use the fields. F1: controls.");
}
static float *Colors(Properties &p){return colorTarget==3?p.secondaryColor:colorTarget==1?p.backgroundColor:colorTarget==2?p.borderColor:p.mainColor;}
static void SetChannel(Properties &p,int channel,float value){
    Colors(p)[channel]=value;
    if(colorTarget==0)p.tint=true;
    if(colorTarget==1)p.background=1;
    if(colorTarget==2)p.border=1;
    if(colorTarget==3)p.secondaryTint=true;
}
static void Slider(Rect r,int id,float fraction){
    if(id>=0&&id<4){
        vec4_t channel={0,0,0,1};
        if(id==3)channel[0]=channel[1]=channel[2]=1;
        else channel[id]=1;
        CG_FillRect(r.x,r.y+2,r.w,11,line);
        CG_FillRect(r.x,r.y+2,r.w*fraction,11,channel);
    }else{
    CG_FillRect(r.x,r.y+6,r.w,3,line);
    CG_FillRect(r.x,r.y+6,r.w*fraction,3,accent);
    }
    CG_FillRect(r.x+fraction*r.w-2,r.y+1,4,13,ink);
    if(widgetCount<160)widgets[widgetCount++]={r,200+id,{}};
}
static void Slide(){
    float f=Com_Clamp(0,1,(mouseX-track.x)/track.w);
    Profile next=dragProfile;
    Properties &p=next.items[selected];
    if(slider<4)SetChannel(p,slider,f);
    else if(slider==4)p.scale=.25f+3.75f*f;
    else if(slider==5)p.feedTime=f*30;
    else if(slider==6)p.feedStay=f*30;
    else if(slider==7)p.feedFade=f*30;
    else if(slider==8)p.arc[0]=std::floor(3+253*f+.5f);
    else if(slider==11)p.arc[3]=1+31*f;
    else p.arc[slider-8]=360*f;
    if(ValidateProfile(next))SetActiveProfile(next);
}
static void Field(float x,float y,const char *label,int id,float value,float width=90) {
    Text(x,y+3,label,.15f,muted,80);Box({x+84,y,width,17},focus==id?input:va("%.2f",value),id,true);
}
static void BeginInput(int id) {
    if(id!=150 && id!=151 && !Editable(selected))return;
    focus=id;selectAll=true;if(id==150){Q_strncpyz(input,profileName,sizeof(input));return;}if(id==151){Q_strncpyz(input,filter,sizeof(input));return;}
    const Properties &p=model.Current().items[selected];Rect r=SelectionRect();float v=0;
    if(id>=320 && id<325){Q_strncpyz(input,p.stats.labels[id-320],sizeof(input));return;}
    switch(id){case 100:v=r.x;break;case 101:v=r.y;break;case 102:v=r.w;break;case 103:v=r.h;break;case 104:v=p.scale;break;case 105:v=p.placement.gap;break;
    case 140:v=p.feedTime;break;case 141:v=p.feedStay;break;case 142:v=p.feedFade;break;
    default:if(id>=130&&id<=133){Properties c=p;v=Colors(c)[id-130]*255;}break;}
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
        p=Positioned(p,r);p.placement.widthMode=WidthMode::Fixed;p.placement.offset.w=r.w/p.scale;p.placement.offset.h=r.h/p.scale;if(field==102)p.placement.offset.w=value/p.scale;else p.placement.offset.h=value/p.scale;break;
    case 104:p.scale=value;break;case 105:p.placement.gap=value;break;
    case 140:p.feedTime=value;break;case 141:p.feedStay=value;break;case 142:p.feedFade=value;break;
    default:if(field>=130&&field<=133)SetChannel(p,field-130,value/255.f);break;}
    if(!model.Change(selected,p)){Note("Value outside supported limits; layout unchanged.");return false;}focus=-1;Publish();return true;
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
static int StyleDefault(const char *id){
    if(!strcmp(id,"health"))return 2;
    if(!strcmp(id,"fps")||!strcmp(id,"cursor_text"))return 1;
    if(!strcmp(id,"clock"))return cg_drawClock.integer==2?1:3;
    if(!strcmp(id,"speed"))return cg_drawSpeed.integer%2?2:3;
    return !strcmp(id,"xp")||!strcmp(id,"sprint_text")||!strcmp(id,"charge_text")||!strcmp(id,"breath_text")?1:0;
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
        auto &v=next.items[i];auto &a=v.placement;
        const auto mode=a.widthMode;
        a=DetachedPlacement(i,r,CurrentViewport().width);a.widthMode=mode;
        v.positioned=true;next.inherit[i]=false;
        a.offset.w=r.w/v.scale;a.offset.h=r.h/v.scale;
        if(action==404||action==410){
            a.self=a.target=Anchor::TopRight;
            a.offset.x=previous<0?r.x+r.w-CurrentViewport().width:0;
            a.offset.y=previous<0?r.y:0;
            a.parent=previous;a.stacked=previous>=0;a.gap=2;
        }else if(action==402&&previous>=0){
            a.self=a.target=Anchor::TopLeft;a.parent=ids.front();
            a.offset.x=r.x-first.x;a.offset.y=r.y-first.y;
        }
        previous=i;
    }
    if(model.Replace(next)){Publish();Note("Layout updated.");}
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
        v.circular=src.circular;v.barFlags=src.barFlags;Vector4Copy(src.arc,v.arc);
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

static void Action(int id) {
    if(id==26){tab=6;return;}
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
    if((id>=320&&id<325)||id==150||id==151||(id>=100&&id<=105)||(id>=130&&id<=133)||(id>=140&&id<=142)){if(focus>=0&&!CommitInput())return;BeginInput(id);return;}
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
        Q_strncpyz(profileName,profiles[id-500].c_str(),sizeof(profileName));return;
    }
    if(id==41){
        Profile next=model.Current(),parent;
        std::string error;
        if(!ParentLayout(profileName,next.name,parent,error)){Q_strncpyz(profileName,SafeProfileName(next.name)?next.name:"MyHUD",sizeof(profileName));Note(error.c_str());return;}
        const Profile defaults=DefaultProfile(next.baseLayout);
        for(int i=0;i<MaxComponents;i++){
            next.inherit[i]=SameProperties(next.items[i],defaults.items[i])||next.inherit[i];
            if(next.inherit[i])next.items[i]=parent.items[i];
        }
        Q_strncpyz(next.parentName,profileName,sizeof(next.parentName));
        if(!model.Replace(next)){Q_strncpyz(profileName,next.name,sizeof(profileName));Note("Invalid inherited anchors");return;}
        Publish();Q_strncpyz(profileName,SafeProfileName(next.name)?next.name:"MyHUD",sizeof(profileName));
        Note("Parent assigned. Save under a separate name.");return;
    }
    if(id==42){
        Profile next=model.Current();next.parentName[0]=0;
        for(auto &flag:next.inherit)flag=false;
        if(model.Replace(next))Publish();
        return;
    }
    if(id==16){snap=!snap;return;}
    if(id==17){outlines=(outlines+1)%3;return;}
    if(id==18){gridSpacing=gridSpacing==4?8:gridSpacing==8?10:4;return;}
    if(id==19){microGrid=!microGrid;return;}
    if(id==1||id==4){if(model.Dirty()||unsaved)modal=1;else FinishClose(id==4);return;}
    if(id==2){Save();return;}
    if(id==3){Publish();std::string error;if(!KeepSession(error)){Note(error.c_str());return;}model.Replace(ActiveProfile());before=model.Current();SnapshotVisibility();model.MarkApplied();unsaved=true;Note("Applied for this session, including renderer restarts. Save keeps it on disk.");return;}
    if(id==5){modal=2;return;}if(id==6){if(model.Undo())Publish();return;}if(id==7){if(model.Redo())Publish();return;}
    if(id==8){grid=(grid+1)%4;return;}if(id==9){samples=!samples;return;}if(id==10){all=!all;scroll=0;return;}
    if(id==11){if(model.Dirty()||unsaved){modal=3;return;}Profile p;std::string e;if(LoadProfile(profileName,p,e)){ClearSession();model.Begin(p);Publish();before=p;SnapshotVisibility();unsaved=false;trap_Cvar_Set("cg_hudProfile",profileName);trap_Cvar_Set("cg_althud",va("%d",p.baseLayout));cg_althud.integer=p.baseLayout;}else Note(e.c_str());return;}
    if(id==12){modal=4;return;}
    if(id==13){Note("Enter a new name, then click Save.");Q_strncpyz(profileName,"MyHUD_copy",sizeof(profileName));BeginInput(150);return;}
    if(id==14){std::string e;char old[48];Q_strncpyz(old,model.Current().name,sizeof(old));if(Save()&&SafeProfileName(old)&&Q_stricmp(old,profileName)){if(!DeleteProfile(old,e))Note(e.c_str());profiles=EditorProfiles();}return;}
    if(id==15&&Editable(selected)){
        Profile parent;std::string error;
        const Profile &current=model.Current();
        if(*current.parentName&&ParentLayout(current.parentName,current.name,parent,error))Change(parent.items[selected]);
        else Change(DefaultProperties());
        return;
    }
    if(id==30){if(Save())FinishClose(false);return;}if(id==31){Publish();std::string error;if(KeepSession(error))FinishClose(false);else Note(error.c_str());return;}if(id==32){FinishClose(true);return;}if(id==33){modal=0;return;}
    if(id==34){Profile p=DefaultProfile(cg_althud.integer);if(model.Replace(p))Publish();modal=0;return;}
    if(id==35){modal=0;unsaved=false;model.Begin(before);Publish();Action(11);return;}
    if(id==36){std::string e;if(DeleteProfile(profileName,e)){
        profiles=EditorProfiles();
        char current[64];trap_Cvar_VariableStringBuffer("cg_hudProfile",current,sizeof(current));
        if(!Q_stricmp(current,profileName)){ClearSession();Profile p=DefaultProfile(cg_althud.integer);model.Begin(p);before=p;Publish();SnapshotVisibility();trap_Cvar_Set("cg_hudProfile","");unsaved=false;Note("Profile deleted. Default layout restored.");}
        else Note("Named profile deleted. Current layout retained.");
    }else Note(e.c_str());modal=0;return;}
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
    if(id>=340 && id<=343){
        size_t count; if(!MessageList(Components(count)[selected].id))return;
        if(id==340)p.rows=(p.rows+1)%21;
        if(id==341)p.iconSize=p.iconSize>=32?0:(p.iconSize?p.iconSize+1:6);
        if(id==342)p.newestFirst=!p.newestFirst;
        if(id==343)p.plainIcons=!p.plainIcons;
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
            p.placement.offset.w=r.w/p.scale;p.placement.offset.h=r.h/p.scale;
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
        if(fixed){p.placement.offset.w=r.w/p.scale;p.placement.offset.h=r.h/p.scale;}break;}
    case 112:case 113:{
        if(!p.positioned)p=Positioned(p,r);const int n=(static_cast<int>(id==112?p.placement.self:p.placement.target)+1)%9;
        if(id==112)p.placement.self=static_cast<Anchor>(n);else p.placement.target=static_cast<Anchor>(n);break;}
    case 114:{
        if(!p.positioned)p=Positioned(p,r);size_t count;Components(count);int next=p.placement.parent;
        for(size_t n=0;n<=count;++n){next=(next+2)%static_cast<int>(count+1)-1;if(next<0|| (next!=selected&&Editable(next)&&model.Current().items[next].positioned))break;}
        p.placement.parent=next;p.placement.stacked=false;break;}
    case 115:if(!p.positioned)p=Positioned(p,r);if(p.placement.parent<0){Note("Choose a positioned parent before enabling stack mode.");return;}p.placement.stacked=!p.placement.stacked;break;
    case 180:case 181:{
        size_t count;const Descriptor *d=Components(count);
        if(p.style<0)p.style=StyleDefault(d[selected].id);
        p.style^=1<<(id-180);break;
    }
    case 120:p.background=p.background==1?-1:p.background+1;break;
    case 121:p.border=p.border==1?-1:p.border+1;break;
    case 122:p.shadow=p.shadow==6?-1:p.shadow+1;break;
    case 123:p.tint=!p.tint;break;case 124:p.alignment=(p.alignment+1)%3;break;
    case 171:case 172:case 173:case 174:case 175:{
        const int flags[]={1,2,8,32,64};
        p.barFlags=(p.barFlags<0?0:p.barFlags)^flags[id-171];
        if(p.barFlags&flags[id-171]){
            if(id==171)p.barFlags&=~2;
            if(id==172)p.barFlags&=~1;
            if(id==174)p.barFlags&=~64;
            if(id==175)p.barFlags&=~32;
        }
        break;
    }
    case 176:p.barFlags=-1;break;
    case 125:p.barFlags=(p.barFlags<0?0:p.barFlags)^4;break;
    case 126:p.barFlags=(p.barFlags<0?0:p.barFlags)^256;break;
    case 127:p.barFlags=(p.barFlags<0?0:p.barFlags)^16;break;
    case 170:
        p.circular=!p.circular;
        if(p.circular){
            float side=max(36.f,min(120.f,max(r.w,r.h)));
            r.w=r.h=side;
            p=Positioned(p,r);p.placement.widthMode=WidthMode::Fixed;
            p.placement.offset.w=p.placement.offset.h=side/p.scale;
        }
        break;
    case 129:p.secondaryTint=!p.secondaryTint;break;
    case 128:colorTarget=(colorTarget+1)%3;return;
    default:return;
    }
    Change(p);
}
void EditorDrawBackground() {
    if(!opened)return;Rect c=EditorCanvas();vec4_t bg={.015f,.025f,.035f,.12f};CG_FillRect(c.x,c.y,c.w,c.h,bg);
}
static const char *SampleText(const char *id) {
    if(!strcmp(id,"cursor_text")||!strcmp(id,"charge_text")||!strcmp(id,"sprint_text")||!strcmp(id,"breath_text"))return "85%";
    if(!strcmp(id,"xp_gain"))return "+12 XP";
    if(!strcmp(id,"rank_text"))return "General";
    if(!strcmp(id,"reinforcement"))return "15s";
    if(!strcmp(id,"spawn_timer"))return "09";
    if(!strcmp(id,"warmup_title"))return "Warmup";
    if(!strcmp(id,"health"))return "999 HP";if(!strcmp(id,"xp"))return "999999 XP";if(!strcmp(id,"ammo"))return "31|32/999";
    if(!strcmp(id,"timer"))return "1 29:59";if(!strcmp(id,"clock"))return "23:59:59";if(!strcmp(id,"fps"))return "250 FPS";
    if(!strcmp(id,"ping"))return "128 ms";if(!strcmp(id,"speed"))return "999.9 UPS (max 1234.5)";
    if(!strcmp(id,"follow"))return "Following General Example_Player";if(!strcmp(id,"spectator_hint"))return "Press L to open Limbo Menu";
    if(!strcmp(id,"vote"))return "Vote: next map? YES: 32 / NO: 31";if(!strcmp(id,"warmup"))return "Match begins in 10 seconds";
    if(!strcmp(id,"spawn_shield"))return "9.9s";if(!strcmp(id,"crosshair_name"))return "[E] General Long_Player_Name";
    return id;
}
static void DrawSamples() {
    if(!samples)return;size_t count;const Descriptor *d=Components(count);samplePass=true;
    for(size_t i=0;i<count;++i) {
        if(!Editable(static_cast<int>(i)) || (static_cast<int>(i)!=selected&&!LiveComponent(static_cast<int>(i))))continue;Rect r;
        if(!strcmp(d[i].id,"hud_head"))continue;
        if(!RealBaseRect(static_cast<int>(i),r)){
            if(static_cast<int>(i)!=selected)continue;
            if(!InitialRect(static_cast<int>(i),r))continue;
        }
        if(d[i].kind==Kind::Feed || !strcmp(d[i].id,"fireteam")){
            const float bottom=r.y+r.h;
            r.h=max(r.h,35.f);
            if(!strcmp(d[i].id,"killfeed")||!strcmp(d[i].id,"chat"))r.y=max(0.f,bottom-r.h);
        }
        if(!strcmp(d[i].id,"xp")||!strcmp(d[i].id,"health")){
            const float scale=cg_althud.integer?.20f:.25f;
            float w=CG_Text_Width_Ext(SampleText(d[i].id),scale,0,&cgs.media.limboFont1);
            if(cg_althud.integer||!strcmp(d[i].id,"health"))r.x+=r.w-w;
            r.w=w;
        }
        if(!strcmp(d[i].id,"skills")&&!cg_althud.integer){r.w=max(r.w,40.f);r.h=max(r.h,54.f);}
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
        vec4_t bg={.04f,.07f,.09f,.8f},blue={.2f,.65f,.85f,1};
        if(meter){CG_GetHudBackgroundColor(bg);CG_FillRect(r.x,r.y,r.w,r.h,bg);CG_Text_Paint_Ext(r.x+2,r.y+11,.19f,.19f,ink,SampleText(d[i].id),0,0,0,&cgs.media.roundStatsFont);}
        else if(!strcmp(d[i].id,"round_stats")){CG_FillRect(r.x,r.y,r.w,r.h,bg);const char *v[]={"Spree:999","BS:999","HS:999","K:999","D:999"};for(int n=0;n<5;++n)CG_Text_Paint_Ext(r.x+3,r.y+9+n*9,.17f,.17f,ink,v[n],0,0,0,&cgs.media.roundStatsFont);}
        else if(!strcmp(d[i].id,"skills")&&cg_althud.integer){
            for(int n=0;n<3;n++){
                CG_DrawPic(r.x,r.y+n*26,13,13,cgs.media.skillPics[n]);
                Text(r.x+2,r.y+13+n*26,"5",.15f,ink);
            }
        }
        else if(!strcmp(d[i].id,"skills")){vec4_t green={0,.6f,0,.4f};for(int n=0;n<12;++n){float x=r.x+(n%3)*14,y=r.y+(n/3)*14;CG_FillRect(x,y,12,12,green);CG_DrawPicST(x,y,12,12,0,0,1,.5f,cgs.media.limboStar_roll);}}
        else if(!strcmp(d[i].id,"equipment")){const char *icons[]={"icons/iconw_binoculars_1_select","ui/assets/filter_lives.tga","gfx/flakjacket_axis"};const auto &s=ActiveProfile().items[i].symbols;
            const float size=s.size?s.size:18;
            for(int n=0;n<3;++n){
                const float pos=(s.reverse?2-n:n)*(size+s.gap);
                CG_DrawPic(r.x+(s.vertical?0:pos),r.y+(s.vertical?pos:0),size,size,trap_R_RegisterShaderNoMip(icons[n]));
            }
        }
        else if(!strcmp(d[i].id,"health")||!strcmp(d[i].id,"xp")){const float scale=cg_althud.integer?.20f:.25f;CG_Text_Paint_Ext(r.x,r.y+CG_Text_Height_Ext(SampleText(d[i].id),scale,0,&cgs.media.limboFont1),scale,scale,ink,SampleText(d[i].id),0,0,ITEM_TEXTSTYLE_SHADOWED,&cgs.media.limboFont1);}
        else if(!strcmp(d[i].id,"compass")){
            const auto &v=ActiveProfile().items[i];
            if(v.compass.ring)CG_DrawPic(r.x,r.y,r.w,r.h,cgs.media.compassShader);
            if(v.compass.needle)CG_DrawPic(r.x,r.y,r.w,r.h,cgs.media.compass2Shader);
            if(v.compass.markers){
                const float size=v.symbols.size?v.symbols.size:14;
                CG_DrawPic(r.x+r.w*.5f-size*.5f,r.y+r.h*(.5f-v.compass.radius*.005f)-size*.5f,size,size,cgs.media.medicReviveShader);
            }
        }
        else if(d[i].kind==Kind::Bar){CG_FilledBar(r.x,r.y,r.w,r.h,blue,blue,bg,.68f,16|(r.h>r.w?4:1));}
        else if(d[i].kind==Kind::Feed || !strcmp(d[i].id,"fireteam")){CG_FillRect(r.x,r.y,r.w,r.h,bg);for(int n=0;n<3;++n)Text(r.x+2,r.y+2+n*11,n%2?"Allies: Example_Player 156":"Axis: Another_Player 999",.15f,ink,r.w-4);}
        else if(d[i].kind==Kind::Icon){CG_DrawPic(r.x,r.y,min(r.w,24.f),min(r.h,24.f),cgs.media.skillPics[i%SK_NUM_SKILLS]);}
        else {CG_FillRect(r.x,r.y,r.w,r.h,bg);Text(r.x+2,r.y+2,SampleText(d[i].id),.16f,ink,max(8.f,r.w-4));}
    }
    samplePass=false;
}
void EditorDraw() {
    if(!opened)return;
    // Win32 engines may queue the release before the final motion in a frame.
    if(dragReleasePending)FinishDrag();
    Vector4Set(panel,.235f,.285f,.255f,1);
    Vector4Set(button,.31f,.34f,.315f,1);
    Vector4Set(line,.11f,.13f,.12f,1);
    Vector4Set(accent,1,.95f,.2f,1);
    widgetCount=0;const float width=CurrentViewport().width;const float px=width-208;const float pw=200;Rect canvas=EditorCanvas();
    DrawSamples();
    if(fullPreview){Text(8,8,"HUD PREVIEW 1:1 - F returns to the editor",.18f,accent,width-16);return;}
    CG_FillRect(px-4,0,pw+12,480,panel);
    CG_FillRect(0,canvas.h,width-212,480-canvas.h,panel);
    Text(px,6,"HUD",.17f);
    Box({px+32,3,140,15},model.Current().name,23);
    Box({px+174,3,22,15},"v",23);
    Box({px,23,62,15},"Save",2);Box({px+66,23,62,15},"Clone",13);Box({px+132,23,64,15},"Delete",12);
    if(Editable(selected)){Box({px,41,96,15},"Reset",15);Box({px+100,41,96,15},"Tools",26);}
    Text(px,62,"Name",.15f);Box({px+49,59,147,15},focus==150?input:profileName,150,true);
    Text(px,80,"Parent",.15f);Box({px+49,77,147,15},*model.Current().parentName?model.Current().parentName:"Default",23);
    Box({px,437,62,15},"Apply",3);Box({px+66,437,62,15},"Undo",6);Box({px+132,437,64,15},"Redo",7);
    Box({px,455,138,20},"Toggle Help",40);Box({px+142,455,54,20},"Close",4);
    CG_DrawRect_FixedBorder(canvas.x,canvas.y,canvas.w,canvas.h,1,line);
    const float ratio=canvas.w/width;
    if(grid){
        vec4_t g={.7f,.8f,.9f,.24f};
        const int divisions=microGrid?gridSpacing*gridSpacing:gridSpacing;
        const int n=grid>=2?divisions*2:divisions;
        for(int i=1;i<n;i++){
            const float f=static_cast<float>(i)/n;
            float weight=grid>=2&&i%2?.35f:.8f;
            CG_FillRect(canvas.x+canvas.w*f,canvas.y,weight,canvas.h,g);
            CG_FillRect(canvas.x,canvas.y+canvas.h*f,canvas.w,weight,g);
            if(grid==3&&i*2<n&&i%2==0)
                CG_DrawRect_FixedBorder(canvas.x+canvas.w*f,canvas.y+canvas.h*f,canvas.w*(1-2*f),canvas.h*(1-2*f),1,line);
        }
    }
    if(outlines){
        size_t count;Components(count);
        for(int i=0;i<static_cast<int>(count);++i){
            Rect r;
            if(Editable(i)&&(outlines==2?ResolvedRect(i,r):DisplayRect(i,r)))
                CG_DrawRect_FixedBorder(canvas.x+r.x*ratio,canvas.y+r.y*ratio,r.w*ratio,r.h*ratio,1,line);
        }
    }
    Rect selectedRect;if(ResolvedRect(selected,selectedRect)) {
        Rect r={canvas.x+selectedRect.x*ratio,canvas.y+selectedRect.y*ratio,selectedRect.w*ratio,selectedRect.h*ratio};
        CG_DrawRect_FixedBorder(r.x-1,r.y-1,r.w+2,r.h+2,1,accent);CG_FillRect(r.x+r.w-3,r.y+r.h-3,6,6,accent);
    }
    const float tools=(width-214)/7;
    const char *labelsTool[]={va("Grid %d",grid),snap?"Snap +":"Snap",outlines==2?"All box":outlines?"Visible":"Boxes",va("1/%d",gridSpacing),samples?"Samples":"Live",all?"All":"Visible",microGrid?"Fine +":"Fine"};
    const int actionsTool[]={8,16,17,18,9,10,19};
    for(int k=0;k<7;k++)Box({2+k*tools,360,tools-2,14},labelsTool[k],actionsTool[k]);
    Box({px,95,196,15},focus==151?input:(*filter?filter:"Filter components..."),151,true);
    Text(4,469,status,.14f,ink,width-220);
    size_t count;const Descriptor *d=Components(count);
    int total=0;
    vec4_t green={.25f,.96f,.32f,1},red={1,.32f,.28f,1};
    const float cell=(width-216)/8;
    static int order[MaxComponents],sorted=0,lastStyle=-1;
    static float scales[MaxComponents],labelWidths[MaxComponents],lastCell=0;
    const bool refresh=lastCell!=cell||lastStyle!=cg_uiStyle.integer;
    lastCell=cell;lastStyle=cg_uiStyle.integer;
    if(!sorted){
        for(int i=0;i<int(count);++i){
            if(!Editable(i))continue;
            int k=sorted++;
            while(k>0&&strcmp(d[order[k-1]].id,d[i].id)>0){order[k]=order[k-1];--k;}
            order[k]=i;
        }
    }
    for(int n=0;n<sorted;n++){
        const int i=order[n];
        if(refresh){
            scales[i]=.135f;
            while(scales[i]>.085f&&CG_HudTextWidth(d[i].id,scales[i])>cell-4)scales[i]-=.005f;
            labelWidths[i]=CG_HudTextWidth(d[i].id,scales[i]);
        }
        if((!all&&!model.Current().items[i].visible)||(*filter&&!strstr(d[i].id,filter)))continue;
        Rect slot={2+(total/10)*cell,375.f+8.8f*(total%10),cell-1,8.5f};
        ++total;
        bool hover=Inside(slot,mouseX,mouseY);
        float *color=model.Current().items[i].visible?green:red;
        CG_FillRect(slot.x,slot.y,slot.w,slot.h,selected==i?line:hover?button:panel);
        if(selected==i||Marked(i)||locks[i])CG_DrawRect_FixedBorder(slot.x,slot.y,slot.w,slot.h,1,accent);
        CG_DrawHudText(slot.x+max(1.f,(slot.w-labelWidths[i])*.5f),slot.y+.5f,d[i].id,scales[i],color,qfalse);
        if(widgetCount<160)widgets[widgetCount++]={slot,1000+i,{}};
        Rect r;
        if(!modal&&hover&&ResolvedRect(i,r))
            CG_DrawRect_FixedBorder(canvas.x+r.x*ratio,canvas.y+r.y*ratio,r.w*ratio,r.h*ratio,2,color);
    }
    Text(px+32,113,"Position & Size",.18f,ink,pw-32);
    Text(px,129,selected<0?"Select a component":d[selected].id,.18f,accent,pw);
    if(selected>=0&&((tab==5&&d[selected].kind!=Kind::Bar&&strcmp(d[selected].id,"compass"))||(tab==2&&!MessageList(d[selected].id)&&strcmp(d[selected].id,"pickup_feed")&&strcmp(d[selected].id,"round_stats"))))tab=0;
    if(tab==3){
        Box({px,190,196,18},"BACK TO COMPONENTS",20);
        profileScroll=min(profileScroll,max(0,static_cast<int>(profiles.size())-6));
        for(int i=profileScroll;i<static_cast<int>(profiles.size())&&i<profileScroll+6;++i)
            Box({px,212.f+18*(i-profileScroll),196,17},profiles[i].c_str(),500+i);
        Box({px,322,24,17},"-",45);Box({px+72,322,24,17},"+",46);
        Text(px+28,325,va("ID %d",exchangeIndex),.13f,ink,43);
        Box({px+100,322,96,17},va("EXPORT V%d",exchangeVersion),47);
        Box({px,346,96,20},"LOAD",11);Box({px+100,346,96,20},"DUPLICATE",13);
        Box({px,369,96,20},"RENAME",14);Box({px+100,369,96,20},"DELETE",12);
        Box({px,393,96,18},"SET PARENT",41);Box({px+100,393,96,18},"DETACH",42);
        Box({px,422,96,14},"IMPORT ETL",43);Box({px+100,422,96,14},"EXPORT ETL",44);
        Text(px,411,va("Parent: %s",*model.Current().parentName?model.Current().parentName:"None"),.15f,muted,pw);
    }else if(!Editable(selected))Text(px,195,"Select a component",.17f,accent,pw);
    else {
        const Properties &p=ActiveProfile().items[selected];Rect r=SelectionRect();
        const float values[]={r.x,r.y,r.w,r.h};
        const char *labels[]={"X","Y","W","H"};
        for(int i=0;i<4;i++){
            float x=px+100*(i%2),y=143.f+18*(i/2);
            Text(x,y+3,labels[i],.15f,muted);
            Box({x+16,y,80,17},focus==100+i?input:va("%.2f",values[i]),100+i,true);
        }
        Check(px,182,"Visible",p.visible,110);
        Check(px+100,182,"AutoAdj",p.placement.widthMode==WidthMode::Content,111);
        Check(px,200,"Background",p.background,120);
        Check(px+100,200,"Border",p.border,121);
        Box({px,220,96,16},"Color",20);Box({px+100,220,96,16},"Style",24);
        Box({px,239,96,16},"Font",21);
        const bool feed=MessageList(d[selected].id)||!strcmp(d[selected].id,"pickup_feed");
        if(d[selected].kind==Kind::Bar)Box({px+100,239,96,16},"Bar",25);
        if(feed)Box({px+100,239,96,16},"Feed",22);
        if(!strcmp(d[selected].id,"round_stats"))Box({px+100,239,96,16},"Stats",22);
        if(!strcmp(d[selected].id,"compass"))Box({px+100,239,96,16},"Compass",25);
        if(tab==6){
            const char *names[]={locks[selected]?"Unlock":"Lock",edges?"Edges ON":"Edges OFF","Group","Detach","Stack","Left","Right","Top","Bottom","Distribute Y","Ping stack","Copy style","Paste style",resetNames[resetField],"Reset field","Clear group"};
            for(int j=0;j<16;++j)Box({px+100*(j%2),259.f+19*(j/2),96,17},names[j],400+j);
            Text(px,415,va("Ctrl-click to select (%d)",int(selection.size())),.15f,ink,196);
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
            Box({px,259,96,15},"Main",160);Box({px+100,259,96,15},"Second",163);
            Box({px,277,96,15},"Background",161);Box({px+100,277,96,15},"Border",162);
            Properties copy=p;float *rgba=Colors(copy);
            const char *channels[]={"Red","Green","Blue","Alpha"};
            for(int i=0;i<4;i++){
                float y=295.f+i*30;
                Text(px+55,y+1,channels[i],.14f,ink);
                Box({px+111,y,85,14},focus==130+i?input:va("%.1f",rgba[i]*255),130+i,true);
                Slider({px,y+13,196,16},i,rgba[i]);
            }
            Check(px,418,"Main",p.tint,123);
            Check(px+100,418,"Second",p.secondaryTint,129);
        }else if(tab==1){
            Field(px,292,"Scale",104,p.scale,108);
            Slider({px+2,315,190,16},4,(p.scale-.25f)/3.75f);
            Box({px,339,196,18},va("ALIGN: %s",p.alignment==0?"LEFT":p.alignment==1?"CENTER":"RIGHT"),124);
            if(d[selected].kind==Kind::Text||d[selected].kind==Kind::Feed||d[selected].kind==Kind::Panel)
                {
                    const char *styles[]={"DEFAULT","NORMAL","SHADOWED","BLINK","PULSE","OUTLINED","OUTLINE + SHADOW","HEAVY SHADOW"};
                    Box({px,361,196,18},va("STYLE: %s",styles[p.shadow+1]),122);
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
                Box({px+100,281,96,17},!strcmp(d[selected].id,"chat")?(p.plainIcons?"Flags OFF":"Flags ON"):(p.plainIcons?"Plain icons":"Team colors"),343);
            }
            if(!strcmp(d[selected].id,"killfeed") || !strcmp(d[selected].id,"pickup_feed")){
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
            if(g.mode>=5){
                const char *names[]={"Points","Start","End","Width"};
                float f[]={(p.arc[0]-3)/253,p.arc[1]/360,p.arc[2]/360,(p.arc[3]-1)/31};
                for(int i=0;i<4;i++){
                    float y=342.f+18*i;
                    Text(px,y,va("%s %.1f",names[i],p.arc[i]),.14f,ink,96);
                    Slider({px+94,y,98,15},8+i,f[i]);
                }
            }
            Box({px,416,196,16},"RESTORE BASE BAR",339);
        }else if(tab==5&&d[selected].kind==Kind::Bar){
            if(SupportsGauge(selected))Box({px,262,196,20},"CUSTOMIZE BAR",330);
            Box({px,289,196,18},p.circular?"CIRCULAR":"LINEAR",170);
            if(p.circular){
                const char *names[]={"Points","Start","End","Width"};
                float fractions[]={(p.arc[0]-3)/253,p.arc[1]/360,p.arc[2]/360,(p.arc[3]-1)/31};
                for(int i=0;i<4;i++){
                    float y=312.f+i*29;
                    Text(px,y,va("%s %.1f",names[i],p.arc[i]),.15f,ink,96);
                    Slider({px+94,y,98,16},8+i,fractions[i]);
                }
            }else{
            const int flags[]={4,256,16,1,2,8,32,64};
            const char *names[]={"VERTICAL","GRADIENT","BG","REVERSE","CENTER","OPAQUE","PAD Y","NO PAD"};
            for(int i=0;i<8;i++)Box({px+(i%2)*100,312.f+23*(i/2),96,20},
                va("%s %s",names[i],p.barFlags<0?"-":(p.barFlags&flags[i])?"ON":"OFF"),i<3?125+i:171+i-3);
            Box({px,405,196,19},"DEFAULT BAR",176);
            }
        }else{
            Box({px,291,96,18},va("SELF %d",static_cast<int>(p.placement.self)),112);
            Box({px+100,291,96,18},va("TARGET %d",static_cast<int>(p.placement.target)),113);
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
            const int bits=p.style<0?StyleDefault(id):p.style;
            const char *one=nullptr,*two=nullptr;
            if(!strcmp(id,"health")){one="Dynamic color";two="Draw suffix";}
            else if(!strcmp(id,"ammo")||!strcmp(id,"clip_bar"))one="Dynamic color";
            else if(!strcmp(id,"reinforcement")){one="Double digits";two="Reinforce warning";}
            else if(!strcmp(id,"speed")){one="Max speed";two="Draw suffix";}
            else if(!strcmp(id,"ping"))one="Draw prefix";
            else if(!strcmp(id,"clock")){one="Seconds";two="12 hours";}
            else if(!strcmp(id,"spawn_timer"))one="Double digits";
            else if(StyleDefault(id)==1)one="Draw suffix";
            if(one)Box({px,385,196,18},va("%s   %s",one,bits&1?"ON":"OFF"),180);
            if(two)Box({px,406,196,18},va("%s   %s",two,bits&2?"ON":"OFF"),181);
        }
    }
    if(modal){widgetCount=0;vec4_t shade={0,0,0,.8f};CG_FillRect(0,0,width,480,shade);const float x=width*.5f-170;CG_FillRect(x,170,340,132,panel);CG_DrawRect_FixedBorder(x,170,340,132,1,accent);
        Text(x+12,182,modal==1?"UNSAVED HUD CHANGES":modal==2?"RESTORE DEFAULT LAYOUT?":modal==3?"DISCARD CHANGES AND LOAD?":"DELETE THIS PROFILE?",.19f,accent,316);
        if(modal==1){Box({x+12,218,98,24},"SAVE & CLOSE",30);Box({x+120,218,98,24},"KEEP SESSION",31);Box({x+228,218,98,24},"DISCARD",32);Box({x+120,260,98,24},"BACK",33);}
        else {Box({x+45,224,112,26},"CONFIRM",modal==2?34:modal==3?35:36);Box({x+183,224,112,26},"BACK",33);}
    }
    if(showHelp&&!modal){
        const char *tips[]={"HUD EDITOR   /   H to close","Drag edges to resize. Shift keeps proportions.","Wheel resizes. Alt + wheel scales.","Arrows move. Ctrl fine, Shift fast, Alt resizes.","Home / End / PgUp / PgDn align. Ins centers.","V toggles visibility. Ctrl + Shift + V shows all.","C grid, D spacing, O subdivisions, A snap","L outlines, T filter, N samples, F full view","Ctrl + Z / Y undo and redo. Right click deselects."};
        CG_FillRect(canvas.x+10,45,canvas.w-20,210,panel);
        for(int i=0;i<9;i++)Text(canvas.x+20,55.f+21*i,tips[i],.16f,i?ink:accent,canvas.w-40);
    }
    if(!modal && !dragging && !showHelp){
        const float vx=(mouseX-canvas.x)/ratio,vy=(mouseY-canvas.y)/ratio;
        size_t count;const Descriptor *descriptors=Components(count);
        if(Inside(canvas,mouseX,mouseY)){
            Rect hovered;int i=CanvasHit(vx,vy,hovered);if(i>=0){
                Rect outline={canvas.x+hovered.x*ratio,canvas.y+hovered.y*ratio,hovered.w*ratio,hovered.h*ratio};
                CG_DrawRect_FixedBorder(outline.x,outline.y,outline.w,outline.h,1,muted);
                CG_FillRect(0,465,width-212,15,panel);Text(4,469,va("%s: %s",descriptors[i].id,Editable(i)?"Click to select. Drag to move; drag an edge to resize.":Exclusion(i)),.14f,ink,width-220);
            }
        }
        for(int i=0;i<widgetCount;++i)if(Inside(widgets[i].rect,mouseX,mouseY)){
            const int a=widgets[i].action;const char *help=nullptr;
            if(a==2)help="Save and verify on disk. Keep the previous valid generation.";
            else if(a==3)help="Apply for this session. Use Save to keep changes after restart.";
            else if(a==4)help="Close with a choice to save, keep the session or discard changes.";
            else if(a>=1000)help=va("%s  |  Click to select, V toggles visibility.",descriptors[a-1000].id);
            else if(a==8)help="Show grid. A toggles snapping independently.";
            else if(a==9)help="Switch isolated example data on/off. Actual game state stays untouched.";
            else if(a>=100&&a<=105)help="Enter a number; Enter confirms, Escape cancels the field.";
            else if(a==114)help="Cycle positioned parent components. Cyclic dependencies are rejected.";
            else if(a==115)help="Stack after the parent; hidden parent rows collapse.";
            if(help){CG_FillRect(0,465,width-212,15,panel);Text(4,469,help,.14f,ink,width-220);}break;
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
    ++mouseEvents;
    mouseX=static_cast<float>(x);mouseY=static_cast<float>(y);if(!opened||!dragging)return;
    if(slider>=0){Slide();return;}
    Rect c=EditorCanvas();const float s=c.w/CurrentViewport().width;Rect r=dragRect;
    if(resizing){
        r.w=max(1.f,r.w+resizeX*(mouseX-dragX)/s);
        r.h=max(1.f,r.h+resizeY*(mouseY-dragY)/s);
        if(trap_Key_IsDown(K_SHIFT)&&dragRect.w>0&&dragRect.h>0){
            float factor=resizeX?r.w/dragRect.w:r.h/dragRect.h;
            factor=max(factor,1.f/min(dragRect.w,dragRect.h));
            r.w=dragRect.w*factor;r.h=dragRect.h*factor;
        }
        if(resizeX<0)r.x+=dragRect.w-r.w;
        if(resizeY<0)r.y+=dragRect.h-r.h;
    }
    else{r.x+=(mouseX-dragX)/s;r.y+=(mouseY-dragY)/s;}if(snap&&!resizing){
        const float step=480.f/(gridSpacing*gridSpacing);
        const float stepX=CurrentViewport().width/(gridSpacing*gridSpacing);
        r.x=std::floor(r.x/stepX+.5f)*stepX;
        r.y=std::floor(r.y/step+.5f)*step;
    }
    if(edges&&!resizing&&!trap_Key_IsDown(K_ALT)){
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
    r.x=Com_Clamp(-r.w+4,CurrentViewport().width-4,r.x);r.y=Com_Clamp(-r.h+4,476,r.y);
    Profile candidate=dragProfile;Properties p=Positioned(candidate.items[selected],r);
    if(resizing){p.placement.widthMode=WidthMode::Fixed;p.placement.offset.w=r.w/p.scale;p.placement.offset.h=r.h/p.scale;}
    candidate.items[selected]=p;if(ValidateProfile(candidate))SetActiveProfile(candidate);
}
void EditorKey(int key,bool down) {
    ++keyEvents;lastKey=key;
    if(!opened)return;
    if(!down){if(key==K_MOUSE1&&dragging)dragReleasePending=true;return;}
    if(dragReleasePending)FinishDrag();
    if(key==K_MOUSE2){
        if(showHelp){showHelp=false;return;}
        if(modal){modal=0;return;}
        focus=-1;
        if(dragging){dragging=false;slider=-1;Publish();}
        selected=-1;
        return;
    }
    if(focus>=0){
        if(key==K_MOUSE1){if(CommitInput())EditorKey(key,down);return;}
        if(key==K_TAB){const int old=focus;if(CommitInput())BeginInput(old>=100&&old<=105?100+(old-99)%6:old>=130&&old<=133?130+(old-129)%4:old>=140&&old<=142?140+(old-139)%3:old==150?151:150);return;}
        if(key=='a' && trap_Key_IsDown(K_CTRL)){selectAll=true;return;}
        if(key==K_ENTER||key==K_KP_ENTER){CommitInput();return;}if(key==K_ESCAPE){focus=-1;return;}
        if(key==K_BACKSPACE){size_t n=std::strlen(input);if(selectAll){input[0]=0;selectAll=false;}else if(n)input[n-1]=0;return;}
        if(key & K_CHAR_FLAG){int c=key&~K_CHAR_FLAG;size_t n=std::strlen(input);if(c>=32&&c<=126&&n<sizeof(input)-1){if(selectAll){input[0]=0;n=0;selectAll=false;}input[n]=static_cast<char>(c);input[n+1]=0;}return;}
        return;
    }
    if(key==K_ESCAPE&&showHelp){showHelp=false;return;}
    if(key==K_ESCAPE && dragging){dragging=false;slider=-1;dragReleasePending=false;Publish();return;}
    if(key==K_ESCAPE){if(modal)modal=0;else Action(1);return;}
    int a=-1,b=-1;if(cgDC.getKeysForBinding)cgDC.getKeysForBinding("edithud",&a,&b);
    const EditorShortcut shortcut=ResolveEditorShortcut(key,a,b,modal);
    if(shortcut==EditorShortcut::Toggle){Action(1);return;}
    if(shortcut==EditorShortcut::Preview){fullPreview=!fullPreview;return;}
    if(modal){if(key==K_MOUSE1)for(int i=0;i<widgetCount;++i)if(Inside(widgets[i].rect,mouseX,mouseY)){Action(widgets[i].action);break;}return;}
    if(dragging)return;
    if(key==K_F1||key=='h'){showHelp=!showHelp;return;}
    if(key=='v'&&trap_Key_IsDown(K_CTRL)&&trap_Key_IsDown(K_SHIFT)){
        Profile next=model.Current();
        for(auto &item:next.items)item.visible=true;
        if(model.Replace(next))Publish();
        return;
    }
    if(key=='v'&&Editable(selected)){Action(110);return;}
    if(key=='n'){Action(9);return;}
    if(key=='t'){Action(10);return;}
    if(key=='c'){Action(8);return;}
    if(key=='o'){microGrid=!microGrid;if(!grid)grid=1;return;}
    if(key=='d'){gridSpacing=gridSpacing==4?8:gridSpacing==8?10:4;if(!grid)grid=1;return;}
    if(key=='l'){outlines=(outlines+1)%3;return;}
    if(key=='a'){snap=!snap;Note(snap?"Snap on":"Snap off");return;}
    if(key==K_F2){BeginInput(150);return;}if(key==K_F3){BeginInput(151);return;}
    if(key==K_ENTER||key==K_KP_ENTER){if(trap_Key_IsDown(K_CTRL))Action(3);else if(Editable(selected)&&!Locked(selected))BeginInput(100);return;}
    const bool ctrl=trap_Key_IsDown(K_CTRL);
    const bool shift=trap_Key_IsDown(K_SHIFT);
    if(ctrl&&(key=='z'||key=='Z')){Action(6);return;}if(ctrl&&(key=='y'||key=='Y')){Action(7);return;}
    if(Editable(selected)&&Locked(selected)&&(key==K_MWHEELUP||key==K_MWHEELDOWN||key==K_HOME||key==K_END||key==K_INS||key==K_PGUP||key==K_PGDN||key==K_LEFTARROW||key==K_RIGHTARROW||key==K_UPARROW||key==K_DOWNARROW))return;
    if(key==K_MWHEELUP||key==K_MWHEELDOWN){
        if(mouseX>=CurrentViewport().width-212){
            if(tab==3&&mouseY>210)profileScroll=max(0,profileScroll+(key==K_MWHEELUP?-1:1));
            return;
        }
        if(!Editable(selected)||!Inside(EditorCanvas(),mouseX,mouseY))return;
        Properties p=model.Current().items[selected];
        const float delta=(key==K_MWHEELUP?1.f:-1.f)*(ctrl?.1f:shift?5.f:1.f);
        if(trap_Key_IsDown(K_ALT))p.scale=Com_Clamp(.25f,4,p.scale+delta*.01f);
        else {
            Rect r=SelectionRect();
            if(r.w+delta<1||r.h+delta<1)return;
            r.x-=delta*.5f;r.y-=delta*.5f;r.w+=delta;r.h+=delta;
            p=Positioned(p,r);p.placement.widthMode=WidthMode::Fixed;
            p.placement.offset.w=r.w/p.scale;p.placement.offset.h=r.h/p.scale;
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
            int next=(tab+1)%6;
            if(next==2&&(selected<0||(!MessageList(d[selected].id)&&strcmp(d[selected].id,"pickup_feed")&&strcmp(d[selected].id,"round_stats"))))next=3;
            if(next==5&&(selected<0||d[selected].kind!=Kind::Bar))next=0;
            Action(20+next);
        }
        else{size_t count;Components(count);do{selected=(selected+1)%static_cast<int>(count);}while(!Editable(selected));}
        return;
    }

    if(key==K_MOUSE1){
        if(showHelp){showHelp=false;return;}
        for(int i=0;i<widgetCount;++i)if(Inside(widgets[i].rect,mouseX,mouseY)){
            int id=widgets[i].action;
            if(id==204&&Editable(selected)&&Locked(selected))return;
            if(id>=200&&id<=211&&Editable(selected)){
                slider=id-200;track=widgets[i].rect;dragProfile=model.Current();
                dragging=true;Slide();return;
            }
            if(ctrl&&id>=1000){SelectMore(id-1000);return;}
            Action(id);return;
        }
        Rect c=EditorCanvas();if(Inside(c,mouseX,mouseY)) {
            size_t count;Components(count);const float s=c.w/CurrentViewport().width;const float vx=(mouseX-c.x)/s,vy=(mouseY-c.y)/s;
            {Rect r;int i=CanvasHit(vx,vy,r);if(i>=0){if(ctrl){SelectMore(i);return;}Action(1000+i);if(Locked(i))return;const float ex=min(5.f/s,r.w*.25f),ey=min(5.f/s,r.h*.25f);
                resizeX=vx<r.x+ex?-1:vx>=r.x+r.w-ex?1:0;
                resizeY=vy<r.y+ey?-1:vy>=r.y+r.h-ey?1:0;
                resizing=resizeX||resizeY;dragging=true;dragReleasePending=false;dragX=mouseX;dragY=mouseY;dragRect=r;dragProfile=model.Current();return;}}
        }return;
    }
    if(Editable(selected)&&(key==K_LEFTARROW||key==K_RIGHTARROW||key==K_UPARROW||key==K_DOWNARROW)) {
        Rect r=SelectionRect();const float n=ctrl?.1f:shift?5.f:1.f;r.x+=key==K_LEFTARROW?-n:key==K_RIGHTARROW?n:0;r.y+=key==K_UPARROW?-n:key==K_DOWNARROW?n:0;
        Properties p=model.Current().items[selected];
        if(trap_Key_IsDown(K_ALT)){
            r=SelectionRect();r.w=max(1.f,r.w+(key==K_LEFTARROW?-n:key==K_RIGHTARROW?n:0));r.h=max(1.f,r.h+(key==K_UPARROW?-n:key==K_DOWNARROW?n:0));
            p=Positioned(p,r);p.placement.widthMode=WidthMode::Fixed;p.placement.offset.w=r.w/p.scale;p.placement.offset.h=r.h/p.scale;
        }else p=Positioned(p,r);
        Change(p);
    }
}
void EditorCommand() {
    char action[32],arg[80],value[80];trap_Argv(1,action,sizeof(action));trap_Argv(2,arg,sizeof(arg));trap_Argv(3,value,sizeof(value));
    if(!Q_stricmp(action,"perf")){CG_HudPerfProbe();return;}
    if(!*action||!Q_stricmp(action,"open")){if(!opened)EditorToggle();return;}
    SyncVisibility(true);
    if(!opened){CG_Printf("[skipnotify]Open edithud first.\n");return;}
    if(dragging)return;
    if(!Q_stricmp(action,"mark")){SelectMore(FindComponent(arg));return;}
    if(!Q_stricmp(action,"tool")){
        const char *commands[]={"lock","edges","group","detach","stack","left","right","top","bottom","distribute","pingstack","copy","paste","field","reset","clear"};
        for(int n=0;n<16;++n)if(!Q_stricmp(arg,commands[n])){DesignTool(400+n);return;}
        return;
    }
    if(!Q_stricmp(action,"tab")){
        if(!Q_stricmp(arg,"tools")){Action(26);return;}
        if(!Q_stricmp(arg,"stats") && selected==FindComponent("round_stats")){Action(22);return;}
        const char *names[]={"color","font","feed","profiles","style","bar"};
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
            const int styles[]={0,2,3,1,4,5,6};
            int n=atoi(value);if(n>=0&&n<=6){Properties p=model.Current().items[selected];p.shadow=styles[n];Change(p);}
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
}
