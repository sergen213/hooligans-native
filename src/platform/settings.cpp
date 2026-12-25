#include "platform/settings.h"
#include "platform/drive.h"
#include "platform/names.h"
#include "platform/text.h"
#include <algorithm>
#include <cstdlib>
#include <fstream>

namespace hgn::platform {
namespace {
std::string file_name() {
    const Program* const program = g_program.get();
    const char* const name = program && program->settings ? program->settings.get() : "XIIIHooligans";
    return with_ending(name, name, ".ini");
}
std::string trim(std::string_view s) {
    constexpr const char* kSpace = " \t\r\n\v\f";
    const size_t first = s.find_first_not_of(kSpace);
    return first == s.npos ? "" : std::string(s.substr(first, s.find_last_not_of(kSpace) - first + 1));
}
} // namespace

Settings::Settings() {
    std::ifstream in(host_path(file_name(), false), std::ios::binary);
    for (std::string line; std::getline(in, line);) { if (line.ends_with('\r')) line.pop_back(); lines_.push_back(std::move(line)); }
}
size_t Settings::find(std::string_view section, std::string_view key, bool& found) const {
    found = false;
    for (size_t i = 0; i < lines_.size(); ++i) {
        const std::string head = trim(lines_[i]);
        if (!head.starts_with('[') || !head.ends_with(']') || !same_text(trim(std::string_view(head).substr(1, head.size() - 2)), section)) continue;
        size_t last = i + 1;
        for (size_t k = i + 1; k < lines_.size(); ++k) {
            const std::string line = trim(lines_[k]);
            if (line.starts_with('[')) break;
            if (!line.empty()) last = k + 1;
            const size_t equals = line.find('=');
            if (equals != line.npos && !line.starts_with(';') && same_text(trim(std::string_view(line).substr(0, equals)), key)) { found = true; return k; }
        }
        return last;
    }
    return std::string::npos;
}
std::optional<std::string> Settings::text(std::string_view section, std::string_view key) const {
    bool found;
    const size_t at = find(section, key, found);
    if (!found) return std::nullopt;
    std::string value = trim(std::string_view(lines_[at]).substr(lines_[at].find('=') + 1));
    if (value.size() >= 2 && (value.front() == '"' || value.front() == '\'') && value.back() == value.front()) value = value.substr(1, value.size() - 2);
    return value.empty() ? std::nullopt : std::optional(value);
}
std::optional<int> Settings::number(std::string_view section, std::string_view key) const {
    const auto value = text(section, key);
    return value ? std::optional(std::atoi(value->c_str())) : std::nullopt; // what follows the digits is ignored
}
std::optional<bool> Settings::truth(std::string_view section, std::string_view key) const {
    const auto value = text(section, key);
    if (!value) return std::nullopt;
    if (same_text(*value, "True") || same_text(*value, "On") || std::atoi(value->c_str()) != 0) return true;
    return same_text(*value, "False") || same_text(*value, "Off") ? std::optional(false) : std::nullopt;
}
bool Settings::set(std::string_view section, std::string_view key, std::string_view value) {
    Settings s;
    bool found;
    const size_t at = s.find(section, key, found);
    const std::string line = std::string(key) + "=" + std::string(value);
    if (found) s.lines_[at] = line;
    else if (at == std::string::npos) s.lines_.insert(s.lines_.end(), {"[" + std::string(section) + "]", line});
    else s.lines_.insert(s.lines_.begin() + ptrdiff_t(at), line);
    const auto path = host_path(file_name(), true);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    for (const auto& l : s.lines_) out << l << "\r\n";
    out.flush();
    return !path.empty() && out;
}
} // namespace hgn::platform
