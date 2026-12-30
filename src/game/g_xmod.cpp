#include <bgame/impl.h>
#include <game/xmod_database.h>
#include <game/xmod_globals.h>
#include <game/g_weaponscripts.h>
#include <game/rules_json.h>
#include <game/jxac/jxac_server.h>
#include <bgame/chat_text.h>
#include <omnibot/et/g_etbot_interface.h>
#include <cerrno>
#include <cstdio>

/*
====================
G_TeamMaxLandMines
====================
*/
int G_TeamMaxLandMines() {
	if (cvars::g_maxLandmines.ivalue < 0)
		return 10;
	return cvars::g_maxLandmines.ivalue;
}

/*
====================
G_TeamMaxTripmines
====================
*/
int G_TeamMaxTripmines() {
	if (cvars::g_maxTripmines.ivalue < 0)
		return 3;
	return cvars::g_maxTripmines.ivalue;
}

/*
====================
G_TeamMaxArtillery
====================
*/
int G_TeamMaxArtillery() {
	if (team_maxArtillery.integer < 0 || team_maxArtillery.integer > 6)
		return 6;
	return team_maxArtillery.integer;
}

/*
=============================
CG_SortBinocs
=============================
*/
int QDECL G_SortBinocs( const void *a, const void *b ) {
	int A = *((int*)a);
	int B = *((int*)b);

	gentity_t *entA = &g_entities[A];
	gentity_t *entB = &g_entities[B];

	if( entA->client->pers.binocCount < entB->client->pers.binocCount ) {
		return 1;
	}
	else {
		return -1;
	}
}

/*
====================
Binoc War
Printing function
====================
*/
#define MAX_BINOC_STATS 3
void G_BinocWar( qboolean endOfMatch ) {
	int i;
	gentity_t *ent;
	char str[MAX_STRING_CHARS];
	int sortedClients[MAX_CLIENTS];
	int numDisplay = min( MAX_BINOC_STATS, level.numConnectedClients );

	// Don't run if not turned on.
	if(!( cvars::bg_misc.ivalue & MISC_BINOCWAR ))
		return;

	// Do not run regular stats if in intermission
	if( !endOfMatch && cvars::gameState.ivalue == GS_INTERMISSION )
		return;

	// Don't run if no one's on.
	if ( !level.numConnectedClients )
		return;

	// Don't display if not time.
	if( level.time - level.binocWarTime < 60 * 1000 && !endOfMatch ) {
		return;
	}

	// Time to display!
	level.binocWarTime = level.time;

	// Populate the array
	for( i = 0; i < level.numConnectedClients; i++ ) {
		sortedClients[i] = level.sortedClients[i];
	}

	// Sort the players by count
	qsort( sortedClients, level.numConnectedClients, sizeof( int ), G_SortBinocs );

	// Check to make sure stats exist
	ent = g_entities + sortedClients[0];
	if( !ent || !ent->client || !ent->client->pers.binocCount )
		return;

	*str = 0;
	Q_strncpyz( str, "^3*** ", sizeof( str ));
	if( endOfMatch )
		Q_strcat( str, sizeof( str ), "^xFinal " );
	Q_strcat( str, sizeof(str), "^xBinoc War Stats:" );

	AP( va( "chat \"%s\"\n", str ));

	// Get the top 3
	for( i = 0; i < numDisplay; i++ ) {
		ent = g_entities + sortedClients[i];
		if( !ent->client->pers.binocCount )
			break;
		AP( va( "chat \"^3*** ^f%2i. ^7%s^f (^x%i^f)\"\n", i + 1, ent->client->pers.netname, ent->client->pers.binocCount ));
	}
}

/*
====================
G_InitCustomLevels
Called on server load, so you cannot
change this mid-map
====================
*/
void G_InitCustomLevels() {
	int i,j,scanned,temp;
	char *str;
	char info[MAX_INFO_STRING];

	info[0] = 0;
	for (i = 0; i < SK_NUM_SKILLS; i++) {
		switch(i) {
			case SK_LIGHT_WEAPONS:
				str = va("%s", g_levels_lightweapons.string);
				break;
			case SK_EXPLOSIVES_AND_CONSTRUCTION:
				str = va("%s", g_levels_engineer.string);
				break;
			case SK_BATTLE_SENSE:
				str = va("%s", g_levels_battlesense.string);
				break;
			case SK_FIRST_AID:
				str = va("%s", g_levels_medic.string);
				break;
			case SK_SIGNALS:
				str = va("%s", g_levels_fieldops.string);
				break;
			case SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS:
				str = va("%s", g_levels_covertops.string);
				break;
			default:
			case SK_HEAVY_WEAPONS:
				str = va("%s", g_levels_soldier.string);
				break;
		}

		// Set up for failure.
		// That way, if a value is omitted, it defaults to disabled.
		skillLevels[i][1] = -1;
		skillLevels[i][2] = -1;
		skillLevels[i][3] = -1;
		skillLevels[i][4] = -1;
		skillLevels[i][5] = -1;

		// Grab what they gave us...
		scanned = sscanf(str, "%i %i %i %i %i",
			&skillLevels[i][1],
			&skillLevels[i][2],
			&skillLevels[i][3],
			&skillLevels[i][4],
			&skillLevels[i][5] );

		// ... and error check it.
		if (scanned <= 0) {
			skillLevels[i][1] = 20;
			skillLevels[i][2] = 50;
			skillLevels[i][3] = 90;
			skillLevels[i][4] = 140;
			skillLevels[i][5] = 200;
		}

		temp = 0;
		// The point here is to set it up so that it conforms to this:
		// -1 means skill is disabled.  If < 0, just set to -1.
		// skill[i-1] < skill[i], unless skill[i] is -1, or set defaults
        for (j = 1; j < NUM_SKILL_LEVELS; j++) {
			if (skillLevels[i][j] < 0)
				skillLevels[i][j] = -1;
			else if (skillLevels[i][j] < temp) {
				skillLevels[i][1] = 20;
				skillLevels[i][2] = 50;
				skillLevels[i][3] = 90;
				skillLevels[i][4] = 140;
				skillLevels[i][5] = 200;
				break;
			} else {
				temp = skillLevels[i][j];
			}
		}

		// Now construct the config string
		Info_SetValueForKey(info, va("skill_%i",i),va("%i %i %i %i %i",
			skillLevels[i][1],
			skillLevels[i][2],
			skillLevels[i][3],
			skillLevels[i][4],
			skillLevels[i][5] ));
	}
	trap_SendServerCommand( -1, va("xcs s \"%s\"", info) );
}

/*
====================
G_ApplyCustomRanks
Jaybird
Use custom ranks instead of default 20 50 90 140 200
====================
*/
void G_ApplyCustomRanks( gclient_t *client ) {
	int levels[SK_NUM_SKILLS];
	int numScanned = 0;
	int i;

	if (!g_defaultSkills.string[0])
		return;

	numScanned = sscanf(g_defaultSkills.string, "%i %i %i %i %i %i %i",
		&levels[0],
		&levels[1],
		&levels[2],
		&levels[3],
		&levels[4],
		&levels[5],
		&levels[6]);

	if (numScanned != SK_NUM_SKILLS)
		return;

	// Properly scanned string.
	// Now find out what the values for that specific level are,
	// and compare them to the existing (assuming it does) skills
	// of the individual player.
	for (i = 0; i < SK_NUM_SKILLS; i++) {
		if (levels[i] < 0)
			levels[i] = 0;
		else if (levels[i] > NUM_SKILL_LEVELS - 1)
			levels[i] = NUM_SKILL_LEVELS - 1;

		if (skillLevels[i][levels[i]] > 0 &&
			client->sess.skillpoints[i] < skillLevels[i][levels[i]]) {
			client->sess.skillpoints[i] = skillLevels[i][levels[i]];
		}
	}
	G_CalcRank(client);
}

// Only the public rules get a second, console-formatted representation.
namespace {
struct ServerTextFile {
    int revision = -1;
    std::vector<std::string> lines;
};
ServerTextFile rulesText, bannerText;
std::vector<int> rulePages; // Start of each optional five-rule page, before wrapping.
struct MenuRules {
    std::string body;
    int count = 0;

    void append(const std::string& title, const std::string& item) {
        if (!count) body = title + '\n';
        body += item;
        body += '\n';
        ++count;
    }
};
MenuRules publicRules, clanRules;
int menuRulesRevision;

std::string ReadServerText(const vmCvar_t &setting) {
    if (!*setting.string) return {};
    const std::string path(setting.string);
    if (path.size() < 5 || Q_stricmp(path.c_str() + path.size() - 4, ".txt") ||
        path[0] == '/' || path.find("..") != std::string::npos ||
        path.find_first_of(":\\") != std::string::npos) {
        G_Printf("[Server text] Expected a relative .txt file: %s\n", setting.string);
        return {};
    }
    fileHandle_t handle = 0;
    const int size = trap_FS_FOpenFile(path.c_str(), &handle, FS_READ);
    if (size < 0 || size > 65536 || !handle) {
        if (handle) trap_FS_FCloseFile(handle);
        G_Printf("[Server text] Missing or oversized file: %s\n", setting.string);
        return {};
    }
    std::string content(size, ' ');
    if (size) trap_FS_Read(&content[0], size, handle);
    trap_FS_FCloseFile(handle);
    return content;
}

void ReadBanners(bool force) {
    if (!force && bannerText.revision == g_bannerFile.modificationCount) return;
    bannerText.revision = g_bannerFile.modificationCount;
    bannerText.lines.clear();
    std::istringstream input(ReadServerText(g_bannerFile));
    std::string line;
    while (std::getline(input, line)) {
        const size_t first = line.find_first_not_of(" \t\r");
        if (first == std::string::npos || line[first] == '#' || line.compare(first, 2, "//") == 0) continue;
        line = line.substr(first, line.find_last_not_of(" \t\r") - first + 1);
        if (line.size() > 240 || bannerText.lines.size() == 256) {
            bannerText.lines.clear();
            G_Printf("[Server text] %s exceeds 256 lines or 240 bytes per line\n", g_bannerFile.string);
            return;
        }
        bannerText.lines.push_back(XmodChatText(line, 240));
    }
}

// Leave space for the print envelope and client notification prefixes in
// the 1024-byte buffers. The console handles wrapping to its actual width.
constexpr size_t RULE_BLOCK_BYTES = 940;
constexpr size_t RULE_LINE_BYTES = serverRules::maxRuleBytes;
constexpr int RULES_PER_PAGE = 5;

void AppendPublicRule(const std::string& title, const std::string& item, bool numbered) {
    if (publicRules.count % RULES_PER_PAGE == 0) rulePages.push_back(static_cast<int>(rulesText.lines.size()));
    publicRules.append(title, item);
    std::string line = XmodChatText(item, RULE_LINE_BYTES);
    if (numbered) line = std::to_string(publicRules.count) + ". " + line;
    // Keep literal localization switches in rule text from changing the print mode.
    for (const char *marker : {"[lon]", "[lof]"}) {
        size_t pos = 0;
        while ((pos = line.find(marker, pos)) != std::string::npos) {
            line[pos] = '(';
            line[pos + 4] = ')';
        }
    }
    while (line.size() + 3 > RULE_BLOCK_BYTES) {
        std::string part = XmodChatText(line, RULE_BLOCK_BYTES - 3);
        const size_t space = part.find_last_of(" \t");
        if (space != std::string::npos && space > part.size() / 2) part.resize(space + 1);
        // A hard break must not cut a color escape or drop the active color.
        std::string color;
        for (size_t i = 0; i < part.size(); ++i) {
            if (!Q_IsColorString(line.c_str() + i)) continue;
            if (i + 1 == part.size()) {
                part.resize(i);
                break;
            }
            color = line.substr(i, 2);
            ++i;
        }
        rulesText.lines.push_back(part + "^7\n");
        line = color + line.substr(part.size());
    }
    rulesText.lines.push_back(line + "^7\n");
}

// A JSON file can contain private clan entries. Never source it from a PK3
// or etmain. An invalid local override must not reveal stale basepath rules.
bool LoadRulesJson(serverRules::Document& rules) {
    char game[MAX_QPATH] = {}, root[MAX_OSPATH] = {};
    trap_Cvar_VariableStringBuffer("fs_game", game, sizeof(game));
    const std::string fileName(g_rulesFile.string);
    for (const std::string& part : {std::string(game), fileName}) {
        if (part.empty() || part.front() == '.' || part.find("..") != std::string::npos ||
            part.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-.+") != std::string::npos)
            return false;
    }
    for (const char* cvar : {"fs_homepath", "fs_basepath"}) {
        trap_Cvar_VariableStringBuffer(cvar, root, sizeof(root));
        if (!*root) continue;
        const std::string path = std::string(root) + "/" + game + "/" + fileName;
        FILE* file = std::fopen(path.c_str(), "rb");
        if (!file) {
            if (errno == ENOENT) continue;
            return false;
        }
        std::string bytes(serverRules::maxFileBytes + 1, '\0');
        const size_t length = std::fread(&bytes[0], 1, bytes.size(), file);
        const bool ok = std::feof(file) && !std::ferror(file);
        std::fclose(file);
        if (!ok || length > serverRules::maxFileBytes) return false;
        bytes.resize(length);
        return serverRules::parseJson(bytes, rules);
    }
    return false;
}

void ReadRules(bool force) {
    if (!force && rulesText.revision == g_rulesFile.modificationCount) return;
    rulesText.revision = g_rulesFile.modificationCount;
    rulesText.lines.clear();
    rulePages.clear();
    publicRules = {};
    clanRules = {};
    // A forced dbload can replace the content without changing the cvar.
    menuRulesRevision = menuRulesRevision % 999999999 + 1;
    for (int i = 0; i < level.maxclients; ++i) {
        auto &pers = level.clients[i].pers;
        pers.nextRuleLine = pers.ruleEndLine = pers.nextRuleSendTime = 0;
    }
    const size_t length = strlen(g_rulesFile.string);
    if (length >= 5 && !Q_stricmp(g_rulesFile.string + length - 5, ".json")) {
        serverRules::Document rules;
        if (!LoadRulesJson(rules)) {
            // Never interpret broken JSON as public lines: it may contain private rules.
            G_Printf("[Server text] Invalid or unavailable rules JSON. No rules published.\n");
            return;
        }
        for (const auto& item : rules.server.items) AppendPublicRule(rules.server.title, item, true);
        for (const auto& item : rules.clan.items) clanRules.append(rules.clan.title, item);
        return;
    }
    std::istringstream input(ReadServerText(g_rulesFile));
    std::string line;
    int number = 0;
    while (std::getline(input, line)) {
        ++number;
        if (number == 1 && line.compare(0, 3, "\xef\xbb\xbf") == 0) line.erase(0, 3);
        const size_t first = line.find_first_not_of(" \t\r");
        if (first == std::string::npos) {
            if (publicRules.count && rulesText.lines.back() != "\n") rulesText.lines.push_back("\n");
            continue;
        }
        if (line[first] == '#' || line.compare(first, 2, "//") == 0) continue;
        line = line.substr(first, line.find_last_not_of(" \t\r") - first + 1);
        if (line.size() > RULE_LINE_BYTES) {
            G_Printf("[Server text] %s:%d: skipping rule longer than 1024 bytes\n", g_rulesFile.string, number);
            continue;
        }
        if (publicRules.count == static_cast<int>(serverRules::maxItems)) {
            G_Printf("[Server text] %s:%d: stopping after 256 rules\n", g_rulesFile.string, number);
            break;
        }
        AppendPublicRule("", line, false);
    }
}

void SendPendingRules(int slot) {
    auto &pers = level.clients[slot].pers;
    if (pers.nextRuleLine >= pers.ruleEndLine || level.time < pers.nextRuleSendTime) return;
    if (rulesText.revision != g_rulesFile.modificationCount) {
        ReadRules(false); // A path change cancels all old cursors.
        return;
    }
    std::string block;
    while (pers.nextRuleLine < pers.ruleEndLine) {
        const auto &line = rulesText.lines[pers.nextRuleLine];
        if (block.size() + line.size() > RULE_BLOCK_BYTES) break;
        block += line;
        ++pers.nextRuleLine;
    }
    trap_SendServerCommand(slot, va("print \"[lof][skipnotify]%s\"", block.c_str()));
    pers.nextRuleSendTime = level.time + 100;
}
}

const std::string& G_MenuRulesBody(bool clan) {
    ReadRules(false);
    return clan ? clanRules.body : publicRules.body;
}

int G_MenuRulesCount(bool clan) {
    ReadRules(false);
    return clan ? clanRules.count : publicRules.count;
}

int G_MenuRulesRevision() {
    ReadRules(false);
    return menuRulesRevision;
}

void G_ReloadServerText() {
    ReadRules(true);
    ReadBanners(true);
    level.iBanner = 1;
}

void G_PrintServerRules(int slot) {
    if (slot < 0 || slot >= level.maxclients || (g_entities[slot].r.svFlags & SVF_BOT)) return;
    ReadRules(false);
    auto &pers = level.clients[slot].pers;
    if (pers.nextRuleLine < pers.ruleEndLine || level.time < pers.nextRuleSendTime) return;
    if (rulePages.empty()) {
        trap_SendServerCommand(slot, "print \"No server rules have been published.\n\"");
        return;
    }
    int first = 0, end = static_cast<int>(rulesText.lines.size());
    if (trap_Argc() > 1) {
        char arg[16];
        trap_Argv(1, arg, sizeof(arg));
        const int page = strlen(arg) <= 2 && strspn(arg, "0123456789") == strlen(arg) ? atoi(arg) : 0;
        const int pages = static_cast<int>(rulePages.size());
        if (trap_Argc() != 2 || page < 1 || page > pages) {
            trap_SendServerCommand(slot, va("print \"Usage: rules [1-%d]\n\"", pages));
            return;
        }
        first = rulePages[page - 1];
        if (page < pages) end = rulePages[page];
    }
    pers.nextRuleLine = first;
    pers.ruleEndLine = end;
}

void G_Banners(void)
{
	char banner[BANNER_MAXLEN]; // use multiple banners if you want it longer!
	char *bannercmd;

	ReadBanners(false);
    const bool useFile = *g_bannerFile.string != 0;
    const int count = useFile ? static_cast<int>(bannerText.lines.size()) : g_banners.integer;
    if (count < 1)
		return;

	// spam bad, mmmkaaay!
    if( g_bannerTime.integer < BANNER_MINTIME ) {
        trap_Cvar_Set("g_bannerTime", va("%d", BANNER_MINTIME));
    }

	// check if it is time to display a banner
	if( (static_cast<long long>(level.time) - level.bannerTime) < static_cast<long long>(g_bannerTime.integer < BANNER_MINTIME ? BANNER_MINTIME : g_bannerTime.integer) * 1000 ) {
		return;
	}

	// we are displaying, reset time
	level.bannerTime = level.time;
   
	// get banner value
	memset( banner, 0, sizeof( banner ));
	if (level.iBanner < 1 || level.iBanner > count) level.iBanner = 1;
    if (useFile) Q_strncpyz(banner, bannerText.lines[level.iBanner - 1].c_str(), sizeof(banner));
    else trap_Cvar_VariableStringBuffer(va("g_banner%d", level.iBanner), banner, sizeof(banner));

	// move on to the next one
	level.iBanner = ( level.iBanner < count ) ? level.iBanner + 1 : 1;

	// empty banner... we are done
	if( !*banner )
		return;
   
	// set up banner destination
	switch( g_bannerLocation.integer ) {
	case 1:
		bannercmd = "cpm \"%s\"";
		break;
	case 2:
		bannercmd = "cp \"%s\"";
		break;
	case 3:
		bannercmd = "print \"%s\n\"";
		break;
	case 4:
		bannercmd = "bp \"%s\"";
		break;
	default:
		bannercmd = "chat \"%s\"";
	}

	// do it
	AP( va( bannercmd, banner ));
} 

/*
====================
G_PrivateMessage
====================
*/
void G_PrivateMessage( gentity_t *ent ) 
{
	// Just for good measure
	if (!ent || !ent->client)
		return;

	// No private messages
	if (!g_privateMessages.integer)
		return;

	int clientIndex = ent - g_entities;
    
    if (::xmod::hasClientPrivilege(clientIndex, priv::base::noPm)) {
        trap_SendServerCommand(clientIndex, "chat \"^1Your account may not send private messages.\"");
        return;
    }
    // Get sender info using session helpers
    int senderLevel = ::xmod::getClientLevel(clientIndex);
    string senderNamex = ::xmod::getClientNamex(clientIndex);
    if (senderNamex.empty()) senderNamex = ent->client->pers.netname;
    const string& senderName = ::xmod::getClientName(clientIndex);
    Client& actor = g_clientObjects[clientIndex];

	// Disallow when muted - use session helper
	if (::xmod::isClientMuted(clientIndex))
		return;

    vector<string> args;
    if (!Engine::args(args)) return;
    if (!Q_stricmp(args[0].c_str(), "say")) {
        // Chat entry can arrive as one quoted argument or as separate words.
        if (args.size() == 2) {
            string line = args[1];
            for (char &ch : line) {
                if (ch == '\t') ch = ' ';
            }
            args.clear();
            Engine::args(args, line);
        } else {
            args.erase(args.begin());
        }
    }
    if (args.empty()) return;

    using namespace text;
    Buffer ebuf;
    ebuf << xfail( args[0] + " error: " );

    // At this point, we can enforce usage
	if (args.size() < 3) {
		ebuf << ' ' << xvalue( "PLAYER_FILTER" ) << ' ' << xvalue( "MESSAGE..." );
        cmd::printChat( &actor, ebuf );
		return;
	}

    // Find matching clients
    vector<Client*> clients;
    if (cmd::matchClients( args[1], clients, ebuf )) {
        ebuf << " (0 recipients)";
        cmd::printChat( &actor, ebuf );
        return;
    }

    // Build subscriber list
    set<int> subscribers;

    const size_t cmax = clients.size();
    for ( size_t i = 0; i < cmax; i++ ) {
        Client& c = *clients[i];

        // skip if bot
        if (c.gentity.r.svFlags & SVF_BOT)
            continue;

        // skip if self
        if (actor.slot == c.slot)
            continue;

        subscribers.insert( c.slot );
    }

    if (subscribers.empty()) {
        trap_SendServerCommand(clientIndex, XmodChatCommand("tchat", "^3No private message delivered to ",
            XmodChatText(args[1], 63) + "^3 (0 recipients).", " -1 0 0").c_str());
        return;
    }

    // Build admin list
    set<int> admins;

    for (int i = 0; i < level.numConnectedClients; i++) {
        Client& c = g_clientObjects[level.sortedClients[i]];

        // skip if bot
        if (c.gentity.r.svFlags & SVF_BOT)
            continue;

        // skip if self
        if (actor.slot == c.slot)
            continue;

        // skip if on team
        const int team = c.gclient.sess.sessionTeam;
        if (team == TEAM_AXIS || team == TEAM_ALLIES)
            continue;

        // skip if already in subscriber list
        if (subscribers.find( c.slot ) != subscribers.end())
            continue;

        // skip if no privilege
        if (!::xmod::hasClientPrivilege(c.slot, priv::base::pmSpec))
            continue;

        admins.insert( c.slot );
    }

	// Message
    string message;
    str::concatArgs( args, message, 2 );
    if (message.empty() || !::xmod::checkClientNospam(clientIndex)) return;

    // Exclude blocked matches before counting deliveries. They were also
    // excluded from the admin list above, so cannot receive a monitor copy.
    int blocked = 0, lastBlocked = -1;
    for (auto it = subscribers.begin(); it != subscribers.end(); ) {
        if (g_clientObjects[*it].gclient.pers.pmblock && senderLevel <= ::xmod::getClientLevel(*it)) {
            lastBlocked = *it;
            it = subscribers.erase(it);
            ++blocked;
        } else {
            ++it;
        }
    }
    const int delivered = (int)subscribers.size();
    if (blocked) {
        if (blocked == 1)
            ebuf << xvalue(::xmod::getClientNamex(lastBlocked)) << " is blocking private messages.";
        else
            ebuf << xvalue(blocked) << " players are blocking private messages.";
        if (!delivered) ebuf << " (0 recipients)";
        cmd::printChat(&actor, ebuf);
    }
    if (!delivered) return;

    const string notice = XmodChatCommand("cp", "^3Private message from ^7", senderNamex + "^3.", "");
    for (int slot : subscribers) {
        Client& c = g_clientObjects[slot];
        string name = ::xmod::getClientNamex(slot);
        if (name.empty()) name = c.gclient.pers.netname;
        trap_SendServerCommand(slot, XmodPrivateCommand(senderNamex, name, delivered, message, true).c_str());
        trap_SendServerCommand(slot, notice.c_str());
        c.addPmHistory(senderName, message);
    }

    // One silent receipt for the original filter, even for multiple matches.
    const string receipt = XmodPrivateCommand(senderNamex, args[1], delivered, message, false);
    trap_SendServerCommand(actor.slot, receipt.c_str());
    for (int slot : admins)
        trap_SendServerCommand(slot, receipt.c_str());

    // Also log the chat
	G_LogPrintf( "pm: %s -> %s: %s\n", senderName.c_str(), args[1].c_str(), message.c_str() );
}

/*
====================
G_AdminChat

Admin-only chat command (/ma)
Sends a message to all admins with the adminChat privilege
====================
*/
void G_AdminChat( gentity_t *ent, const std::string& message ) 
{
	// Just for good measure
	if (!ent || !ent->client)
		return;

	// Admin chat disabled
	if (!g_adminChat.integer)
		return;

	int clientIndex = ent - g_entities;
    
    // Check if sender has admin chat privilege
    if (!::xmod::hasClientPrivilege(clientIndex, priv::base::adminChat)) {
        trap_SendServerCommand( clientIndex, "chat \"^1You do not have permission to use admin chat.\"" );
        return;
    }
    
    // Get sender info using session helpers
    const std::string& senderNamex = ::xmod::getClientNamex(clientIndex);
    const std::string& senderName = ::xmod::getClientName(clientIndex);
    Client& actor = g_clientObjects[clientIndex];

	// Disallow when muted - use session helper
	if (::xmod::isClientMuted(clientIndex))
		return;

    if (message.empty()) {
        using namespace text;
        Buffer ebuf;
        ebuf << xfail("ma error: ") << xvalue("MESSAGE...");
        cmd::printChat(&actor, ebuf);
        return;
    }
    if (!::xmod::checkClientNospam(clientIndex)) return;

    // Build admin list
    set<int> admins;

    for (int i = 0; i < level.numConnectedClients; i++) {
        Client& c = g_clientObjects[level.sortedClients[i]];

        // skip if bot
        if (c.gentity.r.svFlags & SVF_BOT)
            continue;

        // skip if no privilege
        if (!::xmod::hasClientPrivilege(c.slot, priv::base::adminChat))
            continue;

        admins.insert( c.slot );
    }

    // bail if no admins
    if (admins.empty())
        return;

	// Send to all admins
    {
        const set<int>::iterator max = admins.end();
        for ( set<int>::iterator it = admins.begin(); it != max; it++ ) {
            Client& c = g_clientObjects[*it];

            // Raw chat preserves ET/UTF-8 bytes that the legacy formatting
            // buffer treats as internal control codes.
            trap_SendServerCommand(c.slot, XmodChatCommand("tchat",
                "^3[AdminChat] ^7" + senderNamex + "^3: ", message, " -1 0 0").c_str());
        }
    }

    // Also log the admin chat
	G_LogPrintf( "adminchat: %s: %s\n", senderName.c_str(), message.c_str() );
}

/*
====================
G_PlayDead
====================
*/
void G_PlayDead(gentity_t *ent) 
{
	if (!ent->client)
        return;

	if (!g_playDead.integer)
        return;

	if(G_IsPoisoned( ent ))
		return;

	ent->client->ps.pm_type = PM_PLAYDEAD;
}

/*
====================
Cmd_DropObj_f
Drop the carried objective (flag). Controlled by g_dropObj cvar.
g_dropObj value+1 = max drops per life.
====================
*/
void Cmd_DropObj_f(gentity_t *ent)
{
	if (!ent->client)
		return;

	if (g_dropObj.integer <= 0)
		return;

	if (ent->client->sess.sessionTeam != TEAM_AXIS && ent->client->sess.sessionTeam != TEAM_ALLIES)
		return;

	if (ent->client->ps.stats[STAT_HEALTH] <= 0)
		return;

	// Check if player is carrying an objective
	if (!ent->client->ps.powerups[PW_REDFLAG] && !ent->client->ps.powerups[PW_BLUEFLAG])
	{
		CPx(ent - g_entities, "cp \"You are not carrying an objective.\n\"");
		return;
	}

	// Check drop limit (g_dropObj value + 1 = max drops per life)
	if (ent->client->dropObjCount >= g_dropObj.integer + 1)
	{
		CPx(ent - g_entities, "cp \"You cannot drop the objective any more this life.\n\"");
		return;
	}

	// Drop the objective
	gitem_t *item = NULL;

	if (ent->client->ps.powerups[PW_REDFLAG]) {
		item = BG_FindItem("Red Flag");
		if (!item)
			item = BG_FindItem("Objective");
		ent->client->ps.powerups[PW_REDFLAG] = 0;
	} else if (ent->client->ps.powerups[PW_BLUEFLAG]) {
		item = BG_FindItem("Blue Flag");
		if (!item)
			item = BG_FindItem("Objective");
		ent->client->ps.powerups[PW_BLUEFLAG] = 0;
	}

	if (item) {
		vec3_t angles, velocity, org, offset, mins, maxs;
		trace_t tr;

		VectorCopy( ent->client->ps.viewangles, angles );

		// clamp pitch
		if ( angles[PITCH] < -30 )
			angles[PITCH] = -30;
		else if ( angles[PITCH] > 30 )
			angles[PITCH] = 30;

		AngleVectors( angles, velocity, NULL, NULL );
		VectorScale( velocity, 64, offset );
		offset[2] += ent->client->ps.viewheight / 2.f;
		VectorScale( velocity, 75, velocity );
		velocity[2] += 50 + random() * 35;

		VectorAdd( ent->client->ps.origin, offset, org );

		VectorSet( mins, -ITEM_RADIUS, -ITEM_RADIUS, 0 );
		VectorSet( maxs, ITEM_RADIUS, ITEM_RADIUS, 2*ITEM_RADIUS );

		trap_Trace( &tr, ent->client->ps.origin, mins, maxs, org, ent->s.number, MASK_SOLID );
		VectorCopy( tr.endpos, org );

		gentity_t *flag = LaunchItem(item, org, velocity, ent->s.number);

		flag->s.modelindex2 = ent->s.otherEntityNum2;
		flag->message = ent->message;

		// Clear out player's temp copies
		ent->s.otherEntityNum2 = 0;
		ent->message = NULL;

		ent->client->dropObjCount++;

		CPx(ent - g_entities, "cp \"Objective dropped.\n\"");
	}
}

/*
====================
Cmd_DropWeapon_f
Drop the primary weapon. Controlled by g_allowDropWeapon cvar.
====================
*/
void Cmd_DropWeapon_f(gentity_t *ent)
{
	if (!ent->client)
		return;

	if (!g_allowDropWeapon.integer)
		return;

	if (ent->client->sess.sessionTeam != TEAM_AXIS && ent->client->sess.sessionTeam != TEAM_ALLIES)
		return;

	if (ent->client->ps.stats[STAT_HEALTH] <= 0)
		return;

	weapon_t primaryWeapon = G_GetPrimaryWeaponForClient(ent->client);

	if (primaryWeapon == WP_NONE) {
		CPx(ent - g_entities, "cp \"No weapon to drop.\n\"");
		return;
	}

	G_DropWeapon(ent, primaryWeapon);
}

/*
====================
G_DragCorpse
====================
*/
qboolean G_DragCorpse(gentity_t *dragger, gentity_t *corpse) 
{
	vec3_t	dir, pull, res;
	float dist;

	if (!g_dragCorpse.integer)
        return qfalse;

	VectorSubtract(dragger->r.currentOrigin, corpse->r.currentOrigin, dir);
	dir[2] = 0;
	dist = VectorNormalize(dir);

	// Don't pull corpses past the dragger's head and don't start dragging
	// Until both players look like they're in contact
	if (dist > 85 || dist < 40)
        return qfalse;

	VectorScale(dir, 150, pull);

	// Prevent some zipping around when the corpse doesn't have much friction
	VectorSubtract(pull, corpse->client->ps.velocity, res);

	// No vertical component
	res[2] = 0;

    // Move the player
	VectorAdd(corpse->s.pos.trDelta, res, corpse->s.pos.trDelta );
	VectorAdd(corpse->client->ps.velocity, res, corpse->client->ps.velocity);

	return qtrue;
 }

/*
====================
G_PushPlayer
Mostly lifted from WolfRevivePushEnt
====================
*/
qboolean G_PushPlayer(gentity_t *ent, gentity_t *victim) 
{
	vec3_t	dir, push;

    // Feature disabled
	if (!g_shove.integer)
		return qfalse;

    // Bots cannot use shove unless OBF_SHOVING flag is set
    if ((ent->r.svFlags & SVF_BOT) && !(g_OmniBotFlags.integer & OBF_SHOVING))
        return qfalse;

    // No playdead or dead players
    if (ent->client->ps.eFlags & (EF_PLAYDEAD | EF_DEAD))
        return qfalse;

    // Pushed not too long ago
	if ((level.time - ent->client->pmext.shoveTime) < 500) {
		return qfalse;
	}

	ent->client->pmext.shoveTime = level.time;

	VectorSubtract(victim->r.currentOrigin, ent->r.currentOrigin, dir);

	VectorNormalizeFast(dir);

	VectorScale(dir, (g_shove.value * 5.0f), push);

	if ((fabs(push[2]) > fabs(push[0])) && (fabs(push[2]) > fabs(push[1]))) {
		// player is being boosted
		if(g_shoveNoZ.integer) {
			return qfalse;
		}
		push[2] = g_shove.value;
		push[0] = push[1] = 0;
	}
	else {
		// give them a little hop
		push[2] = 24;
	}

	VectorAdd(victim->s.pos.trDelta, push, victim->s.pos.trDelta);
	VectorAdd(victim->client->ps.velocity, push, victim->client->ps.velocity);

    victim->client->pmext.wasShoved = qtrue;
    victim->client->pmext.shover = ent - g_entities;

    G_AddEvent( victim, EV_GENERAL_SOUND, G_SoundIndex("sound/xmod/push.wav" ));

	return qtrue;
}

/*
====================
G_ClassStealFixWeapons()
A helper for handling weapons for G_ClassSteal
====================
*/
void G_ClassStealFixWeapons(gentity_t* stealer, gentity_t* deadguy) 
{
    // Class tools
	COM_BitClear(stealer->client->ps.weapons, WP_DYNAMITE);
	COM_BitClear(stealer->client->ps.weapons, WP_PLIERS);
	COM_BitClear(stealer->client->ps.weapons, WP_LANDMINE);
	COM_BitClear(stealer->client->ps.weapons, WP_LANDMINE_BBETTY);
	COM_BitClear(stealer->client->ps.weapons, WP_LANDMINE_PGAS);
	COM_BitClear(stealer->client->ps.weapons, WP_SMOKE_BOMB);
	COM_BitClear(stealer->client->ps.weapons, WP_SATCHEL);
	COM_BitClear(stealer->client->ps.weapons, WP_SATCHEL_DET);
	COM_BitClear(stealer->client->ps.weapons, WP_SMOKE_MARKER);
	COM_BitClear(stealer->client->ps.weapons, WP_AMMO);
	COM_BitClear(stealer->client->ps.weapons, WP_MEDKIT);
	COM_BitClear(stealer->client->ps.weapons, WP_MEDIC_SYRINGE);
	COM_BitClear(stealer->client->ps.weapons, WP_MEDIC_ADRENALINE);
	COM_BitClear(stealer->client->ps.weapons, WP_ADRENALINE_SHARE);
	COM_BitClear(stealer->client->ps.weapons, WP_POISON_SYRINGE);
	COM_BitClear(stealer->client->ps.weapons, WP_POISON_GAS);

	// Primary weapons
	COM_BitClear(stealer->client->ps.weapons, WP_FG42);
	COM_BitClear(stealer->client->ps.weapons, WP_FG42SCOPE);
	COM_BitClear(stealer->client->ps.weapons, WP_STEN);
	COM_BitClear(stealer->client->ps.weapons, WP_MP40);
	COM_BitClear(stealer->client->ps.weapons, WP_THOMPSON);
	COM_BitClear(stealer->client->ps.weapons, WP_M97);
	COM_BitClear(stealer->client->ps.weapons, WP_PPSH);
	
    // Heavy weapons
	COM_BitClear(stealer->client->ps.weapons, WP_PANZERFAUST);
	COM_BitClear(stealer->client->ps.weapons, WP_FLAMETHROWER);
	COM_BitClear(stealer->client->ps.weapons, WP_MOBILE_MG42);
	COM_BitClear(stealer->client->ps.weapons, WP_MOBILE_MG42_SET);
	COM_BitClear(stealer->client->ps.weapons, WP_MORTAR);
	COM_BitClear(stealer->client->ps.weapons, WP_MORTAR_SET);

    // Axis rifles
	COM_BitClear(stealer->client->ps.weapons, WP_KAR98);
	COM_BitClear(stealer->client->ps.weapons, WP_GPG40);
	COM_BitClear(stealer->client->ps.weapons, WP_K43);
	COM_BitClear(stealer->client->ps.weapons, WP_K43_SCOPE);

    // Allied rifles
	COM_BitClear(stealer->client->ps.weapons, WP_CARBINE);
	COM_BitClear(stealer->client->ps.weapons, WP_M7);
	COM_BitClear(stealer->client->ps.weapons, WP_GARAND);
	COM_BitClear(stealer->client->ps.weapons, WP_GARAND_SCOPE);

    // Silence pistols are different than regular pistols so swap them
	if (stealer->client->sess.playerType == PC_COVERTOPS) {
		stealer->client->pmext.silencedSideArm = 1;
		COM_BitSet(stealer->client->ps.weapons, WP_SILENCER);
		COM_BitSet(stealer->client->ps.weapons, WP_SILENCED_COLT);

        // Also check for akimbos
		if (COM_BitCheck(stealer->client->ps.weapons, WP_AKIMBO_LUGER)) {
			COM_BitClear(stealer->client->ps.weapons, WP_AKIMBO_LUGER);
			COM_BitSet(stealer->client->ps.weapons, WP_AKIMBO_SILENCEDLUGER);
		}
		else if (COM_BitCheck(stealer->client->ps.weapons, WP_AKIMBO_COLT)) {
			COM_BitClear(stealer->client->ps.weapons, WP_AKIMBO_COLT);
			COM_BitSet(stealer->client->ps.weapons, WP_AKIMBO_SILENCEDCOLT);
		}
	} else {
		stealer->client->pmext.silencedSideArm = 0;
		COM_BitClear(stealer->client->ps.weapons, WP_SILENCER);
		COM_BitClear(stealer->client->ps.weapons, WP_SILENCED_COLT);

        // Also check for akimbos
		if (COM_BitCheck(stealer->client->ps.weapons, WP_AKIMBO_SILENCEDLUGER)) {
			COM_BitClear(stealer->client->ps.weapons, WP_AKIMBO_SILENCEDLUGER);
			COM_BitSet(stealer->client->ps.weapons, WP_AKIMBO_LUGER);
		}
		else if (COM_BitCheck(stealer->client->ps.weapons, WP_AKIMBO_SILENCEDCOLT)) {
			COM_BitClear(stealer->client->ps.weapons, WP_AKIMBO_SILENCEDCOLT);
			COM_BitSet(stealer->client->ps.weapons, WP_AKIMBO_COLT);
 		}
 	}
 
	// Now give the primary weapon
	if (!G_IsWeaponDisabled(stealer, (weapon_t)BODY_WEAPON(deadguy), qtrue) && BG_CanUseWeapon(stealer->client->sess.playerType, stealer->client->sess.sessionTeam, (weapon_t)BODY_WEAPON(deadguy))) {
		COM_BitSet(stealer->client->ps.weapons, BODY_WEAPON(deadguy));
		stealer->client->ps.weapon = BODY_WEAPON(deadguy);
	}
	else if(BODY_TEAM(deadguy) == TEAM_AXIS) {
		COM_BitSet(stealer->client->ps.weapons, WP_MP40);
		stealer->client->ps.weapon = WP_MP40;
	}
	else {
		COM_BitSet(stealer->client->ps.weapons, WP_THOMPSON);
		stealer->client->ps.weapon = WP_THOMPSON;
	}

	// Give the weapon alt fires
	if (COM_BitCheck(stealer->client->ps.weapons, WP_CARBINE)) {
		COM_BitSet(stealer->client->ps.weapons, WP_M7);
	}
	else if (COM_BitCheck(stealer->client->ps.weapons, WP_KAR98)) {
		COM_BitSet(stealer->client->ps.weapons, WP_GPG40);
	}
    else if (COM_BitCheck(stealer->client->ps.weapons, WP_K43)) {
        COM_BitSet(stealer->client->ps.weapons, WP_K43_SCOPE);
    }
    else if (COM_BitCheck(stealer->client->ps.weapons, WP_GARAND)) {
        COM_BitSet(stealer->client->ps.weapons, WP_GARAND_SCOPE);
    }
    else if (COM_BitCheck(stealer->client->ps.weapons, WP_MORTAR)) {
        COM_BitSet(stealer->client->ps.weapons, WP_MORTAR_SET);
    }
    else if (COM_BitCheck(stealer->client->ps.weapons, WP_MOBILE_MG42)) {
        COM_BitSet(stealer->client->ps.weapons, WP_MOBILE_MG42_SET);
    }

    // In order to work right, the player must have ammo, so give them whatever the player had
    stealer->client->ps.ammo[stealer->client->ps.weapon] = BODY_AMMO(deadguy);

	// Give them all the tool-like weapons for the class
	G_AddClassSpecificTools(stealer->client);
}

/*
====================
G_ClassSteal
tjw
====================
*/
qboolean G_ClassSteal(gentity_t *stealer, gentity_t *deadguy) 
{
	if (!g_classChange.integer || cvars::bg_rifleGrenadeWar.ivalue ||
        G_IsClassFull(stealer, stealer->client->sess.sessionTeam, BODY_CLASS(deadguy)))
		return qfalse;
	if (BODY_CLASS(deadguy) == stealer->client->sess.playerType)
		return qfalse;
	if (deadguy->activator)
		return qfalse; // already used corpse
	if (BODY_TEAM(deadguy) >= 4)
		return qfalse;
	if (BODY_VALUE(deadguy) < 250) {
		if(BODY_VALUE(deadguy) == 0) {
			CPx(stealer->s.number, "cp \"Switching Classes\" 1");
		}
		BODY_VALUE(deadguy) += 5;
		return qtrue;
	}

	deadguy->nextthink = deadguy->timestamp + BODY_TIME(BODY_TEAM(deadguy));

	deadguy->activator = stealer;
	deadguy->s.time2 =	1;

	// sound effect
	G_AddEvent(stealer, EV_DISGUISE_SOUND, 0);

	stealer->client->sess.playerType = BODY_CLASS(deadguy);

	G_ClassStealFixWeapons(stealer, deadguy);

	// Jaybird - lose disguise unless specified to keep
	if (!(cvars::bg_covertops.ivalue & COPS_KEEPDISGUISE))
		stealer->client->ps.powerups[PW_OPS_DISGUISED] = 0;

	// I guess this disables future use of the corpse 
	BODY_TEAM(deadguy) += 4;

	ClientUserinfoChanged(stealer->s.clientNum);
    G_AddEvent( stealer, EV_WEAPONSWITCHED, 0 );

	return qtrue;
}

/*
==================
G_UniformSteal
==================
*/
qboolean G_UniformSteal(gentity_t *ent, gentity_t *traceEnt) {
	if (traceEnt->activator)
		return qfalse; //already used corpse
	if (ent->client->sess.playerType != PC_COVERTOPS)
		return qfalse;
	if(ent->health <= 0) 
		return qfalse;
	if (ent->client->ps.powerups[PW_OPS_DISGUISED])
		return qfalse;
	if (ent->client->ps.powerups[PW_BLUEFLAG] ||
		ent->client->ps.powerups[PW_REDFLAG])
		return qfalse;
	if (BODY_TEAM(traceEnt) >= 4)
		return qfalse;
	if (BODY_TEAM(traceEnt) == ent->client->sess.sessionTeam)
		return qfalse;
	if (BODY_VALUE(traceEnt) < 250 ) {
		BODY_VALUE(traceEnt) += 5;
		return qfalse;
	}

	traceEnt->nextthink = traceEnt->timestamp + BODY_TIME(BODY_TEAM(traceEnt));
			
	ent->client->ps.powerups[PW_OPS_DISGUISED] = 1;
	ent->client->ps.powerups[PW_OPS_CLASS_1] = BODY_CLASS(traceEnt) & 1;
	ent->client->ps.powerups[PW_OPS_CLASS_2] = BODY_CLASS(traceEnt) & 2;
	ent->client->ps.powerups[PW_OPS_CLASS_3] = BODY_CLASS(traceEnt) & 4;

	BODY_TEAM(traceEnt) += 4;
	traceEnt->activator = ent;

	traceEnt->s.time2 =	1;

	// sound effect
	G_AddEvent( ent, EV_DISGUISE_SOUND, 0 );

	G_AddSkillPoints( ent, SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS, 5.f );
	G_DebugAddSkillPoints( ent, SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS, 5, "stealing uniform" ); 

	Q_strncpyz( ent->client->disguiseNetname, g_entities[traceEnt->s.clientNum].client->pers.netname, sizeof(ent->client->disguiseNetname) );
	ent->client->disguiseRank = g_entities[traceEnt->s.clientNum].client ? g_entities[traceEnt->s.clientNum].client->sess.rank : 0;

	ClientUserinfoChanged( ent->s.clientNum );

	return qtrue;
}

/*
====================
G_ChatShortcuts
====================
*/
void G_ChatShortcuts(gentity_t *ent, string &buf) {

	if( !g_shortcuts.integer )
		return;

	const char* s = buf.c_str();
	stringstream result;

	while (*s) {
		if ( *s == '[') {
            // Last person who gave you ammo
			if (!Q_strncmp( s, "[a]", 3 ) || !Q_strncmp( s, "[A]", 3 )) {
                result << ent->client->pers.lastammo;
				s += 3;
				continue;
			}

            // Last person who killed you
			if (!Q_strncmp( s, "[d]", 3) || !Q_strncmp( s, "[D]", 3 )) {
                result << ent->client->pers.lastkilled;
				s += 3;
				continue;
			}

            // Last person who gave you health
			if (!Q_strncmp( s, "[h]", 3) || !Q_strncmp( s, "[H]", 3 )) {
                result << ent->client->pers.lasthealth;
				s += 3;
				continue;
			}

            // Last person you killed
			if (!Q_strncmp( s, "[k]", 3) || !Q_strncmp( s, "[K]", 3 )) {
                result << ent->client->pers.lastkill;
				s += 3;
				continue;
			}

            // Your location
			if (!Q_strncmp( s, "[l]", 3) || !Q_strncmp( s, "[L]", 3 )) {
                result << BG_GetLocationString(ent->r.currentOrigin);
				s += 3;
				continue;
			}

            // Your name
			if (!Q_strncmp( s, "[n]", 3) || !Q_strncmp( s, "[N]", 3 )) {
                result << ent->client->pers.netname;
				s += 3;
				continue;
			}

            // Last person who revived you
			if (!Q_strncmp( s, "[r]", 3) || !Q_strncmp( s, "[R]", 3 )) {
                result << ent->client->pers.lastrevive;
				s += 3;
				continue;
			}

            // Player under cursor
			if (!Q_strncmp( s, "[p]", 3) || !Q_strncmp( s, "[P]", 3 )) {
				vec3_t		end;
				vec3_t		forward, right, up, offset;

				AngleVectors (ent->client->ps.viewangles, forward, right, up);
				CalcMuzzlePointForActivate (ent, forward, right, up, offset);
				VectorMA (offset, 8192, forward, end);

                // Check for a player under the cursor
                TraceContext trx(*ent, *ent, MASK_PLAYERSOLID, reinterpret_cast<vec_t(&)[3]>(*offset), reinterpret_cast<vec_t(&)[3]>(*end) );
                if (AbstractBulletModel::fireWorld( trx ) && trx.resultIsPlayer()) {
                    gentity_t* traceEnt = &g_entities[ trx.data.entityNum ];
				    if (ent->client->sess.sessionTeam == traceEnt->client->sess.sessionTeam) {
                        result << traceEnt->client->pers.netname;
					    s += 3;
					    continue;
				    }
                }
	
                // Not pointing at anyone
                result << "nobody";
				s += 3;
				continue;
			}

            // Current health
			if (!Q_strncmp( s, "[s]", 3) || !Q_strncmp( s, "[S]", 3 )) {
                result << ent->health;
				s += 3;
				continue;
			}

            // Current weapon
			if (!Q_strncmp( s, "[w]", 3) || !Q_strncmp( s, "[W]", 3 )) {
				char * weapon;

                // Find description of current weapon
                weapon = G_WeaponNumToStr( (weapon_t)ent->client->ps.weapon );
				if (weapon) {
					result << weapon;
					s += 3;
					continue;
				}

                // No valid weapon
				result << "nothing";
				s += 3;
				continue;
			}

            // Current ammo total for current weapon
			if (!Q_strncmp( s, "[t]", 3) || !Q_strncmp( s, "[T]", 3 )) {
				int total = 0;

                // Get total ammo
				total += ent->client->ps.ammoclip[ent->client->ps.weapon];
				total += ent->client->ps.ammo[ent->client->ps.weapon];

				result << total;
				s += 3;
				continue;
			}
		}

        // Just a normal character
		result << *(s++);
	}

    buf = result.str();

    // Shortcuts expand after the input budget. G_SayTo bounds the complete
    // protocol envelope, so names/locations no longer eat the user's text.
    if (buf.length() > 1000) buf.resize(1000);
}

/*
====================
G_FallDamage
Facilitates goomba kills
From ETPub
====================
*/
void G_FallDamage( gentity_t *ent, int event ) {
	int damage = 0;
	int kb_time = 0;
	gentity_t *victim;

	if ( ent->s.eType != ET_PLAYER ) {
		return;		// not in the player model
	}

	victim = &level.gentities[ent->s.groundEntityNum];
	// groundEntityNum won't be set to the entity number
	// of a wounded player if you landed on one.
	// trace to see if we're on a wounded player.

	if( !victim->client ) {
		trace_t tr;
		vec3_t start, stop;

		VectorCopy( ent->r.currentOrigin, start );
		VectorCopy( ent->r.currentOrigin, stop );
		stop[2] -= 4;
		trap_Trace( &tr, start, NULL, NULL, stop, ent->s.number, MASK_SHOT );
		victim = &level.gentities[tr.entityNum];
		
	}

	switch( event ) {
	case EV_FALL_NDIE:
		damage = 500;
		break;
	case EV_FALL_DMG_50:
		damage = 50;
		kb_time = 1000;
		break;
	case EV_FALL_DMG_25:
		damage = 25;
		kb_time = 500;
		break;
	case EV_FALL_DMG_15:
		damage = 15;
		kb_time = 250;
		break;
	case EV_FALL_DMG_10:
		damage = 10;
		kb_time = 250;
		break;
	case EV_FALL_SHORT:
		break;
	default:
		return;
	}

	if( !g_goomba.integer || !victim || !victim->client || !victim->takedamage ) {
		if( damage ) {
			if( kb_time ) {
				ent->client->ps.pm_time = kb_time;
				ent->client->ps.pm_flags |= PMF_TIME_KNOCKBACK;
			}

			// no normal pain sound
			ent->pain_debounce_time = level.time + 200;
			G_Damage( ent, NULL, NULL, NULL, NULL, damage, 0, MOD_FALLING );
		}
		return;
	}

	// if we make it this far, do goomba damage to victim
	if( !damage )
		damage = 5;

	if( (g_friendlyFire.integer & FF_ENABLE) || !OnSameTeam( ent, victim )) {
		if( kb_time ) {
			victim->client->ps.pm_time = kb_time;
			victim->client->ps.pm_flags |= PMF_TIME_KNOCKBACK;
		}

		// no normal pain sound
		victim->pain_debounce_time = level.time + 200;	
		G_Damage( victim, ent, ent, NULL, NULL, (damage * g_goomba.integer), 0, MOD_GOOMBA );

		G_AddEvent( victim, EV_GENERAL_SOUND, G_SoundIndex("sound/xmod/goomba.wav" ));

        // Check if they died
        if (victim->client->ps.stats[STAT_HEALTH] < 0)
            G_AddSkillPoints( ent, SK_BATTLE_SENSE, 3.f );
	}

	if( damage > 5 ) {
		// faller has a soft landing
		damage = int( damage * 0.2f );
		G_Damage( ent, NULL, NULL, NULL, NULL, damage, 0, MOD_FALLING );
	}
}

/*
================
G_UpdateXmodCS
----------------
Jaybird
Sends Xmod's client side data via server commands (RPCS approach).
This avoids counting towards the 16000 byte MAX_GAMESTATE_CHARS limit.
Data is sent via "xcs" server command instead of configstrings.
If a cvar is here and is a game-tunable it should probably be flagged with CVAR_XMODINFO.
================
*/

/*
================
G_BuildXmodCS
Build the xmod configstring data into the provided buffers.
Used by both G_UpdateXmodCS (broadcast) and G_SendXmodCS (per-client).
================
*/
// The ET protocol replaces '%' in server command strings. Use an ASCII suffix
// on the wire; legacy clients parsing the integer still read the same limit.
static void G_WriteTeamLimit(char *info, const char *key, const Cvar &limit) {
    Info_SetValueForKey(info, key, va("%d%s", limit.ivalue, BG_IsPercent(limit.svalue) ? "p" : ""));
}

static void G_BuildXmodCS( char* cs, int csSize, char* cs2, int cs2Size ) {
    cs[0] = '\0';
    cs2[0] = '\0';

    // XMODINFO - Original CVARs
    Info_SetValueForKey( cs, "jver", XMOD_title );
    Info_SetValueForKey(cs, "imws2", "1");

    // CVARS
    Info_SetValueForKey( cs, "0", cvars::bg_bulletmode.svalue );
    Info_SetValueForKey( cs, "1", cvars::bg_hitmode.svalue );

    Info_SetValueForKey( cs, "2", cvars::bg_ammoUnlimited.svalue );
    Info_SetValueForKey( cs, "3", cvars::bg_ammoFireDelayNudge.svalue );
    Info_SetValueForKey( cs, "4", cvars::bg_ammoNextDelayNudge.svalue );

    Info_SetValueForKey( cs, "5", cvars::bg_dynamiteTime.svalue );
    Info_SetValueForKey( cs, "6", cvars::bg_glow.svalue );
    Info_SetValueForKey( cs, "lsr", cvars::bg_laser.ivalue == 1 ? "1" : "0" );
    Info_SetValueForKey( cs, "7", cvars::bg_misc.svalue );
    Info_SetValueForKey( cs, "8", cvars::bg_panzerWar.svalue );
    Info_SetValueForKey( cs, "9", cvars::bg_poisonSyringes.svalue );
    Info_SetValueForKey( cs, "a", cvars::bg_skills.svalue );
    Info_SetValueForKey( cs, "b", cvars::bg_sniperWar.svalue );
    Info_SetValueForKey( cs, "c", cvars::bg_weapons.svalue );
    Info_SetValueForKey( cs, "d", cvars::bg_wolfrof.svalue );

    // ET clients sanitize percent signs in reliable server commands.
    // Send integer values and mark percentage-based limits separately.
    const cvar::Cvar *const limits[] = { &cvars::bg_maxSoldiers, &cvars::bg_maxMedics,
        &cvars::bg_maxEngineers, &cvars::bg_maxFieldOps, &cvars::bg_maxCovertOps };
    const char *const keys[] = { "sl", "f", "e", "g", "h" };
    int percentMask = 0;
    for (int c = 0; c < NUM_PLAYER_CLASSES; ++c) {
        Info_SetValueForKey(cs, keys[c], va("%d", limits[c]->ivalue));
        if (BG_IsPercent(limits[c]->svalue)) percentMask |= 1 << c;
    }
    Info_SetValueForKey(cs, "cpct", va("%d", percentMask));
    Info_SetValueForKey(cs, "rgw", cvars::bg_rifleGrenadeWar.svalue);

    // Preserve percent limits. Info keys are case-insensitive: legacy K carries PPSh.
    G_WriteTeamLimit(cs, "i", cvars::bg_maxPanzers);
    G_WriteTeamLimit(cs, "j", cvars::bg_maxMG42s);
    G_WriteTeamLimit(cs, "mt", cvars::bg_maxMortars);
    G_WriteTeamLimit(cs, "l", cvars::bg_maxGrenLaunchers);
    G_WriteTeamLimit(cs, "m", cvars::bg_maxFlamers);
    G_WriteTeamLimit(cs, "n", cvars::bg_maxM97s);
    G_WriteTeamLimit(cs, "K", cvars::bg_maxPPSHs);

    // Skill-5 cvars
    Info_SetValueForKey( cs, "o", cvars::bg_sk5_battle.svalue );
    Info_SetValueForKey( cs, "p", cvars::bg_sk5_lightweap.svalue );
    Info_SetValueForKey( cs, "q", cvars::bg_sk5_cvops.svalue );
    Info_SetValueForKey( cs, "r", cvars::bg_sk5_eng.svalue );
    Info_SetValueForKey( cs, "s", cvars::bg_sk5_fdops.svalue );
    Info_SetValueForKey( cs, "t", cvars::bg_sk5_medic.svalue );
    Info_SetValueForKey( cs, "u", cvars::bg_sk5_soldier.svalue );

    // Skill Specific
    Info_SetValueForKey( cs, "v", cvars::bg_covertops.svalue );

    // Fixed physics
    // Force fixedphysicsfps range.  This is per etpub's implementation
    if (cvars::bg_fixedphysicsfps.ivalue < 60)
        cvars::bg_fixedphysicsfps.set("60");
    else if (cvars::bg_fixedphysicsfps.ivalue > 333)
        cvars::bg_fixedphysicsfps.set("333");

    Info_SetValueForKey( cs, "w", cvars::bg_fixedphysics.svalue );
    Info_SetValueForKey( cs, "x", cvars::bg_fixedphysicsfps.svalue );

    Info_SetValueForKey( cs, "z", cvars::bg_proneDelay.svalue );

    // XMODINFO2 - Newer CVARs
    Info_SetValueForKey( cs2, "A", cvars::bg_doubleJump.svalue );
    Info_SetValueForKey( cs2, "B", cvars::bg_djHeight.svalue );
    Info_SetValueForKey( cs2, "csd", va("%d", cvars::bg_crouchStandDelay.ivalue) );
    Info_SetValueForKey( cs2, "scd", va("%d", cvars::bg_standCrouchDelay.ivalue) );
    Info_SetValueForKey( cs2, "C", cvars::bg_weaponsenable.svalue );
    // Match the spawn inventory priority used by SetWolfSpawnWeapons.
    const bool knifeLoadout = g_knifeonly.integer && !cvars::bg_rifleGrenadeWar.ivalue &&
        !(cvars::bg_sniperWar.ivalue && g_sniperWarOptions.integer >= 0);
    Info_SetValueForKey(cs2, "knife", knifeLoadout ? "1" : "0");

    // g_noReload and g_noCharge for bgame
    Info_SetValueForKey( cs2, "D", cvars::g_noReload.svalue );
    Info_SetValueForKey( cs2, "E", cvars::g_noCharge.svalue );

    // g_spawnInvulNoClip for client-side prediction
    Info_SetValueForKey( cs2, "F", va("%i", g_spawnInvulNoClip.integer) );

    // JXAC enabled status - so client knows whether to run anticheat
    Info_SetValueForKey( cs2, "G", cvars::g_jxacEnable.svalue );
    
    // JXAC feature flags - client checks these before sending data
    Info_SetValueForKey( cs2, "H", cvars::g_jxacModuleScan.svalue );      // Module scan enabled
    // Replicate the effective renderer-check gate so toggling either setting
    // also resets the client's one-report latch instead of discarding a report.
    Info_SetValueForKey( cs2, "I", (cvars::g_jxacAntiTamper.ivalue && cvars::g_jxacCheckWallhack.ivalue) ? "1" : "0" );

	// "K" is taken!!! (shit code -> shit fixes)

    // Missile Cameras
    Info_SetValueForKey( cs2, "L", va("%i", g_missileCams.integer) );

    // Custom class max HP active flag
    {
        int hasCustom = 0;
        if ( g_classesMaxHP.string[0] ) {
            int classHP[NUM_PLAYER_CLASSES] = {0};
            int n = sscanf( g_classesMaxHP.string, "%i %i %i %i %i",
                &classHP[PC_SOLDIER], &classHP[PC_MEDIC], &classHP[PC_ENGINEER],
                &classHP[PC_FIELDOPS], &classHP[PC_COVERTOPS] );
            if ( n == NUM_PLAYER_CLASSES ) {
                for ( int i = 0; i < NUM_PLAYER_CLASSES; i++ ) {
                    if ( classHP[i] > 0 ) { hasCustom = 1; break; }
                }
            }
        }
        Info_SetValueForKey( cs2, "M", va("%i", hasCustom) );
    }

}

void G_UpdateXmodCS() {
    char cs[MAX_INFO_STRING];
    char cs2[MAX_INFO_STRING];

    G_BuildXmodCS( cs, sizeof(cs), cs2, sizeof(cs2) );

    trap_SendServerCommand( -1, va("xcs 1 \"%s\"", cs) );
    trap_SendServerCommand( -1, va("xcs 2 \"%s\"", cs2) );
}

/*
================
G_SendXmodCS
----------------
Marks a connecting client for deferred xmod data sends.
Called during ClientBegin. ALL sends are deferred to G_ProcessPendingCommands()
which runs each frame and throttles to CMDS_PER_CLIENT_PER_FRAME to prevent
"CL_GetServerCommand: a reliable command was cycled out".
================
*/
void G_SendXmodCS( int clientNum ) {
    if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
        return;
    }

    // Mark this client for deferred XCS + NCS sends
    jxac::Server::queueForcedCvars(clientNum);
    level.xcsPendingPhase[clientNum] = 0;
    auto &sync = level.ncsClient[clientNum];
    char info[MAX_INFO_STRING];
    trap_GetUserinfo(clientNum, info, sizeof(info));
    sync.supportsAck = !strcmp(Info_ValueForKey(info, "ncsproto"), "1") ? qtrue : qfalse;
    sync.supportsBatch = sync.supportsAck && !strcmp(Info_ValueForKey(info, "ncsbatch"), "1") ? qtrue : qfalse;
    // Keep an outstanding block across resync requests; its ACK releases the new scan.
    if (!sync.supportsAck) sync.awaiting = 0;
    sync.cursor = 0;
    sync.remaining = 0;
    for (int i = 0; i < NCS_MAX; ++i) {
        sync.pending[i] = sync.pending[i] || level.ncs[i][0];
        sync.remaining += sync.pending[i];
    }
}

// XCS phases for per-frame incremental sending.
// Phases 0-2 are fixed commands; phases 3+ are weapon scripts (one per weapon index);
// after all weapons, remaining fixed commands are sent.
#define XCS_PHASE_CS1       0
#define XCS_PHASE_CS2       1
#define XCS_PHASE_SKILLS    2
#define XCS_PHASE_WEAPONS   3  // phases 3 through 3+WP_NUM_WEAPONS-1
#define XCS_PHASE_MAPXP_A   (XCS_PHASE_WEAPONS + WP_NUM_WEAPONS)
#define XCS_PHASE_MAPXP_B   (XCS_PHASE_MAPXP_A + 1)
#define XCS_PHASE_CHARGE    (XCS_PHASE_MAPXP_B + 1)
#define XCS_PHASE_FILTER    (XCS_PHASE_CHARGE + 1)
#define XCS_PHASE_ENDGAME   (XCS_PHASE_FILTER + 1)
#define XCS_PHASE_AWARDS    (XCS_PHASE_ENDGAME + 1)
#define XCS_PHASE_DONE      (XCS_PHASE_AWARDS + 1)

/*
================
G_SendXcsPhased
----------------
Sends one XCS command per call based on the current phase.
Returns 1 if a command was sent, 0 if the phase was skipped (no data).
Advances xcsPendingPhase. Sets to -1 when all phases complete.
================
*/
static int G_SendXcsPhased( int clientNum ) {
    int phase = level.xcsPendingPhase[clientNum];

    if ( phase < 0 || phase >= XCS_PHASE_DONE ) {
        level.xcsPendingPhase[clientNum] = -1;
        return 0;
    }

    int sent = 0;

    switch ( phase ) {
    case XCS_PHASE_CS1: {
        char cs[MAX_INFO_STRING], cs2[MAX_INFO_STRING];
        G_BuildXmodCS( cs, sizeof(cs), cs2, sizeof(cs2) );
        trap_SendServerCommand( clientNum, va("xcs 1 \"%s\"", cs) );
        sent = 1;
        break;
    }
    case XCS_PHASE_CS2: {
        char cs[MAX_INFO_STRING], cs2[MAX_INFO_STRING];
        G_BuildXmodCS( cs, sizeof(cs), cs2, sizeof(cs2) );
        trap_SendServerCommand( clientNum, va("xcs 2 \"%s\"", cs2) );
        sent = 1;
        break;
    }
    case XCS_PHASE_SKILLS: {
        char info[MAX_INFO_STRING] = { '\0' };
        for (int i = 0; i < SK_NUM_SKILLS; i++) {
            Info_SetValueForKey(info, va("skill_%i",i), va("%i %i %i %i %i",
                skillLevels[i][1], skillLevels[i][2], skillLevels[i][3],
                skillLevels[i][4], skillLevels[i][5]));
        }
        trap_SendServerCommand( clientNum, va("xcs s \"%s\"", info) );
        sent = 1;
        break;
    }
    case XCS_PHASE_MAPXP_A:
        if ( level.axisMapsXP[0] ) {
            trap_SendServerCommand( clientNum, va("xcs a \"%s\"", level.axisMapsXP) );
            sent = 1;
        }
        break;
    case XCS_PHASE_MAPXP_B:
        if ( level.alliedMapsXP[0] ) {
            trap_SendServerCommand( clientNum, va("xcs b \"%s\"", level.alliedMapsXP) );
            sent = 1;
        }
        break;
    case XCS_PHASE_CHARGE:
        if ( level.rpcsChargeTimes[0] ) {
            trap_SendServerCommand( clientNum, va("xcs c \"%s\"", level.rpcsChargeTimes) );
            sent = 1;
        }
        break;
    case XCS_PHASE_FILTER:
        if ( level.rpcsFilterCams[0] ) {
            trap_SendServerCommand( clientNum, va("xcs f \"%s\"", level.rpcsFilterCams) );
            sent = 1;
        }
        break;
    case XCS_PHASE_AWARDS:
        if (level.rpcsRoundAwards[0]) {
            trap_SendServerCommand(clientNum, va("xcs awards \"%s\"", level.rpcsRoundAwards));
            sent = 1;
        }
        break;
    case XCS_PHASE_ENDGAME:
        if ( level.rpcsEndgameStats[0] ) {
            trap_SendServerCommand( clientNum, va("xcs e \"%s\"", level.rpcsEndgameStats) );
            sent = 1;
        }
        break;
    default:
        // Weapon script phases (XCS_PHASE_WEAPONS + weaponIndex)
        if ( phase >= XCS_PHASE_WEAPONS && phase < XCS_PHASE_MAPXP_A ) {
            int wpIdx = phase - XCS_PHASE_WEAPONS;
            weaponScriptDef_t *script = G_GetWeaponScript( wpIdx );
            if ( script && script->hasScript ) {
                char wcs[MAX_INFO_STRING];
                G_BuildWeaponScriptInfo(wpIdx, wcs, sizeof(wcs));
                trap_SendServerCommand( clientNum, va("xcs w %i \"%s\"", wpIdx, wcs) );
                sent = 1;
            }
        }
        break;
    }

    level.xcsPendingPhase[clientNum] = phase + 1;
    if ( phase + 1 >= XCS_PHASE_DONE ) {
        level.xcsPendingPhase[clientNum] = -1;
    }

    return sent;
}

/*
================
G_ProcessPendingCommands
----------------
Called every server frame from G_RunFrame.
Processes all deferred reliable commands with per-client throttling:
1. CS_PLAYERS dirty flags: update at most two player slots per frame
2. Per-client XCS pending â†’ sends xcs commands when throttle allows
3. Per-client NCS pending â†’ sends ncs entries when throttle allows
4. NCS dirty flags queue the latest value for each connected human client.

Limited to CMDS_PER_CLIENT_PER_FRAME reliable commands per client per frame
to prevent "CL_GetServerCommand: a reliable command was cycled out".
================
*/
void G_ProcessPendingCommands( void ) {
    // Wait for clients to finish loading after map_restart before sending deferred commands.
    // During loading, clients can't acknowledge reliable commands, so the engine's 128-slot
    // buffer accumulates. Init broadcasts (configstrings, mapconfigs) must be acknowledged
    // first before we add XCS/NCS/CS_PLAYERS to the buffer.
    if ( level.deferredSendDelay > 0 ) {
        level.deferredSendDelay--;
        return;
    }

    // Part 1: Process CS_PLAYERS dirty flags (throttled to 2 per frame total)
    // Each trap_SetConfigstring broadcasts to ALL clients, consuming one reliable
    // command slot per client. With 33+ clients, we keep this very low.
    {
        int csProcessed = 0;
        for ( int i = 0; i < level.maxclients && csProcessed < 2; i++ ) {
            if ( level.csPlayersDirty[i] ) {
                level.csPlayersDirty[i] = qfalse;
                trap_SetConfigstring( CS_PLAYERS + i, level.csPlayersData[i] );
                csProcessed++;
            }
        }
    }

    // Mark current values per recipient, even while an earlier block awaits its ACK.
    for (int i = 0; i < NCS_MAX; ++i) {
        if (!level.ncsDirty[i]) continue;
        level.ncsDirty[i] = qfalse;
        for (int c = 0; c < level.maxclients; ++c) {
            auto &sync = level.ncsClient[c];
            if (level.clients[c].pers.connected == CON_CONNECTED &&
                !(g_entities[c].r.svFlags & SVF_BOT) && !sync.pending[i]) {
                sync.pending[i] = 1;
                ++sync.remaining;
            }
        }
    }

    // Part 2: Process per-client deferred sends (XCS + NCS)
    for ( int c = 0; c < level.maxclients; c++ ) {
        if ( level.clients[c].pers.connected != CON_CONNECTED ) {
            level.xcsPendingPhase[c] = -1;
            memset(&level.ncsClient[c], 0, sizeof(level.ncsClient[c]));
            continue;
        }

        int budget = CMDS_PER_CLIENT_PER_FRAME;
        budget -= jxac::Server::sendPendingForcedCvar(c);

        auto &sync = level.ncsClient[c];
        if (budget <= 0 || (g_entities[c].r.svFlags & SVF_BOT)) continue;
        if (sync.awaiting) {
            // Engine flood protection can discard a client command. Repeat only
            // the marker twice, never the resources. The normal roundhud ACK
            // also confirms this block; a stalled client cannot grow this queue forever.
            if (sync.markerRetries < 2 && level.time >= sync.nextSendTime) {
                ++sync.markerRetries;
                trap_SendServerCommand(c, va("ncsblock %d %d", level.startTime, sync.awaiting));
                sync.nextSendTime = level.time + 2000;
            }
            continue;
        }
        if (!sync.remaining && level.xcsPendingPhase[c] < 0) {
            // Use one free reliable slot, without adding to the NCS ACK window.
            SendPendingRules(c);
            continue;
        }
        if (!sync.supportsAck && level.time < sync.nextSendTime) continue;
        // Bound the combined XCS/NCS window. At most four 1022-byte data
        // commands may await acknowledgement, leaving room for snapshots and chat.
        const int blockSize = 4;
        while (level.xcsPendingPhase[c] >= 0 && budget > 1 && sync.blockEntries < blockSize) {
            const int used = G_SendXcsPhased(c);
            budget -= used;
            sync.blockEntries += used;
            if (used && !sync.supportsAck) break;
        }
        if (!sync.supportsAck && sync.blockEntries) {
            sync.blockEntries = 0;
            sync.nextSendTime = level.time + 100;
            continue;
        }

        int sent = 0;
        while (sync.remaining && sent < budget - (sync.supportsAck ? 1 : 0) && sync.blockEntries < blockSize) {
            int i = sync.cursor;
            sync.cursor = (i + 1) % NCS_MAX;
            if (!sync.pending[i]) continue;
            char command[MAX_STRING_CHARS];
            Com_sprintf(command, sizeof(command), "ncs %i \"%s\"", i, level.ncs[i]);
            sync.pending[i] = 0;
            --sync.remaining;
            // Keep each reliable command within the original single-command limit.
            // Older clients accept only the first index/value pair.
            if (sync.supportsBatch) {
                size_t used = strlen(command);
                for (int count = 1; count < 8 && sync.remaining; ++count) {
                    int next = sync.cursor;
                    while (!sync.pending[next]) next = (next + 1) % NCS_MAX;
                    const char *value = level.ncs[next];
                    if (strpbrk(value, "\"\r\n") || used + strlen(value) + 10 >= sizeof(command)) break;
                    Com_sprintf(command + used, sizeof(command) - used, " %i \"%s\"", next, value);
                    used += strlen(command + used);
                    sync.cursor = (next + 1) % NCS_MAX;
                    sync.pending[next] = 0;
                    --sync.remaining;
                }
            }
            trap_SendServerCommand(c, command);
            ++sent;
            if (!sync.supportsAck) break;
            ++sync.blockEntries;
        }
        // Reliable ordering ensures resource registration precedes the ACK.
        if (sync.supportsAck) {
            if ((sync.remaining || level.xcsPendingPhase[c] >= 0) && sync.blockEntries < blockSize) continue;
            if (!sync.blockEntries) continue;
            sync.blockEntries = 0;
            sync.awaiting = ++level.ncsSequence;
            sync.markerRetries = 0;
            sync.nextSendTime = level.time + 2000;
            trap_SendServerCommand(c, va("ncsblock %d %d", level.startTime, sync.awaiting));
        } else {
            sync.nextSendTime = level.time + 100;
        }
    }
}

/*************************************************
				Poison Syringes
*************************************************/
void G_ResetPoisonEvent( gentity_t *ent, int eventNum ) {
	if (eventNum < MAX_POISONEVENTS && eventNum >= 0) {
		ent->client->pmext.poisonEvents[eventNum] = {};
	}
}

void G_ResetPoisonEvents( gentity_t *ent ) {
	int i;
	if (!ent || !ent->client)
		return;

	for( i = 0; i < MAX_POISONEVENTS; i++ ){
		G_ResetPoisonEvent( ent, i );
	}
}

void G_AddPoisonEvent( gentity_t *ent, gentity_t *attacker, bool fromKnife ) {
	int best = -1;
	int besttime = 0;
	int i;

	if (!ent || !ent->client || !attacker || !attacker->client)
		return;

	for( i = 0; i < MAX_POISONEVENTS; i++ ) {
		if( !ent->client->pmext.poisonEvents[i].fireTime ) {
			best = i;
			break;
		}

		if( best == -1 || ent->client->pmext.poisonEvents[i].fireTime < besttime ) {
			besttime = ent->client->pmext.poisonEvents[i].fireTime;
			best = i;
			continue;
		}
	}

	ent->client->pmext.poisonEvents[best].fireTime = level.time;
	ent->client->pmext.poisonEvents[best].poisoner = attacker-g_entities;
	ent->client->pmext.poisonEvents[best].fromKnife = fromKnife;
}

void G_RunPoisonEvents( gentity_t *ent ) {
	gentity_t *attacker;
	int i;

	if( !ent || !ent->client )
		return;

	for( i = 0; i < MAX_POISONEVENTS; i++ ) {
		if( ent->client->pmext.poisonEvents[i].fireTime && ent->client->pmext.poisonEvents[i].fireTime < level.time ) {

			// Error check the attacker
			attacker = g_entities + ent->client->pmext.poisonEvents[i].poisoner;
			if( !attacker || !attacker->client || !ISONTEAM(attacker) ) {
				G_ResetPoisonEvent( ent, i );
				continue;
			}

			// Set next interval
			ent->client->pmext.poisonEvents[i].fireTime = level.time + POISONINTERVAL;

			// Damage
			if ((g_friendlyFire.integer & FF_ENABLE) || !OnSameTeam( ent, attacker )) {
				// Attribute only this tick. A victim may have poison from multiple sources.
				gclient_t *patient = ent->client;
				patient->knifePoisonTick = patient->pmext.poisonEvents[i].fromKnife;
				G_Damage( ent, attacker, attacker, 0, 0, (int)BG_WeaponScriptValue(WP_POISON_SYRINGE, WSF_DAMAGE, POISONDAMAGE), 0, MOD_POISON_SYRINGE );
				patient->knifePoisonTick = false;
				// XP
				if( !OnSameTeam( ent, attacker ) ) {
					G_AddSkillPoints( attacker, SK_BATTLE_SENSE, 0.5f );
				} else {
					G_LoseSkillPoints( attacker, SK_BATTLE_SENSE, 0.5f );
				}
			}
		}
	}
}

qboolean G_IsPoisoned( gentity_t *ent ) {
	int i;

	if (!ent || !ent->client)
		return qfalse;

	for( i = 0; i < MAX_POISONEVENTS; i++ ) {
		if( ent->client->pmext.poisonEvents[i].fireTime )
			return qtrue;
	}

	return qfalse;
}

void G_CurePoisonFromHealth(gentity_t *patient, gentity_t *provider, poisonCureSource_t source) {
    if (!(g_poisonCure.integer & source)) return;

    int eligible[MAX_POISONEVENTS];
    int count = 0;
    for (int i = 0; i < MAX_POISONEVENTS; ++i) {
        const auto &event = patient->client->pmext.poisonEvents[i];
        if (!event.fireTime) continue;
        if ((g_poisonCure.integer & CURE_EXCLUDE_POISONER) && provider &&
            event.poisoner == provider->s.number) continue;
        eligible[count++] = i;
    }
    if (count) G_ResetPoisonEvent(patient, eligible[rand() % count]);
}

/*
===============
G_PlaySound_Cmd
---------------
Jaybird
Plays a full volume sound for a given player
===============
*/
void G_PlaySound_Cmd( void )
{
    vector<string> args;
    Engine::args(args);

    if (args.size() < 2 || args.size() > 3) {
        G_Printf("usage: playsound [name|#] <sound>\n");
        return;
    }

    if (args.size() == 3) {
        Client* client;
        text::Buffer ebuf;
        if (cmd::matchClient(args[1].c_str(), client, ebuf)) {
            text::Buffer buf;
            buf << "playsound: " << ebuf;
            cmd::print(NULL, buf, false);
            return;
        }

    	int index = G_SoundIndex(args[2].c_str());
        gentity_t* ent = G_TempEntity(client->gentity.r.currentAngles, EV_GLOBAL_CLIENT_SOUND);
        ent->s.teamNum = client->slot;
        ent->s.eventParm = index;
    } else {
		G_globalSound(args[1].c_str());
	}
}

/*
==================
G_PlaySoundEnv_Cmd
------------------
Jaybird
Plays a sound in relative to a player's position
==================
*/
void G_PlaySoundEnv_Cmd(void)
{
    vector<string> args;
    Engine::args(args);

    if (args.size() != 3) {
		G_Printf("usage: playsound_env <name|#> <sound>\n");
		return;
	}

    Client* client;
    text::Buffer ebuf;
    if (cmd::matchClient(args[1], client, ebuf)) {
        text::Buffer buf;
        buf << "playsound_env: " << ebuf;
        cmd::print(NULL, buf, false);
        return;
    }

	int index = G_SoundIndex(args[2].c_str());
	G_Sound(&client->gentity, index);
}

/*
=====================
Shoutcaster Functions
---------------------
The following functions handle the logging in/assignment
of players to be designated as shoutcasters
=====================
*/
void G_ShoutcasterLogin(gentity_t *ent)
{
    if (!ent) {
        G_Printf("Console cannot login to shoutcaster.\n");
        return;
    }

	if (ent->client->sess.shoutcaster) {
		CP("print \"You are already a shoutcaster.\n\"");
		return;
	}

	if (!*g_shoutcastpassword.string) {
		CP("print \"Sorry, shoutcasters are disabled on this server.\n\"");
		return;
	}

    vector<string> args;
    Engine::args(args);

    if (args.size() != 2) {
		CP(va("print \"Usage: %s <password>\n\"", args[0].c_str()));
		return;
	}

	if (args[1] != g_shoutcastpassword.string) {
		CP("print \"Invalid shoutcaster password!\n\"");
		return;
	}

	ent->client->sess.shoutcaster = 1;
	ClientUserinfoChanged(ent-g_entities);
}

void G_ShoutcasterLogout(gentity_t *ent)
{
    if (!ent) {
        G_Printf("Console cannot logout of shoutcaster\n");
        return;
    }

	if (!ent->client->sess.shoutcaster) {
		CP("print \"You are not a shoutcaster.\n\"");
		return;
	}

	ent->client->sess.shoutcaster = 0;
	ClientUserinfoChanged(ent-g_entities);
}

void G_MakeShoutcaster()
{
    vector<string> args;
    Engine::args(args);

    if (args.size() != 2) {
		G_Printf("print \"Usage: %s <name|#>\n\"", args[0].c_str());
		return;
	}

    text::Buffer ebuf;
    Client* client;
    if (cmd::matchClient(args[1], client, ebuf)) {
        text::Buffer buf;
        buf << args[0] << ": " << ebuf;
        cmd::print(NULL, buf);
        return;
    }

    client->gclient.sess.shoutcaster = 1;
    ClientUserinfoChanged(client->slot);
}

void G_RemoveShoutcaster()
{
    vector<string> args;
    Engine::args(args);

    if (args.size() != 2) {
		G_Printf("print \"Usage: %s <name|#>\n\"", args[0].c_str());
		return;
	}

    text::Buffer ebuf;
    Client* client;
    if (cmd::matchClient(args[1], client, ebuf)) {
        text::Buffer buf;
        buf << args[0] << ": " << ebuf;
        cmd::print(NULL, buf);
        return;
    }

    client->gclient.sess.shoutcaster = 0;
    ClientUserinfoChanged(client->slot);
}

/*
==================
G_LiveUniformSteal
==================
*/
qboolean G_LiveUniformSteal(gentity_t *ent, gentity_t *traceEnt) {

	if (!(cvars::bg_covertops.ivalue & COPS_LIVEUNI))
		return qfalse;
	if ( G_HasJayFlag( traceEnt, 1, JF_LOSTPANTS ))
		return qfalse; //already lost uniform
	if (ent->client->sess.playerType != PC_COVERTOPS)
		return qfalse;
	if (ent->health <= 0) 
		return qfalse;
	if (ent->client->ps.powerups[PW_OPS_DISGUISED])
		return qfalse;
	if (ent->client->ps.powerups[PW_BLUEFLAG] || ent->client->ps.powerups[PW_REDFLAG])
		return qfalse;
	if (traceEnt->stealProgress < 250 ) {
		traceEnt->stealProgress += 5;
		traceEnt->stealTime = level.time;
		return qfalse;
	}

	// Reset steal time in case they lose their uni again :X
	traceEnt->stealProgress = 0;

	ent->client->ps.powerups[PW_OPS_DISGUISED] = 1;
	ent->client->ps.powerups[PW_OPS_CLASS_1] = traceEnt->client->sess.playerType & 1;
	ent->client->ps.powerups[PW_OPS_CLASS_2] = traceEnt->client->sess.playerType & 2;
	ent->client->ps.powerups[PW_OPS_CLASS_3] = traceEnt->client->sess.playerType & 4;

	// Take away their uniform
	G_SetJayFlag( traceEnt, 1, JF_LOSTPANTS );
	traceEnt->client->ps.powerups[PW_OPS_DISGUISED] = 0;

	// And give stealer's back
	G_RemoveJayFlag( ent, 1, JF_LOSTPANTS );

	// sound effect
	G_AddEvent( ent, EV_DISGUISE_SOUND, 0 );

	G_AddSkillPoints( ent, SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS, 5.f );
	G_DebugAddSkillPoints( ent, SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS, 5, "stealing uniform of a live player" ); 

	Q_strncpyz( ent->client->disguiseNetname, g_entities[traceEnt->s.clientNum].client->pers.netname, sizeof(ent->client->disguiseNetname) );
	ent->client->disguiseRank = g_entities[traceEnt->s.clientNum].client ? g_entities[traceEnt->s.clientNum].client->sess.rank : 0;

	ClientUserinfoChanged( ent->s.clientNum );

	return qtrue;
}

/*
====================
G_UniformRestore
Jaybird
====================
*/
qboolean G_UniformRestore(gentity_t *stealer, gentity_t *deadguy) 
{
	if ( !G_HasJayFlag( stealer, 1, JF_LOSTPANTS ))
		return qfalse;
	if (deadguy->activator)
		return qfalse; // already used corpse
	if (BODY_TEAM(deadguy) >= 4)
		return qfalse;
	if (BODY_VALUE(deadguy) < 250) {
		BODY_VALUE(deadguy) += 5;
		return qtrue;
	}

	deadguy->nextthink = deadguy->timestamp + BODY_TIME(BODY_TEAM(deadguy));

	deadguy->activator = stealer;
	deadguy->s.time2 =	1;

	// sound effect
	G_AddEvent(stealer, EV_DISGUISE_SOUND, 0);

	// I guess this disables future use of the corpse 
	BODY_TEAM(deadguy) += 4;

	G_RemoveJayFlag( stealer, 1, JF_LOSTPANTS );

	return qtrue;
}

/*
===================
JayFlags functions
===================
*/
void G_SetJayFlag( gentity_t *ent, int set, int flag ) {
	if( !ent || !ent->client )
		return;

	if( set == 1 ) {
		ent->client->ps.persistant[PERS_JAYFLAGS1] |= flag;
		ent->s.effect1Time |= flag;
	}
	else if( set == 2 ) {
		ent->client->ps.persistant[PERS_JAYFLAGS2] |= flag;
		ent->s.effect2Time |= flag;
	}
}

void G_RemoveJayFlag( gentity_t *ent, int set, int flag ) {
	if( !ent || !ent->client )
		return;

	if( set == 1 ) {
		ent->client->ps.persistant[PERS_JAYFLAGS1] &= ~flag;
		ent->s.effect1Time &= ~flag;
	}
	else if( set == 2 ) {
		ent->client->ps.persistant[PERS_JAYFLAGS2] &= ~flag;
		ent->s.effect2Time &= ~flag;
	}
}

qboolean G_HasJayFlag( gentity_t *ent, int set, int flag ) {
	if( !ent || !ent->client )
		return qfalse;
	if( set == 1 ) {
		if( ent->client->ps.persistant[PERS_JAYFLAGS1] & flag )
			return qtrue;
		if( ent->s.effect1Time & flag )
			return qtrue;
	}
	else if( set == 2 ) {
		if( ent->client->ps.persistant[PERS_JAYFLAGS2] & flag )
			return qtrue;
		if( ent->s.effect2Time & flag )
			return qtrue;
	}
	return qfalse;
}

/*
=============
G_SkillForMod
-------------
Jaybird
Returns a skill for a given method of death
=============
*/
int G_SkillForMOD( int wp ) {
	switch( wp ) {
		case MOD_KNIFE:
		case MOD_THROWING_KNIFE:
		case MOD_LUGER:
		case MOD_COLT:
		case MOD_MP40:
		case MOD_THOMPSON:
		case MOD_STEN:
		case MOD_GARAND:
		case MOD_SILENCER:
		case MOD_FG42:
		case MOD_CARBINE:
		case MOD_KAR98:
		case MOD_SILENCED_COLT:
		case MOD_K43:
		case MOD_AKIMBO_COLT:
		case MOD_AKIMBO_LUGER:
		case MOD_AKIMBO_SILENCEDCOLT:
		case MOD_AKIMBO_SILENCEDLUGER:
		case MOD_GRENADE_LAUNCHER:
		case MOD_GRENADE_PINEAPPLE:
		case MOD_SMOKEGRENADE:
		case MOD_PPSH:
		case MOD_M97:
			return SK_LIGHT_WEAPONS;
		case MOD_MOBILE_MG42:
		case MOD_MACHINEGUN:
		case MOD_BROWNING:
		case MOD_MG42:
		case MOD_PANZERFAUST:
		case MOD_FLAMETHROWER:
		case MOD_MORTAR:
			return SK_HEAVY_WEAPONS;
		case MOD_GARAND_SCOPE:
		case MOD_K43_SCOPE:
		case MOD_FG42SCOPE:
		case MOD_SATCHEL:
		case MOD_POISON_GAS:
			return SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS;
		case MOD_DYNAMITE:
		case MOD_LANDMINE:
		case MOD_GPG40:
		case MOD_M7:
			return SK_EXPLOSIVES_AND_CONSTRUCTION;
		case MOD_ARTY:
		case MOD_AIRSTRIKE:
			return SK_SIGNALS;
		case MOD_POISON_SYRINGE:
        case MOD_GOOMBA:
            return SK_BATTLE_SENSE;
		default:
			return -1;
	}
}

/*
==================
G_CanisterKickTouch
------------------
Touch handler for kicking canisters (grenades, airstrikes, smokegrenades)
when g_canisterKick is enabled.
==================
*/
void G_CanisterKickTouch( gentity_t *ent, gentity_t *other, trace_t *trace ) {
	vec3_t kickDir, kickVel;
	float kickDistance;
	float velocitySq;

	// Debug output
	if( g_developer.integer ) {
		G_Printf("G_CanisterKickTouch called: ent=%d, other=%d\n", 
			ent ? (int)(ent - g_entities) : -1, 
			other ? (int)(other - g_entities) : -1);
	}

	// Only clients can kick canisters
	if( !other->client ) {
		if( g_developer.integer ) G_Printf("  -> Failed: other is not a client\n");
		return;
	}

	// Must be enabled
	if( !g_canisterKick.integer ) {
		if( g_developer.integer ) G_Printf("  -> Failed: g_canisterKick is disabled\n");
		return;
	}

	// Don't kick if the canister is moving very fast (airborne at high speed)
	// Grenades can be kicked when they've slowed down to reasonable speeds
	velocitySq = VectorLengthSquared( ent->s.pos.trDelta );
	if( velocitySq > SQR(300) ) {
		if( g_developer.integer ) G_Printf("  -> Failed: velocity too high (%.0f > %d)\n", sqrt(velocitySq), 300);
		return;
	}

	// Get the kick direction based on player's facing direction
	VectorCopy( other->client->ps.viewangles, kickDir );
	kickDir[PITCH] = 0;  // Only use yaw for horizontal direction
	AngleVectors( kickDir, kickVel, NULL, NULL );

	// Get kick distance from cvar (default 250)
	kickDistance = g_canisterKickDistance.value;
	if( kickDistance < 50 ) {
		kickDistance = 50;  // Minimum kick
	} else if( kickDistance > 1000 ) {
		kickDistance = 1000;  // Maximum kick
	}

	// Apply kick velocity
	VectorScale( kickVel, kickDistance, kickVel );
	kickVel[2] = kickDistance * 0.4f;  // Give it some height proportional to distance

	// Update the trajectory
	VectorCopy( ent->r.currentOrigin, ent->s.pos.trBase );
	VectorCopy( kickVel, ent->s.pos.trDelta );
	ent->s.pos.trType = TR_GRAVITY;
	ent->s.pos.trTime = level.time;

	// Set new owner if enabled
	if( g_canisterKickOwner.integer && other->client ) {
		ent->r.ownerNum = other->s.number;
		ent->parent = other;
		ent->s.teamNum = other->client->sess.sessionTeam;
	}

	// Debug: Kick succeeded!
	if( g_developer.integer ) {
		G_Printf("  -> SUCCESS! Kicked canister with distance=%.0f, velocity=(%.0f, %.0f, %.0f)\n",
			kickDistance, kickVel[0], kickVel[1], kickVel[2]);
	}

	// Play kick sound
	G_AddEvent( ent, EV_GENERAL_SOUND, G_SoundIndex("sound/xmod/push.wav" ));
}

/*
==================
G_IsKickableCanister
------------------
Check if a weapon type is a kickable canister
==================
*/
qboolean G_IsKickableCanister( int weapon ) {
	switch( weapon ) {
		case WP_GRENADE_LAUNCHER:
		case WP_GRENADE_PINEAPPLE:
		case WP_SMOKE_MARKER:
		case WP_SMOKE_BOMB:
		case WP_POISON_GAS:
		case WP_BOMB_ALLIES:
		case WP_BOMB:
			return qtrue;
		default:
			return qfalse;
	}
}

/*
==================
ThrowingKnifeTouch
------------------
Jaybird - handle ammo pickup of idle
throwing knives.
==================
*/
void ThrowingKnifeTouch( gentity_t *ent, gentity_t *other, trace_t *trace) {
	ent->active = qfalse;

	// Only clients can pick knives up.
	if( !other->client ) {
		return;
   }

	// Give ammo if they can.
	if( other->client->ps.ammo[BG_FindClipForWeapon(WP_KNIFE)] < BG_MaxAmmoForWeapon( WP_KNIFE, 0 ))
		other->client->ps.ammo[BG_FindClipForWeapon(WP_KNIFE)]++;
	else
		return;

	// Pickup Sound
	if( ent->noise_index )
		G_AddEvent( other, EV_GENERAL_SOUND, ent->noise_index );

	// Item Pickup event
	if( other->client->pers.predictItemPickup )
		G_AddPredictableEvent( other, EV_ITEM_PICKUP, ent->s.modelindex );
	else
		G_AddEvent( other, EV_ITEM_PICKUP, ent->s.modelindex );

	// Cleanup
	ent->freeAfterEvent =	qtrue;
	ent->flags |=			FL_NODRAW;
	ent->r.svFlags |=		SVF_NOCLIENT;
	ent->s.eFlags |=		EF_NODRAW;
	ent->r.contents =		0;
	ent->nextthink =		0;
	ent->think =			0;
}

qboolean IsReflectable( int mod ) {
	switch( mod ) {
	case MOD_MACHINEGUN:
	case MOD_BROWNING:
	case MOD_MG42:
	case MOD_GRENADE:
	case MOD_ROCKET:
	case MOD_KNIFE:
	case MOD_LUGER:
	case MOD_COLT:
	case MOD_MP40:
	case MOD_THOMPSON:
	case MOD_STEN:
	case MOD_GARAND:
	case MOD_SNOOPERSCOPE:
	case MOD_SILENCER:
	case MOD_FG42:
	case MOD_FG42SCOPE:
	case MOD_PANZERFAUST:
	case MOD_GRENADE_LAUNCHER:
	case MOD_FLAMETHROWER:
	case MOD_GRENADE_PINEAPPLE:
	case MOD_MAPMORTAR:
	case MOD_MAPMORTAR_SPLASH:
	case MOD_CARBINE:
	case MOD_KAR98:
	case MOD_GPG40:
	case MOD_M7:
	case MOD_SATCHEL:
	case MOD_MOBILE_MG42:
	case MOD_SILENCED_COLT:
	case MOD_GARAND_SCOPE:
	case MOD_K43:
	case MOD_K43_SCOPE:
	case MOD_MORTAR:
	case MOD_AKIMBO_COLT:
	case MOD_AKIMBO_LUGER:
	case MOD_AKIMBO_SILENCEDCOLT:
	case MOD_AKIMBO_SILENCEDLUGER:
	case MOD_SMOKEGRENADE:
	case MOD_POISON_SYRINGE:
	case MOD_THROWING_KNIFE:
	case MOD_PPSH:
    case MOD_M97:
		return qtrue;
	}
	return qfalse;
}

void G_TeamDamageRestriction( gentity_t *ent ) {
	bool counted[WS_MAX] = {};
	int friendly = 0;
	int hits = 0;
	int i;
	unsigned int j;
	float percent;

	if( g_teamDamageRestriction.integer <= 0 )
		return;

	// Get totals
	for( i = 0; i < MOD_NUM_MODS; i++ ) {
		if( !IsReflectable( i ))
			continue;

		if(( j = G_weapStatIndex_MOD( i )) >= WS_MAX || counted[j] )
			continue;

		counted[j] = true;
		hits += ent->client->sess.aWeaponStats[j].totalHits;
		friendly += ent->client->sess.aWeaponStats[j].friendlyHits;
	}

	// No hits yet!
	if( !hits )
		return;

	// Percentage
	percent = (float)friendly / (float)hits * 100.f;

	// Do nothing if below minimum hits
	if( friendly < g_teamDamageMinHits.integer )
		return;

	if( cmd::entityHasPermission( ent, priv::base::voteImmunity ) ||
        cmd::entityHasPermission( ent, priv::base::immunity ))
		return;

	// Kick 'em?
	if( (int)percent > g_teamDamageRestriction.integer ) {
		trap_DropClient( ent-g_entities, va( "You have been automatically kicked because %.0f percent of your shots were friendly fire shots.", percent ), cache::kickTime );
	}
}

void G_AuthCheck( gentity_t *ent, char *version ) {
	char userinfo[MAX_INFO_STRING];

	if( !ent || !ent->client )
		return;

	if( !ent->clientCheckAlarm )
		return;

	trap_GetUserinfo( ent-g_entities, userinfo, sizeof( userinfo ));

	// Check Xmod version
	if( !version || !*version ) {
		version = Info_ValueForKey( userinfo, "cg_xmod_title" );
	}

	if( !*version )
		version = "[MISSING INFO]";
	else if( !Q_stricmp( version, XMOD_title ))
		version = "";

	// Jaybird - just warn them.  ET Client is too buggy.
	if( *version ) {
		CP( "cpm \"\n^1IMPORTANT: ^3See your console for a game warning!\"" );
		CP( "print \"^3*** ^1Invalid client detected ^3***^7\n\"" );
		CP( va( "print \"^xDetected: ^1%s\n^xRequired: ^2%s\n\"", version, XMOD_title));
		CP( "print \"^3This server requires the ^2" XMOD_title " ^3client.\n\"" );
		CP( "print \"^3This might be fixed by closing and restarting your game.\n\"" );
		CP( "print \"^3If a restart fails, please notify a server admin for possible server misconfiguration.^7\n\n\"" );
	}

	// They pass the server checks
	ent->clientCheckAlarm = 0;
}

void G_UpdateUptime() {
    static int lastUpdate = 0;

    char buffer[32];
    time_t now;
    time_t delta;

    now = time(0);

    if ((now - lastUpdate) < 60)
        return;

    lastUpdate = now;

    if (sv_uptimeStamp.integer < 0) {
        trap_Cvar_Set("sv_uptimeStamp", va("%ld", now));
        delta = 0;
    }
    else {
        delta = now - sv_uptimeStamp.integer;
    }

    if (delta < 0)
        delta = 0;

    Com_sprintf(buffer, sizeof(buffer), "%02dd%02dh%02dm",
        (int)( delta         / 86400 ),
        (int)( delta % 86400 /  3600 ),
        (int)( delta %  3600 /    60 ));

    trap_Cvar_Set("sv_uptime", buffer);
}

bool G_MutePlayer(gentity_t* ent, string muter, string reason, int durationOverride)
{
    int clientNum = ent - g_entities;
    
    // Check if already muted using session helper
    if (::xmod::isClientMuted(clientNum)) {
        return false;
    }

    // Set mute on both session and User
    ::xmod::setClientMuted(clientNum, true);
    
    // Set additional mute info using global helper
    time_t muteTime = time(NULL);
    const int seconds = durationOverride >= 0 ? durationOverride : str::toSeconds(g_muteTime.string);
    const time_t muteExpiry = seconds > 0 ? muteTime + seconds : 0;
    ::xmod::setClientMuteData(clientNum, muteTime, reason, SanitizeString(muter, false), muter, muteExpiry);

    // Sync to SQLite database
    if (xmod::g_database && xmod::g_database->isOpened() && 
        xmod::g_sessions[clientNum] && xmod::g_sessions[clientNum]->isAuthenticated()) {
        int userId = xmod::g_sessions[clientNum]->getUserId();
        if (userId > 0) {
            if (!xmod::g_database->setMuteData(userId, true, muteTime, muteExpiry, reason, muter)) {
                G_Printf("^1G_MutePlayer: Failed to update muted status in SQLite for user %d\n", userId);
            }
        }
    }

    ClientUserinfoChanged(ent->s.number);

    return true;
}

bool G_UnmutePlayer(gentity_t* ent)
{
    int clientNum = ent - g_entities;
    
    // Check if not muted using session helper
    if (!::xmod::isClientMuted(clientNum)) {
        return false;
    }

    // Set unmute on both session and User
    ::xmod::setClientMuted(clientNum, false);
    
    // Clear additional mute info using global helper
    ::xmod::clearClientMuteData(clientNum);

    // Sync to SQLite database
    if (xmod::g_database && xmod::g_database->isOpened() && 
        xmod::g_sessions[clientNum] && xmod::g_sessions[clientNum]->isAuthenticated()) {
        int userId = xmod::g_sessions[clientNum]->getUserId();
        if (userId > 0) {
            if (!xmod::g_database->setMuteData(userId, false, 0, 0, "", "")) {
                G_Printf("^1G_UnmutePlayer: Failed to update muted status in SQLite for user %d\n", userId);
            }
        }
    }

    ClientUserinfoChanged(ent->s.number);

    return true;
}

bool G_NospamPlayer(gentity_t* ent, time_t expiry)
{
    int clientNum = ent - g_entities;
    
    if (::xmod::isClientNospammed(clientNum)) {
        return false;
    }

    if (!::xmod::saveClientNospam(clientNum, expiry ? expiry : (time_t)-1)) return false;
    ::xmod::setClientNospammed(clientNum, true);
    ::xmod::setClientNospamExpiry(clientNum, expiry);
    ::xmod::setClientNospamLastChat(clientNum, 0);

    return true;
}

bool G_UnnospamPlayer(gentity_t* ent)
{
    int clientNum = ent - g_entities;
    
    if (!::xmod::isClientNospammed(clientNum)) {
        return false;
    }

    // An expired database row also restores as inactive. A cleanup write error
    // must not keep retrying/notifying every user command after expiration.
    const time_t expiry = ::xmod::getClientNospamExpiry(clientNum);
    if (!::xmod::saveClientNospam(clientNum, 0) && !(expiry > 0 && expiry <= time(NULL))) return false;
    ::xmod::setClientNospammed(clientNum, false);
    ::xmod::setClientNospamExpiry(clientNum, 0);
    ::xmod::setClientNospamLastChat(clientNum, 0);

    return true;
}

void G_BanPlayer(gentity_t* ent, string banner, string reason, int duration)
{
    int clientNum = ent - g_entities;
    time_t expires = duration ? time(NULL) + duration : 0; // 0 is a permanent ban
    
    // Get user info using session helpers
    string guid = ::xmod::getClientGuid(clientNum);
    string name = ::xmod::getClientName(clientNum);
    string hwid = "";  // Get HWID from authenticated session if available
    string ip = ::xmod::getClientIp(clientNum);
    
    // Check if this is a fake GUID using global helper
    bool isFakeGuid = ::xmod::isClientFakeGuid(clientNum);
    
    // If this is a fake GUID, we need to generate a permanent fake GUID
    if (isFakeGuid) {
        // Construct GUID - exactly 40 characters to match xmodguid format
        // BANLOC(6) + timestamp(10) + random hex(24) = 40 chars
        stringstream guidstream;
        guidstream << "BANLOC"
            << setw(10) << setfill('0') << dec << time(NULL)
            << hex << setfill('0')
            << setw(6) << ((rand() & 0xFFFFFF))   // 6 hex digits (000000-FFFFFF)
            << setw(6) << ((rand() & 0xFFFFFF))   // 6 hex digits
            << setw(6) << ((rand() & 0xFFFFFF))   // 6 hex digits
            << setw(6) << ((rand() & 0xFFFFFF));  // 6 hex digits
        guid = guidstream.str();

        // Ensure exactly 40 characters (should be guaranteed by above)
        if (guid.length() != 40) {
            if (guid.length() > 40) {
                guid.resize(40);
            } else {
                guid.append(40 - guid.length(), '0');
            }
        }
    }

    // Get HWID from xmod session if available
    if (xmod::g_sessions[clientNum] && xmod::g_sessions[clientNum]->isAuthenticated()) {
        hwid = xmod::g_sessions[clientNum]->getHwid();
    }
    
    // Add ban to SQLite database
    if (xmod::g_database && xmod::g_database->isOpened()) {
        xmod::g_database->banUser(guid, hwid, ip, name, banner, reason, expires);
    }
}

///////////////////////////////////////////////////////////////////////////////

namespace cache {
    string kickDuration;
    string kickMessage;
    int    kickTime;
} // namespace cache

///////////////////////////////////////////////////////////////////////////////
// AntiRush System
///////////////////////////////////////////////////////////////////////////////

// Per-map list of protected objective names loaded from antirush_objectives.cfg.
// Only objectives explicitly listed are protected. If empty, antirush is inactive for this map.
static vector<string> antirushProtectedObjectives;

/*
===================
G_AntiRushLoadConfig

Reads antirush_objectives.cfg and populates antirushProtectedObjectives
with the objective names configured for the current map.
Only maps listed in the config file will have antirush protection.
Multiple objectives per map are supported (one entry per line).

File format (one entry per line):
  mapname;objectivename

Lines starting with // or # are comments. Empty lines are ignored.
Example:
  oasis;Old City Wall
  oasis;Water Pump
  goldrush;Gold Crates
===================
*/
static void G_AntiRushLoadConfig( void ) {
    fileHandle_t f;
    int len;

    antirushProtectedObjectives.clear();

    len = trap_FS_FOpenFile( "antirush_objectives.cfg", &f, FS_READ );
    if ( len < 0 ) {
        // No config file - no objectives protected
        return;
    }

    if ( len == 0 ) {
        trap_FS_FCloseFile( f );
        return;
    }

    char *buf = (char *)malloc( len + 1 );
    if ( !buf ) {
        trap_FS_FCloseFile( f );
        return;
    }

    trap_FS_Read( buf, len, f );
    trap_FS_FCloseFile( f );
    buf[len] = '\0';

    // Parse line by line
    char *p = buf;
    while ( *p ) {
        // Find end of line
        char *lineStart = p;
        while ( *p && *p != '\n' && *p != '\r' )
            p++;

        // Null-terminate this line
        char saved = *p;
        if ( *p )
            *p++ = '\0';
        // Skip \r\n pairs
        while ( *p == '\n' || *p == '\r' )
            p++;

        // Skip leading whitespace
        char *line = lineStart;
        while ( *line == ' ' || *line == '\t' )
            line++;

        // Skip empty lines and comments
        if ( !*line || line[0] == '#' || ( line[0] == '/' && line[1] == '/' ) )
            continue;

        // Find the semicolon separator
        char *sep = strchr( line, ';' );
        if ( !sep )
            continue;

        *sep = '\0';
        char *mapname = line;
        char *objname = sep + 1;

        // Trim trailing whitespace from mapname
        char *end = mapname + strlen( mapname ) - 1;
        while ( end > mapname && ( *end == ' ' || *end == '\t' ) )
            *end-- = '\0';

        // Trim leading whitespace from objname
        while ( *objname == ' ' || *objname == '\t' )
            objname++;

        // Trim trailing whitespace from objname
        if ( *objname ) {
            end = objname + strlen( objname ) - 1;
            while ( end > objname && ( *end == ' ' || *end == '\t' ) )
                *end-- = '\0';
        }

        // Match against current map
        if ( Q_stricmp( mapname, level.rawmapname ) == 0 && *objname ) {
            antirushProtectedObjectives.push_back( string( objname ) );
        }
    }

    free( buf );

    if ( !antirushProtectedObjectives.empty() ) {
        G_Printf( "AntiRush: loaded %d protected objective(s) for map '%s'\n",
                   (int)antirushProtectedObjectives.size(), level.rawmapname );
    }
}

/*
===================
G_AntiRushInit

Called when a game round starts. Sets up the antirush timer if enabled.
Must be called after level.rawmapname is set.
===================
*/
void G_AntiRushInit( void ) {
    level.antirushEndTime = 0;
    antirushProtectedObjectives.clear();

    if ( g_antirush.integer != 1 )
        return;

    if ( g_antirushTime.integer <= 0 )
        return;

    G_AntiRushLoadConfig();

    // Only activate if objectives are configured for this map
    if ( antirushProtectedObjectives.empty() ) {
        G_Printf( "AntiRush: no objectives configured for map '%s', antirush disabled\n", level.rawmapname );
        return;
    }

    level.antirushEndTime = level.startTime + g_antirushTime.integer * 1000LL;
}

/*
===================
G_AntiRushIsProtectedObjective

Returns qtrue if the given objective name is protected by antirush.
Only objectives explicitly listed in antirush_objectives.cfg are protected.
If no objectives are configured for the current map, nothing is protected.
===================
*/
qboolean G_AntiRushIsProtectedObjective( const char *objectiveName ) {
    // No config entries for this map - nothing is protected
    if ( antirushProtectedObjectives.empty() )
        return qfalse;

    if ( !objectiveName || !*objectiveName )
        return qfalse;

    for ( size_t i = 0; i < antirushProtectedObjectives.size(); i++ ) {
        if ( Q_stricmp( antirushProtectedObjectives[i].c_str(), objectiveName ) == 0 )
            return qtrue;
    }

    return qfalse;
}

/*
===================
G_AntiRushActive

Returns qtrue if the antirush timer is still active.
===================
*/
qboolean G_AntiRushActive( void ) {
    if ( g_antirush.integer != 1 )
        return qfalse;

    if ( !level.antirushEndTime )
        return qfalse;

    if ( level.time >= level.antirushEndTime )
        return qfalse;

    return qtrue;
}

/*
===================
G_AntiRushCheck

Called each frame from G_RunFrame. When the antirush period ends,
announces to all clients and unfreezes antirush-frozen players.
===================
*/
void G_AntiRushCheck( void ) {
    if ( g_antirush.integer != 1 )
        return;

    if ( !level.antirushEndTime )
        return;

    // Timer hasn't expired yet
    if ( level.time < level.antirushEndTime )
        return;

    // Timer just expired - announce
    trap_SendServerCommand( -1, "cp \"^3AntiRush: ^8Objective can now be taken!\n\"" );
    trap_SendServerCommand( -1, "chat \"^3AntiRush: ^7Objective can now be taken!\"" );

    // Disable timer so this only runs once
    level.antirushEndTime = 0;
}

/*
===================
G_AntiRushNotify

Sends antirush status message to a connecting client.
===================
*/
void G_AntiRushNotify( int clientNum ) {
    if ( g_antirush.integer != 1 )
        return;

    if ( !G_AntiRushActive() )
        return;

    const int remaining = static_cast<int>((level.antirushEndTime - level.time) / 1000);
    trap_SendServerCommand( clientNum, va( "cp \"^8AntiRush ^7enabled! (%d seconds remaining)\n\"", remaining ) );
}

/*
===================
G_AntiRushPenalty

Splats a player and removes their dynamite for rushing the objective.
===================
*/
void G_AntiRushPenalty( gentity_t *ent ) {
    int clientNum = (int)(ent - g_entities);

    // Remove all dynamite entities owned by this player
    for ( int i = MAX_CLIENTS; i < level.num_entities; i++ ) {
        gentity_t *check = &g_entities[i];
        if ( !check->inuse )
            continue;
        if ( !check->classname || Q_stricmp( check->classname, "dynamite" ) != 0 )
            continue;
        if ( check->r.ownerNum == clientNum ) {
            G_FreeEntity( check );
        }
    }

    // Splat the player (instant kill)
    G_Damage( ent, NULL, NULL, NULL, NULL, 10000, DAMAGE_JAY_NO_PROTECTION, MOD_UNKNOWN );

    trap_SendServerCommand( clientNum, "cp \"^1You tried to Rush the Objective!\n\"" );
    trap_SendServerCommand( clientNum, "chat \"^1AntiRush: ^7You tried to Rush the Objective!\"" );
}
