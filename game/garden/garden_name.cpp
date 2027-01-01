// garden_name, native: the garden's name and the border it is shown in, and the obstacles the scene's markers place in
// the garden (stage 1 game/garden/garden_name.cpp).

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/budget/budget.h"
#include "game/ds/ds_list2.h"
#include "game/garden/garden.h"
#include "game/garden/garden_pending.h"
#include "game/garden/garden_support.h"
#include "game/marker/marker.h"
#include "game/player/player.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_mateminigameborder_types.h"

namespace detip::native::garden {

using serialise::serialiseStream_s;
using namespace support;

namespace {

// No name border waiting.
constexpr uint32_t kNoHandle = 0xFFFFFFFFu;

// The obstacle markers (marker type 37, marker_PinataPlaceTag_Structure_s), the blocks the obstacle list grows by,
// and the obstacles' second scale (0.5 at 820CC70C) and spawn flags.
constexpr uint32_t kMarkerObstacle = 37;
constexpr int32_t kObstacleListGrowth = 10;
constexpr float kObstacleScale2 = 0.5f;
constexpr uint32_t kObstacleSpawnFlags = 6;

// The auto player stat an obstacle's tag is asked through: an obstacle the player has already cleared is not placed.
constexpr uint32_t kStatObstacleCleared = 29;

// The obstacles' tag class.
constexpr int32_t kObstacleClass = 27;

// The aid of a tag's stats asset.
void StatsAidOfTag(int32_t tag, uint8_t* aid) {
  char name[stats::kAidTextSize];
  stats::statsCommonGetStatsAidFromTag(tag, name);
  asset::statsCommonGetStatsAidFromTag(name, aid);
}

// An obstacle made at its marker and added to the garden's list: its bundles loaded around the spawn, its idle
// animation set.
//
// Retail quirk: the original hands the bundle loader its load unit as its stack had it; natively the unit starts
// cleared.
void SpawnObstacle(gardenMain_s* garden, app::appScene_s* scene, marker::marker_PinataPlaceTag_Structure_s* marker, int32_t tag) {
  uint8_t aid[asset::kAidSize];
  asset::assetDbPackageManagerLoadUnit_s unit{};
  StatsAidOfTag(tag, aid);
  asset::assetDbPackageManagerLoadBundlesX(aid, &unit, 1u, 0);
  Ptr<avatar::avatarInst_s> obstacle = spawn::spawn_supportPinataCreateGeneralEx(scene, &marker->common.pos, &marker->common.pyr, tag, 0u, kObstacleSpawnFlags, marker->common.scale, kObstacleScale2);
  gardenObstacle_meSetIdleAnim(obstacle);
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&unit);
  ds::dsList2InsertAndSetBlock(&garden->obstacle.obstacleList, &obstacle);
}

// The next obstacle marker of the list after marker (the first with null), null for none.
//
// Retail quirk: a scene without a marker list hands the original guest address 0, whose word it reads as the marker
// count; natively there are no markers.
marker::marker_PinataPlaceTag_Structure_s* NextObstacleMarker(marker::markerList_s* list, marker::marker_PinataPlaceTag_Structure_s* marker) {
  if (marker != nullptr) {
    return reinterpret_cast<marker::marker_PinataPlaceTag_Structure_s*>(marker::markerListGetNextOfType(list, &marker->common, kMarkerObstacle));
  }
  if (list == nullptr || list->numMarkers == 0) {
    return nullptr;
  }
  marker::marker_Common_Structure_s* const first = marker::markerListFirstRecord(list);
  if (first->markerId == kMarkerObstacle) {
    return reinterpret_cast<marker::marker_PinataPlaceTag_Structure_s*>(first);
  }
  return reinterpret_cast<marker::marker_PinataPlaceTag_Structure_s*>(marker::markerListGetNextOfType(list, first, kMarkerObstacle));
}

}  // namespace

// gardenNameShowBorder(garden): the name border waiting to be shown (a MateMiniGameBorder, its classes looked up once,
// 0x83D21558 and 0x83D21554 on the guest) swoops in once it is not on its way out yet, and is no longer waiting.
//
// Retail quirk: when the handle gives no object the original reads the border from its stack as it was; natively
// nothing is shown.
void gardenNameShowBorder(gardenMain_s* garden) {
  const uint32_t handle = garden->uiSceneHandle;
  if (static_cast<int32_t>(handle) == -1) {
    return;
  }
  ui::uiXuiSystem_s* const xuiSystem = ui::uiSystemInstGetXuiSystem();
  if (xuiSystem == nullptr) {
    return;
  }
  const uint32_t object = ui::uiXuiHandleManagerGetObj(static_cast<ui::uiXuiHandleManager_s*>(ui::uiXuiSystemGetHandleManager(xuiSystem)), handle);
  auto* const border = reinterpret_cast<ui::uiMateMiniGameBorder_s*>(ui::uiXuiObjectFromHandleOfClass(object, u"MateMiniGameBorder", u"XuiScene"));
  if (border != nullptr && border->exiting == 0) {
    border->exiting = 1;
    border->finished = 0;
    ui::Border___MePlayAppearSwoopIn(&border->border);
  }
  garden->uiSceneHandle = kNoHandle;
}
DETIP_NATIVE(sub_824E3108, gardenNameShowBorder);

// gardenNameWorkspace_Serialise(stream, name): the name, 32 characters. Returns 1.
int32_t gardenNameWorkspace_Serialise(serialiseStream_s* stream, char* name) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, kGardenNameSize);
  serialise::RWString(stream, name, kGardenNameSize, "name");
  return 1;
}
DETIP_NATIVE(sub_824E31B8, gardenNameWorkspace_Serialise);

// gardenObstacleSpawnFromMarkers(garden): in the main garden on a box that is no client, each obstacle marker of the
// scene places its obstacle when its tag is usable, the game is not in the just for fun mode, the active player has
// not cleared it and the budget takes it (the budget's refusal recorded otherwise, its acceptance when it checked).
// The obstacle workspace is marked placed; in any other garden, or on a client, it is marked not placed.
void gardenObstacleSpawnFromMarkers(gardenMain_s* garden) {
  gardenObstacleWorkspace_s& obstacles = garden->obstacle;
  if (gardenMainGetGarden() != garden || live::liveSessionInstIsClient(0u) != 0) {
    obstacles.initialised = 0;
    return;
  }
  app::appScene_s* const scene = garden->scene;
  ds::dsList2ConstructX(&obstacles.obstacleList, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), kObstacleListGrowth, 0);
  marker::markerList_s* const list = scene->marker.list;
  for (marker::marker_PinataPlaceTag_Structure_s* marker = NextObstacleMarker(list, nullptr); marker != nullptr; marker = NextObstacleMarker(list, marker)) {
    const int32_t tag = marker->tag;
    if (::detip::native::support::supportPinataTagIsUsable(tag) == 0 || player::playerGetWorkspace()->justForFunFlag != 0) {
      continue;
    }
    if (::detip::native::support::supportPinataMsg_Send_QueryAutoPlayerStat(kStatObstacleCleared, tag, player::playerInstGetCurrentPlayer()) != 0) {
      continue;
    }
    // The original inlines the space check for each obstacle here (budget::CheckTag runs its rules).
    if (budget::CheckTag(tag, kObstacleClass, budget::CheckFrom::kSpaceCheck) == 0) {
      continue;
    }
    SpawnObstacle(garden, scene, marker, tag);
  }
  obstacles.initialised = 1;
}
DETIP_NATIVE(sub_824E3210, gardenObstacleSpawnFromMarkers);

}  // namespace detip::native::garden
