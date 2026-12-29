#ifndef BGAME_SIDEARM_H
#define BGAME_SIDEARM_H

// Limbo indices and the server loadout must describe the same pistols.
// A skill unlock adds a choice without replacing the selected single pistol.
struct bg_sidearms_t {
    weapon_t single;
    weapon_t akimbo;

    int count() const { return single == WP_NONE ? 0 : akimbo == WP_NONE ? 1 : 2; }

    weapon_t at(int index) const {
        return index == 0 ? single : index == 1 ? akimbo : WP_NONE;
    }

    weapon_t resolve(int requested) const {
        return akimbo != WP_NONE && requested == akimbo ? akimbo : single;
    }
};

inline bg_sidearms_t BG_Sidearms(int team, int playerClass, int lightWeapons) {
    if (team != TEAM_AXIS && team != TEAM_ALLIES) return {WP_NONE, WP_NONE};
    const bool axis = team == TEAM_AXIS;
    const bool covert = playerClass == PC_COVERTOPS;
    bg_sidearms_t weapons;
    weapons.single = covert ? (axis ? WP_SILENCER : WP_SILENCED_COLT) : (axis ? WP_LUGER : WP_COLT);
    weapons.akimbo = WP_NONE;
    if (lightWeapons >= 4) {
        weapons.akimbo = covert ? (axis ? WP_AKIMBO_SILENCEDLUGER : WP_AKIMBO_SILENCEDCOLT)
                                : (axis ? WP_AKIMBO_LUGER : WP_AKIMBO_COLT);
    }
    return weapons;
}

#endif
