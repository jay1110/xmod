#include <bgame/impl.h>
#include <game/cmd/CustomCommand.h>
#include <bgame/command_wire.h>
#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#else
#include <unistd.h>
#endif

namespace {
// A very large hand-written database can still be loaded, but is not retained
// in memory or rewritten during a frame.
constexpr size_t editLimit = 2 * 1024 * 1024;

string commandsFile(const char* root)
{
    char buffer[MAX_CVAR_VALUE_STRING];
    trap_Cvar_VariableStringBuffer(root, buffer, sizeof(buffer));
    string path = buffer;
    trap_Cvar_VariableStringBuffer("fs_game", buffer, sizeof(buffer));
    return path.empty() ? "" : path + "/" + buffer + "/commands.db";
}

// Only write the file actually loaded. If neither exists, create in homepath.
// In particular, do not shadow an unreadable database with an empty one.
string openCommands(ifstream& file)
{
    const string home = commandsFile("fs_homepath");
    const string base = commandsFile("fs_basepath");
    if (!home.empty()) {
        errno = 0;
        file.open(home.c_str(), ios::binary);
        if (file.is_open()) return home;
    }
    const bool absent = home.empty() || errno == ENOENT;
    if (!base.empty() && base != home) {
        file.clear();
        errno = 0;
        file.open(base.c_str(), ios::binary);
        if (file.is_open()) return absent ? base : "";
        if (errno != ENOENT) return "";
    }
    return absent ? home : "";
}

bool unchanged(const string& path, const string& bytes, bool existed)
{
    ifstream input;
    if (openCommands(input) != path || input.is_open() != existed) return false;
    if (!existed) return true;
    string current(bytes.size() + 1, '\0');
    input.read(&current[0], current.size());
    return input.eof() && !input.bad() && size_t(input.gcount()) == bytes.size() &&
           current.compare(0, bytes.size(), bytes) == 0;
}

// Exclusive creation also serializes concurrent Xmod writers in this directory.
bool stageCommands(const string& path, const string& contents, const string& source)
{
#ifdef _WIN32
    (void)source;
    const int fd = _open(path.c_str(), _O_WRONLY | _O_BINARY | _O_CREAT | _O_EXCL, _S_IREAD | _S_IWRITE);
    if (fd < 0) return false;
    FILE* out = _fdopen(fd, "wb");
    if (!out) _close(fd);
#else
    mode_t mode = 0600;
    if (!source.empty()) {
        struct stat st;
        if (lstat(source.c_str(), &st) || !S_ISREG(st.st_mode) || access(source.c_str(), W_OK)) return false;
        mode = st.st_mode & 0777;
    }
    const int fd = ::open(path.c_str(), O_CREAT | O_EXCL | O_WRONLY, mode);
    if (fd < 0) return false;
    FILE* out = fdopen(fd, "wb");
    if (!out) ::close(fd);
#endif
    bool ok = out && std::fwrite(contents.data(), 1, contents.size(), out) == contents.size() &&
              std::fflush(out) == 0;
#ifdef _WIN32
    if (ok) ok = _commit(_fileno(out)) == 0;
#else
    if (ok) ok = fsync(fileno(out)) == 0;
#endif
    if (out && std::fclose(out) != 0) ok = false;
    if (!ok) std::remove(path.c_str());
    return ok;
}

bool publishCommands(const string& temp, const string& path, bool replace)
{
#ifdef _WIN32
    return MoveFileExA(temp.c_str(), path.c_str(),
        MOVEFILE_WRITE_THROUGH | (replace ? MOVEFILE_REPLACE_EXISTING : 0)) != 0;
#else
    if (!replace) {
        if (link(temp.c_str(), path.c_str()) != 0) return false;
        std::remove(temp.c_str());
        return true;
    }
    return std::rename(temp.c_str(), path.c_str()) == 0;
#endif
}

int categoryId(const string& key)
{
    if (key.empty()) return commandWire::custom;
    for (int i = commandWire::custom; i < commandWire::categoryCount; ++i)
        if (key == commandWire::categoryKeys[i]) return i;
    return -1;
}

bool cleanText(const string& text)
{
    if (text.empty() || text.size() > 120 || text.front() == ' ' || text.back() == ' ') return false;
    for (unsigned char c : text) if (c < 32 || c == 127) return false;
    return true;
}

// Panel-created entries are deliberately narrower than hand-written macros.
// No free-form console command, command chaining, file access or admin recursion.
bool allowedAction(const string& text)
{
    if (!cleanText(text) || !commandWire::validArgs(text)) return false;
    if (cmd::CustomCommand::weaponTemplate(text) != cmd::CustomCommand::WeaponSetting::Other)
        return true;
    string action = text;
    for (char& c : action) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    if (action == "bot moveskill [1]" || action == "bot difficulty [1]" ||
        action == "g_noreload [1]" || action == "g_nocharge [1]" ||
        action == "g_instantspawn [1]" || action == "g_headshot [1]") return true;
    const size_t space = action.find(' ');
    if (space == string::npos) return false;
    const string verb = action.substr(0, space);
    return verb == "qsay" || verb == "chat" || verb == "cp" || verb == "bp" ||
           verb == "cpm";
}
}

///////////////////////////////////////////////////////////////////////////////

CustomCommandDB::CustomCommandDB()
{
}

///////////////////////////////////////////////////////////////////////////////

CustomCommandDB::~CustomCommandDB()
{
    clear();
}

///////////////////////////////////////////////////////////////////////////////

void
CustomCommandDB::clear()
{
    ++_generation; // Invalidate menu previews even if names and levels did not change.
    _path.clear();
    _original.clear();
    _fileNames.clear();
    _existed = false;
    // Remove custom commands from registry and delete them
    for ( size_t i = 0; i < _commands.size(); i++ ) {
        cmd::CustomCommand* cmd = _commands[i];
        if ( cmd ) {
            // Remove from registry
            cmd::Registry::iterator it = cmd::registry.find( cmd->_name );
            if ( it != cmd::registry.end() ) {
                cmd::registry.erase( it );
            }
            delete cmd;
        }
    }
    _commands.clear();
}

///////////////////////////////////////////////////////////////////////////////

int
CustomCommandDB::count() const
{
    return static_cast<int>( _commands.size() );
}

///////////////////////////////////////////////////////////////////////////////

void
CustomCommandDB::parseLevels( const string& levelsStr, set<int>& levels )
{
    levels.clear();
    
    string str = levelsStr;
    size_t pos = 0;
    
    // Replace commas with spaces
    while ( (pos = str.find( ',', pos )) != string::npos ) {
        str[pos] = ' ';
    }
    
    // Parse space-separated integers
    istringstream iss( str );
    int level;
    while ( iss >> level ) {
        if ( level >= Level::NUM_MIN && level <= Level::NUM_MAX ) {
            levels.insert( level );
        }
    }
}

///////////////////////////////////////////////////////////////////////////////

int
CustomCommandDB::load()
{
    // Clear any existing custom commands
    clear();
    
    ifstream file;
    _path = openCommands(file);
    if (!file.is_open()) return 0;
    _existed = true;
    
    // Begin timing and logging (same format as level.db, map.db)
    process.beginCriticalSection();
    Process::mstime_t startTime = process.mstime();
    ostringstream msg;
    msg << "Reading: " << (_path.empty() ? "commands.db (read-only)" : _path);
    trap_Printf( msg.str().c_str() );
    
    string line;
    string name, exec, desc, levelsStr;
    int category = commandWire::custom;
    bool inRecord = false;
    const auto finishRecord = [&] {
        if ( !inRecord || name.empty() || exec.empty() ) return;
        set<int> levels;
        parseLevels( levelsStr, levels );
        if ( levels.empty() ) return;

        // Keep reserved built-ins and their aliases, but allow independent
        // custom names such as kickbot and kickbots in either file order.
        const auto* existing = cmd::commandForName( name );
        if ( existing && (existing->_privilege._type != Privilege::TYPE_CUSTOM || existing->_name == name) ) {
            ostringstream warn;
            warn << "WARNING: Custom command '" << name << "' conflicts with existing command, skipping." << endl;
            trap_Printf( warn.str().c_str() );
            return;
        }
        _commands.push_back( new cmd::CustomCommand( name, exec, desc, levels, category ) );
    };
    
    while ( getline( file, line ) ) {
        if (!_path.empty()) {
            if (_original.size() + line.size() + 1 > editLimit || line.find('\0') != string::npos) {
                _path.clear();
                _original.clear();
            } else {
                _original += line;
                if (!file.eof()) _original += '\n';
            }
        }
        // Trim leading/trailing whitespace
        size_t start = line.find_first_not_of( " \t\r\n" );
        if ( start == string::npos ) {
            continue;  // Empty line
        }
        size_t end = line.find_last_not_of( " \t\r\n" );
        line = line.substr( start, end - start + 1 );
        
        // Skip empty lines and comments
        if ( line.empty() || line[0] == '#' ) {
            continue;
        }
        
        // Check for record delimiter (10 asterisks)
        if ( line.find( "**********" ) == 0 ) {
            finishRecord();
            
            // Reset for new record
            name.clear();
            exec.clear();
            desc.clear();
            levelsStr.clear();
            category = commandWire::custom;
            inRecord = true;
            continue;
        }
        
        if ( !inRecord ) {
            continue;
        }
        
        // Parse key = value
        size_t eqPos = line.find( '=' );
        if ( eqPos == string::npos ) {
            continue;
        }
        
        string key = line.substr( 0, eqPos );
        string value = ( eqPos + 1 < line.length() ) ? line.substr( eqPos + 1 ) : "";
        
        // Trim key and value
        start = key.find_first_not_of( " \t" );
        if ( start != string::npos ) {
            end = key.find_last_not_of( " \t" );
            key = key.substr( start, end - start + 1 );
        }
        
        start = value.find_first_not_of( " \t" );
        if ( start != string::npos ) {
            end = value.find_last_not_of( " \t" );
            value = value.substr( start, end - start + 1 );
        }
        
        // Convert key to lowercase for comparison
        for ( size_t i = 0; i < key.length(); i++ ) {
            key[i] = tolower( key[i] );
        }
        
        if ( key == "name" ) {
            name = value;
            // Convert command name to lowercase
            for ( size_t i = 0; i < name.length(); i++ ) {
                name[i] = tolower( static_cast<unsigned char>(name[i]) );
            }
            _fileNames.insert(name); // Also reserve malformed and skipped entries.
        }
        else if ( key == "category" ) {
            str::toLower( value );
            category = categoryId(value);
            if (category < 0) category = commandWire::custom;
        }
        else if ( key == "exec" ) {
            exec = value;
        }
        else if ( key == "desc" ) {
            desc = value;
        }
        else if ( key == "levels" ) {
            levelsStr = value;
        }
    }
    
    finishRecord();
    const int loadedCount = count();
    
    if (file.bad() || !file.eof()) _path.clear();
    file.close();
    
    // End timing and logging (same format as level.db, map.db)
    Process::mstime_t elapsed = process.mstime() - startTime;
    msg.str( "" );
    msg << ", " << loadedCount << " commands (" << elapsed << "ms)" << endl;
    trap_Printf( msg.str().c_str() );
    process.endCriticalSection();
    
    return loadedCount;
}

///////////////////////////////////////////////////////////////////////////////

bool CustomCommandDB::validate(const Draft& draft, string& error) const
{
    error.clear();
    if (_path.empty()) error = "commands.db is read-only. Check the server files.";
    else if (!commandWire::validName(draft.name) || str::toLowerCopy(draft.name) != draft.name)
        error = "Use a lowercase command name without !.";
    else if (cmd::registry.size() >= commandWire::maxEntries)
        error = "The command catalog is full.";
    else if (categoryId(draft.category) < 0) error = "Choose a known category.";
    else if (!cleanText(draft.desc)) error = "Enter a description of 1 to 120 characters.";
    else if (!allowedAction(draft.exec)) error = "Choose an allowed action or message.";
    else if (!levelDB.loadedSuccessfully()) error = "Cannot verify levels. Check level.db.";
    else if (draft.levels.empty() || draft.levels.size() > 64 || draft.levels.back() == ',')
        error = "Enter valid level numbers separated by commas.";
    if (!error.empty()) return false;

    const auto* match = cmd::commandForName(draft.name);
    if (_fileNames.count(draft.name) || (match && (match->_name == draft.name ||
        match->_privilege._type != Privilege::TYPE_CUSTOM))) {
        error = "This name or alias is already in use.";
        return false;
    }

    istringstream input(draft.levels);
    string part;
    set<int> seen;
    while (getline(input, part, ',')) {
        const auto start = part.find_first_not_of(' ');
        int id;
        if (start == string::npos ||
            !commandWire::number(part.substr(start, part.find_last_not_of(' ') - start + 1), id) ||
            !levelDB.mapLEVEL.count(id) || !seen.insert(id).second) {
            error = "Unknown, invalid or duplicate level.";
            return false;
        }
    }
    return true;
}

bool CustomCommandDB::create(const Draft& draft, string& error)
{
    if (!validate(draft, error)) return false;
    const int category = categoryId(draft.category);
    const string eol = _original.find("\r\n") == string::npos ? "\n" : "\r\n";
    string contents = _original;
    if (!contents.empty() && contents.back() != '\n') contents += eol;
    contents += "**********" + eol + "name = " + draft.name + eol +
                "category = " + commandWire::categoryKeys[category] + eol +
                "exec = " + draft.exec + eol + "desc = " + draft.desc + eol +
                "levels = " + draft.levels + eol;
    if (contents.size() > editLimit) {
        error = "commands.db is too large for panel edits.";
        return false;
    }

    const string temp = _path + ".tmp";
    const string backup = _path + ".bak";
    const string backupTemp = backup + ".tmp";
    if (!stageCommands(temp, contents, _existed ? _path : "")) {
        error = "Cannot stage commands.db. Check server files.";
        return false;
    }
    if (!unchanged(_path, _original, _existed))
        error = "commands.db changed. Reload before saving.";
    else if (_existed && !stageCommands(backupTemp, _original, _path))
        error = "Cannot stage the commands.db backup.";
    else if (_existed && !publishCommands(backupTemp, backup, true)) {
        std::remove(backupTemp.c_str());
        error = "Cannot save the commands.db backup.";
    }
    else if (_existed && !unchanged(_path, _original, true))
        error = "commands.db changed. Reload before saving.";
    else if (!publishCommands(temp, _path, _existed))
        error = "Cannot publish commands.db.";
    if (!error.empty()) {
        std::remove(temp.c_str());
        return false;
    }

    // Install only the new entry. Existing registry objects remain valid and
    // the generation change expires previous command-panel snapshots.
    set<int> levels;
    parseLevels(draft.levels, levels);
    _commands.push_back(new cmd::CustomCommand(draft.name, draft.exec, draft.desc, levels, category));
    _fileNames.insert(draft.name);
    _original.swap(contents);
    _existed = true;
    ++_generation;
    return true;
}

CustomCommandDB customCommandDB;
