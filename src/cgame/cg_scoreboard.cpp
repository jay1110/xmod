// cg_scoreboard -- draw the scoreboard on top of the game screen

#include <bgame/impl.h> 

// Ping thresholds for color coding
#define PING_THRESHOLD_GOOD		100		// 0-99: Green
#define PING_THRESHOLD_AVERAGE	251		// 100-250: Yellow, 251+: Red

vec4_t clrUiBack = { .015f, .025f, .04f, .92f };
vec4_t clrUiBar = { .10f, .15f, .20f, .95f };

// Modern scoreboard colors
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
static qboolean CG_DrawFlag(float x, float y, float fade, int clientNum, float size) {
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

	CG_FillRect( 320 + cgs.wideXoffset - w/2, y, w, 20, clrUiBar );
	CG_DrawRect_FixedBorder( 320 + cgs.wideXoffset - w/2, y, w, 20, 1, colorBlack );

	w = CG_Text_Width_Ext( s, 0.25f, 0, &cgs.media.scoreboardFont );

	CG_Text_Paint_Ext( 320 + cgs.wideXoffset - w*0.5f, y + 15, 0.25f, 0.25f, tclr, s, 0, 0, 0, &cgs.media.scoreboardFont );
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
	CG_FillRect(col.x, y, col.width, 13, strip);
	CG_FillRect(col.x, y, 2, 13, rosterAccent(team));
	fontInfo_t *font = &cgs.media.scoreboardFont;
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

static void drawTeamSummary(float x, float y, float w, team_t team, float fade) {
	vec4_t muted = { .75f, .79f, .82f, fade };
	CG_FillRect(x, y, w, 20, clrUiBar);
	CG_FillRect(x, y, 2, 20, rosterAccent(team));
	const int players = cg.teamPlayers[team];
	const bool spec = team == TEAM_SPECTATOR;
	const char *label = spec ? va("%s  %d", rosterTeamName(team), players)
		: va("%s  [%d]    %d %s", rosterTeamName(team), cg.teamScores[team-TEAM_AXIS],
		     players, CG_TranslateString("PLAYERS"));
	rosterText(x+5,y+13,.22f,label,colorWhite,&cgs.media.scoreboardFont,w*.64f);
	if (spec) return;
	if (cgs.gametype == GT_WOLF_LMS) {
		if (cg.teamFirstBlood == team)
			rosterText(x+w*.66f,y+13,.18f,CG_TranslateString("FIRST BLOOD"),muted,
			           &cgs.media.scoreboardFont,w*.34f-4,true);
		return;
	}
	int n = 0, total = 0;
	float sumSquares = 0;
	for (int i = 0; i < cg.numScores; ++i) {
		const score_t &s = cg.scores[i];
		if (rosterTeam(&s) != team || s.ping <= 0 || s.ping >= 999) continue;
		total += s.ping;
		sumSquares += s.ping*s.ping;
		++n;
	}
	const float avg = n ? (float)total/n : 0;
	const float variance = n ? sumSquares/n - avg*avg : 0;
	rosterText(x+w*.65f,y+13,.18f,va("AVG %.0f\xb1%.0f ms",avg,variance > 0 ? sqrt(variance) : 0.0),
	           muted,&cgs.media.scoreboardFont,w*.35f-4,true);
}

static void drawRoster(float x, float top, float w, float bottom, float fade) {
	score_t *rows[MAX_CLIENTS];
	const int count = collectRoster(rows);
	const float gap = 6;
	const float summaryWidth = (w-2*gap)/3;
	for (int team = TEAM_AXIS; team <= TEAM_SPECTATOR; ++team)
		drawTeamSummary(x+(team-TEAM_AXIS)*(summaryWidth+gap),top,summaryWidth,(team_t)team,fade);
	top += 24;
	// The debrief chat owns the lower quarter of the screen. A third column
	// gives a full server legible rows even during stopwatch intermission.
	const int columns = count > 44 && bottom-top < 320 ? 3 : 2;
	int cuts[4] = { 0 };
	float pitch = 18.f;
	for (int c = 0; c < columns; ++c) {
		const int start = cuts[c];
		const int end = cuts[c+1] = nextColumn(rows,start,count,columns-c);
		if (end <= start) continue;
		int headings = 1;
		for (int i = start+1; i < end; ++i)
			if (rosterTeam(rows[i]) != rosterTeam(rows[i-1])) ++headings;
		const float space = (bottom-top-14*headings)/(end-start);
		if (space < pitch) pitch = space;
	}
	const float colWidth = (w-gap*(columns-1))/columns;
	for (int c = 0; c < columns; ++c) {
		rosterColumn_t col = { x+c*(colWidth+gap), colWidth };
		float y = top;
		for (int i = cuts[c]; i < cuts[c+1]; ++i) {
			team_t team = rosterTeam(rows[i]);
			if (i == cuts[c] || team != rosterTeam(rows[i-1])) {
				drawRosterHeading(col,y,team,fade);
				y += 14;
			}
			drawRosterRow(col,y,pitch,i-cuts[c],rows[i],fade);
			y += pitch;
		}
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

	// Grow the sheet vertically as the roster fills. Intermission leaves
	// the chat and ready controls below y=360 accessible.
	const int top = debrief ? 0 : (cg.numScores > 22 ? 0 : 48);
	const int bottom = debrief ? 359 : 480-top;
	bgColor[3] = .92f * fade;
	CG_FillRect(x-6, top+5, width+12, bottom-top-10, bgColor);

	y = drawMatchHeader(x,top+8,width,fade);

	// Sort scores by kills if double-tab was activated
	if ( cg.scoresSortByKills && cg.numScores > 0 ) {
		qsort( cg.scores, cg.numScores, sizeof(score_t), CG_SortByKills );
	}

	if (cgs.gametype == GT_WOLF_STOPWATCH && cg.snap->ps.pm_type == PM_INTERMISSION)
		y = WM_DrawInfoLine(x,y,fade);
	drawRoster(x,y,width,bottom-10,fade);
	return qtrue;
}
