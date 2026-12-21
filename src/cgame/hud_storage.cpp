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
class SessionFiles:public ProfileFiles {
    std::string Key(const std::string &path){std::string key="cg_hudSession_";for(char c:path)key+=((c>='a'&&c<='z')||(c>='0'&&c<='9'))?c:'_';return key;}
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
void ClearSession(){for(const char *path:{"session.a.dat","session.b.dat","profiles-index-a.dat","profiles-index-b.dat"})session.Erase(path);}
bool KeepSession(std::string &error){
    Profile candidate=ActiveProfile();candidate.baseLayout=cg_althud.integer?1:0;ProfileStore store(session,"",true);if(!store.Save("session",candidate,error))return false;
    char selector[64];trap_Cvar_VariableStringBuffer("cg_hudProfile",selector,sizeof(selector));trap_Cvar_Register(nullptr,"cg_hudSessionSelector","",CVAR_TEMP);trap_Cvar_Set("cg_hudSessionSelector",selector);SetActiveProfile(candidate);return true;
}
static bool RestoreSession(){
    char selector[64],saved[64];trap_Cvar_VariableStringBuffer("cg_hudProfile",selector,sizeof(selector));trap_Cvar_VariableStringBuffer("cg_hudSessionSelector",saved,sizeof(saved));if(std::strcmp(selector,saved))return false;
    Profile p;std::string error;ProfileStore store(session,"");if(!store.Load("session",p,error))return false;
    SetActiveProfile(p);trap_Cvar_Set("cg_althud",va("%d",p.baseLayout));cg_althud.integer=p.baseLayout;return true;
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
        if(!store.Load(name.c_str(),node,error))return false;
        chain.push_back(node);
        name=node.parentName;
    }
    if(chain.empty())return false;
    Profile resolved=chain.back();
    for(int j=static_cast<int>(chain.size())-2;j>=0;--j){
        Profile &node=chain[j];
        for(int i=0;i<MaxComponents;i++)if(node.inherit[i])node.items[i]=resolved.items[i];
        if(!ValidateProfile(node)){error="Invalid inherited anchors";return false;}
        resolved=node;
    }
    out=resolved;return true;
}
bool LoadProfile(const char *name,Profile &out,std::string &error){
    if(ParentLayout(name,"",out,error))return true;
    ProfileStore store(native,Root());
    if(!store.Load(name,out,error))return false;
    CG_Printf("[skipnotify]HUD parent unavailable. Using saved snapshot.\n");
    error.clear();return true;
}
bool SaveProfile(const char *name,std::string &error){
    if(!name||!SafeProfileName(name)){error="Invalid HUD profile name";return false;}
    Profile candidate=ActiveProfile();candidate.baseLayout=cg_althud.integer?1:0;Q_strncpyz(candidate.name,name,sizeof(candidate.name));
    if(*candidate.parentName){
        Profile parent;
        if(!ParentLayout(candidate.parentName,name,parent,error))return false;
        for(int i=0;i<MaxComponents;i++)candidate.inherit[i]=SameProperties(candidate.items[i],parent.items[i]);
    }
    ProfileStore store(native,Root());if(!store.Save(name,candidate,error))return false;
    ClearSession();SetActiveProfile(candidate);trap_Cvar_Set("cg_hudProfile",name);return true;
}
bool DeleteProfile(const char *name,std::string &error){ProfileStore store(native,Root());return store.Erase(name,error);}
void StartupProfile() {
    if(RestoreSession())return;
    char name[64];trap_Cvar_VariableStringBuffer("cg_hudProfile",name,sizeof(name));if(!*name)return;
    Profile loaded;std::string error;
    if(LoadProfile(name,loaded,error)){SetActiveProfile(loaded);trap_Cvar_Set("cg_althud",va("%d",loaded.baseLayout));cg_althud.integer=loaded.baseLayout;}
    else CG_Printf("[skipnotify]^3HUD: %s. Using the default layout.\n",error.c_str());
}
std::vector<std::string> EditorProfiles(){
    ProfileStore store(native,Root());
    return store.Names();
}

// Exchange files are separate from both the rotating Xmod store and Legacy's live collection.
static std::string ExchangePath(const char *name){return Root()+"legacy_"+name+".dat";}
static std::string HexColor(const float *v){
    char text[9];for(int i=0;i<4;i++)Com_sprintf(text+2*i,3,"%02x",int(v[i]*255+.5f));
    return text;
}
static bool ParseHex(const Json::Value &value,float *out){
    if(!value.isString())return false;
    const std::string s=value.asString();
    if(s.size()!=8||s.find_first_not_of("0123456789abcdefABCDEF")!=std::string::npos)return false;
    for(int i=0;i<4;i++)out[i]=strtol(s.substr(i*2,2).c_str(),nullptr,16)/255.f;
    return true;
}
static const char *ExportName(int i,int version){
    const char *key=LegacyName(i);
    return key&&version==9&&!strcmp(key,"popupmessages")?"popupmessages1":key;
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
        if(v.style>=0)x["style"]=v.style;
        if(v.positioned){
            const Placement &a=v.placement;
            Rect r=a.offset;
            if(a.parent>=0&&(!LegacyName(a.parent)||a.stacked)){
                if(!ResolvedRect(i,r)){error="Unresolved anchor";return false;}
                x["anchor"]=0;x["parent"]["anchor"]=0;x["parent"]["component"]=Json::Value();
            }else{
                x["anchor"]=int(a.self);x["parent"]["anchor"]=int(a.target);
                if(a.parent>=0)x["parent"]["component"]=ExportName(a.parent,version);
                else x["parent"]["component"]=Json::Value();
                r.w*=v.scale;r.h*=v.scale;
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
        if(d[i].kind==Kind::Bar&&(v.barFlags>=0||v.circular)){
            // Legacy uses bit 7 for gradients and bit 8 for borders.
            int flags=v.barFlags<0?0:v.barFlags;
            x["barStyle"]=(flags&127)|((flags&256)>>1)|(v.circular?8192:0);
            if(v.circular){
                x["circleDensityPoint"]=360.f/v.arc[0];x["circleStartAngle"]=v.arc[1];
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
bool ImportLegacy(const char *name,int index,Profile &profile,std::string &error){
    error="Invalid Legacy exchange file or HUD index";
    if(!SafeProfileName(name)||index<0)return false;
    std::string bytes,why;bool exists=false;
    if(!native.Read(ExchangePath(name),bytes,exists))return false;
    Json::CharReaderBuilder b;b["rejectDupKeys"]=true;b["failIfExtra"]=true;b["stackLimit"]=64;
    std::unique_ptr<Json::CharReader> reader(b.newCharReader());Json::Value root;
    if(!reader->parse(bytes.data(),bytes.data()+bytes.size(),&root,&why)){
        // The shipped v5 collection repeats centerprint. Only this legacy schema
        // permits duplicate fields (last definition wins); native saves stay strict.
        b["rejectDupKeys"]=false;reader.reset(b.newCharReader());root=Json::Value();
        if(!reader->parse(bytes.data(),bytes.data()+bytes.size(),&root,&why)||
           !root.isObject()||!root["version"].isInt()||root["version"].asInt()!=5)return false;
    }
    if(!root.isObject()||
        !root["version"].isInt()||root["version"].asInt()<5||root["version"].asInt()>9||
        !root["huds"].isArray()||unsigned(index)>=root["huds"].size())return false;
    const Json::Value &list=root["huds"];Json::Value merged(Json::objectValue);
    int chain[8],depth=0;
    while(true){
        if(depth==8||!list[index].isObject()||!list[index]["components"].isObject())return false;
        chain[depth++]=index;const Json::Value &parent=list[index]["parent"];
        if(parent.isNull()||(parent.isBool()&&!parent.asBool()))break;
        if(!parent.isString())return false;
        if(parent.asString()=="ETmain")break;
        unsigned n=0;for(;n<list.size();++n)if(list[n].isObject()&&list[n]["name"]==parent)break;
        if(n==list.size()){error="Missing Legacy parent";return false;}index=int(n);
    }
    while(depth){
        const Json::Value &cs=list[chain[--depth]]["components"];
        for(const auto &key:cs.getMemberNames()){
            if(!cs[key].isObject())return false;
            for(const auto &field:cs[key].getMemberNames())merged[key][field]=cs[key][field];
        }
    }
    if(merged.isMember("popupmessages1")){
        merged["popupmessages"]=merged["popupmessages1"];merged.removeMember("popupmessages1");
    }
    Profile p=DefaultProfile(cg_althud.integer);Q_strncpyz(p.name,name,sizeof(p.name));
    size_t count;const Descriptor *d=Components(count);int mapped=0;
    for(int i=0;i<int(count);++i){
        const char *key=LegacyName(i);if(!key||!merged.isMember(key))continue;
        const Json::Value &x=merged[key];Properties &v=p.items[i];++mapped;
        auto number=[&](const char *k,float def){return x[k].isNumeric()?x[k].asFloat():def;};
        auto integer=[&](const char *k,int def){return x[k].isInt()?x[k].asInt():def;};
        if(x["visible"].isBool())v.visible=x["visible"].asBool();
        v.style=integer("style",-1);
        v.scale=number("scale",100)*.01f;if(!(v.scale>=.25f&&v.scale<=4))return false;
        if(x.isMember("mainColor")){if(!ParseHex(x["mainColor"],v.mainColor))return false;v.tint=true;}
        if(x.isMember("secondaryColor")){if(!ParseHex(x["secondaryColor"],v.secondaryColor))return false;v.secondaryTint=true;}
        if(x.isMember("borderColor")&&!ParseHex(x["borderColor"],v.borderColor))return false;
        if(x.isMember("backgroundColor")&&!ParseHex(x["backgroundColor"],v.backgroundColor))return false;
        if(x["showBackGround"].isBool())v.background=x["showBackGround"].asBool();
        if(x["showBorder"].isBool())v.border=x["showBorder"].asBool();
        if(d[i].kind!=Kind::Bar&&d[i].kind!=Kind::Icon){
            int style=integer("textStyle",-1);
            v.shadow=style==3?1:style==1?2:style==2?3:style;
        }
        v.alignment=integer("textAlign",0);
        if(d[i].kind==Kind::Bar && x.isMember("barStyle")){
            int flags=integer("barStyle",0);v.barFlags=(flags&127)|((flags&128)<<1);if((flags&256)&&v.border<0)v.border=1;v.circular=(flags&8192)!=0;
            if(v.circular){
                float step=number("circleDensityPoint",3.75f);if(step<=0)return false;
                v.arc[0]=Com_Clamp(3,256,360.f/step);v.arc[1]=number("circleStartAngle",0);
                v.arc[2]=number("circleEndAngle",360);v.arc[3]=number("circleThickness",3);
            }
        }
        if(!strcmp(key,"popupmessages")||!strcmp(key,"pmitemsbig")){
            v.feedTime=number("feedTime",0)*.001f;v.feedStay=number("feedStayTime",0)*.001f;v.feedFade=number("feedFadeTime",0)*.001f;
        }
        if(x.isMember("rect")){
            const Json::Value &r=x["rect"],&parent=x["parent"];
            if(!r.isObject()||(!parent.isNull()&&!parent.isObject()))return false;
            for(const char *f:{"x","y","w","h"})if(!r[f].isNumeric())return false;
            Placement &a=v.placement;v.positioned=true;
            a.offset={r["x"].asFloat(),r["y"].asFloat(),r["w"].asFloat()/v.scale,r["h"].asFloat()/v.scale};
            a.widthMode=integer("autoAdjust",0)?WidthMode::Content:WidthMode::Fixed;
            a.self=static_cast<Anchor>(integer("anchor",0));a.target=parent["anchor"].isInt()?static_cast<Anchor>(parent["anchor"].asInt()):Anchor::TopLeft;
            if(parent["component"].isString()){
                for(int j=0;j<int(count);j++)if(LegacyName(j)&&(parent["component"].asString()==LegacyName(j)||parent["component"].asString()==ExportName(j,9)))a.parent=j;
                if(a.parent<0){error="Unsupported component anchor";return false;}
            }
        }
    }
    if(!mapped||!ValidateProfile(p)){error="Unsupported Legacy layout or invalid values";return false;}
    CG_Printf("[skipnotify]Legacy HUD: %d of %d components mapped\n",mapped,int(merged.size()));
    profile=p;error.clear();return true;
}

// Separate exchanges from the versioned profile banks. Never overwrite an exchange.
static bool WebExchange(const char *name,bool importing,std::string &error){
    if(!SafeProfileName(name)){error="Invalid HUD name";return false;}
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
        trap_Cvar_Register(nullptr,"cg_hudSessionSelector","",CVAR_TEMP);
        trap_Cvar_Set("cg_hudSessionSelector","");
        trap_Cvar_Set("cg_hudProfile","");
        trap_Cvar_Set("cg_althud",va("%d",p.baseLayout));
        cg_althud.integer=p.baseLayout;
        SetActiveProfile(p);
    }
    CG_Printf("[skipnotify]HUD file %s\n",path.c_str());
    return true;
}

void ProfileCommand() {
    SyncVisibility(true);
    char action[32],name[64],other[64];trap_Argv(1,action,sizeof(action));trap_Argv(2,name,sizeof(name));trap_Argv(3,other,sizeof(other));
    std::string error;bool ok=false;
    if(EditorActive() && Q_stricmp(action,"list")){CG_Printf("[skipnotify]Use the editor profile controls or close the editor first.\n");return;}
    if(!Q_stricmp(action,"list")){CG_Printf("[skipnotify]HUD profiles (Default is built in):\n");ProfileStore store(native,Root());for(const std::string &n:store.Names())CG_Printf("[skipnotify]  %s\n",n.c_str());return;}
    if(!Q_stricmp(action,"reset")){ClearSession();SetActiveProfile(DefaultProfile(cg_althud.integer));trap_Cvar_Set("cg_hudProfile","");CG_Printf("[skipnotify]HUD restored to defaults.\n");return;}
    if(!Q_stricmp(action,"webimport")||!Q_stricmp(action,"webexport"))
        ok=WebExchange(name,!Q_stricmp(action,"webimport"),error);
    else if(!Q_stricmp(action,"export"))ok=ExportLegacy(name,error,*other?atoi(other):8);
    else if(!Q_stricmp(action,"import")){
        Profile p;ok=ImportLegacy(name,atoi(other),p,error);
        if(ok){ClearSession();SetActiveProfile(p);trap_Cvar_Set("cg_hudProfile","");ok=KeepSession(error);}
    }
    else if(!Q_stricmp(action,"save"))ok=SaveProfile(name,error);
    else if(!Q_stricmp(action,"load")) {Profile p;ok=LoadProfile(name,p,error);if(ok){ClearSession();SetActiveProfile(p);trap_Cvar_Set("cg_hudProfile",name);trap_Cvar_Set("cg_althud",va("%d",p.baseLayout));cg_althud.integer=p.baseLayout;}}
    else if(!Q_stricmp(action,"delete")){ok=DeleteProfile(name,error);char current[64];trap_Cvar_VariableStringBuffer("cg_hudProfile",current,sizeof(current));if(ok&&!Q_stricmp(current,name)){ClearSession();SetActiveProfile(DefaultProfile(cg_althud.integer));trap_Cvar_Set("cg_hudProfile","");}}
    else if(!Q_stricmp(action,"copy")||!Q_stricmp(action,"rename")) {
        Profile loaded;ok=LoadProfile(name,loaded,error);
        if(ok){
            if(!SafeProfileName(other)||(*loaded.parentName&&!Q_stricmp(loaded.parentName,other))){error="Invalid HUD profile name";ok=false;}
            else {
                Q_strncpyz(loaded.name,other,sizeof(loaded.name));ProfileStore store(native,Root());ok=store.Save(other,loaded,error);
                if(ok){ClearSession();SetActiveProfile(loaded);trap_Cvar_Set("cg_hudProfile",other);trap_Cvar_Set("cg_althud",va("%d",loaded.baseLayout));cg_althud.integer=loaded.baseLayout;
                    if(!Q_stricmp(action,"rename") && Q_stricmp(name,other))ok=DeleteProfile(name,error);}
            }
        }
    } else {CG_Printf("[skipnotify]hudprofile webimport/webexport <name> | import <name> [index] | export <name> [8|9] | list | load/save/delete <name> | copy/rename <source> <target> | reset\n");return;}
    CG_Printf("[skipnotify]HUD: %s\n",ok?"Profile operation completed":error.c_str());
}
}
