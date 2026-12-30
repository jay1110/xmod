#ifndef GAME_COMMAND_CATALOG_H
#define GAME_COMMAND_CATALOG_H

// Include after <bgame/impl.h>. Registry entries belong to the game and
// custom commands are replaced on !dbload. Never retain a snapshot.
namespace cmd {

struct CatalogEntry {
    AbstractCommand* command;
    int category;
};

std::vector<CatalogEntry> availableCommands(Client* actor);
int commandCategory(const std::string& name);
// Only argument positions are exposed to the UI, never the command template.
int customParameterCount(const std::string& name); // -1 when not a loaded custom command
bool customUsesPlayer(const std::string& name);
std::string customSyntax(const std::string& name);
bool commandAllowed(Client* actor, AbstractCommand& command, const AbstractCommand::Args& args);
std::string commandSynopsis(Client* actor, AbstractCommand& command);
std::string commandDescription(Client* actor, AbstractCommand& command);

} // namespace cmd

#endif // GAME_COMMAND_CATALOG_H
