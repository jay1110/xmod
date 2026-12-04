#ifndef GAME_MAPVOTE_POOL_H
#define GAME_MAPVOTE_POOL_H

#include <string>
#include <vector>

namespace mapvote {
struct Candidate {
    std::string name;
    int age = -1; // Completed mapvote rounds since last played; -1 means never played.
    int timesPlayed = 0;
    int totalVotes = 0;
};

// Called once when a mapvote round reaches intermission.
std::vector<Candidate> buildPool();
bool mapInstalled(const std::string& name);
void recordVotes(const std::vector<Candidate>& candidates, const std::vector<int>& scores);
}

#endif
