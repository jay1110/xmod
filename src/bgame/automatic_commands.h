#pragma once
#include <bgame/reliable_budget.h>
#include <deque>
#include <string>
#include <cstring>
#include <cstdio>
#include <cstdint>

// Mod-owned automatic traffic. Player chat, team and weapon commands bypass this.
class XmodAutomaticCommands {
    struct Entry { std::string text, key; };
    std::deque<Entry> queue;
    XmodReliableBudget budget;
    uint32_t token=1, sequence=0, awaiting=0, sent=0, markerTime=0;
    uint32_t progressTime=0;
    int snapshot=0;
    unsigned retries=0;
    bool observed=false, advanced=false, healthy=false, acknowledged=false;
    static std::string keyFor(const char* text) {
        for(const char* key:{"ncsack","roundhud","xmod_request","jxac_heartbeat",
                             "impkd","imwa","imws","immaplist","imvotetally","score","scores"})
            if(!std::strncmp(text,key,std::strlen(key)) &&
               (!text[std::strlen(key)] || text[std::strlen(key)]==' ')) return key;
        return {};
    }
public:
    enum { BLOCK_COMMANDS=24, QUEUE_LIMIT=64, BULK_QUEUE_LIMIT=4 };
    static bool automatic(const char* text) {
        return text && (!std::strncmp(text,"jxac_",5) || !keyFor(text).empty());
    }
    void reset(uint32_t epoch) {
        queue.clear();budget.reset();token=(epoch & 0x3fffffffu)+1;
        sequence=awaiting=sent=markerTime=progressTime=0;
        retries=0;snapshot=0;observed=advanced=healthy=acknowledged=false;
    }
    bool enqueue(const char* text) {
        if(!text || std::strlen(text)>1022) return false;
        const std::string key=keyFor(text);
        if(!key.empty()) for(auto& entry:queue) if(entry.key==key) {entry.text=text;return true;}
        if(queue.size()>=QUEUE_LIMIT) return false;
        queue.push_back({text,key});return true;
    }
    bool canProduce() const {
        return healthy && queue.size()<BULK_QUEUE_LIMIT && (!acknowledged || !awaiting);
    }
    size_t pending() const { return queue.size(); }
    uint32_t pendingSequence() const { return awaiting; }
    uint32_t epoch() const { return token; }
    bool confirm(uint32_t epoch, uint32_t block) {
        if(!awaiting || epoch!=token || block!=awaiting) return false;
        awaiting=sent=0;retries=0;return true;
    }
    template<class Send> void pump(uint32_t now,int currentSnapshot,bool supportsAck,Send send) {
        acknowledged=supportsAck;
        if(!observed) {
            observed=true;snapshot=currentSnapshot;progressTime=now;healthy=false;return;
        }
        if(snapshot!=currentSnapshot) {
            snapshot=currentSnapshot;progressTime=now;advanced=true;
        }
        healthy=advanced && now-progressTime<1500u;
        if(!healthy) return;
        char marker[80];
        if(supportsAck && awaiting) {
            if(retries<2 && now-markerTime>=2000u && budget.take(now)) {
                ++retries;markerTime=now;
                std::snprintf(marker,sizeof(marker),"xmod_cmdbarrier %u %u",token,awaiting);
                send(marker);
            }
            return;
        }
        while(!queue.empty() && budget.take(now)) {
            const std::string command=queue.front().text;queue.pop_front();send(command.c_str());
            if(supportsAck && ++sent==BLOCK_COMMANDS) {
                sequence=(sequence & 0x3fffffffu)+1;
                awaiting=sequence;markerTime=now;retries=0;
                std::snprintf(marker,sizeof(marker),"xmod_cmdbarrier %u %u",token,awaiting);
                send(marker);
                break;
            }
        }
    }
};
