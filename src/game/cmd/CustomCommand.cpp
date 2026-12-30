#include <bgame/impl.h>
#include <bgame/command_wire.h>
#include <bgame/dynamite_fuse.h>

namespace cmd {

///////////////////////////////////////////////////////////////////////////////

CustomCommand::CustomCommand( const string& name, const string& exec, const string& desc, const set<int>& levels, int category )
    : AbstractCommand( Privilege::TYPE_CUSTOM, name.c_str(), false )
    , _exec   ( exec )
    , _levels ( levels )
    , _category( category )
    , _parameterCount( 0 )
    , _usesPlayer( exec.find( "[d]" ) != string::npos )
    , _weaponSetting( weaponTemplate(exec) )
{
    // Match substituteVariables: [n] is implicit, [d] resolves argument 1,
    // and repeated or sparse placeholders consume up to the highest index.
    _parameterCount = _usesPlayer ? 1 : 0;
    for ( size_t pos = 0; pos + 2 < exec.size(); ++pos ) {
        if ( exec[pos] == '[' && exec[pos + 2] == ']' &&
             exec[pos + 1] >= '1' && exec[pos + 1] <= '9' && exec[pos + 1] - '0' > _parameterCount )
            _parameterCount = exec[pos + 1] - '0';
    }
    __usage << xvalue( "!" + _name );
    // Correct the old pack's misleading default without replacing the
    // description of an owner's own command or modifying the database.
    if (_weaponSetting == WeaponSetting::DynamiteMs &&
        !Q_stricmp(desc.c_str(), "use milliseconds, standart is 25000"))
        __descr << "1000 to 3600000 ms in whole seconds. Default 30000 ms. Empty shows the current fuse.";
    else if (_weaponSetting == WeaponSetting::Laser &&
             !Q_stricmp(desc.c_str(), "enable laser weapons with 1 on and 0 off"))
        __descr << "Laser shot trails. 1 = on, 0 = off. Empty shows current status. Damage is unchanged.";
    else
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

CustomCommand::WeaponSetting
CustomCommand::weaponTemplate( const string& exec )
{
    istringstream input(exec);
    string key, arg, extra;
    if (!(input >> key)) return WeaponSetting::Other;
    if (!Q_stricmp(key.c_str(), "set") && !(input >> key)) return WeaponSetting::Other;
    if (!(input >> arg) || (input >> extra) || (arg != "[1]" && arg != "\"[1]\""))
        return WeaponSetting::Other;

    str::toLower(key);
    if (key == "g_debugbullets" || key == "g_laser") return WeaponSetting::Laser;
    if (key == "n_dynamitetimer") return WeaponSetting::DynamiteMs;
    if (key == "g_dynamitetime") return WeaponSetting::DynamiteSeconds;
    return WeaponSetting::Other;
}

// Preview and execution use the same strict conversion. Never let a malformed
// argument fall through to the generic console queue, even from direct chat.
const char*
CustomCommand::weaponInputError( const Args& args, int& value ) const
{
    if (_weaponSetting == WeaponSetting::Other || args.size() == 1) return nullptr;
    if (args.size() != 2) return "Provide one value or omit it to check the current setting.";
    const string& arg = args[1];
    if (_weaponSetting == WeaponSetting::Laser) {
        if (arg != "0" && arg != "1") return "Expected 0 or 1.";
        value = arg == "1";
    } else if (_weaponSetting == WeaponSetting::DynamiteMs) {
        if (!commandWire::number(arg, value) || value < 1000 ||
            value > dynamite::maxSeconds * 1000 || value % 1000 != 0)
            return "Expected 1000 to 3600000 ms in steps of 1000.";
        value /= 1000;
    } else if (!commandWire::number(arg, value) || value < 1 || value > dynamite::maxSeconds) {
        return "Expected 1 to 3600 whole seconds.";
    }
    return nullptr;
}

int
CustomCommand::currentWeaponValue() const
{
    if (_weaponSetting == WeaponSetting::Laser)
        return trap_Cvar_VariableIntegerValue("g_laser") == 1;
    if (_weaponSetting == WeaponSetting::Other) return -1;
    char raw[MAX_CVAR_VALUE_STRING];
    trap_Cvar_VariableStringBuffer("g_dynamiteTime", raw, sizeof(raw));
    return dynamite::seconds(raw);
}

// Only act on a single, trusted commands.db assignment. Never infer a cvar
// name from a player's arguments, or echo arbitrary values from commands.db.
AbstractCommand::PostAction
CustomCommand::handleSetting( Context& txt, string& notice )
{
    if (_weaponSetting != WeaponSetting::Other) {
        const bool laser = _weaponSetting == WeaponSetting::Laser;
        int value = 0;
        if (const char* error = weaponInputError(txt._args, value)) {
            txt._ebuf << error;
            return PA_ERROR;
        }
        if (txt._args.size() == 2) {
            auto& target = laser ? cvars::bg_laser : cvars::bg_dynamiteTime;
            target.set(value);
            if (target.ivalue != value) {
                txt._ebuf << "The server did not apply this setting.";
                return PA_ERROR;
            }
        }
        const int current = currentWeaponValue();
        if (laser) replyChat(txt, current ? "enabled." : "disabled.");
        else replyChat(txt, va("Dynamite fuse: %d s (%d ms).", current, current * 1000));
        return PA_NONE;
    }

    istringstream input( _exec );
    string key, arg, extra;
    if (!(input >> key))
        return _PA_UNDEFINED;

    // Bot batches get one private acknowledgement. Other macros may already
    // print their own message, so leave their dispatch untouched.
    if (!Q_stricmp( key.c_str(), "bot" )) {
        // Validate the same templates for direct chat/console invocations,
        // including aliases created in the panel. Keep no-argument queries.
        const bool movement = !Q_stricmp(_exec.c_str(), "bot moveskill [1]");
        if ((movement || !Q_stricmp(_exec.c_str(), "bot difficulty [1]")) && txt._args.size() > 1) {
            const string& value = txt._args[1];
            const bool valid = value.size() == 1 && value[0] >= '0' && value[0] <= (movement ? '4' : '6');
            if (txt._args.size() != 2 || (!valid && (movement || value != "-1"))) {
                txt._ebuf << (movement ? "Expected a movement skill from 0 to 4." : "Expected a difficulty from -1 to 6.");
                return PA_ERROR;
            }
        }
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
    if (cmdStr.size() >= MAX_STRING_CHARS - 1) {
        txt._ebuf << "Expanded command too long.";
        return PA_ERROR;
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
    // Expand only placeholders in the trusted template. Values never supply
    // separators, quotes or a second placeholder for the command interpreter.
    // Existing semicolons in hand-authored macros are left intact.
    string result;
    const auto appendValue = [&](const string& value) {
        for (unsigned char c : value) {
            if (c < 32 || c == 127 || c == ';') result += ' ';
            else if (c == '"') result += '\'';
            else if (c == '\\') result += '/';
            else result += char(c);
        }
    };
    string targetName;
    if (_usesPlayer && txt._args.size() > 1) {
        Client* target = NULL;
        Buffer dummy;
        if (!matchClient(txt._args[1], target, dummy) && target)
            targetName = target->gclient.pers.netname;
    }
    for (size_t i = 0; i < str.size(); ++i) {
        if (str[i] == '[' && i + 2 < str.size() && str[i + 2] == ']') {
            const char key = str[i + 1];
            if (key == 'n') appendValue(txt._client ? txt._client->gclient.pers.netname : "Server");
            else if (key == 'd') appendValue(targetName);
            else if (key >= '1' && key <= '9') {
                const size_t index = size_t(key - '0');
                if (index < txt._args.size()) appendValue(txt._args[index]);
            } else {
                result += str[i];
                continue;
            }
            i += 2;
        } else {
            result += str[i];
        }
    }
    return result;
}

///////////////////////////////////////////////////////////////////////////////

} // namespace cmd
