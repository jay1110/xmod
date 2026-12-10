#include <bgame/impl.h>

namespace cmd {

Warn::Warn() : AbstractBuiltin("warn") {
    __usage << xvalue("!" + _name) << ' ' << xvalue("PLAYER") << ' ' << xvalue("REASON");
    __descr << "Warn one player and send the reason privately.";
}

AbstractCommand::PostAction Warn::doExecute(Context& txt) {
    if (txt._args.size() < 3) return PA_USAGE;
    Client* target;
    if (lookupPLAYER(txt._args[1], txt, target) || isHigherLevelError(*target, txt))
        return PA_ERROR;
    string reason;
    str::concatArgs(txt._args, reason, 2);
    if (reason.empty()) return PA_USAGE;

    Buffer msg;
    msg << "Warning from " << xvalue(txt._client ? getPlayerNamex(txt._client->slot) : "console") << ": " << xvalue(reason);
    printPm(target, msg, true);
    msg.reset();
    msg << _name << ": " << xvalue(getPlayerNamex(target->slot)) << " was warned.";
    printCpm(txt._client, msg, true);
    return PA_NONE;
}

} // namespace cmd
