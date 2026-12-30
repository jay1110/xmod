// Read-only ESC rule book. The server decides which sections are visible.
// Each request names the preceding byte position and revision. Never request
// a second block until the first is accepted and more rows are needed.

namespace rulesUI {
using std::string;
using std::to_string;
using panelUI::get;
using panelUI::set;

struct Row { string number, text; };
struct Book {
    bool open, clanAllowed, complete, haveTitle;
    int tab, pending, sent, retries, revision, offset, total, count, displayed, checkAt;
    string reset, partial;
    std::vector<Row> rows;
};
static Book book{};
static int sequence, nextSend;

static void clearReply() {
    set("ui_rulesPending", "");
    set("ui_rulesSeq", "");
    for (int i = 0; i < commandWire::pieces; ++i) set(va("ui_rulesReply%d", i), "");
}
static void close() {
    if (!book.open) return;
    book = {};
    clearReply();
    set("ui_rulesTitle", "");
    set("ui_rulesClan", "0");
    set("ui_rulesInfo", "");
}
static void begin(int tab) {
    const bool allow = tab && book.clanAllowed;
    close();
    book.open = true;
    book.tab = tab;
    book.clanAllowed = allow;
    book.reset = get("ui_cmdReset");
    set("ui_rulesChanged", "0");
    clearReply();
    set("ui_rulesTab", to_string(tab));
    set("ui_rulesClan", allow ? "1" : "0");
    set("ui_rulesTitle", "");
    set("ui_rulesInfo", "Loading...");
    Menu_SetFeederSelection(nullptr, FEEDER_RULES, 0, "ingame_rules");
}
static void fail(const char* message) {
    begin(0);
    book.complete = true;
    set("ui_rulesInfo", message);
}
static itemDef_t* listItem(menuDef_t* menu) {
    if (!menu || Q_stricmp(menu->window.name, "ingame_rules")) return nullptr;
    for (int n = 0; n < menu->itemCount; ++n) {
        auto* item = menu->items[n];
        if (item->type == ITEM_TYPE_LISTBOX && item->special == FEEDER_RULES && item->typeData) return item;
    }
    return nullptr;
}
static bool page(qboolean down) {
    auto* menu = Menu_GetFocused();
    auto* item = listItem(menu);
    if (!item) return false;
    const auto* list = static_cast<listBoxDef_t*>(item->typeData);
    if (list->elementHeight <= 0) return false;
    const int lines = int(item->window.rect.h / list->elementHeight);
    for (int i = 1; i < lines; ++i) Menu_ScrollFeeder(menu, FEEDER_RULES, down);
    return true;
}
static const char* cell(int index, int column) {
    if (index < 0 || index >= int(book.rows.size())) return "";
    const auto& row = book.rows[index];
    return (column ? row.text : row.number).c_str();
}

// Split at word boundaries in the actual active menu font. Preserve color
// changes across wrapped rows and keep the number in a separate gutter.
static void addRule(const string& text, float scale, float width) {
    string label = "^3" + to_string(++book.displayed) + ".";
    string color;
    size_t start = 0;
    while (start < text.size()) {
        size_t end = start, space = string::npos;
        int visible = 0;
        while (end < text.size()) {
            if (Q_IsColorString(text.c_str() + end)) { end += 2; continue; }
            ++visible;
            if (text[end] == ' ') space = end;
            if (visible > 1 && uiInfo.uiDC.textWidth(text.c_str() + start, scale, visible) > width) break;
            ++end;
        }
        if (end < text.size() && space != string::npos && space > start) end = space;
        const string part = text.substr(start, end - start);
        book.rows.push_back({label, color + part});
        label.clear();
        for (size_t i = 0; i < part.size(); ++i) {
            if (Q_IsColorString(part.c_str() + i)) {
                color = part.substr(i, 2);
                ++i;
            }
        }
        start = text.find_first_not_of(' ', end);
    }
    if (book.displayed < book.count) book.rows.push_back({});
}

static bool receive(const string& body, const itemDef_t* item) {
    std::istringstream input(body);
    int meta[6];
    string word, data;
    for (int& value : meta)
        if (!(input >> word) || !commandWire::number(word, value)) return false;
    const int tab = meta[0], rev = meta[1], offset = meta[2], total = meta[3], count = meta[4], clan = meta[5];
    if (tab != book.tab || !rev || offset != book.offset || total > commandWire::maxRulesBody ||
        offset > total || count > 256 || clan > 1 || (tab && !clan) ||
        (offset && (book.revision != rev || book.total != total || book.count != count)) ||
        !(input >> word) || !commandWire::decode(word, data) || (input >> word)) return false;
    const int remaining = total - offset;
    const int expected = remaining < commandWire::rulesBlock ? remaining : commandWire::rulesBlock;
    if (int(data.size()) != expected) return false;
    for (unsigned char c : data) if ((c < 32 && c != '\n') || c == 127) return false;
    book.revision = rev;
    book.total = total;
    book.count = count;
    book.clanAllowed = clan != 0;
    book.offset += int(data.size());
    book.complete = book.offset == total;
    set("ui_rulesClan", clan ? "1" : "0");
    book.partial += data;
    const auto* list = static_cast<const listBoxDef_t*>(item->typeData);
    if (list->numColumns < 2 || list->columnInfo[1].width < 50) return false;
    size_t end;
    while ((end = book.partial.find('\n')) != string::npos) {
        string line = book.partial.substr(0, end);
        book.partial.erase(0, end + 1);
        if (!book.haveTitle) {
            if (line.size() > 64) return false;
            book.haveTitle = true;
            set("ui_rulesTitle", line);
        } else {
            if (line.empty() || line.size() > 1024 || book.displayed >= count) return false;
            const int font = uiInfo.activeFont;
            uiInfo.uiDC.textFont(item->font);
            addRule(line, item->textscale, list->columnInfo[1].width - 6.f);
            uiInfo.uiDC.textFont(font);
        }
    }
    if (book.partial.size() > 1024 || (book.complete && (!book.partial.empty() || book.displayed != count))) return false;
    set("ui_rulesInfo", !count ? "No rules published." : to_string(count) + (count == 1 ? " rule" : " rules"));
    return true;
}

static void tick(int now) {
    if (!book.open || (book.checkAt > now && book.checkAt - now <= 50)) return;
    book.checkAt = now + 50;
    const auto* item = listItem(Menu_GetFocused());
    if (!item) { close(); return; }
    uiClientState_t cs;
    trap_GetClientState(&cs);
    if (cs.connState != CA_ACTIVE) { close(); return; }
    if (book.reset != get("ui_cmdReset") || trap_Cvar_VariableValue("ui_rulesChanged")) {
        begin(0);
        return;
    }
    if (book.complete) return;
    if (book.pending) {
        if (get("ui_rulesSeq") == to_string(book.pending)) {
            string body;
            for (int i = 0; i < commandWire::pieces; ++i) body += get(va("ui_rulesReply%d", i));
            clearReply();
            book.pending = book.retries = 0;
            if (!receive(body, item)) { fail("Rules changed. Reopen this tab."); return; }
        } else if (now - book.sent > 2000) {
            if (++book.retries > 1) { fail("No reply. Reopen this tab."); return; }
            book.pending = 0;
        }
    }
    if (book.pending || book.complete || (nextSend > now && nextSend - now <= 300)) return;
    const auto* list = static_cast<const listBoxDef_t*>(item->typeData);
    if (list->elementHeight <= 0 || int(book.rows.size()) >
        list->startPos + int(item->window.rect.h / list->elementHeight) + 5) return;
    if (!sequence) sequence = int(unsigned(trap_Milliseconds()) % 900000000u);
    if (++sequence >= 999999999) sequence = 1;
    book.pending = sequence;
    book.sent = now;
    nextSend = now + 300;
    set("ui_rulesPending", to_string(sequence));
    trap_Cmd_ExecuteText(EXEC_INSERT, va("cmd xrules %d %d %d %d\n", sequence, book.tab, book.revision, book.offset));
}

static bool script(const char* action) {
    if (!Q_stricmp(action, "xmodRulesOpen")) {
        Menus_CloseByName("ingame_main");
        Menus_ActivateByName("ingame_rules", qtrue);
    } else if (!Q_stricmp(action, "rulesStart")) begin(0);
    else if (!Q_stricmp(action, "rulesClose")) close();
    else if (!book.open) return false;
    else if (!Q_stricmp(action, "rulesPublic")) begin(0);
    else if (!Q_stricmp(action, "rulesClan")) { if (book.clanAllowed && !book.tab) begin(1); }
    else if (!Q_stricmp(action, "rulesPgUp")) page(qfalse);
    else if (!Q_stricmp(action, "rulesPgDown")) page(qtrue);
    else return false;
    return true;
}
}
