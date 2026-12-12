#ifndef GAME_LEVELDB_H
#define GAME_LEVELDB_H

///////////////////////////////////////////////////////////////////////////////

class LevelDB : public Database {
public:
    typedef map<int,Level> mapLEVEL_t;

private:
    mapLEVEL_t _mapLEVEL; // memory-map for all records
    bool _canSave;
    bool _hasNewLevels;
    string _loadedPath;
    string _lastGoodContents;

public:
    LevelDB();
    ~LevelDB();

    void load();
    bool save();
    bool loadedSuccessfully() const { return _canSave; }

    Level& fetchByKey  ( int, string&, bool = false );
    Level& fetchByKey  ( const string&, string&, bool = false );
    Level& fetchByName ( const string&, string& );
    bool remove(int from, int to, int& migrated, string& error);

    const mapLEVEL_t& mapLEVEL;

private:
    int toKey( const string& );
    bool stageSave(int omittedLevel, string& contents);
    bool publishSave(string& contents, int count);
};

///////////////////////////////////////////////////////////////////////////////

extern LevelDB levelDB;

///////////////////////////////////////////////////////////////////////////////

#endif // GAME_LEVELDB_H
