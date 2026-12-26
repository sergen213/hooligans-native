// ole32, version, mpr and shell32.
#include "compare/win32/internal.h"

namespace hgn::win32 {
namespace {
uint32_t CoInitialize(uint32_t) { return 0; }
void CoUninitialize() {}
uint32_t CoCreateInstance(const uint32_t* clsid, uint32_t, uint32_t, const uint32_t*, uint32_t* out) {
    switch (clsid[0]) {
    case 0xd7b70ee0: *out = create_direct_draw(); return 0;
    case 0x49c47ce5: *out = create_multimedia_stream(); return 0;
    case 0x47d4d946: *out = create_direct_sound(); return 0;
    default:
        *out = 0;
        log::warn(Cat::Compat, "CoCreateInstance of unknown class {:08x}", clsid[0]);
        return 0x80040154; // REGDB_E_CLASSNOTREG
    }
}

// Version resources of the game's own files, which are loaded as modules.
std::span<const uint8_t> version_of(const char* file) {
    std::string_view name(file);
    if (const auto cut = name.find_last_of("\\/"); cut != name.npos) name.remove_prefix(cut + 1);
    const Module* m = find_module(name);
    return m ? find_resource(m->base, reinterpret_cast<const char*>(uintptr_t(1)), reinterpret_cast<const char*>(uintptr_t(16))) : std::span<const uint8_t>{};
}
uint32_t GetFileVersionInfoSizeA(const char* file, uint32_t* zero) { if (zero) *zero = 0; return uint32_t(version_of(file).size()); }
uint32_t GetFileVersionInfoA(const char* file, uint32_t, uint32_t room, uint8_t* out) {
    const auto v = version_of(file);
    if (v.empty()) return 0;
    std::memcpy(out, v.data(), std::min<size_t>(room, v.size()));
    return 1;
}
uint32_t VerQueryValueA(const uint8_t* block, const char* what, addr* value, uint32_t* size) {
    if (what[0] == '\\' && !what[1] && *reinterpret_cast<const uint16_t*>(block + 2) >= 52) { *value = to_guest(block) + 40; *size = 52; return 1; } // VS_FIXEDFILEINFO
    *value = 0; *size = 0;
    return 0;
}

uint32_t WNetGetConnectionA(const char*, char*, uint32_t*) { return 2250; } // ERROR_NOT_CONNECTED: no network drives
uint32_t WNetOpenEnumA(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t*) { return 1222; }
uint32_t WNetEnumResourceA(uint32_t, uint32_t*, uint32_t, uint32_t*) { return 259; }
uint32_t WNetCloseEnum(uint32_t) { return 0; }
uint32_t FindExecutableA(const char*, const char*, char* out) { if (out) *out = 0; return 31; } // SE_ERR_NOASSOC
void present_only(Call& c) { c.r.eax = 0x80004005; }
} // namespace

void register_misc() {
    HGN_EXPORT("ole32", CoInitialize); HGN_EXPORT("ole32", CoUninitialize); HGN_EXPORT("ole32", CoCreateInstance);
    HGN_EXPORT("version", GetFileVersionInfoSizeA); HGN_EXPORT("version", GetFileVersionInfoA); HGN_EXPORT("version", VerQueryValueA);
    HGN_EXPORT("mpr", WNetGetConnectionA); HGN_EXPORT("mpr", WNetOpenEnumA); HGN_EXPORT("mpr", WNetEnumResourceA); HGN_EXPORT("mpr", WNetCloseEnum);
    HGN_EXPORT("shell32", FindExecutableA);
    // The version probe (XIIIGame 0x10001020) only looks whether these exist.
    export_symbol("dinput", "DirectInputCreateA", make_thunk("DirectInputCreateA", &present_only, 16));
    export_symbol("dmusic", "DllGetClassObject", make_thunk("DllGetClassObject", &present_only, 12));
    export_symbol("d3d8", "Direct3DCreate8", make_thunk("Direct3DCreate8", &present_only, 4));
}
} // namespace hgn::win32
