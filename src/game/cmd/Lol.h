#ifndef GAME_CMD_LOL_H
#define GAME_CMD_LOL_H

///////////////////////////////////////////////////////////////////////////////

class Lol : public AbstractBuiltin
{
protected:
    PostAction doExecute( Context& );

public:
    explicit Lol(const char* name = "lol");
    ~Lol();

private:
    void run( Client&, int );
};

///////////////////////////////////////////////////////////////////////////////

#endif // GAME_CMD_LOL_H
