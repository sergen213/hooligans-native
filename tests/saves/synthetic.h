#pragma once
// Builds small saves and player profiles in the original format without any content of the game. Titles are bytes, not UTF-8.
#include "game/saves.h"
#include <string>
#include <utility>
#include <vector>

namespace hgn::game::test {
inline std::string le32(uint32_t v) { return {char(v), char(v >> 8), char(v >> 16), char(v >> 24)}; }
inline std::string be32(uint32_t v) { return {char(v >> 24), char(v >> 16), char(v >> 8), char(v)}; }
inline std::string object(const std::string& type, char minor = 6, char sub = 6) { return "XIII" + std::string{1, minor, 0, sub} + be32(uint32_t(type.size())) + type; }
inline const std::string kBase(16, '\0');

inline std::string pack(const std::vector<std::pair<std::string, std::string>>& parts) {
    std::string body, directory;
    for (const auto& [name, data] : parts) {
        std::string record = name;
        record.resize(56, '\0');
        directory += record + le32(uint32_t(12 + body.size())) + le32(uint32_t(data.size()));
        body += data;
    }
    return "PACK" + le32(uint32_t(12 + body.size())) + le32(uint32_t(directory.size())) + body + directory;
}
inline std::string heading(const std::string& title = "Test \xe9", uint32_t mission = 3, const SaveTime& t = {2002, 6, 14, 21, 7, 59}) {
    return "Level" + std::to_string(mission + 1) + "\r\n" + be32(mission) + title + "\r\n1200 -35\r\n" + std::string{char(t.year), char(t.year >> 8), char(t.month), char(t.day), 5, char(t.hour), char(t.minute), char(t.second), 16, 0};
}
inline std::string save(const std::string& title = "Test \xe9", uint32_t mission = 3, const SaveTime& t = {2002, 6, 14, 21, 7, 59}) {
    return pack({{"logix", object("CLogic") + "state"}, {"MasterMind", object("HBMasterMind") + "minds"}, {"save", heading(title, mission, t)}});
}
inline std::string profile(const std::string& name, uint32_t unlocked, const std::string& servers = {}) {
    return object("HGProfileData") + kBase + be32(uint32_t(name.size())) + name + be32(4) + "Club" + std::string(24, '\1') + be32(unlocked) + std::string(26, '\2') + be32(uint32_t(servers.size() / 4)) + servers;
}
inline std::string profiles(const std::vector<std::string>& list, uint32_t current = 0) {
    std::string s = object("XIIIList", 4, 0) + kBase + be32(uint32_t(list.size()));
    for (const auto& p : list) s += p;
    return s + be32(current);
}
} // namespace hgn::game::test
