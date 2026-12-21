#pragma once
#include "hud_profile.h"
#include <vector>
namespace XmodHud {
class ProfileFiles {
public:
    virtual ~ProfileFiles()=default;
    virtual bool Read(const std::string &path,std::string &text,bool &exists)=0;
    virtual bool Write(const std::string &path,const std::string &text)=0;
    virtual bool Erase(const std::string &path)=0;
    virtual std::vector<std::string> List(const std::string &directory)=0;
};
class ProfileStore {
public:
    ProfileStore(ProfileFiles &files,const std::string &directory,bool compact=false):files_(files),directory_(directory),compact_(compact){}
    bool Load(const char *name,Profile &profile,std::string &error);
    bool Save(const char *name,const Profile &profile,std::string &error);
    bool Erase(const char *name,std::string &error);
    std::vector<std::string> Names();
private:
    bool UpdateNames(const char *name,bool remove,std::string &error);
    struct Bank {bool exists=false,valid=false,future=false;unsigned generation=0;Profile profile;std::string text;};
    std::string Path(const char *name,char slot);
    Bank ReadBank(const char *name,char slot);
    bool WriteVerified(const std::string &path,const std::string &text);
    ProfileFiles &files_;std::string directory_;bool compact_;
};
}
