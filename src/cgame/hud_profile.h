#pragma once
#include "hud_runtime.h"
#include <string>
#include <vector>
namespace XmodHud {
// Legacy's CG_DrawCircle expresses density relative to the longer side
// and stroke thickness. Native profiles keep a bounded point count.
inline float LegacyCircleUnit(const Rect &r,float thickness){
    const float side=r.w>r.h?r.w:r.h;
    return thickness>0&&side>0?2.f*side/thickness:1.f;
}
inline float LegacyCirclePoints(const Rect &r,float thickness,float density){
    const float points=LegacyCircleUnit(r,thickness)*density;
    return points<3.f?3.f:points>256.f?256.f:points;
}
inline float LegacyCircleDensity(const Rect &r,float thickness,float points){
    return points/LegacyCircleUnit(r,thickness);
}
// Resolve old Xmod screen offsets on a copy, after parent inheritance.
Placement ProfilePlacement(const Profile &profile, int index);
bool SafeProfileName(const std::string &name);
// Packaged Classic / Xmod presets. DefaultProfile remains the neutral decoder base.
const Profile &BasePreset(int layout);
bool LegacyColorToken(const char *token,float *out);
bool EncodeProfile(const Profile &profile,unsigned generation,std::string &json,bool compact=false);
bool DecodeProfile(const std::string &json,Profile &profile,unsigned &generation,std::string &error,
                   const Profile *visibilityFallback=nullptr,const Profile *presetBase=nullptr);
void ReparentComponent(Properties &value,const Properties &previous,const Properties &replacement);
bool ParentLayout(const char *parent,const char *child,Profile &out,std::string &error);
bool SaveProfile(const char *name,std::string &error);
bool LoadProfile(const char *name,Profile &profile,std::string &error);
bool DeleteProfile(const char *name,std::string &error);
bool KeepSession(std::string &error);
void ClearSession();
void StartupProfile();
void UpdateHudSelector();
const char *BuiltinName(int index);
int BuiltinIndex(const char *name);
bool BuiltinProfile(const char *name);
void ActivateProfile(const Profile &profile);
bool CloneProfile(const Profile &source,const char *target,std::string &error);
bool RenameProfile(const Profile &source,const char *name,std::string &error);
std::vector<std::string> EditorProfiles();
bool ExportLegacy(const char *name,std::string &error,int version=8);
bool ImportLegacy(const char *name,int index,Profile &profile,std::string &error);
void ProfileCommand();
}
