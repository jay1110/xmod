#include <bgame/impl.h>
#include "xmod_database.h"
#include <climits>
#include <cstring>
#include <sstream>

namespace xmod {

// Store each console-entered note with a NUL terminator, including empty lines.
static std::vector<std::string> readNotes(sqlite3_stmt* stmt, int column) {
    std::vector<std::string> notes;
    const char* cursor = static_cast<const char*>(sqlite3_column_blob(stmt, column));
    int remaining = sqlite3_column_bytes(stmt, column);
    while (cursor && remaining > 0) {
        const char* end = static_cast<const char*>(std::memchr(cursor, 0, remaining));
        if (!end) break;
        notes.emplace_back(cursor, end);
        remaining -= static_cast<int>(end - cursor) + 1;
        cursor = end + 1;
    }
    return notes;
}

///////////////////////////////////////////////////////////////////////////////

Database::Database() : db(nullptr), isOpen(false) {
}

Database::~Database() {
    close();
}

///////////////////////////////////////////////////////////////////////////////

bool Database::executeSQL(const char* sql) {
    if (!isOpen || !db) {
        return false;
    }

    char* errMsg = nullptr;
    int rc = sqlite3_exec(db, sql, nullptr, nullptr, &errMsg);
    
    if (rc != SQLITE_OK) {
        if (errMsg) {
            G_Printf("SQL error: %s\n", errMsg);
            sqlite3_free(errMsg);
        }
        return false;
    }
    
    return true;
}

///////////////////////////////////////////////////////////////////////////////

// Execute SQL but don't log errors (used for migrations where duplicate column errors are expected)
bool Database::executeSQLSilent(const char* sql) {
    if (!isOpen || !db) {
        return false;
    }

    char* errMsg = nullptr;
    int rc = sqlite3_exec(db, sql, nullptr, nullptr, &errMsg);
    
    if (errMsg) {
        sqlite3_free(errMsg);
    }
    
    return (rc == SQLITE_OK);
}

///////////////////////////////////////////////////////////////////////////////

bool Database::prepareMapVote(const std::string& played, std::vector<mapvote::Candidate>& available,
                              int minimumAge, int limit) {
    if (!isOpen || !db || played.empty() || !executeSQL("BEGIN IMMEDIATE;")) return false;
    // Keep an optional, damaged vote table from disabling unrelated account data.
    bool ok = executeSQL(
        "CREATE TABLE IF NOT EXISTS map_vote_history("
        "map_name TEXT PRIMARY KEY COLLATE NOCASE,"
        "last_played INTEGER NOT NULL DEFAULT -1 CHECK(last_played>=-1),"
        "times_played INTEGER NOT NULL DEFAULT 0 CHECK(times_played>=0),"
        "times_offered INTEGER NOT NULL DEFAULT 0 CHECK(times_offered>=0),"
        "total_votes INTEGER NOT NULL DEFAULT 0 CHECK(total_votes>=0));") &&
        executeSQL("UPDATE map_vote_history SET last_played=last_played+1 "
                   "WHERE last_played>=0 AND last_played<2147483647;");
    sqlite3_stmt* stmt = nullptr;
    if (ok) {
        ok = sqlite3_prepare_v2(db,
            "INSERT INTO map_vote_history(map_name,last_played,times_played) VALUES(?1,0,1) "
            "ON CONFLICT(map_name) DO UPDATE SET last_played=0,times_played=MIN(2147483647,times_played+1);",
            -1, &stmt, nullptr) == SQLITE_OK &&
            sqlite3_bind_text(stmt, 1, played.c_str(), -1, SQLITE_TRANSIENT) == SQLITE_OK &&
            sqlite3_step(stmt) == SQLITE_DONE;
    }
    sqlite3_finalize(stmt);

    stmt = nullptr;
    if (ok) ok = sqlite3_prepare_v2(db,
        "SELECT last_played,times_played,total_votes FROM map_vote_history WHERE map_name=?1;",
        -1, &stmt, nullptr) == SQLITE_OK;
    std::vector<mapvote::Candidate> offered;
    for (auto entry : available) {
        if (!ok || static_cast<int>(offered.size()) >= limit) break;
        ok = sqlite3_bind_text(stmt, 1, entry.name.c_str(), -1, SQLITE_TRANSIENT) == SQLITE_OK;
        if (!ok) break;
        const int rc = sqlite3_step(stmt);
        if (rc == SQLITE_ROW) {
            entry.age = sqlite3_column_int(stmt, 0);
            entry.timesPlayed = sqlite3_column_int(stmt, 1);
            entry.totalVotes = sqlite3_column_int(stmt, 2);
            for (int i = 0; i < 3; ++i) {
                const sqlite3_int64 value = sqlite3_column_int64(stmt, i);
                if (sqlite3_column_type(stmt, i) != SQLITE_INTEGER || value < (i == 0 ? -1 : 0) || value > 2147483647) ok = false;
            }
        } else if (rc != SQLITE_DONE) {
            ok = false;
        }
        if (ok && (entry.age == -1 || entry.age > minimumAge)) offered.push_back(entry);
        sqlite3_reset(stmt);
    }
    sqlite3_finalize(stmt);

    stmt = nullptr;
    if (ok) ok = sqlite3_prepare_v2(db,
        "INSERT INTO map_vote_history(map_name,times_offered) VALUES(?1,1) "
        "ON CONFLICT(map_name) DO UPDATE SET times_offered=MIN(2147483647,times_offered+1);",
        -1, &stmt, nullptr) == SQLITE_OK;
    for (const auto& entry : offered) {
        if (!ok) break;
        ok = sqlite3_bind_text(stmt, 1, entry.name.c_str(), -1, SQLITE_TRANSIENT) == SQLITE_OK &&
             sqlite3_step(stmt) == SQLITE_DONE;
        sqlite3_reset(stmt);
    }
    sqlite3_finalize(stmt);
    if (!ok || !executeSQL("COMMIT;")) {
        executeSQL("ROLLBACK;");
        return false;
    }
    available.swap(offered);
    return true;
}

bool Database::recordMapVotes(const std::vector<mapvote::Candidate>& candidates, const std::vector<int>& scores) {
    if (!isOpen || !db || candidates.size() != scores.size() || !executeSQL("BEGIN IMMEDIATE;")) return false;
    sqlite3_stmt* stmt = nullptr;
    bool ok = sqlite3_prepare_v2(db, "UPDATE map_vote_history SET total_votes=MIN(2147483647,total_votes+?1) "
                                      "WHERE map_name=?2;", -1, &stmt, nullptr) == SQLITE_OK;
    for (size_t i = 0; ok && i < scores.size(); ++i) {
        if (scores[i] <= 0) continue;
        ok = sqlite3_bind_int(stmt, 1, scores[i]) == SQLITE_OK &&
             sqlite3_bind_text(stmt, 2, candidates[i].name.c_str(), -1, SQLITE_TRANSIENT) == SQLITE_OK &&
             sqlite3_step(stmt) == SQLITE_DONE && sqlite3_changes(db) == 1;
        sqlite3_reset(stmt);
    }
    sqlite3_finalize(stmt);
    if (ok && executeSQL("COMMIT;")) return true;
    executeSQL("ROLLBACK;");
    return false;
}

bool Database::createTables() {
    const char* sql_users = 
        "CREATE TABLE IF NOT EXISTS users ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "guid TEXT UNIQUE NOT NULL,"
        "level INTEGER DEFAULT 0,"
        "lastSeen INTEGER,"
        "name TEXT,"
        "hwid TEXT,"
        "title TEXT,"
        "commands TEXT,"
        "greeting TEXT,"
        "notes BLOB,"
        "greeting_audio TEXT,"
        "xp_skills TEXT,"
        "xp_saved_at INTEGER,"
        "last_ip TEXT,last_mac TEXT,"
        "muted INTEGER DEFAULT 0,"
        "muteTime INTEGER DEFAULT 0,"
        "muteExpiry INTEGER DEFAULT 0,"
        "muteReason TEXT,"
        "muteAuthority TEXT,"
        "nospam_expiry INTEGER DEFAULT 0,"
        "nospam_last_chat INTEGER DEFAULT 0"
        ");";

    const char* sql_bans = 
        "CREATE TABLE IF NOT EXISTS bans ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "name TEXT,"
        "guid TEXT NOT NULL,"
        "hwid TEXT,"
        "ip TEXT,"
        "banned_by TEXT,"
        "ban_date TEXT,"
        "expires INTEGER,"
        "reason TEXT"
        ");";

    const char* sql_levels = 
        "CREATE TABLE IF NOT EXISTS levels ("
        "level INTEGER PRIMARY KEY,"
        "name TEXT,"
        "namex TEXT,"
        "greeting_text TEXT,"
        "greeting_audio TEXT,"
        "priv_granted TEXT,"
        "priv_denied TEXT"
        ");";

    const char* sql_maps = 
        "CREATE TABLE IF NOT EXISTS maps ("
        "map_name TEXT PRIMARY KEY,"
        "spree_record INTEGER,"
        "spree_player TEXT,"
        "spree_date INTEGER,"
        "frag_record INTEGER DEFAULT 0,"
        "frag_player TEXT,"
        "frag_date INTEGER DEFAULT 0,"
        "revive_record INTEGER DEFAULT 0,"
        "revive_player TEXT,"
        "revive_date INTEGER DEFAULT 0"
        ");"
        "CREATE TABLE IF NOT EXISTS map_record_resets (map_name TEXT PRIMARY KEY COLLATE NOCASE);"
        "CREATE TABLE IF NOT EXISTS map_xp_cycle ("
        "id INTEGER PRIMARY KEY CHECK(id=1), "
        "completed INTEGER NOT NULL CHECK(completed BETWEEN 0 AND 2147483647), "
        "reset_due INTEGER NOT NULL CHECK(reset_due IN (0,1) AND (reset_due=0 OR completed=0)));";

    const char* sql_names = 
        "CREATE TABLE IF NOT EXISTS names ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "clean_name TEXT,"
        "name TEXT UNIQUE,"
        "user_id INTEGER,"
        "FOREIGN KEY (user_id) REFERENCES users(id)"
        ");";

    const char* profiles =
        "CREATE TABLE IF NOT EXISTS player_totals(user_id INTEGER PRIMARY KEY,"
        "kills INTEGER NOT NULL,deaths INTEGER NOT NULL,head_hits INTEGER NOT NULL,"
        "other_hits INTEGER NOT NULL,best_spree INTEGER NOT NULL);"
        "CREATE TRIGGER IF NOT EXISTS remove_player_totals AFTER DELETE ON users BEGIN "
        "DELETE FROM player_totals WHERE user_id=OLD.id; END;";

    const char* mailbox =
        "CREATE TABLE IF NOT EXISTS player_mail(id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "sender INTEGER NOT NULL,recipient INTEGER NOT NULL,sent INTEGER NOT NULL,"
        "sender_name TEXT NOT NULL,body TEXT NOT NULL);"
        "CREATE INDEX IF NOT EXISTS mail_recipient_page ON player_mail(recipient,id);"
        "CREATE TRIGGER IF NOT EXISTS remove_player_inbox AFTER DELETE ON users BEGIN "
        "DELETE FROM player_mail WHERE recipient=OLD.id; END;";

    // Create indexes for performance
    const char* sql_indexes = 
        "CREATE INDEX IF NOT EXISTS idx_users_guid ON users(guid);"
        "CREATE INDEX IF NOT EXISTS idx_users_hwid ON users(hwid);"
        "CREATE INDEX IF NOT EXISTS idx_bans_guid ON bans(guid);"
        "CREATE INDEX IF NOT EXISTS idx_bans_hwid ON bans(hwid);"
        "CREATE INDEX IF NOT EXISTS idx_bans_ip ON bans(ip);"
        "CREATE INDEX IF NOT EXISTS idx_names_user_id ON names(user_id);";

    bool result = executeSQL(sql_users) &&
           executeSQL("CREATE TABLE IF NOT EXISTS warning_levels ("
                      "user_id INTEGER PRIMARY KEY REFERENCES users(id) ON DELETE CASCADE,"
                      "points INTEGER NOT NULL, updated INTEGER NOT NULL);") &&
           executeSQL(sql_bans) &&
           executeSQL(sql_levels) &&
           executeSQL(sql_maps) &&
           executeSQL(sql_names) &&
           executeSQL(sql_indexes) && executeSQL(profiles) && executeSQL(mailbox);
    
    // Add mute columns if they don't exist (migration for existing databases)
    // Use silent execution since these columns are already in the schema for new databases
    // For old databases without these columns, they will be added
    if (result) {
        // These will fail silently if columns already exist (which is expected for new databases)
        executeSQLSilent("ALTER TABLE users ADD COLUMN muteTime INTEGER DEFAULT 0;");
        executeSQLSilent("ALTER TABLE users ADD COLUMN muteExpiry INTEGER DEFAULT 0;");
        executeSQLSilent("ALTER TABLE users ADD COLUMN muteReason TEXT;");
        executeSQLSilent("ALTER TABLE users ADD COLUMN muteAuthority TEXT;");
        executeSQLSilent("ALTER TABLE users ADD COLUMN nospam_expiry INTEGER DEFAULT 0;");
        executeSQLSilent("ALTER TABLE users ADD COLUMN nospam_last_chat INTEGER DEFAULT 0;");
        executeSQLSilent("ALTER TABLE users ADD COLUMN xp_saved_at INTEGER;");
        executeSQLSilent("ALTER TABLE users ADD COLUMN notes BLOB;");
        executeSQLSilent("ALTER TABLE users ADD COLUMN greeting_audio TEXT;");
        executeSQLSilent("ALTER TABLE users ADD COLUMN last_ip TEXT;");
        executeSQLSilent("ALTER TABLE users ADD COLUMN last_mac TEXT;");
        executeSQLSilent("ALTER TABLE maps ADD COLUMN frag_record INTEGER DEFAULT 0;");
        executeSQLSilent("ALTER TABLE maps ADD COLUMN frag_player TEXT;");
        executeSQLSilent("ALTER TABLE maps ADD COLUMN frag_date INTEGER DEFAULT 0;");
        executeSQLSilent("ALTER TABLE maps ADD COLUMN revive_record INTEGER DEFAULT 0;");
        executeSQLSilent("ALTER TABLE maps ADD COLUMN revive_player TEXT;");
        executeSQLSilent("ALTER TABLE maps ADD COLUMN revive_date INTEGER DEFAULT 0;");
        // Duplicate columns are expected; a failed migration must not leave the
        // database marked usable when the new fields are actually unavailable.
        // Preserve the timestamp from older snapshots before authentication updates lastSeen.
        result = executeSQL("UPDATE users SET xp_saved_at = COALESCE(lastSeen, 0) WHERE xp_saved_at IS NULL AND xp_skills IS NOT NULL AND xp_skills <> '';") &&
                 executeSQL("SELECT nospam_expiry, nospam_last_chat, last_ip, last_mac FROM users LIMIT 0;") &&
                 executeSQL("SELECT frag_record, frag_player, frag_date, revive_record, revive_player, revive_date FROM maps LIMIT 0;");
    }
    
    return result;
}

///////////////////////////////////////////////////////////////////////////////

bool Database::open(const std::string& path) {
    if (isOpen) {
        close();
    }

    dbPath = path;
    int rc = sqlite3_open(path.c_str(), &db);
    
    if (rc != SQLITE_OK) {
        G_Printf("Cannot open database: %s\n", sqlite3_errmsg(db));
        sqlite3_close(db);
        db = nullptr;
        return false;
    }

    isOpen = true;
    
    // Create tables if they don't exist
    if (!createTables()) {
        G_Printf("Failed to create database tables\n");
        close();
        return false;
    }

    G_Printf("SQLite database opened: %s\n", path.c_str());
    return true;
}

///////////////////////////////////////////////////////////////////////////////

void Database::close() {
    if (db) {
        sqlite3_close(db);
        db = nullptr;
    }
    isOpen = false;
}

///////////////////////////////////////////////////////////////////////////////

bool Database::addUser(const std::string& guid, const std::string& hwid, const std::string& name) {
    if (!isOpen || !db) return false;

    const char* sql = "INSERT INTO users (guid, hwid, name, lastSeen) VALUES (?, ?, ?, ?);";
    sqlite3_stmt* stmt = nullptr;
    
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        G_Printf("Failed to prepare statement: %s\n", sqlite3_errmsg(db));
        return false;
    }

    time_t now = time(nullptr);
    sqlite3_bind_text(stmt, 1, guid.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, hwid.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt, 4, (sqlite3_int64)now);

    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (rc != SQLITE_DONE) {
        G_Printf("Failed to insert user: %s\n", sqlite3_errmsg(db));
        return false;
    }

    return true;
}

///////////////////////////////////////////////////////////////////////////////

bool Database::userExists(const std::string& guid) {
    if (!isOpen || !db) return false;

    const char* sql = "SELECT id FROM users WHERE guid = ? LIMIT 1;";
    sqlite3_stmt* stmt = nullptr;
    
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_text(stmt, 1, guid.c_str(), -1, SQLITE_TRANSIENT);
    rc = sqlite3_step(stmt);
    
    bool exists = (rc == SQLITE_ROW);
    sqlite3_finalize(stmt);
    
    return exists;
}

///////////////////////////////////////////////////////////////////////////////

bool Database::userExistsById(int id) {
    if (!isOpen || !db) return false;

    const char* sql = "SELECT id FROM users WHERE id = ? LIMIT 1;";
    sqlite3_stmt* stmt = nullptr;
    
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_int(stmt, 1, id);
    rc = sqlite3_step(stmt);
    
    bool exists = (rc == SQLITE_ROW);
    sqlite3_finalize(stmt);
    
    return exists;
}

///////////////////////////////////////////////////////////////////////////////

bool Database::findAccountGuids(const std::string& suffix, std::vector<std::string>& matches) {
    matches.clear();
    const char* sql = suffix.size() == 40
        ? "SELECT guid FROM users WHERE guid = ? COLLATE NOCASE LIMIT 2"
        : "SELECT guid FROM users WHERE length(guid)=40 AND substr(guid,-length(?1)) = ?1 COLLATE NOCASE LIMIT 2";
    sqlite3_stmt* stmt = nullptr;
    if (!isOpen || sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK)
        return false;
    int rc = sqlite3_bind_text(stmt, 1, suffix.c_str(), -1, SQLITE_TRANSIENT);
    if (rc == SQLITE_OK) {
        while ((rc = sqlite3_step(stmt)) == SQLITE_ROW)
            matches.emplace_back(reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0)));
    }
    sqlite3_finalize(stmt);
    return rc == SQLITE_DONE;
}

bool Database::getUserData(const std::string& guid, UserData& data) {
    if (!isOpen || !db) return false;

    const char* sql = "SELECT id, guid, level, lastSeen, name, hwid, title, commands, greeting, xp_skills, "
                      "muted, muteTime, muteExpiry, muteReason, muteAuthority, nospam_expiry, nospam_last_chat, xp_saved_at, notes, greeting_audio "
                      "FROM users WHERE guid = ? LIMIT 1;";
    sqlite3_stmt* stmt = nullptr;
    
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_text(stmt, 1, guid.c_str(), -1, SQLITE_TRANSIENT);
    rc = sqlite3_step(stmt);

    if (rc == SQLITE_ROW) {
        data.id = sqlite3_column_int(stmt, 0);
        data.guid = (const char*)sqlite3_column_text(stmt, 1);
        data.level = sqlite3_column_int(stmt, 2);
        data.lastSeen = (time_t)sqlite3_column_int64(stmt, 3);
        
        const char* name = (const char*)sqlite3_column_text(stmt, 4);
        data.name = name ? name : "";
        
        const char* hwid = (const char*)sqlite3_column_text(stmt, 5);
        data.hwid = hwid ? hwid : "";
        
        const char* title = (const char*)sqlite3_column_text(stmt, 6);
        data.title = title ? title : "";
        
        const char* commands = (const char*)sqlite3_column_text(stmt, 7);
        data.commands = commands ? commands : "";
        
        const char* greeting = (const char*)sqlite3_column_text(stmt, 8);
        data.greeting = greeting ? greeting : "";
        const char* audio = reinterpret_cast<const char*>(sqlite3_column_text(stmt, sqlite3_column_count(stmt) - 1));
        data.greetingAudio = audio ? audio : "";
        data.notes = readNotes(stmt, sqlite3_column_count(stmt) - 2);
        
        const char* xp_skills = (const char*)sqlite3_column_text(stmt, 9);
        data.xp_skills = xp_skills ? xp_skills : "";
        
        data.muted = sqlite3_column_int(stmt, 10) != 0;
        data.muteTime = (time_t)sqlite3_column_int64(stmt, 11);
        data.muteExpiry = (time_t)sqlite3_column_int64(stmt, 12);
        
        const char* muteReason = (const char*)sqlite3_column_text(stmt, 13);
        data.muteReason = muteReason ? muteReason : "";
        
        const char* muteAuthority = (const char*)sqlite3_column_text(stmt, 14);
        data.muteAuthority = muteAuthority ? muteAuthority : "";
        data.nospamExpiry = (time_t)sqlite3_column_int64(stmt, 15);
        data.nospamLastChat = (time_t)sqlite3_column_int64(stmt, 16);
        data.xpSavedAt = (time_t)sqlite3_column_int64(stmt, 17);
        
        sqlite3_finalize(stmt);
        return true;
    }

    sqlite3_finalize(stmt);
    return false;
}

///////////////////////////////////////////////////////////////////////////////

bool Database::getUserDataById(int id, UserData& data) {
    if (!isOpen || !db) return false;

    const char* sql = "SELECT id, guid, level, lastSeen, name, hwid, title, commands, greeting, xp_skills, "
                      "muted, muteTime, muteExpiry, muteReason, muteAuthority, nospam_expiry, nospam_last_chat, xp_saved_at, notes, greeting_audio "
                      "FROM users WHERE id = ? LIMIT 1;";
    sqlite3_stmt* stmt = nullptr;
    
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_int(stmt, 1, id);
    rc = sqlite3_step(stmt);

    if (rc == SQLITE_ROW) {
        data.id = sqlite3_column_int(stmt, 0);
        data.guid = (const char*)sqlite3_column_text(stmt, 1);
        data.level = sqlite3_column_int(stmt, 2);
        data.lastSeen = (time_t)sqlite3_column_int64(stmt, 3);
        
        const char* name = (const char*)sqlite3_column_text(stmt, 4);
        data.name = name ? name : "";
        
        const char* hwid = (const char*)sqlite3_column_text(stmt, 5);
        data.hwid = hwid ? hwid : "";
        
        const char* title = (const char*)sqlite3_column_text(stmt, 6);
        data.title = title ? title : "";
        
        const char* commands = (const char*)sqlite3_column_text(stmt, 7);
        data.commands = commands ? commands : "";
        
        const char* greeting = (const char*)sqlite3_column_text(stmt, 8);
        data.greeting = greeting ? greeting : "";
        const char* audio = reinterpret_cast<const char*>(sqlite3_column_text(stmt, sqlite3_column_count(stmt) - 1));
        data.greetingAudio = audio ? audio : "";
        data.notes = readNotes(stmt, sqlite3_column_count(stmt) - 2);
        
        const char* xp_skills = (const char*)sqlite3_column_text(stmt, 9);
        data.xp_skills = xp_skills ? xp_skills : "";
        
        data.muted = sqlite3_column_int(stmt, 10) != 0;
        data.muteTime = (time_t)sqlite3_column_int64(stmt, 11);
        data.muteExpiry = (time_t)sqlite3_column_int64(stmt, 12);
        
        const char* muteReason = (const char*)sqlite3_column_text(stmt, 13);
        data.muteReason = muteReason ? muteReason : "";
        
        const char* muteAuthority = (const char*)sqlite3_column_text(stmt, 14);
        data.muteAuthority = muteAuthority ? muteAuthority : "";
        data.nospamExpiry = (time_t)sqlite3_column_int64(stmt, 15);
        data.nospamLastChat = (time_t)sqlite3_column_int64(stmt, 16);
        data.xpSavedAt = (time_t)sqlite3_column_int64(stmt, 17);
        
        sqlite3_finalize(stmt);
        return true;
    }

    sqlite3_finalize(stmt);
    return false;
}

///////////////////////////////////////////////////////////////////////////////

bool Database::editUserProfile(const std::string& guid, int level, const std::string* greeting, const std::string* audio, const std::vector<std::string>* notes) {
    if (!isOpen || !db) return false;
    sqlite3_stmt* stmt = nullptr;
    const char* sql = "UPDATE users SET level=coalesce(?1,level), greeting=coalesce(?2,greeting), greeting_audio=coalesce(?4,greeting_audio), notes=coalesce(?5,notes) WHERE guid=?3";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return false;
    std::string packed;
    if (notes) {
        for (const std::string& note : *notes) {
            packed.append(note);
            packed.push_back(0);
        }
    }
    bool ok = (!notes || sqlite3_bind_blob(stmt, 5, packed.c_str(), static_cast<int>(packed.size()), SQLITE_TRANSIENT) == SQLITE_OK) &&
              (level < 0 || sqlite3_bind_int(stmt, 1, level) == SQLITE_OK) &&
              (!greeting || sqlite3_bind_text(stmt, 2, greeting->c_str(), -1, SQLITE_TRANSIENT) == SQLITE_OK) &&
              (!audio || sqlite3_bind_text(stmt, 4, audio->c_str(), -1, SQLITE_TRANSIENT) == SQLITE_OK) &&
              sqlite3_bind_text(stmt, 3, guid.c_str(), -1, SQLITE_TRANSIENT) == SQLITE_OK &&
              sqlite3_step(stmt) == SQLITE_DONE && sqlite3_changes(db) == 1;
    sqlite3_finalize(stmt);
    return ok;
}

bool Database::setLevel(int id, int level) {
    if (!isOpen || !db) return false;

    const char* sql = "UPDATE users SET level = ? WHERE id = ?;";
    sqlite3_stmt* stmt = nullptr;
    
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_int(stmt, 1, level);
    sqlite3_bind_int(stmt, 2, id);
    
    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return rc == SQLITE_DONE;
}

///////////////////////////////////////////////////////////////////////////////

bool Database::updateLastSeen(int id, time_t lastSeen) {
    if (!isOpen || !db) return false;

    const char* sql = "UPDATE users SET lastSeen = ? WHERE id = ?;";
    sqlite3_stmt* stmt = nullptr;
    
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_int64(stmt, 1, (sqlite3_int64)lastSeen);
    sqlite3_bind_int(stmt, 2, id);
    
    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return rc == SQLITE_DONE;
}

///////////////////////////////////////////////////////////////////////////////

bool Database::updateName(int id, const std::string& name) {
    if (!isOpen || !db) return false;

    const char* sql = "UPDATE users SET name = ? WHERE id = ?;";
    sqlite3_stmt* stmt = nullptr;
    
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_text(stmt, 1, name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 2, id);
    
    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return rc == SQLITE_DONE;
}

///////////////////////////////////////////////////////////////////////////////

bool Database::addHwid(int id, const std::string& hwid) {
    if (!isOpen || !db) return false;

    // Get current HWID
    UserData data;
    if (!getUserDataById(id, data)) {
        return false;
    }

    // Check if HWID already exists (exact match or in space-separated list)
    if (!data.hwid.empty()) {
        // Split existing HWIDs by space and check each one
        std::stringstream ss(data.hwid);
        std::string existingHwid;
        while (ss >> existingHwid) {
            if (existingHwid == hwid) {
                // Already exists, no need to add
                return true;
            }
        }
        
        // Not found, append with space separator
        std::string newHwid = data.hwid + " " + hwid;
        
        const char* sql = "UPDATE users SET hwid = ? WHERE id = ?;";
        sqlite3_stmt* stmt = nullptr;
        
        int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
        if (rc != SQLITE_OK) {
            return false;
        }

        sqlite3_bind_text(stmt, 1, newHwid.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 2, id);
        
        rc = sqlite3_step(stmt);
        sqlite3_finalize(stmt);

        return rc == SQLITE_DONE;
    } else {
        // No existing HWID, just set it
        const char* sql = "UPDATE users SET hwid = ? WHERE id = ?;";
        sqlite3_stmt* stmt = nullptr;
        
        int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
        if (rc != SQLITE_OK) {
            return false;
        }

        sqlite3_bind_text(stmt, 1, hwid.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 2, id);
        
        rc = sqlite3_step(stmt);
        sqlite3_finalize(stmt);

        return rc == SQLITE_DONE;
    }
}

///////////////////////////////////////////////////////////////////////////////

bool Database::setXpSkills(int id, const std::string& xpSkills) {
    if (!isOpen || !db) return false;

    const char* sql = "UPDATE users SET xp_skills = ?, xp_saved_at = ? WHERE id = ?;";
    sqlite3_stmt* stmt = nullptr;
    
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_text(stmt, 1, xpSkills.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt, 2, (sqlite3_int64)time(nullptr));
    sqlite3_bind_int(stmt, 3, id);
    
    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return rc == SQLITE_DONE;
}

///////////////////////////////////////////////////////////////////////////////

bool Database::setMuted(int id, bool muted) {
    if (!isOpen || !db) return false;

    const char* sql = "UPDATE users SET muted = ? WHERE id = ?;";
    sqlite3_stmt* stmt = nullptr;
    
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_int(stmt, 1, muted ? 1 : 0);
    sqlite3_bind_int(stmt, 2, id);
    
    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return rc == SQLITE_DONE;
}

///////////////////////////////////////////////////////////////////////////////

bool Database::setMuteData(int userId, bool muted, time_t muteTime, time_t muteExpiry, 
                          const std::string& reason, const std::string& authority) {
    if (!isOpen || !db) return false;

    const char* sql = "UPDATE users SET muted = ?, muteTime = ?, muteExpiry = ?, "
                      "muteReason = ?, muteAuthority = ? WHERE id = ?;";
    sqlite3_stmt* stmt = nullptr;
    
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_int(stmt, 1, muted ? 1 : 0);
    sqlite3_bind_int64(stmt, 2, (sqlite3_int64)muteTime);
    sqlite3_bind_int64(stmt, 3, (sqlite3_int64)muteExpiry);
    sqlite3_bind_text(stmt, 4, reason.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 5, authority.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 6, userId);
    
    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return rc == SQLITE_DONE;
}

///////////////////////////////////////////////////////////////////////////////

bool Database::getUserByGuid(const std::string& guid, UserData& data) {
    // Alias for getUserData for compatibility
    return getUserData(guid, data);
}

///////////////////////////////////////////////////////////////////////////////

// Apply elapsed decay on access. Keep partial intervals when warnings overlap.
bool Database::addWarning(int userId, time_t now, int increment, int decaySeconds, int& points) {
    if (!isOpen || !db || userId <= 0 || increment <= 0 || now <= 0 || !executeSQL("BEGIN IMMEDIATE;"))
        return false;
    sqlite3_stmt* stmt = nullptr;
    bool ok = sqlite3_prepare_v2(db,
        "SELECT COALESCE(w.points,0),COALESCE(w.updated,0) FROM users u "
        "LEFT JOIN warning_levels w ON w.user_id=u.id WHERE u.id=?1",
        -1, &stmt, nullptr) == SQLITE_OK &&
        sqlite3_bind_int(stmt, 1, userId) == SQLITE_OK && sqlite3_step(stmt) == SQLITE_ROW;
    sqlite3_int64 updated = now;
    if (ok) {
        const int old = sqlite3_column_int(stmt, 0);
        const sqlite3_int64 last = sqlite3_column_int64(stmt, 1);
        sqlite3_int64 remaining = old > 0 ? old : 0;
        if (decaySeconds > 0 && last > 0 && last <= updated) {
            const sqlite3_int64 elapsed = (updated - last) / decaySeconds;
            remaining = remaining > elapsed ? remaining - elapsed : 0;
            if (remaining > 0) updated = last + elapsed * decaySeconds;
        }
        points = remaining > INT_MAX - increment ? INT_MAX : static_cast<int>(remaining) + increment;
    }
    sqlite3_finalize(stmt);
    stmt = nullptr;
    if (ok) {
        ok = sqlite3_prepare_v2(db, "INSERT OR REPLACE INTO warning_levels(user_id,points,updated) "
            "VALUES(?1,?2,?3)", -1, &stmt, nullptr) == SQLITE_OK &&
            sqlite3_bind_int(stmt, 1, userId) == SQLITE_OK &&
            sqlite3_bind_int(stmt, 2, points) == SQLITE_OK &&
            sqlite3_bind_int64(stmt, 3, updated) == SQLITE_OK && sqlite3_step(stmt) == SQLITE_DONE;
    }
    sqlite3_finalize(stmt);
    if (ok && executeSQL("COMMIT;")) return true;
    executeSQL("ROLLBACK;");
    return false;
}

bool Database::banUser(const std::string& guid, const std::string& hwid, const std::string& ip,
                       const std::string& name, const std::string& banned_by, 
                       const std::string& reason, time_t expires) {
    if (!isOpen || !db) return false;

    const char* sql = "INSERT INTO bans (guid, hwid, ip, name, banned_by, ban_date, expires, reason) "
                      "VALUES (?, ?, ?, ?, ?, datetime('now'), ?, ?);";
    sqlite3_stmt* stmt = nullptr;
    
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_text(stmt, 1, guid.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, hwid.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, ip.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 5, banned_by.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt, 6, (sqlite3_int64)expires);
    sqlite3_bind_text(stmt, 7, reason.c_str(), -1, SQLITE_TRANSIENT);

    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return rc == SQLITE_DONE;
}

///////////////////////////////////////////////////////////////////////////////

bool Database::isBanned(const std::string& guid, const std::string& hwid, BanData& banData) {
    if (!isOpen || !db) return false;

    // Check for permanent ban or unexpired ban by GUID or HWID
    const char* sql = "SELECT id, name, guid, hwid, ip, banned_by, ban_date, expires, reason "
                      "FROM bans "
                      "WHERE ((guid = ? AND guid <> '') OR (hwid = ? AND hwid <> '')) "
                      "AND (expires = 0 OR expires > ?) "
                      "ORDER BY id DESC LIMIT 1;";
    sqlite3_stmt* stmt = nullptr;
    
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return false;
    }

    time_t now = time(nullptr);
    sqlite3_bind_text(stmt, 1, guid.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, hwid.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt, 3, (sqlite3_int64)now);

    rc = sqlite3_step(stmt);

    if (rc == SQLITE_ROW) {
        banData.id = sqlite3_column_int(stmt, 0);
        
        const char* name = (const char*)sqlite3_column_text(stmt, 1);
        banData.name = name ? name : "";
        
        banData.guid = (const char*)sqlite3_column_text(stmt, 2);
        
        const char* hwid_val = (const char*)sqlite3_column_text(stmt, 3);
        banData.hwid = hwid_val ? hwid_val : "";
        
        const char* ip = (const char*)sqlite3_column_text(stmt, 4);
        banData.ip = ip ? ip : "";
        
        const char* banned_by = (const char*)sqlite3_column_text(stmt, 5);
        banData.banned_by = banned_by ? banned_by : "";
        
        const char* ban_date = (const char*)sqlite3_column_text(stmt, 6);
        banData.ban_date = ban_date ? ban_date : "";
        
        banData.expires = (time_t)sqlite3_column_int64(stmt, 7);
        
        const char* reason = (const char*)sqlite3_column_text(stmt, 8);
        banData.reason = reason ? reason : "";
        
        sqlite3_finalize(stmt);
        return true;
    }

    sqlite3_finalize(stmt);
    return false;
}

///////////////////////////////////////////////////////////////////////////////

bool Database::isIpBanned(const std::string& ip, BanData& banData) {
    if (!isOpen || !db) return false;

    const char* sql = "SELECT id, name, guid, hwid, ip, banned_by, ban_date, expires, reason "
                      "FROM bans "
                      "WHERE ip = ? AND ip <> '' AND (expires = 0 OR expires > ?) "
                      "ORDER BY id DESC LIMIT 1;";
    sqlite3_stmt* stmt = nullptr;
    
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return false;
    }

    time_t now = time(nullptr);
    sqlite3_bind_text(stmt, 1, ip.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt, 2, (sqlite3_int64)now);

    rc = sqlite3_step(stmt);

    if (rc == SQLITE_ROW) {
        banData.id = sqlite3_column_int(stmt, 0);
        
        const char* name = (const char*)sqlite3_column_text(stmt, 1);
        banData.name = name ? name : "";
        
        const char* guid = (const char*)sqlite3_column_text(stmt, 2);
        banData.guid = guid ? guid : "";
        
        const char* hwid = (const char*)sqlite3_column_text(stmt, 3);
        banData.hwid = hwid ? hwid : "";
        
        banData.ip = (const char*)sqlite3_column_text(stmt, 4);
        
        const char* banned_by = (const char*)sqlite3_column_text(stmt, 5);
        banData.banned_by = banned_by ? banned_by : "";
        
        const char* ban_date = (const char*)sqlite3_column_text(stmt, 6);
        banData.ban_date = ban_date ? ban_date : "";
        
        banData.expires = (time_t)sqlite3_column_int64(stmt, 7);
        
        const char* reason = (const char*)sqlite3_column_text(stmt, 8);
        banData.reason = reason ? reason : "";
        
        sqlite3_finalize(stmt);
        return true;
    }

    sqlite3_finalize(stmt);
    return false;
}

///////////////////////////////////////////////////////////////////////////////

bool Database::unbanUser(const std::string& guid) {
    if (!isOpen || !db) return false;

    const char* sql = "DELETE FROM bans WHERE guid = ?;";
    sqlite3_stmt* stmt = nullptr;
    
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_text(stmt, 1, guid.c_str(), -1, SQLITE_TRANSIENT);
    
    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    // Only return true if rows were actually deleted
    return rc == SQLITE_DONE && sqlite3_changes(db) > 0;
}

///////////////////////////////////////////////////////////////////////////////

bool Database::addNameAlias(int userId, const std::string& cleanName, const std::string& name) {
    if (!isOpen || !db) return false;

    const char* sql = "INSERT OR IGNORE INTO names (user_id, clean_name, name) VALUES (?, ?, ?);";
    sqlite3_stmt* stmt = nullptr;
    
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_int(stmt, 1, userId);
    sqlite3_bind_text(stmt, 2, cleanName.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, name.c_str(), -1, SQLITE_TRANSIENT);

    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return rc == SQLITE_DONE;
}

///////////////////////////////////////////////////////////////////////////////

bool Database::levelExists(int level) {
    if (!isOpen || !db) return false;

    const char* sql = "SELECT level FROM levels WHERE level = ? LIMIT 1;";
    sqlite3_stmt* stmt = nullptr;
    
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_int(stmt, 1, level);
    rc = sqlite3_step(stmt);
    
    bool exists = (rc == SQLITE_ROW);
    sqlite3_finalize(stmt);
    
    return exists;
}

///////////////////////////////////////////////////////////////////////////////

bool Database::getMapRecords(const std::string& mapName, MapRecords& records) {
    records = MapRecords();
    if (!isOpen || !db || mapName.empty()) return false;
    sqlite3_stmt* stmt = nullptr;
    const char* sql = "SELECT spree_record, spree_player, spree_date, frag_record, frag_player, frag_date, "
                      "revive_record, revive_player, revive_date "
                      "FROM maps WHERE map_name = ? LIMIT 1;";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return false;
    sqlite3_bind_text(stmt, 1, mapName.c_str(), -1, SQLITE_TRANSIENT);
    const int rc = sqlite3_step(stmt);
    if (rc == SQLITE_ROW) {
        records.spreeRecord = sqlite3_column_int(stmt, 0);
        const char* name = (const char*)sqlite3_column_text(stmt, 1);
        records.spreePlayer = name ? name : "";
        records.spreeDate = (time_t)sqlite3_column_int64(stmt, 2);
        records.fragRecord = sqlite3_column_int(stmt, 3);
        name = (const char*)sqlite3_column_text(stmt, 4);
        records.fragPlayer = name ? name : "";
        records.fragDate = (time_t)sqlite3_column_int64(stmt, 5);
        records.reviveRecord = sqlite3_column_int(stmt, 6);
        name = (const char*)sqlite3_column_text(stmt, 7);
        records.revivePlayer = name ? name : "";
        records.reviveDate = (time_t)sqlite3_column_int64(stmt, 8);
    }
    sqlite3_finalize(stmt);
    return rc == SQLITE_ROW || rc == SQLITE_DONE;
}

bool Database::updateMapRecords(const std::string& mapName, const MapRecords& records, int& changed) {
    changed = 0;
    if (!isOpen || !db || mapName.empty()) return false;
    if (records.spreeRecord <= 0 && records.fragRecord <= 0 && records.reviveRecord <= 0) return true;
    if (!executeSQL("BEGIN IMMEDIATE;")) return false;
    sqlite3_stmt* stmt = nullptr;
    bool ok = sqlite3_prepare_v2(db, "INSERT OR IGNORE INTO maps(map_name) VALUES(?);", -1, &stmt, nullptr) == SQLITE_OK;
    if (ok) {
        ok = sqlite3_bind_text(stmt, 1, mapName.c_str(), -1, SQLITE_TRANSIENT) == SQLITE_OK &&
             sqlite3_step(stmt) == SQLITE_DONE;
    }
    sqlite3_finalize(stmt);
    struct Update {
        int value;
        const std::string& holder;
        time_t date;
        int flag;
        const char* sql;
    };
    const Update updates[] = {
        {records.spreeRecord, records.spreePlayer, records.spreeDate, 1,
         "UPDATE maps SET spree_record=?1, spree_player=?2, spree_date=?3 WHERE map_name=?4 AND COALESCE(spree_record,0)<?1;"},
        {records.fragRecord, records.fragPlayer, records.fragDate, 2,
         "UPDATE maps SET frag_record=?1, frag_player=?2, frag_date=?3 WHERE map_name=?4 AND COALESCE(frag_record,0)<?1;"},
        {records.reviveRecord, records.revivePlayer, records.reviveDate, 4,
         "UPDATE maps SET revive_record=?1, revive_player=?2, revive_date=?3 WHERE map_name=?4 AND COALESCE(revive_record,0)<?1;"}
    };
    for (const Update& update : updates) {
        if (!ok) break;
        if (update.value <= 0) continue;
        stmt = nullptr;
        ok = sqlite3_prepare_v2(db, update.sql, -1, &stmt, nullptr) == SQLITE_OK;
        if (ok) {
            ok = sqlite3_bind_int(stmt, 1, update.value) == SQLITE_OK &&
                 sqlite3_bind_text(stmt, 2, update.holder.c_str(), -1, SQLITE_TRANSIENT) == SQLITE_OK &&
                 sqlite3_bind_int64(stmt, 3, (sqlite3_int64)update.date) == SQLITE_OK &&
                 sqlite3_bind_text(stmt, 4, mapName.c_str(), -1, SQLITE_TRANSIENT) == SQLITE_OK &&
                 sqlite3_step(stmt) == SQLITE_DONE;
            if (ok && sqlite3_changes(db)) changed |= update.flag;
        }
        sqlite3_finalize(stmt);
    }
    if (ok && executeSQL("COMMIT;")) return true;
    executeSQL("ROLLBACK;");
    changed = 0;
    return false;
}

bool Database::updateMapSpreeRecord(const std::string& mapName, int spreeRecord,
                                   const std::string& spreePlayer, time_t spreeDate) {
    if (!isOpen || !db || mapName.empty()) return false;
    if (spreeRecord <= 0) return true;
    // This entry point imports legacy map.db values. A reset must survive reloads,
    // including DELETEALL before a previously unseen legacy map is loaded.
    const char* sql =
        "INSERT INTO maps(map_name, spree_record, spree_player, spree_date) "
        "SELECT ?1,?2,?3,?4 WHERE NOT EXISTS "
        "(SELECT 1 FROM map_record_resets WHERE map_name IN ('',?1)) "
        "ON CONFLICT(map_name) DO UPDATE SET spree_record=?2,spree_player=?3,spree_date=?4 "
        "WHERE COALESCE(maps.spree_record,0)<?2;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return false;
    bool ok = sqlite3_bind_text(stmt, 1, mapName.c_str(), -1, SQLITE_TRANSIENT) == SQLITE_OK &&
              sqlite3_bind_int(stmt, 2, spreeRecord) == SQLITE_OK &&
              sqlite3_bind_text(stmt, 3, spreePlayer.c_str(), -1, SQLITE_TRANSIENT) == SQLITE_OK &&
              sqlite3_bind_int64(stmt, 4, spreeDate) == SQLITE_OK && sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return ok;
}

bool Database::clearMapRecords(const char* mapName) {
    if (!isOpen || !db || (mapName && !*mapName) || !executeSQL("BEGIN IMMEDIATE;")) return false;
    const char* statements[] = {
        "INSERT OR IGNORE INTO map_record_resets(map_name) VALUES(COALESCE(?1,''));",
        "DELETE FROM maps WHERE ?1 IS NULL OR map_name=?1 COLLATE NOCASE;"
    };
    for (const char* sql : statements) {
        sqlite3_stmt* stmt = nullptr;
        bool ok = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK &&
                  sqlite3_bind_text(stmt, 1, mapName, -1, SQLITE_TRANSIENT) == SQLITE_OK &&
                  sqlite3_step(stmt) == SQLITE_DONE;
        sqlite3_finalize(stmt);
        if (!ok) {
            executeSQL("ROLLBACK;");
            return false;
        }
    }
    if (executeSQL("COMMIT;")) return true;
    executeSQL("ROLLBACK;");
    return false;
}

bool Database::setNospamExpiry(int userId, time_t expiry) {
    if (!isOpen || !db || userId <= 0 || expiry < (time_t)-1) return false;
    sqlite3_stmt* stmt = nullptr;
    const char* sql = "UPDATE users SET nospam_expiry=?, nospam_last_chat=0 WHERE id=?;";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return false;
    const bool ok = sqlite3_bind_int64(stmt, 1, (sqlite3_int64)expiry) == SQLITE_OK &&
                    sqlite3_bind_int(stmt, 2, userId) == SQLITE_OK &&
                    sqlite3_step(stmt) == SQLITE_DONE && sqlite3_changes(db) > 0;
    sqlite3_finalize(stmt);
    return ok;
}

bool Database::setNospamLastChat(int userId, time_t lastChat) {
    if (!isOpen || !db || userId <= 0 || lastChat < 0) return false;
    sqlite3_stmt* stmt = nullptr;
    const char* sql = "UPDATE users SET nospam_last_chat=?1 WHERE id=?2 "
                      "AND (nospam_expiry=-1 OR nospam_expiry>?1) "
                      "AND (COALESCE(nospam_last_chat,0)=0 OR nospam_last_chat<=?1-60);";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return false;
    const bool ok = sqlite3_bind_int64(stmt, 1, (sqlite3_int64)lastChat) == SQLITE_OK &&
                    sqlite3_bind_int(stmt, 2, userId) == SQLITE_OK &&
                    sqlite3_step(stmt) == SQLITE_DONE && sqlite3_changes(db) > 0;
    sqlite3_finalize(stmt);
    return ok;
}

///////////////////////////////////////////////////////////////////////////////

bool Database::unbanById(int banId) {
    if (!isOpen || !db) return false;

    const char* sql = "DELETE FROM bans WHERE id = ?;";
    sqlite3_stmt* stmt = nullptr;
    
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_int(stmt, 1, banId);
    
    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    // Only return true if rows were actually deleted
    return rc == SQLITE_DONE && sqlite3_changes(db) > 0;
}

///////////////////////////////////////////////////////////////////////////////

bool Database::getBanList(std::vector<BanData>& bans, const std::string& name, const std::string& banner,
                    const std::string& reason, int startId, int limit, long long offset,
                    time_t now, int& total, int& expired) {
    bans.clear();
    total = expired = 0;
    if (!isOpen || !db) return false;

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db, "SELECT count(*) FROM bans WHERE expires<>0 AND expires<?;", -1, &stmt, nullptr) != SQLITE_OK)
        return false;
    bool ok = sqlite3_bind_int64(stmt, 1, now) == SQLITE_OK && sqlite3_step(stmt) == SQLITE_ROW;
    if (ok) expired = sqlite3_column_int(stmt, 0);
    sqlite3_finalize(stmt);
    if (!ok) return false;

    const char* sql = "SELECT id,name,banned_by,ban_date,expires,count(*) OVER() FROM bans "
        "WHERE (expires=0 OR expires>=?1) AND (?2=0 OR id<=?2) "
        "AND (?3='' OR instr(lower(name),lower(?3))>0) "
        "AND (?4='' OR instr(lower(banned_by),lower(?4))>0) "
        "AND (?5='' OR instr(lower(reason),lower(?5))>0) "
        "ORDER BY id DESC LIMIT ?6 OFFSET ?7;";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return false;
    ok = sqlite3_bind_int64(stmt, 1, now) == SQLITE_OK && sqlite3_bind_int(stmt, 2, startId) == SQLITE_OK &&
        sqlite3_bind_text(stmt, 3, name.c_str(), -1, SQLITE_TRANSIENT) == SQLITE_OK &&
        sqlite3_bind_text(stmt, 4, banner.c_str(), -1, SQLITE_TRANSIENT) == SQLITE_OK &&
        sqlite3_bind_text(stmt, 5, reason.c_str(), -1, SQLITE_TRANSIENT) == SQLITE_OK &&
        sqlite3_bind_int(stmt, 6, limit) == SQLITE_OK && sqlite3_bind_int64(stmt, 7, offset) == SQLITE_OK;
    if (ok) {
        int rc;
        while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
            BanData ban{};
            ban.id = sqlite3_column_int(stmt, 0);
            const auto column = [stmt](int n) {
                const char* value = reinterpret_cast<const char*>(sqlite3_column_text(stmt, n));
                return value ? value : "";
            };
            ban.name = column(1);
            ban.banned_by = column(2);
            ban.ban_date = column(3);
            ban.expires = static_cast<time_t>(sqlite3_column_int64(stmt, 4));
            total = sqlite3_column_int(stmt, 5);
            bans.push_back(ban);
        }
        ok = rc == SQLITE_DONE;
    }
    sqlite3_finalize(stmt);
    return ok;
}

///////////////////////////////////////////////////////////////////////////////

int Database::getBanCount() {
    if (!isOpen || !db) return 0;

    const char* sql = "SELECT COUNT(*) FROM bans;";
    sqlite3_stmt* stmt = nullptr;
    
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return 0;
    }

    int count = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        count = sqlite3_column_int(stmt, 0);
    }

    sqlite3_finalize(stmt);
    return count;
}

///////////////////////////////////////////////////////////////////////////////

bool Database::saveConnectionAddress(int id, const std::string& ip, const std::string& mac) {
    if (!isOpen || !db) return false;
    // Retain the authenticated host without its ephemeral UDP port.
    std::string host = ip;
    const size_t colon = host.find(':');
    if (!host.empty() && host[0] == '[' && host.find(']') != std::string::npos)
        host = host.substr(1, host.find(']') - 1);
    else if (colon != std::string::npos && colon == host.rfind(':'))
        host.resize(colon);
    sqlite3_stmt* stmt = nullptr;
    const char* sql = "UPDATE users SET last_ip=NULLIF(?1,''), last_mac=NULLIF(?2,'') WHERE id=?3;";
    const bool ok = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK &&
        sqlite3_bind_text(stmt, 1, host.c_str(), -1, SQLITE_TRANSIENT) == SQLITE_OK &&
        sqlite3_bind_text(stmt, 2, mac.c_str(), -1, SQLITE_TRANSIENT) == SQLITE_OK &&
        sqlite3_bind_int(stmt, 3, id) == SQLITE_OK && sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return ok;
}

bool Database::getUserList(std::vector<UserData>& users, const std::string& name, int level,
                           const std::string& ip, const std::string& mac, int limit, long long offset, int& total) {
    users.clear();
    total = 0;
    if (!isOpen || !db) return false;
    const char* sql = "SELECT id,level,lastSeen,name,count(*) OVER() FROM users WHERE "
        "(?1='' OR instr(lower(name),lower(?1))>0) AND (?2<0 OR level=?2) AND "
        "(?3='' OR instr(lower(last_ip),lower(?3))>0) AND (?4='' OR instr(lower(last_mac),lower(?4))>0) "
        "ORDER BY lastSeen DESC,id DESC LIMIT ?5 OFFSET ?6;";
    sqlite3_stmt* stmt = nullptr;
    bool ok = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK &&
        sqlite3_bind_text(stmt, 1, name.c_str(), -1, SQLITE_TRANSIENT) == SQLITE_OK &&
        sqlite3_bind_int(stmt, 2, level) == SQLITE_OK &&
        sqlite3_bind_text(stmt, 3, ip.c_str(), -1, SQLITE_TRANSIENT) == SQLITE_OK &&
        sqlite3_bind_text(stmt, 4, mac.c_str(), -1, SQLITE_TRANSIENT) == SQLITE_OK &&
        sqlite3_bind_int(stmt, 5, limit) == SQLITE_OK && sqlite3_bind_int64(stmt, 6, offset) == SQLITE_OK;
    if (ok) {
        int rc;
        while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
            total = sqlite3_column_int(stmt, 4);
            UserData user{};
            user.id = sqlite3_column_int(stmt, 0);
            user.level = sqlite3_column_int(stmt, 1);
            user.lastSeen = static_cast<time_t>(sqlite3_column_int64(stmt, 2));
            const char* text = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
            if (text) user.name = text;
            users.push_back(user);
        }
        ok = rc == SQLITE_DONE;
    }
    sqlite3_finalize(stmt);
    return ok;
}

///////////////////////////////////////////////////////////////////////////////

bool Database::searchUsersByName(const std::string& name, std::vector<UserData>& users) {
    if (!isOpen || !db) return false;

    users.clear();
    
    const char* sql = "SELECT id, guid, level, lastSeen, name, hwid, title, commands, greeting, xp_skills, muted, notes, greeting_audio "
                      "FROM users WHERE name LIKE ? ESCAPE '\\' ORDER BY lastSeen DESC;";
    sqlite3_stmt* stmt = nullptr;
    
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return false;
    }

    // Escape SQL LIKE wildcards in the search pattern
    std::string escapedName;
    for (std::string::const_iterator it = name.begin(); it != name.end(); ++it) {
        if (*it == '%' || *it == '_') {
            escapedName += '\\';
        }
        escapedName += *it;
    }
    std::string pattern = "%" + escapedName + "%";
    sqlite3_bind_text(stmt, 1, pattern.c_str(), -1, SQLITE_TRANSIENT);

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        UserData data;
        data.id = sqlite3_column_int(stmt, 0);
        
        const char* guid = (const char*)sqlite3_column_text(stmt, 1);
        data.guid = guid ? guid : "";
        
        data.level = sqlite3_column_int(stmt, 2);
        data.lastSeen = (time_t)sqlite3_column_int64(stmt, 3);
        
        const char* name_col = (const char*)sqlite3_column_text(stmt, 4);
        data.name = name_col ? name_col : "";
        
        const char* hwid = (const char*)sqlite3_column_text(stmt, 5);
        data.hwid = hwid ? hwid : "";
        
        const char* title = (const char*)sqlite3_column_text(stmt, 6);
        data.title = title ? title : "";
        
        const char* commands = (const char*)sqlite3_column_text(stmt, 7);
        data.commands = commands ? commands : "";
        
        const char* greeting = (const char*)sqlite3_column_text(stmt, 8);
        data.greeting = greeting ? greeting : "";
        const char* audio = reinterpret_cast<const char*>(sqlite3_column_text(stmt, sqlite3_column_count(stmt) - 1));
        data.greetingAudio = audio ? audio : "";
        data.notes = readNotes(stmt, sqlite3_column_count(stmt) - 2);
        
        const char* xp_skills = (const char*)sqlite3_column_text(stmt, 9);
        data.xp_skills = xp_skills ? xp_skills : "";
        
        data.muted = sqlite3_column_int(stmt, 10) != 0;
        
        users.push_back(data);
    }

    sqlite3_finalize(stmt);
    return true;
}

///////////////////////////////////////////////////////////////////////////////

// Resolve only an exact stored account name. A duplicate requires the recipient's account ID.
bool Database::mailRecipient(const std::string &name, int &id) {
    id = -1;
    sqlite3_stmt *stmt = nullptr;
    if (!isOpen || sqlite3_prepare_v2(db, "SELECT id FROM users WHERE name=? COLLATE NOCASE LIMIT 2", -1, &stmt, nullptr) != SQLITE_OK)
        return false;
    sqlite3_bind_text(stmt, 1, name.c_str(), -1, SQLITE_TRANSIENT);
    int rc = sqlite3_step(stmt);
    if (rc == SQLITE_ROW) {
        id = sqlite3_column_int(stmt, 0);
        rc = sqlite3_step(stmt);
        if (rc == SQLITE_ROW) id = -1;
    }
    sqlite3_finalize(stmt);
    return rc == SQLITE_DONE || rc == SQLITE_ROW;
}

bool Database::sendMail(int from, int to, const std::string &body) {
    sqlite3_stmt *stmt = nullptr;
    const char *sql = "INSERT INTO player_mail(sender,recipient,sent,sender_name,body) "
                      "SELECT s.id,r.id,?,COALESCE(s.name,''),? FROM users s,users r WHERE s.id=? AND r.id=? "
                      "AND (SELECT count(*) FROM player_mail WHERE recipient=r.id)<100";
    if (!isOpen || sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return false;
    sqlite3_bind_int64(stmt, 1, time(nullptr));
    sqlite3_bind_text(stmt, 2, body.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 3, from);
    sqlite3_bind_int(stmt, 4, to);
    const bool ok = sqlite3_step(stmt) == SQLITE_DONE && sqlite3_changes(db) == 1;
    sqlite3_finalize(stmt);
    return ok;
}

bool Database::inbox(int to, int before, std::vector<MailEntry> &page) {
    page.clear();
    sqlite3_stmt *stmt = nullptr;
    const char *sql = "SELECT id,sender,sent,sender_name,body FROM player_mail "
                      "WHERE recipient=? AND (?=0 OR id<?) ORDER BY id DESC LIMIT 6";
    if (!isOpen || sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return false;
    sqlite3_bind_int(stmt, 1, to);
    sqlite3_bind_int(stmt, 2, before);
    sqlite3_bind_int(stmt, 3, before);
    int rc;
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
        MailEntry row;
        row.id = sqlite3_column_int(stmt, 0);
        row.sender = sqlite3_column_int(stmt, 1);
        row.sent = static_cast<time_t>(sqlite3_column_int64(stmt, 2));
        row.name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        row.body = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
        page.push_back(row);
    }
    sqlite3_finalize(stmt);
    return rc == SQLITE_DONE;
}

bool Database::deleteMail(int to, int id) {
    sqlite3_stmt *stmt = nullptr;
    if (!isOpen || sqlite3_prepare_v2(db, "DELETE FROM player_mail WHERE recipient=? AND id=?", -1, &stmt, nullptr) != SQLITE_OK)
        return false;
    sqlite3_bind_int(stmt, 1, to);
    sqlite3_bind_int(stmt, 2, id);
    const bool ok = sqlite3_step(stmt) == SQLITE_DONE && sqlite3_changes(db) == 1;
    sqlite3_finalize(stmt);
    return ok;
}

bool Database::addPlayerTotals(int id, const PlayerTotals &delta) {
    sqlite3_stmt *stmt = nullptr;
    const char *sql = "INSERT INTO player_totals SELECT id,?,?,?,?,? FROM users WHERE id=? "
                      "ON CONFLICT(user_id) DO UPDATE SET kills=kills+excluded.kills,deaths=deaths+excluded.deaths,"
                      "head_hits=head_hits+excluded.head_hits,other_hits=other_hits+excluded.other_hits,"
                      "best_spree=max(best_spree,excluded.best_spree)";
    if (!isOpen || sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return false;
    sqlite3_bind_int64(stmt, 1, delta.kills);
    sqlite3_bind_int64(stmt, 2, delta.deaths);
    sqlite3_bind_int64(stmt, 3, delta.headHits);
    sqlite3_bind_int64(stmt, 4, delta.otherHits);
    sqlite3_bind_int64(stmt, 5, delta.bestSpree);
    sqlite3_bind_int(stmt, 6, id);
    const int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    return rc == SQLITE_DONE;
}

bool Database::readPlayerTotals(int id, PlayerTotals &result) {
    sqlite3_stmt *stmt = nullptr;
    const char *sql = "SELECT kills,deaths,head_hits,other_hits,best_spree FROM player_totals WHERE user_id=?";
    if (!isOpen || sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return false;
    sqlite3_bind_int(stmt, 1, id);
    const int rc = sqlite3_step(stmt);
    result = PlayerTotals();
    if (rc == SQLITE_ROW) {
        result.kills = sqlite3_column_int64(stmt, 0);
        result.deaths = sqlite3_column_int64(stmt, 1);
        result.headHits = sqlite3_column_int64(stmt, 2);
        result.otherHits = sqlite3_column_int64(stmt, 3);
        result.bestSpree = sqlite3_column_int64(stmt, 4);
    }
    sqlite3_finalize(stmt);
    return rc == SQLITE_ROW || rc == SQLITE_DONE;
}

bool Database::deleteUser(int id) {
    if (!isOpen || !db) return false;

    const char* sql = "DELETE FROM users WHERE id = ?;";
    sqlite3_stmt* stmt = nullptr;
    
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_int(stmt, 1, id);
    
    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return rc == SQLITE_DONE;
}

///////////////////////////////////////////////////////////////////////////////

bool Database::deleteUserByGuid(const std::string& guid) {
    if (!isOpen || !db) return false;

    const char* sql = "DELETE FROM users WHERE guid = ?;";
    sqlite3_stmt* stmt = nullptr;
    
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_text(stmt, 1, guid.c_str(), -1, SQLITE_TRANSIENT);
    
    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return rc == SQLITE_DONE;
}

///////////////////////////////////////////////////////////////////////////////

int Database::getUserCount() {
    if (!isOpen || !db) return 0;

    const char* sql = "SELECT COUNT(*) FROM users;";
    sqlite3_stmt* stmt = nullptr;
    
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return 0;
    }

    int count = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        count = sqlite3_column_int(stmt, 0);
    }

    sqlite3_finalize(stmt);
    return count;
}

///////////////////////////////////////////////////////////////////////////////

bool Database::resetAllXp() {
    if (!isOpen || !db) return false;

    const char* sql = "UPDATE users SET xp_skills = NULL, xp_saved_at = NULL;";
    return executeSQL(sql);
}

bool Database::startXpCycleMap(int length, bool allowReset, int& completed, bool& reset) {
    completed = 0;
    reset = false;
    if (!executeSQL("BEGIN;")) return false;
    sqlite3_stmt* statement = nullptr;
    bool ok = sqlite3_prepare_v2(db, "SELECT completed,reset_due FROM map_xp_cycle WHERE id=1;",
                                 -1, &statement, nullptr) == SQLITE_OK;
    int count = 0;
    bool due = false;
    if (ok) {
        const int rc = sqlite3_step(statement);
        if (rc == SQLITE_ROW) {
            const sqlite3_int64 value = sqlite3_column_int64(statement, 0);
            const sqlite3_int64 pending = sqlite3_column_int64(statement, 1);
            ok = sqlite3_column_type(statement, 0) == SQLITE_INTEGER && value >= 0 && value <= INT_MAX &&
                 sqlite3_column_type(statement, 1) == SQLITE_INTEGER &&
                 (pending == 0 || (pending == 1 && value == 0));
            if (ok) {
                count = static_cast<int>(value);
                due = pending == 1;
            }
        } else {
            ok = rc == SQLITE_DONE;
        }
    }
    sqlite3_finalize(statement);
    const bool clearXp = due && length > 0 && allowReset;
    if (ok && clearXp) ok = resetAllXp();
    if (ok && (due || (length <= 0 && count > 0))) {
        ok = executeSQL("DELETE FROM map_xp_cycle WHERE id=1;");
        count = 0;
    }
    if (!ok || !executeSQL("COMMIT;")) {
        executeSQL("ROLLBACK;");
        return false;
    }
    completed = count;
    reset = clearXp;
    return true;
}

bool Database::finishXpCycleMap(int length, bool allowReset) {
    if (!isOpen || !db || length <= 0) return false;
    // Queue the reset until the destination map starts. Clients may still back up
    // their previous XP while the outgoing map writes its sessions and shuts down.
    const char* sql =
        "INSERT INTO map_xp_cycle(id,completed,reset_due) VALUES(1,CASE WHEN ?1=1 THEN 0 ELSE 1 END,"
        "CASE WHEN ?1=1 THEN ?2 ELSE 0 END) "
        "ON CONFLICT(id) DO UPDATE SET completed=CASE WHEN completed>=?1-1 THEN 0 ELSE completed+1 END,"
        "reset_due=CASE WHEN completed>=?1-1 THEN ?2 ELSE 0 END WHERE reset_due=0;";
    sqlite3_stmt* statement = nullptr;
    const bool ok = sqlite3_prepare_v2(db, sql, -1, &statement, nullptr) == SQLITE_OK &&
                    sqlite3_bind_int(statement, 1, length) == SQLITE_OK &&
                    sqlite3_bind_int(statement, 2, allowReset ? 1 : 0) == SQLITE_OK &&
                    sqlite3_step(statement) == SQLITE_DONE;
    sqlite3_finalize(statement);
    return ok;
}

///////////////////////////////////////////////////////////////////////////////

bool Database::getOrCreateUser(const std::string& guid, const std::string& name, UserData& data) {
    if (!isOpen || !db) return false;

    // First try to get existing user
    if (getUserData(guid, data)) {
        return true;
    }

    // User doesn't exist, create new one
    if (!addUser(guid, "", name)) {
        return false;
    }

    // Now fetch the newly created user
    return getUserData(guid, data);
}

///////////////////////////////////////////////////////////////////////////////

bool Database::migrateLevel(int fromLevel, int toLevel, std::vector<std::string>& migratedGuids) {
    migratedGuids.clear();
    if (!isOpen || !db || fromLevel == toLevel) return false;
    if (!executeSQL("BEGIN IMMEDIATE;")) return false;

    // RETURNING binds the affected identities and count to the same atomic update.
    const char* sql = "UPDATE users SET level = ? WHERE level = ? RETURNING guid;";
    sqlite3_stmt* stmt = nullptr;
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    if (rc == SQLITE_OK) rc = sqlite3_bind_int(stmt, 1, toLevel);
    if (rc == SQLITE_OK) rc = sqlite3_bind_int(stmt, 2, fromLevel);
    std::vector<std::string> changed;
    if (rc == SQLITE_OK) {
        while ((rc = sqlite3_step(stmt)) == SQLITE_ROW)
            changed.emplace_back(reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0)));
    }
    const int finished = sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE || finished != SQLITE_OK) {
        G_Printf("SQLite: unable to migrate admin level %d to %d: %s\n", fromLevel, toLevel, sqlite3_errmsg(db));
        executeSQL("ROLLBACK;");
        return false;
    }
    // A site-specific trigger can ignore a row without returning an SQL error.
    // Never delete its level definition while an account still references it.
    stmt = nullptr;
    rc = sqlite3_prepare_v2(db, "SELECT 1 FROM users WHERE level = ? LIMIT 1;", -1, &stmt, nullptr);
    if (rc == SQLITE_OK) rc = sqlite3_bind_int(stmt, 1, fromLevel);
    if (rc == SQLITE_OK) rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE || !executeSQL("COMMIT;")) {
        executeSQL("ROLLBACK;");
        return false;
    }
    migratedGuids.swap(changed);
    return true;
}

///////////////////////////////////////////////////////////////////////////////

int Database::importFromLegacyUserDB() {
    if (!isOpen || !db) return 0;

    G_Printf("^3[SQLite] Legacy UserDB migration is no longer supported.\n");
    G_Printf("^3[SQLite] The legacy user.db system has been removed.\n");
    G_Printf("^3[SQLite] All user data should now be managed through xmod.db.\n");
    
    return 0;
}

///////////////////////////////////////////////////////////////////////////////

} // namespace xmod
