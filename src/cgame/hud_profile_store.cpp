#include "hud_profile_store.h"
#include <set>
#include <sstream>
namespace XmodHud {
namespace {
struct NameBank {bool exists=false,valid=false,future=false;unsigned generation=0;std::string text;std::set<std::string> names;};
NameBank ReadNames(ProfileFiles &files,const std::string &path){
    NameBank b;if(!files.Read(path,b.text,b.exists))return b;
    std::istringstream in(b.text);std::string magic;unsigned version=0;in>>magic>>version>>b.generation;
    b.future=magic=="XMOD-HUD-NAMES"&&version>1;
    if(!in||magic!="XMOD-HUD-NAMES"||version!=1||!b.generation||b.generation>2147483646u)return b;
    std::string name;while(in>>name){if(!SafeProfileName(name)||!b.names.insert(name).second||b.names.size()>32)return b;}
    b.valid=in.eof();return b;
}
std::string FoldName(const char *name){std::string n=name?name:"";for(char &c:n)if(c>='A'&&c<='Z')c+='a'-'A';return n;}
}
std::string ProfileStore::Path(const char *name,char slot){std::string n=name?name:"";for(char &c:n)if(c>='A'&&c<='Z')c+='a'-'A';return directory_+n+"."+slot+".dat";}
ProfileStore::Bank ProfileStore::ReadBank(const char *name,char slot){
    Bank b;std::string error;
    if(files_.Read(Path(name,slot),b.text,b.exists)){
        b.valid=DecodeProfile(b.text,b.profile,b.generation,error);b.future=error.find("Unsupported HUD schema")!=std::string::npos;
    }return b;
}
bool ProfileStore::WriteVerified(const std::string &path,const std::string &text){
    if(!files_.Write(path,text))return false;bool exists=false;std::string check;return files_.Read(path,check,exists)&&check==text;
}
std::vector<std::string> ProfileStore::Names(){
    std::set<std::string> names;
    const NameBank a=ReadNames(files_,directory_+"profiles-index-a.dat"),b=ReadNames(files_,directory_+"profiles-index-b.dat");
    if(a.valid&&(!b.valid||a.generation>=b.generation))names=a.names;else if(b.valid)names=b.names;
    for(std::string n:files_.List(directory_))if(n.size()>6&&(n.substr(n.size()-6)==".a.dat"||n.substr(n.size()-6)==".b.dat")){
        n.resize(n.size()-6);if(SafeProfileName(n))names.insert(n);
    }
    return std::vector<std::string>(names.begin(),names.end());
}
bool ProfileStore::UpdateNames(const char *name,bool remove,std::string &error){
    const std::string pa=directory_+"profiles-index-a.dat",pb=directory_+"profiles-index-b.dat";
    const NameBank a=ReadNames(files_,pa),b=ReadNames(files_,pb);
    if(a.future||b.future){error="Newer HUD name index preserved";return false;}
    std::set<std::string> names;const std::vector<std::string> listed=Names();names.insert(listed.begin(),listed.end());
    const std::string key=FoldName(name);const bool changed=remove?names.erase(key)!=0:names.insert(key).second;
    if(!changed)return true;if(names.size()>32){error="HUD profile limit reached (32)";return false;}
    const bool targetA=!a.valid||(b.valid&&a.generation<=b.generation);const NameBank &old=targetA?a:b;const std::string path=targetA?pa:pb;
    if(old.exists&&!old.valid){bool exists=false;std::string backup;
        if(old.text.empty() || (files_.Read(path+".invalid.dat",backup,exists)?backup!=old.text:exists||!WriteVerified(path+".invalid.dat",old.text))){error="Cannot preserve invalid HUD name index";return false;}}
    const unsigned generation=(a.valid?a.generation:0)>(b.valid?b.generation:0)?a.generation+1:b.valid?b.generation+1:1;
    if(generation>2147483646u){error="HUD name index generation limit";return false;}
    std::ostringstream text;text<<"XMOD-HUD-NAMES 1 "<<generation<<'\n';for(const std::string &n:names)text<<n<<'\n';
    if(!WriteVerified(path,text.str())){error="HUD name index verification failed";return false;}return true;
}
bool ProfileStore::Load(const char *name,Profile &out,std::string &error) {
    if(!SafeProfileName(name?name:"")){error="Use a profile name with 1-32 letters, digits, _ or -";return false;}
    const Bank a=ReadBank(name,'a'),b=ReadBank(name,'b');
    if(a.future||b.future){error="Newer HUD schema found; files preserved";return false;}
    if(!a.valid && !b.valid){error="HUD profile is missing or invalid; current layout preserved";return false;}
    out=a.valid&&(!b.valid||a.generation>=b.generation)?a.profile:b.profile;return true;
}
bool ProfileStore::Save(const char *name,const Profile &candidate,std::string &error) {
    if(BuiltinProfile(name)){error="Built-in HUDs are read-only. Clone first.";return false;}
    if(!SafeProfileName(name?name:"")){error="Use a profile name with 1-32 letters, digits, _ or - (not Default)";return false;}
    const Bank a=ReadBank(name,'a'),b=ReadBank(name,'b');
    if(a.future||b.future){error="Refusing to overwrite a newer HUD schema";return false;}
    if(!a.exists&&!b.exists&&Names().size()>=32){error="HUD profile limit reached (32)";return false;}
    const bool targetA=!a.valid || (b.valid&&a.generation<=b.generation);
    const Bank &old=targetA?a:b;const std::string path=Path(name,targetA?'a':'b');
    if(old.exists&&!old.valid) {
        if(old.text.empty()){error="Invalid or oversized HUD file preserved; choose another name";return false;}
        bool exists=false;std::string previous;
        const std::string backup=path+".invalid.dat";
        if(files_.Read(backup,previous,exists)){if(previous!=old.text){error="Invalid HUD backup already exists; choose another name";return false;}}
        else if(exists || !WriteVerified(backup,old.text)){error="Cannot preserve invalid HUD file";return false;}
    }
    const unsigned generation=((a.valid?a.generation:0)>(b.valid?b.generation:0)?(a.valid?a.generation:0):(b.valid?b.generation:0))+1;
    std::string json;if(!EncodeProfile(candidate,generation,json,compact_)){error="Invalid HUD layout or generation limit";return false;}
    if(!UpdateNames(name,false,error))return false;
    if(!WriteVerified(path,json)){error="HUD save verification failed; previous generation preserved";return false;}
    const Bank verify=ReadBank(name,targetA?'a':'b');
    if(!verify.valid||verify.generation!=generation){error="HUD save could not be validated";return false;}
    return true;
}
bool ProfileStore::Erase(const char *name,std::string &error) {
    if(BuiltinProfile(name)){error="Built-in HUDs are read-only. Clone first.";return false;}
    if(!SafeProfileName(name?name:"")){error="Invalid HUD profile name";return false;}
    bool removed=false;
    for(char slot: {'a','b'}) {Bank b=ReadBank(name,slot);if(b.exists){if(!files_.Erase(Path(name,slot))){error="Could not remove HUD profile";return false;}removed=true;}}
    if(!removed){const std::vector<std::string> names=Names();const std::string key=FoldName(name);bool reserved=false;for(const std::string &n:names)if(n==key)reserved=true;
        if(!reserved){error="HUD profile not found";return false;}}
    return UpdateNames(name,true,error);
}
}
