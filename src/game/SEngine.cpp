#include <bgame/impl.h>

namespace {
struct PendingDrop {
    string reason;
    unsigned token = 0;
    int duration = 0;
    int started = 0;
    int nextNotice = 0;
};
PendingDrop pendingDrops[MAX_CLIENTS];
unsigned nextDropToken = 0;
}

bool SEngine::clientDropPending(int slot) {
    return slot >= 0 && slot < MAX_CLIENTS && pendingDrops[slot].token != 0;
}

void SEngine::clearClientDrop(int slot) {
    if (slot >= 0 && slot < MAX_CLIENTS) pendingDrops[slot] = PendingDrop();
}

void SEngine::queueClientDrop(int slot, const string& reason, int duration) {
    if (slot < 0 || slot >= MAX_CLIENTS) return;
    if (clientDropPending(slot)) return;
    PendingDrop& drop = pendingDrops[slot];
    drop.reason = reason;
    drop.duration = duration;
    if (++nextDropToken == 0) ++nextDropToken;
    drop.token = nextDropToken;
    drop.started = level.time;
}

void SEngine::acknowledgeClientDrop(int slot, const char* token) {
    if (!clientDropPending(slot)) return;
    // Exact comparison rejects malformed and stale acknowledgements.
    if (!strcmp(token, va("%u", pendingDrops[slot].token))) {
        // Finish before the following client disconnect command can clear the
        // queue, preserving the engine's temporary-ban duration as well.
        const string reason = pendingDrops[slot].reason;
        const int duration = pendingDrops[slot].duration;
        clearClientDrop(slot);
        Engine::ptr(G_DROP_CLIENT, slot, reason.c_str(), duration);
    }
}

void SEngine::processClientDrops() {
    for (int slot = 0; slot < level.maxclients; ++slot) {
        if (!clientDropPending(slot)) continue;
        PendingDrop& drop = pendingDrops[slot];
        if (level.time - drop.started >= 30000) {
            const string reason = drop.reason;
            const int duration = drop.duration;
            clearClientDrop(slot);
            Engine::ptr(G_DROP_CLIENT, slot, reason.c_str(), duration);
            continue;
        }
        if (level.clients[slot].pers.connected != CON_CONNECTED || level.time < drop.nextNotice) continue;
        string notice = drop.reason.substr(0, 850);
        for (char& ch : notice) {
            if (ch == '"') ch = '\'';
            if (ch == '\r' || ch == '\n') ch = ' ';
        }
        trap_SendServerCommand(slot, va("xmod_drop %u \"%s\"", drop.token, notice.c_str()));
        drop.nextNotice = level.time + 1000;
    }
}

///////////////////////////////////////////////////////////////////////////////

void
SEngine::dropClient( int slot, const text::Buffer& msg, const string& action, int duration )
{
    string text;
    str::toDropMessage( text, false, msg, action );
    dropClientWithReason( slot, text, duration );
}

void
SEngine::dropClientWithReason( int slot, const string& text, int duration )
{
    if (slot >= 0 && slot < level.maxclients &&
        !(g_entities[slot].r.svFlags & SVF_BOT) &&
        level.clients[slot].pers.connected != CON_DISCONNECTED) {
        queueClientDrop(slot, text, duration);
        return;
    }
    Engine::ptr( G_DROP_CLIENT, slot, text.c_str(), duration );
}
