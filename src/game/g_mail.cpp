#include <bgame/impl.h>
#include <bgame/chat_text.h>
#include <game/xmod_globals.h>
#include <climits>

namespace {
int MailId(const char *text) {
    if (!text || !*text) return 0;
    int id = 0;
    for (; *text; ++text) {
        if (*text < '0' || *text > '9') return 0;
        const int digit = *text - '0';
        if (id > (INT_MAX - digit) / 10) return 0;
        id = id * 10 + digit;
    }
    return id;
}

void MailLine(int slot, const std::string &message) {
    trap_SendServerCommand(slot, va("print \"%s\n\"", XmodChatText(message, 900).c_str()));
}

void SendMail(int slot, int sender, xmod::Database &db) {
    if (::xmod::isClientMuted(slot) || ::xmod::hasClientPrivilege(slot, priv::base::noPm)) {
        MailLine(slot, "You cannot send private messages.");
        return;
    }
    vector<string> args;
    Engine::args(args);
    if (args.size() < 3 || args[1].empty()) {
        MailLine(slot, "Usage: mailto <#account ID or exact name> <message>");
        return;
    }
    string body;
    str::concatArgs(args, body, 2);
    if (body.empty() || body.size() > 480) {
        MailLine(slot, "Mail must contain between 1 and 480 bytes.");
        return;
    }
    int recipient = 0;
    if (args[1][0] == '#') {
        recipient = MailId(args[1].c_str() + 1);
    } else if (!db.mailRecipient(args[1], recipient)) {
        MailLine(slot, "Mailbox unavailable.");
        return;
    }
    if (recipient <= 0 || !db.userExistsById(recipient)) {
        MailLine(slot, "Unknown or ambiguous recipient. Use the exact name or #account ID.");
        return;
    }
    for (int i = 0; i < level.maxclients; ++i) {
        const gclient_t &other = level.clients[i];
        if (other.pers.connected == CON_CONNECTED && other.pers.pmblock &&
            ::xmod::authenticatedAccountId(i) == recipient && ::xmod::getClientLevel(slot) <= ::xmod::getClientLevel(i)) {
            MailLine(slot, "The recipient is blocking private messages.");
            return;
        }
    }
    if (!::xmod::checkClientNospam(slot)) return;
    if (db.sendMail(sender, recipient, body))
        MailLine(slot, va("Mail sent to account #%d.", recipient));
    else MailLine(slot, "Mail could not be delivered. The inbox may be full.");
}
}

bool G_MailCommand(gentity_t *ent, const char *cmd) {
    const bool send = !Q_stricmp(cmd, "mailto"), remove = !Q_stricmp(cmd, "deletemail");
    if (!send && !remove && Q_stricmp(cmd, "checkmails")) return false;
    const int slot = ent - g_entities;
    const int account = ::xmod::authenticatedAccountId(slot);
    xmod::Database *db = xmod::g_database;
    if (!g_userMail.integer) MailLine(slot, "Offline mail is disabled.");
    else if (account <= 0) MailLine(slot, "A confirmed Xmod account is required for mail.");
    else if (!db || !db->isOpened()) MailLine(slot, "Mailbox unavailable.");
    else if (send) SendMail(slot, account, *db);
    else {
        char number[MAX_TOKEN_CHARS];
        trap_Argv(1, number, sizeof(number));
        const int id = MailId(number);
        if (remove) {
            if (trap_Argc() != 2 || !id) MailLine(slot, "Usage: deletemail <message ID>");
            else MailLine(slot, db->deleteMail(account, id) ? "Message deleted." : "No such message in your inbox.");
        } else if (trap_Argc() > 2 || (trap_Argc() == 2 && !id)) {
            MailLine(slot, "Usage: checkmails [before message ID]");
        } else {
            std::vector<xmod::MailEntry> page;
            if (!db->inbox(account, id, page)) MailLine(slot, "Mailbox unavailable.");
            else if (page.empty()) MailLine(slot, "No messages on this page.");
            else {
                for (size_t i = 0; i < page.size() && i < 5; ++i) {
                    const auto &m = page[i];
                    char date[32] = "";
                    const tm *when = localtime(&m.sent);
                    if (when) strftime(date, sizeof(date), "%Y-%m-%d %H:%M", when);
                    MailLine(slot, va("Mail %d  %s  %s^7 (#%d): %s", m.id, date, m.name.c_str(), m.sender, m.body.c_str()));
                }
                if (page.size() > 5) MailLine(slot, va("Older mail: /checkmails %d", page[4].id));
            }
        }
    }
    return true;
}
