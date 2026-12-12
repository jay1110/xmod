#include <bgame/impl.h>
#include <game/xmod_globals.h>

namespace cmd {

///////////////////////////////////////////////////////////////////////////////

UserList::UserList()
    : AbstractBuiltin( "userlist" )
{
    __usage << xvalue( "!" + _name )
           << ' ' << _ovalue( "[-]name NAME | [-]level LEVEL | [-]ip IP | [-]mac MAC" ) << ' ' << _ovalue( "PAGE" );

    __descr << "List users in database.";
}

///////////////////////////////////////////////////////////////////////////////

UserList::~UserList()
{
}

///////////////////////////////////////////////////////////////////////////////

AbstractCommand::PostAction
UserList::doExecute( Context& txt )
{
    if (!::xmod::g_database || !::xmod::g_database->isOpened()) {
        txt._ebuf << "Database not available.";
        return PA_ERROR;
    }

    string name, ip, mac;
    int level = -1, page = 1;
    Args filters(1, _name);
    for (size_t i = 1; i < txt._args.size(); ++i) {
        string key = txt._args[i];
        if (i + 1 == txt._args.size() && Page::number(key, page)) {
            if (page == 0) return PA_USAGE;
            break;
        }
        if (++i == txt._args.size()) return PA_USAGE;
        const string& value = txt._args[i];
        str::toLower(key);
        if (!key.empty() && key[0] == '-') key.erase(0, 1);
        if (key == "page") {
            if (!Page::number(value, page) || !page) return PA_USAGE;
            continue;
        }
        if (key == "name") name = value;
        else if (key == "ip") ip = value;
        else if (key == "mac") mac = value;
        else if (key == "level") {
            if (!Page::number(value, level)) return PA_USAGE;
        } else return PA_USAGE;
        filters.push_back(key);
        filters.push_back(value);
    }

    std::vector<::xmod::UserData> users;
    const int rows = Page::maxLines - 1;
    int total;
    Page::reset(txt._client);
    if (!::xmod::g_database->getUserList(users, name, level, ip, mac, rows, (page - 1LL) * rows, total)) {
        txt._ebuf << "Could not read the user database.";
        return PA_ERROR;
    }
    if (users.empty()) {
        txt._ebuf << (page > 1 ? "No users on this page." : "No matching users.");
        return PA_ERROR;
    }

    InlineText cID    = xheader;
    InlineText cName  = xheader;
    InlineText cLevel = xheader;
    InlineText cWhen  = xheader;

    cID.flags    |= ios::left;
    cName.flags  |= ios::left;
    cLevel.flags |= ios::left;
    cWhen.flags  |= ios::left;

    cID.width    = 8;
    cName.width  = 25;
    cLevel.width = 18;

    cName.prefixOutside  = ' ';
    cLevel.prefixOutside = ' ';
    cWhen.prefixOutside  = ' ';

    Buffer buf;
    buf << cID    ( "ID" )
        << cName  ( "NAME" )
        << cLevel ( "LEVEL" )
        << cWhen  ( "SEEN" );

    cID.color    = xcnone;
    cName.color  = xcnone;
    cLevel.color = xcnone;
    cWhen.color  = xcnone;

    string tmp;

    for (const auto& user : users) {
        buf << '\n'
            << cID    ( user.id )
            << cName  ( user.name );

        string err;
        Level& lev = levelDB.fetchByKey( user.level, err );
        if (lev.namex.empty())
            buf << cLevel( user.level );
        else
            buf << cLevel( str::etAlignLeft( lev.namex, cLevel.width, tmp ));

        char ftbuf[32] = {};
        const tm* seen = localtime(&user.lastSeen);
        buf << cWhen(seen && strftime(ftbuf, sizeof(ftbuf), "%a %b %d %H:%M:%S", seen) ? ftbuf : "unknown");
    }

    Page::listPage(txt._client, buf, this, filters, page, total);
    return PA_NONE;
}

///////////////////////////////////////////////////////////////////////////////

} // namespace cmd
