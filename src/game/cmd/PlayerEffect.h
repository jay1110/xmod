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

#endif
