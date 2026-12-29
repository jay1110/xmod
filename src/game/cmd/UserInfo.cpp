#include <bgame/impl.h>
#include <game/client_version.h>

namespace cmd {

///////////////////////////////////////////////////////////////////////////////

UserInfo::UserInfo()
    : AbstractBuiltin( "userinfo" )
{
    __usage << xvalue( "!" + _name ) << ' ' << xvalue( "USERID" );
    __descr << "Show user details.";
}

///////////////////////////////////////////////////////////////////////////////

UserInfo::~UserInfo()
{
}

///////////////////////////////////////////////////////////////////////////////

AbstractCommand::PostAction
UserInfo::doExecute( Context& txt )
{
    if (txt._args.size() != 2)
        return PA_USAGE;

    // bail on invalid id
    User& user = lookupUSER( txt._args[1], txt );
    if (user == User::BAD)
        return PA_ERROR;

    InlineText cA;
    InlineText cB = xvalue;

    cA.flags |= ios::left;
    cA.width = 12;
    cA.suffix = ':';

    cB.prefixOutside = ' ';

    Buffer buf;
    doUser( buf, user, cA, cB );

    print( txt._client, buf );
    return PA_NONE;
}

///////////////////////////////////////////////////////////////////////////////

void
UserInfo::doUser( Buffer& buf, const User& user, InlineText& cA, InlineText& cB, int liveSlot )
{
    string err;
    const Level& lev = levelDB.fetchByKey( user.authLevel, err );

    time_t now = time( NULL );
    char ftime[32];
    strftime( ftime, sizeof(ftime), "%c", localtime( &now ));

    buf << xheader( "-USER INFORMATION" )
        << '\n' << cA( "name" ) << cB( user.namex );

    if (lev.namex.empty())
        buf << '\n' << cA( "level" ) << cB( user.authLevel );
    else
        buf << '\n' << cA( "level" ) << cB( user.authLevel ) << " (" << xvalue( lev.namex ) << ')';

    buf << '\n' << cA( "XMODGUID" ) << cB( user.guid )
        << " (USERID: " << xvalue( user.guid.length() == 40 ? user.guid.substr( 32 ) : "" ) << ')';

    // For bots, also show cl_guid (32-char format used in userinfo)
    // Bot GUID format: 00000000000000000000000000000000BOT00XXX (40 chars)
    // Bot cl_guid:     000000000000000000000000BOT00XXX (32 chars)
    if (user.guid.length() == 40 && user.guid.substr(32, 3) == "BOT") {
        // Extract the BOT identifier part (last 8 chars: BOT00XXX)
        string botId = user.guid.substr(32);  // "BOT00XXX"
        string clguid = string(24, '0') + botId;  // "000000000000000000000000BOT00XXX"
        buf << '\n' << cA( "cl_guid" ) << cB( clguid );
    }

    buf << '\n' << cA( "IP"          ) << cB( user.ip )
        << '\n' << cA( "MAC"         ) << cB( user.mac )
        << '\n' << cA( "timestamp"   ) << cB( ftime );

    // !userinfo can also refer to an offline account with no current client.
    if (liveSlot >= 0 && liveSlot < MAX_CLIENTS) {
        char userinfo[MAX_INFO_STRING] = {};
        const bool bot = (g_entities[liveSlot].r.svFlags & SVF_BOT) != 0;
        if (!bot) trap_GetUserinfo(liveSlot, userinfo, sizeof(userinfo));
        const auto version = PlayerVersion::read(userinfo, bot);
        buf << '\n' << cA( "Client" ) << cB( version.engine )
            << '\n' << cA( "Mod build" ) << cB( version.build );
    }

    buf << '\n' << cA( "greet-text"  ) << cB( user.greetingText.empty() ? "none" : user.greetingText )
        << '\n' << cA( "greet-audio" ) << cB( user.greetingAudio.empty() ? "none" : user.greetingAudio  );

    if (user.muted) {
        buf << '\n' << xheader( "-MUTE INFORMATION" );

        char ftbuf[32];
        strftime( ftbuf, sizeof(ftbuf), "%c", localtime( &user.muteTime ));
        buf << '\n' << cA( "when" ) << cB( ftbuf );

        if (user.banExpiry) {
            strftime( ftbuf, sizeof(ftbuf), "%c", localtime( &user.banExpiry ));
            buf << '\n' << cA( "expiry" ) << cB( ftbuf )
                << " (" << cB( str::toStringSecondsRemaining( user.banExpiry )) << ')';
        }
        else {
            buf << '\n' << cA( "expiry" ) << cB( "PERMANENT" );
        }

        buf << '\n' << cA( "reason" )    << cB( user.muteReason )
            << '\n' << cA( "authority" ) << cB( user.muteAuthorityx );
    }

    PrivilegeSet pseudo;
    const PrivilegeSet* granted = user.privGranted;
    const PrivilegeSet* denied  = user.privDenied;

    if (!granted)
        granted = &pseudo;
    if (!denied)
        denied = &pseudo;

    LevInfo::doPrivileges( buf, *granted, *denied, cA, cB, "private-ACL" );

    if (!user.notes.empty()) {
        const vector<string>::size_type max = user.notes.size();
        for ( vector<string>::size_type i = 0; i < max; i++ ) {
            ostringstream oss;
            oss << "note " << (i+1);
            buf << '\n' << cA( oss.str() ) << cB( user.notes[i] );
        }
    }
}

///////////////////////////////////////////////////////////////////////////////

} // namespace cmd
