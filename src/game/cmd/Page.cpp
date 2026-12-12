#include <bgame/impl.h>
#include <climits>

///////////////////////////////////////////////////////////////////////////////

namespace cmd {

///////////////////////////////////////////////////////////////////////////////

Page::Page()
    : AbstractBuiltin( "page", true )
{
    __usage << xvalue( "!" + _name ) << ' ' << _ovalue( "NUM|next|prev" );
    __descr << "Show a page# from the last command which produced long output.";
}

///////////////////////////////////////////////////////////////////////////////

Page::~Page()
{
}

///////////////////////////////////////////////////////////////////////////////

AbstractCommand::PostAction
Page::doExecute( Context& txt )
{
    if (txt._args.size() > 2)
        return PA_USAGE;

    Report& report = (txt._client ? clientReports[txt._client->slot] : consoleReport);

    if (report.source && !report.source->hasPermission(txt)) {
        report.clear();
        txt._ebuf << "Access denied.";
        return PA_ERROR;
    }

    if (txt._args.size() == 1) {
        Buffer buf;
        buf << _name << ":"
            << " You have " << xvalue( report.pages )
            << " page" << (report.pages == 1 ? "" : "s")
            << " available.";
        printChat( txt._client, buf );
        return PA_NONE;
    }

    // bail on empty report
    if (!report.pages) {
        txt._ebuf << "No pages available.";
        return PA_ERROR;
    }

    int num;
    string arg = txt._args[1];
    str::toLower(arg);
    if (arg == "next") num = report.current + 1;
    else if (arg == "prev") num = report.current - 1;
    else if (!number(arg, num)) return PA_USAGE;
    if (num < 1) num = 1;
    if (num > report.pages) num = report.pages;

    if (!report.filters.empty()) {
        Context query(txt._client, txt._silent);
        query._args = report.filters;
        query._args.push_back("-page");
        query._args.push_back(std::to_string(num));
        report.source->execute(query);
        return PA_NONE;
    }
    report.current = num;
    print( txt._client, *report[num-1] );

    Buffer b( xcheader );
    b << "--page " << xheaderBOLD( num ) << " of " << xheaderBOLD( report.pages );
    print( txt._client, b );

    return PA_NONE;
}

///////////////////////////////////////////////////////////////////////////////

void
Page::report( Client* client, const Buffer& buffer, AbstractCommand* source )
{
    reset(client);
    if (buffer.numLines <= maxLines) {
        print( client, buffer );
        return;
    }

    Report& report = client ? clientReports[client->slot] : consoleReport;
    buffer.toReport( report, maxLines, maxPages );
    report.source = source;
    report.current = 1;
    report.pages = static_cast<int>(report.size());
    print( client, *report[0] );

    Buffer b( xcheader );
    b << "--page " << xheaderBOLD( "1" ) << " of " << xheaderBOLD( report.pages );
    print( client, b );
}

///////////////////////////////////////////////////////////////////////////////

bool
Page::number(const string& value, int& result)
{
    if (value.empty()) return false;
    int n = 0;
    for (char ch : value) {
        if (ch < '0' || ch > '9' || n > (INT_MAX - (ch - '0')) / 10) return false;
        n = n * 10 + ch - '0';
    }
    result = n;
    return true;
}

void
Page::reset(Client* client)
{
    (client ? clientReports[client->slot] : consoleReport).clear();
}

void
Page::listPage(Client* client, const Buffer& buffer, AbstractCommand* source, const Args& filters, int page, int total)
{
    Report& report = client ? clientReports[client->slot] : consoleReport;
    report.clear();
    print(client, buffer);
    const int rows = maxLines - 1; // repeat the column header on each page
    if (total <= rows) return;
    report.pages = 1 + (total - 1) / rows;
    report.current = page;
    report.source = source;
    report.filters = filters;
    Buffer footer(xcheader);
    footer << "--page " << xheaderBOLD(page) << " of " << xheaderBOLD(report.pages)
           << " (!page next|prev|NUM)";
    print(client, footer);
}

Page::Report::Report()
{
}

///////////////////////////////////////////////////////////////////////////////

Page::Report::~Report()
{
    const size_type max = size();
    for ( size_type i = 0; i < max; i++ )
        delete operator[]( i );
}

///////////////////////////////////////////////////////////////////////////////

void
Page::Report::clear()
{
    const size_type max = size();
    for ( size_type i = 0; i < max; i++ )
        delete operator[]( i );
    vector<Buffer*>::clear();
    current = pages = 0;
    source = nullptr;
    filters.clear();
}

///////////////////////////////////////////////////////////////////////////////

const uint32 Page::maxLines = 20;
const uint32 Page::maxPages = 99;

///////////////////////////////////////////////////////////////////////////////

Page::Report Page::consoleReport;
Page::Report Page::clientReports[ MAX_CLIENTS ];

///////////////////////////////////////////////////////////////////////////////

} // namespace cmd
