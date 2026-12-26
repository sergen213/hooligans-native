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
    kFindHostsCommand = 0x4bd924, kRunningMission = 0x4bda8c, kCheats = 0x4bdd4c, kBoxSelector = 0x4be35c, kMousePointer = 0x4be3f4, kPopupMenu = 0x4be82c, kTargetMark = 0x4bec64,
    kShortcutPanel = 0x4bf09c, kMessageWindow = 0x4bf294, kEngine = 0x4bf6bc, kPushArrow = 0x4bf94c, kPopupIcon = 0x4bfd84, kShowPopup = 0x4c01bc, kMiniMap = 0x4c033c, kMiniMapPanel = 0x4c079c,
    kPanel = 0x4c0994, kViewFrame = 0x4c0b8c, kPanelBack = 0x4c0fc4, kShortcut = 0x4c142c, kShortcutEnd = 0x4c1894, kChatBox = 0x4c1cec, kChatEdit = 0x4c1edc, kSpeechPage = 0x4c257c,
    kExtensionPanel = 0x4c2ba4, kTimer = 0x4c2dc4, kWaitWindow = 0x4c33ec, kNoButton = 0x4c35dc, kYesButton = 0x4c3b24, kWaitBackground = 0x4c406c,
    kInfoFiller = 0x4cda54, kSelectionPage = 0x4cda3c, kScrollPage = 0x4cda24, kUnitDetails = 0x4cda14, kHouseDetails = 0x4cd9fc, kPubDetails = 0x4cd9e4, kWeaponShopDetails = 0x4cd9cc, kDopeDetails =
    0x4cd9b4, kSexDetails = 0x4cd99c, kVehicleDetails = 0x4cd984, kShackDetails = 0x4cd96c, kHouseInside = 0x4cd954, kPubInside = 0x4cd93c, kUnitPage = 0x4cd92c, kWeaponInside = 0x4cd904, kDopeInside =
    0x4cd8dc, kSexInside = 0x4cd8bc, kHotelInside = 0x4cd8a4, kInfoPanel = 0x4cd6a4, kGirlScrollButton = 0x4c469c, kGroupIcon = 0x4c4c5c, kUnitIcon = 0x4c5094, kSelectAll = 0x4c54cc, kFace = 0x4c5a14,
    kScrollFaces = 0x4c5e4c, kHouseIcon = 0x4c63c4, kInfoLabel = 0x4c690c, kUpgradeAll = 0x4c6d44, kGradeButton = 0x4c728c, kDopeAll = 0x4c77d4, kSexAll = 0x4c7d1c, kGrab = 0x4c8264, kPose = 0x4c87f4,
    kStatBar = 0x4c8c9c, kBackButton = 0x4c9164, kPubIcon = 0x4c96ac, kRoundBell = 0x4c9bf4, kBeerSlider = 0x4ca13c, kBuyMan = 0x4ca6c4, kBuyAmmo = 0x4cac0c, kBuyWeapon = 0x4cb154, kBuyDope = 0x4cb69c,
    kDopeButton = 0x4cbbe4, kHireButton = 0x4cc12c, kVisitButton = 0x4cc674, kRecruitButton = 0x4ccbbc, kHealthBar = 0x4cd194;
} // namespace hgn::play::tables
