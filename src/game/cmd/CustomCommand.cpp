#include <bgame/impl.h>

namespace cmd {

///////////////////////////////////////////////////////////////////////////////

CustomCommand::CustomCommand( const string& name, const string& exec, const string& desc, const set<int>& levels )
    : AbstractCommand( Privilege::TYPE_CUSTOM, name.c_str(), false )
    , _exec   ( exec )
    , _levels ( levels )
{
    __usage << xvalue( "!" + _name ) << " [arguments]";
    __descr << desc;
}

///////////////////////////////////////////////////////////////////////////////

CustomCommand::~CustomCommand()
{
}

///////////////////////////////////////////////////////////////////////////////

bool
CustomCommand::hasPermission( const Context& txt )
{
    // Check if user's auth level is in the allowed levels set
    return _levels.find( txt._user.authLevel ) != _levels.end();
}

///////////////////////////////////////////////////////////////////////////////

// Only act on a single, trusted commands.db assignment. Never infer a cvar
// name from a player's arguments, or echo arbitrary values from commands.db.
AbstractCommand::PostAction
CustomCommand::handleSetting( Context& txt, string& notice )
{
    istringstream input( _exec );
    string key, arg, extra;
    if (!(input >> key))
        return _PA_UNDEFINED;

    // Bot batches get one private acknowledgement. Other macros may already
    // print their own message, so leave their dispatch untouched.
    if (!Q_stricmp( key.c_str(), "bot" )) {
        string part;
        while (getline( input, part, ';' ) && !input.eof()) {
            if (!(input >> key) || Q_stricmp( key.c_str(), "bot" ))
                return _PA_UNDEFINED;
        }
        notice = "Bot command queued.";
        return _PA_UNDEFINED;
    }
    if (_exec.find( ';' ) != string::npos)
        return _PA_UNDEFINED;

    str::toLower( key );
    if (key == "exec" || key == "makesc" || key == "removeshoutcaster" ||
        key == "map" || key == "devmap") {
        notice = "Command queued.";
        return _PA_UNDEFINED;
    }
    if (key == "set") {
        if (!(input >> key))
            return _PA_UNDEFINED;
        str::toLower( key );
    }
    if (!(input >> arg) || (input >> extra))
        return _PA_UNDEFINED;
    if (arg.size() >= 2 && arg.front() == '"' && arg.back() == '"')
        arg = arg.substr( 1, arg.size() - 2 );

    // Legacy aliases may be handled by external scripts. Forward them without
    // reporting a successful Xmod setting change.
    if (key == "n_dynamitetimer" || key == "g_debugbullets" || key == "setnextmap" || key == "randomnextmap") {
        notice = key == "n_dynamitetimer"
            ? "Unsupported n_dynamiteTimer. Xmod uses g_dynamiteTime in seconds."
            : "No built-in Xmod support for " + key + ".";
        return _PA_UNDEFINED;
    }

    const bool parameter = arg == "[1]";
    const bool query = parameter && txt._args.size() == 1;
    const bool weapons = key == "g_weaponscriptsdir";
    if (parameter && (weapons || key == "timelimit" || key == "g_speed" || key == "g_gravity")) {
        char current[MAX_CVAR_VALUE_STRING];
        trap_Cvar_VariableStringBuffer( key.c_str(), current, sizeof(current) );
        if (query) {
            replyChat( txt, weapons && !*current ? "weapons (default)" : current );
            return PA_NONE;
        }

        // Tracked settings already announce changes to everyone. The script
        // directory is latched and must go through the normal console queue.
        if (weapons)
            notice = "Weapon script change queued for the next map.";
        else if (txt._args[1] == current)
            notice = "Current value: " + string( current ) + ".";
        return _PA_UNDEFINED;
    }

    // Only the following non-latched numeric settings can be applied and
    // checked immediately. No argument reads the live state, even in one frame.
    const bool toggle = key == "g_noreload" || key == "g_nocharge" || key == "g_instantspawn";
    const bool headshot = key == "g_headshot";
    const bool medics = key == "g_medics";
    if (!toggle && !headshot && !medics)
        return _PA_UNDEFINED;

    int requested = 0;
    if (!query) {
        if (parameter)
            arg = txt._args[1];

        istringstream number( arg );
        const bool valid = (number >> requested) && number.eof() && requested >= 0 &&
            arg.find_first_not_of( "0123456789" ) == string::npos &&
            (medics || (arg.size() == 1 && requested <= (headshot ? 3 : 1)));
        if (!parameter && !valid)
            return _PA_UNDEFINED;

        if (!valid || (parameter && txt._args.size() != 2)) {
            txt._ebuf << (medics ? "Expected a numeric medic mask." :
                          headshot ? "Expected a mask from 0 to 3." : "Expected 0 or 1.");
            return PA_ERROR;
        }
        trap_Cvar_Set( key.c_str(), arg.c_str() );
    }

    const int value = trap_Cvar_VariableIntegerValue( key.c_str() );
    if (!query && value != requested) {
        txt._ebuf << "The server did not apply this setting.";
        return PA_ERROR;
    }
    if (medics)
        replyChat( txt, va( "Own medpack pickup %s (mask %d).", (value & MEDIC_NOSELFMEDPACK) ? "disabled" : "enabled", value ) );
    else if (headshot)
        replyChat( txt, value ? va( "enabled (mask %d).", value ) : "disabled." );
    else
        replyChat( txt, value ? "enabled." : "disabled." );
    return PA_NONE;
}

///////////////////////////////////////////////////////////////////////////////

AbstractCommand::PostAction
CustomCommand::doExecute( Context& txt )
{
    string notice;
    const PostAction result = handleSetting( txt, notice );
    if (result != _PA_UNDEFINED)
        return result;

    // Substitute variables in the exec string
    string cmdStr = substituteVariables( _exec, txt );
    
    if ( cmdStr.empty() ) {
        return PA_NONE;
    }
    
    // Split the command string by semicolons and process each part
    // This allows mixing server console commands with admin ! commands
    size_t start = 0;
    
    while ( start < cmdStr.length() ) {
        // Find next semicolon or end of string
        size_t pos = cmdStr.find( ';', start );
        if ( pos == string::npos ) {
            pos = cmdStr.length();
        }
        
        // Extract this command segment
        string segment = cmdStr.substr( start, pos - start );
        
        // Trim leading/trailing whitespace
        size_t first = segment.find_first_not_of( " \t\r\n" );
        if ( first != string::npos ) {
            size_t last = segment.find_last_not_of( " \t\r\n" );
            segment = segment.substr( first, last - first + 1 );
        }
        else {
            segment.clear();
        }
        
        if ( !segment.empty() ) {
            // Check if this is an admin command (starts with !)
            if ( segment[0] == '!' ) {
                // Process as an admin command through cmd::process
                // Pass the command as the actor's command (simulates them typing it)
                process( txt._client, false, &segment );
            }
            else {
                // Send to server console
                segment += '\n';
                trap_SendConsoleCommand( EXEC_APPEND, segment.c_str() );
            }
        }
        
        // Move past the semicolon (or end of string)
        start = pos + 1;
    }

    if (!notice.empty())
        replyChat( txt, notice );
    
    return PA_NONE;
}

///////////////////////////////////////////////////////////////////////////////

string
CustomCommand::substituteVariables( const string& str, Context& txt )
{
    string result = str;
    
    // [n] - Executing player's name (colored)
    if ( txt._client ) {
        string namex = txt._client->gclient.pers.netname;
        size_t pos = 0;
        while ( (pos = result.find( "[n]", pos )) != string::npos ) {
            result.replace( pos, 3, namex );
            pos += namex.length();
        }
    }
    else {
        // Replace [n] with "Server" for console commands
        size_t pos = 0;
        while ( (pos = result.find( "[n]", pos )) != string::npos ) {
            result.replace( pos, 3, "Server" );
            pos += 6;
        }
    }
    
    // [d] - Target player (from first argument if it's a player reference)
    if ( txt._args.size() > 1 ) {
        Client* target = NULL;
        Buffer dummy;
        if ( !matchClient( txt._args[1], target, dummy ) && target ) {
            string targetName = target->gclient.pers.netname;
            size_t pos = 0;
            while ( (pos = result.find( "[d]", pos )) != string::npos ) {
                result.replace( pos, 3, targetName );
                pos += targetName.length();
            }
        }
    }
    // If no valid target, replace [d] with empty string
    {
        size_t pos = 0;
        while ( (pos = result.find( "[d]", pos )) != string::npos ) {
            result.erase( pos, 3 );
            // Don't increment pos - next search starts at same position after string shrinks
        }
    }
    
    // [1], [2], [3] etc. - Command arguments
    for ( size_t i = 1; i < txt._args.size() && i <= 9; i++ ) {
        char placeholder[4];
        snprintf( placeholder, sizeof(placeholder), "[%d]", static_cast<int>(i) );
        size_t pos = 0;
        while ( (pos = result.find( placeholder, pos )) != string::npos ) {
            result.replace( pos, 3, txt._args[i] );
            pos += txt._args[i].length();
        }
    }
    
    // Remove any remaining unused argument placeholders
    for ( int i = 1; i <= 9; i++ ) {
        char placeholder[4];
        snprintf( placeholder, sizeof(placeholder), "[%d]", i );
        size_t pos = 0;
        while ( (pos = result.find( placeholder, pos )) != string::npos ) {
            result.erase( pos, 3 );
            // Don't increment pos - next search starts at same position after string shrinks
        }
    }
    
    return result;
}

///////////////////////////////////////////////////////////////////////////////

} // namespace cmd
