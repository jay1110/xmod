#ifndef XMOD_COMMAND_WIRE_H
#define XMOD_COMMAND_WIRE_H

#include <string>

// One solicited reply in flight. Each part fits in a 256 byte engine cvar.
// Responses are ASCII words only; free text is encoded, never executed by UI.
namespace commandWire {
constexpr int piece = 220;
constexpr int pieces = 4;
constexpr int limit = piece * pieces;
// The rules reader uses the same bounded cgame-to-UI envelope as the command browser.
constexpr int rulesBlock = 384;
constexpr int maxRulesBody = 65536 + 256 + 65; // File, line separators and title.
static_assert(rulesBlock * 2 + 64 <= limit, "Rule reply exceeds the UI mailbox");
constexpr int maxArgs = 120;
constexpr int maxName = 63;
constexpr int custom = 10;
// Indices below custom refer to mod commands. Never infer the source of a
// command from its display category (e.g. both tabs can contain Map & Match).
constexpr const char* categoryKeys[] = {
    "", "", "", "", "", "", "", "", "", "",
    "custom", "info", "sanctions", "admin_levels", "map_match", "fun_effects",
    "players_gear", "xp_stats", "game_modes", "jxac", "vpn_antirush",
    "bots", "sounds", "server", "weapons"
};
constexpr const char* categoryLabels[] = {
    "Info", "Sanctions", "Admin & Levels", "Map & Match", "Fun & Effects",
    "Players & Gear", "XP & Stats", "Game Modes", "JXAC", "VPN & AntiRush",
    "Custom", "Info", "Sanctions", "Admin & Levels", "Map & Match", "Fun & Effects",
    "Players & Gear", "XP & Stats", "Game Modes", "JXAC", "VPN & AntiRush",
    "Bots", "Sounds", "Server", "Weapons"
};
constexpr int categoryCount = sizeof(categoryKeys) / sizeof(*categoryKeys);
static_assert(sizeof(categoryLabels) / sizeof(*categoryLabels) == categoryCount, "Missing category label");
constexpr int maxEntries = 4096;
// Hex-encoded usage and description share one bounded reply per request.
constexpr int helpChunk = (limit - 32) / 2;
constexpr int maxHelp = 2 * 1024;

inline bool validName(const std::string& value) {
    return !value.empty() && value.size() <= maxName &&
        value.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-.+") == std::string::npos;
}

inline bool number(const std::string& value, int& out) {
    if (value.empty() || value.size() > 9) return false;
    int n = 0;
    for (char c : value) {
        if (c < '0' || c > '9') return false;
        n = n * 10 + c - '0';
    }
    out = n;
    return true;
}

inline std::string encode(const std::string& value) {
    const char digits[] = "0123456789abcdef";
    if (value.empty()) return "-";
    std::string out;
    out.reserve(2 * value.size());
    for (unsigned char c : value) {
        out += digits[c >> 4];
        out += digits[c & 15];
    }
    return out;
}

inline bool decode(const std::string& input, std::string& out) {
    out.clear();
    if (input == "-") return true;
    if (input.empty() || (input.size() & 1) || input.size() > limit) return false;
    int n = 0;
    for (size_t i = 0; i < input.size(); ++i) {
        char c = input[i];
        if (c >= '0' && c <= '9') n = n * 16 + c - '0';
        else if (c >= 'a' && c <= 'f') n = n * 16 + c - 'a' + 10;
        else return false;
        if (i & 1) {
            if (!n) return false;
            out += char(n);
            n = 0;
        }
    }
    return true;
}

inline bool validArgs(const std::string& value) {
    if (value.size() > maxArgs || value.find_first_of(";\"\\") != std::string::npos) return false;
    for (unsigned char c : value) if (c < 32 || c == 127) return false;
    return true;
}
}
#endif
