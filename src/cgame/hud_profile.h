#pragma once
#include "hud_runtime.h"
#include <string>
#include <vector>
namespace XmodHud {
bool SafeProfileName(const std::string &name);
bool EncodeProfile(const Profile &profile,unsigned generation,std::string &json,bool compact=false);
bool DecodeProfile(const std::string &json,Profile &profile,unsigned &generation,std::string &error,const Profile *visibilityFallback=nullptr);
bool ParentLayout(const char *parent,const char *child,Profile &out,std::string &error);
bool SaveProfile(const char *name,std::string &error);
bool LoadProfile(const char *name,Profile &profile,std::string &error);
bool DeleteProfile(const char *name,std::string &error);
bool KeepSession(std::string &error);
void ClearSession();
void StartupProfile();
std::vector<std::string> EditorProfiles();
bool ExportLegacy(const char *name,std::string &error,int version=8);
bool ImportLegacy(const char *name,int index,Profile &profile,std::string &error);
void ProfileCommand();
}
