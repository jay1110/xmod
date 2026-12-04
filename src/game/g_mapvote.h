#ifndef GAME_MAPVOTE_H
#define GAME_MAPVOTE_H

namespace mapvote {
void init();
void begin();
bool clientCommand(int slot, const char* command);
void disconnect(int slot);
void update();
bool readyToExit();
bool queueNextMap();
}

#endif
