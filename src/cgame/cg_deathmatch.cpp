#include "hud_runtime.h"
#include <bgame/impl.h>
#undef min
#undef max
#include <algorithm>

void CG_ParseDeathmatchInfo(const char *info) {
    if (cgs.gametype == GT_WOLF_TDM) {
        cg.teamScores[0] = atoi(Info_ValueForKey(info, "tdmAxis"));
        cg.teamScores[1] = atoi(Info_ValueForKey(info, "tdmAllies"));
        cgs.tdmLimit = atoi(Info_ValueForKey(info, "tdmLimit"));
        cgs.tdmFlags = atoi(Info_ValueForKey(info, "tdmFlags"));
        cgs.tdmBonus = atoi(Info_ValueForKey(info, "tdmBonus"));
    } else if (cgs.gametype == GT_WOLF_DM) {
        cgs.dmLimit = atoi(Info_ValueForKey(info, "dmLimit"));
        cgs.dmFlags = atoi(Info_ValueForKey(info, "dmFlags"));
        const char *winner = Info_ValueForKey(info, "dmWinner");
        cgs.dmWinner = *winner ? atoi(winner) : -1;
        cgs.dmWinnerFrags = atoi(Info_ValueForKey(info, "dmWinnerFrags"));
        Q_strncpyz(cgs.dmWinnerName, Info_ValueForKey(info, "dmWinnerName"), sizeof(cgs.dmWinnerName));
    }
}

void CG_DeathmatchInfo_f() {
    if (cgs.gametype == GT_WOLF_TDM) {
        CG_Printf("Team Deathmatch   Axis %d   Allies %d\n", cg.teamScores[0], cg.teamScores[1]);
        CG_Printf("Scoring: %s. Target: %d. Objective bonus: %d.\n",
                  cgs.tdmFlags & 1 ? "one point per enemy frag" : "skill XP", cgs.tdmLimit, cgs.tdmBonus);
        CG_Printf("Timelimit ending: %s. Map vote: %s. Self-kill: %s. Artillery: %s.\n",
                  cgs.tdmFlags & 16 ? "on" : "off", cgs.tdmFlags & 8 ? "on" : "off",
                  cgs.tdmFlags & 2 ? "off" : "on", cgs.tdmFlags & 4 ? "off" : "on");
    } else if (cgs.gametype == GT_WOLF_DM) {
        CG_Printf("Deathmatch   Individual frags   Limit: %d   Map vote: %s\n", cgs.dmLimit,
                  cgs.dmFlags & 16384 ? "on" : "off");
    }
}

const char *CG_DeathmatchResult() {
    if (cgs.gametype == GT_WOLF_DM) {
        if (cgs.dmWinner < 0 || cgs.dmWinner >= MAX_CLIENTS)
            return "NO INDIVIDUAL WINNER";
        const char *name = cgs.dmWinnerName[0] ? cgs.dmWinnerName : cgs.clientinfo[cgs.dmWinner].name;
        return va("%s^7 wins  /  %d %s", name, cgs.dmWinnerFrags, cgs.dmWinnerFrags == 1 ? "frag" : "frags");
    }
    const int winner = atoi(Info_ValueForKey(CG_ConfigString(CS_MULTI_MAPWINNER), "winner"));
    return va("%s   Axis %d  /  Allies %d",
              winner == 0   ? "AXIS WIN!"
              : winner == 1 ? "ALLIES WIN!"
                            : "TIE",
              cg.teamScores[0], cg.teamScores[1]);
}

namespace {
void label(float x, float y, float scale, const char *str, vec4_t color, float maxWidth = 0.f) {
    fontInfo_t *font = &cgs.media.limboFont1;
    const int width = CG_Text_Width_Ext(str, scale, 0, font);
    const float sx = maxWidth > 0 && width > maxWidth ? scale * maxWidth / width : scale;
    CG_Text_Paint_Ext(x, y, sx, scale, color, str, 0, 0, 0, font);
}

void rightLabel(float x, float y, float scale, const char *str, vec4_t color) {
    const int width = CG_Text_Width_Ext(str, scale, 0, &cgs.media.limboFont1);
    label(x - width, y, scale, str, color);
}

bool spectator(const score_t *s) { return cgs.clientinfo[s->client].team == TEAM_SPECTATOR; }

const char *countdown() {
    const int seconds =
        std::max(0, static_cast<int>(cgs.timelimit * 60) - (cg.time - cgs.levelStartTime) / 1000);
    return va("%d:%02d", seconds / 60, seconds % 60);
}
} // namespace

void CG_DrawDeathmatchHUD() {
    XmodHud::ComponentScope hudScope("deathmatch");
    if ((cgs.gametype != GT_WOLF_TDM && cgs.gametype != GT_WOLF_DM) || cgs.gamestate != GS_PLAYING ||
        cg.showGameView || cgs.autoMapExpanded)
        return;
    vec4_t back = {.045f, .055f, .065f, .82f};
    vec4_t red = {.81f, .33f, .28f, 1.f};
    vec4_t blue = {.40f, .65f, .87f, 1.f};
    const float screenWidth = Ccg_WideX(SCREEN_WIDTH);
    if (cgs.gametype == GT_WOLF_DM) {
        if (cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR)
            return;
        const char *text = cgs.dmLimit > 0
                               ? va("Frags   %d / %d", cg.snap->ps.persistant[PERS_DM_FRAGS], cgs.dmLimit)
                               : va("Frags   %d", cg.snap->ps.persistant[PERS_DM_FRAGS]);
        const float width = CG_Text_Width_Ext(text, .23f, 0, &cgs.media.limboFont1) + 18.f;
        const float x = (screenWidth - width) * .5f;
        CG_FillRect(x, 6, width, 16, back);
        label(x + 9, 18, .23f, text, colorWhite);
        return;
    }
    const bool right = cg_TDMScorePos.integer == 1;
    const float width = right ? 112.f : 180.f;
    const float x = right ? screenWidth - width - 6.f : (screenWidth - width) * .5f;
    const float y = right ? 6.f : 5.f;
    const float column = right ? width : width * .5f;
    CG_FillRect(x, y, width, right ? 48.f : 32.f, back);
    label(x + 5, y + 10, .16f,
          cgs.tdmLimit > 0 ? va("TDM   /   FIRST TO %d", cgs.tdmLimit) : "TEAM DEATHMATCH", colorWhite,
          width - 10);
    for (int i = 0; i < 2; ++i) {
        const float left = x + (right ? 0 : i * column);
        const float top = y + 13 + (right ? i * 16 : 0);
        const float fraction =
            cgs.tdmLimit > 0 ? Com_Clamp(0, 1, cg.teamScores[i] / static_cast<float>(cgs.tdmLimit)) : 0;
        CG_FillRect(left + 3, top + 14, (column - 6) * fraction, 2, i ? blue : red);
        label(left + 5, top + 11, .21f, i ? "ALLIES" : "AXIS", i ? blue : red);
        rightLabel(left + column - 5, top + 11, .23f, va("%d", cg.teamScores[i]), colorWhite);
    }
}

int CG_DrawTDMHeading(int x, int y, int width, float fade) {
    vec4_t back = {.10f, .13f, .14f, .92f * fade};
    vec4_t ink = {.91f, .93f, .94f, fade};
    const bool ended = cg.snap->ps.pm_type == PM_INTERMISSION;
    CG_FillRect(x, y, width, 37, back);
    label(x + 6, y + 14, .25f, ended ? CG_DeathmatchResult() : "TEAM DEATHMATCH", ink, width * .70f);
    rightLabel(x + width - 6, y + 14, .19f, cgs.rawmapname, ink);
    const char *rule = (cgs.tdmFlags & 1) ? "Frag scoring" : "XP scoring";
    label(x + 6, y + 30, .20f, cgs.tdmLimit > 0 ? va("%s    /    First to %d", rule, cgs.tdmLimit) : rule,
          ink);
    if (!ended && (cgs.tdmFlags & 16) && cgs.timelimit > 0)
        rightLabel(x + width - 6, y + 30, .20f, va("Time left   %s", countdown()), ink);
    return y + 40;
}

void CG_DrawDeathmatchStandings(float fade) {
    const score_t *rows[MAX_CLIENTS];
    int count = 0;
    for (int i = 0; i < cg.numScores && count < MAX_CLIENTS; ++i) {
        const score_t *s = &cg.scores[i];
        if (s->client >= 0 && s->client < MAX_CLIENTS && cgs.clientinfo[s->client].infoValid)
            rows[count++] = s;
    }
    std::sort(rows, rows + count, [](const score_t *a, const score_t *b) {
        if (spectator(a) != spectator(b))
            return !spectator(a);
        if (!spectator(a) && a->score != b->score)
            return a->score > b->score;
        return a->client < b->client;
    });

    const bool ended = cg.snap->ps.pm_type == PM_INTERMISSION;
    const bool split = count > (ended ? 19 : 23);
    const int perColumn = split ? (count + 1) / 2 : count;
    const float width = split ? 616.f : 432.f;
    const float x = (640.f - width) * .5f + cgs.wideXoffset;
    const float y = ended || split ? 5.f : 38.f;
    const float bottom = ended ? 357.f : 470.f;
    const float pitch = std::min(17.f, (bottom - y - 51) / std::max(1, perColumn));
    const float scale = std::min(.23f, pitch * .0185f);
    const float gap = 6.f;
    const float column = split ? (width - gap) * .5f : width;
    vec4_t panel = {.045f, .055f, .065f, .90f * fade};
    vec4_t header = {.18f, .23f, .23f, .95f * fade};
    vec4_t ink = {.93f, .93f, .91f, fade};
    vec4_t muted = {.71f, .76f, .76f, fade};
    vec4_t stripe = {.58f, .68f, .69f, .09f * fade};
    vec4_t selected = {.71f, .64f, .35f, .30f * fade};
    CG_FillRect(x, y, width, 47 + std::max(1, perColumn) * pitch, panel);
    label(x + 7, y + 16, .27f, ended ? CG_DeathmatchResult() : "DEATHMATCH", ink, width * .68f);
    rightLabel(x + width - 7, y + 16, .20f, cgs.rawmapname, muted);
    label(x + 7, y + 30, .18f,
          cgs.dmLimit > 0 ? va("Individual standings   /   First to %d %s", cgs.dmLimit,
                               cgs.dmLimit == 1 ? "frag" : "frags")
                          : "Individual standings",
          muted);
    if (!ended && cgs.timelimit > 0)
        rightLabel(x + width - 7, y + 30, .18f, va("Time left   %s", countdown()), muted);
    for (int c = 0; c < (split ? 2 : 1); ++c) {
        float left = x + c * (column + gap);
        CG_FillRect(left, y + 33, column, 13, header);
        label(left + 4, y + 43, .18f, "Rank", ink);
        label(left + 40, y + 43, .18f, "Player", ink);
        rightLabel(left + column - 51, y + 43, .18f, "Frags", ink);
        rightLabel(left + column - 6, y + 43, .18f, "Ping", ink);
    }
    int rank = 0;
    for (int i = 0; i < count; ++i) {
        const score_t *s = rows[i];
        const float left = x + (i / perColumn) * (column + gap);
        const float row = y + 47 + (i % perColumn) * pitch;
        const float baseline = row + pitch * .81f;
        const bool spec = spectator(s);
        if (s->client == cg.clientNum || (i & 1) == 0)
            CG_FillRect(left, row, column, pitch, s->client == cg.clientNum ? selected : stripe);
        if (!spec && (i == 0 || s->score != rows[i - 1]->score))
            rank = i + 1;
        label(left + 4, baseline, scale, spec ? "SPEC" : va("%d", rank), muted);
        label(left + 40, baseline, scale, cgs.clientinfo[s->client].name, ink, column - 125);
        rightLabel(left + column - 51, baseline, scale, spec ? "-" : va("%d", s->score), ink);
        rightLabel(left + column - 6, baseline, scale, s->ping < 0 ? "-" : va("%d", s->ping), muted);
    }
}
