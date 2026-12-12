#include <bgame/impl.h>
#include <game/g_mapvote_pool.h>
#include <game/xmod_globals.h>
#undef min
#undef max
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <map>
#include <set>
#include <sstream>

namespace mapvote {
namespace {
bool safeName(const std::string& name) {
    // Include "maps/" and ".bsp" in the engine's MAX_QPATH budget.
    if (name.empty() || name.size() + 9 >= MAX_QPATH || name.front() == '.' ||
        name.back() == '.' || name.find("..") != std::string::npos) return false;
    for (char c : name) {
        if (!(Q_isalphanumeric(c) || c == '_' || c == '-' || c == '.')) return false;
    }
    return true;
}

std::string lower(std::string name) {
    str::toLower(name);
    return name;
}

std::vector<std::string> files(const char* directory, const char* extension) {
    // The engine returns NUL-separated names from both mounted PK3s and loose files.
    std::vector<char> buffer(256 * 1024);
    const int count = trap_FS_GetFileList(directory, extension, buffer.data(), static_cast<int>(buffer.size()));
    size_t pos = 0;
    std::vector<std::string> names;
    for (int i = 0; i < count && pos < buffer.size(); ++i) {
        const char* start = buffer.data() + pos;
        const char* end = static_cast<const char*>(std::memchr(start, 0, buffer.size() - pos));
        if (!end || end == start) break;
        const std::string name(start, end);
        pos += name.size() + 1;
        const size_t ext = name.rfind('.');
        if (ext != std::string::npos && !Q_stricmp(name.c_str() + ext, extension))
            names.push_back(name.substr(0, ext));
    }
    return names;
}

struct File {
    fileHandle_t handle = 0;
    int size;
    explicit File(const std::string& path) : size(trap_FS_FOpenFile(path.c_str(), &handle, FS_READ)) {}
    ~File() { if (handle) trap_FS_FCloseFile(handle); }
};

std::map<std::string, bool> arenaTypes() {
    std::map<std::string, bool> allowed;
    for (const std::string& source : files("scripts", ".arena")) {
        if (!safeName(source)) continue;
        File file("scripts/" + source + ".arena");
        if (!file.handle || file.size <= 0 || file.size > 256 * 1024) continue;
        std::vector<char> text(file.size + 1);
        trap_FS_Read(text.data(), file.size, file.handle);
        char* cursor = text.data();
        while (cursor && !strcmp(COM_Parse(&cursor), "{")) {
            std::string map, types;
            while (cursor) {
                const std::string key = COM_Parse(&cursor);
                if (key == "}") {
                    if (safeName(map) && !types.empty()) {
                        std::istringstream words(lower(types));
                        std::string word;
                        bool known = false, objective = false;
                        while (words >> word) {
                            if (word == "wolfmp" || word == "wolfmapvote") objective = true;
                            if (word == "wolflms" || word == "wolfsw" || word == "wolfsp" || word == "wolfcoop") known = true;
                        }
                        if (known || objective) allowed[lower(map)] = objective || allowed[lower(map)];
                    }
                    break;
                }
                if (key.empty()) break;
                const char* value = COM_Parse(&cursor);
                if (!Q_stricmp(key.c_str(), "map")) map = value;
                if (!Q_stricmp(key.c_str(), "type")) types = value;
            }
        }
    }
    return allowed;
}

std::set<std::string> excludedMaps() {
    std::string config = lower(g_excludedMaps.string);
    for (char& c : config) if (c == ':' || c == ',' || c == ';') c = ' ';
    std::istringstream words(config);
    std::set<std::string> excluded;
    std::string name;
    while (words >> name) excluded.insert(name);
    return excluded;
}

bool objectiveWorldspawn(fileHandle_t file, int length) {
    // Read just the first entity, even when the map has thousands more.
    const int size = std::min(length, 128 * 1024);
    std::vector<char> text(size + 1);
    trap_FS_Read(text.data(), size, file);
    char* cursor = text.data();
    if (strcmp(COM_Parse(&cursor), "{")) return false;
    bool world = false;
    int flags = 0;
    while (cursor) {
        const std::string key = COM_Parse(&cursor);
        if (key == "}") return world && !(flags & NO_GT_WOLF);
        if (key.empty()) break;
        const char* value = COM_Parse(&cursor);
        if (!Q_stricmp(key.c_str(), "classname")) world = !Q_stricmp(value, "worldspawn");
        if (!Q_stricmp(key.c_str(), "spawnflags")) flags = atoi(value);
    }
    return false;
}

uint32_t bspWord(const unsigned char* bytes) {
    return uint32_t(bytes[0]) | (uint32_t(bytes[1]) << 8) | (uint32_t(bytes[2]) << 16) | (uint32_t(bytes[3]) << 24);
}
}

bool mapInstalled(const std::string& name) {
    if (!safeName(name)) return false;
    File bsp("maps/" + name + ".bsp");
    // Read the ET BSP version and its first lump (entities). The game VM has no seek syscall.
    unsigned char header[8 + 17 * 8] = {};
    if (!bsp.handle || bsp.size < static_cast<int>(sizeof(header))) return false;
    trap_FS_Read(header, sizeof(header), bsp.handle);
    if (memcmp(header, "IBSP", 4) || bspWord(header + 4) != 47) return false;
    for (size_t i = 8; i < sizeof(header); i += 8) {
        const uint32_t offset = bspWord(header + i), length = bspWord(header + i + 4);
        if (offset > static_cast<uint32_t>(bsp.size) || length > static_cast<uint32_t>(bsp.size) - offset) return false;
    }
    const int offset = static_cast<int>(bspWord(header + 8)), length = static_cast<int>(bspWord(header + 12));
    if (offset < static_cast<int>(sizeof(header)) || length <= 0) return false;
    File overrideEntities("maps/" + name + ".ent");
    if (overrideEntities.handle && overrideEntities.size > 0) return objectiveWorldspawn(overrideEntities.handle, overrideEntities.size);

    char skip[32768];
    int remaining = offset - static_cast<int>(sizeof(header));
    while (remaining > 0) {
        const int n = std::min(remaining, static_cast<int>(sizeof(skip)));
        trap_FS_Read(skip, n, bsp.handle);
        remaining -= n;
    }
    return objectiveWorldspawn(bsp.handle, length);
}

std::vector<Candidate> buildPool() {
    std::vector<Candidate> available;
    if (!xmod::g_database || !xmod::g_database->isOpened() || !safeName(level.rawmapname)) {
        G_Printf("[MapVote] Map or history unavailable, using normal rotation.\n");
        return available;
    }
    const auto allowed = arenaTypes();
    std::set<std::string> seen = excludedMaps();
    for (const auto& name : files("maps", ".bsp")) {
        if (!safeName(name)) continue;
        const auto key = lower(name);
        const auto entry = allowed.find(key);
        if ((entry != allowed.end() && !entry->second) || !seen.insert(key).second) continue;
        Candidate candidate;
        candidate.name = name;
        available.push_back(candidate);
    }
    if (!(g_mapVoteFlags.integer & 8)) {
        for (size_t i = available.size(); i > 1; --i) std::swap(available[i - 1], available[static_cast<size_t>(rand()) % i]);
    }
    const int limit = std::max(0, std::min(g_maxMapsVotedFor.integer, 64));
    if (!xmod::g_database->prepareMapVote(level.rawmapname, available, std::max(-1, g_minMapAge.integer), limit)) {
        G_Printf("[MapVote] Cannot update map history. Using normal rotation.\n");
        available.clear();
    }
    return available;
}

void recordVotes(const std::vector<Candidate>& candidates, const std::vector<int>& scores) {
    if (std::none_of(scores.begin(), scores.end(), [](int score) { return score > 0; })) return;
    if (!xmod::g_database || !xmod::g_database->recordMapVotes(candidates, scores))
        G_Printf("[MapVote] Could not save vote totals.\n");
}
}
