#ifndef GAME_XMOD_SESSION_H
#define GAME_XMOD_SESSION_H

#include <string>
#include <vector>
#include <ctime>

///////////////////////////////////////////////////////////////////////////////
// Session management for client authentication
///////////////////////////////////////////////////////////////////////////////

namespace xmod {

class Database;

class Session {
private:
    int clientNum;
    std::string guid;
    std::string hwid;
    std::string ip;
    int userId;
    int userLevel;
    time_t sessionStartTime;
    bool initialized;
    bool authenticated;
    Database* db;

    // Additional attributes from User class for session tracking
    bool muted;
    time_t muteTime;
    time_t muteExpiry;
    std::string muteReason;
    std::string muteAuthority;
    std::string muteAuthorityx;  // formatted authority name with color codes
    bool nospammed;
    time_t nospamExpiry;
    time_t nospamLastChat;
    bool fakeguid;
    std::string name;
    std::string namex;
    std::string mac;
    time_t timestamp;  // time of last activity
    std::string greetingText;
    std::string greetingAudio;
    std::vector<std::string> notes;

    bool validateGuid(const std::string& guid);
    bool validateHwid(const std::string& hwid);

public:
    Session(Database* database);
    ~Session();

    // Session lifecycle
    void init(int clientNum, const std::string& ip);
    void reset();
    bool isInitialized() const { return initialized; }
    bool isAuthenticated() const { return authenticated; }

    // GUID/HWID handling
    bool guidReceived(const std::string& hashedGuid, const std::string& hashedHwid);
    bool onGuidReceived(const std::string& hashedGuid, const std::string& hashedHwid);

    // Getters
    int getClientNum() const { return clientNum; }
    const std::string& getGuid() const { return guid; }
    const std::string& getHwid() const { return hwid; }
    const std::string& getIp() const { return ip; }
    int getUserId() const { return userId; }
    int getUserLevel() const { return userLevel; }
    
    // Additional getters for session attributes
    bool isMuted() const { return muted; }
    time_t getMuteTime() const { return muteTime; }
    time_t getMuteExpiry() const { return muteExpiry; }
    const std::string& getMuteReason() const { return muteReason; }
    const std::string& getMuteAuthority() const { return muteAuthority; }
    const std::string& getMuteAuthorityx() const { return muteAuthorityx; }
    bool isFakeGuid() const { return fakeguid; }
    bool isNospammed() const { return nospammed; }
    time_t getNospamExpiry() const { return nospamExpiry; }
    time_t getNospamLastChat() const { return nospamLastChat; }
    const std::string& getName() const { return name; }
    const std::string& getNamex() const { return namex; }
    const std::string& getMac() const { return mac; }
    time_t getTimestamp() const { return timestamp; }
    const std::string& getGreetingText() const { return greetingText; }
    const std::vector<std::string>& getNotes() const { return notes; }
    void setNotes(const std::vector<std::string>& value) { notes = value; }
    const std::string& getGreetingAudio() const { return greetingAudio; }
    
    // Setters for session attributes
    void setMuted(bool value) { muted = value; }
    void setMuteTime(time_t value) { muteTime = value; }
    void setMuteExpiry(time_t value) { muteExpiry = value; }
    void setMuteReason(const std::string& value) { muteReason = value; }
    void setMuteAuthority(const std::string& value) { muteAuthority = value; }
    void setMuteAuthorityx(const std::string& value) { muteAuthorityx = value; }
    void setFakeGuid(bool value) { fakeguid = value; }
    void setNospammed(bool value) { nospammed = value; }
    void setNospamExpiry(time_t value) { nospamExpiry = value; }
    void setNospamLastChat(time_t value) { nospamLastChat = value; }
    void setName(const std::string& value) { name = value; }
    void setNamex(const std::string& value) { namex = value; }
    void setMac(const std::string& value) { mac = value; }
    void setUserLevel(int level) { userLevel = level; }
    void setTimestamp(time_t value) { timestamp = value; }
    void setGreetingText(const std::string& value) { greetingText = value; }
    void setGreetingAudio(const std::string& value) { greetingAudio = value; }

    // User data operations
    bool getUserAndLevelData();
    bool writeSessionData();
    bool readSessionData();
};

} // namespace xmod

#endif // GAME_XMOD_SESSION_H
