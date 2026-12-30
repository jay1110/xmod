// Command browser shared by the Classic and Modern in-game menus.
#include <bgame/command_wire.h>
#include "command_forms.h"
#include <sstream>
#include <vector>

namespace panelUI {
using std::string;
using std::vector;
using std::to_string;

enum Tab { Mod, Custom, Favorites };
struct Entry {
    int category;
    string name;
    bool custom() const { return category >= commandWire::custom; }
    string key() const { return string(custom() ? "c:" : "m:") + name; }
};
struct Panel {
    bool open, updating, loaded, canCreate, creating;
    Tab tab;
    int switchMode, switchState, fields, fuseSeconds;
    bool fuseForm;
    vector<string> favorites;
    panelForms::Form form;
    int revision, next, tabIndex, targetKind, player, ticket, checkAt, helpRows;
    string search, playerSearch, selected, params, reset, usage, description;
    vector<Entry> entries;
    vector<int> groups, slots;
    vector<string> labels, commands, players, help;
    // At most one request in flight. UI selection changes invalidate old reads.
    string operation, payload;
    int pending, sent, retries;
    panelForms::Choices choices;
    int activeField, expires, countdown, category;
    string draft, formName, savedName;
    bool saving() const { return operation == "run" || operation == "save"; }
};
static Panel view{};
static int sequence, nextSend;

static string get(const char* key) {
    char value[MAX_STRING_CHARS];
    trap_Cvar_VariableStringBuffer(key, value, sizeof(value));
    return value;
}
static void set(const char* key, const string& value) {
    trap_Cvar_Set(key, value.c_str());
}
static void status(const string& msg) { set("ui_cmdStatus", msg); }

// Archiving short lists of source-qualified names keeps favorites independent
// of levels and slots. Only show names present in the current allowed list.
constexpr int favoriteBanks = 8;
static string bank(int i) { return "ui_cmdFavorites" + to_string(i); }
static void registerCvars() {
    for (int i = 0; i < favoriteBanks; ++i)
        trap_Cvar_Register(nullptr, bank(i).c_str(), "", CVAR_ARCHIVE);
}
static bool favorite(const string& key) {
    for (const auto& saved : view.favorites) if (key == saved) return true;
    return false;
}
static void loadFavorites() {
    view.favorites.clear();
    for (int i = 0; i < favoriteBanks; ++i) {
        std::istringstream input(get(bank(i).c_str()));
        string key;
        while (input >> key)
            if ((key.compare(0, 2, "c:") == 0 || key.compare(0, 2, "m:") == 0) &&
                commandWire::validName(key.substr(2)) && !favorite(key)) view.favorites.push_back(key);
    }
}
static bool saveFavorites(const vector<string>& names) {
    string values[favoriteBanks];
    int i = 0;
    for (const auto& key : names) {
        if (values[i].size() + key.size() + 1 > 240 && ++i == favoriteBanks) return false;
        if (!values[i].empty()) values[i] += ' ';
        values[i] += key;
    }
    for (int n = 0; n < favoriteBanks; ++n)
        if (get(bank(n).c_str()) != values[n]) set(bank(n).c_str(), values[n]);
    view.favorites = names;
    return true;
}
static const Entry* selectedEntry() {
    for (const auto& e : view.entries) if (e.name == view.selected) return &e;
    return nullptr;
}
static void favoriteCounts() {
    int count = 0;
    for (const auto& e : view.entries) if (favorite(e.key())) ++count;
    set("ui_cmdFavCount", to_string(count));
    const auto* entry = selectedEntry();
    set("ui_cmdFav", entry ? (favorite(entry->key()) ? "1" : "0") : "-1");
}
static int effectiveKind() { return view.player ? 2 : view.targetKind; }
static const char* const fields[] = { "ui_cmdArgs", "ui_cmdArgs2", "ui_cmdArgs3" };
static string trimmed(const string& raw) {
    const size_t a = raw.find_first_not_of(' ');
    return a == string::npos ? "" : raw.substr(a, raw.find_last_not_of(' ') - a + 1);
}
static string fieldText(int i) { return trimmed(get(fields[i])); }

static void chooseField(int index) {
    view.activeField = index;
    view.choices.clear();
    const auto* entry = selectedEntry();
    if (entry && index >= 0 && index < view.fields)
        view.choices = panelForms::presets(view.formName, entry->custom(), index, effectiveKind());
    // Buttons cache their first label width. Changing a command must
    // re-centre the new labels, including after switching between fields.
    if (auto* menu = Menus_FindByName("ingame_commands")) {
        for (int i = 0; i < menu->itemCount; ++i) {
            auto* item = menu->items[i];
            if (item->type == ITEM_TYPE_BUTTON && item->cvar) item->textRect.w = 0;
        }
    }
    set("ui_cmdChoiceField", view.choices.empty() ? "" : view.form.label[index]);
    for (int i = 0; i < 6; ++i) {
        const bool available = i < int(view.choices.size());
        set(va("ui_cmdOption%d", i), available ? view.choices[i].first : "");
        set(va("ui_cmdHasOption%d", i), available ? "1" : "0");
    }
}
static string parameters(string* error = nullptr) {
    const auto* e = selectedEntry();
    if (!e || !view.fields) return "";
    string values[3];
    for (int i = 0; i < view.fields; ++i) values[i] = fieldText(i);
    if (error) *error = panelForms::validate(view.formName, e->custom(), values, effectiveKind());
    string result;
    for (int i = 0; i < view.fields; ++i) {
        if (values[i].empty()) continue;
        if (error && i && values[i-1].empty() && error->empty()) *error = "Fill the preceding field first.";
        if (!result.empty()) result += ' ';
        result += values[i];
    }
    return result;
}
static void formControls() {
    const auto* e = selectedEntry();
    view.fields = 0;
    view.form = {};
    view.params.clear();
    if (e && view.targetKind >= 0) {
        const string usage = view.formName.empty() || view.formName == e->name ? view.usage : "!" + view.formName + " [1]";
        view.form = panelForms::describe(view.formName, e->custom(), effectiveKind(), usage);
        if (view.switchMode == 1 && view.formName != "laser")
            view.form = {{"Enabled"}, "Choose ON or OFF, then confirm. Leave empty to request status."};
        if (view.switchMode == 4 || view.switchMode == 5) view.form = {};
    }
    for (int i = 0; i < 3; ++i) {
        if (!view.form.label[i].empty()) view.fields = i + 1;
        set(fields[i], "");
        set(va("ui_cmdLabel%d", i + 1), view.form.label[i]);
    }
    set("ui_cmdFields", to_string(view.fields));
    chooseField(0);
    for (int i = 1; i < view.fields && view.choices.empty(); ++i) chooseField(i);
    string hint = view.form.hint;
    if (hint.empty() && e && view.targetKind >= 0) {
        if (view.switchMode == 4 || view.switchMode == 5)
            hint = view.switchMode == 4 ? "This command turns the option off." : "This command turns the option on.";
        else if (view.targetKind == 2) hint = "Select a player above. The server verifies the target before execution.";
        else hint = view.fields ? "Use the syntax above. Check the preview before confirming." : "No additional parameters required.";
    }
    set("ui_cmdHint", hint);
    set("ui_cmdGuide", view.fields || !e || view.targetKind < 0 ? hint :
        "Preview checks the command and shows who can see it. Confirm sends it.");
}
static void controls() {
    set("ui_cmdControls", view.ticket || view.operation == "run" ? "0" : to_string(view.switchMode));
    string state;
    if (view.switchMode)
        state = view.switchState == 2 ? "State pending" : view.switchState ? "Server  ^2ON" : "Server  ^1OFF";
    else if (view.fuseForm)
        state = view.fuseSeconds > 0 ? "Server  " + to_string(view.fuseSeconds) + " sec" : "State pending";
    set("ui_cmdState", state);
    set("ui_cmdSwitch", view.switchMode || view.fuseForm ? "1" : "0");
}
static void clearReply() {
    set("ui_cmdSeq", "");
    for (int i = 0; i < commandWire::pieces; ++i) set(va("ui_cmdReply%d", i), "");
}
static void resetList(int feeder) {
    view.updating = true;
    Menu_SetFeederSelection(nullptr, feeder, 0, "ingame_commands");
    view.updating = false;
}
// Use the actual menu font and width. A syntax line is a separate command
// form, so preserve hard breaks even when two forms would fit in one row.
static void wrapHelp(const string& text, float scale, float width) {
    std::istringstream input(text);
    string line;
    while (std::getline(input, line)) {
        for (char& ch : line) if ((unsigned char)ch < 32) ch = ' ';
        size_t begin = line.find_first_not_of(' ');
        while (begin != string::npos) {
            size_t end = begin + 1;
            while (end < line.size() &&
                   uiInfo.uiDC.textWidth(line.c_str() + begin, scale, int(end + 1 - begin)) <= width)
                ++end;
            if (end < line.size()) {
                const auto space = line.rfind(' ', end);
                if (space != string::npos && space > begin) end = space;
            }
            view.help.push_back(line.substr(begin, end - begin));
            begin = line.find_first_not_of(' ', end);
        }
    }
}
static void layoutHelp() {
    view.help.clear();
    menuDef_t* menu = Menus_FindByName("ingame_commands");
    if (!menu) return;
    for (int i = 0; i < menu->itemCount; ++i) {
        itemDef_t* item = menu->items[i];
        if (item->type != ITEM_TYPE_LISTBOX || item->special != FEEDER_CMD_HELP) continue;
        const auto* list = static_cast<const listBoxDef_t*>(item->typeData);
        if (!list || !list->numColumns) return;
        view.helpRows = view.targetKind > 0 ? 4 : 12;
        item->window.rect.h = list->elementHeight * view.helpRows;
        const float width = list->columnInfo[0].width - 5.f;
        const int font = uiInfo.activeFont;
        uiInfo.uiDC.textFont(item->font);
        wrapHelp(view.usage, item->textscale, width);
        for (auto& row : view.help) row.insert(0, "^7");
        if (!view.help.empty() && !view.description.empty()) view.help.emplace_back();
        wrapHelp(view.description, item->textscale, width);
        uiInfo.uiDC.textFont(font);
        set("ui_cmdPageable", int(view.help.size()) > view.helpRows ? "1" : "0");
        resetList(FEEDER_CMD_HELP);
        return;
    }
}
static bool pageHelp(qboolean down) {
    if (!view.open || !view.helpRows || int(view.help.size()) <= view.helpRows) return false;
    menuDef_t* menu = Menu_GetFocused();
    if (!menu || Q_stricmp(menu->window.name, "ingame_commands")) return false;
    for (int i = 0; i < view.helpRows; ++i) Menu_ScrollFeeder(menu, FEEDER_CMD_HELP, down);
    return true;
}
static void request(const string& op, const string& body = "") {
    view.operation = op;
    view.payload = body;
    view.pending = view.retries = 0;
}
// Fit both lines using the active font. Never clip a confirmed command
// silently if a language pack or a replacement font is wider.
static bool showText(const char* line1, const char* line2, const string& text, int width) {
    const int font = uiInfo.activeFont;
    uiInfo.uiDC.textFont(UI_FONT_COURBD_21);
    const auto split = [](const string& s, int w) {
        size_t n = 0;
        while (n < s.size() && uiInfo.uiDC.textWidth(s.substr(0, n + 1).c_str(), .22f, 0) <= w) ++n;
        if (n && n < s.size() && s[n-1] == '^') --n;
        return n;
    };
    const auto pos = split(text, width);
    set(line1, text.substr(0, pos));
    const string rest = text.substr(pos);
    const auto end = split(rest, width);
    set(line2, end == rest.size() ? rest : rest.substr(0, end > 3 ? end - 3 : 0) + "...");
    uiInfo.uiDC.textFont(font);
    return end == rest.size();
}
static void livePreview() {
    const bool ready = view.targetKind >= 0 && !view.selected.empty();
    string text;
    if (ready) {
        text = "!" + view.selected;
        if (view.player) text += " " + to_string(view.slots[view.player]);
        else if (view.targetKind == 2) text += " <player>";
        if (!view.params.empty()) text += " " + view.params;
    }
    set("ui_cmdSubject", !ready ? "" : view.player ? view.players[view.player] :
        view.targetKind == 2 ? "Choose a player" : "");
    set("ui_cmdPhase", ready ? "DRAFT" : "");
    set("ui_cmdExpires", "");
    showText("ui_cmdPreview1", "ui_cmdPreview2", text, 515);
}
static void cancel() {
    if (view.operation == "preview") request("");
    view.ticket = 0;
    set("ui_cmdConfirm", view.targetKind < 0 ? "-1" : "0");
    livePreview();
    controls();
}
static void details(const string& name) {
    cancel();
    view.selected = name;
    view.formName = name;
    view.params.clear();
    view.usage.clear();
    view.description.clear();
    view.help.clear();
    set("ui_cmdPageable", "0");
    view.targetKind = -1;
    view.player = 0;
    resetList(FEEDER_CMD_PLAYERS);
    view.switchMode = 0;
    view.fuseForm = false;
    view.fuseSeconds = 0;
    view.switchState = 2;
    formControls();
    favoriteCounts();
    controls();
    // The full name remains in the wrapped syntax even for a long custom alias.
    set("ui_cmdName", name.empty() ? "" : "!" + (name.size() > 16 ? name.substr(0, 13) + "..." : name));
    set("ui_cmdTarget", "0");
    set("ui_cmdTargetHint", "");
    set("ui_cmdConfirm", "-1");
    livePreview();
    request(name.empty() ? "" : "info", name);
}
static void clear() {
    view = Panel{};
    details("");
    clearReply();
    set("ui_cmdSearch", "");
    set("ui_cmdPlayerSearch", "");
    set("ui_cmdTab", "-1");
    set("ui_cmdMod", "0");
    set("ui_cmdCustom", "0");
    set("ui_cmdCanCreate", "0");
    status("");
}
static void refresh(bool keepFilter = true) {
    const string search = keepFilter ? get("ui_cmdSearch") : "";
    const string tab = keepFilter ? get("ui_cmdTab") : "0";
    clear();
    set("ui_cmdSearch", search);
    loadFavorites();
    set("ui_cmdTab", tab);
    view.open = true;
    view.reset = get("ui_cmdReset");
    status("Loading available commands...");
    request("list", "0");
}
static void fail(const string& reason) {
    clear();
    view.open = true;
    view.reset = get("ui_cmdReset");
    status(reason);
}

static bool contains(const string& value, const char* query) {
    const size_t len = strlen(query);
    if (!len) return true;
    for (size_t i = 0; i + len <= value.size(); ++i)
        if (!Q_stricmpn(value.c_str() + i, query, int(len))) return true;
    return false;
}
static void players() {
    view.playerSearch = get("ui_cmdPlayerSearch");
    vector<int> slots(1, -1);
    vector<string> names(1, "No target");
    for (int slot = 0; slot < MAX_CLIENTS; ++slot) {
        char data[MAX_INFO_STRING];
        if (!trap_GetConfigString(CS_PLAYERS + slot, data, sizeof(data)) || !*data) continue;
        char name[MAX_NAME_LENGTH];
        Q_strncpyz(name, Info_ValueForKey(data, "n"), sizeof(name));
        Q_CleanStr(name);
        const string row = to_string(slot) + "  " + name;
        if (!contains(row, view.playerSearch.c_str())) continue;
        slots.push_back(slot);
        names.push_back(row);
    }
    if (names.size() == 1) names[0] = "No matching players";
    if (view.slots == slots && view.players == names) return;
    if (view.player) {
        cancel();
        view.player = 0;
        formControls();
        status("Select a player again.");
    }
    view.slots.swap(slots);
    view.players.swap(names);
    resetList(FEEDER_CMD_PLAYERS);
}
static bool matches(const Entry& e) {
    if (view.tab == Favorites ? !favorite(e.key()) : e.custom() != (view.tab == Custom)) return false;
    const char* query = view.search.c_str();
    if (*query == '!') ++query;
    return contains(e.name, query) || (e.name == "banlist" && contains("showbans", query));
}
static void group(int index) {
    view.tabIndex = index;
    view.commands.clear();
    if (index >= 0 && index < int(view.groups.size())) {
        const char* query = view.search.c_str();
        if (*query == '!') ++query;
        // An exact search for e.g. setxp must not preselect resetxp.
        for (const auto& e : view.entries) {
            if ((view.groups[index] >= 0 && e.category != view.groups[index]) || !matches(e)) continue;
            if (*query && !Q_stricmp(e.name.c_str(), query)) view.commands.insert(view.commands.begin(), e.name);
            else view.commands.push_back(e.name);
        }
    }
    resetList(FEEDER_CMD_COMMANDS);
    details(view.commands.empty() ? "" : view.commands.front());
    status(view.commands.empty() ? "No matching commands." : "Loading command details...");
}
static void filter() {
    view.search = get("ui_cmdSearch");
    view.groups.clear();
    view.labels.clear();
    int totals[commandWire::categoryCount] = {};
    for (const auto& e : view.entries) if (matches(e)) ++totals[e.category];
    for (int i = 0; i < commandWire::categoryCount; ++i) {
        if (!totals[i]) continue;
        view.groups.push_back(i);
        string label = commandWire::categoryLabels[i];
        if (view.tab == Favorites && i > commandWire::custom) label = "+ " + label;
        view.labels.push_back(label + " (" + to_string(totals[i]) + ")");
    }
    if (view.groups.size() > 1 && (!view.search.empty() || view.tab == Favorites)) {
        int count = 0;
        for (int n : totals) count += n;
        view.groups.insert(view.groups.begin(), -1);
        view.labels.insert(view.labels.begin(), string(view.tab == Favorites ? "All favorites (" : "All results (") + to_string(count) + ")");
    }
    set("ui_cmdTab", to_string(view.tab));
    resetList(FEEDER_CMD_CATEGORIES);
    group(0);
    if (view.tab == Favorites && view.groups.empty() && view.search.empty())
        status("Use + FAV on a command to save it here.");
}
static void toggleFavorite() {
    const auto* e = selectedEntry();
    if (!e) return;
    const auto key = e->key();
    const bool remove = favorite(key);
    vector<string> saved;
    for (const auto& existing : view.favorites)
        if (existing != key) saved.push_back(existing);
    if (!remove) saved.push_back(key);
    if (!saveFavorites(saved)) { status("Favorites full. Remove one first."); return; }
    if (view.tab == Favorites) filter();
    else {
        favoriteCounts();
        status(remove ? "Removed from favorites." : "Saved in favorites.");
    }
}
static bool owns(float id) {
    return id == FEEDER_CMD_CATEGORIES || id == FEEDER_CMD_COMMANDS ||
           id == FEEDER_CMD_PLAYERS || id == FEEDER_CMD_HELP;
}
static const vector<string>& rows(float id) {
    if (id == FEEDER_CMD_CATEGORIES) return view.labels;
    if (id == FEEDER_CMD_HELP) return view.help;
    return id == FEEDER_CMD_COMMANDS ? view.commands : view.players;
}
static const char* item(float id, int index) {
    const auto& data = rows(id);
    return index >= 0 && index < int(data.size()) ? data[index].c_str() : "";
}
static void select(float id, int index) {
    if (id == FEEDER_CMD_HELP || view.updating || !view.loaded || view.saving() || view.creating ||
        index < 0 || index >= int(rows(id).size())) return;
    if (id == FEEDER_CMD_CATEGORIES) {
        if (index != view.tabIndex) group(index);
    } else if (id == FEEDER_CMD_COMMANDS) {
        if (view.commands[index] != view.selected) details(view.commands[index]);
    } else if (view.player != index) {
        const int before = effectiveKind();
        view.player = index;
        cancel();
        if (before != effectiveKind()) formControls();
        livePreview();
        status("Check the target and parameters before sending.");
    }
}

// The server decides whether the owner may open the editor. The only write
// operation is a single-use ticket for the exact draft checked by the server.
static const char* const draftKeys[] = { "ui_newName", "ui_newExec", "ui_newDesc", "ui_newLevels" };
static string draftPayload() {
    string values[4];
    for (int i = 0; i < 4; ++i) values[i] = trimmed(get(draftKeys[i]));
    if (!values[0].empty() && values[0][0] == '!') values[0].erase(0, 1);
    const string category = commandWire::categoryKeys[view.category];
    return commandWire::encode(values[0]) + " " + commandWire::encode(category) + " " +
           commandWire::encode(values[1]) + " " + commandWire::encode(values[2]) + " " +
           commandWire::encode(values[3]);
}
static void draftChanged() {
    if (view.operation == "draft") request("");
    view.ticket = 0;
    view.draft = draftPayload();
    set("ui_newReady", "0");
    set("ui_newExpires", "");
    set("ui_newCategory", commandWire::categoryLabels[view.category]);
    set("ui_newMessage", "Review checks the entry. Only Save writes it to commands.db.");
    showText("ui_newReview1", "ui_newReview2", "exec = " + trimmed(get(draftKeys[1])), 570);
}
static void leaveCreator(bool saved) {
    const string name = trimmed(get(draftKeys[0]));
    for (const char* key : draftKeys) set(key, "");
    set("ui_newReview1", "");
    set("ui_newReview2", "");
    Menus_CloseByName("ingame_command_new");
    Menus_ActivateByName("ingame_commands", qtrue);
    view.creating = false;
    view.draft.clear();
    view.ticket = 0;
    if (saved) {
        set("ui_cmdTab", "1");
        set("ui_cmdSearch", name);
        refresh();
        view.savedName = name;
        status("Saved to commands.db.");
    } else {
        request("");
        cancel();
        status("No changes saved.");
    }
}
static bool creatorAction(const char* action) {
    if (!Q_stricmp(action, "cmdNew")) {
        if (!view.loaded || !view.canCreate || view.saving() || view.creating ||
            !Menus_FindByName("ingame_command_new")) return true;
        cancel();
        request("");
        view.creating = true;
        view.category = commandWire::custom;
        for (const char* key : draftKeys) set(key, "");
        set("ui_newLevels", get("ui_cmdOwnerLevel"));
        draftChanged();
        Menus_CloseByName("ingame_commands");
        Menus_ActivateByName("ingame_command_new", qtrue);
        return true;
    }
    if (!view.creating) return false;
    if (view.saving()) return true;
    if (!Q_stricmp(action, "cmdDiscard")) leaveCreator(false);
    else if (!Q_stricmp(action, "cmdNewPrev") || !Q_stricmp(action, "cmdNewNext")) {
        view.category += !Q_stricmp(action, "cmdNewNext") ? 1 : -1;
        if (view.category >= commandWire::categoryCount) view.category = commandWire::custom;
        if (view.category < commandWire::custom) view.category = commandWire::categoryCount - 1;
        draftChanged();
    } else if (!Q_stricmpn(action, "cmdTemplate", 11)) {
        const char* templates[] = {"qsay [n] needs support!", "cp [n] needs support!", "bot moveskill [1]",
                                    "bot difficulty [1]", "g_noreload [1]", "g_nocharge [1]",
                                    "g_laser [1]", "g_dynamiteTime [1]"};
        const int i = action[11] - '0';
        if (i >= 0 && i < int(sizeof(templates) / sizeof(templates[0]))) {
            set("ui_newExec", templates[i]);
            draftChanged();
        }
    } else if (!Q_stricmp(action, "cmdReview")) {
        draftChanged();
        if (trimmed(get("ui_newName")).empty() || trimmed(get("ui_newExec")).empty() ||
            trimmed(get("ui_newDesc")).empty() || trimmed(get("ui_newLevels")).empty())
            set("ui_newMessage", "Fill in all fields. Choose the levels allowed to use this command.");
        else if (view.draft.size() > 800) set("ui_newMessage", "Entry too long. Shorten the fields.");
        else {
            request("draft", view.draft);
            set("ui_newMessage", "Checking the entry on the server...");
        }
    } else if (!Q_stricmp(action, "cmdSave")) {
        if (view.ticket && view.draft == draftPayload()) {
            request("save", to_string(view.ticket));
            view.ticket = 0;
            set("ui_newReady", "-1");
            set("ui_newMessage", "Saving to commands.db...");
        } else draftChanged();
    }
    return true;
}

static bool receive(const string& body, int now) {
    std::istringstream input(body);
    string key, a, b, c, d;
    input >> key >> a >> b >> c >> d;
    const string op = view.operation;
    request("");
    view.checkAt = now + 3000;
    if (view.creating) {
        int ticket;
        if (op == "draft" && key == "T" && commandWire::number(a, ticket) && ticket) {
            view.ticket = ticket;
            view.expires = view.sent + 30000;
            view.countdown = -1;
            set("ui_newReady", "1");
            set("ui_newMessage", "Entry checked. Save adds this command without running it.");
        } else if (op == "save" && key == "S") leaveCreator(true);
        else if (key == "E" && (a == "changed" || a == "denied" || a == "unavailable")) {
            leaveCreator(false);
            refresh();
        } else {
            string error;
            draftChanged();
            if (key != "V" || !commandWire::decode(a, error)) error = "Cannot save. Review the fields and retry.";
            set("ui_newMessage", error);
        }
        return true;
    }
    if (key == "E") {
        cancel();
        if (a == "changed" || a == "denied") refresh();
        else if (a == "muted") fail("Muted. Public commands unavailable.");
        else if (a == "unavailable") fail("Commands unavailable on this server.");
        else if (a == "target") { players(); status("Choose a connected player and preview again."); }
        else if (a == "length") status("Command too long. Shorten the parameters.");
        else if (a == "expired") status("Preview expired. Preview the command again.");
        else if (a == "wait") status("Please wait before sending another command.");
        else status("Command rejected. Check syntax and console.");
        return true;
    }
    if (op == "check" && key == "K") {
        if (!a.empty()) {
            int mode, state;
            if (!commandWire::number(a, mode) || mode != view.switchMode ||
                !commandWire::number(b, state) || state > 2) return false;
            if (state != view.switchState) {
                if (view.ticket) {
                    cancel();
                    status("Server setting changed. Preview again.");
                }
                view.switchState = state;
                controls();
            }
        }
        players();
        return true;
    }
    if (op == "run" && key == "R") {
        view.checkAt = now + 300;
        if (view.switchMode) view.switchState = 2;
        controls();
        status("Command sent. Check the console for results.");
        return true;
    }
    int num;
    if (!commandWire::number(a, num)) return false;
    if (op == "list" && key == "L") {
        int next;
        if (!num || (view.revision && view.revision != num) || !commandWire::number(b, next) ||
            next > commandWire::maxEntries || (next && next <= view.next)) return false;
        view.revision = num;
        view.next = next;
        std::istringstream list(body);
        list >> key >> a >> b;
        while (list >> c) {
            const size_t colon = c.find(':');
            int cat;
            if (colon == string::npos || !commandWire::number(c.substr(0, colon), cat) ||
                cat >= commandWire::categoryCount || !commandWire::validName(c.substr(colon + 1)) ||
                view.entries.size() >= commandWire::maxEntries) return false;
            view.entries.push_back({cat, c.substr(colon + 1)});
        }
        if (next) { request("list", b); return true; }
        view.loaded = true;
        int local = 0;
        for (const auto& entry : view.entries) if (!entry.custom()) ++local;
        set("ui_cmdMod", to_string(local));
        set("ui_cmdCustom", to_string(view.entries.size() - local));
        view.tab = get("ui_cmdTab") == "2" ? Favorites :
                   !local || (view.entries.size() > size_t(local) && get("ui_cmdTab") == "1") ? Custom : Mod;
        players();
        filter();
        if (view.entries.empty()) status("No commands available for this player.");
        return true;
    }
    string first, second;
    if (op == "info" && key == "D" && num <= 2 &&
        commandWire::decode(b, first) && commandWire::decode(c, second)) {
        const size_t used = view.usage.size() + view.description.size();
        const size_t added = first.size() + second.size();
        if (used + added > commandWire::maxHelp) return false;
        view.usage += first;
        view.description += second;
        if (!d.empty() && d != "0") {
            int next;
            if (added != commandWire::helpChunk || !commandWire::number(d, next) ||
                size_t(next) != used + added || next >= commandWire::maxHelp) return false;
            request("info", view.selected + " " + d);
            return true;
        }
        string mode, state;
        if (d == "0" && (!(input >> mode >> state) ||
            !commandWire::number(mode, view.switchMode) || view.switchMode > 5 || view.switchMode == 3 ||
            !commandWire::number(state, view.switchState) || view.switchState > 2)) return false;
        view.targetKind = num;
        int owner = 0;
        string editor;
        view.canCreate = (input >> editor) && commandWire::number(editor, owner) && owner > 0;
        string form;
        if (input >> form && (form == "botskill" || form == "botdiff" || form == "headshot" ||
            form == "laser" || form == "dynamite" || form == "dynamite_seconds"))
            view.formName = form;
        else if (view.formName == "laser" || view.formName == "dynamite" || view.formName == "dynamite_seconds") {
            // Only specialize a recognized template. An owner can reuse the
            // same name for a completely unrelated commands.db macro.
            if (const auto* entry = selectedEntry()) {
                if (entry->custom()) view.formName = view.usage == "!" + entry->name ? entry->name : "";
            }
        }
        view.fuseForm = form == "dynamite" || form == "dynamite_seconds";
        if (view.fuseForm) view.fuseSeconds = int(trap_Cvar_VariableValue("cg_dynamiteTime"));
        set("ui_cmdCanCreate", view.canCreate ? "1" : "0");
        set("ui_cmdOwnerLevel", to_string(owner));
        formControls();
        controls();
        livePreview();
        layoutHelp();
        set("ui_cmdConfirm", "0");
        set("ui_cmdTarget", num ? "1" : "0");
        set("ui_cmdTargetHint", num == 2 ? "Player required" : num ? "Optional player" : "");
        if (!view.savedName.empty()) {
            status("Saved to commands.db. Available immediately.");
            view.savedName.clear();
        } else status(num == 2 ? "Select a player to continue." : "Check the inputs, then preview your command.");
        return true;
    }
    if (op == "preview" && key == "P" && num && (b == "S" || b == "C") &&
        commandWire::decode(c, first) && commandWire::decode(d, second) && first.size() <= 160) {
        view.ticket = num;
        controls();
        set("ui_cmdConfirm", "1");
        view.expires = view.sent + 30000;
        view.countdown = -1;
        if (!showText("ui_cmdPreview1", "ui_cmdPreview2", first, 515)) {
            cancel();
            status("Preview too wide. Shorten the inputs.");
            return true;
        }
        set("ui_cmdPhase", b == "S" ? "SILENT" : "^3PUBLIC");
        if (!second.empty()) set("ui_cmdSubject", second);
        status(b == "S" ? "Checked. Confirm to run silently." : "Visible in public chat. Check before sending.");
        return true;
    }
    return false;
}

static void tick(int now) {
    if (!view.open) return;
    uiClientState_t cs;
    trap_GetClientState(&cs);
    const menuDef_t* menu = Menu_GetFocused();
    if (cs.connState != CA_ACTIVE || !menu || Q_stricmp(menu->window.name, view.creating ? "ingame_command_new" : "ingame_commands")) {
        clear();
        return;
    }
    if (view.reset != get("ui_cmdReset")) {
        if (view.creating) leaveCreator(false);
        refresh();
    }
    if (view.ticket) {
        const int remaining = (view.expires - now + 999) / 1000;
        if (remaining <= 0 || remaining > 30) {
            if (view.creating) draftChanged();
            else { cancel(); status("Preview expired. Preview again."); }
        } else if (remaining != view.countdown) {
            view.countdown = remaining;
            set(view.creating ? "ui_newExpires" : "ui_cmdExpires", to_string(remaining) + " s");
        }
    }
    if (view.creating) {
        if (!view.saving() && view.draft != draftPayload()) draftChanged();
    } else if (view.loaded && !view.saving()) {
        if (view.search != get("ui_cmdSearch")) filter();
        if (view.fuseForm) {
            const int seconds = int(trap_Cvar_VariableValue("cg_dynamiteTime"));
            if (view.fuseSeconds != seconds) {
                view.fuseSeconds = seconds;
                if (view.ticket || view.operation == "preview") {
                    cancel();
                    status("Server timer changed. Preview again.");
                }
                controls();
            }
        }
        if (view.targetKind > 0 && view.playerSearch != get("ui_cmdPlayerSearch")) players();
        if (g_editingField && g_editItem && g_editItem->cvar) {
            for (int i = 0; i < view.fields; ++i)
                if (view.activeField != i && !Q_stricmp(g_editItem->cvar, fields[i])) chooseField(i);
        }
        const string args = parameters();
        if (args != view.params) {
            if (view.ticket || view.operation == "preview") status("Parameters changed. Preview again.");
            view.params = args;
            cancel();
        }
    }
    if (view.pending) {
        if (get("ui_cmdSeq") == to_string(view.pending)) {
            string body;
            for (int i = 0; i < commandWire::pieces; ++i) body += get(va("ui_cmdReply%d", i));
            clearReply();
            if (!receive(body, now)) {
                if (view.creating) leaveCreator(false);
                fail("Invalid reply. Refresh to try again.");
            }
        } else if (now - view.sent > 1800) {
            // Never replay an action, even when the response was lost.
            if (view.creating) {
                request("");
                draftChanged();
                set("ui_newMessage", "No reply. Check commands.db before retrying.");
            } else if (view.operation == "run") fail("No confirmation. Check the console before retrying.");
            else if (++view.retries > 1) fail("Server did not answer. Select Refresh to retry.");
            else view.pending = 0;
        }
    }
    if (view.loaded && !view.creating && view.operation.empty() && now >= view.checkAt) request("check", view.switchMode ? view.selected : "");
    if (view.pending || view.operation.empty() || (now < nextSend && nextSend - now <= 250)) return;
    if (++sequence >= 999999999) sequence = 1;
    view.pending = sequence;
    view.sent = now;
    nextSend = now + 250;
    const string line = "cmd xcmd " + view.operation + " " + to_string(sequence) + " " +
        to_string(view.revision) + " " + view.payload + "\n";
    // Do not queue behind a user's looping wait/exec bind. All variable
    // arguments are validated tokens or hex, never executable menu text.
    trap_Cmd_ExecuteText(EXEC_INSERT, line.c_str());
}

static bool script(const char* name) {
    if (!Q_stricmp(name, "cmdOpen")) {
        if (view.creating) return true;
        if (!sequence) sequence = int(unsigned(trap_Milliseconds()) % 900000000u);
        refresh(false);
        return true;
    }
    if (!Q_stricmp(name, "cmdClose")) { if (!view.creating) clear(); return true; }
    if (!view.open) return false;
    if (creatorAction(name)) return true;
    if (!Q_stricmp(name, "cmdHelpUp")) return pageHelp(qfalse);
    if (!Q_stricmp(name, "cmdHelpDown")) return pageHelp(qtrue);
    if (!Q_stricmp(name, "cmdRefresh")) { refresh(); return true; }
    if (!Q_stricmp(name, "cmdCancel")) { cancel(); status("Preview cancelled."); return true; }
    if (!view.loaded || view.operation == "run") return false;
    if (!Q_stricmp(name, "cmdResetFields")) {
        cancel();
        formControls();
        livePreview();
        status("Inputs cleared.");
        return true;
    }
    if (!Q_stricmpn(name, "cmdOption", 9)) {
        const int index = name[9] - '0';
        const int field = view.activeField;
        if (index < 0 || index >= int(view.choices.size()) || field < 0 || field >= view.fields) return true;
        const auto value = view.choices[index].second;
        if (field == 0 && (view.selected == "vpn" || view.selected == "aa" ||
            view.selected == "whitelist" || view.selected == "blacklist" ||
            view.selected == "nguidlist" || view.selected == "userlist" ||
            view.selected == "banlist" || view.selected == "help" || view.selected == "give"))
            for (int i = 1; i < view.fields; ++i) set(fields[i], "");
        set(fields[field], value);
        view.params = parameters();
        cancel();
        status("Input updated. Review before sending.");
        if (view.selected == "addbot" && !field && view.fields > 1) chooseField(1);
        return true;
    }
    if (!Q_stricmp(name, "cmdClear")) {
        set("ui_cmdSearch", "");
        filter();
        return true;
    }
    if (!Q_stricmp(name, "cmdFavorite")) { toggleFavorite(); return true; }
    if (!Q_stricmp(name, "cmdMod") || !Q_stricmp(name, "cmdCustom") || !Q_stricmp(name, "cmdFavorites")) {
        view.tab = !Q_stricmp(name, "cmdFavorites") ? Favorites : !Q_stricmp(name, "cmdCustom") ? Custom : Mod;
        set("ui_cmdSearch", "");
        filter();
        return true;
    }
    const bool turnOn = !Q_stricmp(name, "cmdOn");
    const bool change = turnOn || !Q_stricmp(name, "cmdOff");
    if (change) {
        if (view.ticket || !view.switchMode || (view.switchMode == 4 && turnOn) ||
            (view.switchMode == 5 && !turnOn)) return true;
        if (view.switchMode == 1 || view.switchMode == 2) {
            set(fields[0], view.switchMode == 1 ? (turnOn ? "1" : "0") : (turnOn ? "on" : "off"));
            set(fields[1], "");
            set(fields[2], "");
        }
    }
    if (change || !Q_stricmp(name, "cmdPreview")) {
        if (view.targetKind < 0 || view.selected.empty()) { status("Select a command first."); return true; }
        const int slot = view.slots[view.player];
        if (view.targetKind == 2 && slot < 0) { status("Select a player first."); return true; }
        string error;
        view.params = parameters(&error);
        if (!error.empty()) { status(error); return true; }
        if (!commandWire::validArgs(view.params)) { status("Invalid or overly long parameters."); return true; }
        request("preview", view.selected + " " + to_string(slot + 1) + " " + commandWire::encode(view.params));
        status("Checking command...");
        return true;
    }
    if (!Q_stricmp(name, "cmdConfirm")) {
        if (!view.ticket || view.params != parameters() || view.search != get("ui_cmdSearch")) {
            cancel();
            status("Selection changed. Preview again.");
            return true;
        }
        request("run", to_string(view.ticket));
        cancel();
        status("Sending command...");
        return true;
    }
    return false;
}
}
