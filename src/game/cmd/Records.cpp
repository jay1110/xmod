#include <bgame/impl.h>
#include <game/g_maprecords.h>

namespace cmd {
Records::Records() : AbstractBuiltin("records", true) {
    __usage << xvalue("!records");
    __descr << "Show the current map's kill spree, frag and revive spree records.";
}

AbstractCommand::PostAction Records::doExecute(Context& txt) {
    if (txt._args.size() != 1) return PA_USAGE;
    G_PrintMapRecords(txt._client ? txt._client->slot : -1);
    return PA_NONE;
}

DelRecords::DelRecords() : AbstractBuiltin("delrecords") {
    __usage << xvalue("!delrecords") << " <map_name|DELETEALL>";
    __descr << "Clear all three records for one map or all maps. For a cleared active map, tracking resumes next round.";
}

AbstractCommand::PostAction DelRecords::doExecute(Context& txt) {
    if (txt._args.size() != 2 || txt._args[1].empty()) return PA_USAGE;
    if (!g_mapRecords.integer) {
        txt._ebuf << "Map records are disabled.";
        return PA_ERROR;
    }
    const string& target = txt._args[1];
    bool all = target == "DELETEALL";
    if (!G_ClearMapRecords(all ? nullptr : target.c_str())) {
        txt._ebuf << "Could not clear SQLite map records.";
        return PA_ERROR;
    }
    Buffer message;
    message << "Cleared records for " << xvalue(all ? "all maps" : target) << '.';
    printCpm(txt._client, message, true);
    return PA_NONE;
}
}
