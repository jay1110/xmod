#pragma once

// ET Legacy S_Update changes only the integer, without increasing the
// modification count. Keep the console representation in sync with it.
static vmCvar_t muteStatus;
static bool syncMuteStatus;

static void InitMuteStatus()
{
    char version[128] = {}, value[16] = {};
    trap_Cvar_VariableStringBuffer("etVersion", version, sizeof(version));
    trap_Cvar_VariableStringBuffer("s_muted", value, sizeof(value));
    syncMuteStatus = value[0] &&
        (!Q_stricmpn(version, "ET Legacy v2.83.2 ", 18) ||
         !Q_stricmpn(version, "ET Legacy v2.86.0 ", 18) ||
         !Q_stricmpn(version, "ET Legacy v2.86.2 ", 18));
    if (syncMuteStatus)
        trap_Cvar_Register(&muteStatus, "s_muted", "0", 0);
}

static void UpdateMuteStatus()
{
    if (!syncMuteStatus)
        return;

    muteStatus.modificationCount = -1;
    trap_Cvar_Update(&muteStatus);
    if (muteStatus.integer == 1 && !strcmp(muteStatus.string, "0"))
        trap_Cvar_Set("s_muted", "1");
    else if (muteStatus.integer == 0 && !strcmp(muteStatus.string, "1"))
        trap_Cvar_Set("s_muted", "0");
}
