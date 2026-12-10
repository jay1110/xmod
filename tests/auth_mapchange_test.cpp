#include <bgame/impl.h>
#include <game/xmod_globals.h>
#include <game/xm_main_ext.h>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>

// Exercise the production command handler, session, UserManager and SQLite.
// Only the engine boundary is mocked; no map assets or running ET server needed.
static std::string guidArg, hwidArg;
static int drops;
static std::string userinfo = "\\ip\\127.0.0.1:27960\\name\\^2Admin\\cl_mac\\AA:BB:CC:DD:EE:FF";
static std::map<std::string, std::string> engineCvars;
static std::map<int, std::string> configstrings;

static void check(bool condition, const char *message)
{
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

static intptr_t QDECL syscallStub(intptr_t command, ...)
{
    va_list args;
    va_start(args, command);
    intptr_t result = 0;
    switch (command) {
    case G_ARGV: {
        int index = static_cast<int>(va_arg(args, intptr_t));
        char *buffer = reinterpret_cast<char *>(va_arg(args, intptr_t));
        int size = static_cast<int>(va_arg(args, intptr_t));
        Q_strncpyz(buffer, index == 1 ? guidArg.c_str() : hwidArg.c_str(), size);
        break;
    }
    case G_GET_USERINFO: {
        (void)va_arg(args, intptr_t);
        char *buffer = reinterpret_cast<char *>(va_arg(args, intptr_t));
        int size = static_cast<int>(va_arg(args, intptr_t));
        Q_strncpyz(buffer, userinfo.c_str(), size);
        break;
    }
    case G_GET_SERVERINFO: {
        char *buffer = reinterpret_cast<char *>(va_arg(args, intptr_t));
        int size = static_cast<int>(va_arg(args, intptr_t));
        Q_strncpyz(buffer, "\\mapname\\auth_test", size);
        break;
    }
    case G_SET_USERINFO:
        (void)va_arg(args, intptr_t);
        userinfo = reinterpret_cast<const char *>(va_arg(args, intptr_t));
        break;
    case G_CVAR_SET: {
        const char *name = reinterpret_cast<const char *>(va_arg(args, intptr_t));
        const char *value = reinterpret_cast<const char *>(va_arg(args, intptr_t));
        engineCvars[name] = value;
        break;
    }
    case G_CVAR_REGISTER: {
        (void)va_arg(args, intptr_t);
        const char *name = reinterpret_cast<const char *>(va_arg(args, intptr_t));
        const char *value = reinterpret_cast<const char *>(va_arg(args, intptr_t));
        int flags = static_cast<int>(va_arg(args, intptr_t));
        const std::string sessionName(name);
        check(sessionName.find("sessionauth") == 0 || sessionName.find("sessionxparrival") == 0,
              "fixture only registers identity and XP arrival session cvars");
        check((flags & (CVAR_ROM | CVAR_TEMP)) == (CVAR_ROM | CVAR_TEMP) &&
              !(flags & (CVAR_ARCHIVE | CVAR_USERINFO | CVAR_SERVERINFO)),
              "session identity and arrival time stay private to the engine");
        engineCvars.emplace(name, value);
        break;
    }
    case G_CVAR_VARIABLE_STRING_BUFFER: {
        const char *name = reinterpret_cast<const char *>(va_arg(args, intptr_t));
        char *buffer = reinterpret_cast<char *>(va_arg(args, intptr_t));
        int size = static_cast<int>(va_arg(args, intptr_t));
        Q_strncpyz(buffer, engineCvars[name].c_str(), size);
        break;
    }
    case G_CVAR_VARIABLE_INTEGER_VALUE: {
        const char *name = reinterpret_cast<const char *>(va_arg(args, intptr_t));
        result = std::atoi(engineCvars[name].c_str());
        break;
    }
    case G_GET_CONFIGSTRING: {
        int index = static_cast<int>(va_arg(args, intptr_t));
        char *buffer = reinterpret_cast<char *>(va_arg(args, intptr_t));
        int size = static_cast<int>(va_arg(args, intptr_t));
        Q_strncpyz(buffer, configstrings[index].c_str(), size);
        break;
    }
    case G_SET_CONFIGSTRING: {
        int index = static_cast<int>(va_arg(args, intptr_t));
        configstrings[index] = reinterpret_cast<const char *>(va_arg(args, intptr_t));
        break;
    }
    case G_MILLISECONDS:
        result = 10000;
        break;
    case G_DROP_CLIENT:
        ++drops;
        break;
    case G_SEND_SERVER_COMMAND:
    case G_LINKENTITY:
    case G_UNLINKENTITY:
    case G_PRINT:
        break;
    default:
        std::fprintf(stderr, "Unexpected engine call: %lld\n", (long long)command);
        std::exit(2);
    }
    va_end(args);
    return result;
}

static void testMapTransitions(xmod::Database& database)
{
    const std::string accountGuid(40, 'a');
    const std::string accountHwid(40, 'c');
    const std::string originalUserinfo = userinfo;
    check(database.addUser(accountGuid, accountHwid, "Admin"), "seed map-transition account");
    xmod::UserData data;
    check(database.getUserData(accountGuid, data), "read map-transition account");
    const int accountId = data.id;
    check(database.setLevel(accountId, 5), "seed map-transition level");
    const int initialDrops = drops;

    std::unique_ptr<xmod::Session> session;
    auto coldMap = [&]() {
        // A new qagame DLL loses all C++ objects; the engine retains its cvars.
        connectedUsers[0] = &User::BAD;
        while (!userManager.getMapGUID().empty()) {
            std::string error;
            const std::string guid = userManager.getMapGUID().begin()->first;
            userManager.remove(userManager.fetchByKey(guid, error));
        }
        g_clientObjects[0].reset();
        std::memset(&g_entities[0], 0, sizeof(g_entities[0]));
        g_entities[0].client = &g_clients[0];
        session.reset(new xmod::Session(&database));
        xmod::g_sessions[0] = session.get();
        level.clients = g_clients;
        level.maxclients = 1;
        level.numConnectedClients = 1;
        level.sortedClients[0] = 0;
        level.time = level.startTime = 10000;
        g_gametype.integer = GT_WOLF;
        g_xpSave.integer = 0;
        g_filterBan.integer = 1;
        // Match the complete engine session format instead of leaving sscanf
        // fields uninitialized. No map or model assets are needed for Connect.
        engineCvars["session0"] = "3 0 1 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0";
        userinfo = originalUserinfo;
    };
    auto connect = [&](bool firstTime) {
        std::string rejection;
        if (ClientConnect(rejection, 0, firstTime ? qtrue : qfalse, qfalse)) {
            std::fprintf(stderr, "ClientConnect rejected fixture: %s\n", rejection.c_str());
            check(false, "real ClientConnect accepts map-transition fixture");
        }
    };
    auto authenticate = [&]() {
        guidArg = accountGuid;
        hwidArg = accountHwid;
        check(xmod::OnClientCommand(0, "authenticate") == qtrue, "authenticate map-transition account");
        check(session->isAuthenticated() && g_clientObjects[0].authenticated,
              "map-transition account authenticated in both stores");
    };
    auto restored = [&](int expectedLevel) {
        check(session->isAuthenticated() && g_clientObjects[0].authenticated,
              "map-change restores authentication without a client response");
        check(connectedUsers[0] != &User::BAD && connectedUsers[0]->guid == accountGuid,
              "map-change binds the confirmed account, not a pending user");
        check(connectedUsers[0]->authLevel == expectedLevel && xmod::getClientLevel(0) == expectedLevel,
              "map-change uses the current SQLite level");
        check(connectedUsers[0]->hasPrivilege(priv::base::adminChat) == (expectedLevel == 5),
              "map-change restores current admin privileges");
        cmd::AbstractCommand::Context actor(&g_clientObjects[0]);
        check(cmd::registry["setlevel"]->hasPermission(actor) == (expectedLevel == 5),
              "real admin command permission follows the restored SQLite level");
        check(database.getUserData(accountGuid, data) && data.level == expectedLevel,
              "map-change never overwrites the stored account level");
    };
    auto pending = [&]() {
        check(!session->isAuthenticated() && !g_clientObjects[0].authenticated,
              "untrusted reconnect remains pending authentication");
        check(xmod::getClientLevel(0) == 0,
              "untrusted reconnect cannot inherit another player's admin level");
        cmd::AbstractCommand::Context actor(&g_clientObjects[0]);
        check(!cmd::registry["setlevel"]->hasPermission(actor),
              "untrusted reconnect cannot use the admin command");
    };

    coldMap();
    g_xpSave.integer = 1;
    float savedXP[SK_NUM_SKILLS] = {23.5f};
    check(database.setXpSkills(accountId, User::encodeXpSkills(savedXP, accountGuid)),
          "seed account XP before the first GUID check");
    connect(true);
    const time_t arrival = g_clientObjects[0].xpConnectedAt;
    check(arrival > 0, "fresh connection records its arrival time");
    coldMap();
    g_xpSave.integer = 1;
    engineCvars["sessionstats0"] = "0 0 0 0 0 0 0 0 0 0 0 0 0 0";
    connect(false);
    check(g_clientObjects[0].xpConnectedAt == arrival && !g_clientObjects[0].xpSessionLoaded,
          "restart before authentication retains arrival time and ignores placeholder XP");
    authenticate();
    check(g_clients[0].sess.skillpoints[0] == 23.5f,
          "first authenticated GUID restores fractional XP after a warmup restart");
    check(!engineCvars["sessionauth0"].empty(), "successful auth saves engine-owned map-transition identity");
    const std::string validSnapshot = engineCvars["sessionauth0"];
    for (int map = 0; map < 12; ++map) {
        // Change rights between maps; a snapshot must contain identity, not a
        // cached level that could undo an administrator's promotion/demotion.
        const int expectedLevel = map % 2 ? 0 : 5;
        check(database.setLevel(accountId, expectedLevel), "change database level between maps");
        coldMap();
        connect(false);
        restored(expectedLevel);
        g_clients[0].pers.connected = map % 2 ? CON_CONNECTING : CON_CONNECTED;
        G_WriteSessionData(qfalse);
        check(!engineCvars["sessionauth0"].empty(), "each nextmap retains an authenticated identity");
    }
    check(drops == initialDrops, "repeated map changes never drop the authenticated player");
    check(database.setLevel(accountId, 5), "restore admin fixture level");

    check(database.setMuteData(accountId, true, 10, time(nullptr) + 3600, "test", "console"),
          "seed mute before map transition");
    coldMap();
    connect(false);
    check(session->isMuted() && connectedUsers[0]->muted, "SQLite mute restored on map change");
    g_clients[0].pers.connected = CON_CONNECTED;
    G_WriteSessionData(qfalse);
    const std::string mutedLegacySession = engineCvars["session0"];
    check(database.setMuteData(accountId, false, 0, 0, "", ""), "unmute in SQLite between maps");
    coldMap();
    engineCvars["session0"] = mutedLegacySession;
    connect(false);
    check(!session->isMuted() && !connectedUsers[0]->muted,
          "legacy session mute cannot overwrite current SQLite unmute");

    const_cast<int&>(cvars::bg_misc.ivalue) |= MISC_ADMINSONLY;
    coldMap();
    connect(true);
    pending();
    authenticate();
    restored(5);
    coldMap();
    connect(false);
    restored(5);
    check(database.setLevel(accountId, 0), "demote account on admins-only server");
    coldMap();
    std::string adminsOnlyRejection;
    check(ClientConnect(adminsOnlyRejection, 0, qfalse, qfalse),
          "admins-only server rejects restored nonadmin after SQLite demotion");
    coldMap();
    connect(true);
    pending();
    const int dropsBeforeNonadmin = drops;
    guidArg = accountGuid;
    hwidArg = accountHwid;
    xmod::OnClientCommand(0, "authenticate");
    check(drops == dropsBeforeNonadmin + 1, "admins-only server rejects freshly authenticated nonadmin");
    pending();
    check(engineCvars["sessionauth0"].empty(), "rejected nonadmin leaves no saved identity");
    const_cast<int&>(cvars::bg_misc.ivalue) &= ~MISC_ADMINSONLY;
    check(database.setLevel(accountId, 5), "restore admin after admins-only checks");

    // An engine-issued firstTime reconnect invalidates even a valid stale slot.
    coldMap();
    engineCvars["sessionauth0"] = validSnapshot;
    std::string error;
    userManager.fetchByKey(accountGuid, error, true).authLevel = 5;
    userinfo += "\\cl_guid\\" + accountGuid;
    connect(true);
    pending();
    check(engineCvars["sessionauth0"].empty(), "fresh connection clears the old slot snapshot");

    for (const std::string& snapshot : {std::string(), std::string("broken"),
                                      validSnapshot.substr(0, validSnapshot.size() / 2),
                                      std::string(1100, 'x')}) {
        coldMap();
        engineCvars["sessionauth0"] = snapshot;
        connect(false);
        pending();
        // The existing request/response flow must still recover a missing or
        // invalid snapshot, both before and after the client reaches connected.
        g_clients[0].pers.connected = snapshot.empty() ? CON_CONNECTING : CON_CONNECTED;
        authenticate();
        restored(5);
    }

    coldMap();
    engineCvars["sessionauth0"] = validSnapshot;
    userinfo = "\\ip\\192.0.2.10:27960\\name\\Other\\cl_mac\\AA:BB:CC:DD:EE:FF";
    connect(false);
    pending();
    check(engineCvars["sessionauth0"].empty(), "IP change clears the previous connection's identity");

    coldMap();
    engineCvars["sessionauth0"] = validSnapshot;
    xmod::clearClientAuthentication(0);
    check(engineCvars["sessionauth0"].empty(), "disconnect clears the engine-owned snapshot");
    connect(false);
    pending();
    xmod::saveClientAuthentication(0);
    check(engineCvars["sessionauth0"].empty(), "pending identities cannot be saved for a map change");

    coldMap();
    engineCvars["sessionauth0"] = validSnapshot;
    check(database.banUser(accountGuid, accountHwid, "", "Admin", "console", "test", 0),
          "ban authenticated account between maps");
    std::string rejection;
    check(ClientConnect(rejection, 0, qfalse, qfalse), "map-change checks current SQLite bans");
    pending();

    // The DB-closed path is checked separately by the original handler tests;
    // here verify that a saved identity cannot bypass the same failure on map load.
    coldMap();
    engineCvars["sessionauth0"] = validSnapshot;
    xmod::Database unavailable;
    xmod::Database* savedDatabase = xmod::g_database;
    xmod::g_database = &unavailable;
    session.reset(new xmod::Session(&unavailable));
    xmod::g_sessions[0] = session.get();
    check(ClientConnect(rejection, 0, qfalse, qfalse), "unavailable SQLite cannot restore an authenticated slot");
    pending();
    xmod::g_database = savedDatabase;
    xmod::g_sessions[0] = nullptr;
    userinfo = originalUserinfo;
    std::puts("PASS: real ClientConnect, repeated DLL reloads, current SQLite rights, stale slots, invalid snapshots, IP changes, bans and DB failure");
}

int main()
{
    Engine::ptr = syscallStub;
    level.clients = g_clients;
    level.numConnectedClients = 1;
    level.sortedClients[0] = 0;
    g_entities[0].client = &g_clients[0];
    Q_strncpyz(g_clients[0].pers.netname, "^2Admin", sizeof(g_clients[0].pers.netname));
    g_xpSave.integer = 0;

    xmod::Database database;
    check(database.open(":memory:"), "open isolated SQLite database");
    xmod::g_database = &database;
    xmod::Session session(&database);
    xmod::g_sessions[0] = &session;
    std::string err;
    Level& admin = levelDB.fetchByKey(5, err, true);
    admin.privGranted.insert(priv::base::adminChat);
    check(cmd::registry["setlevel"] != nullptr, "production setlevel command is registered");
    admin.privGranted.insert(cmd::registry["setlevel"]->_privilege);
    hwidArg = std::string(40, 'b');

    // Repeat fresh-map authentication in both connection states. Distinct GUIDs
    // ensure no previously authenticated User cache can conceal the regression.
    for (int pass = 0; pass < 8; ++pass) {
        guidArg = std::string(40, char('1' + pass));
        check(database.addUser(guidArg, hwidArg, "Admin"), "seed account");
        xmod::UserData data;
        check(database.getUserData(guidArg, data), "read account");
        check(database.setLevel(data.id, 5), "seed admin level");
        check(database.setMuteData(data.id, true, 10, time(nullptr) + 3600, "test", "console"), "seed mute");
        User& pending = userManager.fetchByKey("PENDING00" + std::string(31, '0'), err, true);
        pending.authLevel = 0;
        pending.fakeguid = true;
        connectedUsers[0] = &pending;
        g_clientObjects[0].authenticated = false;
        g_clientObjects[0].authGuid.clear();
        g_clients[0].pers.connected = pass % 2 ? CON_CONNECTED : CON_CONNECTING;
        session.init(0, "127.0.0.1");
        check(xmod::OnClientCommand(0, "authenticate") == qtrue, "handle authenticate");
        check(drops == 0, "successful auth must not drop client");
        check(session.isAuthenticated() && g_clientObjects[0].authenticated, "both auth flags");
        check(connectedUsers[0]->guid == guidArg, "bind confirmed GUID");
        check(connectedUsers[0]->authLevel == 5 && xmod::getClientLevel(0) == 5, "level immediately restored");
        check(connectedUsers[0]->hasPrivilege(priv::base::adminChat), "admin rights immediately restored");
        check(connectedUsers[0]->muted && session.isMuted(), "mute state belongs to confirmed user");
        check(pending.authLevel == 0 && pending.fakeguid, "never authenticate the pending user");
        check(database.getUserData(guidArg, data) && data.level == 5, "database level unchanged");

        // Repeated auth and the session-restoration path used by ClientBegin.
        xmod::OnClientCommand(0, "authenticate");
        connectedUsers[0] = &User::BAD;
        session.init(0, "127.0.0.1");
        session.onGuidReceived(guidArg, hwidArg);
        check(connectedUsers[0]->authLevel == 5, "session restore binds even without a pending user");
    }

    session.init(0, "127.0.0.1");
    g_clientObjects[0].authenticated = false;
    connectedUsers[0] = &User::BAD;
    guidArg = "invalid";
    xmod::OnClientCommand(0, "authenticate");
    check(!session.isAuthenticated() && !g_clientObjects[0].authenticated && drops == 0,
          "invalid GUID does not authenticate");

    guidArg = std::string(40, '8');
    level.numConnectedClients = 2;
    level.sortedClients[1] = 1;
    g_clientObjects[1].authenticated = true;
    g_clientObjects[1].authGuid = guidArg;
    xmod::OnClientCommand(0, "authenticate");
    check(drops == 1 && !session.isAuthenticated(), "duplicate GUID is rejected");
    level.numConnectedClients = 1;
    g_clientObjects[1].authenticated = false;

    g_entities[0].r.svFlags |= SVF_BOT;
    xmod::OnClientCommand(0, "authenticate");
    check(drops == 1 && !session.isAuthenticated(), "bots cannot submit authenticate commands");
    g_entities[0].r.svFlags &= ~SVF_BOT;

    check(database.banUser(guidArg, hwidArg, "", "Admin", "console", "test", 0), "seed ban");
    xmod::OnClientCommand(0, "authenticate");
    check(drops == 2 && !session.isAuthenticated() && !g_clientObjects[0].authenticated,
          "banned account never gets authenticated flags");
    check(connectedUsers[0] == &User::BAD, "ban does not change runtime identity");

    // Failed database authentication must never be announced as successful.
    session.init(0, "127.0.0.1");
    g_clientObjects[0].authenticated = false;
    connectedUsers[0] = &User::BAD;
    database.close();
    xmod::OnClientCommand(0, "authenticate");
    check(drops == 3 && !session.isAuthenticated() && !g_clientObjects[0].authenticated,
          "database failure stops authentication");
    check(connectedUsers[0] == &User::BAD, "failed auth leaves runtime identity unchanged");
    xmod::g_sessions[0] = nullptr;
    xmod::g_database = nullptr;
    std::puts("PASS: early/late authentication, repeated auth, session restore, rights, mute, invalid/duplicate GUID, bots, bans and DB failure");

    xmod::Database mapDatabase;
    check(mapDatabase.open(":memory:"), "open isolated map-transition database");
    xmod::g_database = &mapDatabase;
    testMapTransitions(mapDatabase);
    xmod::g_database = nullptr;
    return 0;
}
