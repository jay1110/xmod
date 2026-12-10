#include <bgame/impl.h>
#undef min
#undef max
#include <algorithm>
#include <cerrno>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

namespace {
const int maxCandidates = 64;
const int visibleRows = 14;
const int firstRowY = 76;
const int rowHeight = 17;

struct Candidate {
    std::string map, title;
    int age = -1;
    int points = 0;
    qhandle_t preview = 0;
    bool previewLoaded = false;
};

struct Election {
    int epoch = 0;
    int flags = 0;
    int minAge = 0;
    float readyPercent = 0;
    int xpCycleMap = 0;
    int xpCycleLimit = 0;
    int configuredCycleLimit = 0;
    std::vector<Candidate> maps;
    int received = 0;
    bool haveTally = false;
    bool haveBallot = false;
    std::vector<int> ballot;
    std::vector<int> order;
    std::vector<int> drawn;
    bool byPoints = false;
    int selected = -1;
    int offset = 0;
    int nextRequest = 0;
    std::vector<int> confirmed;
    std::vector<int> lastSent;
    bool submitting = false;
    bool failed = false;
    int attempts = 0;
    int retryAt = 0;

    bool ready() const {
        return epoch && received == static_cast<int>(maps.size()) && haveTally && haveBallot;
    }
};
Election vote;
vec4_t accent = { .96f, .78f, .38f, 1.f };
vec4_t subdued = { .72f, .76f, .78f, 1.f };
vec4_t stripe = { .55f, .6f, .63f, .065f };
vec4_t focusColor = { .70f, .76f, .76f, .19f };

bool integerArg(int arg, int low, int high, int& out) {
    const char* text = CG_Argv(arg);
    char* end;
    errno = 0;
    long parsed = strtol(text, &end, 10);
    if (errno || text == end || *end || parsed < low || parsed > high) return false;
    out = static_cast<int>(parsed);
    return true;
}

bool validMapName(const std::string& name) {
    return !name.empty() && name.size() + 9 < MAX_QPATH && name.front() != '.' && name.back() != '.' &&
        name.find("..") == std::string::npos &&
        name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.") == std::string::npos;
}

bool fileExists(const char* path) {
    fileHandle_t file = 0;
    int length = trap_FS_FOpenFile(path, &file, FS_READ);
    if (file) trap_FS_FCloseFile(file);
    return length > 0;
}

void readTitle(Candidate& map) {
    char path[MAX_QPATH];
    int n = snprintf(path, sizeof(path), "scripts/%s.arena", map.map.c_str());
    arenaInfo_t arena = {};
    if (n > 0 && n < static_cast<int>(sizeof(path)) && fileExists(path) &&
        CG_FindArenaInfo(path, map.map.c_str(), &arena) && arena.longname[0]) {
        char title[sizeof(arena.longname)];
        Q_strncpyz(title, arena.longname, sizeof(title));
        Q_CleanStr(title);
        map.title = title;
    }
    if (map.title.empty()) map.title = map.map;
}

void orderList() {
    vote.order.resize(vote.maps.size());
    for (int id = 0; id < static_cast<int>(vote.order.size()); ++id) vote.order[id] = id;
    std::sort(vote.order.begin(), vote.order.end(), [](int a, int b) {
        const Candidate& left = vote.maps[a];
        const Candidate& right = vote.maps[b];
        if (vote.byPoints && left.points != right.points) return left.points > right.points;
        int names = Q_stricmp(left.title.c_str(), right.title.c_str());
        return names ? names < 0 : a < b;
    });
    if (vote.selected < 0 && !vote.order.empty()) vote.selected = vote.order[0];
}

void scroll(int delta) {
    const int last = std::max(0, static_cast<int>(vote.order.size()) - visibleRows);
    vote.offset = std::min(last, std::max(0, vote.offset + delta));
}

rectDef_t area(float x, float y, float w, float h) {
    rectDef_t r = { x + cgs.wideXoffset, y, w, h };
    return r;
}

void drawLabel(float x, float y, const std::string& value, float width, vec4_t color, float scale = .21f) {
    std::string label = value;
    if (CG_Text_Width_Ext(label.c_str(), scale, 0, &cgs.media.limboFont2) > width) {
        int ellipsis = CG_Text_Width_Ext("...", scale, 0, &cgs.media.limboFont2);
        while (!label.empty() && CG_Text_Width_Ext(label.c_str(), scale, 0, &cgs.media.limboFont2) > width - ellipsis)
            label.pop_back();
        label += "...";
    }
    CG_Text_Paint_Ext(x + cgs.wideXoffset, y, scale, scale, color, label.c_str(), 0, 0, 0, &cgs.media.limboFont2);
}

void window(float x, float y, float w, float h, const char* title) {
    rectDef_t r = area(x, y, w, h);
    CG_PanelButtonsRender_Window_Ext(&r, title, 0, 16, .21f, 13);
}

void button(rectDef_t r, const char* label) {
    CG_PanelButtonsRender_Button_Ext(&r, label);
}

bool inside(rectDef_t r) { return BG_CursorInRect(&r) != 0; }
rectDef_t navButton(bool tabs) { return tabs ? area(319, 361, 75, 12) : area(502, 450, 60, 16); }
rectDef_t prevButton() { return area(18, 328, 48, 17); }
rectDef_t nextButton() { return area(295, 328, 48, 17); }
rectDef_t sortButton() { return area(18, 53, 162, 16); }
rectDef_t clearButton() { return area(552, 323, 70, 18); }
rectDef_t rankButton(int i) { return area(366, 207 + i * 18, 256, 17); }

void queueBallot(const std::vector<int>& ids) {
    vote.ballot = ids;
    vote.submitting = true;
    vote.failed = false;
    vote.attempts = 0;
    vote.retryAt = 0;
}

void transmitBallot() {
    std::string message = va("mapvote %i", vote.epoch);
    for (int id : vote.ballot) message += va(" %i", id);
    trap_SendClientCommand(message.c_str());
    vote.lastSent = vote.ballot;
    ++vote.attempts;
    vote.retryAt = cg.time + 1800;
}

void assignRank(int rank) {
    if (vote.selected < 0 || rank > static_cast<int>(vote.ballot.size())) return;
    std::vector<int> ids = vote.ballot;
    auto old = std::find(ids.begin(), ids.end(), vote.selected);
    if (old != ids.end()) {
        const int from = static_cast<int>(old - ids.begin());
        if (from == rank && !(vote.flags & 4)) return;
        ids.erase(old);
        if (from != rank) ids.insert(ids.begin() + std::min(rank, static_cast<int>(ids.size())), vote.selected);
    } else if (rank == static_cast<int>(ids.size())) {
        ids.push_back(vote.selected);
    } else {
        ids[rank] = vote.selected;
    }
    queueBallot(ids);
}

void drawPreview(Candidate& map) {
    if (!map.previewLoaded) {
        map.previewLoaded = true;
        for (const char* suffix : { "", "_cc", "_small" }) {
            std::string path = "levelshots/" + map.map + suffix;
            if (path.size() >= MAX_QPATH) continue;
            map.preview = trap_R_RegisterShaderNoMip(path.c_str());
            if (map.preview) break;
        }
    }
    rectDef_t r = area(366, 54, 256, 98);
    if (map.preview) {
        CG_DrawPicST(r.x, r.y, r.w, r.h, 0, .24f, 1, .76f, map.preview);
    } else {
        CG_FillRect(r.x, r.y, r.w, r.h, stripe);
        drawLabel(407, 106, "No preview available", 208, subdued);
    }
    drawLabel(367, 168, map.title, 255, colorWhite, .26f);
    drawLabel(367, 183, map.age < 0 ? "No recorded play" : va("Last played %i map%s ago", map.age, map.age == 1 ? "" : "s"), 254, subdued);
}
} // namespace

bool CG_MapVote_Enabled() {
    return cgs.gametype == GT_WOLF_MAPVOTE || (cgs.gametype == GT_WOLF_TDM && (cgs.tdmFlags & 8)) ||
           (cgs.gametype == GT_WOLF_DM && (cgs.dmFlags & 16384));
}

void CG_MapVote_Reset() { vote = Election(); }

// The engine flood limiter can discard adjacent reliable commands before they reach qagame.
bool CG_MapVote_Request() {
    if (!CG_MapVote_Enabled()) return false;
    const bool cycleChanged = vote.configuredCycleLimit != cgs.xpCycleLimit && !vote.submitting;
    if (vote.ready() && !vote.submitting && !cycleChanged) return false;
    // Leave room between map commands and the existing intermission statistics queries.
    if (cgs.dbLastRequestTime && cg.time - cgs.dbLastRequestTime < 1100) return true;
    if (!vote.ready() || cycleChanged) {
        if (cg.time >= vote.nextRequest) {
            trap_SendClientCommand(cgs.xpCycleLimit > 0 ? "immaplist xp" : "immaplist");
            vote.nextRequest = cg.time + 2500;
            cgs.dbLastRequestTime = cg.time;
        }
    } else if (cg.time >= vote.retryAt) {
        if (vote.attempts < 4) {
            transmitBallot();
        } else {
            // Recover the authoritative ballot and let the player deliberately try again.
            vote.ballot = vote.confirmed;
            vote.submitting = false;
            vote.failed = true;
            trap_SendClientCommand(va("imvotetally %i", vote.epoch));
        }
        cgs.dbLastRequestTime = cg.time;
    }
    return true;
}

qboolean CG_MapVote_ServerCommand(const char* cmd) {
    const bool begin = !Q_stricmp(cmd, "mvbegin");
    const bool items = !Q_stricmp(cmd, "mvitems");
    const bool tally = !Q_stricmp(cmd, "mvtally");
    const bool own = !Q_stricmp(cmd, "mvown");
    if (!begin && !items && !tally && !own) return qfalse;
    if (!cgs.dbShowing || !CG_MapVote_Enabled()) return qtrue;
    int epoch;
    int argc = trap_Argc();
    if (argc < 2 || !integerArg(1, 1, INT_MAX, epoch)) return qtrue;
    if (begin) {
        int flags, minAge, count;
        if ((argc != 6 && argc != 8) || !integerArg(2, 0, INT_MAX, flags) || !integerArg(3, -1, INT_MAX, minAge) ||
            !integerArg(4, 0, maxCandidates, count)) return qtrue;
        const char* percent = CG_Argv(5);
        char* end;
        float ready = strtof(percent, &end);
        if (end == percent || *end || !std::isfinite(ready) || ready < 0 || ready > 100) return qtrue;
        vote = Election();
        vote.epoch = epoch;
        vote.flags = flags;
        vote.minAge = minAge;
        vote.readyPercent = ready;
        vote.configuredCycleLimit = cgs.xpCycleLimit;
        if (argc == 8) {
            int position, limit;
            if (integerArg(7, 1, INT_MAX, limit) && integerArg(6, 1, limit, position)) {
                vote.xpCycleMap = position;
                vote.xpCycleLimit = limit;
            }
        }
        vote.maps.resize(count);
        vote.nextRequest = cg.time + 2500;
    } else if (epoch == vote.epoch) {
        int count = static_cast<int>(vote.maps.size());
        if (items) {
            int start;
            if (argc < 5 || (argc - 3) % 2 || !integerArg(2, 0, count - 1, start) ||
                start != vote.received || start + (argc - 3) / 2 > count) return qtrue;
            for (int arg = 3; arg < argc; arg += 2) {
                Candidate& map = vote.maps[vote.received];
                map.map = CG_Argv(arg);
                if (!validMapName(map.map) || !integerArg(arg + 1, -1, INT_MAX, map.age)) return qtrue;
                readTitle(map);
                ++vote.received;
            }
        } else if (tally) {
            if (argc != count + 2 || vote.received != count) return qtrue;
            for (int i = 0; i < count; ++i) {
                if (!integerArg(i + 2, 0, MAX_CLIENTS * 3, vote.maps[i].points)) return qtrue;
            }
            vote.haveTally = true;
            orderList();
        } else {
            if (argc - 2 > ((vote.flags & 4) ? 3 : 1)) return qtrue;
            std::vector<int> ids;
            for (int i = 2; i < argc; ++i) {
                int id;
                if (!integerArg(i, 0, count - 1, id) || std::find(ids.begin(), ids.end(), id) != ids.end()) return qtrue;
                ids.push_back(id);
            }
            vote.confirmed = ids;
            if (!vote.submitting) {
                vote.ballot.swap(ids);
            } else if (vote.attempts && vote.lastSent == ids && vote.ballot == ids) {
                vote.submitting = false;
            }
            vote.haveBallot = true;
        }
    }
    return qtrue;
}

void CG_MapVote_DrawTab(bool tabs) {
    if (CG_MapVote_Enabled()) {
        rectDef_t r = navButton(tabs);
        button(r, "MAP VOTE");
        if (cgs.dbMode == 3) CG_FillRect(r.x, r.y + r.h - 1, r.w, 1, accent);
    }
}

void CG_MapVote_Draw() {
    window(10, 4, 620, 22, "VOTE FOR THE NEXT MAP");
    window(10, 32, 342, 321, "AVAILABLE MAPS");
    window(358, 32, 272, 321, "MAP PREVIEW");
    if (vote.xpCycleMap > 0 && vote.configuredCycleLimit == cgs.xpCycleLimit) {
        bool lastMap = vote.xpCycleMap == vote.xpCycleLimit;
        drawLabel(367, 323, va(lastMap ? "XP resets next map (%d/%d)" : "XP cycle: map %d of %d",
                              vote.xpCycleMap, vote.xpCycleLimit), 252, lastMap ? accent : subdued, .19f);
    }
    vote.drawn.clear();
    if (!vote.ready() || vote.maps.empty()) {
        drawLabel(20, 72, vote.ready() ? "No eligible maps. Normal rotation will continue." : "Requesting maps...", 324, colorWhite);
        return;
    }
    button(sortButton(), vote.byPoints ? "Sort: votes" : "Sort: name");
    drawLabel(221, 65, "Points", 56, subdued);
    drawLabel(296, 65, "Rank", 46, subdued);
    for (int row = 0; row < visibleRows && vote.offset + row < static_cast<int>(vote.order.size()); ++row) {
        int id = vote.order[vote.offset + row];
        vote.drawn.push_back(id);
        const Candidate& map = vote.maps[id];
        int y = firstRowY + row * rowHeight;
        rectDef_t r = area(16, y, 329, rowHeight-1);
        if (id == vote.selected || inside(r)) CG_FillRect(r.x, r.y, r.w, r.h, focusColor);
        else if (!(row % 2)) CG_FillRect(r.x, r.y, r.w, r.h, stripe);
        if (id == vote.selected) CG_FillRect(r.x, r.y, 2, r.h, accent);
        drawLabel(22, y + 12, map.title, 194, colorWhite);
        drawLabel(225, y + 12, va("%d", map.points), 43, subdued);
        auto it = std::find(vote.ballot.begin(), vote.ballot.end(), id);
        if (it != vote.ballot.end()) drawLabel(302, y + 12, va("#%d", static_cast<int>(it-vote.ballot.begin()) + 1), 35, accent);
    }
    if (vote.offset) button(prevButton(), "PREV");
    if (vote.offset + visibleRows < static_cast<int>(vote.order.size())) button(nextButton(), "NEXT");
    drawLabel(129, 340, va("%d-%d / %d", vote.offset + 1, vote.offset + static_cast<int>(vote.drawn.size()),
                     static_cast<int>(vote.order.size())), 132, subdued);
    drawPreview(vote.maps[vote.selected]);
    bool weighted = (vote.flags & 4) != 0;
    drawLabel(367, 201, weighted ? "Assign map to a rank" : "Your vote", 252, subdued);
    const int ranks = weighted ? 3 : 1;
    for (int rank = 0; rank < ranks; ++rank) {
        const bool filled = rank < static_cast<int>(vote.ballot.size());
        rectDef_t r = rankButton(rank);
        if (rank <= static_cast<int>(vote.ballot.size())) button(r, NULL);
        std::string name = filled ? vote.maps[vote.ballot[rank]].title : weighted ? "Choose map" : "Vote for selected map";
        drawLabel(371, r.y+12, weighted ? va("#%d", rank+1) : "", 24, accent);
        drawLabel(weighted ? 398 : 375, r.y+12, name, weighted ? 171 : 241,
             rank <= static_cast<int>(vote.ballot.size()) ? colorWhite : subdued);
        if (weighted) drawLabel(581, r.y+12, rank == 2 ? "1 pt" : va("%d pts", 3-rank), 40, subdued, .18f);
    }
    drawLabel(367, 281, vote.minAge < 0 ? "Immediate repeats allowed" : va("Minimum map age: %d", vote.minAge), 252, subdued, .19f);
    drawLabel(367, 295, (vote.flags & 1) ? "Ties: least recently played first" : "Ties: most recently played first", 252, subdued, .19f);
    if (vote.flags & 2) drawLabel(367, 309, va("Early finish: %g%% must vote", vote.readyPercent), 252, subdued, .19f);
    drawLabel(367, 336, vote.submitting ? "Sending vote..." : vote.failed ? "Vote unconfirmed. Try again." : vote.ballot.empty() ? "No vote cast" : "Vote recorded", 178, vote.ballot.empty() ? subdued : accent);
    if (!vote.ballot.empty()) button(clearButton(), "CLEAR");
}

bool CG_MapVote_Key(int key, bool tabs) {
    if (!CG_MapVote_Enabled() || BG_PanelButtons_GetFocusButton()) return false;
    if (key == K_MOUSE1 && inside(navButton(tabs))) { cgs.dbMode = 3; return true; }
    if (cgs.dbMode != 3 || !vote.ready() || vote.maps.empty()) return false;
    if (inside(area(10, 32, 342, 321))) {
        if (key == K_MWHEELUP || key == K_MWHEELDOWN) { scroll(key == K_MWHEELUP ? -3 : 3); return true; }
    }
    if (key != K_MOUSE1) return false;
    if (inside(sortButton())) {
        vote.byPoints = !vote.byPoints;
        orderList();
        vote.offset = 0;
        return true;
    }
    if (inside(prevButton()) || inside(nextButton())) {
        scroll(inside(prevButton()) ? -visibleRows : visibleRows);
        return true;
    }
    for (int row = 0; row < static_cast<int>(vote.drawn.size()); ++row) {
        if (inside(area(16, firstRowY + row*rowHeight, 329, rowHeight))) {
            // Use the last rendered row. A tally update can reorder the backing list before input arrives.
            vote.selected = vote.drawn[row];
            return true;
        }
    }
    for (int rank = 0; rank < ((vote.flags & 4) ? 3 : 1); ++rank) {
        if (inside(rankButton(rank))) { assignRank(rank); return true; }
    }
    if (!vote.ballot.empty() && inside(clearButton())) {
        queueBallot({});
        return true;
    }
    return false;
}
