#pragma once

// Binary fields backed by the map entity parser and exposed to server-side Lua.
enum spawnFieldType_t {
    F_INT, F_FLOAT, F_LSTRING, F_VECTOR, F_ANGLEHACK, F_IGNORE
};

struct spawnField_t {
    const char *name;
    int ofs;
    spawnFieldType_t type;
};

const spawnField_t *G_FindSpawnField(const char *name);
