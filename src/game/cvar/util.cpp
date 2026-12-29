#include <bgame/impl.h>

namespace cvar {

///////////////////////////////////////////////////////////////////////////////

void
cb_g_kickTime( Cvar& )
{
    static const string varName = "$TIME";

    string s = objects::g_kickMessage.svalue;
    const string::size_type fpos = s.find( varName );

    cache::kickTime = str::toSeconds( objects::g_kickTime.svalue );
    cache::kickDuration = str::toStringSecondsRemaining( cache::kickTime, true );

    if (fpos != string::npos)
        s.replace( fpos, varName.length(), cache::kickDuration );
    cache::kickMessage = s;

    // also set this cvar for ET engine generated messages when reconnecting after kick
    objects::sv_tempBanMessage.set( cache::kickMessage );
}

///////////////////////////////////////////////////////////////////////////////

} // namespace cvar
