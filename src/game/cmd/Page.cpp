#include <bgame/impl.h>
#include <game/command_catalog.h>
#include <climits>

///////////////////////////////////////////////////////////////////////////////

namespace cmd {

///////////////////////////////////////////////////////////////////////////////

Page::Page()
    : AbstractBuiltin( "page", true )
{
    __usage << xvalue( "!" + _name ) << ' ' << _ovalue( "NUM|next|prev|reload" );
    __descr << "Show a page of the last report or reload the current page.";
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

    if (report.source && !commandAllowed(txt._client, *report.source,
            report.filters.empty() ? Args{report.source->_name} : report.filters)) {
        report.clear();
        txt._ebuf << "Access denied.";
        return PA_ERROR;
    }

    const bool countOnly = txt._args.size() == 1;
    int num = report.current;
    if (!countOnly) {
        if (!report.pages) {
            txt._ebuf << "No pages available.";
            return PA_ERROR;
        }
        const string arg = str::toLowerCopy(txt._args[1]);
        if (arg == "next") ++num;
        else if (arg == "prev") --num;
        else if (arg != "reload" && !number(arg, num)) return PA_USAGE;
        if (num < 1) num = 1;
    }

    // Both the contents and the number of help pages depend on live rights.
    // Clamp to the new last page only after rebuilding the filtered catalog.
    if (report.source == &builtins::help) {
        builtins::help.showList(txt._client, report.filters[1], num, countOnly);
        if (!countOnly) return PA_NONE;
    }

    if (countOnly) {
        Buffer buf;
        buf << _name << ":"
            << " You have " << xvalue( report.pages )
            << " page" << (report.pages == 1 ? "" : "s")
            << " available.";
        printChat( txt._client, buf );
        return PA_NONE;
    }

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
Page::report( Client* client, const Buffer& buffer, AbstractBuiltin* source )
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
Page::listPage(Client* client, const Buffer& buffer, AbstractBuiltin* source, const Args& filters, int page, int total)
{
    const int rows = maxLines - 1; // repeat the column header on each page
    queryPage(client, buffer, source, filters, page, total > rows ? 1 + (total - 1) / rows : 0);
}

void
Page::queryPage(Client* client, const Buffer& buffer, AbstractBuiltin* source, const Args& filters,
                int page, int pages, bool countOnly)
{
    Report& report = client ? clientReports[client->slot] : consoleReport;
    report.clear();
    if (!countOnly) print(client, buffer);
    if (!pages) return;
    report.pages = pages;
    report.current = page;
    report.source = source;
    report.filters = filters;
    if (countOnly || pages == 1) return;
    Buffer footer(xcheader);
    footer << "--page " << xheaderBOLD(page) << " of " << xheaderBOLD(report.pages)
           << " (!page next|prev|NUM|reload)";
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
