#include <bgame/impl.h>
#include <game/xmod_globals.h>

namespace cmd {

///////////////////////////////////////////////////////////////////////////////

BanList::BanList()
    : AbstractBuiltin( "banlist" )
{
    __usage << xvalue( "!" + _name )
            << ' ' << _ovalue( "START_ID" ) << ' ' << _ovalue( "-page NUM" ) << ' ' << _ovalue( "-name NAME" ) << ' ' << _ovalue( "-banner ADMIN" ) << ' ' << _ovalue( "-reason TEXT" );

    __descr << "List banned users.";
}

///////////////////////////////////////////////////////////////////////////////

BanList::~BanList()
{
}

///////////////////////////////////////////////////////////////////////////////

AbstractCommand::PostAction
BanList::doExecute( Context& txt )
{
    if (!::xmod::g_database || !::xmod::g_database->isOpened()) {
        txt._ebuf << "Database not available.";
        return PA_ERROR;
    }

    string name, banner, reason;
    int page = 1, startId = 0;
    Args filters(1, _name);
    for (size_t i = 1; i < txt._args.size(); ++i) {
        string key = txt._args[i];
        if (i == 1 && Page::number(key, startId)) {
            filters.push_back(key);
            continue;
        }
        if (++i == txt._args.size()) return PA_USAGE;
        const string& value = txt._args[i];
        str::toLower(key);
        if (!key.empty() && key[0] == '-') key.erase(0, 1);
        if (key == "page") {
            if (!Page::number(value, page) || !page) return PA_USAGE;
            continue;
        }
        if (key == "name" || key == "find") name = value;
        else if (key == "banner") banner = value;
        else if (key == "reason") reason = value;
        else return PA_USAGE;
        filters.push_back(key);
        filters.push_back(value);
    }

    const time_t now = time(nullptr);
    std::vector<::xmod::BanData> bans;
    int total, numExpired;
    const int rows = Page::maxLines - 1;
    Page::reset(txt._client);
    if (!::xmod::g_database->getBanList(bans, name, banner, reason, startId, rows,
                                        (page - 1LL) * rows, now, total, numExpired)) {
        txt._ebuf << "Could not read the ban database.";
        return PA_ERROR;
    }
    if (bans.empty()) {
        txt._ebuf << (page > 1 ? "No bans on this page." : "No matching active bans.");
        return PA_ERROR;
    }

    InlineText cID      = xheader;
    InlineText cWhen    = xheader;
    InlineText cSubject = xheader;
    InlineText cRemain  = xheader;
    InlineText cAuth    = xheader;

    cID.flags      |= ios::left;
    cWhen.flags    |= ios::left;
    cSubject.flags |= ios::left;

    cID.width      = 8;
    cWhen.width    = 24;
    cSubject.width = 25;
    cRemain.width  = 13;

    cWhen.prefixOutside    = ' ';
    cSubject.prefixOutside = ' ';
    cRemain.prefixOutside  = ' ';
    cAuth.prefixOutside    = ' ';

    Buffer buf;
    buf << cID      ( "ID" )
        << cWhen    ( "WHEN" )
        << cSubject ( "SUBJECT" )
        << cRemain  ( "REMAINING" )
        << cAuth    ( "AUTHORITY" );

    cID.color      = xcnone;
    cWhen.color    = xcnone;
    cSubject.color = xcnone;
    cRemain.color  = xcnone;
    cAuth.color    = xcnone;

    for (const auto& ban : bans) {
        buf << '\n'
            << cID      ( ban.id )
            << cWhen    ( ban.ban_date )
            << cSubject ( ban.name );

        ostringstream remain;
        if (ban.expires == 0) {
            remain << "permanent";
        }
        else {
            int secs = (ban.expires - now);

            int days = secs / (60*60*24);
            secs -= (days * (60*60*24));

            int hours = secs / (60*60);
            secs -= (hours * (60*60));

            int mins = secs / 60;
            secs -= (mins * 60);

            if (days > 999)
                remain << "999d-";
            else if (days > 0)
                remain << days << "d-";

            remain << setw(2) << setfill('0') << hours
                   << ':' << setw(2) << setfill('0') << mins
                   << ':' << setw(2) << setfill('0') << secs;
        }

        buf << cRemain ( remain.str() )
            << cAuth   ( ban.banned_by );
    }

    Page::listPage(txt._client, buf, this, filters, page, total);

    if (numExpired) {
        buf.reset();
        buf << xcheader << "--there were " << xvalue( numExpired ) << " expired-bans not listed.";
        print( txt._client, buf );
    }

    return PA_NONE;
}

///////////////////////////////////////////////////////////////////////////////

} // namespace cmd
