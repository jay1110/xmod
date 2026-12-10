#ifndef GAME_CMD_PLAYER_EFFECT_H
#define GAME_CMD_PLAYER_EFFECT_H

class PlayerEffect : public AbstractBuiltin
{
public:
    enum Effect { HEALTH_PACK, AMMO_PACK, POISON, GIB_SELF };
    PlayerEffect(const char* name, Effect effect);

protected:
    PostAction doExecute(Context&);

private:
    const Effect _effect;
};

class Give : public AbstractBuiltin
{
public:
    Give();
protected:
    PostAction doExecute(Context&);
};

class Disguise : public AbstractBuiltin
{
public:
    Disguise();
protected:
    PostAction doExecute(Context&);
};

class Blind : public AbstractBuiltin
{
public:
    explicit Blind(bool enable);
protected:
    PostAction doExecute(Context&);
private:
    const bool _enable;
};

#endif
