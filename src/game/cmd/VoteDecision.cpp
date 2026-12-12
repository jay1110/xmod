#include <bgame/impl.h>

namespace cmd {

VoteDecision::VoteDecision(Decision action)
    : AbstractBuiltin(action == Pass ? "passvote" : "cancelvote"), decision(action) {
    __usage << xvalue("!" + _name);
    __descr << (decision == Pass ? "Pass the current public vote immediately." : "Cancel the current public vote.");
}

AbstractCommand::PostAction VoteDecision::doExecute(Context& txt) {
    if (txt._args.size() != 1) return PA_USAGE;
    voteInfo_t& vote = level.voteInfo;
    if (!vote.voteTime || !vote.vote_fn) {
        txt._ebuf << "There is no vote in progress.";
        return PA_ERROR;
    }
    if (decision == Pass && vote.vote_fn == G_Surrender_v && !G_SurrenderElectorate()) {
        txt._ebuf << "No eligible team members remain.";
        return PA_ERROR;
    }

    G_LogPrintf("Vote %s by %s: %s\n", decision == Pass ? "passed" : "cancelled",
                txt._client ? getPlayerNamex(txt._client->slot).c_str() : "console", vote.voteString);
    if (decision == Pass)
        vote.vote_fn(NULL, 0, NULL, NULL, qfalse);
    vote.voteTime = 0;
    trap_SetConfigstring(CS_VOTE_TIME, "");

    Buffer buf;
    buf << _name << ": " << xcvalue << (decision == Pass ? "The current vote has passed." : "The current vote has been canceled.");
    printCpm(txt._client, buf, true);
    return PA_NONE;
}

} // namespace cmd
