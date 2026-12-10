#ifndef GAME_CMD_VOTEDECISION_H
#define GAME_CMD_VOTEDECISION_H

class VoteDecision : public AbstractBuiltin {
public:
    enum Decision { Cancel, Pass };
    explicit VoteDecision(Decision decision);
private:
    PostAction doExecute(Context& txt);
    const Decision decision;
};

#endif
