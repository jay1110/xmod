#include <bgame/impl.h>
#include <game/UserManager.h>
#include <game/xmod_database.h>
#include <game/xmod_globals.h>

///////////////////////////////////////////////////////////////////////////////

UserManager::UserManager()
{
}

///////////////////////////////////////////////////////////////////////////////

UserManager::~UserManager()
{
}

///////////////////////////////////////////////////////////////////////////////

User&
UserManager::fetchByKey(const std::string& guid, std::string& err, bool create)
{
    if (guid.length() != 40) {
        err = "length must be 40 chars";
        return User::BAD;
    }

    std::string key = guid;
    str::toLower(key);

    mapGUID_t::iterator found = _mapGUID.find(key);
    if (found != _mapGUID.end())
        return found->second;

    if (!create) {
        err = "not found";
        return User::BAD;
    }

    // create
    User& user = _mapGUID[key];
    user = User::DEFAULT;  // inherit default values
    user._guid = key;      // assign correct key

    return user;
}

///////////////////////////////////////////////////////////////////////////////

void
UserManager::remove(User& obj)
{
    _mapGUID.erase(obj._guid);
}

///////////////////////////////////////////////////////////////////////////////

User&
UserManager::fetchByID(const std::string& id, std::string& err)
{
    const std::string::size_type idlen = id.length();
    if (idlen < 8) {
        err = "must be at least 8 chars long";
        return User::BAD;
    }
    if (idlen > 40) {
        err = "exceeds maximum of 40 chars";
        return User::BAD;
    }

    const std::string::size_type foundpos = 40 - idlen;

    std::string lid = id;
    str::toLower(lid);

    int count = 0;
    User* found = NULL;
    const mapGUID_t::iterator max = _mapGUID.end();
    for (mapGUID_t::iterator it = _mapGUID.begin(); it != max; it++) {
        User& user = it->second;
        if (user.guid.rfind(lid) == foundpos) {
            found = &user;
            count++;
        }
    }

    auto* database = xmod::g_database;
    if (database && database->isOpened() && count <= 1) {
        std::vector<std::string> matches;
        if (!database->findAccountGuids(lid, matches)) {
            err = "account lookup failed";
            return User::BAD;
        }
        if (!matches.empty()) {
            std::string key = matches.front();
            str::toLower(key);
            if (matches.size() > 1 || (found && found->guid != key)) {
                err = "ambiguous";
                return User::BAD;
            }
            if (!found) {
                xmod::UserData data{};
                if (!database->getUserData(matches.front(), data)) {
                    err = "account lookup failed";
                    return User::BAD;
                }
                User& user = fetchByKey(key, err, true);
                if (user.isNull()) return user;
                user.name = user.namex = data.name;
                user.authLevel = data.level;
                user.timestamp = data.lastSeen;
                user.greetingText = data.greeting;
                user.greetingAudio = data.greetingAudio;
                user.notes = data.notes;
                user.muted = data.muted;
                user.muteTime = data.muteTime;
                user.muteExpiry = data.muteExpiry;
                user.muteReason = data.muteReason;
                user.muteAuthority = user.muteAuthorityx = data.muteAuthority;
                if (!data.hwid.empty()) user.hwids.push_back(data.hwid);
                return user;
            }
        }
    }

    if (count == 0) {
        err = "not found";
        return User::BAD;
    }
    else if (count == 1) {
        return *found;
    }
    else {
        err = "ambiguous";
        return User::BAD;
    }
}

///////////////////////////////////////////////////////////////////////////////

UserManager userManager;
User* connectedUsers[MAX_CLIENTS];
