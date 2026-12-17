#pragma once

// Use the server's inactivity warning, which is cleared on renewed input.
inline bool G_AllowCombatXP(const gclient_t *target) {
    return !(cvars::bg_misc.ivalue & MISC_NOXPINACTIVE) || !target || !target->inactivityWarning;
}
