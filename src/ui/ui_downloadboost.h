#ifndef XMOD_UI_DOWNLOAD_BOOST_H
#define XMOD_UI_DOWNLOAD_BOOST_H

#include <bgame/numeric_text.h>

// The original ET HTTP client advances curl once per client frame. The UI
// stays loaded while cgame is absent, including during disconnected redirects.
namespace downloadBoost {
static const char recoveryCvar[] = "ui_downloadFpsRestore";
static int applied;
static bool overridden;
static char original[32];

static bool validOriginal(const char* value, int target) {
    double fps;
    return target > 0 && target <= 500 && XmodParseFiniteDecimal(value, fps)
        && fps >= 1 && fps < target;
}

static bool stillApplied() {
    char current[32];
    trap_Cvar_VariableStringBuffer("com_maxfps", current, sizeof(current));
    return !strcmp(current, va("%d", applied));
}

static void restore() {
    if (!applied) return;
    if (stillApplied()) trap_Cvar_Set("com_maxfps", original);
    trap_Cvar_Set(recoveryCvar, "");
    applied = 0;
}

// ET can archive com_maxfps mid-transfer and quit without another config write.
// Restore only a matching, validated pair from that same config.
static void init() {
    // Internal recovery state must stay out of public configuration examples.
    trap_Cvar_Register(NULL, recoveryCvar, "", CVAR_ARCHIVE);
    applied = 0;
    overridden = false;
    char saved[MAX_CVAR_VALUE_STRING];
    trap_Cvar_VariableStringBuffer(recoveryCvar, saved, sizeof(saved));
    if (!*saved) return;
    char* split = strchr(saved, '/');
    if (split) {
        *split++ = '\0';
        double target;
        if (XmodParseFiniteDecimal(saved, target) && target >= 1 && target <= 500 &&
            target == static_cast<int>(target) && strlen(split) < sizeof(original) &&
            validOriginal(split, static_cast<int>(target))) {
            applied = static_cast<int>(target);
            Q_strncpyz(original, split, sizeof(original));
            restore();
            return;
        }
    }
    trap_Cvar_Set(recoveryCvar, "");
}

static int permittedTarget(int mode) {
    const int requested = mode == 1 ? 250 : 500;
    char limits[32] = {};
    // Previous Xmod servers have no download policy in the gamestate.
    if (!trap_GetConfigString(CS_DOWNLOAD_FPS, limits, sizeof(limits)) || !*limits)
        return requested;
    char* second = strchr(limits, '/');
    if (!second) return 0;
    *second++ = '\0';
    double target;
    if (!XmodParseFiniteDecimal(mode == 1 ? limits : second, target) ||
        target < 1 || target > requested) return 0;
    return static_cast<int>(target);
}

static void update() {
    char url[16];
    trap_Cvar_VariableStringBuffer("cl_downloadName", url, sizeof(url));
    if (Q_stricmpn(url, "http://", 7) && Q_stricmpn(url, "https://", 8)) {
        restore();
        overridden = false;
        return;
    }
    uiClientState_t state;
    trap_GetClientState(&state);
    if (state.connState != CA_CONNECTED && state.connState != CA_DISCONNECTED) {
        restore();
        overridden = false;
        return;
    }
    if (applied && !stillApplied()) {
        // A console edit or an external correction owns the new value.
        overridden = true;
        restore();
    }
    if (overridden) return;

    const float mode = trap_Cvar_VariableValue("cg_downloadBoost");
    const int target = mode == 1 || mode == 2 ? permittedTarget(static_cast<int>(mode)) : 0;
    if (target == applied) return;
    restore();
    if (!target || trap_Cvar_VariableValue("cl_downloadCount") <= 0) return;

    trap_Cvar_VariableStringBuffer("com_maxfps", original, sizeof(original));
    // Zero disables the engine cap. Never reduce it or a higher user setting.
    if (!validOriginal(original, target)) return;
    applied = target;
    trap_Cvar_Set(recoveryCvar, va("%d/%s", applied, original));
    trap_Cvar_Set("com_maxfps", va("%d", applied));
}

} // namespace downloadBoost

#endif
