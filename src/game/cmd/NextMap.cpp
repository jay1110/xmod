#include <bgame/impl.h>

namespace cmd {

///////////////////////////////////////////////////////////////////////////////

NextMap::NextMap()
    : AbstractBuiltin( "nextmap" )
{
    __usage << xvalue( "!" + _name );
    __descr << "Ends the current map and advances to the next map.";
}

///////////////////////////////////////////////////////////////////////////////

NextMap::~NextMap()
{
}

///////////////////////////////////////////////////////////////////////////////

AbstractCommand::PostAction
NextMap::doExecute( Context& txt )
{
    if (txt._args.size() > 1)
        return PA_USAGE;

    replyChat( txt, "Advancing to the next map." );
    switch ((gamestate_t)cvars::gameState.ivalue) {
        case GS_WARMUP_COUNTDOWN:
        case GS_WARMUP:
        case GS_INTERMISSION:
            ExitLevel();
            break;

        default:
            if (g_gametype.integer == GT_WOLF_TDM) {
                G_EndTDMRound("!nextmap.");
                break;
            }
            G_Script_ScriptEvent( level.gameManager, "trigger", "timelimit_hit" );
            LogExit( "!nextmap." );
            break;
    }

    return PA_NONE;
}

///////////////////////////////////////////////////////////////////////////////

} // namespace cmd
