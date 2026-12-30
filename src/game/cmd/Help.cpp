#include <bgame/impl.h>
#include <game/command_catalog.h>
#include <bgame/command_wire.h>
// q_shared.h defines these in the precompiled game header.
#undef min
#undef max
#include <algorithm>

namespace cmd {
namespace {

// The category index is also used by the in-game command browser. Only the
// grouping is static. The registry decides which commands actually exist.
struct Category {
    const char* title;
    const char* color;
    const char* names;
};

const Category categories[] = {
    {"INFO", "^5", "about admintest finger ftime help listplayers lsplayers news page seen status time uptime userinfo userlist"},
    {"SANCTIONS", "^I", "ban baninfo banlist banuser kick mute nospam unban unmute unnospam warn"},
    {"ADMIN & LEVELS", "^3", "dbload dbsave levadd levdelete levedit levinfo levlist setlevel userdelete useredit"},
    {"MAP & MATCH", "^2", "cancelvote lock nextmap passvote pause putteam rename reset restart shuffle spec spec999 swap swap_restart unlock unpause"},
    {"FUN & EFFECTS", "^6", "burn chicken crybaby disorient fling flinga glow launch launcha lol nade orient pants pip pop shake slap smite splat splata throw throwa"},
    {"PLAYERS & EQUIPMENT", "^D", "ammopack blind disguise freeze gibme give medpack poison revive unblind unfreeze"},
    {"XP & STATS", "^G", "addxp delrecords records resetmyxp resetxp setxp smgstats stats"},
    {"GAME MODES", "^8", "crazygravity panzerwar sniperwar"},
    {"JXAC", "^C", "jxac_reload jxac_screenshotall jxac_status ss"},
    {"VPN & ANTIRUSH", "^A", "aa antirush blacklist nguidlist vpn vpn-check whitelist"}
};
static_assert(sizeof(categories) / sizeof(categories[0]) == commandWire::custom, "Category IDs must match the browser");

const CustomCommand* findCustom(const string& name)
{
    const auto entry = registry.find(name);
    if (entry == registry.end() || entry->second->_privilege._type != Privilege::TYPE_CUSTOM)
        return nullptr;
    return static_cast<const CustomCommand*>(entry->second);
}

// TerminalDevice removes color and layout codes. Zero columns disables
// terminal wrapping so the menu can wrap each synopsis to its own width.
string plainText(const Buffer& buffer, bool hideGuidCommands = false)
{
    TerminalDevice device(0);
    list<string> lines;
    device.format(buffer, lines);
    string result;
    for (const string& line : lines) {
        if (hideGuidCommands && (line.find("addguid") != string::npos || line.find("removeguid") != string::npos))
            continue;
        result += line;
    }
    while (!result.empty() && result.back() == '\n') result.pop_back();
    std::replace(result.begin(), result.end(), '^', ' ');
    // A commands.db description may be arbitrarily long. Bound a direct
    // help response as well as the separate menu transport.
    if (result.size() > MAX_STRING_CHARS) result = result.substr(0, MAX_STRING_CHARS - 3) + "...";
    return result;
}

string displayName(string name)
{
    for (char& ch : name)
        if (ch < 32 || ch == 127 || ch == '^') ch = '?';
    return name;
}

bool canManageGuids(Client* actor)
{
    return commandAllowed(actor, builtins::aa, {"aa", "addguid"}) &&
           commandAllowed(actor, builtins::aa, {"aa", "removeguid"});
}

string normalizeKey(string name)
{
    if (!name.empty() && name[0] == '!') name.erase(0, 1);
    str::toLower(name);
    return name;
}

using Lines = vector<string>;

// 73 visible characters fit a 640-pixel ET console. Never let a long name
// run into the next column, even for custom commands wider than a full row.
void addTable(vector<Lines>& pages, int category, const Lines& names, const string& section, bool first)
{
    size_t longest = 0;
    for (const string& name : names) longest = (std::max)(longest, name.size());
    const size_t columns = longest <= 14 ? 4 : longest <= 21 ? 3 : longest <= 33 ? 2 : 1;
    const size_t width = 72 / columns - 1;
    string border = "^9+";
    for (size_t i = 0; i < columns; ++i) border += string(width, '-') + '+';

    const bool custom = category >= commandWire::custom;
    string title = custom ? commandWire::categoryLabels[category] : categories[category].title;
    str::toUpper(title);
    title += " (" + std::to_string(names.size()) + ")";
    const string color = custom ? "^3" : categories[category].color;
    const string heading = color + "| " + title + string(70 - title.size(), ' ') + '|';
    Lines rows;
    for (size_t i = 0; i < names.size(); i += columns) {
        size_t offset = 0;
        do {
            string row = "^9|";
            for (size_t j = 0; j < columns; ++j) {
                const string part = i + j < names.size() ? names[i + j].substr(offset, width - 2) : "";
                row += "^7 " + part + string(width - 1 - part.size(), ' ') + "^9|";
            }
            rows.push_back(row);
            offset += width - 2;
        } while (columns == 1 && offset < names[i].size());
    }

    // Keep small groups intact. Repeat the heading on continuation pages.
    size_t next = 0;
    while (next < rows.size()) {
        if (pages.empty() || pages.back().size() + first + 4 + rows.size() - next > Page::maxLines)
            pages.emplace_back();
        Lines& page = pages.back();
        if (page.empty() || first) page.push_back(section);
        first = false;
        page.push_back(border);
        page.push_back(heading);
        page.push_back(border);
        while (next < rows.size() && page.size() + 1 < Page::maxLines)
            page.push_back(rows[next++]);
        page.push_back(border);
    }
}

} // namespace

int commandCategory(const string& name)
{
    static const map<string, int> groups = [] {
        map<string, int> result;
        for (int i = 0; i < commandWire::custom; ++i) {
            istringstream words(categories[i].names);
            string word;
            while (words >> word) result.emplace(word, i);
        }
        return result;
    }();
    if (const auto* command = findCustom(name)) return command->category();
    const auto group = groups.find(name);
    return group == groups.end() ? 0 : group->second;
}

int customParameterCount(const string& name)
{
    const auto* command = findCustom(name);
    return command ? command->parameterCount() : -1;
}

bool customUsesPlayer(const string& name)
{
    const auto* command = findCustom(name);
    return command && command->usesPlayer();
}

string customSyntax(const string& name)
{
    const auto* command = findCustom(name);
    if (!command) return "";
    string hint;
    for (int i = 1; i <= command->parameterCount(); ++i) {
        if (i > 1) hint += ' ';
        hint += i == 1 && command->usesPlayer() ? "PLAYER" : "[" + std::to_string(i) + "]";
    }
    return hint;
}

bool commandAllowed(Client* actor, AbstractCommand& command, const AbstractCommand::Args& args)
{
    if (!cvars::g_admin.ivalue || args.empty() || args.front() != command._name) return false;
    AbstractCommand::Context context(actor);
    context._args = args;
    return command.hasPermission(context);
}

vector<CatalogEntry> availableCommands(Client* actor)
{
    vector<CatalogEntry> result;
    if (!cvars::g_admin.ivalue) return result;
    result.reserve(registry.size());
    for (const auto& entry : registry) {
        AbstractCommand& command = *entry.second;
        if (commandAllowed(actor, command, {command._name}))
            result.push_back({&command, commandCategory(command._name)});
    }
    // The registry is a name-ordered map, so keep its order within each group.
    std::stable_sort(result.begin(), result.end(), [](const CatalogEntry& a, const CatalogEntry& b) {
        return a.category < b.category;
    });
    return result;
}

string commandSynopsis(Client* actor, AbstractCommand& command)
{
    if (!commandAllowed(actor, command, {command._name})) return "";
    if (command._privilege._type == Privilege::TYPE_CUSTOM) {
        const string hint = customSyntax(command._name);
        const string label = "!" + displayName(command._name.substr(0, MAX_SAY_TEXT));
        return hint.empty() ? label : label + ' ' + hint;
    }
    return plainText(command._usage, &command == &builtins::aa && !canManageGuids(actor));
}

string commandDescription(Client* actor, AbstractCommand& command)
{
    if (!commandAllowed(actor, command, {command._name})) return "";
    if (&command == &builtins::aa && !canManageGuids(actor))
        return "Edit native Antirush points. /aa is a console alias.";
    if (&command == &builtins::antirush && !canManageGuids(actor))
        return "Show native Antirush status or persist its on/off switch. On/off selects g_antirush 2.";
    string description = plainText(command._descr);
    if (&command == &builtins::banList) description += " Alias: !showbans.";
    return description;
}

Help::Help() : AbstractBuiltin("help", true)
{
    __usage << xvalue("!help") << ' ' << _ovalue("COMMAND") << '\n' << xvalue("!help search TEXT");
    __descr << "List your available commands, search by name or show help for one command.";
}

Help::~Help()
{
}

void Help::showList(Client* actor, const string& search, int page, bool countOnly)
{
    Lines groups[commandWire::categoryCount];
    size_t modCount = 0, customCount = 0;
    for (const CatalogEntry& entry : availableCommands(actor)) {
        const string& name = entry.command->_name;
        if (name.find(search) == string::npos &&
            !(entry.command == &builtins::banList && string("showbans").find(search) != string::npos))
            continue;
        groups[entry.category].push_back(displayName(name));
        if (entry.category < commandWire::custom) ++modCount;
        else ++customCount;
    }

    vector<Lines> pages;
    const string modTitle = "^3MOD COMMANDS  (" + std::to_string(modCount) + ")";
    const string customTitle = "^3CUSTOM COMMANDS  /  commands.db  (" + std::to_string(customCount) + ")";
    bool firstCustom = true;
    for (int i = 0; i < commandWire::categoryCount; ++i) {
        if (groups[i].empty()) continue;
        if (i < commandWire::custom) addTable(pages, i, groups[i], modTitle, false);
        else {
            addTable(pages, i, groups[i], customTitle, firstCustom);
            firstCustom = false;
        }
    }

    Buffer buf;
    const int count = static_cast<int>(pages.size());
    if (!count) {
        buf << xheader("No matching commands.");
    } else {
        if (page > count) page = count;
        if (page < 1) page = 1;
        const Lines& lines = pages[page - 1];
        for (size_t i = 0; i < lines.size(); ++i) {
            if (i) buf << '\n';
            buf << lines[i];
        }
    }

    // Persist only the search term. Custom commands can disappear on !dbload.
    Page::queryPage(actor, buf, this, {_name, search}, page, count, countOnly);
}

AbstractCommand::PostAction Help::doExecute(Context& txt)
{
    if (txt._args.size() == 1) {
        showList(txt._client, "", 1);
        return PA_NONE;
    }

    const string key = normalizeKey(txt._args[1]);
    if (key == "search" && txt._args.size() == 3) {
        const string search = normalizeKey(txt._args[2]);
        if (search.empty()) return PA_USAGE;
        showList(txt._client, search, 1);
        return PA_NONE;
    }
    if (txt._args.size() > 2 && !(key == "aa" && txt._args.size() == 3)) return PA_USAGE;

    AbstractCommand* command = key.empty() ? nullptr : commandForName(key);
    Args args(txt._args.begin() + 1, txt._args.end());
    if (command) args[0] = command->_name;
    if (!command || !commandAllowed(txt._client, *command, args)) {
        txt._ebuf << "Command unavailable.";
        return PA_ERROR;
    }

    Buffer buf;
    buf << xheader("-NAME")
        << '\n' << xlindent << xvalue(displayName(command->_name.substr(0, MAX_SAY_TEXT))) << xlunindent
        << '\n' << xheader("-PRIVILEGE")
        << '\n' << xlindent << xvalue(displayName(command->_privilege._name.substr(0, MAX_SAY_TEXT + 2)));
    if (command->_privilege._grantAlways)
        buf << " (" << xbold("always granted") << ')';
    buf << xlunindent
        << '\n' << xheader("-SYNOPSIS")
        << '\n' << xlindent << xvalue(commandSynopsis(txt._client, *command)) << xlunindent
        << '\n' << xheader("-DESCRIPTION")
        << '\n' << xlindent << commandDescription(txt._client, *command) << xlunindent;

    print(txt._client, buf);
    return PA_NONE;
}

} // namespace cmd
