#ifndef XMOD_RULES_JSON_H
#define XMOD_RULES_JSON_H

#include <string>
#include <vector>

namespace serverRules {
constexpr unsigned maxFileBytes = 65536;
constexpr unsigned maxItems = 256;
constexpr unsigned maxRuleBytes = 1024;
constexpr unsigned maxTitleBytes = 64;

struct Section {
    std::string title;
    std::vector<std::string> items;
};

struct Document {
    Section server, clan;
};

// Keep JsonCpp and its exceptions out of the game PCH. No rule text is logged.
bool parseJson(const std::string& input, Document& out);
}

#endif
