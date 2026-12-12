#ifndef GAME_CMD_SWAP_H
#define GAME_CMD_SWAP_H

///////////////////////////////////////////////////////////////////////////////

class Swap : public AbstractBuiltin
{
protected:
    PostAction doExecute( Context& );

public:
    explicit Swap(bool restart = false);
    ~Swap();

private:
    const bool _restart;
};

///////////////////////////////////////////////////////////////////////////////

#endif // GAME_CMD_SWAP_H
