#include "hud_profile.h"
#include "jsoncpp/json/json.h"
#include <cstring>
#include <memory>
namespace XmodHud {
bool TimedFeed(const char *id){
    for(const char *key:{"killfeed","pickup_feed","chat","popup_2","popup_3","popup_4","xp_gain"})
        if(!std::strcmp(id,key))return true;
    return false;
}
bool SupportsGauge(int index) {
    return index>=0 && (index==FindComponent("health_bar") || index==FindComponent("stamina_bar") || index==FindComponent("charge_bar"));
}
Properties DefaultProperties() {
    Properties p={}; p.placement=ScreenPlacement({0,0,1,1},640);
    p.arc[0]=96;p.arc[2]=360;p.arc[3]=3;
    p.visible=true; p.scale=1;p.symbols.gap=4;p.compass={83,100,true,true,true};
    for(int i=0;i<4;++i) p.secondaryColor[i]=p.mainColor[i]=1;
    p.backgroundColor[0]=.06f;p.backgroundColor[1]=.09f;p.backgroundColor[2]=.12f;p.backgroundColor[3]=.8f;
    p.borderColor[0]=.6f;p.borderColor[1]=.5f;p.borderColor[2]=.3f;p.borderColor[3]=.7f;
    p.style=-1;p.background=p.border=p.shadow=-1;p.barFlags=-1;
    return p;
}
Profile DefaultProfile(int layout) {
    Profile p={};p.version=1;p.baseLayout=layout?1:0;p.name[0]=layout?'1':'0';
    for(int i=0;i<MaxComponents;++i) p.items[i]=DefaultProperties();
    auto &banner=p.items[FindComponent("banner")];
    banner.alignment=1;
    banner.shadow=1;
    for(const char *id:{"clock","speed","fps","snapshot","ping","lagometer","round_stats"}){
        int i=FindComponent(id);if(i>=0)p.items[i].visible=false;
    }
    // Additional Legacy widgets are opt-in, including when reading older profiles.
    const int first=FindComponent("sprint_text");
    if(first>=0)for(int i=first;i<MaxComponents;++i)p.items[i].visible=false;
    // These parts of the stock HUD start attached to their original widgets.
    for(const char *id:{"reinforcement","spawn_timer","cursor_bar"}){
        int i=FindComponent(id);if(i>=0)p.items[i].visible=true;
    }
    return p;
}
const char *Exclusion(int i) {
    size_t count; const Descriptor *d=Components(count);
    if(i<0 || static_cast<size_t>(i)>=count) return "Unknown component";
    if(d[i].layer==Layer::World) return "World projection: follows an entity, not a screen position";

    if(!strcmp(d[i].id,"multiview")) return "Interactive multiview windows keep their own layout controls";
    if(!strcmp(d[i].id,"shoutcaster")) return "Projected player labels follow world positions";
    if(!strcmp(d[i].id,"stats_debug")) return "Developer diagnostic window";
    return nullptr;
}
bool Editable(int i) { return Exclusion(i)==nullptr; }
static bool SafeNumber(float n,float lo,float hi) {
    unsigned bits;std::memcpy(&bits,&n,4);return (bits&0x7f800000u)!=0x7f800000u && n>=lo && n<=hi;
}
bool ValidateProfile(const Profile &p) {
    if(!std::memchr(p.parentName,0,sizeof(p.parentName))||(*p.parentName&&!SafeProfileName(p.parentName)))return false;
    if(p.version!=1 || p.baseLayout<0 || p.baseLayout>1 || !std::memchr(p.name,0,sizeof(p.name))) return false;
    size_t count;const Descriptor *descriptors=Components(count); Placement positions[MaxComponents];
    for(size_t i=0;i<count;++i) {
        const Properties &v=p.items[i];
        const Kind kind=descriptors[i].kind;
        const GaugeStyle &g=v.gauge;
        if(g.mode && (!SupportsGauge((int)i) || g.mode<1 || g.mode>6 || g.segments<1 || g.segments>32 ||
            g.gap<0 || g.gap>8 || g.warning<0 || g.warning>100 || g.number<0 || g.number>2 ||
            g.icon<0 || g.icon>1 || g.gradient<0 || g.gradient>1))return false;
        const StatsStyle &s=v.stats;
        if(s.order[0]){
            if(std::strcmp(descriptors[i].id,"round_stats") || s.columns<1 || s.columns>5 ||
               s.size<70 || s.size>180 || s.padding<1 || s.padding>12 || s.spacing<0 ||
               s.spacing>12 || s.minimum<0 || s.minimum>320 || s.font<0 || s.font>1)return false;
            for(const char *k=s.order;*k;++k)
                if(*k<'0'||*k>'4'||std::strchr(k+1,*k))return false;
            for(const auto &label:s.labels)for(const char *k=label;*k;++k)
                if(*k<32 || *k>126 || *k=='^')return false;
        }
        if(!SafeNumber(v.arc[0],3,256)||!SafeNumber(v.arc[1],0,360)||!SafeNumber(v.arc[2],0,360)||!SafeNumber(v.arc[3],1,32))return false;
        if((kind!=Kind::Bar && (v.circular||v.barFlags!=-1||v.barExtras)) ||
           (kind!=Kind::Text && kind!=Kind::Feed && kind!=Kind::Panel && v.shadow!=-1) ||
           (!TimedFeed(descriptors[i].id) && (v.feedTime!=0 || v.feedStay!=0 || v.feedFade!=0)))return false;
        if((v.positioned && v.placement.HasFrame() && (v.placement.offset.w*v.scale>4096 || v.placement.offset.h*v.scale>480)) ||
            !SafeNumber(v.scale,.25f,4.f) || v.background < -1 || v.background>1 || v.border < -1 || v.border>1 ||
            (v.barExtras&~0x1f00)||v.style < -1 || v.shadow < -1 || v.shadow>6 || v.alignment<0 || v.alignment>3 || v.barFlags < -1 || (v.barFlags>=0 && (v.barFlags&~0x17f)!=0) ||
            !SafeNumber(v.feedTime,0,30) || !SafeNumber(v.feedStay,0,30) || !SafeNumber(v.feedFade,0,30)) return false;
        for(int c=0;c<4;++c) if(!SafeNumber(v.secondaryColor[c],0,1) || !SafeNumber(v.mainColor[c],0,1) || !SafeNumber(v.backgroundColor[c],0,1) || !SafeNumber(v.borderColor[c],0,1)) return false;
        const auto &c=v.compass;
        if(c.radius<40||c.radius>100||c.zoom<50||c.zoom>200)return false;
        if((c.radius!=83||c.zoom!=100||!c.ring||!c.needle||!c.markers)&&std::strcmp(descriptors[i].id,"compass"))return false;
        const SymbolStyle &sym=v.symbols;
        if(sym.gap<0||sym.gap>24||sym.size<0||sym.size>48)return false;
        if(std::strcmp(descriptors[i].id,"equipment") && (sym.gap!=4||sym.vertical||sym.reverse||
           (sym.size && std::strcmp(descriptors[i].id,"compass") && std::strcmp(descriptors[i].id,"weapon_icon"))))return false;
        if(v.hideWhen<0 || v.hideWhen>15 || (v.hideWhen && !Editable(static_cast<int>(i))))return false;
        if(v.rows<0 || v.rows>20 || v.iconSize<0 || v.iconSize>32 ||
           ((v.rows||v.iconSize||v.newestFirst||v.plainIcons) &&
             std::strcmp(descriptors[i].id,"killfeed") && std::strcmp(descriptors[i].id,"chat") &&
             std::strcmp(descriptors[i].id,"popup_2") && std::strcmp(descriptors[i].id,"popup_3") &&
             std::strcmp(descriptors[i].id,"popup_4")))return false;
        if(!Editable(static_cast<int>(i)) && (v.positioned || !v.visible || v.scale!=1 || v.secondaryTint || v.tint || v.background!=-1 || v.border!=-1 || v.shadow!=-1 || v.alignment!=0 || v.barFlags!=-1 || v.feedTime!=0 || v.feedStay!=0 || v.feedFade!=0)) return false;
        positions[i]=v.positioned?v.placement:ScreenPlacement({0,0,1,1},640);
        if(v.positioned && v.placement.parent>=0 && (v.placement.parent>=static_cast<int>(count) || !p.items[v.placement.parent].positioned)) return false;
    }
    Layout model;return model.Configure(positions,count);
}

// Keep additional defaults in a distinct namespace. Numeric aliases must
// never shadow a user's existing profile named e.g. "2" or "Shoutcaster".
const char *BuiltinName(int index){
    static const char *names[]={"0","1","Xmod_Alt2","Xmod_Alt3","Xmod_Competitor","Xmod_Shoutcaster","Xmod_ETmain","Xmod_Alt1",
                                "Xmod_jay1","Xmod_Apex","Xmod_Relay"};
    return index>=0&&index<int(sizeof(names)/sizeof(names[0]))?names[index]:nullptr;
}
int BuiltinIndex(const char *name){
    if(!name||!*name)return -1;
    auto fold=[](char c){return c>='A'&&c<='Z'?c+32:int(c);};
    for(int i=0;BuiltinName(i);++i){
        const char *a=name,*b=BuiltinName(i);
        while(*a&&*b&&fold(*a)==fold(*b)){++a;++b;}
        if(!*a&&!*b)return i;
    }
    return -1;
}
bool BuiltinProfile(const char *name){return BuiltinIndex(name)>=0;}
Placement ProfilePlacement(const Profile &profile,int index) {
    if(index<0 || index>=MaxComponents)return {};
    const auto &item=profile.items[index];
    Placement a=item.placement;
    if(!item.positioned || a.referenceWidth>0 || a.parent>=0)return a;
    // The Competitor preset put HP below the canvas and cut off the
    // fireteam title. Only adjust the original, unedited inherited frames.
    if(a.legacyFrame && (profile.inherit[index] || BuiltinIndex(profile.name)==4 ||
                         BuiltinIndex(profile.parentName)==4) && a.self==a.target) {
        if(index==FindComponent("health") && a.self==Anchor::Bottom &&
           a.offset.x==0 && a.offset.y==109.39999389648438f && a.offset.w==57 && a.offset.h==14) {
            a.offset.y=-115.f; // between the clock and the health bar
            return a;
        }
        if(index==FindComponent("fireteam") && a.self==Anchor::TopRight &&
           a.offset.y==-14.f && a.offset.w==320 && a.offset.h==103) {
            a.offset.y=2.f;
            return a;
        }
    }
    // The disabled charge label inherited from ETmain has its midpoint
    // beyond the right edge. Correct just this original slot when enabled.
    if(a.legacyFrame && index==FindComponent("charge_text") && a.self==Anchor::Bottom &&
       a.target==Anchor::BottomRight && a.offset.x==12.5f && a.offset.w==57.f) {
        a.self=Anchor::BottomRight;
        a.offset.x=-3.f;
        return a;
    }
    // The original Xmod presets and their native editor snapshots used a
    // 16:9 canvas without recording its width. Imported Legacy layouts have
    // their own canonical 640-wide offsets and must not be reinterpreted.
    if(a.legacyFrame && BuiltinIndex(profile.name)<8 && BuiltinIndex(profile.parentName)<8) {
        // Older standalone copies can have lost the parent name. Mixed
        // native and Legacy positions identify an Xmod-authored snapshot.
        bool mixed=false;
        for(const auto &v:profile.items)if(v.positioned && !v.placement.legacyFrame &&
            !v.placement.referenceWidth){mixed=true;break;}
        if(!mixed)return a;
    }
    constexpr float width=480.f*16.f/9.f;
    const float w=a.offset.w*item.scale, h=a.offset.h*item.scale;
    // Only the two automatic Xmod screen anchors (and upward-growing
    // feeds) need conversion. Preserve explicit anchors exactly.
    if(a.self!=a.target || (a.self!=Anchor::TopLeft && a.self!=Anchor::TopRight &&
       a.self!=Anchor::BottomLeft))return a;
    const float x=a.offset.x*(a.legacyFrame?width/640.f:1.f);
    Rect box={a.self==Anchor::TopRight?width+x-w:x,
              a.self==Anchor::BottomLeft?480.f+a.offset.y-h:a.offset.y,w,h};
    // Keep upward-growing feeds attached to their bottom edge. For the
    // hint, the old editor measured just the text in some snapshots.
    const bool feed=a.self==Anchor::BottomLeft && !a.HasFrame();
    AnchorPlacement(a,box,{0,0,width,480},width,!feed);
    if(index==FindComponent("artillery_hint")){
        const float dx=box.x+.5f*(box.w-width);
        if(dx>=-1.f && dx<=1.f) {
            a.self=a.target=Anchor::Top;
            a.offset.x=0;a.offset.y=box.y;
        }
    }
    return a;
}
bool SafeProfileName(const std::string &name) {
    if(name.empty() || name.size()>32)return false;
    std::string folded=name;for(char &c:folded)if(c>='A'&&c<='Z')c+='a'-'A';if(folded=="default")return false;
    for(char c:name)if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-'))return false;
    return true;
}
static Json::Value Color(const float *c){Json::Value v(Json::arrayValue);for(int i=0;i<4;++i)v.append(c[i]);return v;}
bool EncodeProfile(const Profile &p,unsigned generation,std::string &text,bool compact) {
    if(!ValidateProfile(p) || generation==0 || generation>2147483646u)return false;
    Json::Value root;root["schema"]=1;root["generation"]=generation;root["name"]=p.name;root["layout"]=p.baseLayout;
    if(*p.parentName)root["parentHUD"]=p.parentName;
    size_t count;const Descriptor *d=Components(count);
    Json::Value &items=root["components"];items=Json::Value(Json::objectValue);
    for(size_t i=0;i<count;++i) {
        if(!Editable(static_cast<int>(i)))continue;
        const Properties &v=p.items[i];Json::Value &o=items[d[i].id];
        if(*p.parentName&&p.inherit[i])o["inherited"]=true;
        else if(*p.parentName&&!compact){
            const auto &fields=p.inheritFields[i];
            if(fields[0]||fields[1]||fields[2])
                for(unsigned bits:fields)o["inheritFields"].append(bits);
        }
        o["visible"]=v.visible;o["scale"]=v.scale;o["tint"]=v.tint;o["color"]=Color(v.mainColor);
        if(d[i].kind==Kind::Bar){if(v.barExtras)o["barExtras"]=v.barExtras;o["circular"]=v.circular;o["arc"]=Color(v.arc);}
        if(v.secondaryTint||v.secondaryColor[0]!=1||v.secondaryColor[1]!=1||v.secondaryColor[2]!=1||v.secondaryColor[3]!=1){o["secondaryTint"]=v.secondaryTint;o["secondaryColor"]=Color(v.secondaryColor);}
        o["background"]=v.background;o["border"]=v.border;o["backgroundColor"]=Color(v.backgroundColor);o["borderColor"]=Color(v.borderColor);
        if(v.hideWhen)o["hideWhen"]=v.hideWhen;
        if(v.style>=0)o["style"]=v.style;
        o["shadow"]=v.shadow;o["alignment"]=v.alignment;o["barFlags"]=v.barFlags;
        if(!std::strcmp(d[i].id,"compass")){
            const auto &c=v.compass;auto &j=o["compass"];
            j["radius"]=c.radius;j["zoom"]=c.zoom;j["ring"]=c.ring;j["needle"]=c.needle;j["markers"]=c.markers;
        }
        if(v.symbols.size||v.symbols.gap!=4||v.symbols.vertical||v.symbols.reverse){
            auto &j=o["symbols"];j["size"]=v.symbols.size;j["gap"]=v.symbols.gap;
            j["vertical"]=v.symbols.vertical;j["reverse"]=v.symbols.reverse;
        }
        if(v.rows||v.iconSize||v.newestFirst||v.plainIcons){
            auto &list=o["messages"];list["rows"]=v.rows;list["iconSize"]=v.iconSize;
            list["newestFirst"]=v.newestFirst;list["plainIcons"]=v.plainIcons;
        }
        o["feedTime"]=v.feedTime;o["feedStay"]=v.feedStay;o["feedFade"]=v.feedFade;
        if(v.gauge.mode){
            const GaugeStyle &g=v.gauge;
            Json::Value &j=o["gauge"];
            j["mode"]=g.mode;j["segments"]=g.segments;j["gap"]=g.gap;j["warning"]=g.warning;
            j["number"]=g.number;j["icon"]=g.icon;j["gradient"]=g.gradient;
        }
        if(v.stats.order[0]){
            const StatsStyle &s=v.stats;
            Json::Value &g=o["stats"];
            g["order"]=s.order;g["columns"]=s.columns;g["size"]=s.size;g["font"]=s.font;
            g["padding"]=s.padding;g["spacing"]=s.spacing;g["minimum"]=s.minimum;
            for(const auto &label:s.labels)g["labels"].append(label);
        }
        if(v.positioned) {
            Json::Value &pos=o["position"];const Placement &a=v.placement;
            if(a.legacyFrame)pos["legacyFrame"]=true;
            if(a.referenceWidth>0)pos["refWidth"]=a.referenceWidth;
            pos["x"]=a.offset.x;pos["y"]=a.offset.y;pos["w"]=a.offset.w;pos["h"]=a.offset.h;
            pos["self"]=static_cast<int>(a.self);pos["target"]=static_cast<int>(a.target);pos["contentSize"]=a.widthMode==WidthMode::Content;
            pos["stacked"]=a.stacked;pos["gap"]=a.gap;
            if(a.parent>=0)pos["parent"]=d[a.parent].id;else pos["parent"]=Json::Value();
        }
    }
    Json::StreamWriterBuilder writer;writer["indentation"]=compact?"":"  ";text=Json::writeString(writer,root);return text.size()<=262144;
}
static bool Float(const Json::Value &o,const char *name,float &v) {
    if(!o.isMember(name))return true;if(!o[name].isNumeric())return false;v=o[name].asFloat();return true;
}
static bool Int(const Json::Value &o,const char *name,int &v) {
    if(!o.isMember(name))return true;if(!o[name].isInt())return false;v=o[name].asInt();return true;
}
static bool Bool(const Json::Value &o,const char *name,bool &v) {
    if(!o.isMember(name))return true;if(!o[name].isBool())return false;v=o[name].asBool();return true;
}
static bool ReadColor(const Json::Value &o,const char *name,float *v) {
    if(!o.isMember(name))return true;const Json::Value &a=o[name];if(!a.isArray()||a.size()!=4)return false;
    for(unsigned i=0;i<4;++i){if(!a[i].isNumeric())return false;v[i]=a[i].asFloat();}return true;
}
bool DecodeProfile(const std::string &text,Profile &out,unsigned &generation,std::string &error,
                   const Profile *visibilityFallback,const Profile *presetBase) {
    generation=0;error.clear();if(text.empty()||text.size()>262144){error="Invalid HUD file size";return false;}
    Json::CharReaderBuilder b;b["rejectDupKeys"]=true;b["failIfExtra"]=true;b["allowSpecialFloats"]=false;b["stackLimit"]=64;b["collectComments"]=false;
    std::unique_ptr<Json::CharReader> reader(b.newCharReader());Json::Value root;
    if(!reader->parse(text.data(),text.data()+text.size(),&root,&error)||!root.isObject()){error="Invalid HUD JSON";return false;}
    if(!root["schema"].isInt()||root["schema"].asInt()!=1){error="Unsupported HUD schema; file preserved";return false;}
    if(!root["generation"].isUInt() || !(generation=root["generation"].asUInt()) || generation>2147483646u ||
       !root["layout"].isInt() || !root["name"].isString() || root["name"].asString().size()>=48 || root["name"].asString().find('\0')!=std::string::npos ||
       !root["components"].isObject() || root["components"].size()>MaxComponents){error="Invalid HUD metadata";return false;}
    Profile candidate=DefaultProfile(root["layout"].asInt());candidate.baseLayout=root["layout"].asInt();
    // Bundled variants specify only their differences from the packaged base.
    // A user profile remains a standalone snapshot when its parent is missing.
    if(presetBase)for(int i=0;i<MaxComponents;++i)candidate.items[i]=presetBase->items[i];
    // Older web exports are patches and may contain geometry only.
    if(visibilityFallback)for(int i=0;i<MaxComponents;++i)
        candidate.items[i].visible=visibilityFallback->items[i].visible;
    if(root.isMember("parentHUD")){
        if(!root["parentHUD"].isString()||!SafeProfileName(root["parentHUD"].asString())){error="Invalid parent HUD";return false;}
        std::string parent=root["parentHUD"].asString();
        std::memcpy(candidate.parentName,parent.c_str(),parent.size()+1);
    }
    const std::string name=root["name"].asString();std::memset(candidate.name,0,sizeof(candidate.name));std::memcpy(candidate.name,name.data(),name.size());
    for(const std::string &id:root["components"].getMemberNames()) {
        const int index=FindComponent(id.c_str());if(index<0)continue;const Json::Value &o=root["components"][id];if(!o.isObject() || id.size()>63 || id.find('\0')!=std::string::npos){error="Invalid HUD component";return false;}
        if(!Editable(index)){error="Fixed HUD component cannot be imported as editable";return false;}
        Properties &v=candidate.items[index];
        if(o.isMember("inheritFields")){
            const auto &fields=o["inheritFields"];
            if(!fields.isArray()||fields.size()!=3){error="Invalid inherited fields";return false;}
            for(unsigned k=0;k<3;++k){
                if(!fields[k].isUInt()){error="Invalid inherited fields";return false;}
                candidate.inheritFields[index][k]=fields[k].asUInt();
            }
        }
        bool ok=Bool(o,"inherited",candidate.inherit[index])&&Bool(o,"circular",v.circular)&&ReadColor(o,"arc",v.arc)&&Bool(o,"secondaryTint",v.secondaryTint)&&ReadColor(o,"secondaryColor",v.secondaryColor)&&Bool(o,"visible",v.visible)&&Float(o,"scale",v.scale)&&Bool(o,"tint",v.tint)&&ReadColor(o,"color",v.mainColor)&&
            Int(o,"background",v.background)&&Int(o,"border",v.border)&&ReadColor(o,"backgroundColor",v.backgroundColor)&&ReadColor(o,"borderColor",v.borderColor)&&
            Int(o,"hideWhen",v.hideWhen)&&Int(o,"style",v.style)&&Int(o,"shadow",v.shadow)&&Int(o,"alignment",v.alignment)&&Int(o,"barFlags",v.barFlags)&&Int(o,"barExtras",v.barExtras)&&Float(o,"feedTime",v.feedTime)&&Float(o,"feedStay",v.feedStay)&&Float(o,"feedFade",v.feedFade);
        if(o.isMember("compass")){
            const auto &j=o["compass"];auto &c=v.compass;
            ok=ok && id=="compass" && j.isObject() && Int(j,"radius",c.radius) && Int(j,"zoom",c.zoom)
               && Bool(j,"ring",c.ring) && Bool(j,"needle",c.needle) && Bool(j,"markers",c.markers);
        }
        if(o.isMember("symbols")){
            const auto &j=o["symbols"];
            ok=ok && j.isObject() && Int(j,"size",v.symbols.size) && Int(j,"gap",v.symbols.gap) &&
                Bool(j,"vertical",v.symbols.vertical) && Bool(j,"reverse",v.symbols.reverse);
        }
        if(o.isMember("messages")){
            const auto &list=o["messages"];
            ok=ok && list.isObject() && Int(list,"rows",v.rows) && Int(list,"iconSize",v.iconSize)
               && Bool(list,"newestFirst",v.newestFirst) && Bool(list,"plainIcons",v.plainIcons);
        }
        if(o.isMember("gauge")){
            const Json::Value &j=o["gauge"];
            GaugeStyle &g=v.gauge;
            ok=ok && j.isObject() && Int(j,"mode",g.mode) && g.mode && Int(j,"segments",g.segments) &&
                Int(j,"gap",g.gap) && Int(j,"warning",g.warning) && Int(j,"number",g.number) &&
                Int(j,"icon",g.icon) && Int(j,"gradient",g.gradient);
        }
        if(o.isMember("stats")){
            const Json::Value &g=o["stats"];
            StatsStyle &s=v.stats;
            auto read=[](const Json::Value &value,char *out,size_t cap){
                if(!value.isString())return false;
                const std::string text=value.asString();
                if(text.size()>=cap || text.find('\0')!=std::string::npos)return false;
                std::memcpy(out,text.c_str(),text.size()+1);
                return true;
            };
            ok=ok && g.isObject() && read(g["order"],s.order,sizeof(s.order)) && s.order[0] &&
                g["labels"].isArray() && g["labels"].size()==5 && Int(g,"columns",s.columns) &&
                Int(g,"size",s.size) && Int(g,"padding",s.padding) && Int(g,"spacing",s.spacing) &&
                Int(g,"minimum",s.minimum) && Int(g,"font",s.font);
            for(int j=0;j<5 && ok;++j)ok=read(g["labels"][j],s.labels[j],sizeof(s.labels[j]));
        }
        if(o.isMember("position")) {
            if(presetBase)v.placement=DefaultProperties().placement;
            const Json::Value &pos=o["position"];if(!pos.isObject()){error="Invalid HUD position object";return false;}v.positioned=true;int self=0,target=0;bool content=true;
            ok=ok&&pos.isObject()&&Float(pos,"x",v.placement.offset.x)&&Float(pos,"y",v.placement.offset.y)&&Float(pos,"w",v.placement.offset.w)&&Float(pos,"h",v.placement.offset.h)&&
                Int(pos,"self",self)&&Int(pos,"target",target)&&Float(pos,"refWidth",v.placement.referenceWidth)&&Bool(pos,"legacyFrame",v.placement.legacyFrame)&&Bool(pos,"contentSize",content)&&Bool(pos,"stacked",v.placement.stacked)&&Float(pos,"gap",v.placement.gap);
            v.placement.self=static_cast<Anchor>(self);v.placement.target=static_cast<Anchor>(target);v.placement.widthMode=content?WidthMode::Content:WidthMode::Fixed;
            if(pos.isMember("parent")&&!pos["parent"].isNull()) {
                if(!pos["parent"].isString())ok=false;else{const std::string parent=pos["parent"].asString();
                    if(parent.size()>63||parent.find('\0')!=std::string::npos)ok=false;
                    else{v.placement.parent=FindComponent(parent.c_str());if(v.placement.parent<0)ok=false;}}
            }
        }
        if(!ok){error="Invalid fields in HUD component "+id;return false;}
    }
    if(!ValidateProfile(candidate)){error="Invalid HUD bounds, colors or anchor dependencies";return false;}
    out=candidate;return true;
}
}
