#include <bgame/impl.h>
#include <game/xmod_globals.h>
#include <cstdio>
#ifdef _WIN32
#include <windows.h>
#endif

namespace {
bool replaceLevelFile(const string& temporary, const string& destination)
{
#ifdef _WIN32
    return MoveFileExA(temporary.c_str(), destination.c_str(),
        MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    return std::rename(temporary.c_str(), destination.c_str()) == 0;
#endif
}

bool stageLevelFile(const string& destination, const string& contents)
{
    const string temporary = destination + ".tmp";
    ofstream output(temporary.c_str(), ios::binary | ios::trunc);
    if (!output.is_open()) return false;
    output.write(contents.data(), contents.size());
    output.flush();
    const bool written = output.good();
    output.close();
    return written && !output.fail();
}
}


///////////////////////////////////////////////////////////////////////////////

LevelDB::LevelDB()
    : Database ( "level.db", "level" )
    , _canSave ( false )
    , _hasNewLevels ( false )
    , mapLEVEL ( _mapLEVEL )
{
}

///////////////////////////////////////////////////////////////////////////////

LevelDB::~LevelDB()
{
}

///////////////////////////////////////////////////////////////////////////////

Level&
LevelDB::fetchByKey( const string& key, string& err, bool create )
{
    return fetchByKey( toKey( key ), err, create );
}

///////////////////////////////////////////////////////////////////////////////

Level&
LevelDB::fetchByKey( int key, string& err, bool create )
{
    if (key < Level::NUM_MIN) {
        ostringstream oss;
        oss << "minimum is " << Level::NUM_MIN;
        err = oss.str();
        return Level::BAD;
    }

    if (key > Level::NUM_MAX) {
        ostringstream oss;
        oss << "maximum is " << Level::NUM_MAX;
        err = oss.str();
        return Level::BAD;
    }

    const mapLEVEL_t::iterator found = _mapLEVEL.find( key );
    if (found != _mapLEVEL.end())
        return found->second;

    if (!create) {
        err = "not found";
        return Level::BAD;
    }

    // create
    _hasNewLevels = true;
    Level& lev = _mapLEVEL[ key ];
    lev._level      = key;
    lev.privGranted = Level::DEFAULT.privGranted;
    lev.privDenied  = Level::DEFAULT.privDenied ;

    return lev;
}

///////////////////////////////////////////////////////////////////////////////

Level&
LevelDB::fetchByName( const string& name, string& err )
{
    if (name.empty()) {
        err = "is empty";
        return Level::BAD;
    }

    string lname = name;
    str::toLower( lname );

    if (str::isIndex( lname ))
        return fetchByKey( name, err );

    Level* found = NULL;
    int count = 0;
    const mapLEVEL_t::iterator max = _mapLEVEL.end();
    for ( mapLEVEL_t::iterator it = _mapLEVEL.begin(); it != max; it++ ) {
        Level& lev = it->second;
        string tmp = lev.name;
        str::toLower( tmp );
        if (tmp.find( lname ) != string::npos) {
            found = &lev;
            count++;
        }
    }

    if (count == 0) {
        err = "not found";
        return Level::BAD;
    }
    else if (count == 1) {
        return *found;
    }
    else {
        err = "ambiguous";
        return Level::BAD;
    }
}

///////////////////////////////////////////////////////////////////////////////

void
LevelDB::load()
{
    // Never permit a failed reload to overwrite the last valid file.
    _canSave = false;
    Level defaults;
    defaults._level = 0;
    defaults.name = "default";
    defaults.namex = defaults.name;
    defaults.privGranted.insert(cmd::builtins::listPlayers._privilege);
    defaults.privGranted.insert(cmd::builtins::resetmyXp._privilege);
    if (_mapLEVEL.empty()) {
        Level::DEFAULT = defaults;
        _mapLEVEL[0] = defaults;
    }

    string filename;
    if (open(false, filename)) {
        close();
        return;
    }

    // Keep the loaded text as the backup, including comments and formatting.
    ostringstream original;
    original << _stream.rdbuf();
    if (_stream.bad()) {
        close();
        trap_Printf("WARNING: level.db read failed; saving disabled.\n");
        return;
    }
    _stream.clear();
    _stream.seekg(0);
    mapLEVEL_t candidate;
    candidate[0] = defaults;
    set<int> seen;
    bool valid = _stream.good();
    map<string,string> data;
    while (valid && !_stream.rdstate()) {
        parseData(data);
        if (data.empty()) continue;
        map<string,string>::const_iterator it = data.find(_key);
        if (it == data.end()) { valid = false; break; }
        int key = -1;
        istringstream keyStream(it->second);
        keyStream >> key;
        if (keyStream.fail()) { valid = false; break; }
        keyStream >> ws;
        if (!keyStream.eof() || key < Level::NUM_MIN || key > Level::NUM_MAX ||
            !seen.insert(key).second) {
            valid = false;
            break;
        }
        Level record = defaults;
        record.decode(data);
        candidate[key] = record;
    }
    valid = valid && !_stream.bad() && !seen.empty();
    close();
    if (!valid) {
        trap_Printf("WARNING: invalid or empty level.db; existing levels retained, saving disabled.\n");
        return;
    }
    _mapLEVEL.swap(candidate);
    _lastGoodContents = original.str();
    _loadedPath = filename;
    _canSave = true;
    _hasNewLevels = false;
    trap_Printf(va("Reading: %s, %d levels\n", filename.c_str(), int(_mapLEVEL.size())));

}

///////////////////////////////////////////////////////////////////////////////

bool
LevelDB::remove(int from, int to, int& migrated, string& error)
{
    migrated = 0;
    if (from == to || from < Level::CUSTOM_MIN || from > Level::CUSTOM_MAX ||
        !_mapLEVEL.count(from) || !_mapLEVEL.count(to)) {
        error = "Invalid source or destination level.";
        return false;
    }
    if (!xmod::g_database || !xmod::g_database->isOpened()) {
        error = "The SQLite user database is unavailable.";
        return false;
    }

    // Both definitions must exist durably before any account is moved. If the
    // process stops between stores, every level referenced by SQLite still exists.
    string contents;
    if ((_hasNewLevels && !save()) || !stageSave(from, contents)) {
        error = "Could not prepare level.db for deletion. No users were migrated.";
        return false;
    }
    vector<string> guids;
    if (!xmod::g_database->migrateLevel(from, to, guids)) {
        std::remove((_loadedPath + ".tmp").c_str());
        error = "SQLite could not migrate the users. The level was retained.";
        return false;
    }
    migrated = static_cast<int>(guids.size());
    // Use confirmed identities, including offline users still in UserManager.
    // A cached level or a client slot alone does not establish account ownership.
    set<string> changed;
    for (string& guid : guids) {
        str::toLower(guid);
        changed.insert(guid);
        string lookupError;
        User& user = userManager.fetchByKey(guid, lookupError);
        if (!user.isNull()) user.authLevel = to;
    }
    for (int slot = 0; slot < MAX_CLIENTS; ++slot) {
        xmod::Session* session = xmod::g_sessions[slot];
        if (!session || !session->isAuthenticated()) continue;
        string guid = session->getGuid();
        str::toLower(guid);
        if (changed.count(guid)) session->setUserLevel(to);
    }
    if (!publishSave(contents, int(_mapLEVEL.size()) - 1)) {
        ostringstream message;
        message << "Migrated " << migrated << " users to level " << to
                << ". The source level remains defined. Fix the file error and retry.";
        error = message.str();
        return false;
    }
    _mapLEVEL.erase(from);
    return true;
}

///////////////////////////////////////////////////////////////////////////////

bool
LevelDB::save()
{
    string contents;
    return stageSave(-1, contents) && publishSave(contents, int(_mapLEVEL.size()));
}

bool
LevelDB::stageSave(int omittedLevel, string& contents)
{
    if (!_canSave) {
        trap_Printf("WARNING: level.db save skipped: no successful load. Restore the file and use !dbload.\n");
        return false;
    }
    char home[MAX_CVAR_VALUE_STRING], game[MAX_CVAR_VALUE_STRING];
    trap_Cvar_VariableStringBuffer("fs_homepath", home, sizeof(home));
    trap_Cvar_VariableStringBuffer("fs_game", game, sizeof(game));
    const string filename = string(home) + "/" + game + "/" + _filename;
    if (filename != _loadedPath) {
        trap_Printf("WARNING: level.db path changed; save skipped.\n");
        return false;
    }

    ostringstream output;
    time_t now = time(0);
    char fnow[32];
    strftime(fnow, sizeof(fnow), "%c", localtime(&now));
    output << "###############################################################################"
        << '\n' << "## " << XMOD_title << " -- " << _filename
        << '\n' << "## updated: " << fnow
        << '\n' << "## levels:  " << _mapLEVEL.size() - _mapLEVEL.count(omittedLevel)
        << '\n' << "###############################################################################";
    int recnum = 0;
    for (mapLEVEL_t::iterator it = _mapLEVEL.begin(); it != _mapLEVEL.end(); ++it) {
        if (it->first != omittedLevel) it->second.encode(output, recnum++);
    }
    output << '\n';
    if (!output.good()) {
        trap_Printf("WARNING: level.db serialization failed; file unchanged.\n");
        return false;
    }

    // Both replacements stay on the same filesystem. Never truncate level.db.
    const string backup = filename + ".bak";
    if (!stageLevelFile(backup, _lastGoodContents) || !replaceLevelFile(backup + ".tmp", backup)) {
        trap_Printf("WARNING: level.db backup failed; file unchanged.\n");
        return false;
    }
    contents = output.str();
    if (!stageLevelFile(filename, contents)) {
        trap_Printf("WARNING: level.db temporary write failed; previous file retained.\n");
        return false;
    }
    return true;
}

bool
LevelDB::publishSave(string& contents, int count)
{
    if (!replaceLevelFile(_loadedPath + ".tmp", _loadedPath)) {
        trap_Printf("WARNING: level.db replacement failed; previous file retained.\n");
        return false;
    }
    _lastGoodContents.swap(contents);
    _hasNewLevels = false;
    trap_Printf(va("Writing: %s, %d levels (backup: level.db.bak)\n",
        _loadedPath.c_str(), count));
    return true;
}

///////////////////////////////////////////////////////////////////////////////

int
LevelDB::toKey( const string& key )
{
    int ikey = -1;
    istringstream( key ) >> ikey;
    return ikey;
}

///////////////////////////////////////////////////////////////////////////////

LevelDB levelDB;
