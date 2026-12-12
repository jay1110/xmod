#include <bgame/impl.h>
#include <game/g_customvote.h>
#include <game/xmod_globals.h>
#include <cerrno>
#include <cstdio>

namespace customvote {
namespace {
struct Rule {
    std::string name, message, help, passed, command;
    std::set<int> levels;
};
using Rules = std::map<std::string, Rule>;
Rules rules;

std::string trim(const std::string& value) {
    const auto first = value.find_first_not_of(" \t\r");
    if (first == std::string::npos) return {};
    return value.substr(first, value.find_last_not_of(" \t\r") - first + 1);
}

bool addRule(Rules& result, Rule& rule) {
    if (rule.name.empty() || rule.name.size() > 19 || rule.message.empty() || rule.command.empty() ||
        result.size() >= 64 || G_IsBuiltinVoteName(rule.name.c_str())) return false;
    for (char c : rule.name) if (!Q_isalphanumeric(c) && c != '_' && c != '-') return false;
    str::toLower(rule.name);
    return result.emplace(rule.name, rule).second;
}

bool parseRules(const std::string& data, Rules& result, int& number) {
    std::istringstream input(data);
    Rule rule;
    bool section = false;
    std::set<std::string> seen;
    std::string line;
    number = 0;
    while (std::getline(input, line)) {
        ++number;
        line = trim(line);
        if (line.empty() || line[0] == '#' || line.compare(0, 2, "//") == 0) continue;
        if (line == "**********") {
            if (section && !addRule(result, rule)) return false;
            section = true;
            rule = Rule{};
            seen.clear();
            continue;
        }
        const auto sep = line.find('=');
        if (!section || sep == std::string::npos) return false;
        std::string key = trim(line.substr(0, sep)), value = trim(line.substr(sep + 1));
        str::toLower(key);
        if (key == "cmd") key = "exec";
        if (!seen.insert(key).second || value.empty()) return false;
        for (unsigned char c : value) if (c < 32 && c != '\t') return false;
        if (key == "exec") {
            if (value.size() >= MAX_STRING_CHARS - 1 || value.find(';') != std::string::npos) return false;
            rule.command = value;
        } else if (key == "levels") {
            std::istringstream list(value);
            std::string token;
            while (list >> token) {
                if (token.size() > 3 || token.find_first_not_of("0123456789") != std::string::npos) return false;
                rule.levels.insert(atoi(token.c_str()));
            }
            if (rule.levels.empty()) return false;
        } else {
            if (value.size() >= VOTE_MAXSTRING || value.find_first_of("\"\\\t") != std::string::npos) return false;
            if (key == "message") rule.message = value;
            else if (key == "name") rule.name = value;
            else if (key == "help") rule.help = value;
            else if (key == "passtext") rule.passed = value;
            else return false;
        }
    }
    return !section || addRule(result, rule);
}

bool readRules(std::string& contents) {
    char game[MAX_QPATH] = {}, root[MAX_OSPATH] = {};
    trap_Cvar_VariableStringBuffer("fs_game", game, sizeof(game));
    if (!*game) return false;
    // Administrator-supplied console commands may only originate in loose server files.
    for (const char* cvar : {"fs_homepath", "fs_basepath"}) {
        trap_Cvar_VariableStringBuffer(cvar, root, sizeof(root));
        if (!*root) continue;
        const std::string path = std::string(root) + "/" + game + "/votes.db";
        FILE* file = std::fopen(path.c_str(), "rb");
        if (!file) {
            if (errno == ENOENT) continue;
            return false;
        }
        bool ok = std::fseek(file, 0, SEEK_END) == 0;
        const long size = std::ftell(file);
        ok = ok && size >= 0 && size <= 256 * 1024 && std::fseek(file, 0, SEEK_SET) == 0;
        if (ok && size) {
            contents.resize(static_cast<size_t>(size));
            ok = std::fread(&contents[0], 1, contents.size(), file) == contents.size();
        }
        std::fclose(file);
        return ok && contents.find('\0') == std::string::npos;
    }
    return true; // An installation without custom votes is valid.
}

bool permitted(gentity_t* ent, const Rule& rule) {
    if (!ent || !ent->client) return false;
    if (rule.levels.empty()) return true;
    const int slot = ent->s.number;
    if (slot < 0 || slot >= MAX_CLIENTS) return false;
    const auto* session = xmod::g_sessions[slot];
    return session && session->isAuthenticated() && session->getClientNum() == slot &&
           g_clientObjects[slot].authenticated && g_clientObjects[slot].authGuid == session->getGuid() &&
           rule.levels.count(session->getUserLevel()) != 0;
}

int execute(gentity_t*, unsigned int, char*, char*, qboolean) {
    const auto it = rules.find(level.voteInfo.vote_value);
    if (it == rules.end()) return G_INVALID;
    const Rule& rule = it->second;
    trap_SendConsoleCommand(EXEC_APPEND, (rule.command + "\n").c_str());
    if (!rule.passed.empty()) trap_SendServerCommand(-1, va("cpm \"%s^7\"", rule.passed.c_str()));
    return G_OK;
}
}

void reload(bool newMap) {
    if (newMap) rules.clear();
    Rules replacement;
    std::string data;
    int number = 0;
    if (!readRules(data) || !parseRules(data, replacement, number)) {
        G_Printf("[CustomVotes] Could not load votes.db (line %d). Keeping %d current rules.\n",
                 number, static_cast<int>(rules.size()));
        return;
    }
    if (level.voteInfo.voteTime && level.voteInfo.vote_fn == execute) {
        const auto old = rules.find(level.voteInfo.vote_value);
        const auto next = replacement.find(level.voteInfo.vote_value);
        if (old == rules.end() || next == replacement.end() ||
            old->second.command != next->second.command || old->second.message != next->second.message ||
            old->second.levels != next->second.levels || old->second.passed != next->second.passed) {
            level.voteInfo.voteTime = 0;
            level.voteInfo.vote_fn = nullptr;
            trap_SetConfigstring(CS_VOTE_TIME, "");
            trap_SendServerCommand(-1, "print \"Custom vote cancelled: the server changed its rule.\n\"");
        }
    }
    rules.swap(replacement);
    G_Printf("[CustomVotes] Loaded %d custom votes.\n", static_cast<int>(rules.size()));
}

bool exists(const char* name) {
    return rules.count(str::toLowerCopy(name)) != 0;
}

bool anyConfigured() {
    return !rules.empty();
}

int check(gentity_t* ent, char* name, const char* arg, qboolean referee) {
    const auto it = rules.find(str::toLowerCopy(name));
    if (it == rules.end()) return G_NOTFOUND;
    if (referee || !ent || !ent->client) {
        G_refPrintf(ent, "Custom votes must be called with /callvote and decided by the players.");
        return G_INVALID;
    }
    const Rule& rule = it->second;
    if (!permitted(ent, rule)) {
        G_refPrintf(ent, "Your authenticated admin level cannot call this vote.");
        return G_INVALID;
    }
    if (trap_Argc() != 2 || *arg) {
        G_refPrintf(ent, "Usage: /callvote %s. %s", rule.name.c_str(), rule.help.c_str());
        return G_INVALID;
    }
    Q_strncpyz(name, rule.message.c_str(), VOTE_MAXSTRING);
    Q_strncpyz(level.voteInfo.vote_value, rule.name.c_str(), sizeof(level.voteInfo.vote_value));
    level.voteInfo.vote_fn = execute;
    return G_OK;
}

void printHelp(gentity_t* ent) {
    std::string line;
    for (const auto& entry : rules) {
        if (!permitted(ent, entry.second)) continue;
        if (line.size() + entry.first.size() > 72) {
            G_refPrintf(ent, "^5%s", line.c_str());
            line.clear();
        }
        if (!line.empty()) line += "  ";
        line += entry.first;
    }
    if (!line.empty()) G_refPrintf(ent, "^5%s", line.c_str());
}
}
