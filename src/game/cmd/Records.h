#ifndef GAME_CMD_RECORDS_H
#define GAME_CMD_RECORDS_H

class Records : public AbstractBuiltin {
protected:
    PostAction doExecute(Context&);
public:
    Records();
};

class DelRecords : public AbstractBuiltin {
protected:
    PostAction doExecute(Context&);
public:
    DelRecords();
};

#endif
