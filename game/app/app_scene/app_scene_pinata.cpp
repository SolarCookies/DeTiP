// app_scene_pinata, native: the game's scene callbacks (stage 1 game/app/app_scene/app_scene_pinata.cpp): what Viva
// Pinata sets up, ticks and clears around the scene stack.
//
// Not as on the guest: stage 1 builds the crate table and the digital objects' second list at 0x83A590A0 and
// 0x83A590B8 and clears the word at 0x83A590B4; the retail code (0x822AFEC8 on) builds them at 0x83A58FA0 and
// 0x83A58FB8 and clears 0x83A58FB4, which is what the accessors here stand for. The word at 0x82C33D44 that the init
// sets is read by nothing, so it is a static of this file.

#include <cstring>

#include "core/native.h"
#include "game/app/app_pending.h"
#include "game/app/app_scene.h"
#include "game/app/app_scene_pending.h"
#include "game/asset/asset.h"
#include "game/debug/debug_crate.h"
#include "game/debug/debug_drop.h"
#include "game/debug/debug_harm.h"
#include "game/debug/debug_meal.h"
#include "game/debug/debug_packet.h"
#include "game/debug/debug_records.h"
#include "game/debug/debug_strategy.h"
#include "game/debug/debug_watch.h"
#include "game/debug/debug_wear.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_memorycontainer.h"
#include "game/game/game_digitalobjects.h"
#include "game/garden/garden.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/live/live.h"
#include "game/photos/photo_release.h"
#include "game/player/player.h"
#include "game/player/player_pending.h"
#include "game/player/player_types.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::app {

namespace {

// The scene labels meSceneLoadCallback looks for (0x8212AEA0 on).
constexpr const char* kTextGarden = "garden";
constexpr const char* kTextArctic = "arctic";
constexpr const char* kTextDesert = "desert";
constexpr const char* kTextCredits = "credits";

// The profile script stats' bit array a new garden scene clears (pinatascriptPlayerStatInst_s.arrays[2], the
// profile's stats +0x08).
constexpr int kGardenStatsArray = 2;

// The inbox messages the digital objects' handler takes (crate and digital object offers).
constexpr uint32_t kDigitalObjectsMsgFirst = 468;
constexpr uint32_t kDigitalObjectsMsgLast = 471;
constexpr uint32_t kInboxWhiteNoise = 1;

// The block counts the crate table and the digital objects' list grow by.
constexpr int32_t kListAllocSize = 4;

// The game session's reset: its flags set to 1 and its choice to none.
constexpr uint32_t kSessionFlagsReset = 1;
constexpr uint32_t kSessionChoiceNone = 0xFFFFFFFFu;

// The profile online stats' states of a player signing in or out, which leave the online stats mode.
constexpr int32_t kOnlineStateSigningIn = 4;
constexpr int32_t kOnlineStateSigningOut = 5;

constexpr const char* kJuiceStatusParams = "pinatajuiceStatusParams";  // 0x8213BC88

// The message meAppInitCallback sends to thread 3 when it is done.
constexpr uint32_t kMsgAppInitDone = 18;
constexpr uint32_t kMsgAppInitDoneThread = 3;

// The word at 0x82C33D44 the init sets (nothing reads it).
int32_t appInitDone = 0;

}  // namespace

// meSceneLoadCallback(scene): a garden scene (not the arctic, desert or credits ones) starts with the static garden data
// cleared and the playing player's garden script stats wiped (the tutorial's player during the tutorial or the just for
// fun mode, else the local one).
void meSceneLoadCallback(appScene_s* scene) {
  const char* label = scene->sceneName;
  if (libcmt::strstr(label, kTextGarden) == nullptr) {
    return;
  }
  if (libcmt::strstr(label, kTextArctic) != nullptr || libcmt::strstr(label, kTextDesert) != nullptr || libcmt::strstr(label, kTextCredits) != nullptr) {
    return;
  }
  support::supportPinataSceneClearStaticGardenData();
  const player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return;
  }
  ds::dsBitArray_s* stats = player->profile->stats->arrays[kGardenStatsArray];
  gl::glMemClear1(stats->base, 0, stats->numberOfBytes);
}
DETIP_NATIVE(sub_822AFDA0, meSceneLoadCallback);

// meAppInitCallback(scene) (name from the beta's callback between meSceneLoadCallback and meAppTickCallback): the game
// modules started: players, live, the inbox handler, the crate table and the digital objects' list, profiles, the
// online stats and the game session reset, traps, the garden budget; loaded stats purged, the pinata juice status
// parameters loaded once, the obstacle removal set up. Then thread 3 is told the init is done.
void meAppInitCallback([[maybe_unused]] appScene_s* scene) {
  player::playerMainInit();
  game::gameLiveMainInit();
  live::liveMsgsInboxRegisterHandler(game::gameDigitalObjectsLiveMessageHandler, kDigitalObjectsMsgFirst, kDigitalObjectsMsgLast, kInboxWhiteNoise, nullptr);
  ds::dsList2ConstructX(support::supportPinataCrateGetTable(), static_cast<int32_t>(support::supportPinataCrateSize()), kListAllocSize, 0);
  ds::dsList2ConstructX(game::gameDigitalObjectsGetList(), static_cast<int32_t>(game::gameDigitalObjectsListBlockSize()), kListAllocSize, 0);
  *game::gameDigitalObjectsGetAddedCount() = 0;
  game::gameProfileInit();
  game::gameProfileOnlineStats_s* online = game::gameProfileGetOnlineStats();
  game::gameSession_s* session = game::gameSessionGetWorkspace();
  online->inPlay = 0;
  online->players[1] = nullptr;
  online->players[0] = nullptr;
  session->joinMode = 0;
  session->choice = kSessionChoiceNone;
  session->mode = 0;
  session->privateSlots = 0;
  session->flags = kSessionFlagsReset;
  appInitDone = 1;
  traps::trapsManagerInit();
  garden::gardenBudgetConstruct();
  stats::statsManager_s* stats = stats::statsManagerGetWorkspace();
  if (stats->initialised != 0) {
    support::supportCameronReleaseAssets();
    ds::dsMemoryContainerFreeAll(&stats->list, 1);
    stats::statsManagerClearLookup();
  }
  int32_t* juiceLoaded = pinatajuice::pinatajuiceStatusGetParamsLoaded();
  if (*juiceLoaded == 0) {
    uint8_t aid[asset::kAidSize] = {};
    game::gameAssetRefGetAid(kJuiceStatusParams, aid);
    // The status params asset (aid_misc_pinata_status_levels) keeps its generic record (docs/native_install.md 10.4,
    // Misc as native records); the console copied its 64 bytes.
    void* asset = asset::assetManOpen_821D1CD0(aid);
    if (asset != nullptr) {
      pinatajuice::pinatajuiceStatusSetParams(*static_cast<const asset::assetMiscRecord_s*>(asset));
    }
    asset::assetManCloseUnitX(asset::meFindUnitByData(asset));
    *juiceLoaded = 1;
  }
  support::supportPinataObstacleRemovalInit();
  thread::threadMsg_s* msg = nullptr;
  thread::threadMsgCreate(kMsgAppInitDone, kMsgAppInitDoneThread, &msg);
  thread::threadMsgSend(msg);
}
DETIP_NATIVE(sub_822AFE88, meAppInitCallback);

// meAppTickCallback(scene): the game modules ticked: digital objects, live, the session, profiles (the online stats mode
// left for a player in play who is signing in or out), traps and the garden budget.
void meAppTickCallback([[maybe_unused]] appScene_s* scene) {
  game::gameDigitalObjectsTick();
  photos::photoReleaseTick();  // native only: what a picture holds put into the player's hand
  debug::debugCrateTick();     // native only: the --give-crate test option
  debug::debugDropTick();      // native only: the --drop-file test option
  debug::debugStrategyTick();  // native only: the --strategy test option
  debug::debugWatchTick();     // native only: the --watch-pinata test option
  debug::debugMealTick();      // native only: the --meal test option
  debug::debugWearTick();      // native only: the --wear test option
  debug::debugHarmTick();      // native only: the --harm test option
  debug::debugPacketTick();    // native only: the --pour-packet test option
  debug::debugRecordsTick();   // native only: the --records test option
  game::gameLiveMainTick();
  game::gameSessionTick();
  game::gameProfileTick();
  const game::gameProfileOnlineStats_s* online = game::gameProfileGetOnlineStats();
  const int32_t inPlay = online->inPlay;
  if (inPlay == 1 || inPlay == 2) {
    const int32_t state = online->players[inPlay - 1]->state;
    if (state == kOnlineStateSigningOut || state == kOnlineStateSigningIn) {
      game::meGameProfileSetOnlineStatsMode(0);
    }
  }
  traps::trapsManagerTick();
  garden::gardenBudgetTick();
}
DETIP_NATIVE(sub_822B0068, meAppTickCallback);

}  // namespace detip::native::app
