#ifndef GAME_SENGINE_H
#define GAME_SENGINE_H

///////////////////////////////////////////////////////////////////////////////

/* Static class for global ET engine functions.
 *
 * This class should only contain functions specific to game module.
 * This class is static game must implement Engine.cpp.
 */
class SEngine : public Engine
{
public:
    static void dropClient( int, const text::Buffer&, const string& = "", int = 0 );
    static void dropClientWithReason( int slot, const string& text, int duration );
    static void queueClientDrop(int slot, const string& reason, int duration);
    static bool clientDropPending(int slot);
    static void acknowledgeClientDrop(int slot, const char* token);
    static void clearClientDrop(int slot);
    static void processClientDrops();
};

///////////////////////////////////////////////////////////////////////////////

#endif // GAME_SENGINE_H
