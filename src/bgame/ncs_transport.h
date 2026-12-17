#pragma once
#include <cstdio>
#include <cstring>

// ET reliable commands permit 1022 payload bytes, excluding the terminator.
inline bool XmodNcsValueFits(int index, const char* value) {
    if (index < 0 || !value || std::strpbrk(value, "\"\r\n")) return false;
    char prefix[32];
    const int size = std::snprintf(prefix, sizeof(prefix), "ncs %d \"", index);
    return size > 0 && size < (int)sizeof(prefix) &&
        std::strlen(value) <= 1022u - (unsigned)size - 1u;
}

// Request IDs use the low 30 bits of the server message number, plus one.
inline bool XmodNcsNewRequest(int request, int previous) {
    if (request <= 0 || request > 0x40000000) return false;
    if (!previous) return true;
    const unsigned delta = ((unsigned)request - (unsigned)previous) & 0x3fffffffu;
    return delta != 0 && delta < 0x20000000u;
}

inline int XmodNcsParseRequest(const char* text) {
    if (!text || !*text) return -1;
    unsigned value = 0;
    for (const char* p = text; *p; ++p) {
        if (*p < '0' || *p > '9' || value > 0x40000000u / 10u) return -1;
        value = value * 10u + (unsigned)(*p - '0');
        if (value > 0x40000000u) return -1;
    }
    return value ? (int)value : -1;
}

inline bool XmodNcsRetryAck(int now, int& previous, int& retries) {
    if (retries >= 3 || (unsigned)now - (unsigned)previous < 2000u) return false;
    previous = now;
    ++retries;
    return true;
}
