#pragma once

// entity scenecontrol, native: what the scene controller classes share as types: their class ids in the class table
// (objDefId_e, from obj_def.cpp's table). Each controller's own instance, parameter and workspace structs are in the
// _types.h beside its source file; each starts with the scene controller (scene::sceneControlObjInst_s) as `base`.

#include <cstdint>

namespace detip::native::entity::scenecontrol {

// The scene controller classes' ids (objDefId_e). Every one derives from the scene controller (3).
inline constexpr int32_t kDefIdBootSec = 16;
inline constexpr int32_t kDefIdFx = 17;
inline constexpr int32_t kDefIdUI = 18;
inline constexpr int32_t kDefIdPinataAmbientTune = 114;
inline constexpr int32_t kDefIdPinataAttack = 115;
inline constexpr int32_t kDefIdPinataCameraSystem = 116;
inline constexpr int32_t kDefIdPinataDastardos = 117;
inline constexpr int32_t kDefIdPinataDedos = 118;
inline constexpr int32_t kDefIdPinataDoctor = 119;
inline constexpr int32_t kDefIdPinataBuilder = 120;
inline constexpr int32_t kDefIdPinataGarden = 121;
inline constexpr int32_t kDefIdPinataSubGarden = 122;
inline constexpr int32_t kDefIdPinataGenerator2 = 123;
inline constexpr int32_t kDefIdPinataHeadCamera = 124;
inline constexpr int32_t kDefIdPinataHelpers = 125;
inline constexpr int32_t kDefIdPinataHouseInteriorBedroom = 126;
inline constexpr int32_t kDefIdPinataHouseInteriorMateRoom = 127;
inline constexpr int32_t kDefIdPinataHunt = 128;
inline constexpr int32_t kDefIdPinataHunter = 129;
inline constexpr int32_t kDefIdPinataLive = 130;
inline constexpr int32_t kDefIdPinataMeet = 131;
inline constexpr int32_t kDefIdPinataFight2 = 132;
inline constexpr int32_t kDefIdPinataFactory = 133;
inline constexpr int32_t kDefIdPinataFightAudience = 134;
inline constexpr int32_t kDefIdPinataWind = 135;
inline constexpr int32_t kDefIdPinataMate = 136;
inline constexpr int32_t kDefIdPinataRuffians = 137;
inline constexpr int32_t kDefIdPinataSeedos = 138;
inline constexpr int32_t kDefIdPinataStork = 139;
inline constexpr int32_t kDefIdPinataScript = 140;
inline constexpr int32_t kDefIdPinataTinker = 141;
inline constexpr int32_t kDefIdPinataWeatherController = 142;
inline constexpr int32_t kDefIdPinataPlay = 143;
inline constexpr int32_t kDefIdPinataCursorControl = 144;
inline constexpr int32_t kDefIdPinataDigitalObjects = 145;
inline constexpr int32_t kDefIdPinataStatusBar = 146;
inline constexpr int32_t kDefIdPinataMateMiniGame = 147;
inline constexpr int32_t kDefIdPinataSlotMachine = 148;
inline constexpr int32_t kDefIdPinataChallenges = 149;
inline constexpr int32_t kDefIdPinataAchievements = 150;
inline constexpr int32_t kDefIdPinataCompetitionLobby2 = 151;
inline constexpr int32_t kDefIdPinataCompetitionManager = 152;
inline constexpr int32_t kDefIdPinataCompetitionRace2 = 153;
inline constexpr int32_t kDefIdPinataCompetitionShow = 154;
inline constexpr int32_t kDefIdPinataCredits = 155;
inline constexpr int32_t kDefIdPinataPestStartFights = 156;
inline constexpr int32_t kDefIdPinataJournal = 157;
inline constexpr int32_t kDefIdPinataFrontend = 158;
inline constexpr int32_t kDefIdPinataLeaderboardsWrite = 159;
inline constexpr int32_t kDefIdPinataLeaderboardsRead = 160;
inline constexpr int32_t kDefIdPinataIntroVideo = 161;
inline constexpr int32_t kDefIdPinataTitleGarden = 162;
inline constexpr int32_t kDefIdPinataStore = 163;
inline constexpr int32_t kDefIdPinataGardenFeature = 164;
inline constexpr int32_t kDefIdPinataNetCorrect = 165;
inline constexpr int32_t kDefIdPinataProfileShopLoad = 166;
inline constexpr int32_t kDefIdPinataDummyPlayer = 182;
inline constexpr int32_t kDefIdTestPinataActorPadControl = 183;

}  // namespace detip::native::entity::scenecontrol
