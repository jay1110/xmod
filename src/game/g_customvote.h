#ifndef GAME_CUSTOMVOTE_H
#define GAME_CUSTOMVOTE_H

bool G_IsBuiltinVoteName(const char* name);
namespace customvote {
void reload(bool newMap = false);
bool exists(const char* name);
bool anyConfigured();
int check(gentity_t* ent, char* name, const char* arg, qboolean referee);
void printHelp(gentity_t* ent);
}
#endif
