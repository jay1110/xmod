// cg_scoreboard -- draw the scoreboard on top of the game screen

#include <bgame/impl.h> 

// Ping thresholds for color coding
#define PING_THRESHOLD_GOOD		100		// 0-99: Green
#define PING_THRESHOLD_AVERAGE	251		// 100-250: Yellow, 251+: Red

vec4_t clrUiBack = { .015f, .025f, .04f, .92f };
vec4_t clrUiBar = { .10f, .15f, .20f, .95f };

// Modern scoreboard colors
static vec4_t classicBack = { 0.f, 0.f, 0.f, .6f };
static vec4_t classicBar = { .16f, .2f, .17f, .8f };

vec4_t clrAxisRed = { 0.8f, 0.2f, 0.2f, 1.0f };
vec4_t clrAlliesBlue = { 0.2f, 0.4f, 0.8f, 1.0f };
vec4_t clrPingGreen = { 0.2f, 0.8f, 0.2f, 1.0f };
vec4_t clrPingYellow = { 0.9f, 0.9f, 0.2f, 1.0f };
vec4_t clrPingRed = { 0.9f, 0.2f, 0.2f, 1.0f };

/*
=================
CG_DrawFlag

Draw a country flag at the specified position

All flags are stored in one single image where they are aligned
into a grid of 16x16 fields. Each flag has an id number starting
with 0 at the top left corner and ending with 255 in the bottom right
corner. Client's flag id is stored in the "u" field of configstrings.

Returns qtrue if the flag was drawn
=================
*/
static qboolean CG_DrawFlag(float x, float y, float fade, int clientNum, float size = 14.f) {
	int client_flag = atoi(Info_ValueForKey(CG_ConfigString(clientNum + CS_PLAYERS), "u"));  // uci

	if (client_flag >= 0 && client_flag < MAX_COUNTRY_NUM) {
		const int flag_size = 32;  // dimensions of a single flag
		const int all_flags = 512; // dimensions of the picture containing all flags

		float alpha[4] = { 1.f, 1.f, 1.f, fade };
		float x1       = (float)((client_flag * flag_size) % all_flags);
		float y1       = (float)(floor((client_flag * flag_size) / all_flags) * flag_size);
		float x2       = x1 + flag_size;
		float y2       = y1 + flag_size;

		trap_R_SetColor(alpha);

		CG_DrawPicST(x, y, size, size, x1 / all_flags, y1 / all_flags, x2 / all_flags, y2 / all_flags, cgs.media.countryFlags);

		trap_R_SetColor(NULL);
		return qtrue;
	}
	return qfalse;
}

#define INFO_LINE_HEIGHT 30

const char* WM_TimeToString( float msec ) {
	int mins, seconds, tens;

	seconds = int(msec / 1000);
	mins = seconds / 60;
	seconds -= mins * 60;
	tens = seconds / 10;
	seconds -= tens * 10;

	return va( "%i:%i%i", mins, tens, seconds );
}

static int WM_DrawInfoLine( int x, int y, float fade ) {
	int w, defender, winner;
	const char *s;
	vec4_t tclr =	{ 0.6f,		0.6f,		0.6f,		1.0f };

	if ( cg.snap->ps.pm_type != PM_INTERMISSION ) {
		return y;
	}

	w = 360;
//	CG_DrawPic( 320 - w/2, y, w, INFO_LINE_HEIGHT, trap_R_RegisterShaderNoMip( "ui/assets/mp_line_strip.tga" ) );

	s = CG_ConfigString( CS_MULTI_INFO );
	defender = atoi( Info_ValueForKey( s, "defender" ) );

	s = CG_ConfigString( CS_MULTI_MAPWINNER );
	winner = atoi( Info_ValueForKey( s, "winner" ) );

	if ( cgs.currentRound ) {
		// first round
		s = va( CG_TranslateString( "CLOCK IS NOW SET TO %s!" ), WM_TimeToString( cgs.nextTimeLimit * 60.f * 1000.f ) );
	}
	else {
		// second round
		if ( !defender ) {
			if ( winner != defender )
				s = "ALLIES SUCCESSFULLY BEAT THE CLOCK!";
			else
				s = "ALLIES COULDN'T BEAT THE CLOCK!";
		}
		else {
			if ( winner != defender )
				s = "AXIS SUCCESSFULLY BEAT THE CLOCK!";
			else
				s = "AXIS COULDN'T BEAT THE CLOCK!";
		}

		s = CG_TranslateString( s );
	}

	CG_FillRect( 320 + cgs.wideXoffset - w/2, y, w, 20, cg_uiStyle.integer ? clrUiBar : classicBar );
	CG_DrawRect_FixedBorder( 320 + cgs.wideXoffset - w/2, y, w, 20, 1, colorBlack );

	w = CG_Text_Width_Ext( s, 0.25f, 0, cg_uiStyle.integer ? &cgs.media.scoreboardFont : &cgs.media.limboFont1 );

	CG_Text_Paint_Ext( 320 + cgs.wideXoffset - w*0.5f, y + 15, 0.25f, 0.25f, tclr, s, 0, 0, 0, cg_uiStyle.integer ? &cgs.media.scoreboardFont : &cgs.media.limboFont1 );
//	CG_DrawSmallString( 320 - w/2, ( y + INFO_LINE_HEIGHT / 2 ) - SMALLCHAR_HEIGHT / 2, s, fade );
	return y + INFO_LINE_HEIGHT + 6;
}

// Order each team independently using the current scoreboard sort. Unassigned
// clients can occur while connecting and still need a visible row.
static team_t rosterTeam(const score_t *score) {
	const int team = cgs.clientinfo[score->client].team;
	return team == TEAM_AXIS || team == TEAM_ALLIES ? (team_t)team : TEAM_SPECTATOR;
}

static const char *rosterTeamName(team_t team) {
	switch (team) {
	case TEAM_AXIS: return CG_TranslateString("AXIS");
	case TEAM_ALLIES: return CG_TranslateString("ALLIES");
	default: return CG_TranslateString("SPECTATORS");
	}
}

static const float *rosterAccent(team_t team) {
	static const vec4_t neutral = { .61f, .65f, .68f, 1.f };
	return team == TEAM_AXIS ? clrAxisRed : team == TEAM_ALLIES ? clrAlliesBlue : neutral;
}

static int collectRoster(score_t **ordered) {
	int count = 0;
	for (int team = TEAM_AXIS; team <= TEAM_SPECTATOR; ++team) {
		cg.teamPlayers[team] = 0;
		for (int i = 0; i < cg.numScores; ++i) {
			score_t *score = &cg.scores[i];
			if (rosterTeam(score) == team) {
				ordered[count++] = score;
				++cg.teamPlayers[team];
			}
		}
	}
	return count;
}

// Prefer a clean break between squads. An unbalanced team can continue on
// the next column, using exactly the same player row and statistics.
static int nextColumn(score_t *const *rows, int begin, int count, int columnsLeft) {
	if (columnsLeft == 1 || count - begin < 2) return count;
	const int target = (count - begin + columnsLeft - 1) / columnsLeft;
	int cut = begin + target;
	int best = 999;
	for (int i = begin + 1; i < count; ++i) {
		const int split = rosterTeam(rows[i-1]) == rosterTeam(rows[i]) ? 2 : 0;
		const int cost = abs(i - begin - target) + split;
		if (cost < best) {
			best = cost;
			cut = i;
		}
	}
	return cut;
}

static void rosterText(float x, float baseline, float scale, const char *label,
                       const float *color, fontInfo_t *font, float width, bool right = false) {
	int ink = CG_Text_Width_Ext(label, scale, 0, font);
	const float sx = ink > width && ink > 0 ? scale * width / ink : scale;
	if (right) x += width - (ink > width ? width : ink);
	vec4_t tint;
	Vector4Copy(color, tint);
	CG_Text_Paint_Ext(x, baseline, sx, scale, tint, label, 0, 0, 0, font);
}

// Match information occupies two lines so the full roster gets the remaining height.
static int drawMatchHeader(int x, int y, int width, float fade) {
	if (cgs.gametype == GT_WOLF_TDM) return CG_DrawTDMHeading(x,y,width,fade);
	vec4_t title = { .97f, .97f, .95f, fade };
	vec4_t muted = { .79f, .83f, .86f, fade };
	vec4_t accent = { .89f, .69f, .32f, fade };
	const bool debrief = cg.snap->ps.pm_type == PM_INTERMISSION;
	fontInfo_t *font = &cgs.media.scoreboardFont;
	const char *heading = "MATCH STANDINGS";
	const int winner = debrief ? atoi(Info_ValueForKey(CG_ConfigString(CS_MULTI_MAPWINNER),"winner")) : -1;
	if (debrief) heading = winner < 0 ? "TIE" : winner ? "ALLIES WIN!" : "AXIS WIN!";
	CG_FillRect(x,y,width,40,clrUiBack);
	CG_FillRect(x,y+39,width,1,accent);
	rosterText(x+5,y+16,.30f,CG_TranslateString(heading),title,font,width*.33f);
	const char *server = CG_ConfigString(CS_SERVERINFO);
	rosterText(x+width*.35f,y+16,.23f,Info_ValueForKey(server,"sv_hostname"),title,font,width*.39f);
	int players = 0;
	for (int client = 0; client < MAX_CLIENTS; ++client)
		if (cgs.clientinfo[client].infoValid) ++players;
	if (debrief && winner >= 0) {
		const char *flag = winner ? "ui/assets/portraits/allies_win_flag.tga" : "ui/assets/portraits/axis_win_flag.tga";
		CG_DrawPic(x+width-58,y+1,54,36,trap_R_RegisterShaderNoMip(flag));
	} else {
		rosterText(x+width*.75f,y+16,.23f,va("%s  %d/%d",CG_TranslateString("PLAYERS"),players,
		           atoi(Info_ValueForKey(server,"sv_maxclients"))),accent,font,width*.25f-35,true);
	}
	rosterText(x+5,y+32,.21f,va("%s  %s",CG_TranslateString("MAP:"),cgs.rawmapname),muted,font,width*.33f);
	if (!debrief) {
		const int msec = (int)(cgs.timelimit * 60000) - (cg.time - cgs.levelStartTime);
		const char *time;
		if (cgs.gamestate == GS_WAITING_FOR_PLAYERS) time = CG_TranslateString("GAME STOPPED");
		else if (cgs.gamestate != GS_PLAYING) time = CG_TranslateString("WARMUP");
		else if (cgs.timelimit <= 0) time = "--";
		else if (msec < 0) time = CG_TranslateString("SUDDEN DEATH");
		else time = va("%s / %d:00",WM_TimeToString(msec),(int)cgs.timelimit);
		rosterText(x+width*.35f,y+32,.21f,va("%s  %s",CG_TranslateString("MISSION TIME:"),time),muted,font,width*.39f);
		const char *detail;
		if (cgs.gametype == GT_WOLF_LMS) {
			detail = va("%s %d   %s %d-%d",CG_TranslateString("ROUND"),cgs.currentRound+1,
			            CG_TranslateString("SCORE"),cg.teamWonRounds[1],cg.teamWonRounds[0]);
		} else {
			const int team = cgs.clientinfo[cg.snap->ps.clientNum].team;
			const int reinf = team == TEAM_AXIS || team == TEAM_ALLIES ? CG_CalculateReinfTime(qfalse) : 0;
			detail = va("%s  %s",CG_TranslateString("REINFORCE TIME:"),reinf > 0 ? va("%d",reinf) : "--");
		}
		rosterText(x+width*.75f,y+32,.21f,detail,muted,font,width*.25f-35,true);
	}
	return y + 45;
}

static qhandle_t rosterStatus(const clientInfo_t *ci, const score_t *score) {
	const bool teammate = cgs.clientinfo[cg.clientNum].team == ci->team;
	if (ci->team == TEAM_AXIS || ci->team == TEAM_ALLIES) {
		if (ci->powerups & ((1 << PW_REDFLAG) | (1 << PW_BLUEFLAG))) return cgs.media.objectiveShader;
		if (teammate && (ci->powerups & (1 << PW_OPS_DISGUISED))) return cgs.media.friendShader;
		if (score->respawnsLeft == -2 || (teammate && ci->health == -1)) return cgs.media.scoreEliminatedShader;
		if (teammate && ci->health == 0) return cgs.media.medicIcon;
	}
	return ci->muted ? cgs.media.mutedShader : 0;
}

// Each column has the same flexible name field followed by three numeric
// fields. The right edges are shared by the headings and the player rows.
struct rosterColumn_t {
	float x, width;
	float kd() const { return x + width * .61f; }
	float xp() const { return x + width * .76f; }
	float ping() const { return x + width * .88f; }
	float end() const { return x + width - 3; }
};

static void drawRosterHeading(const rosterColumn_t &col, float y, team_t team, float fade) {
	vec4_t text = { .83f, .86f, .89f, fade };
	vec4_t strip = { .11f, .15f, .18f, .96f * fade };
	CG_FillRect(col.x, y, col.width, 13, cg_uiStyle.integer ? strip : classicBar);
	CG_FillRect(col.x, y, 2, 13, rosterAccent(team));
	fontInfo_t *font = cg_uiStyle.integer ? &cgs.media.scoreboardFont : &cgs.media.limboFont1;
	rosterText(col.x + 5, y + 10, .21f, rosterTeamName(team), text, font, col.kd() - col.x - 8);
	if (team != TEAM_SPECTATOR) {
		const bool lms = cgs.gametype == GT_WOLF_LMS;
		if (!lms) rosterText(col.kd(), y+10, .18f, "K/D", text, font, col.xp()-col.kd()-2, true);
		rosterText(col.xp(), y+10, .18f, CG_TranslateString(lms ? "Score" : "XP"), text, font, col.ping()-col.xp()-2, true);
	}
	rosterText(col.ping(), y+10, .18f, CG_TranslateString("Ping"), text, font, col.end()-col.ping(), true);
}

static void drawRosterRow(const rosterColumn_t &col, float y, float pitch, int ordinal,
                          const score_t *score, float fade) {
	const clientInfo_t *ci = &cgs.clientinfo[score->client];
	const team_t team = rosterTeam(score);
	fontInfo_t *font = &cgs.media.limboFont2;
	const bool local = score->client == cg.snap->ps.clientNum;
	vec4_t back = { .11f, .16f, .19f, (ordinal % 2 ? .55f : .30f) * fade };
	if (!cg_uiStyle.integer) {
		if (team == TEAM_AXIS) Vector4Set(back, .31f, .12f, .12f, (ordinal % 2 ? .48f : .65f)*fade);
		if (team == TEAM_ALLIES) Vector4Set(back, .12f, .20f, .31f, (ordinal % 2 ? .48f : .65f)*fade);
	}
	if (local) Vector4Set(back, .45f, .34f, .15f, .65f * fade);
	CG_FillRect(col.x, y, col.width, pitch - .5f, back);

	const float icon = pitch < 15.f ? pitch - 1.f : 14.f;
	const float iconY = y + (pitch-icon)*.5f;
	float name = col.x + 4;
	if (cg_countryflags.integer && score->ping >= 0 && score->ping != 999 &&
	    CG_DrawFlag(name, iconY, fade, score->client, icon))
		name += icon + 2;
	const int viewerTeam = cg.snap->ps.persistant[PERS_TEAM];
	const bool showClass = team != TEAM_SPECTATOR &&
		(viewerTeam == TEAM_SPECTATOR || viewerTeam == ci->team || CG_mvMergedClientLocate(score->client));
	vec4_t white = { 1.f, 1.f, 1.f, fade };
	trap_R_SetColor(white);
	if (showClass && score->playerClass >= PC_SOLDIER && score->playerClass < NUM_PLAYER_CLASSES) {
		CG_DrawPic(name, iconY, icon, icon, cgs.media.limboClassButtons[score->playerClass]);
		name += icon + 2;
	}
	qhandle_t status = rosterStatus(ci, score);
	if (status) {
		CG_DrawPic(name, iconY, icon, icon, status);
		name += icon + 2;
	}
	trap_R_SetColor(NULL);

	const float scale = pitch < 13 ? pitch * .018f : .24f;
	const float baseline = y + pitch*.5f + CG_Text_Height_Ext("H",scale,0,font)*.5f;
	char player[128];
	Q_strncpyz(player, ci->name, sizeof(player));
	for (int skill = 0; skill < SK_NUM_SKILLS; ++skill) {
		for (int n = 0; n < ci->medals[skill]; ++n)
			Q_strcat(player, sizeof(player), va(" ^%c%c", COLOR_RED + skill, skillNames[skill][0]));
	}
	const bool connecting = score->ping < 0;
	const bool shoutcaster = team == TEAM_SPECTATOR && ci->shoutcaster;
	const float nameEnd = team == TEAM_SPECTATOR && !connecting && !shoutcaster ? col.ping() : col.kd();
	rosterText(name, baseline, scale, player, white, font, nameEnd-name-2);
	if (connecting || shoutcaster) {
		rosterText(col.kd(), baseline, scale, CG_TranslateString(shoutcaster ? "^3SHOUTCASTER" : "^2CONNECTING"),
		           white, font, col.end()-col.kd(), true);
		return;
	}

	if (team != TEAM_SPECTATOR) {
		if (cgs.gametype != GT_WOLF_LMS)
			rosterText(col.kd(), baseline, scale, va("^2%d^7/^1%d", ci->kills, ci->deaths),
			           white, font, col.xp()-col.kd()-2, true);
		rosterText(col.xp(), baseline, scale, va("%d", score->score), white, font, col.ping()-col.xp()-2, true);
	}
	vec4_t ping = { .72f, .76f, .79f, fade };
	if (!ci->botSkill) {
		const float *quality = score->ping < PING_THRESHOLD_GOOD ? clrPingGreen :
		                       score->ping < PING_THRESHOLD_AVERAGE ? clrPingYellow : clrPingRed;
		VectorCopy(quality, ping);
	}
	rosterText(col.ping(), baseline, scale, ci->botSkill ? "BOT" : va("%d", score->ping),
	           ping, font, col.end()-col.ping(), true);
}

static void teamPing(team_t team, float &average, float &deviation) {
	int n = 0, total = 0;
	float sumSquares = 0;
	for (int i = 0; i < cg.numScores; ++i) {
		const score_t &s = cg.scores[i];
		if (rosterTeam(&s) != team || s.ping <= 0 || s.ping >= 999) continue;
		total += s.ping;
		sumSquares += s.ping*s.ping;
		++n;
	}
	average = n ? (float)total/n : 0;
	const float variance = n ? sumSquares/n - average*average : 0;
	deviation = variance > 0 ? sqrt(variance) : 0.f;
}

static void drawTeamSummary(float x, float y, float w, team_t team, float fade) {
	fontInfo_t *font = cg_uiStyle.integer ? &cgs.media.scoreboardFont : &cgs.media.limboFont1;
	vec4_t muted = { .75f, .79f, .82f, fade };
	CG_FillRect(x, y, w, 20, cg_uiStyle.integer ? clrUiBar : classicBar);
	CG_FillRect(x, y, 2, 20, rosterAccent(team));
	const int players = cg.teamPlayers[team];
	const bool spec = team == TEAM_SPECTATOR;
	const char *label = spec ? va("%s  %d", rosterTeamName(team), players)
		: va("%s  [%d]    %d %s", rosterTeamName(team), cg.teamScores[team-TEAM_AXIS],
		     players, CG_TranslateString("PLAYERS"));
	rosterText(x+5,y+13,.22f,label,colorWhite,font,spec ? w-9 : w*.64f-10);
	if (spec) return;
	if (cgs.gametype == GT_WOLF_LMS) {
		if (cg.teamFirstBlood == team)
			rosterText(x+w*.66f,y+13,.18f,CG_TranslateString("FIRST BLOOD"),muted,
			           font,w*.34f-4,true);
		return;
	}
	float avg, deviation;
	teamPing(team, avg, deviation);
	rosterText(x+w*.65f,y+13,.18f,va("AVG %.0f\xb1%.0f ms",avg,deviation),
	           muted,font,w*.35f-4,true);
}

static void drawIntermissionTeams(float x, float top, float width, float bottom,
                                  float fade, score_t *const *rows) {
	const float gap = 6.f;
	const float colWidth = (width - gap) * .5f;
	const int axis = cg.teamPlayers[TEAM_AXIS];
	const int allies = cg.teamPlayers[TEAM_ALLIES];
	const int specs = cg.teamPlayers[TEAM_SPECTATOR];
	const int teamRows = axis > allies ? axis : allies;
	const int totalRows = teamRows + (specs + 1) / 2;
	const float header = 35.f;
	const float available = bottom - top - header - (specs ? gap + 21.f : 0.f);
	const float pitch = totalRows && available < 18.f * totalRows ? available / totalRows : 18.f;

	for (int side = 0; side < 2; ++side) {
		const rosterColumn_t col = { x + side * (colWidth + gap), colWidth };
		const team_t team = side ? TEAM_ALLIES : TEAM_AXIS;
		drawTeamSummary(col.x, top, col.width, team, fade);
		drawRosterHeading(col, top + 21.f, team, fade);
		for (int i = 0; i < cg.teamPlayers[team]; ++i) {
			drawRosterRow(col, top + header + i * pitch, pitch, i,
			              rows[(side ? axis : 0) + i], fade);
		}
	}
	if (specs) {
		const float y = top + header + teamRows * pitch + gap;
		drawTeamSummary(x, y, width, TEAM_SPECTATOR, fade);
		for (int i = 0; i < specs; ++i) {
			const rosterColumn_t col = { x + (i % 2) * (colWidth + gap), colWidth };
			drawRosterRow(col, y + 21.f + (i / 2) * pitch, pitch, i / 2, rows[axis + allies + i], fade);
		}
	}
}

static void drawRoster(float x, float top, float w, float bottom, float fade, score_t *const *rows, int count) {
	const float gap = 6;
	// The debrief chat owns the lower quarter of the screen. A third column
	// gives a full server legible rows even during stopwatch intermission.
	const int columns = count > 44 && bottom-top-24 < 320 ? 3 : 2;
	int cuts[4] = { 0 };
	float pitch = 18.f;
	for (int c = 0; c < columns; ++c) {
		const int start = cuts[c];
		const int end = cuts[c+1] = nextColumn(rows,start,count,columns-c);
		if (end <= start) continue;
		int headings = 1;
		for (int i = start+1; i < end; ++i)
			if (rosterTeam(rows[i]) != rosterTeam(rows[i-1])) ++headings;
		const float space = (bottom-top-35*headings)/(end-start);
		if (space < pitch) pitch = space;
	}
	const float colWidth = (w-gap*(columns-1))/columns;
	for (int c = 0; c < columns; ++c) {
		rosterColumn_t col = { x+c*(colWidth+gap), colWidth };
		float y = top;
		for (int i = cuts[c]; i < cuts[c+1]; ++i) {
			team_t team = rosterTeam(rows[i]);
			if (i == cuts[c] || team != rosterTeam(rows[i-1])) {
				drawTeamSummary(col.x,y,col.width,team,fade);
				y += 21;
				drawRosterHeading(col,y,team,fade);
				y += 14;
			}
			drawRosterRow(col,y,pitch,i-cuts[c],rows[i],fade);
			y += pitch;
		}
	}
}

#define SCORE_CHAR_WIDTH	6	// SMALLCHAR_WIDTH * 0.7
#define SCORE_CHAR_HEIGHT	11	// SMALLCHAR_HEIGHT * 0.7

#define HEADER_CHAR_WIDTH	7	// SMALLCHAR_WIDTH * 0.85
#define HEADER_CHAR_HEIGHT	14	// SMALLCHAR_HEIGHT * 0.85

#define INFO_FLAG_WIDTH			14
#define INFO_PLAYER_WIDTH		126
#define INFO_SCORE_WIDTH		56
#define INFO_XP_WIDTH			36
#define INFO_KD_WIDTH			40
#define INFO_CLASS_WIDTH		14
#define INFO_LATENCY_WIDTH		36
#define INFO_SPACING			3	// gap between flag, class, and name
#define INFO_RIGHT_PAD			5	// right padding after last column
#define INFO_TOTAL_WIDTH		(INFO_FLAG_WIDTH + INFO_SPACING + INFO_CLASS_WIDTH + INFO_SPACING + INFO_PLAYER_WIDTH + INFO_KD_WIDTH + INFO_XP_WIDTH + INFO_LATENCY_WIDTH + INFO_RIGHT_PAD)

static int drawClassicMatchHeader(int x, int y, int width, bool compact) {
	if (cgs.gametype == GT_WOLF_TDM) return CG_DrawTDMHeading(x,y,width,1.f);
	const char *s;

	int msec, mins, seconds, tens; // JPW NERVE
	vec4_t tclr =	{ 0.6f,		0.6f,		0.6f,		1.0f };

	if (cg.snap->ps.pm_type == PM_INTERMISSION) {
		const int winner = atoi(Info_ValueForKey(CG_ConfigString(CS_MULTI_MAPWINNER), "winner"));
		const float scale = compact ? .32f : 1.f;
		if (winner != -1) {
			const bool allies = winner != 0;
			qhandle_t flag = trap_R_RegisterShaderNoMip(allies ? "ui/assets/portraits/allies_win_flag.tga" : "ui/assets/portraits/axis_win_flag.tga");
			qhandle_t team = trap_R_RegisterShaderNoMip(allies ? "ui/assets/portraits/text_allies.tga" : "ui/assets/portraits/text_axis.tga");
			qhandle_t win = trap_R_RegisterShaderNoMip("ui/assets/portraits/text_win.tga");
			const float center = 320 + cgs.wideXoffset;
			CG_DrawPic(center - 220*scale, y, 210*scale, 136*scale, flag);
			CG_DrawPic(center + 5*scale, y, 210*scale, 136*scale, flag);
			CG_DrawPic(center - 180*scale, y + 40*scale, 127*scale, 64*scale, team);
			CG_DrawPic(center + 45*scale, y + 40*scale, 127*scale, 64*scale, win);
		}
		return y + int(160*scale);
	}
	{
		int reinfSeconds = 0;
		int totalTimelimit = 0;

		CG_FillRect( x-5, y-2, width+5, 42, classicBack );
		CG_FillRect( x-5, y-2, width+5, 42, classicBar );
		CG_DrawRect_FixedBorder( x-5, y-2, width+5, 42, 1, colorBlack );

		{
			const char *info = CG_ConfigString(CS_SERVERINFO);
			const char *serverName = Info_ValueForKey(info, "sv_hostname");
			int playerCount = 0;
			int maxClients = atoi(Info_ValueForKey(info, "sv_maxclients"));

			for (int i = 0; i < MAX_CLIENTS; i++) {
				if (cgs.clientinfo[i].infoValid) {
					playerCount++;
				}
			}

			if (serverName && serverName[0]) {
				int centX = (width / 2) - (CG_Text_Width_Ext( serverName, 0.18f, 0, &cgs.media.limboFont1 ) / 2);
				CG_Text_Paint_Ext( x + centX, y + 11, 0.18f, 0.18f, tclr, serverName, 0, 0, 0, &cgs.media.limboFont1 );
			}

			s = va( "^9PLAYERS: ^d%i/%i", playerCount, maxClients );
			CG_Text_Paint_Ext( x + width - 5 - CG_Text_Width_Ext( s, 0.18f, 0, &cgs.media.limboFont1 ), y + 11, 0.18f, 0.18f, tclr, s, 0, 0, 0, &cgs.media.limboFont1 );
		}

		y += 19;

		if( cgs.timelimit > 0.0f ) {
			msec = int( ( cgs.timelimit * 60.f * 1000.f ) - ( cg.time - cgs.levelStartTime ) );
			totalTimelimit = int(cgs.timelimit);

			seconds = msec / 1000;
			mins = seconds / 60;
			seconds -= mins * 60;
			tens = seconds / 10;
			seconds -= tens * 10;
		} else {
			msec = mins = tens = seconds = 0;
		}

		if( cgs.gamestate != GS_PLAYING ) {
			s = va("^9%s ^dWARMUP", CG_TranslateString("MISSION TIME:"));
		} else if ( msec < 0 && cgs.timelimit > 0.0f ) {
			if ( cgs.gamestate == GS_WAITING_FOR_PLAYERS )
				s = va( "^9%s ^dGAME STOPPED", CG_TranslateString( "MISSION TIME:" ) );
			else
				s = va( "^9%s ^dSUDDEN DEATH", CG_TranslateString( "MISSION TIME:" ) );
		} else {
			if (totalTimelimit > 0) {
				s = va( "^9%s ^d%i:%i%i^7/^9%i:00", CG_TranslateString( "MISSION TIME:" ), mins, tens, seconds, totalTimelimit );
			} else {
				s = va( "^9%s ^d%i:%i%i", CG_TranslateString( "MISSION TIME:" ), mins, tens, seconds );
			}
		}

		CG_Text_Paint_Ext( x, y + 13, 0.2f, 0.2f, tclr, s, 0, 0, 0, &cgs.media.limboFont1 );

		{
			char mapUpper[64];
			Q_strncpyz(mapUpper, cgs.rawmapname, sizeof(mapUpper));
			Q_strupr(mapUpper);
			s = va( "^9MAP: ^d%s", mapUpper );
			int centX = (width / 2) - (CG_Text_Width_Ext( s, 0.2f, 0, &cgs.media.limboFont1 ) / 2);
			CG_Text_Paint_Ext( x + centX, y + 13, 0.2f, 0.2f, tclr, s, 0, 0, 0, &cgs.media.limboFont1 );
		}

		if( cgs.gametype != GT_WOLF_LMS ) {
			if(cgs.clientinfo[cg.snap->ps.clientNum].team == TEAM_AXIS || cgs.clientinfo[cg.snap->ps.clientNum].team == TEAM_ALLIES) {
				reinfSeconds = CG_CalculateReinfTime( qfalse );
			}

			if (reinfSeconds > 0) {
				s = va( "^9REINFORCE TIME: ^d%d", reinfSeconds );
			} else {
				s = va( "^9REINFORCE TIME: ^d--" );
			}
			CG_Text_Paint_Ext( x + width - 5 - CG_Text_Width_Ext( s, 0.2f, 0, &cgs.media.limboFont1 ), y + 13, 0.2f, 0.2f, tclr, s, 0, 0, 0, &cgs.media.limboFont1 );
		}

		if ( cgs.gametype == GT_WOLF_STOPWATCH ) {

		} else if( cgs.gametype == GT_WOLF_LMS ) {
			int w;
			s = va( "%s %i  %s %i-%i", CG_TranslateString( "ROUND" ), cgs.currentRound + 1, CG_TranslateString( "SCORE" ), cg.teamWonRounds[1], cg.teamWonRounds[0] );
			w = CG_Text_Width_Ext( s, 0.2f, 0, &cgs.media.limboFont1 );

			CG_Text_Paint_Ext( x + width - 5 - w, y + 13, 0.2f, 0.2f, tclr, s, 0, 0, 0, &cgs.media.limboFont1 );
		}

		y += SMALLCHAR_HEIGHT * 2;
	}

	return y;
}

static void drawClassicPlayer(int x, int y, const score_t *score, float fade) {
	int maxchars, offset;
	int i, j;
	float tempx;
	vec4_t hcolor;
	clientInfo_t *ci;
	char buf[64];

	if ( y + SMALLCHAR_HEIGHT >= 470 )
		return;

	ci = &cgs.clientinfo[score->client];

	if ( score->client == cg.snap->ps.clientNum ) {
		tempx = x;
		int totalWidth = INFO_TOTAL_WIDTH;

		hcolor[3] = fade * 0.3;
		VectorSet( hcolor, .5f, .5f, .2f );			// DARK-YELLOW

		CG_FillRect( tempx - 3, y + 1, totalWidth + 3, SMALLCHAR_HEIGHT - 1, hcolor );
	}

	tempx = x;

	VectorSet( hcolor, 1, 1, 1 );
	hcolor[3] = fade;

	maxchars = 21;
	offset = 0;

	if (cg_countryflags.integer && score->ping != -1 && score->ping != 999) {
		CG_DrawFlag(tempx + 1, y + 1, fade, score->client);
	}
	tempx += INFO_FLAG_WIDTH + INFO_SPACING;

	const int viewer = cg.snap->ps.persistant[PERS_TEAM];
	const bool showClass = ci->team != TEAM_SPECTATOR &&
		(viewer == TEAM_SPECTATOR || viewer == ci->team || CG_mvMergedClientLocate(score->client));
	int playerWidth = INFO_PLAYER_WIDTH;
	if (showClass) {
		if (score->playerClass >= PC_SOLDIER && score->playerClass < NUM_PLAYER_CLASSES) {
			trap_R_SetColor(hcolor);
			CG_DrawPic(tempx + 1, y + 1, 14, 14, cgs.media.limboClassButtons[score->playerClass]);
			trap_R_SetColor(NULL);
		}
		tempx += INFO_CLASS_WIDTH + INFO_SPACING;
	} else {
		playerWidth += INFO_CLASS_WIDTH + INFO_SPACING;
		maxchars += (INFO_CLASS_WIDTH + INFO_SPACING) / SCORE_CHAR_WIDTH;
	}
	const qhandle_t status = rosterStatus(ci, score);
	if (status) {
		CG_DrawPic(tempx, y + 1, 14, 14, status);
		offset = 14;
		tempx += offset;
		maxchars -= 2;
	}

	{
		int nameYOff = y + (SMALLCHAR_HEIGHT - SCORE_CHAR_HEIGHT) / 2;
		CG_DrawStringExt( int(tempx), nameYOff, ci->name, hcolor, qfalse, qtrue, SCORE_CHAR_WIDTH, SCORE_CHAR_HEIGHT, maxchars );
		maxchars -= CG_DrawStrlen( ci->name );

		buf[0] = '\0';
		for( i = 0; i < SK_NUM_SKILLS; i++ ) {
			for( j = 0; j < ci->medals[i]; j++ )
				Q_strcat( buf, sizeof(buf), va( "^%c%c", COLOR_RED + i, skillNames[i][0] ) );
		}
		maxchars--;
		if (maxchars > 0)
			CG_DrawStringExt( int(tempx + (BG_drawStrlen(ci->name) * SCORE_CHAR_WIDTH + SCORE_CHAR_WIDTH)), nameYOff, buf, hcolor, qfalse, qtrue, SCORE_CHAR_WIDTH, SCORE_CHAR_HEIGHT, maxchars );
	}

	tempx += playerWidth - offset;

	if ( score->ping < 0 || (ci->team == TEAM_SPECTATOR && ci->shoutcaster)) {

		const char *s;
		int w, totalwidth;

		totalwidth = INFO_KD_WIDTH + INFO_XP_WIDTH + INFO_LATENCY_WIDTH - 8;

		s = CG_TranslateString( (ci->team == TEAM_SPECTATOR && ci->shoutcaster)?"^3SHOUTCASTER":"^2CONNECTING" );
		w = CG_DrawStrlen( s ) * SCORE_CHAR_WIDTH;

		{
			int sYOff = y + (SMALLCHAR_HEIGHT - SCORE_CHAR_HEIGHT) / 2;
			vec4_t sColor = { 1.0f, 1.0f, 1.0f, fade };
			CG_DrawStringExt( int(tempx + totalwidth - w), sYOff, s, sColor, qfalse, qfalse, SCORE_CHAR_WIDTH, SCORE_CHAR_HEIGHT, 0 );
		}
		return;
	}

	if( cg_gameType.integer == GT_WOLF_LMS ) {

		CG_DrawSmallString( int(tempx), y, va( "%5i", score->score ), fade );
		tempx += INFO_SCORE_WIDTH;
	} else {

		vec4_t killColor = { 0.2f, 0.8f, 0.2f, fade };
		vec4_t slashColor = { 1.0f, 1.0f, 1.0f, fade };
		vec4_t deathColor = { 0.9f, 0.2f, 0.2f, fade };
		char killStr[16], deathStr[16];
		int killWidth;
		int slashPos = int(tempx) + INFO_KD_WIDTH / 2 - SCORE_CHAR_WIDTH / 2;
		int yOff = y + (SMALLCHAR_HEIGHT - SCORE_CHAR_HEIGHT) / 2;

		Com_sprintf(killStr, sizeof(killStr), "%i", ci->kills);
		Com_sprintf(deathStr, sizeof(deathStr), "%i", ci->deaths);

		killWidth = CG_DrawStrlen(killStr) * SCORE_CHAR_WIDTH;
		CG_DrawStringExt( slashPos - killWidth, yOff, killStr, killColor, qfalse, qtrue, SCORE_CHAR_WIDTH, SCORE_CHAR_HEIGHT, 0 );

		CG_DrawStringExt( slashPos, yOff, "/", slashColor, qfalse, qtrue, SCORE_CHAR_WIDTH, SCORE_CHAR_HEIGHT, 0 );

		CG_DrawStringExt( slashPos + SCORE_CHAR_WIDTH, yOff, deathStr, deathColor, qfalse, qtrue, SCORE_CHAR_WIDTH, SCORE_CHAR_HEIGHT, 0 );
		tempx += INFO_KD_WIDTH;

		vec4_t xpColor = { 1.0f, 1.0f, 1.0f, fade };
		char xpStr[16];
		Com_sprintf(xpStr, sizeof(xpStr), "%i", score->score);
		int xpWidth = CG_DrawStrlen(xpStr) * SCORE_CHAR_WIDTH;
		CG_DrawStringExt( int(tempx + INFO_XP_WIDTH - xpWidth), yOff, xpStr, xpColor, qfalse, qfalse, SCORE_CHAR_WIDTH, SCORE_CHAR_HEIGHT, 0 );
		tempx += INFO_XP_WIDTH;
	}

	if (ci->botSkill > 0) {

		vec4_t botColor = { 0.7f, 0.7f, 0.7f, fade };
		int yOff = y + (SMALLCHAR_HEIGHT - SCORE_CHAR_HEIGHT) / 2;
		int botW = CG_DrawStrlen("BOT") * SCORE_CHAR_WIDTH;
		CG_DrawStringExt( int(tempx + INFO_LATENCY_WIDTH - botW), yOff, "BOT", botColor, qfalse, qtrue, SCORE_CHAR_WIDTH, SCORE_CHAR_HEIGHT, 0 );
	} else {

		vec4_t pingColor;
		int yOff = y + (SMALLCHAR_HEIGHT - SCORE_CHAR_HEIGHT) / 2;
		char pingStr[16];
		int pingW;
		if (score->ping < PING_THRESHOLD_GOOD) {
			VectorCopy(clrPingGreen, pingColor);
		} else if (score->ping < PING_THRESHOLD_AVERAGE) {
			VectorCopy(clrPingYellow, pingColor);
		} else {
			VectorCopy(clrPingRed, pingColor);
		}
		pingColor[3] = fade;
		Com_sprintf(pingStr, sizeof(pingStr), "%i", score->ping);
		pingW = CG_DrawStrlen(pingStr) * SCORE_CHAR_WIDTH;
		CG_DrawStringExt( int(tempx + INFO_LATENCY_WIDTH - pingW), yOff, pingStr, pingColor, qfalse, qtrue, SCORE_CHAR_WIDTH, SCORE_CHAR_HEIGHT, 0 );
	}
	tempx += INFO_LATENCY_WIDTH;
}

static void drawClassicTeam(int x, int y, team_t team, float fade, int maxrows) {
	vec4_t hcolor;
	float tempx;
	int width;
	int i;

	vec4_t tclr = { 0.6f, 0.6f, 0.6f, 1.0f };
	float avgPing, pingStdDev;
	teamPing(team, avgPing, pingStdDev);
	width = INFO_TOTAL_WIDTH;

	CG_FillRect( x-5, y-4, width+5, 23, classicBack );
	CG_FillRect( x-5, y-4, width+5, 23, classicBar );

	CG_DrawRect_FixedBorder( x-5, y-4, width+5, 23, 1, colorBlack );

	if( cg_gameType.integer == GT_WOLF_LMS ) {
		char *s;
		if ( team == TEAM_AXIS ) {
			s = va( "^1%s [%d] (%d %s)", CG_TranslateString( "AXIS" ), cg.teamScores[0], cg.teamPlayers[team], CG_TranslateString("PLAYERS") );
			s = va( "%s ^3%s", s, cg.teamFirstBlood == TEAM_AXIS ? CG_TranslateString("FIRST BLOOD") : "" );

			CG_Text_Paint_Ext( x, y + 11, 0.2f, 0.2f, clrAxisRed, s, 0, 0, 0, &cgs.media.limboFont1 );
		} else if ( team == TEAM_ALLIES ) {
			s = va( "^d%s [%d] (%d %s)", CG_TranslateString( "ALLIES" ), cg.teamScores[1], cg.teamPlayers[team], CG_TranslateString("PLAYERS") );
			s = va( "%s ^3%s", s, cg.teamFirstBlood == TEAM_ALLIES ? CG_TranslateString("FIRST BLOOD") : "" );

			CG_Text_Paint_Ext( x, y + 11, 0.2f, 0.2f, clrAlliesBlue, s, 0, 0, 0, &cgs.media.limboFont1 );
		}
	} else {
		const char *avgStr;
		const char *teamStr;
		if ( team == TEAM_AXIS ) {
			teamStr = va( "^1%s [%d] (%d %s)", CG_TranslateString( "AXIS" ), cg.teamScores[0], cg.teamPlayers[team], CG_TranslateString("PLAYERS") );
			CG_Text_Paint_Ext( x, y + 11, 0.2f, 0.2f, clrAxisRed, teamStr, 0, 0, 0, &cgs.media.limboFont1 );
		} else if ( team == TEAM_ALLIES ) {
			teamStr = va( "^d%s [%d] (%d %s)", CG_TranslateString( "ALLIES" ), cg.teamScores[1], cg.teamPlayers[team], CG_TranslateString("PLAYERS") );
			CG_Text_Paint_Ext( x, y + 11, 0.2f, 0.2f, clrAlliesBlue, teamStr, 0, 0, 0, &cgs.media.limboFont1 );
		}

		avgStr = va( "^9AVG Ping: %.0f\xb1%.0fms", avgPing, pingStdDev );
		CG_Text_Paint_Ext( x + width - 5 - CG_Text_Width_Ext( avgStr, 0.18f, 0, &cgs.media.limboFont1 ), y + 11, 0.18f, 0.18f, tclr, avgStr, 0, 0, 0, &cgs.media.limboFont1 );
	}

	y += SMALLCHAR_HEIGHT;

	tempx = x;

	CG_FillRect( x-5, y, width+5, 18, classicBack );
	trap_R_SetColor( colorBlack );
	CG_DrawBottom_NoScale( x-5, y, width+5, 18, 1 );
	trap_R_SetColor( NULL );

	{
		vec4_t hdrColor = { 1.0f, 1.0f, 1.0f, fade };
		int hdrYOff = y + (SMALLCHAR_HEIGHT - HEADER_CHAR_HEIGHT) / 2;
		int hdrOff;
		CG_DrawStringExt( int(tempx), hdrYOff, CG_TranslateString( "Name" ), hdrColor, qfalse, qfalse, HEADER_CHAR_WIDTH, HEADER_CHAR_HEIGHT, 0 );
		tempx += INFO_FLAG_WIDTH + INFO_SPACING + INFO_CLASS_WIDTH + INFO_SPACING + INFO_PLAYER_WIDTH;

		if( cgs.gametype == GT_WOLF_LMS ) {
			hdrOff = (INFO_SCORE_WIDTH - CG_DrawStrlen( CG_TranslateString( "Score" ) ) * HEADER_CHAR_WIDTH) / 2;
			CG_DrawStringExt( int(tempx + hdrOff), hdrYOff, CG_TranslateString( "Score" ), hdrColor, qfalse, qfalse, HEADER_CHAR_WIDTH, HEADER_CHAR_HEIGHT, 0 );
			tempx += INFO_SCORE_WIDTH;
		} else {
			hdrOff = (INFO_KD_WIDTH - CG_DrawStrlen("K/D") * HEADER_CHAR_WIDTH) / 2;
			CG_DrawStringExt( int(tempx + hdrOff), hdrYOff, "K/D", hdrColor, qfalse, qfalse, HEADER_CHAR_WIDTH, HEADER_CHAR_HEIGHT, 0 );
			tempx += INFO_KD_WIDTH;

			hdrOff = INFO_XP_WIDTH - CG_DrawStrlen( CG_TranslateString( "XP" ) ) * HEADER_CHAR_WIDTH;
			CG_DrawStringExt( int(tempx + hdrOff), hdrYOff, CG_TranslateString( "XP" ), hdrColor, qfalse, qfalse, HEADER_CHAR_WIDTH, HEADER_CHAR_HEIGHT, 0 );
			tempx += INFO_XP_WIDTH;
		}

		hdrOff = INFO_LATENCY_WIDTH - CG_DrawStrlen( CG_TranslateString( "Ping" ) ) * HEADER_CHAR_WIDTH;
		CG_DrawStringExt( int(tempx + hdrOff), hdrYOff, CG_TranslateString( "Ping" ), hdrColor, qfalse, qfalse, HEADER_CHAR_WIDTH, HEADER_CHAR_HEIGHT, 0 );
		tempx += INFO_LATENCY_WIDTH;
	}

	y += SMALLCHAR_HEIGHT + 2;

	const int firstRow = y;
	for (int row = 0; row < maxrows; ++row) {
		const bool odd = row % 2 != 0;
		if (team == TEAM_ALLIES) Vector4Set(hcolor, odd ? .078f : .118f, odd ? .137f : .196f, odd ? .235f : .314f, fade*.6f);
		else Vector4Set(hcolor, odd ? .235f : .314f, odd ? .078f : .118f, odd ? .078f : .118f, fade*.6f);
		CG_FillRect(x-5, y, width+5, SMALLCHAR_HEIGHT, hcolor);
		trap_R_SetColor(colorBlack);
		CG_DrawBottom_NoScale(x-5, y, width+5, SMALLCHAR_HEIGHT, 1);
		trap_R_SetColor(NULL);
		y += SMALLCHAR_HEIGHT;
	}
	y = firstRow - 1;
	for (i = 0; i < cg.numScores; ++i) {
		if (rosterTeam(&cg.scores[i]) == team) {
			drawClassicPlayer(x, y, &cg.scores[i], fade);
			y += SMALLCHAR_HEIGHT;
		}
	}
	y += SMALLCHAR_HEIGHT;
	int spectator = 0;
	for (i = 0; i < cg.numScores; ++i) {
		if (rosterTeam(&cg.scores[i]) != TEAM_SPECTATOR) continue;
		if ((spectator++ % 2) != team - TEAM_AXIS) continue;
		drawClassicPlayer(x, y, &cg.scores[i], fade);
		y += SMALLCHAR_HEIGHT;
	}
}

static void drawClassicScoreboard(float fade, bool debrief, score_t *const *rows, int count) {
	const int gap = 20;
	const int width = 2*INFO_TOTAL_WIDTH + gap;
	const int x = (640-width)/2 + cgs.wideXoffset;
	const int bottom = debrief ? 359 : 470;
	const bool stopwatch = debrief && cgs.gametype == GT_WOLF_STOPWATCH;
	const int maxRows = debrief ? (stopwatch ? 8 : 9) : 22;
	const int spectators = cg.teamPlayers[TEAM_SPECTATOR];
	const int extraRows = spectators ? 1 + (spectators+1)/2 : 0;
	const bool compact = max(cg.teamPlayers[TEAM_AXIS], cg.teamPlayers[TEAM_ALLIES]) + extraRows > maxRows;

	vec4_t background = { 0, 0, 0, .7f*fade };
	vec4_t border = { .3f, .3f, .3f, .8f*fade };
	CG_FillRect(x-10, 0, width+15, 480, background);
	CG_DrawRect_FixedBorder(x-10, 0, width+15, 480, 2, border);
	int y = drawClassicMatchHeader(x, 10, width, compact);
	if (stopwatch) y = WM_DrawInfoLine(x, compact ? y : 155, fade);
	if (compact) {
		drawRoster(x, y, width, bottom-3, fade, rows, count);
	} else {
		drawClassicTeam(x, y, TEAM_AXIS, fade, maxRows);
		drawClassicTeam(x+INFO_TOTAL_WIDTH+gap, y, TEAM_ALLIES, fade, maxRows);
	}
}

static int CG_SortByKills( const void *a, const void *b ) {
	const score_t *sa = (const score_t *)a;
	const score_t *sb = (const score_t *)b;
	int killsA = cgs.clientinfo[sa->client].kills;
	int killsB = cgs.clientinfo[sb->client].kills;
	if ( killsB != killsA )
		return killsB - killsA;
	// Tiebreaker: sort by XP descending
	if ( sb->score != sa->score )
		return sb->score - sa->score;
	// Final tiebreaker: client number for stable ordering
	return sa->client - sb->client;
}

/*
=================
CG_DrawScoreboard

Draw the normal in-game scoreboard
=================
*/
qboolean CG_DrawScoreboard( void ) {
	const bool debrief = cg.snap->ps.pm_type == PM_INTERMISSION;
	float fade;
	float *fadeColor;
	vec4_t bgColor = { .015f, .025f, .04f, .92f };
	const int viewport = 640 + 2*cgs.wideXoffset;
	const int width = viewport > 884 ? 852 : viewport - 32;
	const int x = (viewport-width)/2;
	int y;

	// don't draw anything if the menu or console is up
	if ( !debrief && cg_paused.integer ) {
		return qfalse;
	}

	// Dismiss scoreboard when ESC opens the UI menu, but NOT when
	// a menu button does "close ingame_main; exec +scores"
	{
		static int uiActiveTime = 0;
		if ( trap_Key_GetCatcher() & KEYCATCH_UI ) {
			// Track when UI first became active
			if ( uiActiveTime == 0 ) {
				uiActiveTime = cg.time;
			}
			// If scores were opened AFTER the UI appeared (menu button),
			// don't dismiss - just hide until UI closes
			if ( cg.showScores && cg.lastScoresDownTime >= uiActiveTime ) {
				return qfalse;
			}
			// Scores were showing BEFORE UI appeared (ESC pressed) - dismiss
			if ( cg.showScores ) {
				cg.showScores = qfalse;
				cg.scoreFadeTime = cg.time;
			}
			return qfalse;
		} else {
			uiActiveTime = 0;
		}
	}

	// don't draw scoreboard during death while warmup up
	// OSP - also for pesky scoreboards in demos
	if (!debrief && (cgs.gamestate == GS_WARMUP || cg.demoPlayback) && !cg.showScores) {
		return qfalse;
	}

	// don't draw if in cameramode
	if( !debrief && cg.cameraMode ) {
		return qtrue;
	}

	if( cg.showScores || debrief ) {
		fade = 1.0;
		fadeColor = colorWhite;
	} else {
		fadeColor = CG_FadeColor( cg.scoreFadeTime, FADE_TIME );
		
		if( !fadeColor ) {
			// next time scoreboard comes up, don't print killer
			*cg.killerName = 0;
			return qfalse;
		}
 		fade = fadeColor[3];
	}

	if (cgs.gametype == GT_WOLF_DM) {
		CG_DrawDeathmatchStandings(fade);
		return qtrue;
	}

	// Sort scores by kills if double-tab was activated
	if ( cg.scoresSortByKills && cg.numScores > 0 ) {
		qsort( cg.scores, cg.numScores, sizeof(score_t), CG_SortByKills );
	}

	score_t *rows[MAX_CLIENTS];
	const int count = collectRoster(rows);
	if (!cg_uiStyle.integer) {
		drawClassicScoreboard(fade, debrief, rows, count);
		return qtrue;
	}

	// Grow the sheet vertically as the roster fills. Intermission leaves
	// the chat and ready controls below y=360 accessible.
	const int top = debrief ? 0 : (cg.numScores > 22 ? 0 : 48);
	const int bottom = debrief ? 359 : 480-top;
	bgColor[3] = .92f * fade;
	CG_FillRect(x-6, top+5, width+12, bottom-top-10, bgColor);

	y = drawMatchHeader(x,top+8,width,fade);



	if (cgs.gametype == GT_WOLF_STOPWATCH && cg.snap->ps.pm_type == PM_INTERMISSION)
		y = WM_DrawInfoLine(x,y,fade);
	if (debrief || cg.snap->ps.pm_type == PM_INTERMISSION) drawIntermissionTeams(x, y, width, bottom-10, fade, rows);
	else drawRoster(x,y,width,bottom-10,fade,rows,count);
	return qtrue;
}
