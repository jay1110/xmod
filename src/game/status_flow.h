#pragma once

// GAME_RUN_FRAME can run many times between two engine sends. Only real
// client input, never a replay from the antiwarp queue, advances this clock.
// Zero-initialized with the level and reset when a slot is reused.
struct ClientStatusFlow {
    unsigned lastInput;
    unsigned lastWall;
    unsigned maxGap;
    unsigned recoveryStart;
    unsigned recoveryWall;
    bool recovering;
    unsigned pendingTeams;
    unsigned skippedTeamBytes;

    // Queued commands at the same simulation time count only once.
    bool needsSample(unsigned now) const { return !maxGap || now != lastInput; }

    void input(unsigned now, unsigned wall, int fps) {
        if (maxGap && (now - lastInput > maxGap || wall - lastWall > maxGap)) {
            recovering = true;
            recoveryStart = now;
            recoveryWall = wall;
        }
        lastInput = now;
        lastWall = wall;
        const unsigned twoFrames = 2000u / (fps > 0 ? fps : 20);
        // Allow low-rate clients and at least two ticks on slow servers.
        maxGap = twoFrames > 550u ? twoFrames : 550u;
        if (recovering && ready(now, Teams)) recovering = false;
    }

    // Let the connection settle before regenerating bulky, replaceable
    // state. Leave one-off messages and reliable resource sync untouched.
    enum Group { Score = 750, Map = 1000, Teams = 1250 };
    bool ready(unsigned now, Group group) const {
        return maxGap && now - lastInput <= maxGap &&
               (!recovering || (lastInput - recoveryStart >= unsigned(group) &&
                                lastWall - recoveryWall >= unsigned(group)));
    }
};
