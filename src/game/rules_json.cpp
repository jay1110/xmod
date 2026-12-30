#include "rules_json.h"
#include <jsoncpp/json/json.h>
#include <memory>
#include <utility>

namespace serverRules {
namespace {
bool readText(const Json::Value& value, size_t limit, std::string& text) {
    if (!value.isString()) return false;
    text = value.asString();
    if (text.size() > limit || text.find_first_not_of(' ') == std::string::npos) return false;
    // Newlines separate menu items. Also reject escaped NUL and other controls.
    for (unsigned char ch : text) if (ch < 32 || ch == 127) return false;
    return true;
}

bool readSection(const Json::Value& section, int level, Section& out) {
    if (!section.isObject()) return false;
    for (const auto& key : section.getMemberNames()) {
        if (key != "items" && key != "level" && key != "title") return false;
    }
    // The configuration may describe the level but cannot lower the clan gate.
    if (section.isMember("level")) {
        const auto& number = section["level"];
        if ((number.type() != Json::intValue && number.type() != Json::uintValue) ||
            !number.isInt() || number.asInt() != level) return false;
    }
    if (section.isMember("title") && !readText(section["title"], maxTitleBytes, out.title)) return false;
    const auto& items = section["items"];
    if (!items.isArray() || items.size() > maxItems) return false;
    out.items.reserve(items.size());
    for (const auto& item : items) {
        std::string line;
        if (!readText(item, maxRuleBytes, line)) return false;
        out.items.push_back(std::move(line));
    }
    return true;
}
}

bool parseJson(const std::string& input, Document& out) {
    out = {};
    if (input.empty() || input.size() > maxFileBytes || input.find('\0') != std::string::npos) return false;
    Json::CharReaderBuilder builder;
    Json::CharReaderBuilder::strictMode(&builder.settings_);
    builder["collectComments"] = false;
    builder["stackLimit"] = 16;
    try {
        std::unique_ptr<Json::CharReader> reader(builder.newCharReader());
        Json::Value root;
        if (!reader->parse(input.data(), input.data() + input.size(), &root, nullptr) ||
            !root.isObject() || !root.isMember("rules")) return false;
        const bool hasClan = root.isMember("clan_rules");
        if (root.size() != (hasClan ? 2u : 1u)) return false;
        Document result;
        if (!readSection(root["rules"], 0, result.server) ||
            (hasClan && !readSection(root["clan_rules"], 7, result.clan))) return false;
        out = std::move(result);
        return true;
    } catch (const Json::Exception&) {
        // e.g. stackLimit exceeded. Never expose the failing input in a log.
        return false;
    }
}
}
