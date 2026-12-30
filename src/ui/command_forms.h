#ifndef XMOD_UI_COMMAND_FORMS_H
#define XMOD_UI_COMMAND_FORMS_H

#include <climits>
#include <string>
#include <utility>
#include <vector>

namespace panelForms {
using std::string;

struct Form {
    string label[3];
    string hint;
};

// Shortcuts fill exactly one field. An empty value deliberately restores a
// documented server default. All choices still pass through preview and ACLs.
using Choices = std::vector<std::pair<string, string>>;
inline Choices presets(const string& name, bool custom, int field, int targetKind) {
    if (custom) {
        if (name == "addbot" && field == 1)
            return {{"Soldier","1"}, {"Medic","2"}, {"Engineer","3"}, {"Field Ops","4"}, {"Covert Ops","5"}};
        if (field != 0) return {};
        if (name == "dynamite" || name == "dynamite_seconds") {
            Choices times = {{"Status",""}};
            for (int seconds : {5, 10, 15, 25, 30})
                times.emplace_back(std::to_string(seconds) + " sec",
                                   std::to_string(seconds * (name == "dynamite" ? 1000 : 1)));
            return times;
        }
        if (name == "laser") return {{"Status",""}};
        if (name == "addbot") return {{"Axis","1"}, {"Allies","2"}};
        if (name == "botskill")
            return {{"0 Off","0"}, {"1 Easy","1"}, {"2 Medium","2"}, {"3 Hard","3"}, {"4 Random","4"}};
        if (name == "botdiff")
            return {{"-1 Random","-1"}, {"0 Easy","0"}, {"2","2"}, {"4 Default","4"}, {"5","5"}, {"6 Hard","6"}};
        if (name == "minbots")
            return {{"-1","-1"}, {"0","0"}, {"8","8"}, {"16","16"}, {"32","32"}, {"63","63"}};
        if (name == "maxbots")
            return {{"0","0"}, {"8","8"}, {"16","16"}, {"24","24"}, {"32","32"}, {"63","63"}};
        if (name == "headshot")
            return {{"Status",""}, {"0 Off","0"}, {"1 Head only","1"}, {"2 Lethal","2"}, {"3 Both","3"}};
        if (name == "timelimit")
            return {{"Status",""}, {"10 min","10"}, {"15 min","15"}, {"20 min","20"}, {"30 min","30"}, {"60 min","60"}};
        if (name == "speed") return {{"Status",""}, {"240","240"}, {"320","320"}, {"400","400"}, {"500","500"}};
        if (name == "gravity") return {{"Status",""}, {"400","400"}, {"600","600"}, {"790","790"}, {"800","800"}};
        if (name == "weapons" || name == "noreload" || name == "nocharge" || name == "instaspawn")
            return {{"Status",""}};
        return {};
    }

    if ((name == "ban" && field == 0) || (name == "banuser" && field == 1))
        return {{"10 min","10m"}, {"30 min","30m"}, {"1 hour","1h"}, {"1 day","1d"}, {"7 days","7d"}, {"Permanent","0"}};
    if (name == "vpn" && field == 1) return {{"All players","all"}};
    if (name == "useredit" && field == 1)
        return {{"Level","-level"}, {"Greeting","-gtext"}, {"Audio","-gaudio"}, {"Permission","-acl"}, {"Add note","-nadd"}, {"Edit note","-nedit"}};
    if (name == "levedit" && field == 1)
        return {{"Name","-name"}, {"Greeting","-gtext"}, {"Audio","-gaudio"}, {"Permission","-acl"}};
    if (name == "levdelete" && field == 1) return {{"Level 0","0"}};
    // With no selection the first argument is the player filter. Only
    // commands accepting -1 may use it as an explicit all-player target.
    if (field == (targetKind == 1 ? 1 : 0)) {
        if (name == "lol" || name == "nade") return {{"1","1"}, {"2","2"}, {"4","4"}, {"8","8"}, {"16","16"}};
        if (name == "shake") return {{"1 sec","1"}, {"3 sec","3"}, {"5 sec","5"}, {"10 sec","10"}, {"30 sec","30"}};
        if (name == "slap") return {{"1 HP","1"}, {"5 HP","5"}, {"10 HP","10"}, {"25 HP","25"}, {"50 HP","50"}};
    }
    if (field != 0) return {};
    if (targetKind == 1 && (name == "lol" || name == "nade" || name == "blind" || name == "unblind" ||
                            name == "smite" || name == "burn")) return {{"All players","-1"}};
    if (name == "putteam") return {{"Axis","r"}, {"Allies","b"}, {"Spectators","s"}};
    if (name == "lock" || name == "unlock") return {{"Axis","r"}, {"Allies","b"}, {"Spectators","s"}, {"All teams","all"}};
    if (name == "disguise")
        return {{"Soldier","s"}, {"Medic","m"}, {"Engineer","e"}, {"Field Ops","f"}, {"Covert Ops","c"}, {"Remove","-1"}};
    if (name == "give")
        return {{"Health","health"}, {"Ammo","ammo"}, {"Weapons","weapons"}, {"Charge","charge"}, {"XP","xp"}, {"Skill","skill"}};
    if (name == "freeze" || name == "nospam")
        return {{"10 sec","10s"}, {"30 sec","30s"}, {"1 min","1m"}, {"5 min","5m"}, {"1 hour","1h"}, {"No limit",""}};
    if (name == "banlist") return {{"Name","-name"}, {"Banned by","-banner"}, {"Reason","-reason"}, {"Page","-page"}};
    if (name == "userlist") return {{"Name","name"}, {"Level","level"}, {"IP","ip"}, {"MAC","mac"}, {"Page","page"}};
    if (name == "levlist") return {{"All levels",""}, {"By name","-name"}};
    if (name == "page") return {{"Previous","prev"}, {"Next","next"}, {"First","1"}, {"Reload","reload"}};
    if (name == "help") return {{"All commands",""}, {"Search","search"}};
    if (name == "dbload") return {{"Reload",""}, {"Migrate","migrate"}};
    if (name == "status" || name == "admintest") return {{"Only me",""}, {"Broadcast","-all"}};
    if (name == "addxp" || name == "setxp")
        return {{"50 XP","50"}, {"100 XP","100"}, {"250 XP","250"}, {"500 XP","500"}, {"1000 XP","1000"}};
    if (name == "throw" || name == "throwa" || name == "fling" || name == "flinga" || name == "launch" || name == "launcha")
        return {{"Default",""}, {"500","500"}, {"1000","1000"}, {"1500","1500"}, {"2500","2500"}, {"5000","5000"}};
    if (name == "ss" || name == "jxac_screenshotall")
        return {{"Default",""}, {"50","50"}, {"70","70"}, {"85","85"}, {"95","95"}, {"100","100"}};
    if (name == "vpn") return {{"Status","status"}, {"Reload","reload"}, {"Check","check"}};
    if (name == "antirush") return {{"Status","status"}};
    if (name == "glow" || name == "crazygravity" || name == "panzerwar" || name == "sniperwar")
        return {{"Status",""}};
    if (name == "aa") return {{"Info","info"}, {"List","list"}, {"Distance","distance"},
                              {"Antirush","antirush"}, {"Trickplant","trickplant"}, {"Edit","edit"}};
    if (name == "whitelist" || name == "blacklist")
        return {{"Show","show"}, {"Add IP","add-ip"}, {"Add range","add-ip-range"}, {"Remove","remove-entry"}};
    if (name == "nguidlist") return {{"Show","show"}, {"Add GUID","add-nguid"}, {"Remove GUID","remove-nguid"}};
    return {};
}

// The server supplies the command name and synopsis, never the macro body.
// Only specialize custom commands with the expected number of arguments.
inline Form customForm(const string& name, int targetKind, const string& usage) {
    const bool player = targetKind == 2;
    if (usage == "!" + name) return {};
    if (usage.find("[arguments]") != string::npos) return {{"Arguments"}, ""};
    int count = usage.find(" PLAYER") != string::npos ? 1 : 0;
    for (int i = 1; i <= 9; ++i)
        if (usage.find("[" + std::to_string(i) + "]") != string::npos) count = i;
    if (!count) return {{"Arguments"}, ""};
    if (count == 1) {
        if (player) return {};
        if (name == "botskill") return {{"Movement skill"}, "Choose 0 to 4. This changes persistent combat movement difficulty."};
        if (name == "botdiff") return {{"Bot difficulty"}, "Enter any value from -1 to 6. Random is -1, default is 4."};
        if (name == "minbots") return {{"Minimum bots"}, "Enter the minimum bot count or -1."};
        if (name == "maxbots") return {{"Maximum bots"}, "Set the bot limit. Leave room for human players."};
        if (name == "kickbot") return {{"Bot name or ID"}, "Enter a bot name or ID."};
        if (name == "rs" || name == "owned" || usage.find(" PLAYER") != string::npos)
            return {{"Name or slot"}, "Select a player or enter a name or slot."};
        if (name == "devmap" || name == "map" || name == "setnextmap")
            return {{"Map name"}, "Enter the map name without the .bsp extension."};
        if (name == "randomnextmap") return {{"Map filter"}, "Enter part of a map name."};
        if (name == "timelimit") return {{"Minutes"}, "Leave empty to show the current time limit."};
        if (name == "gravity") return {{"Gravity"}, "Leave empty to show the current gravity."};
        if (name == "speed") return {{"Movement speed"}, "Leave empty to show the current speed."};
        if (name == "dynamite") return {{"Fuse (ms)"}, "Use steps of 1000 ms. 25000 = 25 sec. Armed charges keep their timer."};
        if (name == "dynamite_seconds") return {{"Fuse (sec)"}, "1 to 3600 whole seconds. Armed charges keep their timer. Empty shows status."};
        if (name == "headshot") return {{"Headshot mask"}, "1 allows headshots only. 2 makes headshots lethal. 3 combines both."};
        if (name == "weapons") return {{"Script folder"}, "Empty shows the current folder. A new folder takes effect next map."};
        if (name == "noreload" || name == "nocharge" || name == "instaspawn")
            return {{"Enabled"}, "0 off, 1 on. Leave empty for status."};
        if (name == "laser") return {{"Laser trails"}, "Use ON or OFF, then confirm. Empty shows status. Damage is unchanged."};
    }
    if (count == 3 && !player) {
        if (name == "addbot") return {{"Team", "Class", "Bot name"}, "Choose team and class, then enter an optional one-word bot name."};
        if (name == "rcon") return {{"Command", "Argument 1", "Argument 2"}, "This runs on the server. Never enter passwords or other secrets."};
    }
    Form result{};
    const int first = player ? 2 : 1;
    for (int i = first; i <= count && i < first + 3; ++i) {
        result.label[i - first] = "Argument " + std::to_string(i);
        if (i == first + 2 && count > i) result.label[2] += "+";
    }
    return result;
}

// targetKind 1 denotes an optional, unselected player. Once selected,
// the server inserts the slot itself, just as for a required player (2).
inline Form describe(const string& name, bool custom, int targetKind, const string& usage) {
    if (custom) return customForm(name, targetKind, usage);
    if (name == "ban") return {{"Duration", "Reason"}, "Select a duration or enter e.g. 2h30m. A permanent ban uses 0."};
    if (name == "banuser") return {{"GUID suffix", "Duration", "Reason"}, "Use the last 8 to 40 GUID characters. A permanent ban uses 0."};
    if (name == "kick") return {{"Reason"}, "Enter a reason unless your level permits kicks without a reason."};
    if (name == "mute") return {{"Reason"}, "Enter an optional reason. Use !unmute to restore chat."};
    if (name == "warn") return {{"Reason"}, "Enter a reason. Repeated warnings can trigger automatic penalties."};
    if (name == "nospam" || name == "freeze")
        return {{"Duration"}, "Use 30s, 5m or 1h. Leave empty for no time limit."};
    if (name == "banlist") return {{"Start or filter", "Value", "More filters"}, "Start with an ID or a filter such as -name, -banner or -page."};
    if (name == "userlist") return {{"Filter or page", "Value", "Filters or page"}, "Use name, level, ip or mac with a value, or enter a page."};
    if (name == "userinfo" || name == "baninfo")
        return {{"GUID suffix"}, "Use USERID from !finger or the last 8 to 40 characters of the GUID."};
    if (name == "unban") return {{"Ban ID or GUID"}, "Use the numeric ban ID from !banlist or the full GUID."};
    if (name == "userdelete") return {{"Account ID"}, "Use the numeric ID from !userlist. This removes the user permanently."};
    if (name == "useredit") return {{"GUID suffix", "Option", "Value or text"}, "Use USERID from !finger. For -nedit or -ninsert enter line and text."};
    if (name == "levedit") return {{"Level", "Option", "Value or text"}, "Use -name, -gtext, -gaudio or -acl with a value."};
    if (name == "levadd") return {{"New level"}, "Use an unused number from 1 to 998. Use !levlist to check."};
    if (name == "levlist") return {{"Filter", "Level name"}, "To search, enter -name and the name of the level."};
    if (name == "levdelete") return {{"Level to remove", "Move users to"}, "An empty destination moves all users of the deleted level to level 0."};
    if (name == "levinfo" || name == "setlevel") return {{"Admin level"}, "Enter a level name or number."};
    if (name == "dbload") return {{"Import mode"}, "Leave empty to reload. Use migrate for a legacy import."};
    if (name == "status" || name == "admintest") return {{"Audience"}, "Leave empty for a private result. Broadcast sends it to all players."};
    if (name == "help") return {{"Command / search", "Search text"}, "Enter a command, or type search and a name fragment."};
    if (name == "page") return {{"Page"}, "Choose a page or enter its number. Empty shows the page count."};
    if (name == "seen") return {{"Player name"}, "Enter part of a player name."};
    if (name == "news") return {{"Map name"}, "Map name is optional."};
    if (name == "delrecords") return {{"Map name"}, "DELETEALL removes every map record."};
    if (name == "rename") return {{"New player name"}, "Choose a name for the selected player."};
    if (name == "putteam") return {{"Team"}, "Choose the destination team for the selected player."};
    if (name == "lock" || name == "unlock") return {{"Team"}, "r Axis, b Allies, s Spectators, all for every team."};
    if (name == "addxp") return {{"XP to add"}, "The XP are added evenly across all skills."};
    if (name == "setxp") return {{"New XP total"}, "This replaces the player's XP total. Enter 0 to clear it."};
    if (name == "disguise") return {{"Class"}, "Use s, m, e, f, c or 0 to 4. Use -1 to remove the disguise."};
    if (name == "give") return {{"Item or skill", "Amount / ID", "Skill points"}, "Enter item and optional amount. For skill use ID 0 to 6 and points."};
    if (name == "throw" || name == "throwa") return {{"Distance"}, "Enter 1 to 10000. Empty uses 1500."};
    if (name == "launch" || name == "launcha" || name == "fling" || name == "flinga")
        return {{"Distance"}, "Enter 1 to 10000. Empty uses 2500."};
    if (name == "lol" || name == "nade" || name == "slap" || name == "shake") {
        const char* label = name == "slap" ? "Damage" : name == "shake" ? "Seconds" : "Grenades";
        if (targetKind == 1)
            return {{"Player filter", label}, name == "lol" || name == "nade"
                ? "Select a player or use -1 for everyone. Enter 1 to 16 grenades."
                : "Choose a player or enter a filter. No filter targets everyone."};
        return {{label}, name == "slap" ? "Damage from 1 to 250." : name == "shake"
            ? "Duration from 1 to 60 seconds." : "Use 1 to 16 grenades."};
    }
    if (name == "blind" || name == "unblind" || name == "burn" || name == "smite")
        return targetKind == 1 ? Form{{"Name, slot or -1"}, "Choose a player or enter -1 for everyone."} : Form{};
    if (name == "pip" || name == "pop")
        return targetKind == 1 ? Form{{"Player filter"}, "An empty filter targets all eligible players."} : Form{};
    if (targetKind == 1 && (name == "stats" || name == "revive" || name == "medpack" || name == "ammopack"))
        return {{}, "Select another player or leave the list unselected to target yourself."};
    if (targetKind == 1 && name == "jxac_status")
        return {{}, "Select a player or leave the list unselected to check all players."};
    if (name == "ss" || name == "jxac_screenshotall")
        return {{"JPEG quality"}, "Use 1 to 100. Leave empty for the server default."};
    if (name == "vpn") return {{"Action", "Player or all"}, "Only check needs a second field. Enter a player slot, name or all."};
    if (name == "antirush") return {{"Action"}, "Status displays the current setting. ON and OFF save the change."};
    if (name == "aa") return {{"Action", "ID or slot", "Radius or name"}, "Edit needs a point ID plus a radius or name. List shows point IDs."};
    if (name == "vpn-check") return {{"IPv4 address"}, "Enter a single IPv4 address."};
    if (name == "whitelist" || name == "blacklist")
        return {{"Action", "IP, page or ID", "End IP / reason"}, "For add-ip-range enter the end IP and reason in the last field."};
    if (name == "nguidlist") return {{"Action", "GUID or page", "Reason"}, "Use a 40-character Xmod GUID. Adding an exemption requires a reason."};
    if (name == "glow" || name == "crazygravity" || name == "sniperwar" || name == "panzerwar")
        return {{"Mode"}, "Use on or off. Leave empty for status."};
    if (name == "resetmyxp") return {{}, "This clears your own XP."};
    if (name == "resetxp") return {{}, "This clears the selected player's XP."};
    if (name == "splata") return {{}, "This affects all eligible players."};
    if (name == "reset") return {{}, "This resets the match and restarts the map."};
    if (name == "swap_restart") return {{}, "This swaps the teams and restarts the match."};
    if (name == "nextmap") return {{}, "This ends the current round and requests the next map."};
    if (targetKind || usage.empty() || usage == "!" + name) return {};
    return {{"Arguments"}, "Use the syntax above."};
}

inline bool inRange(const string& s, int low, int high) {
    if (s.empty()) return false;
    if (low == -1 && s == "-1") return true;
    int n = 0;
    for (char c : s) {
        if (c < '0' || c > '9' || n > (INT_MAX - (c - '0')) / 10) return false;
        n = n * 10 + c - '0';
    }
    return n >= low && n <= high;
}

// An invalid duration is interpreted as a permanent ban by the command.
// Match the ordered d/h/m/s format, including an optional bare seconds part.
inline bool validDuration(const string& s) {
    int last = 0, number = 0, total = 0;
    bool digits = false;
    for (char c : s) {
        if (c >= '0' && c <= '9') {
            if (number > (INT_MAX - (c - '0')) / 10) return false;
            number = number * 10 + c - '0';
            digits = true;
            continue;
        }
        const int unit = (c == 'd' || c == 'D') ? 86400 : (c == 'h' || c == 'H') ? 3600 :
                         (c == 'm' || c == 'M') ? 60 : (c == 's' || c == 'S') ? 1 : 0;
        if (!digits || !unit || (last && unit >= last) || number > (INT_MAX - total) / unit) return false;
        total += number * unit;
        last = unit;
        digits = false;
        number = 0;
    }
    return (!digits || last != 1) && number <= INT_MAX - total && total + number > 0;
}

inline string validate(const string& name, bool custom, const string* values, int targetKind = -1) {
    const string& first = values[0];
    const string& second = values[1];
    const string& third = values[2];
    if (custom) {
        if (name == "dynamite" && !first.empty() &&
            (!inRange(first, 1000, 3600000) || first.compare(first.size() - 3, 3, "000") != 0))
            return "Use 1000 to 3600000 ms in steps of 1000.";
        if (name == "dynamite_seconds" && !first.empty() && !inRange(first, 1, 3600))
            return "Use 1 to 3600 whole seconds.";
        if (name == "laser" && !first.empty() && first != "0" && first != "1")
            return "Choose 0 or 1.";
        if (name == "botskill" && !inRange(first, 0, 4)) return "Choose a movement skill from 0 to 4.";
        if (name == "botdiff" && !inRange(first, -1, 6)) return "Choose a difficulty from -1 to 6.";
        if ((name == "minbots" || name == "maxbots") && !inRange(first, -1, 64)) return "Use a bot count from -1 to 64.";
        if (name == "headshot" && !first.empty() && !inRange(first, 0, 3)) return "Choose a mask from 0 to 3.";
        if ((name == "noreload" || name == "nocharge" || name == "instaspawn") &&
            !first.empty() && first != "0" && first != "1") return "Choose 0 or 1.";
        if (name == "map" || name == "devmap") {
            if (first.empty() || first.find(' ') != string::npos) return "Enter one map name without spaces.";
        }
        if (name == "addbot" && third.find(' ') != string::npos) return "Enter a one-word bot name.";
        if (name == "kickbot" && first.empty()) return "Enter a bot name or ID.";
        if (name == "rcon" && first.empty()) return "Enter a server command.";
        if ((name == "rs" || name == "owned") && targetKind == 1 && first.empty()) return "Choose a player.";
        return "";
    }
    // UserManager::fetchByID expects the tail of the Xmod GUID, while
    // !userdelete and !unban use different numeric IDs in the database.
    if ((name == "userinfo" || name == "useredit" || name == "banuser" || name == "baninfo") &&
        (first.size() < 8 || first.size() > 40 || first.find(' ') != string::npos))
        return "Enter the last 8 to 40 GUID characters.";
    if (name == "userdelete" && !inRange(first, 1, INT_MAX)) return "Enter a numeric ID from !userlist.";
    if (name == "unban" && !inRange(first, 1, INT_MAX) && (first.size() != 40 || first.find(' ') != string::npos))
        return "Enter a ban ID or full Xmod GUID.";
    if (name == "ban" || name == "banuser") {
        const int duration = name == "banuser" ? 1 : 0;
        // The console treats an omitted or unrecognized duration as a
        // permanent ban. Make that a deliberate choice in the panel.
        if (values[duration] != "0" && !validDuration(values[duration]))
            return "Use a duration like 30m, or 0 for permanent.";
    }
    if (name == "warn" && first.empty()) return "Enter a warning reason.";
    if (first.empty()) {
        if (name == "levadd" || name == "levdelete" || name == "levedit" || name == "levinfo" || name == "setlevel")
            return "Enter an admin level.";
        if (name == "lock" || name == "unlock" || name == "putteam") return "Choose a team.";
        if (name == "rename" || name == "seen") return "Enter a player name.";
        if (name == "delrecords") return "Enter a map name or DELETEALL.";
        if (name == "give") return "Enter an item or skill.";
        if (name == "disguise") return "Enter a class or -1.";
        if (name == "vpn-check") return "Enter an IPv4 address.";
    }
    if ((name == "useredit" || name == "levedit") && (second.empty() || third.empty()))
        return "Select an option and enter its value.";
    if (name == "levadd" && !inRange(first, 1, 998)) return "Use a level from 1 to 998.";
    if (name == "levdelete" && first == second) return "Choose a different destination level.";

    string action = first;
    for (char& c : action) if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    if (name == "lock" || name == "unlock" || name == "putteam") {
        const bool extra = name == "putteam"
            ? action == "axis" || action == "allies" || action.find("spec") == 0 : action == "all";
        if (!extra && action != "r" && action != "b" && action != "s") return "Select a team from the choices.";
    }
    if ((name == "status" || name == "admintest") && !action.empty() && action != "-all")
        return "Use -all or leave the audience empty.";
    if (name == "dbload" && !action.empty() && action != "migrate" && action != "import")
        return "Choose Reload or Migrate.";
    if (name == "levlist" && (!first.empty() || !second.empty()) && (action != "-name" || second.empty()))
        return "Use -name and a level name.";
    if ((name == "banlist" || name == "userlist") && !first.empty() && !inRange(first, 0, INT_MAX) && second.empty())
        return "Enter a value for the selected filter.";
    if (name == "help" && action == "search" && second.empty()) return "Enter part of a command name.";
    if (name == "vpn") {
        if (action == "check" && second.empty()) return "Enter a player or all.";
        if (action != "check" && !second.empty()) return "Only check takes a player or all.";
        if (!action.empty() && action != "status" && action != "check" && action != "reload" && action != "on" && action != "off")
            return "Use status, check, reload, on or off.";
    }
    if (name == "aa") {
        if (action == "edit" && (second.empty() || third.empty())) return "Enter a point ID and the new value.";
        if (action == "remove" && second.empty()) return "Enter the point ID to remove.";
        if (action == "addguid" && !inRange(second, 0, 63)) return "Enter an authenticated player slot.";
    }
    if (name == "whitelist" || name == "blacklist" || name == "nguidlist") {
        const bool guid = name == "nguidlist";
        if (action.empty() || action == "show") {
            if ((!second.empty() && !inRange(second, 1, INT_MAX)) || !third.empty())
                return "Show takes an optional page number.";
        } else if (guid && (action == "add-nguid" || action == "remove-nguid")) {
            if (second.size() != 40) return "Enter a 40-character Xmod GUID.";
            if (action == "add-nguid" && third.empty()) return "Enter a reason for the exemption.";
            if (action == "remove-nguid" && !third.empty()) return "Remove takes only a GUID.";
        } else if (!guid && action == "remove-entry") {
            if (!inRange(second, 1, INT_MAX) || !third.empty()) return "Remove takes a numeric entry ID.";
        } else if (!guid && (action == "add-ip" || action == "add-ip-range")) {
            if (second.empty() || third.empty()) return "Enter an IPv4 address and a reason.";
            if (action == "add-ip-range" && third.find(' ') == string::npos)
                return "Enter the end IP followed by a reason.";
        } else return "Choose an action from the list.";
    }
    if (name == "give" && action == "skill") {
        if (!second.empty() && !inRange(second, 0, 6)) return "Enter a skill ID from 0 to 6.";
        if (!third.empty() && !inRange(third, 0, INT_MAX)) return "Enter a non-negative point count.";
    }
    if ((name == "antirush" || name == "glow" || name == "crazygravity" || name == "sniperwar" || name == "panzerwar") &&
        !action.empty() && action != "on" && action != "off" && !(name == "antirush" && action == "status"))
        return "Choose ON, OFF or Status.";
    if ((name == "freeze" || name == "nospam") && !first.empty() && !validDuration(first))
        return "Use a positive duration such as 30m.";
    if ((name == "setxp" || name == "addxp") && !inRange(first, 0, INT_MAX)) return "Enter a non-negative XP amount.";
    if ((name == "ss" || name == "jxac_screenshotall") && !first.empty() && !inRange(first, 1, 100))
        return "Enter a JPEG quality from 1 to 100.";
    if ((name == "throw" || name == "throwa" || name == "launch" || name == "launcha" || name == "fling" || name == "flinga")
        && !first.empty() && !inRange(first, 1, 10000)) return "Enter a distance from 1 to 10000.";
    if (targetKind == 1 && (name == "blind" || name == "unblind" || name == "nade") && first.empty())
        return "Choose a player or enter -1 for everyone.";
    if (targetKind >= 0) {
        const auto& amount = values[targetKind == 1 ? 1 : 0];
        if (!amount.empty()) {
            if ((name == "lol" || name == "nade") && !inRange(amount, 1, 16)) return "Use 1 to 16 grenades.";
            if (name == "shake" && !inRange(amount, 1, 60)) return "Use 1 to 60 seconds.";
            if (name == "slap" && !inRange(amount, 1, 250)) return "Use 1 to 250 damage.";
        }
    }
    return "";
}

} // namespace panelForms
#endif
