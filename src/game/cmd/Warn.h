#ifndef GAME_CMD_WARN_H
#define GAME_CMD_WARN_H

class Warn : public AbstractBuiltin {
public:
    Warn();
private:
    PostAction doExecute(Context& txt);
};

#endif
