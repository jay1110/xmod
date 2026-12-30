#ifndef GAME_CMD_CUSTOMCOMMAND_H
#define GAME_CMD_CUSTOMCOMMAND_H

///////////////////////////////////////////////////////////////////////////////

#include <set>

///////////////////////////////////////////////////////////////////////////////

class CustomCommand : public AbstractCommand
{
public:
    CustomCommand( const string& name, const string& exec, const string& desc, const set<int>& levels, int category );
    ~CustomCommand();

    bool hasPermission( const Context& txt );
    int category() const { return _category; }
    int parameterCount() const { return _parameterCount; }
    bool usesPlayer() const { return _usesPlayer; }
    // Only for matching known settings on the server. Never send this to clients.
    const string& panelTemplate() const { return _exec; }

    // A single, known template determines the units and validation, even when
    // the owner assigned an unrelated name to this command in commands.db.
    enum class WeaponSetting { Other, Laser, DynamiteMs, DynamiteSeconds };
    static WeaponSetting weaponTemplate( const string& exec );
    WeaponSetting weaponSetting() const { return _weaponSetting; }
    const char* weaponInputError( const Args& args, int& value ) const;
    int currentWeaponValue() const;

protected:
    PostAction doExecute( Context& txt );

private:
    PostAction handleSetting( Context& txt, string& notice );
    string substituteVariables( const string& str, Context& txt );
    
    string      _exec;     // command to execute
    set<int>    _levels;   // admin levels that have access
    int         _category;
    int         _parameterCount;
    bool        _usesPlayer;
    WeaponSetting _weaponSetting;
};

///////////////////////////////////////////////////////////////////////////////

#endif // GAME_CMD_CUSTOMCOMMAND_H
