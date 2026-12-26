#include <bgame/impl.h>

namespace cmd {

///////////////////////////////////////////////////////////////////////////////

Swap::Swap(bool restart)
    : AbstractBuiltin(restart ? "swap_restart" : "swap"), _restart(restart)
{
    __usage << xvalue( "!" + _name );
    if (_restart) __descr << "Restart the match after swapping teams. ";
    __descr << "Put all Axis on Allies, and all Allies on Axis. Spectators stay Spectator.";
}

///////////////////////////////////////////////////////////////////////////////

Swap::~Swap()
{
}

///////////////////////////////////////////////////////////////////////////////

AbstractCommand::PostAction
Swap::doExecute( Context& txt )
{
    if (txt._args.size() > 1)
        return PA_USAGE;

    // An immediate warmup swap already announces itself to all players.
    if (_restart || (cvars::gameState.ivalue != GS_INITIALIZE && cvars::gameState.ivalue != GS_WARMUP))
        replyChat( txt, "Team swap and map restart queued." );
    Svcmd_SwapTeams_f(_restart);
    return PA_NONE;
}

///////////////////////////////////////////////////////////////////////////////

} // namespace cmd
