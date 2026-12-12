#include <bgame/impl.h>
#include <bgame/forced_cvars.h>

static XmodForcedCvars forcedCvars;
static std::map<std::string, std::string> notifiedValues;

static int serverSnapshotRate;

void CG_ClearForcedCvars() {
    serverSnapshotRate = 0;
    forcedCvars.clear();
    notifiedValues.clear();
}

void CG_ReadSnapshotRate() {
    serverSnapshotRate = atoi(Info_ValueForKey(CG_ConfigString(CS_SYSTEMINFO), "sv_fps"));
}

void CG_UpdateForcedCvars() {
    if (!forcedCvars.controlsSnaps()) {
        const int rate = serverSnapshotRate > 0 ? serverSnapshotRate : cvars::sv_fps.ivalue;
        if (rate > 0 && cvars::cl_snaps.ivalue != rate)
            cvars::cl_snaps.set(rate);
    }
    forcedCvars.enforce([](const char* name) {
        char value[MAX_STRING_CHARS];
        trap_Cvar_VariableStringBuffer(name, value, sizeof(value));
        return std::string(value);
    }, [](const char* name, const char* value) {
        // Latched renderer cvars can keep reporting their old value until
        // vid_restart. Announce each required value once, not every frame.
        const auto previous = notifiedValues.find(name);
        if (previous == notifiedValues.end() || previous->second != value) {
            char current[MAX_STRING_CHARS];
            trap_Cvar_VariableStringBuffer(name, current, sizeof(current));
            CG_Printf("[cgnotify]^3[Xmod] Server setting:^7 %s changed from \"%s\" to \"%s\".\n",
                name, current, value);
            notifiedValues[name] = value;
        }
        trap_Cvar_Set(name, value);
    });
}

void CG_ReceiveForcedCvar(bool range) {
    // CG_Argv uses one static buffer, so copy each argument before reading another.
    char name[64], value[128], maximum[128];
    if (trap_Argc() != (range ? 4 : 3)) return;
    trap_Argv(1, name, sizeof(name));
    trap_Argv(2, value, sizeof(value));
    trap_Argv(3, maximum, sizeof(maximum));
    if (forcedCvars.set(name, value, maximum, range)) CG_UpdateForcedCvars();
}
