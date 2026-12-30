#ifndef GAME_CUSTOMCOMMANDDB_H
#define GAME_CUSTOMCOMMANDDB_H

///////////////////////////////////////////////////////////////////////////////

#include <vector>
#include <set>

namespace cmd {
    class CustomCommand;
}

///////////////////////////////////////////////////////////////////////////////

class CustomCommandDB {
public:
    CustomCommandDB();
    ~CustomCommandDB();

    /**************************************************************************
     * Load custom commands from commands.db file.
     * Returns number of commands loaded.
     */
    int load();

    /**************************************************************************
     * Clear all custom commands.
     */
    void clear();

    /**************************************************************************
     * Get number of loaded custom commands.
     */
    int count() const;
    unsigned generation() const { return _generation; }

    // The caller must authorize both the preview and the final write.
    struct Draft {
        string name, category, exec, desc, levels;
    };
    bool validate(const Draft& draft, string& error) const;
    bool create(const Draft& draft, string& error);

private:
    // Parse a levels string like "0, 1, 2, 3, 4, 5" into a set of integers
    static void parseLevels( const string& levelsStr, set<int>& levels );

    unsigned _generation = 0;
    string _path, _original;
    bool _existed = false;
    set<string> _fileNames;
    vector<cmd::CustomCommand*> _commands;
};

///////////////////////////////////////////////////////////////////////////////

extern CustomCommandDB customCommandDB;

///////////////////////////////////////////////////////////////////////////////

#endif // GAME_CUSTOMCOMMANDDB_H
