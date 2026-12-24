#ifndef BGAME_WEAPON_SCRIPT_H
#define BGAME_WEAPON_SCRIPT_H

// Presence is separate from the value: zero and false are valid overrides.
enum weaponScriptField_t {
    WSF_DAMAGE, WSF_SPLASH_DAMAGE, WSF_SPLASH_RADIUS, WSF_SPREAD,
    WSF_SPREAD_RATIO, WSF_MAXAMMO, WSF_MAXCLIP, WSF_STARTAMMO,
    WSF_STARTCLIP, WSF_RELOADTIME, WSF_FIREDELAYTIME, WSF_NEXTSHOTTIME,
    WSF_MAXHEAT, WSF_COOLRATE, WSF_HEADSHOT, WSF_REFLECTION,
    WSF_FALLOFF, WSF_GIBBING, WSF_MOVESPEED, WSF_USES,
    WSF_MIN_HEADSHOT_DAMAGE, WSF_HEADSHOT_RATIO, WSF_RECOIL_DURATION, WSF_RECOIL_YAW, WSF_RECOIL_PITCH,
    WSF_SPREAD_ADD, WSF_SPREAD_ADD_RAND, WSF_VELOCITY_SPREAD, WSF_VIEW_SPREAD,
    WSF_CROUCH_SPREAD, WSF_PRONE_SPREAD, WSF_COUNT
};
// All overrides travel together so prediction and server movement agree.
constexpr int WSF_CLIENT_FIELD_COUNT = WSF_COUNT;
static_assert(WSF_COUNT < 32, "Weapon presence mask exhausted");
inline bool BG_WeaponScriptFractional(int field) {
    return field == WSF_SPREAD_RATIO || field == WSF_MOVESPEED || field == WSF_HEADSHOT_RATIO ||
        field == WSF_RECOIL_YAW || field == WSF_RECOIL_PITCH || field == WSF_CROUCH_SPREAD || field == WSF_PRONE_SPREAD;
}
inline bool BG_WeaponScriptBoolean(int field) {
    return (field >= WSF_HEADSHOT && field <= WSF_GIBBING) || field == WSF_VELOCITY_SPREAD || field == WSF_VIEW_SPREAD;
}

struct weaponScriptDef_t {
    char name[64], statname[64];
    char selfKillMessage[128], killMessage[128], killMessage2[128];
    unsigned int present;
    float values[WSF_COUNT];
    qboolean hasScript;
    // Server-only collision policy. Not part of the prediction mask or payload.
    bool explodeOnImpact;
};

extern weaponScriptDef_t bg_weaponScripts[WP_NUM_WEAPONS];
void BG_InitWeaponScriptState();
void BG_ApplyWeaponScriptAmmo(int weapon);
void BG_ApplyWeaponScriptStatNames();
qboolean BG_ParseWeaponScriptInfo(int weapon, const char* info);
float BG_WeaponScriptValue(int weapon, weaponScriptField_t field, float fallback);
float BG_WeaponScriptStanceSpread(const playerState_t* ps);
bool BG_WeaponScriptHas(int weapon, weaponScriptField_t field);

#endif
