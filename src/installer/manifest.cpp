#include "installer/internal.h"
#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp>
#include "core/atomic_file.h"

namespace hgn::installer::detail {
namespace {
using json = nlohmann::ordered_json;
constexpr std::string_view kFormat = "hooligans-native-manifest";
constexpr int kFormatVersion = 1;

json load_json(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    if (!in) return json(json::value_t::discarded);
    const std::string text{std::istreambuf_iterator<char>(in), {}};
    return json::parse(text, nullptr, false);
}
std::string dump(const json& j) { return j.dump(1, ' ', false, json::error_handler_t::replace) + "\n"; }
std::string text(const json& j, const char* key) {
    const auto it = j.is_object() ? j.find(key) : j.end();
    return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
}
uint64_t number(const json& j, const char* key) {
    const auto it = j.is_object() ? j.find(key) : j.end();
    return it != j.end() && it->is_number_unsigned() ? it->get<uint64_t>() : 0;
}
json member(const json& j, const char* key) {
    const auto it = j.is_object() ? j.find(key) : j.end();
    return it != j.end() ? *it : json();
}
std::vector<std::string> strings(const json& j, const char* key) {
    std::vector<std::string> out;
    for (const auto& v : member(j, key))
        if (v.is_string()) out.push_back(v.get<std::string>());
    return out;
}
fs::path registry_file(const Paths& p) { return p.data / "installations.json"; }

constexpr std::string_view kPrograms[] = {"unknown", "runnable" /* now Readable */, "copy-protected", "modified"};
} // namespace

std::string to_json(const Manifest& m) {
    json files = json::array(), sources = json::array();
    for (const auto& f : m.files) files.push_back({{"path", f.path}, {"size", f.size}, {"sha256", f.digest}});
    for (const auto& s : m.sources) sources.push_back({{"kind", s.kind}, {"path", s.path}, {"size", s.bytes}, {"edition", s.edition}});
    return dump({
        {"format", kFormat},
        {"format_version", kFormatVersion},
        {"tool_version", m.tool_version},
        {"imported_at", m.imported_at},
        {"id", m.id},
        {"version", {{"id", m.version.id}, {"label", m.version.label}, {"source", m.version.source}, {"exe_sha256", m.version.exe_sha256}, {"program", kPrograms[size_t(m.version.program)]}}},
        {"sources", std::move(sources)},
        {"files", std::move(files)},
    });
}

std::optional<Manifest> load_manifest(const fs::path& game_dir) {
    const json j = load_json(game_dir / kManifestName);
    if (!j.is_object() || text(j, "format") != kFormat || number(j, "format_version") != kFormatVersion) return std::nullopt;
    const json version = member(j, "version"), files = member(j, "files");
    Manifest m;
    m.id = text(j, "id");
    m.imported_at = text(j, "imported_at");
    m.tool_version = text(j, "tool_version");
    m.version = {text(version, "id"), text(version, "label"), text(version, "source"), text(version, "exe_sha256"), false, Program::Unknown, false};
    for (size_t i = 0; i < std::size(kPrograms); ++i)
        if (text(version, "program") == kPrograms[i]) m.version.program = Program(i);
    for (const auto& s : member(j, "sources")) m.sources.push_back({text(s, "kind"), text(s, "path"), text(s, "edition"), number(s, "size")});
    if (!files.is_array() || files.empty()) return std::nullopt;
    for (const auto& f : files) {
        FileEntry e{text(f, "path"), number(f, "size"), text(f, "sha256")};
        // A manifest that was edited or torn is worthless as a whole: repair must not trust half of it.
        if (!is_safe_relative(e.path) || e.digest.size() != 64) return std::nullopt;
        m.files.push_back(std::move(e));
    }
    return m;
}

Registry load_registry(const Paths& p) {
    const json j = load_json(registry_file(p));
    return {strings(j, "import_roots"), strings(j, "directories")};
}
bool save_registry(const Paths& p, const Registry& r) {
    return write_file_atomic(registry_file(p), dump({{"import_roots", r.import_roots}, {"directories", r.directories}}));
}
} // namespace hgn::installer::detail
