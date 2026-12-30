#include <bgame/impl.h>
#include "hud_profile_store.h"
#include "hud_editor.h"
#include "hud_editor_model.h"
#include <cstring>
#include <cstdlib>
#include "jsoncpp/json/json.h"
#include <memory>
namespace XmodHud {
static std::string Root() {
    char profile[MAX_QPATH];trap_Cvar_VariableStringBuffer("cl_profile",profile,sizeof(profile));
    bool safe=*profile!=0;for(const char *p=profile;*p;++p)if(!((*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')||(*p>='0'&&*p<='9')||*p=='_'||*p=='-'))safe=false;
    return std::string("profiles/")+(safe?profile:"default")+"/huds/";
}
class NativeFiles:public ProfileFiles {
public:
    bool Read(const std::string &path,std::string &text,bool &exists)override{
        fileHandle_t file=0;int len=trap_FS_FOpenFile(path.c_str(),&file,FS_READ);exists=file!=0;
        if(!file)return false;if(len<=0||len>262144){trap_FS_FCloseFile(file);return false;}
        text.resize(len);trap_FS_Read(&text[0],len,file);trap_FS_FCloseFile(file);return true;
    }
    bool Write(const std::string &path,const std::string &text)override{
        fileHandle_t file=0;trap_FS_FOpenFile(path.c_str(),&file,FS_WRITE);if(!file)return false;
        trap_FS_Write(text.data(),static_cast<int>(text.size()),file);trap_FS_FCloseFile(file);return true;
    }
    bool Erase(const std::string &path)override{return trap_FS_Delete(path.c_str())!=0;}
    std::vector<std::string> List(const std::string &directory)override{
        char list[8192]={};int count=trap_FS_GetFileList(directory.c_str(),".dat",list,sizeof(list));
        std::vector<std::string> result;const char *p=list;const char *end=list+sizeof(list);
        for(int i=0;i<count && p<end && *p;++i){const char *z=static_cast<const char *>(std::memchr(p,0,end-p));if(!z)break;result.emplace_back(p,z);p=z+1;}
        return result;
    }
};
static NativeFiles native;
// Non-archived engine cvars survive CGame/renderer reloads, but never become
// disk profiles or network userinfo. Reuse the verified two-bank store.
static vmCvar_t casterSelector;
static bool caster=false;
static vmCvar_t &Selector(){return caster?casterSelector:cg_althud;}
static const char *SelectorName(){return caster?"cg_shoutcasterHud":"cg_althud";}
static const char *SessionSelector(){return caster?"cg_hudCasterSessionSelector":"cg_hudSessionSelector";}
class SessionFiles:public ProfileFiles {
    std::string Key(const std::string &path){std::string key=caster?"cg_hudCasterSession_":"cg_hudSession_";for(char c:path)key+=((c>='a'&&c<='z')||(c>='0'&&c<='9'))?c:'_';return key;}
public:
    bool Read(const std::string &path,std::string &text,bool &exists)override{
        const std::string key=Key(path);char number[32];trap_Cvar_VariableStringBuffer((key+"_count").c_str(),number,sizeof(number));
        exists=*number && std::strcmp(number,"0");if(!exists)return false;
        char *end=nullptr;const long count=std::strtol(number,&end,10);if(*end||count<1||count>80)return false;
        text.clear();for(long i=0;i<count;++i){char part[1024];trap_Cvar_VariableStringBuffer(va("%s_%ld",key.c_str(),i),part,sizeof(part));
            const size_t size=std::strlen(part);if(!size||size>900)return false;text+=part;}
        return true;
    }
    bool Write(const std::string &path,const std::string &text)override{
        if(text.empty()||text.size()>72000)return false;const std::string key=Key(path);const size_t count=(text.size()+899)/900;
        trap_Cvar_Register(nullptr,(key+"_count").c_str(),"0",CVAR_TEMP);trap_Cvar_Set((key+"_count").c_str(),"0");
        for(size_t i=0;i<count;++i){const std::string name=va("%s_%d",key.c_str(),static_cast<int>(i));trap_Cvar_Register(nullptr,name.c_str(),"",CVAR_TEMP);trap_Cvar_Set(name.c_str(),text.substr(i*900,900).c_str());}
        trap_Cvar_Set((key+"_count").c_str(),va("%d",static_cast<int>(count)));return true;
    }
    bool Erase(const std::string &path)override{trap_Cvar_Set((Key(path)+"_count").c_str(),"0");return true;}
    std::vector<std::string> List(const std::string &)override{return {};}
};
static SessionFiles session;
// cg_altHUD is the user's selector. Renderers still read the numeric base
// through the vmCvar mirror, never atoi("custom_name").
static int selectorRevision=-1;
static void SelectLayout(const char *selector,int layout) {
    trap_Cvar_Set(SelectorName(),selector);
    trap_Cvar_Update(&Selector());
    cg_althud.integer=layout;
    selectorRevision=Selector().modificationCount;
}
void ActivateProfile(const Profile &p) {
    ClearSession();
    SelectLayout(p.name,p.baseLayout);
    SetActiveProfile(p);
}

void ClearSession(){
    for(const char *path:{"session.a.dat","session.b.dat","profiles-index-a.dat","profiles-index-b.dat"})session.Erase(path);
}
static void RememberSelector(){
    trap_Cvar_Register(nullptr,SessionSelector(),"",CVAR_TEMP);
    trap_Cvar_Set(SessionSelector(),Selector().string);
}
bool KeepSession(std::string &error){
    const Profile &candidate=ActiveProfile();
    if(BuiltinProfile(candidate.name)){error="Clone the built-in HUD first";return false;}
    ProfileStore store(session,"",true);
    if(!store.Save("session",candidate,error))return false;
    RememberSelector();
    return true;
}
static bool RestoreSession(){
    char saved[64];
    trap_Cvar_VariableStringBuffer(SessionSelector(),saved,sizeof(saved));
    if(!*saved||Q_stricmp(Selector().string,saved))return false;
    Profile p;std::string error;ProfileStore store(session,"");
    if(!store.Load("session",p,error)||BuiltinProfile(p.name)||!Q_stricmp(p.name,"Default"))return false;
    SelectLayout(saved,p.baseLayout);
    SetActiveProfile(p);return true;
}
static bool DecodeLegacy(const std::string &bytes,const char *name,int index,Profile &profile,
                         std::string &error,bool factory);
static const char *const presetLabels[]={"Classic HUD","Xmod HUD","Alternate Hud 2","Alternate Hud 3","Competitor Hud","Shoutcaster","ETmain","Alternate Hud 1",
                                         "Xmod Jay1","Apex","Relay"};
const Profile &BasePreset(int layout){
    // Keep the numeric selectors and their clone lineage. These are root
    // layouts, not user profiles inheriting from their own numeric IDs.
    static Profile cache[2];
    const int index=layout?1:0;
    Profile &profile=cache[index];
    if(!profile.name[0]){
        const char *path=index?"ui/huds/Xmod.hud":"ui/huds/Classic.hud";
        std::string bytes,error;
        bool exists=false;
        unsigned generation=0;
        if(!native.Read(path,bytes,exists)||!DecodeProfile(bytes,profile,generation,error)||
           Q_stricmp(profile.name,BuiltinName(index))||profile.parentName[0]||profile.baseLayout!=index){
            CG_Printf("[skipnotify]^3Missing or invalid HUD %s. Using built-in geometry.\n",path);
            profile=DefaultProfile(index);
        }
    }
    return profile;
}
static bool Preset(int index,Profile &profile,std::string &error){
    if(index<0||!BuiltinName(index))return false;
    if(index<2){profile=BasePreset(index);return true;}
    if(index>=8){
        static Profile variants[3];
        const int i=index-8;
        if(i>=int(sizeof(variants)/sizeof(variants[0])))return false;
        if(!variants[i].name[0]){
            const std::string path=std::string("ui/huds/")+BuiltinName(index)+".hud";
            Profile base,decoded;
            std::string bytes;
            bool exists=false;
            unsigned generation=0;
            if(!Preset(2,base,error))return false;
            if(!native.Read(path,bytes,exists)||!DecodeProfile(bytes,decoded,generation,error,nullptr,&base)||
               Q_stricmp(decoded.name,BuiltinName(index))||Q_stricmp(decoded.parentName,base.name)||
               decoded.baseLayout!=base.baseLayout){
                error="Invalid bundled HUD "+path+" "+error;
                return false;
            }
            variants[i]=decoded;
        }
        profile=variants[i];
        error.clear();return true;
    }
    // Existing Xmod 0 and 1 retain their original semantics. The normalized
    // Legacy collection starts with ETmain and Alternate Hud 1 in file order.
    static Profile cache[6];
    const int slot=index>=6?index-6:index;
    if(slot<0||slot>=6)return false;
    if(!cache[slot].name[0]){
        std::string data;bool exists;
        error="Missing or invalid ui/xmod_profiles.hud";
        if(!native.Read("ui/xmod_profiles.hud",data,exists)||
           !DecodeLegacy(data,BuiltinName(index),slot,cache[slot],error,true))return false;
    }
    profile=cache[slot];
    // Expose the normalized collection's lineage to the native editor.
    if(slot)Q_strncpyz(profile.parentName,BuiltinName(slot==1||slot==5?6:7),sizeof(profile.parentName));
    error.clear();return true;
}
// Shared by the editor and disk loader. Schema 1 uses words 0-1 for
// scalar properties (in this fixed order) and word 2 for placement.
// Capture compares against the old parent. Replay uses that recorded
// comparison even if the parent has since been edited and saved again.
static void TransferFields(Properties &v,const Properties &old,const Properties &next,
                           unsigned (&mask)[3],bool capture){
    if(capture)mask[0]=mask[1]=mask[2]=0;
    unsigned index=0;
    auto field=[&](bool same){
        const unsigned bit=1u<<(index%32);
        auto &word=mask[index/32];
        ++index;
        if(capture&&same)word|=bit;
        return (word&bit)!=0;
    };
    auto inherit=[&](auto &value,const auto &previous,const auto &replacement){
        if(field(value==previous))value=replacement;
    };
    auto &p=v.placement;
    const auto &a=old.placement,&b=next.placement;
    if(capture){
        Properties tmp=v;
        tmp.placement=a;tmp.positioned=old.positioned;
        if(SameProperties(tmp,v))mask[2]=1;
        else if(v.positioned&&old.positioned&&p.parent==a.parent&&p.self==a.self&&p.target==a.target){
            mask[2]=2u | (p.offset.x==a.offset.x&&p.legacyFrame==a.legacyFrame&&p.referenceWidth==a.referenceWidth?4u:0u) | (p.offset.y==a.offset.y?8u:0u)
                | (p.offset.w==a.offset.w?16u:0u) | (p.offset.h==a.offset.h?32u:0u)
                | (p.widthMode==a.widthMode?64u:0u) | (p.stacked==a.stacked?128u:0u)
                | (p.gap==a.gap?256u:0u);
        }
    }
    const unsigned position=mask[2];
    if(position&1){p=b;v.positioned=next.positioned;}
    else if((position&2)&&next.positioned&&v.positioned){
        p.parent=b.parent;p.self=b.self;p.target=b.target;
        if(position&4){p.offset.x=b.offset.x;p.legacyFrame=b.legacyFrame;p.referenceWidth=b.referenceWidth;}
        if(position&8)p.offset.y=b.offset.y;
        if(position&16)p.offset.w=b.offset.w;
        if(position&32)p.offset.h=b.offset.h;
        if(position&64)p.widthMode=b.widthMode;
        if(position&128)p.stacked=b.stacked;
        if(position&256)p.gap=b.gap;
    }
    for(int i=0;i<4;i++){
        inherit(v.arc[i],old.arc[i],next.arc[i]);
        inherit(v.mainColor[i],old.mainColor[i],next.mainColor[i]);
        inherit(v.secondaryColor[i],old.secondaryColor[i],next.secondaryColor[i]);
        inherit(v.backgroundColor[i],old.backgroundColor[i],next.backgroundColor[i]);
        inherit(v.borderColor[i],old.borderColor[i],next.borderColor[i]);
    }
    if(field(!std::memcmp(&v.stats,&old.stats,sizeof(v.stats))))v.stats=next.stats;
    inherit(v.visible,old.visible,next.visible);
    inherit(v.scale,old.scale,next.scale);
    inherit(v.tint,old.tint,next.tint);
    inherit(v.secondaryTint,old.secondaryTint,next.secondaryTint);
    inherit(v.hideWhen,old.hideWhen,next.hideWhen);
    inherit(v.style,old.style,next.style);
    inherit(v.background,old.background,next.background);
    inherit(v.border,old.border,next.border);
    inherit(v.shadow,old.shadow,next.shadow);
    inherit(v.alignment,old.alignment,next.alignment);
    inherit(v.barFlags,old.barFlags,next.barFlags);
    inherit(v.barExtras,old.barExtras,next.barExtras);
    inherit(v.circular,old.circular,next.circular);
    inherit(v.feedTime,old.feedTime,next.feedTime);
    inherit(v.feedStay,old.feedStay,next.feedStay);
    inherit(v.feedFade,old.feedFade,next.feedFade);
    inherit(v.rows,old.rows,next.rows);
    inherit(v.iconSize,old.iconSize,next.iconSize);
    inherit(v.newestFirst,old.newestFirst,next.newestFirst);
    inherit(v.plainIcons,old.plainIcons,next.plainIcons);
    inherit(v.compass.radius,old.compass.radius,next.compass.radius);
    inherit(v.compass.zoom,old.compass.zoom,next.compass.zoom);
    inherit(v.compass.ring,old.compass.ring,next.compass.ring);
    inherit(v.compass.needle,old.compass.needle,next.compass.needle);
    inherit(v.compass.markers,old.compass.markers,next.compass.markers);
    inherit(v.symbols.size,old.symbols.size,next.symbols.size);
    inherit(v.symbols.gap,old.symbols.gap,next.symbols.gap);
    inherit(v.symbols.vertical,old.symbols.vertical,next.symbols.vertical);
    inherit(v.symbols.reverse,old.symbols.reverse,next.symbols.reverse);
    inherit(v.gauge.mode,old.gauge.mode,next.gauge.mode);
    inherit(v.gauge.segments,old.gauge.segments,next.gauge.segments);
    inherit(v.gauge.gap,old.gauge.gap,next.gauge.gap);
    inherit(v.gauge.warning,old.gauge.warning,next.gauge.warning);
    inherit(v.gauge.number,old.gauge.number,next.gauge.number);
    inherit(v.gauge.icon,old.gauge.icon,next.gauge.icon);
    inherit(v.gauge.gradient,old.gauge.gradient,next.gauge.gradient);
}
void ReparentComponent(Properties &v,const Properties &old,const Properties &next){
    unsigned mask[3]={};
    TransferFields(v,old,next,mask,true);
}
// Resolve a bounded chain outside the frame loop. Each generation contains
// a full snapshot, so an unavailable parent cannot erase a saved layout.
bool ParentLayout(const char *parent,const char *child,Profile &out,std::string &error){
    ProfileStore store(native,Root());
    std::vector<Profile> chain;
    std::string name(parent);
    while(!name.empty()){
        if(chain.size()>=8||!Q_stricmp(child,name.c_str())){error="HUD parent cycle or depth limit";return false;}
        for(const auto &prior:chain)if(!Q_stricmp(prior.name,name.c_str())){error="HUD parent cycle";return false;}
        Profile node;
        if(BuiltinProfile(name.c_str())){if(!Preset(BuiltinIndex(name.c_str()),node,error))return false;}
        else if(!store.Load(name.c_str(),node,error))return false;
        chain.push_back(node);
        name=node.parentName;
    }
    if(chain.empty())return false;
    Profile resolved=chain.back();
    for(int j=static_cast<int>(chain.size())-2;j>=0;--j){
        Profile &node=chain[j];
        for(int i=0;i<MaxComponents;i++){
            if(node.inherit[i])node.items[i]=resolved.items[i];
            else TransferFields(node.items[i],resolved.items[i],resolved.items[i],node.inheritFields[i],false);
        }
        if(!ValidateProfile(node)){error="Invalid inherited anchors";return false;}
        resolved=node;
    }
    out=resolved;return true;
}
bool LoadProfile(const char *name,Profile &out,std::string &error){
    if(!name||!*name){error="Missing HUD name";return false;}
    if(ParentLayout(name,"",out,error))return true;
    ProfileStore store(native,Root());
    if(!store.Load(name,out,error)){
        // Name lookup takes priority over Legacy slot aliases.
        for(int i=0;BuiltinName(i);++i){
            if(!Q_stricmp(name,presetLabels[i])||std::to_string(i)==name){
                return Preset(i,out,error);
            }
        }
        if(!Q_stricmp(name,"Competitor"))return Preset(4,out,error);
        return false;
    }
    CG_Printf("[skipnotify]HUD parent unavailable. Using saved snapshot.\n");
    error.clear();return true;
}
static bool Occupied(const char *name) {
    for(const auto &n:EditorProfiles())if(!Q_stricmp(n.c_str(),name))return true;
    return false;
}
static bool SaveCandidate(Profile &candidate,std::string &error) {
    if(!SafeProfileName(candidate.name)||BuiltinProfile(candidate.name)){
        error="Invalid or protected HUD name";return false;
    }
    if(*candidate.parentName){
        Profile parent;
        if(!ParentLayout(candidate.parentName,candidate.name,parent,error))return false;
        for(int i=0;i<MaxComponents;i++){
            auto &item=candidate.items[i];
            const auto &base=parent.items[i];
            candidate.inherit[i]=SameProperties(item,base);
            if(!candidate.inherit[i])TransferFields(item,base,base,candidate.inheritFields[i],true);
        }
    }
    ProfileStore store(native,Root());
    return store.Save(candidate.name,candidate,error);
}
bool SaveProfile(const char *name,std::string &error){
    if(!name||!SafeProfileName(name)||BuiltinProfile(name)){error="Invalid or protected HUD name";return false;}
    Profile candidate=ActiveProfile();
    if(BuiltinProfile(candidate.name)){error="Clone the built-in HUD first";return false;}
    if(Q_stricmp(name,candidate.name)&&Occupied(name)){error="HUD name already in use";return false;}
    Q_strncpyz(candidate.name,name,sizeof(candidate.name));
    if(!SaveCandidate(candidate,error))return false;
    ActivateProfile(candidate);return true;
}
bool CloneProfile(const Profile &source,const char *target,std::string &error){
    const auto names=EditorProfiles();
    Profile copy=source;
    for(int n=1;n<=34;n++){
        const std::string suffix=n==1?"_copy":std::string("_copy")+std::to_string(n);
        const std::string name=target&&*target?target:std::string(source.name).substr(0,32-suffix.size())+suffix;
        if(!SafeProfileName(name)||BuiltinProfile(name.c_str())){error="Invalid or protected HUD name";return false;}
        bool exists=!Q_stricmp(name.c_str(),source.name);
        for(const auto &item:names)if(!Q_stricmp(name.c_str(),item.c_str()))exists=true;
        if(exists){
            if(target&&*target){error="HUD name already in use";return false;}
            continue;
        }
        Q_strncpyz(copy.name,name.c_str(),sizeof(copy.name));
        // Imports may still exist only in the current session.
        if(Occupied(source.name))Q_strncpyz(copy.parentName,source.name,sizeof(copy.parentName));
        if(!SaveCandidate(copy,error))return false;
        ActivateProfile(copy);return true;
    }
    error="No free HUD name";return false;
}
// Save each child before removing its source. If storage fails, keep the
// source and any verified replacement so every child has a usable parent.
static bool RemoveSource(const Profile &source,const char *replacement,std::string &error){
    ProfileStore store(native,Root());
    std::vector<Profile> children;
    for(const auto &name:store.Names()){
        if(BuiltinProfile(name.c_str())||!Q_stricmp(name.c_str(),source.name))continue;
        Profile child;
        if(!store.Load(name.c_str(),child,error))return false;
        if(Q_stricmp(child.parentName,source.name))continue;
        if(!LoadProfile(name.c_str(),child,error))return false;
        Q_strncpyz(child.parentName,replacement,sizeof(child.parentName));
        if(!*replacement)for(auto &slot:child.inherit)slot=false;
        children.push_back(child);
    }
    for(auto &child:children)if(!SaveCandidate(child,error))return false;
    return store.Erase(source.name,error);
}
bool RenameProfile(const Profile &source,const char *name,std::string &error){
    if(BuiltinProfile(source.name)||!name||!SafeProfileName(name)||Occupied(name)){
        error="Protected HUD or name already in use";return false;
    }
    Profile renamed=source;
    Q_strncpyz(renamed.name,name,sizeof(renamed.name));
    if(!SaveCandidate(renamed,error))return false;
    if(!RemoveSource(source,name,error))return false;
    ActivateProfile(renamed);return true;
}
bool DeleteProfile(const char *name,std::string &error){
    if(BuiltinProfile(name)){error="Built-in HUDs cannot be deleted";return false;}
    Profile source;
    if(!LoadProfile(name,source,error))return false;
    if(BuiltinProfile(source.name)){error="Built-in HUDs cannot be deleted";return false;}
    if(!RemoveSource(source,source.parentName,error))return false;
    if(!Q_stricmp(ActiveProfile().name,source.name))ActivateProfile(BasePreset(0));
    else if(!Q_stricmp(ActiveProfile().parentName,name)){
        Profile refreshed;
        if(LoadProfile(ActiveProfile().name,refreshed,error))ActivateProfile(refreshed);
    }
    return true;
}
static void ReadSelector(bool startup) {
    std::string name=Selector().string;
    if(startup&&name.empty())name="Xmod_jay1";
    if(name.size()>4&&!Q_stricmp(name.c_str()+name.size()-4,".dat"))name.resize(name.size()-4);
    if(RestoreSession())return;
    Profile loaded;std::string error;
    if(LoadProfile(name.c_str(),loaded,error)){
        if(startup && name==Selector().string && (name=="0"||name=="1")){
            // InitVisibility already restored explicit archived switches.
            // Apply the bundled geometry without resetting those switches.
            const Profile &current=ActiveProfile();
            size_t count;
            const Descriptor *components=Components(count);
            for(size_t i=0;i<count;++i)
                if(*components[i].cvar)loaded.items[i].visible=current.items[i].visible;
        }
        ActivateProfile(loaded);
    }
    else if(ImportLegacy(name.c_str(),0,loaded,error)){
        ActivateProfile(loaded);
    }
    else {
        CG_Printf("[skipnotify]^3HUD: %s. Using HUD 0.\n",error.c_str());
        ActivateProfile(BasePreset(0));
    }
}
void StartupProfile() {
    caster=false;
    trap_Cvar_Register(&casterSelector,"cg_shoutcasterHud","Shoutcaster",CVAR_ARCHIVE);
    selectorRevision=cg_althud.modificationCount;
    char previous[64];trap_Cvar_VariableStringBuffer("cg_hudProfile",previous,sizeof(previous));
    // Migrate the former separate profile name once. Never override a later
    // explicit selection of HUD 0 or 1 with a stale archived profile name.
    if(*previous){
        if(BuiltinIndex(cg_althud.string)==0||BuiltinIndex(cg_althud.string)==1||
           !Q_stricmp(cg_althud.string,"Xmod_jay1"))SelectLayout(previous,cg_althud.integer);
        trap_Cvar_Set("cg_hudProfile","");
    }
    ReadSelector(true);
}
void UpdateHudSelector(){
    if(selectorRevision<0)return;
    trap_Cvar_Update(&casterSelector);
    const bool ready=cg.snap&&cg.clientNum>=0&&cg.clientNum<MAX_CLIENTS&&cgs.clientinfo[cg.clientNum].infoValid;
    if(ready&&!EditorActive()){
        const auto &viewer=cgs.clientinfo[cg.clientNum];
        // Xmod can retain caster privileges while playing. Only switch in spectator mode.
        const bool next=viewer.shoutcaster&&viewer.team==TEAM_SPECTATOR;
        if(next!=caster){
            caster=next;
            ReadSelector(false);
            return;
        }
    }
    const auto &active=ActiveProfile();
    // The engine refreshes the numeric mirror from the player cvar. Both
    // named profiles and the independent caster HUD use the resolved base.
    cg_althud.integer=active.baseLayout;
    if(Selector().modificationCount==selectorRevision)return;
    if(EditorActive()){
        SelectLayout(active.name,active.baseLayout);
        CG_Printf("[skipnotify]Use the profile menu while editing a HUD.\n");return;
    }
    ReadSelector(false);
}
std::vector<std::string> EditorProfiles(){
    ProfileStore store(native,Root());
    std::vector<std::string> result;
    for(int i=0;BuiltinName(i);++i)result.emplace_back(BuiltinName(i));
    for(const auto &name:store.Names())if(!BuiltinProfile(name.c_str()))result.push_back(name);
    return result;
}

// Exchange files are separate from both the rotating Xmod store and Legacy's live collection.
static std::string ExchangePath(const char *name){return Root()+"legacy_"+name+".dat";}
static std::string HexColor(const float *v){
    char text[9];for(int i=0;i<4;i++)Com_sprintf(text+2*i,3,"%02x",int(v[i]*255+.5f));
    return text;
}
bool LegacyColorToken(const char *token,float *out){
    static const struct {const char *name;const float *rgb;} palette[]={
        {"red",colorRed},{"green",colorGreen},{"blue",colorBlue},{"yellow",colorYellow},
        {"magenta",colorMagenta},{"cyan",colorCyan},{"orange",colorOrange},
        {"mdred",colorMdRed},{"mdgreen",colorMdGreen},{"dkgreen",colorDkGreen},
        {"mdcyan",colorMdCyan},{"mdyellow",colorMdYellow},{"mdorange",colorMdOrange},
        {"mdblue",colorMdBlue},{"ltgrey",colorLtGrey},{"mdgrey",colorMdGrey},
        {"dkgrey",colorDkGrey},{"white",colorWhite},{"black",colorBlack}
    };
    out[3]=1;
    for(const auto &named:palette)if(!Q_stricmp(token,named.name)){
        for(int j=0;j<3;++j)out[j]=named.rgb[j];
        return true;
    }
    const char *hex=token;
    if(*hex=='#')++hex;
    else if(!Q_stricmpn(hex,"0x",2))hex+=2;
    const size_t length=std::strlen(hex);
    if((length==6||length==8)&&std::strspn(hex,"0123456789ABCDEFabcdef")==length){
        for(size_t j=0;j<length/2;++j){
            const char channel[]={hex[2*j],hex[2*j+1],0};
            out[j]=float(std::strtol(channel,nullptr,16))/255.f;
        }
        return true;
    }
    return false;
}
static bool ParseLegacyColor(const Json::Value &value,float *out){
    if(value.isArray()||value.isObject()){
        // Legacy's JSON channels use integral byte values (even 1) and
        // normalized fractions. Missing alpha is fully opaque.
        static const char *const channels[]={"r","g","b","a"};
        for(unsigned j=0;j<4;++j){
            const auto &channel=value.isArray()?value[j]:value[channels[j]];
            out[j]=j==3?1.f:0.f;
            if(!channel.isNumeric())continue;
            const double n=channel.asDouble();
            if(n<=0)out[j]=0;
            else if(n>=255)out[j]=1;
            else if(n==int(n))out[j]=float(n)/255.f;
            else if(n<1)out[j]=float(n);
        }
        return true;
    }
    if(!value.isString())return false;
    const char *s=value.asCString();
    if(LegacyColorToken(s,out))return true;
    bool integral=true,bytes=false;
    int count=0;
    while(count<4){
        char *end=nullptr;
        const double n=std::strtod(s,&end);
        if(end==s)break;
        if(!(n>=0&&n<=255))return false;
        integral=integral&&n==int(n);bytes=bytes||n>1;
        out[count++]=float(n);s=end;
    }
    if(count<3||s[std::strspn(s," \t\r\n")])return false;
    for(int j=0;j<count;++j)out[j]=integral&&bytes?out[j]/255.f:Com_Clamp(0,1,out[j]);
    return true;
}
static const char *ExportName(int i,int version){
    const char *key=LegacyName(i);
    return key&&version==9&&!strcmp(key,"popupmessages")?"popupmessages1":key;
}
static Rect LegacyFrameSize(const Properties &v){
    Rect r=v.placement.offset;
    r.w*=v.scale;r.h*=v.scale;
    return r;
}
bool ExportLegacy(const char *name,std::string &error,int version){
    if(version!=8&&version!=9){error="Supported export versions are 8 and 9";return false;}
    if(!SafeProfileName(name)){error="Use a safe exchange name";return false;}
    Json::Value root,hud;root["version"]=version;hud["name"]=name;hud["parent"]="ETmain";
    const Profile &p=ActiveProfile();size_t count;const Descriptor *d=Components(count);
    for(int i=0;i<int(count);i++){
        const char *key=ExportName(i,version);if(!key)continue;
        const Properties &v=p.items[i];Json::Value &x=hud["components"][key];
        x["visible"]=v.visible;
        if(!strcmp(d[i].id,"chat")&&v.plainIcons)x["style"]=1;
        else if(v.style>=0)x["style"]=v.style;
        if(v.positioned){
            const Placement a=ProfilePlacement(p,i);
            Rect r=a.offset;
            if(a.parent>=0&&(!LegacyName(a.parent)||a.stacked)){
                if(!ProfileRect(i,r)){error="Unresolved anchor";return false;}
                x["anchor"]=0;x["parent"]["anchor"]=0;x["parent"]["component"]=Json::Value();
            }else{
                x["anchor"]=int(a.self);x["parent"]["anchor"]=int(a.target);
                if(a.parent>=0)x["parent"]["component"]=ExportName(a.parent,version);
                else x["parent"]["component"]=Json::Value();
                r.w*=v.scale;r.h*=v.scale;
            }
            if(!a.NormalizedX() || a.stacked || (a.parent>=0&&!LegacyName(a.parent))){
                const float width=CurrentViewport().width;
                if(width>0)r.x*=640.f/width;
            }
            x["rect"]["x"]=r.x;x["rect"]["y"]=r.y;x["rect"]["w"]=r.w;x["rect"]["h"]=r.h;
            x["autoAdjust"]=a.widthMode==WidthMode::Content?1:0;
        }
        x["scale"]=v.scale*100;
        if(v.tint)x["mainColor"]=HexColor(v.mainColor);
        if(v.secondaryTint)x["secondaryColor"]=HexColor(v.secondaryColor);
        if(v.background>=0){x["showBackGround"]=v.background!=0;x["backgroundColor"]=HexColor(v.backgroundColor);}
        if(v.border>=0){x["showBorder"]=v.border!=0;x["borderColor"]=HexColor(v.borderColor);}
        if(v.shadow>=0)x["textStyle"]=v.shadow==1?3:v.shadow==2?1:v.shadow==3?2:v.shadow;
        x["textAlign"]=v.alignment;
        if(d[i].kind==Kind::Bar&&(v.barExtras||v.barFlags>=0||v.circular)){
            // Legacy uses bit 7 for gradients and bit 8 for borders.
            int flags=v.barFlags<0?0:v.barFlags;
            x["barStyle"]=v.barExtras|(flags&127)|((flags&256)>>1)|(v.circular?8192:0);
            if(v.circular||v.placement.legacyFrame){
                Rect frame=LegacyFrameSize(v);
                if(!v.positioned&&!ProfileRect(i,frame))InitialRect(i,frame);
                x["circleDensityPoint"]=LegacyCircleDensity(frame,v.arc[3],v.arc[0]);x["circleStartAngle"]=v.arc[1];
                x["circleEndAngle"]=v.arc[2];x["circleThickness"]=v.arc[3];
            }
        }
        if(v.feedTime)x["feedTime"]=v.feedTime*1000.f;
        if(v.feedStay)x["feedStayTime"]=v.feedStay*1000.f;
        if(v.feedFade)x["feedFadeTime"]=v.feedFade*1000.f;
    }
    root["huds"].append(hud);
    Json::StreamWriterBuilder writer;writer["indentation"]="  ";
    std::string bytes=Json::writeString(writer,root),check;bool exists=false;
    const std::string path=ExchangePath(name);
    native.Read(path,check,exists);
    if(exists){error="Exchange file exists. Choose a new name.";return false;}
    // Report lossy mappings before writing the exchange. Native profiles remain intact.
    const Profile defaults=DefaultProfile(p.baseLayout);
    for(int i=0;i<int(count);++i){
        const Properties &v=p.items[i];
        if(!Editable(i))continue;
        const auto &c=v.compass;
        if(c.radius!=83||c.zoom!=100||!c.ring||!c.needle||!c.markers)
            CG_Printf("[skipnotify]^3Legacy export: compass loses custom display settings.\n");
        if(v.hideWhen)CG_Printf("[skipnotify]^3Legacy export: %s loses state filters.\n",d[i].id);
        if(v.symbols.size || v.symbols.vertical || v.symbols.reverse || v.symbols.gap!=4)
            CG_Printf("[skipnotify]^3Legacy export: %s loses custom symbol settings.\n",d[i].id);
        if(!ExportName(i,version)){
            if(v.positioned || v.visible!=defaults.items[i].visible || v.style>=0 || v.scale!=1 ||
               v.tint || v.secondaryTint || v.background>=0 || v.border>=0 || v.shadow>=0 ||
               v.alignment || v.barFlags>=0 || v.circular || v.stats.order[0] || v.gauge.mode ||
               v.feedTime || v.feedStay || v.feedFade || v.rows || v.iconSize || v.newestFirst || v.plainIcons)
                CG_Printf("[skipnotify]^3Legacy export: %s has no equivalent and will be omitted.\n",d[i].id);
            continue;
        }
        if(v.rows || v.iconSize || v.newestFirst || v.plainIcons)
            CG_Printf("[skipnotify]^3Legacy export: %s loses custom message layout.\n",d[i].id);
        if(v.stats.order[0] || v.gauge.mode)
            CG_Printf("[skipnotify]^3Legacy export: %s loses custom %s settings.\n",d[i].id,
                      v.gauge.mode?"gauge":"statistics grid");
        if(v.positioned && v.placement.parent>=0 && (v.placement.stacked || !LegacyName(v.placement.parent)))
            CG_Printf("[skipnotify]^3Legacy export: %s uses a fixed position instead of its dynamic anchor.\n",d[i].id);
    }
    if(!native.Write(path,bytes)||!native.Read(path,check,exists)||bytes!=check){error="Exchange write failed";return false;}
    return true;
}
// Normalize the merged legacy layout once. Do not shift inherited bits twice.
static void UpgradeStyle(Json::Value &component, const char *id, int version, bool bar) {
    if(version>=8 || !component["style"].isInt())return;
    int style=component["style"].asInt();
    if(style<0)return;
    const bool cross=!strcmp(id,"crosshair_bar");
    if(version==7){
        if(cross)component["style"]=(style&~12)|((style&8)>>1);
        return;
    }
    if(version<=4){
        if(!strcmp(id,"weapon_icon"))component["style"]=style&~2;
        if(!strcmp(id,"killfeed")||!strcmp(id,"popup_2")||!strcmp(id,"popup_3"))
            component["style"]=(style&31)|((style&992)<<1);
    }
    if(!bar || component.isMember("barStyle") || !strcmp(id,"clip_bar"))return;
    int common=style, specific=0;
    if(!strcmp(id,"health_bar")){
        if(version<=3)style|=(style&4096)?8192:4096;
        if(version<=5)style=(style&~8192)|((style&8192)<<1);
        common=style;
        // 2.86.2 retains the old value unless the dynamic-color bit is set.
        specific=(style&16384)?1:style;
    }else if(cross){
        if(version<=5)style=(style&~32768)|((style&32768)<<2);
        common=style>>3;
        specific=(style&3)|((style>>15)&4);
    }else if(!strcmp(id,"weapon_stability")){
        common=style>>1;
        specific=style&1;
    }
    component["barStyle"]=common&16383;
    component["style"]=specific;
}
bool ImportLegacy(const char *name,int index,Profile &profile,std::string &error){
    error="Invalid Legacy exchange file or HUD index";
    if(!SafeProfileName(name)||BuiltinProfile(name)||index<0)return false;
    if(Occupied(name)){error="HUD name already in use. Choose a different import name.";return false;}
    std::string bytes;bool exists=false;
    if(!native.Read(ExchangePath(name),bytes,exists)){
        if(exists)return false;
        const std::string file=std::string(name)+".dat";
        if(!native.Read(Root()+file,bytes,exists)&&(exists||!native.Read(file,bytes,exists)))return false;
    }
    return DecodeLegacy(bytes,name,index,profile,error,false);
}
static bool DecodeLegacy(const std::string &bytes,const char *name,int index,Profile &profile,
                         std::string &error,bool factory){
    std::string why;
    const int layout=factory?(index==0||index==5?0:1):cg_althud.integer;
    Json::CharReaderBuilder b;b["rejectDupKeys"]=true;b["failIfExtra"]=true;b["stackLimit"]=64;
    std::unique_ptr<Json::CharReader> reader(b.newCharReader());Json::Value root;
    if(!reader->parse(bytes.data(),bytes.data()+bytes.size(),&root,&why)){
        // The shipped v5 collection repeats centerprint. Only this legacy schema
        // permits duplicate fields (last definition wins); native saves stay strict.
        b["rejectDupKeys"]=false;reader.reset(b.newCharReader());root=Json::Value();
        if(!reader->parse(bytes.data(),bytes.data()+bytes.size(),&root,&why)||
           !root.isObject()||!root["version"].isInt()||root["version"].asInt()!=5)return false;
    }
    if(root.isObject()&&!root.isMember("huds")&&root["components"].isObject()){
        Json::Value single=root;
        root["huds"]=Json::Value(Json::arrayValue);
        root["huds"].append(single);
    }
    if(!root.isObject()||
        !root["version"].isInt()||root["version"].asInt()<1||root["version"].asInt()>9||
        !root["huds"].isArray()||unsigned(index)>=root["huds"].size())return false;
    const int version=root["version"].asInt();
    const Json::Value &list=root["huds"];Json::Value merged(Json::objectValue);
    int basePreset=-1;
    bool inheritBase=false;
    int chain[8],depth=0;
    while(true){
        if(depth==8||!list[index].isObject()||!list[index]["components"].isObject())return false;
        chain[depth++]=index;const Json::Value &parent=list[index]["parent"];
        if(parent.isNull()||(parent.isBool()&&!parent.asBool())){
            // Legacy defaults an omitted parent to ETmain. An explicit false
            // disables inheritance but still fills missing fields from HUD 0.
            if(!factory){basePreset=6;inheritBase=parent.isNull();}
            break;
        }
        const bool numeric=version<=2 && parent.isInt();
        if(!numeric&&!parent.isString())return false;
        if(!factory&&(numeric ? parent.asInt()<=0 : !Q_stricmp(parent.asCString(),"ETmain"))){
            basePreset=6;inheritBase=true;
            break;
        }
        unsigned n=0;
        for(;n<list.size();++n){
            if(!list[n].isObject())continue;
            const auto &id=list[n][numeric?"number":"name"];
            if(numeric?id==parent:(id.isString()&&!Q_stricmp(id.asCString(),parent.asCString())))break;
        }
        if(n==list.size()){
            // User exports may reference a bundled HUD without embedding it.
            if(!factory&&!numeric)for(int j=2;BuiltinName(j);++j){
                if(!Q_stricmp(parent.asCString(),presetLabels[j])){basePreset=j;inheritBase=true;break;}
            }
            if(basePreset<0){error="Missing Legacy parent";return false;}
            break;
        }
        index=int(n);
    }
    while(depth){
        const Json::Value &cs=list[chain[--depth]]["components"];
        for(const auto &key:cs.getMemberNames()){
            if(!cs[key].isObject())return false;
            for(const auto &field:cs[key].getMemberNames()){
                const auto &data=cs[key][field];
                if(field=="parent"&&data.isObject()){
                    // A child can change only the anchor, keeping its parent's target.
                    auto &parent=merged[key][field];
                    if(!parent.isObject())parent=Json::Value(Json::objectValue);
                    for(const auto &part:data.getMemberNames())parent[part]=data[part];
                }else merged[key][field]=data;
            }
        }
    }
    // Legacy 2.86.2 resolves the v5 collection against ETmain using the
    // numbered key. Its unnumbered first feed is an alias only in v8.
    if(version==5&&basePreset>=0&&!merged.isMember("popupmessages1")&&merged.isMember("popupmessages")){
        merged.removeMember("popupmessages");
        CG_Printf("[skipnotify]Legacy v5: first popup feed inherited from ETmain (use popupmessages1 to override).\n");
    }
    if(merged.isMember("popupmessages1")){
        merged["popupmessages"]=merged["popupmessages1"];merged.removeMember("popupmessages1");
    }
    // Exchange records are sparse. Inherit from the actual ETmain profile,
    // including the fields omitted inside each individual component.
    Profile p=DefaultProfile(layout);
    if(basePreset>=0){
        if(!Preset(basePreset,p,error))return false;
        Q_strncpyz(p.parentName,inheritBase?BuiltinName(basePreset):"",sizeof(p.parentName));
    }
    Q_strncpyz(p.name,name,sizeof(p.name));
    size_t count;const Descriptor *d=Components(count);int mapped=0;
    for(int i=0;i<int(count);++i){
        const char *key=LegacyName(i);
        // Keep Xmod-only overlays available to clones without drawing them
        // on top of the original Legacy components in the six presets.
        if(!key){if(factory&&Editable(i))p.items[i].visible=false;continue;}
        if(!merged.isMember(key))continue;
        UpgradeStyle(merged[key],d[i].id,version,d[i].kind==Kind::Bar);
        const Json::Value &x=merged[key];Properties &v=p.items[i];++mapped;
        auto number=[&](const char *k,float def){return x[k].isNumeric()?x[k].asFloat():def;};
        auto integer=[&](const char *k,int def){return x[k].isInt()?x[k].asInt():def;};
        if(x["visible"].isBool())v.visible=x["visible"].asBool();
        v.style=integer("style",v.style);
        const float previousScale=v.scale;
        const float density=v.positioned&&d[i].kind==Kind::Bar
            ?LegacyCircleDensity(LegacyFrameSize(v),v.arc[3],v.arc[0]):1.f;
        v.scale=number("scale",previousScale*100)*.01f;if(!(v.scale>=.25f&&v.scale<=4))return false;
        if(x.isMember("mainColor")){if(!ParseLegacyColor(x["mainColor"],v.mainColor))return false;v.tint=true;}
        if(x.isMember("secondaryColor")){if(!ParseLegacyColor(x["secondaryColor"],v.secondaryColor))return false;v.secondaryTint=true;}
        if(x.isMember("borderColor")&&!ParseLegacyColor(x["borderColor"],v.borderColor))return false;
        if(x.isMember("backgroundColor")&&!ParseLegacyColor(x["backgroundColor"],v.backgroundColor))return false;
        if(x["showBackGround"].isBool())v.background=x["showBackGround"].asBool();
        if(x["showBorder"].isBool())v.border=x["showBorder"].asBool();
        if(d[i].kind!=Kind::Bar&&d[i].kind!=Kind::Icon&&x.isMember("textStyle")){
            int style=integer("textStyle",-1);
            v.shadow=style==3?1:style==1?2:style==2?3:style;
        }
        v.alignment=integer("textAlign",v.alignment);
        if(d[i].kind==Kind::Bar && x.isMember("barStyle")){
            int flags=integer("barStyle",0);v.barFlags=(flags&127)|((flags&128)<<1);v.barExtras=flags&0x1f00;v.circular=(flags&8192)!=0;
        }
        if(TimedFeed(d[i].id)){
            v.feedTime=number("feedTime",v.feedTime*1000)*.001f;
            v.feedStay=number("feedStayTime",v.feedStay*1000)*.001f;
            v.feedFade=number("feedFadeTime",v.feedFade*1000)*.001f;
        }
        if(v.positioned||x.isMember("rect")){
            const Json::Value &r=x["rect"],&parent=x["parent"];
            Placement &a=v.placement;
            if(!parent.isNull()&&!parent.isObject())return false;
            if(!v.positioned){
                a.self=a.target=Anchor::TopLeft;
                a.widthMode=WidthMode::Fixed;
            }
            if(x.isMember("rect")){
                if(!r.isObject())return false;
                for(const char *f:{"x","y","w","h"})if(!r[f].isNumeric())return false;
                a.offset={r["x"].asFloat(),r["y"].asFloat(),r["w"].asFloat()/v.scale,r["h"].asFloat()/v.scale};
            }else if(previousScale!=v.scale){
                a.offset.w*=previousScale/v.scale;
                a.offset.h*=previousScale/v.scale;
            }
            v.positioned=true;a.legacyFrame=true;a.referenceWidth=0;
            if(x.isMember("autoAdjust"))a.widthMode=integer("autoAdjust",0)?WidthMode::Content:WidthMode::Fixed;
            a.self=static_cast<Anchor>(integer("anchor",int(a.self)));
            if(parent["anchor"].isInt())a.target=static_cast<Anchor>(parent["anchor"].asInt());
            if(parent.isMember("component"))a.parent=-1;
            if(parent["component"].isString()&&*parent["component"].asCString()){
                for(int j=0;j<int(count);j++)if(LegacyName(j)&&(parent["component"].asString()==LegacyName(j)||parent["component"].asString()==ExportName(j,9)))a.parent=j;
                if(a.parent<0){error="Unsupported component anchor";return false;}
            }
        }
        // A sparse child may override the arc without changing barStyle.
        // Convert after size and scale so field order never changes density.
        if(d[i].kind==Kind::Bar&&v.positioned){
            const float dots=number("circleDensityPoint",density);
            if(!(dots>0))return false;
            v.arc[1]=number("circleStartAngle",v.arc[1]);
            v.arc[2]=number("circleEndAngle",v.arc[2]);
            v.arc[3]=number("circleThickness",v.arc[3]);
            v.arc[0]=LegacyCirclePoints(LegacyFrameSize(v),v.arc[3],dots);
        }
    }
    if((!mapped&&(!inheritBase||!merged.empty()))||(factory&&mapped!=63)||!ValidateProfile(p)){error="Unsupported Legacy layout or invalid values";return false;}
    CG_Printf("[skipnotify]Legacy HUD: %d of %d components mapped\n",mapped,int(merged.size()));
    profile=p;error.clear();return true;
}

// Separate exchanges from the versioned profile banks. Never overwrite an exchange.
static bool WebExchange(const char *name,bool importing,std::string &error){
    if(!SafeProfileName(name)||(importing&&BuiltinProfile(name))){error="Invalid HUD name";return false;}
    if(importing&&Occupied(name)){error="HUD name already in use. Choose a different import name.";return false;}
    const std::string path=Root()+"web_"+name+".dat";
    bool exists=false;
    std::string data;
    const bool read=native.Read(path,data,exists);
    if(!importing){
        if(exists){error="Exchange already exists. Choose another name.";return false;}
        Profile snapshot=ActiveProfile();
        snapshot.parentName[0]=0;
        snapshot.baseLayout=cg_althud.integer?1:0;
        Q_strncpyz(snapshot.name,name,sizeof(snapshot.name));
        std::string check;
        if(!EncodeProfile(snapshot,1,data,true)||!native.Write(path,data)||
           !native.Read(path,check,exists)||check!=data){error="HUD export failed";return false;}
    }else{
        if(!read){error="Missing or invalid file "+path;return false;}
        unsigned generation=0;
        Profile p;
        if(!DecodeProfile(data,p,generation,error,&ActiveProfile()))return false;
        p.parentName[0]=0;
        Q_strncpyz(p.name,name,sizeof(p.name));
        ProfileStore store(session,"",true);
        if(!store.Save("session",p,error))return false;
        SelectLayout(va("%d",p.baseLayout),p.baseLayout);
        RememberSelector();
        SetActiveProfile(p);
    }
    CG_Printf("[skipnotify]HUD file %s\n",path.c_str());
    return true;
}

void ProfileCommand() {
    SyncVisibility(true);
    char action[32],name[64],other[64];trap_Argv(1,action,sizeof(action));trap_Argv(2,name,sizeof(name));trap_Argv(3,other,sizeof(other));
    std::string error;bool ok=false;
    if(!Q_stricmp(action,"list")||!*action){
        for(const auto &n:EditorProfiles())
            CG_Printf("[skipnotify]  %s %s%s\n",!Q_stricmp(n.c_str(),ActiveProfile().name)?"*":" ",n.c_str(),BuiltinProfile(n.c_str())?" (read-only)":"");
        return;
    }
    if(EditorActive()){CG_Printf("[skipnotify]Use the editor profile controls or close the editor first.\n");return;}
    if(!Q_stricmp(action,"reset")){ActivateProfile(BasePreset(cg_althud.integer));return;}
    if(!Q_stricmp(action,"recover")){
        // Pre-selector builds allowed users to save a profile called "0" or "1".
        // Recover that bank under a fresh name without touching the old files.
        ProfileStore store(native,Root());Profile old;
        if(!BuiltinProfile(name)||!SafeProfileName(other)||Occupied(other))error="Use recover <reserved name> <new name>";
        else if(store.Load(name,old,error)){
            Q_strncpyz(old.name,other,sizeof(old.name));
            old.parentName[0]=0;
            for(auto &flag:old.inherit)flag=false;
            ok=SaveCandidate(old,error);
            if(ok)ActivateProfile(old);
        }
    }
    else if(!Q_stricmp(action,"webimport")||!Q_stricmp(action,"webexport"))
        ok=WebExchange(name,!Q_stricmp(action,"webimport"),error);
    else if(!Q_stricmp(action,"export"))ok=ExportLegacy(name,error,*other?atoi(other):8);
    else if(!Q_stricmp(action,"import")){
        Profile p;ok=ImportLegacy(name,atoi(other),p,error);
        if(ok){ClearSession();SelectLayout(va("%d",p.baseLayout),p.baseLayout);SetActiveProfile(p);ok=KeepSession(error);}
    }
    else if(!Q_stricmp(action,"save"))ok=SaveProfile(*name?name:ActiveProfile().name,error);
    else if(!Q_stricmp(action,"load")) {
        Profile p;ok=LoadProfile(name,p,error);if(ok)ActivateProfile(p);
    }
    else if(!Q_stricmp(action,"delete"))ok=DeleteProfile(name,error);
    else if(!Q_stricmp(action,"clone")||!Q_stricmp(action,"copy")||!Q_stricmp(action,"rename")) {
        const bool rename=!Q_stricmp(action,"rename");
        Profile source;
        if(!*name&&!Q_stricmp(action,"clone")){source=ActiveProfile();ok=true;}
        else ok=LoadProfile(name,source,error);
        if(ok)ok=rename?RenameProfile(source,other,error):CloneProfile(source,other,error);
    } else {CG_Printf("[skipnotify]hudprofile list | load/save/delete <name> | clone [source] [target] | copy/rename <source> <target> | reset | recover <old> <new> | import <name> [index] | export <name> [8|9] | webimport/webexport <name>\n");return;}
    if(ok)CG_Printf("[skipnotify]HUD active: %s (layout %d)\n",ActiveProfile().name,ActiveProfile().baseLayout);
    else CG_Printf("[skipnotify]HUD: %s\n",error.c_str());
}
}
