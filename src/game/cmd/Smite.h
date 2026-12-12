#ifndef GAME_CMD_SMITE_H
#define GAME_CMD_SMITE_H

///////////////////////////////////////////////////////////////////////////////

class Smite : public AbstractBuiltin
{
protected:
    PostAction doExecute( Context& );

public:
    explicit Smite(const char* name = "smite");
    ~Smite();
};

///////////////////////////////////////////////////////////////////////////////

#endif // GAME_CMD_SMITE_H
