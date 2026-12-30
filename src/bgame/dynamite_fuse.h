#ifndef BGAME_DYNAMITE_FUSE_H
#define BGAME_DYNAMITE_FUSE_H

namespace dynamite {
constexpr int defaultSeconds = 30;
constexpr int maxSeconds = 3600;

// g_dynamiteTime is in whole seconds. A malformed cvar must never arm a
// charge with a truncated, zero or overflowing timer.
inline int seconds(const char* raw) {
    int value = 0;
    if (!raw) return defaultSeconds;
    for (; *raw; ++raw) {
        if (*raw < '0' || *raw > '9') return defaultSeconds;
        value = value * 10 + (*raw - '0');
        if (value > maxSeconds) return defaultSeconds;
    }
    return value ? value : defaultSeconds;
}
}

#endif
