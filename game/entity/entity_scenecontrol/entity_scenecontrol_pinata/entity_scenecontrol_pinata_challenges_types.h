#pragma once

// entity_scenecontrol_pinata_challenges, native: the pinata challenges scene controller's structures: its instance
// (792 bytes on the guest), the runtime it serialises (632 bytes, the context the party map's callbacks are given and
// the garden points at), its settings from the params' asset and the destination of a crate. Names follow the stage 1
// serialisers; the rest are proposed from what stage 1 does with them.

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "core/native_ptr.h"
#include "game/asset/asset_types.h"
#include "game/fs/fs_pending.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::avatar {

struct avatarInst_s;  // an object in the world (game/avatar)

}  // namespace detip::native::avatar

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataChallengesInst_s;

// The factory crate's bundles' load unit, kept in the guest's 472 bytes in the 32 bit check mode (the native load
// unit's own layout is the asset module's, smaller there).
inline constexpr uint32_t kChallengesGuestLoadUnitSize = 472;
union entitySceneControlPinataChallengesLoadUnit_u {
  asset::assetDbPackageManagerLoadUnit_s unit;
  uint8_t guestBytes[kChallengesGuestLoadUnitSize];
};

// challengeDestination_s: where a crate goes (8 bytes): its type (1 none, 2 a country's world challenge, 3 the
// tutorial) and its detail, the country for type 2.
struct challengeDestination_s {
  int32_t type;
  int32_t detail;
};

// The challenge settings the params' asset holds (32 bytes, copied whole): the least and most minutes a pinata is away,
// the reward in hundredths of its value, whether the factory opens and from what level, the value bonuses of the crate
// results, and the goal of a world challenge's stat.
struct entitySceneControlPinataChallengesSettings_s {
  uint32_t leastMinutes;    // +0x0C of the runtime
  uint32_t mostMinutes;     // +0x10
  float reward;             // +0x14
  uint32_t factoryOpens;    // +0x18
  uint32_t factoryLevel;    // +0x1C
  float bonusResult13;      // +0x20 results 1 and 3
  float bonusResult2;       // +0x24 result 2
  uint32_t goal;            // +0x28
};

// The factory ("factory", 12 bytes): its mode, set up, and whether the intro pip shows when a crate is made.
struct entitySceneControlPinataChallengesFactory_s {
  int32_t mode;
  uint32_t setup;
  uint32_t showIntroPipOnCrateCreation;
};

// The world challenges ("world", 20 bytes): the chosen destination, the country's latest challenge, whether a choice
// was made on the party map (handed to it and cleared) and whether the chosen challenge was met.
struct entitySceneControlPinataChallengesWorld_s {
  challengeDestination_s currentDestination;
  int32_t latestCountryChallengeIndex;
  uint32_t chosen;
  uint32_t met;
};

// The tutorial ("tutorial", 12 bytes): its mode (0 to 7), the script it runs and the tutorial requirement it opened (-1
// for none).
struct entitySceneControlPinataChallengesTutorial_s {
  int32_t mode;
  Ptr<void> script;  // pinatascriptInst_s
  int32_t challengeIndex;
};

// entitySceneControlPinataChallengesTheme_s: the completed records theme (aid_vincedata_pinata_themes_completedrecords),
// the dashboard theme the challenges unlock once Langston's computer records are complete, as the vincedata loader
// (assets/loaders/vincedata.cpp) gives it from content/vincedata/<name>.json (docs/native_install.md 10.4,
// Vincedata). On the console it was a content package (STFS) the game handed the dashboard by path. Its metadata keeps
// the package header's fields; its images are the PNG files installed beside the json, named from the json's folder.
struct entitySceneControlPinataChallengesTheme_s {
  uint32_t contentType = 0;                // 0x30000, a theme
  uint32_t titleId = 0;
  std::string titleName;
  std::vector<std::string> displayNames;  // one a dashboard language, in the header's order
  std::vector<std::string> descriptions;
  std::string thumbnail;
  std::string titleThumbnail;
  uint32_t dashStyle = 0;
  std::string guideTile;
  std::vector<std::string> wallpapers;
};

// The completed records theme's install ("themeUnlock", 36 bytes): waiting for it, its asynchronous result and the
// saving icon's handle.
struct entitySceneControlPinataChallengesThemeUnlock_s {
  uint32_t waiting;
  platform::AsyncResult_s install;
  uint32_t saving;
};

// entitySceneControlPinataChallengesRuntime_s: the challenges' runtime (632 bytes on the guest).
struct entitySceneControlPinataChallengesRuntime_s {
  Ptr<entitySceneControlPinataChallengesInst_s> owner;          // +0x000 the controller itself
  uint8_t unknown_04[8];                                        // +0x004 cleared by the construct
  entitySceneControlPinataChallengesSettings_s settings;        // +0x00C
  uint32_t gotSceneBegin;                                       // +0x02C
  int32_t lastRandomAccessory;                                  // +0x030
  Ptr<avatar::avatarInst_s> trapdoor;                           // +0x034 the factory, whose first locator of type 2 the crate follows
  Ptr<avatar::avatarInst_s> crate;                              // +0x038
  uint8_t unknown_3C[4];
  entitySceneControlPinataChallengesLoadUnit_u bundles;         // +0x040 the factory crate's bundles
  entitySceneControlPinataChallengesFactory_s factory;          // +0x218
  entitySceneControlPinataChallengesWorld_s world;              // +0x224
  entitySceneControlPinataChallengesTutorial_s tutorial;        // +0x238
  challengeDestination_s clientDestination;                     // +0x244 a client's, set to 255s by the construct
  uint32_t clientDone;                                          // +0x24C a client only marks the challenges done
  entitySceneControlPinataChallengesThemeUnlock_s themeUnlock;  // +0x250
  uint8_t unknown_274[4];
};

// entitySceneControlPinataChallengesInst_s: the challenges controller.
struct entitySceneControlPinataChallengesInst_s {
  scene::sceneControlObjInst_s base;
  entitySceneControlPinataChallengesRuntime_s runtime;  // +0xA0
};

// The characters of the settings asset's name in the controller's params.
inline constexpr uint32_t kChallengesSettingsNameSize = 128;

// entitySceneControlPinataChallengesParams_s: what the controller is built from (336 bytes on the guest): the settings
// asset's name after the scene controller's parameters (opened by name, assetManOpen 821D1C10).
struct entitySceneControlPinataChallengesParams_s {
  scene::sceneControlObjParams_s base;
  char settingsAid[kChallengesSettingsNameSize];  // +0xD0 an aid_ asset name
};

// The party map's data (supportPinataPartyMap, the scene's init data): the context, its three callbacks, the host's
// challenge requirements, the world challenge's goal (the context's +0x28) and its chosen destination when it is of
// type 2.
using entitySceneControlPinataChallengesFinishedFunc = void (*)(entitySceneControlPinataChallengesRuntime_s* context, uint32_t result, const challengeDestination_s* data);
using entitySceneControlPinataChallengesSkipFunc = void (*)(entitySceneControlPinataChallengesRuntime_s* context, const challengeDestination_s* data, uint32_t skip);
using entitySceneControlPinataChallengesAbilitiesFunc = void (*)(entitySceneControlPinataChallengesRuntime_s* context, const challengeDestination_s* data, uint32_t* a, uint32_t* b, uint32_t* c, uint32_t* d, uint32_t* chosen, uint32_t* f);

struct entitySceneControlPinataChallengesMapData_s {
  Ptr<entitySceneControlPinataChallengesRuntime_s> context;
  Fn<entitySceneControlPinataChallengesFinishedFunc> finished;
  Fn<entitySceneControlPinataChallengesSkipFunc> skip;
  Fn<entitySceneControlPinataChallengesAbilitiesFunc> abilities;
  Ptr<void> reqs;                                   // challengeRequirementInst_s
  uint32_t goal;
  Ptr<const challengeDestination_s> destination;    // null unless of type 2
};

// The crate result's data (its scene's init data): 1, its destination, the host's requirements and whether every
// country is done.
struct entitySceneControlPinataChallengesResultData_s {
  uint32_t one;
  uint8_t unknown_04[4];
  challengeDestination_s destination;
  Ptr<void> reqs;  // challengeRequirementInst_s
  uint32_t allDone;
};

// objMsgId_Scene_AvatarRemoved (160) and objMsgId_Pinata_Scene_AvatarSmashed (316), 12 bytes: the avatar first.
struct entitySceneControlPinataChallengesMsgAvatar_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
  uint8_t unknown_08[4];
};

// objMsgId_Pinata_UiAlertViewed (658, 8 bytes): the alert viewed.
struct entitySceneControlPinataChallengesMsgAlert_s {
  obj::objMsg_s header;
  uint32_t alert;
};

// objMsgId_PinataScript_QueryAutoPlayerStat (653, 16 bytes): the stat and tag asked about and the answer.
struct entitySceneControlPinataChallengesMsgQueryAutoStat_s {
  obj::objMsg_s header;
  uint32_t stat;
  int32_t tag;
  uint32_t answer;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataChallengesMsgAvatar_s) == 12 && sizeof(entitySceneControlPinataChallengesMsgQueryAutoStat_s) == 16);
static_assert(sizeof(entitySceneControlPinataChallengesResultData_s) == 24 && sizeof(entitySceneControlPinataChallengesMapData_s) == 28);
static_assert(sizeof(entitySceneControlPinataChallengesSettings_s) == 32 && sizeof(entitySceneControlPinataChallengesThemeUnlock_s) == 36);
static_assert(sizeof(entitySceneControlPinataChallengesRuntime_s) == 632 && offsetof(entitySceneControlPinataChallengesRuntime_s, settings) == 12 && offsetof(entitySceneControlPinataChallengesRuntime_s, bundles) == 64);
static_assert(offsetof(entitySceneControlPinataChallengesRuntime_s, factory) == 536 && offsetof(entitySceneControlPinataChallengesRuntime_s, world) == 548 && offsetof(entitySceneControlPinataChallengesRuntime_s, tutorial) == 568);
static_assert(offsetof(entitySceneControlPinataChallengesRuntime_s, clientDestination) == 580 && offsetof(entitySceneControlPinataChallengesRuntime_s, themeUnlock) == 592);
static_assert(sizeof(entitySceneControlPinataChallengesInst_s) == 792 && sizeof(entitySceneControlPinataChallengesParams_s) == 336);
#endif

}  // namespace detip::native::entity::scenecontrol
