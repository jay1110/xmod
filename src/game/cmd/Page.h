#ifndef GAME_CMD_PAGE_H
#define GAME_CMD_PAGE_H

///////////////////////////////////////////////////////////////////////////////

class Page : public AbstractBuiltin
{
protected:
    PostAction doExecute( Context& );

public:
    Page();
    ~Page();

public:
    static bool number( const string&, int& );
    static void report( Client*, const Buffer&, AbstractCommand* source );
    static void listPage( Client*, const Buffer&, AbstractCommand*, const Args&, int page, int total );
    static void reset( Client* );

    static const uint32 maxLines;
    static const uint32 maxPages;

public:
    class Report : public vector<Buffer*>
    {
    public:
        Report();
        ~Report();

        int current = 0;
        int pages = 0;
        AbstractCommand* source = nullptr;
        Args filters;
        void clear();
    };

    static Report consoleReport;
    static Report clientReports[ MAX_CLIENTS ];
};

///////////////////////////////////////////////////////////////////////////////

#endif // GAME_CMD_PAGE_H
