#include <bgame/impl.h>
#include <game/xmod_globals.h>
#include <climits>
#include <cstdlib>

namespace cmd {

///////////////////////////////////////////////////////////////////////////////

Unban::Unban()
    : AbstractBuiltin( "unban" )
{
    __usage << xvalue( "!" + _name ) << ' ' << xvalue( "USERID" );
    __descr << "Unban a specific player.";
}

///////////////////////////////////////////////////////////////////////////////

Unban::~Unban()
{
}

///////////////////////////////////////////////////////////////////////////////

AbstractCommand::PostAction
Unban::doExecute( Context& txt )
{
    if (txt._args.size() != 2)
        return PA_USAGE;

    const string& id = txt._args[1];
    
    if (::xmod::g_database && ::xmod::g_database->isOpened()) {
        // First try as numeric ban ID (this is what !banlist shows)
        // A GUID may start with decimal digits. Match the entire ban ID.
        const bool numericId = !id.empty() && id.size() < 32 &&
                               id.find_first_not_of("0123456789") == string::npos;
        const long long banId = numericId ? std::strtoll(id.c_str(), nullptr, 10) : 0;
        if (banId > 0 && banId <= INT_MAX && ::xmod::g_database->unbanById(static_cast<int>(banId))) {
            Buffer buf;
            buf << _name << ": Ban ID " << xvalue( id ) << " removed.";
            printCpm( txt._client, buf, true );
            return PA_NONE;
        }
        
        // Then try to unban by GUID (for advanced users)
        if (::xmod::g_database->unbanUser(id)) {
            Buffer buf;
            buf << _name << ": User with GUID " << xvalue( id ) << " unbanned.";
            printCpm( txt._client, buf, true );
            return PA_NONE;
        }
    }
    
    txt._ebuf << "Ban not found. Use !banlist to see valid ban IDs.";
    return PA_ERROR;
}

///////////////////////////////////////////////////////////////////////////////

} // namespace cmd
