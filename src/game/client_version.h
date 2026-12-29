#ifndef XMOD_GAME_CLIENT_VERSION_H
#define XMOD_GAME_CLIENT_VERSION_H

#include <bgame/q_shared.h>
#include <sstream>
#include <string>

// Client-reported labels for display only. Never use them for access checks.
struct PlayerVersion {
    std::string engine;
    std::string build;

    static PlayerVersion read(const char *userinfo, bool bot) {
        if (bot) return { "Omni-bot", "-" };

        PlayerVersion result;
        result.engine = engineName(userinfo);

        // The optional fourth cg_uinfo field describes the cgame binary.
        // Older clients only report a platform as part of the engine version.
        std::istringstream flags(Info_ValueForKey(userinfo, "cg_uinfo"));
        int bits, nudge, packets;
        std::string target;
        if (flags >> bits >> nudge >> packets >> target && isTarget(target)) {
            result.build = target;
        } else {
            std::istringstream words(result.engine);
            while (words >> target) {
                if (isTarget(target)) {
                    result.build = target;
                    break;
                }
            }
        }
        if (result.build.empty()) result.build = "unknown";
        return result;
    }

    // Omit the compiler date in the public table, keep it in !finger.
    static std::string shortName(const char *userinfo, bool bot) {
        if (bot) return "Omni-bot";
        const auto engine = engineName(userinfo);
        const auto n = engine.size();
        if (n > 12 && engine[n-12] == ' ' && engine[n-8] == ' ' && engine[n-5] == ' ' &&
            engine.find_first_not_of("0123456789", n-4) == std::string::npos)
            return engine.substr(0, n-12);
        return engine;
    }

private:
    static std::string engineName(const char *userinfo) {
        auto name = versionText(Info_ValueForKey(userinfo, "etVersion"));
        if (name.empty()) name = versionText(Info_ValueForKey(userinfo, "cg_etVersion"));
        return name.empty() ? "unknown" : name;
    }

    static bool isTarget(const std::string &word) {
        static const char *const targets[] = {
            "win-x86", "win-x64", "linux-i386", "linux-x86", "linux-x86_64", "linux-x64",
            "linux-arm", "linux-aarch64", "linux-arm64", "macos-i386", "macos-x86_64",
            "macos-arm64", "android-arm64-v8a", "android-armeabi-v7a", "android-x86",
            "android-x86_64", "web-wasm32"
        };
        for (const char *name : targets)
            if (word == name) return true;
        return false;
    }

    static std::string versionText(const char *value) {
        // This text will be embedded in a quoted console command. Reject
        // control characters, color escapes and console formatting directives.
        std::string text(value);
        if (text.size() > 96 || text.find_first_not_of(
                "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 ._+-/:(),") != std::string::npos)
            return {};
        text.erase(0, text.find_first_not_of(' '));
        text.erase(text.find_last_not_of(' ') + 1);
        return text;
    }
};

#endif
