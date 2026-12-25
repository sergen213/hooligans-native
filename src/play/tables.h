#pragma once
// Virtual tables of the classes of a mission in the original program. New objects get them as long as original code uses the objects.
#include "port/port.h"

namespace hgn::play::tables {
using port::addr;
inline constexpr addr kSpaceNode = 0x4bd01c, kSpaceBounds = 0x4bd0cc, kSpaceObject = 0x4bf604, kViewPort = 0x4bf56c, kViewPortList = 0x4bf534, kView = 0x4bf484, kTile = 0x4bd374,
    kMissionLevel = 0x4eca9c, kEffects = 0x4ecd5c, kGoreMap = 0x4ecd94, kCrowds = 0x4ece44, kChants = 0x4ed27c, kSpeech = 0x4ed6b4, kProjectileLayer = 0x4edaec, kThingLayer = 0x4edce4,
    kTileLayer = 0x4ededc, kDesktop = 0x4ee0d4, kGoreMapNode = 0x4ee2d4, kSelector = 0x4ee384, kProjectile = 0x4ee7c4, kSounds = 0x4eec3c, kGoreResources = 0x4eed6c, kSequenceCache = 0x4eedec,
    kSelectionResource = 0x4eef1c, kTileSet = 0x4eefc4, kTileMap = 0x4ef04c, kBot = 0x4ef0bc, kBots = 0x4ef1d4, kThing = 0x4ef34c, kThingNode = 0x4ef324, kAppearance = 0x4ef3ec,
    kResourceNode = 0x4ef834, kResourceList = 0x4ef954, kResourceSet = 0x4efa8c, kGraphicFile = 0x4efde4, kSoundFile = 0x4efecc, kSpeechNode = 0x4effdc, kComposite = 0x4f01bc,
    kEmoticon = 0x4f02cc, kAppearancePart = 0x4f0704, kShadow = 0x4f0b3c, kResourceMove = 0x4f0f84, kCleanPatch = 0x4f1114, kFightCrowd = 0x4f11cc, kChantNode = 0x4f1354, kTileGraphic = 0x4f14ec,
    kLayer = 0x4f1934, kSound2D = 0x4f1c3c, kBuilding = 0x4f1dec, kGore = 0x4f1ea4, kShopFronts = 0x4bd15c, kShopFront = 0x4bd28c, kListener = 0x4bd424, kListenerBase = 0x4bd54c, kGame = 0x4bd68c, kMissionFiles = 0x4bd6a4,
    kFindHostsCommand = 0x4bd924;
} // namespace hgn::play::tables
