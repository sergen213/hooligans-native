#pragma once
// Virtual tables of the game's own screens in the original program. New objects get them as long as original code uses the objects.
#include "port/port.h"

namespace hgn::screens::tables {
using port::addr;
inline constexpr addr kFileListPage = 0x4cdafc, kPlateButton = 0x4ce164, kRepeatButton = 0x4ce6ac, kScrollButton = 0x4cebfc, kOptionBox = 0x4cf15c, kMenuEdit = 0x4cf77c, kSettingPage = 0x4cfe2c,
    kPlayerName = 0x4d043c, kClickPage = 0x4d0a4c, kSeasonPage = 0x4d105c, kCreditsPage = 0x4d166c, kBackground = 0x4d518c, kSlider = 0x4d1c9c, kProfileData = 0x4d22bc, kProfileList = 0x4d2544, kProfilePage = 0x4d273c, kSaveList = 0x4d2d5c, kSaveNode = 0x4d314c, kSavePage = 0x4d3174,
    kScrollCell = 0x4d2f54, kStory = 0x4d3794, kStoryPage = 0x4d3984, kServerPage = 0x4d3fa4, kMenuSound = 0x4d45c4, kAmbient = 0x4d49fc, kFade = 0x4d4b54, kFilmSprite = 0x4d5b74, kMenuLevel = 0x4d58f4, kLevelCell = 0x4d5fac, kHomePage = 0x4da0fc, kPanelPage = 0x4dd444, kIconPage = 0x4dc3a4, kScrollBar = 0x4db84c, kPlayerEdit = 0x4db1ac,
    kColorButton = 0x4dac5c, kIconButton = 0x4da70c, kSettingBox = 0x4e049c, kSettingButton = 0x4dff4c, kServerList = 0x4e1b1c, kAddressEdit = 0x4e0f34, kSaveEdit = 0x4e4c9c,
    kSubtitleCommand = 0x4e6314, kTeamPicture = 0x4e7434, kRestartButton = 0x4e6eec, kContinueButton = 0x4e69a4, kStatisticsButton = 0x4e645c;
// Behind the last variable of the original: counts the backgrounds of the menu. src/game/crash_guards.cpp lets the original count there, too.
inline constexpr addr kBackgroundNumber = 0x54a040;
// Also there: the name of the mask of an objective, which the parts of the page refer to.
inline constexpr addr kObjectiveName = 0x54a050;
} // namespace hgn::screens::tables
