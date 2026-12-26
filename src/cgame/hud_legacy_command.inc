// Included from hud_editor.cpp to share its validation, cloning and undo path.
namespace LegacyEdit {
static int Component(const char *token) {
    size_t count;
    const auto *items=Components(count);
    if(!Q_stricmp(token,"popupmessages1"))token="popupmessages";
    for(int i=0;i<int(count);++i){
        const char *alias=LegacyName(i);
        if(!Q_stricmp(token,items[i].id)||(alias&&!Q_stricmp(token,alias)))return i;
    }
    return -1;
}

struct Arguments {
    int index=2;
    int count=trap_Argc();
    float circleDensity=0;
    bool Read(char *token,int size) {
        if(index>=count)return false;
        trap_Argv(index++,token,size);
        return token[0]&&int(std::strlen(token))<size-1;
    }
    bool Number(float &value) {
        char token[64],*end=nullptr;
        if(!Read(token,sizeof(token)))return false;
        const double n=std::strtod(token,&end);
        if(*end || !(n>=-1000000 && n<=1000000))return false;
        value=float(n);
        return true;
    }
    bool Numeric()const{
        if(index>=count)return false;
        char token[64];
        trap_Argv(index,token,sizeof(token));
        return token[0]&&std::strchr("0123456789.+-",token[0]);
    }
    bool Color(float *out) {
        char token[64];
        if(!Read(token,sizeof(token)))return false;
        if(LegacyColorToken(token,out))return true;
        --index;
        if(!Number(out[0])||!Number(out[1])||!Number(out[2]))return false;
        const bool alpha=Numeric();
        if(alpha&&!Number(out[3]))return false;
        bool bytes=false;
        for(int j=0;j<4;++j)if(out[j]>1)bytes=true;
        if(bytes)for(int j=0;j<(alpha?4:3);++j){
            if(out[j]!=int(out[j]))return false;
            out[j]/=255.f;
        }
        return true; // ValidateProfile checks all channel ranges.
    }
    bool Position(Rect &r){
        if(Numeric())return Number(r.x)&&Number(r.y);
        char name[32];
        if(!Read(name,sizeof(name)))return false;
        const float right=CurrentViewport().width-r.w,bottom=480.f-r.h;
        if(!Q_stricmp(name,"center")){r.x=right*.5f;r.y=bottom*.5f;}
        else if(!Q_stricmp(name,"left"))r.x=0;
        else if(!Q_stricmp(name,"right"))r.x=right;
        else if(!Q_stricmp(name,"top"))r.y=0;
        else if(!Q_stricmp(name,"bottom"))r.y=bottom;
        else if(!Q_stricmp(name,"topleft"))r.x=r.y=0;
        else if(!Q_stricmp(name,"topright")){r.x=right;r.y=0;}
        else if(!Q_stricmp(name,"bottomleft")){r.x=0;r.y=bottom;}
        else if(!Q_stricmp(name,"bottomright")){r.x=right;r.y=bottom;}
        else return false;
        if(Numeric()){
            float dx,dy;
            if(!Number(dx)||!Number(dy))return false;
            r.x+=dx;r.y+=dy;
        }
        return true;
    }
};

static bool Field(Arguments &args,const char *name,Properties &p,Rect &r,int id) {
    auto is=[&](const char *key){return !Q_stricmp(key,name);};
    if(is("colorMain")){p.tint=true;return args.Color(p.mainColor);}
    if(is("colorSecondary")){p.secondaryTint=true;return args.Color(p.secondaryColor);}
    if(is("colorBackground"))return args.Color(p.backgroundColor);
    if(is("colorBorder"))return args.Color(p.borderColor);
    const bool internal=is("internalLocation")||is("internalPosition");
    const bool size=is("size")||is("location")||is("internalLocation")||is("w")||is("h");
    if(internal||size||is("position")||is("x")||is("y")){
        if(internal&&p.positioned){r.x=p.placement.offset.x;r.y=p.placement.offset.y;}
        if(is("position")){
            if(!args.Position(r))return false;
        }else{
            if((internal||is("location")||is("x"))&&!args.Number(r.x))return false;
            if((internal||is("location")||is("y"))&&!args.Number(r.y))return false;
        }
        if(size){
            if(!is("h")&&!args.Number(r.w))return false;
            if(!is("w")&&!args.Number(r.h))return false;
            p.placement.widthMode=WidthMode::Fixed;
        }
        if(!(r.w>0 && r.h>0))return false;
        if(!internal){
            const auto widthMode=p.placement.widthMode;
            const bool legacy=p.placement.legacyFrame;
            p.placement=DetachedPlacement(id,r,CurrentViewport().width);
            p.placement.widthMode=widthMode;
            p.placement.legacyFrame=legacy;
        }else{
            if(!p.positioned)p.placement.self=p.placement.target=Anchor::TopLeft;
            p.placement.referenceWidth=CurrentViewport().width;
            p.placement.offset=r;
        }
        p.positioned=true;
        p.placement.offset.w=r.w/p.scale;p.placement.offset.h=r.h/p.scale;
        return true;
    }
    if(is("parentAnchorComponent")||is("anchorPoint")||is("parentAnchorPoint")||is("autoAdjust")){
        if(!p.positioned){
            p.positioned=true;p.placement.self=p.placement.target=Anchor::TopLeft;
            p.placement.referenceWidth=CurrentViewport().width;
            p.placement.offset={r.x*640.f/CurrentViewport().width,r.y,r.w/p.scale,r.h/p.scale};
        }
        if(is("parentAnchorComponent")){
            char token[64];
            if(!args.Read(token,sizeof(token)))return false;
            const bool clear=!Q_stricmp(token,"null")||!Q_stricmp(token,"empty");
            int parent=clear?-1:Component(token);
            if(!clear&&(!Editable(parent)||parent==id))return false;
            p.placement.parent=parent;
            p.placement.stacked=false;
            return true;
        }
    }
    float n;
    if(!args.Number(n))return false;
    if(is("scale")){
        if(n<25||n>400)return false;
        p.scale=n*.01f;
        if(p.positioned&&p.placement.legacyFrame){
            p.placement.offset.w=r.w/p.scale;
            p.placement.offset.h=r.h/p.scale;
        }
        return true;
    }
    if(is("feedTime")){p.feedTime=n*.001f;return true;}
    if(is("feedStayTime")){p.feedStay=n*.001f;return true;}
    if(is("feedFadeTime")){p.feedFade=n*.001f;return true;}
    if(is("circleDensityPoint")){if(n<=0)return false;args.circleDensity=n;return true;}
    if(is("circleStartAngle")){p.arc[1]=n;return true;}
    if(is("circleEndAngle")){p.arc[2]=n;return true;}
    if(is("circleThickness")){p.arc[3]=n;return true;}
    const int v=int(n);
    if(n!=v)return false;
    if(is("style"))p.style=v;
    else if(is("styleText")){if(v<0||v>6)return false;p.shadow=textStyles[v];}
    else if(is("alignText")){if(v<0||v>3)return false;p.alignment=v;}
    else if(is("barStyle")){
        if(v<0||v>16383)return false;
        p.barFlags=(v&127)|((v&128)<<1);p.barExtras=v&0x1f00;p.circular=(v&8192)!=0;
    }else if(is("anchorPoint")||is("parentAnchorPoint")){
        if(v<0||v>8)return false;
        (is("anchorPoint")?p.placement.self:p.placement.target)=static_cast<Anchor>(v);
    }else if(v!=0&&v!=1)return false;
    else if(is("visible"))p.visible=v!=0;
    else if(is("showBackground"))p.background=v;
    else if(is("showBorder"))p.border=v;
    else if(is("autoAdjust"))p.placement.widthMode=v?WidthMode::Content:WidthMode::Fixed;
    else return false;
    return true;
}
static void Usage(){
    CG_Printf("[skipnotify]editcomponent save | clone <source> [target] | delete <name>\n"
              "editcomponent <component> <field> <values> ...\n"
              "Use editcomponent <component> to show its settings and style flags.\n"
              "Use hudprofile list for names. Built-in HUDs are read-only.\n");
}

static void ComponentList(){
    size_t count;
    const auto *items=Components(count);
    std::string line;
    for(int i=0;i<int(count);++i){
        if(!Editable(i))continue;
        if(!line.empty())line+="  ";
        line+=items[i].id;
        if(line.size()>67){CG_Printf("[skipnotify]%s\n",line.c_str());line.clear();}
    }
    if(!line.empty())CG_Printf("[skipnotify]%s\n",line.c_str());
}

static void StyleHelp(int id,const Properties &p,bool bar){
    size_t count;
    const auto &item=Components(count)[id];
    const char *name=item.id;
    const char *labels[16]={};
    int mask=p.style<0?StyleDefault(name):p.style;
    if(bar){
        if(item.kind!=Kind::Bar){CG_Printf("[skipnotify]%s has no barStyle.\n",name);return;}
        for(int i=0;i<14;++i)labels[i]=barLabels[i];
        mask=EffectiveBarStyle(name,p);
    }else if(const auto *set=OptionsFor(name)){
        for(int i=0;i<16;++i)labels[i]=set->labels[i];
        if(!strcmp(name,"chat")&&p.plainIcons)mask=1;
    }
    if(!labels[0]){CG_Printf("[skipnotify]No style flags for %s.\n",name);return;}
    CG_Printf("[skipnotify]%s %s %d%s\n",name,bar?"barStyle":"style",mask,
              bar&&p.barFlags<0?" (base flags automatic)":"");
    std::string line;
    for(int i=0;i<16;++i)if(labels[i]){
        line+=va("%s%d %s^7  ",mask&(1<<i)?"^2":"^7",1<<i,labels[i]);
        if(i%3==2){CG_Printf("[skipnotify]%s\n",line.c_str());line.clear();}
    }
    if(!line.empty())CG_Printf("[skipnotify]%s\n",line.c_str());
}

static void ComponentHelp(int id,const Properties &p){
    size_t count;
    const auto &item=Components(count)[id];
    const char *alias=LegacyName(id);
    Rect r={};
    if(!ResolvedRect(id,r))InitialRect(id,r);
    CG_Printf("[skipnotify]%s%s%s  location %.1f %.1f %.1f %.1f  scale %.1f  visible %d\n"
              "x y w h | position <x y or corner [dx dy]> | size <w h> | scale 25-400\n"
              "anchorPoint parentAnchorPoint parentAnchorComponent internalLocation internalPosition autoAdjust\n"
              "colorMain colorSecondary colorBackground colorBorder (name, hex or RGB[A]) showBackground showBorder\n",
              item.id,alias&&Q_stricmp(item.id,alias)?" / ":"",alias&&Q_stricmp(item.id,alias)?alias:"",
              r.x,r.y,r.w,r.h,p.scale*100,p.visible?1:0);
    if(item.kind==Kind::Text||item.kind==Kind::Panel||item.kind==Kind::Feed)
        CG_Printf("[skipnotify]styleText 0-6 | alignText 0-3 (left, center, right, center2)\n");
    if(TimedFeed(item.id))CG_Printf("[skipnotify]feedTime feedStayTime feedFadeTime (ms)\n");
    StyleHelp(id,p,false);
    if(item.kind==Kind::Bar){
        CG_Printf("[skipnotify]circleDensityPoint %.3f circleStartAngle %.1f circleEndAngle %.1f circleThickness %.1f\n",
                  LegacyCircleDensity(r,p.arc[3],p.arc[0]),p.arc[1],p.arc[2],p.arc[3]);
        StyleHelp(id,p,true);
    }
}
} // namespace LegacyEdit

void LegacyComponentCommand(){
    char token[64];
    trap_Argv(1,token,sizeof(token));
    const int argc=trap_Argc();
    const bool clone=!Q_stricmp(token,"clone"),remove=!Q_stricmp(token,"delete"),save=!Q_stricmp(token,"save");
    if(clone||remove||save){
        // Do not infer the active HUD for a missing source or deletion target.
        if((save&&argc!=2)||(clone&&argc!=3&&argc!=4)||(remove&&argc!=3)){
            LegacyEdit::Usage();return;
        }
        for(int i=2;i<argc;++i){
            char name[64];
            trap_Argv(i,name,sizeof(name));
            if(!SafeProfileName(name)){LegacyEdit::Usage();return;}
        }
        ProfileCommand();return;
    }
    if(argc<2||!Q_stricmp(token,"help")||!strcmp(token,"?")){
        LegacyEdit::Usage();LegacyEdit::ComponentList();return;
    }
    const int id=LegacyEdit::Component(token);
    if(!Editable(id)){
        CG_Printf("[skipnotify]Unknown or unavailable HUD component: %s\n",token);
        LegacyEdit::Usage();return;
    }
    const auto &current=(opened?model.Current():ActiveProfile()).items[id];
    if(argc==2){LegacyEdit::ComponentHelp(id,current);return;}
    trap_Argv(2,token,sizeof(token));
    if(!Q_stricmp(token,"help")||!strcmp(token,"?")){LegacyEdit::ComponentHelp(id,current);return;}
    if(argc==3&&(!Q_stricmp(token,"style")||!Q_stricmp(token,"barStyle"))){
        LegacyEdit::StyleHelp(id,current,!Q_stricmp(token,"barStyle"));return;
    }
    if(opened&&(holdAction||modal||dragging||slider>=0||focus>=0||Locked(id))){
        CG_Printf("[skipnotify]Finish the current operation or unlock the component first.\n");return;
    }
    Rect rect;
    if(!ResolvedRect(id,rect)&&!InitialRect(id,rect)){CG_Printf("[skipnotify]HUD component has no layout yet.\n");return;}
    LegacyEdit::Arguments args;
    Profile candidate=opened?model.Current():ActiveProfile();
    Properties &prop=candidate.items[id];
    const Rect initial=rect;
    const float oldThickness=prop.arc[3];
    while(args.index<args.count){
        if(!args.Read(token,sizeof(token))||!LegacyEdit::Field(args,token,prop,rect,id)){
            CG_Printf("[skipnotify]Invalid editcomponent field or value: %s\n",token);
            if(!Q_stricmp(token,"style")||!Q_stricmp(token,"barStyle"))
                LegacyEdit::StyleHelp(id,current,!Q_stricmp(token,"barStyle"));
            return;
        }
    }
    if(args.circleDensity>0||prop.arc[3]!=oldThickness||
       (prop.placement.legacyFrame&&(rect.w!=initial.w||rect.h!=initial.h))){
        size_t count;
        if(Components(count)[id].kind==Kind::Bar){
            const float density=args.circleDensity>0?args.circleDensity:LegacyCircleDensity(initial,oldThickness,prop.arc[0]);
            prop.arc[0]=LegacyCirclePoints(rect,prop.arc[3],density);
        }else if(args.circleDensity>0||prop.arc[3]!=oldThickness){
            CG_Printf("[skipnotify]Circle settings require a bar.\n");return;
        }
    }
    if(!ValidateProfile(candidate)){
        CG_Printf("[skipnotify]Invalid HUD settings or anchor. Position the parent first.\n");return;
    }
    if(opened){
        selected=id;
        if(!CommitChange(prop))CG_Printf("[skipnotify]HUD change rejected.\n");
        return;
    }
    if(SameProperties(ActiveProfile().items[id],prop))return;
    std::string error;
    if(BuiltinProfile(ActiveProfile().name)&&!CloneProfile(ActiveProfile(),nullptr,error)){
        CG_Printf("[skipnotify]HUD: %s\n",error.c_str());return;
    }
    Profile previous=ActiveProfile();
    const Properties edited=prop;
    candidate=previous;
    // Keep the validated property across the transition to the new clone.
    candidate.items[id]=edited;
    candidate.inherit[id]=false;
    SetActiveProfile(candidate);
    if(!KeepSession(error)){
        SetActiveProfile(previous);
        CG_Printf("[skipnotify]HUD: %s\n",error.c_str());
    }
}
