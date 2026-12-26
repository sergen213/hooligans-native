#pragma once
#include "core/config.h"
#include "core/paths.h"
#include "platform/host.h"
#include "port/port.h"
#include <filesystem>
#include <string>
#include <vector>

namespace hgn::app {
struct SessionOptions {
    Settings settings;
    Paths paths;
    std::filesystem::path save_dir;
    int screen_width = 800, screen_height = 600;
};
// Builds the game in memory and starts it. One session per process.
bool start_game(const SessionOptions&, platform::Host&, std::string& error);

// The steps of it, which comparison.cpp takes in its own way.
bool prepare(const SessionOptions&, platform::Host&, std::string& error); // memory, folders, settings
void provide_platform(const Settings&);
std::vector<std::span<const port::Binding>> all_functions();
bool begin(const Settings&, const guest::Module& program, std::string& error);
#ifdef HGN_COMPARE
bool original_wanted();                           // by the environment: compare/check.h
bool start_with_original(const SessionOptions&, platform::Host&, std::string& error);
#endif
} // namespace hgn::app
