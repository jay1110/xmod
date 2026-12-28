#pragma once

// ET Legacy's SDL2 mixer rolls its sample clock back at 0x40000000.
// Old cache entries keep their timestamps. With an exhausted pool the
// engine can then spin in S_FreeOldestSound without freeing a single block.
// The API exposes the clock (plus one second), not the free block count.
class SoundPoolGuard {
    static constexpr int wrap = 0x40000000;
    static constexpr int window = wrap / 16;
    static constexpr const char *marker = "cg_xmodSoundClockHigh";

    bool enabled = false;
    bool armed = false;
    bool pending = false;
    bool warned = false;
    unsigned lastCheck = 0;

    static int ReadInt(const char *name) {
        char value[32] = {};
        trap_Cvar_VariableStringBuffer(name, value, sizeof(value));
        return atoi(value);
    }

    void SetArmed(bool value) {
        if (armed == value)
            return;

        armed = value;
        // A map change unloads cgame but keeps the mixer's cache.
        trap_Cvar_Set(marker, value ? "1" : "0");
    }

    void Check(bool loading) {
        const int clock = trap_S_GetCurrentSoundTime();
        if (clock <= 0)
            return;

        if (clock >= wrap - window) {
            SetArmed(true);
            return;
        }
        if (!armed)
            return;

        // Immediately after a manual snd_restart the engine has already
        // emptied the pool. Its initial clock is exactly one sample rate.
        if (loading && (clock == 11025 || clock == 22050 || clock == 44100 || clock == 48000)) {
            SetArmed(false);
            return;
        }

        if (clock > window) {
            SetArmed(false);
            return;
        }

        // snd_restart also reloads the renderer. Prefer the end of the
        // round or the next map, never interrupt combat or HUD edits.
        if (!loading && (!cg.snap || cg.snap->ps.pm_type != PM_INTERMISSION ||
                         XmodHud::EditorActive() || (trap_Key_GetCatcher() & ~KEYCATCH_CGAME)))
            return;

        char current[32] = {}, latched[32] = {};
        trap_Cvar_VariableStringBuffer("com_soundMegs", current, sizeof(current));
        trap_Cvar_LatchedVariableStringBuffer("com_soundMegs", latched, sizeof(latched));
        if (atoi(current) <= 0 || (latched[0] && strcmp(current, latched)) ||
            ReadInt("cl_avidemo") || ReadInt("cl_demorecording")) {
            if (!warned) {
                trap_Print("Xmod: sound clock reset, delaying sound restart for recording or pending settings.\n");
                warned = true;
            }
            return;
        }

        // Consume before queuing. Never unload the DLL from inside a syscall.
        SetArmed(false);
        pending = true;
        trap_Print("Xmod: ET Legacy sound clock wrapped, refreshing sound cache once.\n");
        trap_SendConsoleCommand("snd_restart\n");
    }

public:
    void Init(bool demo) {
        *this = SoundPoolGuard();
        char version[128] = {}, backend[32] = {};
        trap_Cvar_VariableStringBuffer("etVersion", version, sizeof(version));
        trap_Cvar_VariableStringBuffer("s_backend", backend, sizeof(backend));
        if (demo || Q_stricmpn(version, "ET Legacy", 9) ||
            Q_stricmp(backend, "SDL2") || !ReadInt("s_initsound"))
            return;

        enabled = true;
        trap_Cvar_Register(nullptr, marker, "0", CVAR_TEMP);
        armed = ReadInt(marker) == 1;
        lastCheck = static_cast<unsigned>(trap_Milliseconds());
        Check(true);
    }

    void Update() {
        if (!enabled || pending)
            return;

        const unsigned now = static_cast<unsigned>(trap_Milliseconds());
        if (now - lastCheck < 1000)
            return;
        lastCheck = now;
        Check(false);
    }

    // During CG_INIT the command buffer will only run after returning to
    // the engine. Defer sound registration to the new cgame instance.
    bool RestartQueued() const { return pending; }
};
