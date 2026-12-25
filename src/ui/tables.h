#pragma once
// Virtual tables of the interface classes in the original program. New objects get them as long as original code uses the objects.
#include "port/port.h"

namespace hgn::ui::tables {
using port::addr;
inline constexpr addr kControl = 0x4f5544, kSprite = 0x4f5a7c, kFont = 0x4f608c, kFontList = 0x4f61a4, kMediaList = 0x4f62e4, kSequence = 0x4f642c, kEditBox = 0x4f6684,
    kButton = 0x4f6d34, kBody = 0x4f728c, kScrollBar = 0x4f73cc, kScrollButton = 0x4f7964, kDesktop = 0x4f7ec4, kComplexCell = 0x4f80d4, kSelector = 0x4f82e4, kSoundList = 0x4f887c,
    kGauge = 0x4f89c4, kSoundNode = 0x4f8bdc, kFrame = 0x4f8d7c, kJoystickList = 0x4f8f2c, kMouseList = 0x4f906c, kMovieList = 0x4f91ac, kLoaderButton = 0x4f92f4, kRefreshButton = 0x4f984c,
    kBevel = 0x4f9da4, kOrganization = 0x4fa224, kLabel = 0x4fa364, kMovieNode = 0x4fa99c, kPart = 0x4fab4c, kCheckButton = 0x4fac44, kHomeButton = 0x4fb1b4, kModalCell = 0x4fb724,
    kJoystickNode = 0x4fb934, kMouseNode = 0x4fba2c, kMember = 0x4fbb3c, kWater = 0x4fbd2c, kEffectManager = 0x4fbdac, kEffectCrackSafe = 0x4fbde4, kEffectTearGas = 0x4fbe24,
    kEffectGasExplosion = 0x4fbe64, kEffectBigBomb = 0x4fbea4, kEffectGrenade = 0x4fbee4, kEffectMolotov = 0x4fbf24, kEffectFirework = 0x4fbf64, kEffect = 0x4fc10c, kEffectParticle = 0x4fc1a4;
} // namespace hgn::ui::tables
