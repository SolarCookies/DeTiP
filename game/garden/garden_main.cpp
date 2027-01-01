// garden_main, native: the garden itself (stage 1 game/garden/garden_main.cpp): its dimensions, the forest around it,
// finding the garden of the scenes showing, building it once its background is loaded, its tag table cache, its save
// and its destruction.

#include <algorithm>
#include <cmath>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/asset/asset_misc_types.h"
#include "game/astar/astar_support.h"
#include "game/budget/budget.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/ds/ds_list2.h"
#include "game/db/db.h"
#include "game/debug/debug_time.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dastardos.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians.h"
#include "game/garden/garden.h"
#include "game/garden/garden_pending.h"
#include "game/garden/garden_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/player/player.h"
#include "game/player/player_access.h"
#include "game/scene/scene_pinata_target.h"
#include "game/scene/scene_region.h"
#include "game/serialise/serialise.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_msg.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/tags/tags.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::garden {

using serialise::serialiseStream_s;
using namespace support;

namespace {

constexpr float kTimeLastBehind = 0.01f; // 820E62A4
constexpr float kTimeScaleStart = 120.0f;  // 821613FC
constexpr float kTimeUpdateEvery = 60.0f;  // 821611C0
constexpr float kNoWarp = -1.0f;           // 820F5ABC

// A tab entry that is not there reads as this value.
constexpr int32_t kNoTabEntryValue = 220;
constexpr uint32_t kActionEntryBytes = 16;  // a pinata scene action: its value, then +12 set when it changed

// The region of the scene's regions that is the garden's own (gardenRegionId_e 3), and the region kinds the A* rings
// are made around.
constexpr uint32_t kRegionGarden = 3;

// The first region of the scene's regions of the garden's kind, null for none.
scene::sceneRegion_s* GardenRegion(app::appScene_s* scene) {
  ds::dsList2_s& regions = scene->region.regionList;
  for (uint8_t* block = regions.base; block < regions.top.get(); block += sizeof(scene::sceneRegion_s)) {
    scene::sceneRegion_s* region = reinterpret_cast<scene::sceneRegion_s*>(block);
    if (region->regionId == kRegionGarden) {
      return region;
    }
  }
  return nullptr;
}

}  // namespace

// meCalculateForestHalfWidth(garden): the forest's half width, half the smaller extent of the scene's background on x
// and z, or 0 before the background is known.
int32_t meCalculateForestHalfWidth(const gardenMain_s* garden) {
  const scene::sceneExtentBounds_s& bounds = garden->scene->extent.bgBound;
  if (bounds.isValid == 0) {
    return 0;
  }
  const float smaller = std::min((bounds.max.x - bounds.min.x) * 0.5f, (bounds.max.z - bounds.min.z) * 0.5f);
  return ml::fpu::ConvertToInt32TowardZero(smaller);
}
DETIP_NATIVE(sub_824E0580, meCalculateForestHalfWidth);

// gardenMainGetGarden(): the garden of the first garden scene on the app scene stack, or null.
gardenMain_s* gardenMainGetGarden() {
  for (app::appSceneUnit_s& unit : app::appSceneGetWorkspace()->scenes) {
    if (unit.id != app::kAppSceneIdGarden) {
      continue;
    }
    return unit.scene != nullptr ? GardenOfScene(unit.scene) : nullptr;
  }
  return nullptr;
}
DETIP_NATIVE(sub_824E10D8, gardenMainGetGarden);

// gardenMainGetTopMostGardenScene(): the really active scene or the nearest of its parents that is a garden scene (the
// front end's, the main or a sub garden), or null.
app::appScene_s* gardenMainGetTopMostGardenScene() {
  const app::appSceneUnit_s* holder = app::appSceneGetWorkspace()->reallyActiveScene;
  if (holder == nullptr) {
    return nullptr;
  }
  for (app::appScene_s* scene = holder->scene; scene != nullptr; scene = app::appSceneGetParentScene(scene)) {
    if (::detip::native::support::supportSceneIsThisTheFrontEndGardenScene(scene) != 0 || ::detip::native::support::supportSceneIsThisTheMainGardenScene(scene) != 0 || ::detip::native::support::supportSceneIsThisASubGardenScene(scene) != 0) {
      return scene;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_824E1158, gardenMainGetTopMostGardenScene);

// meGardenMainUpdateDimensions(garden, width, widthReset, keepReset): the garden's width, half width and area (the old
// width and half width kept); without keepReset also the reset width and the hidden items' search radius.
void meGardenMainUpdateDimensions(gardenMain_s* garden, int32_t width, int32_t widthReset, uint32_t keepReset) {
  const int32_t prevWidth = garden->gardenWidth;
  garden->gardenWidth = width;
  const int32_t prevHalfWidth = garden->gardenHalfWidth;
  garden->prevGardenWidth = prevWidth;
  garden->prevGardenHalfWidth = prevHalfWidth;
  const int32_t area = static_cast<int32_t>(static_cast<uint32_t>(width) * static_cast<uint32_t>(width));
  garden->gardenArea = static_cast<float>(area);
  const int32_t halfWidth = ml::fpu::ConvertToInt32TowardZero(static_cast<float>(width) * 0.5f);
  garden->gardenHalfWidth = halfWidth;
  if (keepReset != 0) {
    return;
  }
  garden->gardenWidthReset = widthReset;
  garden->hiddenItems.searchRadius = static_cast<float>(halfWidth) - garden->hiddenItems.itemRadius;
}
DETIP_NATIVE(sub_824E1820, meGardenMainUpdateDimensions);

// meSetTabEntryValue(scene, entry, value) (name proposed): an action of the pinata scene (its 16 byte entries in the
// scene's actions) takes value and is marked changed, and the scene's button menu told the scene's actions changed.
// Returns 1, or 0 when the scene has no abilities or the action already has value (an action at address 0 counts as
// 220).
int32_t meSetTabEntryValue(gardenTabScene_s* tabScene, uint32_t entry, int32_t value) {
  ui::uiXuiScenePinata_s* const scene = reinterpret_cast<ui::uiXuiScenePinata_s*>(tabScene);
  if (scene->abilities == nullptr) {
    return 0;
  }
  int32_t* const unit = reinterpret_cast<int32_t*>(scene->actions.get() + entry * kActionEntryBytes);
  const int32_t current = unit != nullptr ? unit[0] : kNoTabEntryValue;
  if (current == value) {
    return 0;
  }
  unit[0] = value;
  unit[3] = 1;
  ui::XuiButtonMenuProxy_s* proxy = ui::XuiClass_Scene_Pinata___MeGetButtonMenuProxy(scene);
  if (proxy != nullptr) {
    ui::XuiButtonMenuProxy__NotifyActionChange(proxy, scene->scene.id, 0u);
  }
  return 1;
}
DETIP_NATIVE(sub_825C58F0, meSetTabEntryValue);

// gardenMainGetTopMostGarden(): the garden of the topmost garden scene, or null.
gardenMain_s* gardenMainGetTopMostGarden() {
  const app::appScene_s* scene = gardenMainGetTopMostGardenScene();
  return scene != nullptr ? GardenOfScene(scene) : nullptr;
}
DETIP_NATIVE(sub_825C5998, gardenMainGetTopMostGarden);

// AvatarInfoTab::CanBeSelected(tab): whether its scene takes the focus (+0x154).
uint32_t AvatarInfoTab__CanBeSelected(const gardenAvatarInfoTab_s* tab) {
  return reinterpret_cast<const ui::uiXuiScene_s*>(tab)->takesFocus;
}
DETIP_NATIVE(sub_825DAB60, AvatarInfoTab__CanBeSelected);

// gardenMainSetParameters(garden, width, height, depth, dimensions) (name from IDA): the garden's three extents
// (gardenMaxWidth, cursorLimitWidth, perimeterFixedWidth) and their halves (through float and truncated), then the
// dimensions updated, and the ui scene handle cleared.
void gardenMainSetParameters(gardenMain_s* garden, int32_t width, int32_t height, int32_t depth, uint32_t dimensions) {
  const float widthHalf = static_cast<float>(width) * 0.5f;
  const float heightHalf = static_cast<float>(height) * 0.5f;
  const float depthHalf = static_cast<float>(depth) * 0.5f;
  garden->gardenMaxWidth = width;
  garden->cursorLimitWidth = height;
  garden->perimeterFixedWidth = depth;
  garden->gardenMaxHalfWidth = ml::fpu::ConvertToInt32TowardZero(widthHalf);
  garden->cursorLimitHalfWidth = ml::fpu::ConvertToInt32TowardZero(heightHalf);
  garden->perimeterFixedHalfWidth = ml::fpu::ConvertToInt32TowardZero(depthHalf);
  meGardenMainUpdateDimensions(garden, static_cast<int32_t>(dimensions), 0, 0u);
  garden->uiSceneHandle = 0xFFFFFFFFu;
}
DETIP_NATIVE(sub_824E04C0, gardenMainSetParameters);

// gardenMainUpdateGardenWidthFromProfile(garden): the garden width saved in the active player's profile applied,
// unless there is no player or no saved width (-1). Returns 1 when it was applied.
int32_t gardenMainUpdateGardenWidthFromProfile(gardenMain_s* garden) {
  const player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return 0;
  }
  const int32_t width = *player::profileInstGetGardenWidth(player::playerInstGetProfile(player));
  if (width == -1) {
    return 0;
  }
  gardenMainUpdateGardenWidth(garden, width);
  return 1;
}
DETIP_NATIVE(sub_824E1050, gardenMainUpdateGardenWidthFromProfile);

// gardenMainUpdateGardenWidth(garden, width): the active player's profile keeps the width (unless this box is a
// client of a running session), the garden's dimensions and forest are updated, and a width that changed also resizes
// the perimeter, resets the ignored player points and marks the scene's tag count cache for a recount.
void gardenMainUpdateGardenWidth(gardenMain_s* garden, int32_t width) {
  const player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return;
  }
  if (!IsClientOfRunningSession()) {
    *player::profileInstGetGardenWidth(player::playerInstGetProfile(player)) = width;
  }
  if (garden == nullptr) {
    return;
  }
  const int32_t previous = garden->gardenWidth;
  meGardenMainUpdateDimensions(garden, width, 1, 0u);
  garden->forestHalfWidth = meCalculateForestHalfWidth(garden);
  if (garden->perimeter.widthThresholds == nullptr || width == previous) {
    return;
  }
  gardenPerimeterSetParameters(garden, width);
  gardenMainResetIgnorePlayerPoints(garden);
  // Retail quirk: with no diggable surface the original writes the flag at guest address 0x10BAB4 and hands the tick a
  // null surface; natively both need the surface.
  diggablesurface::diggablesurfaceInst_s* surface = SceneSurface(garden->scene);
  if (surface != nullptr) {
    surface->tagCountCacheInvalid = 1;
    diggablesurface::meTickTagCountCache(surface);
  }
}
DETIP_NATIVE(sub_824E0F30, gardenMainUpdateGardenWidth);

// j_XuiClass_Scene__CloseImmediately(scene, fromHandle): the jump to XuiClass_Scene::CloseImmediately, a slot of the
// garden's pinata scene class. (Stage 1 hands back r3 as the close leaves it; the native close returns nothing.)
void j_XuiClass_Scene__CloseImmediately(ui::uiXuiScene_s* scene, uint32_t fromHandle) {
  ui::XuiClass_Scene__CloseImmediately(scene, fromHandle);
}
DETIP_NATIVE(sub_825C5990, j_XuiClass_Scene__CloseImmediately);

namespace {

// The ring callbacks gardenAStarForEachRingPosition is given: the ring of the confined area and the garden's edge.
void ConfinedRingCallback(const gardenMain_s* garden, astar::aStarData_s* aStarData, const ml::mlVec* pos) {
  meResetAStarBoundaryNode(garden, aStarData, pos);
}

void EdgeRingCallback(const gardenMain_s* garden, astar::aStarData_s* aStarData, const ml::mlVec* pos) {
  meSetAStarBoundaryNode(garden, aStarData, pos);
}

// The garden's clock (supportPinataTimeMake, inlined): starting at the garden's start time, enabled, its curve from the
// garden's curve asset when it has one, sent to the other boxes once a minute, no time warp; a client waits for the
// host's time.
void MakeTime(gardenMain_s* garden, float start) {
  const uint8_t* curveAid = garden->timeSplineAid;
  pinata::pinataClockState_s* time = static_cast<pinata::pinataClockState_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(pinata::pinataClockState_s))));
  time->time = start;
  time->garden = garden;
  time->lastTime = start - kTimeLastBehind;
  time->daysPassed = 0;
  time->timeScale = kTimeScaleStart;
  time->updateTimer = kTimeUpdateEvery;
  uint64_t aidWord = 0;
  std::memcpy(&aidWord, curveAid, sizeof(aidWord));
  if (aidWord != 0) {
    time->curve = static_cast<const asset::assetMiscFloats_s*>(asset::assetManOpen_821D1CD0(curveAid));
  }
  time->enableTime = 1;
  const uint32_t client = live::liveSessionInstIsClient(0u);
  time->hasInitialNetSync = client == 0 ? 1u : 0u;
  time->warp.startTime = kNoWarp;
  time->warp.endTime = kNoWarp;
  garden->time = time;
  garden->playedSecs = 0.0f;
}

// The garden's fence (scenePinataFenceConstruct, inlined): its posts, its panels and its gates (the garden's maximum
// width and its half as a float).
void MakeFence(gardenMain_s* garden) {
  gardenFence_s* fence = static_cast<gardenFence_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(gardenFence_s))));
  fence->garden = garden;
  fence->posts = scene::scenePinataFencePostsConstruct(garden);
  gardenMain_s* owner = fence->garden;
  fence->panels = scene::scenePinataFencePanelsConstruct(owner->scene, owner);
  const gardenMain_s* fenceGarden = fence->garden;
  scene::scenePinataFenceGatesWorkspace_s* gates = static_cast<scene::scenePinataFenceGatesWorkspace_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(scene::scenePinataFenceGatesWorkspace_s))));
  gates->sizeOfGarden = fenceGarden->gardenMaxWidth;
  gates->gardenHalfWidth = static_cast<float>(fenceGarden->gardenMaxHalfWidth);
  fence->gates = gates;
  garden->fence = fence;
}

// The garden's labels: its own in the main garden scene; a sub garden takes the main garden's unless the main garden's
// app scene is active.
void MakeLabels(gardenMain_s* garden) {
  app::appScene_s* scene = garden->scene;
  if (scene != nullptr) {
    const app::appSceneUnit_s* unit = AppSceneHolding(scene);
    if (unit != nullptr && unit->id == app::kAppSceneIdGarden) {
      garden->label = ::detip::native::support::supportPinataLabelWorkspaceConstruct();
      return;
    }
  }
  if (::detip::native::support::supportSceneIsThisASubGardenScene(scene) == 0) {
    return;
  }
  const app::appSceneUnit_s* main = AppSceneOfId(app::kAppSceneIdGarden);
  const app::appSceneUnit_s* mainUnit = AppSceneHolding(main != nullptr ? main->scene.get() : nullptr);
  if (mainUnit != nullptr && mainUnit->tickIfNotActive != 0) {
    return;
  }
  garden->mainLabel = gardenMainGetGarden()->label;
}

}  // namespace

// gardenMainPostBackgroundConstruct(garden, fromSave): what the garden builds once its background is loaded: the
// forest's half width, the clock, the regions, the fence, the triggers, the labels, the perimeter box, the way points,
// the start marker's name, the A* confined area and edge ring, the perimeter, the hidden items, cleared paving, the
// global effects from their table, the butterfly evolve tables, cleared counts, and in a garden scene the shop.
void gardenMainPostBackgroundConstruct(gardenMain_s* garden, uint32_t fromSave) {
  garden->forestHalfWidth = meCalculateForestHalfWidth(garden);
  MakeTime(garden, garden->timeStart);
  debug::debugTitleTimeStart(garden);  // --title-time
  gardenRegionConstruct(garden);
  MakeFence(garden);
  scene::scenePinataTriggerWorkspace_s* triggers = static_cast<scene::scenePinataTriggerWorkspace_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(scene::scenePinataTriggerWorkspace_s))));
  triggers->garden = garden;
  triggers->triggerList = {};
  triggers->avatarList = {};
  garden->trigger = triggers;
  if (::detip::native::support::supportSceneIsThisASubGardenScene(garden->scene) != 0 && live::liveSessionInstIsClient(0u) != 0) {
    garden->time->hasInitialNetSync = 1;
  }
  MakeLabels(garden);
  gardenPerimeterBoxConstruct(garden);
  app::appScene_s* scene = garden->scene;
  if (scene->marker.list != nullptr) {
    meGetMarkers(&garden->wayPoints, scene);
  }
  libcmt::strncpy_s(garden->name, kGardenNameSize, "Garden Start", kGardenNameSize - 1);
  astar::aStarData_s* aStarData = garden->scene->aStar.data;
  if (aStarData != nullptr) {
    meCreateConfinedArea(garden, aStarData);
    const float halfWidth = static_cast<float>(garden->gardenHalfWidth);
    if (!(halfWidth == 0.0f)) {
      gardenAStarForEachRingPosition(garden, aStarData, halfWidth, EdgeRingCallback);
    }
  }
  gardenPerimeterConstruct(garden, fromSave);
  gardenHiddenItemsConstruct(garden);
  gl::glMemClear1(&garden->paving, 0, static_cast<uint32_t>(sizeof(garden->paving)));

  uint8_t aid[8];
  if (game::gameAssetRefGetAid("gardenGlobalEffectsTable", aid) != 0) {
    // Units past the table's end read what followed the asset on the console; natively they read 0.
    const auto* table = static_cast<const asset::assetMiscFloats_s*>(asset::assetManOpen_821D1CD0(aid));
    for (uint32_t unit = 1; unit < kGlobalEffectUnits; ++unit) {
      garden->globalEffects.types[unit].refCount = 0;
      garden->globalEffects.types[unit].value = unit < table->values.size() ? table->values[unit] : 0.0f;
    }
    asset::assetManCloseData(table);
  }

  uint8_t butterflyAid[8];
  gardenButterflyTables_s& tables = garden->butterfly;
  game::gameAssetRefGetAid(player::playerGetWorkspace()->justForFunFlag != 0 ? "butterflyEvolveTableJustForFun" : "butterflyEvolveTable", butterflyAid);
  if (asset::assetDbExists(butterflyAid) != 0) {
    tables.table = static_cast<const gardenButterflyEvolveTable_s*>(asset::assetManOpen_821D1CD0(butterflyAid));
    for (uint32_t index = 0; index < kButterflyTables; ++index) {
      tables.tables[index] = asset::assetManOpen_821D1CD0(tables.table->evolutions[index].requirement);
    }
  }

  garden->bouncerBoard.board = nullptr;
  std::vector<uint32_t>& allowedFlags = gardenBouncerBoardFlags(&garden->bouncerBoard).allowed;
  std::fill(allowedFlags.begin(), allowedFlags.end(), 0u);
  for (uint32_t& ignored : garden->harvestMenu.ignored) {
    ignored = 0;
  }
  app::appScene_s* gardenScene = garden->scene;
  if (::detip::native::support::supportSceneIsThisTheFrontEndGardenScene(gardenScene) != 0 || ::detip::native::support::supportSceneIsThisTheMainGardenScene(gardenScene) != 0 || ::detip::native::support::supportSceneIsThisASubGardenScene(gardenScene) != 0) {
    gardenShopInit(garden);
  }
}
DETIP_NATIVE(sub_824E05E0, gardenMainPostBackgroundConstruct);

// gardenMainResetIgnorePlayerPoints(garden): after the garden's size changed, in a scene with a garden region: the
// region's box set to the garden's half width, the A* confined area and its rings rebuilt, the way points remade (in
// a scene without markers of its own), the perimeter box rebuilt, the perimeter's stones remade, the white line
// updated, and the host sends the new size.
void gardenMainResetIgnorePlayerPoints(gardenMain_s* garden) {
  app::appScene_s* scene = garden->scene;
  if (GardenRegion(scene) == nullptr) {
    return;
  }
  const float halfWidth = static_cast<float>(garden->gardenHalfWidth);
  if (halfWidth > 0.0f) {
    scene::sceneRegion_s* region = GardenRegion(scene);
    region->box.position = {0.0f, 0.0f, 0.0f};
    region->box.radiusX = halfWidth;
    region->box.radiusY = 0.0f;
    region->box.radiusZ = halfWidth;
    region->box.yaw = 0.0f;
  }
  astar::aStarData_s* aStarData = scene->aStar.data;
  if (aStarData != nullptr) {
    if (garden->bgReset != 0) {
      meCreateConfinedArea(garden, aStarData);
    }
    const float confinedRadius = static_cast<float>(garden->prevGardenWidth) * 0.5f;
    gardenAStarForEachRingPosition(garden, aStarData, confinedRadius, ConfinedRingCallback);
    const float edgeRadius = static_cast<float>(garden->gardenHalfWidth);
    if (!(edgeRadius == 0.0f)) {
      gardenAStarForEachRingPosition(garden, aStarData, edgeRadius, EdgeRingCallback);
    }
  }
  if (scene->marker.list == nullptr) {
    gardenWayPointDestruct(garden);
    meGetMarkers(&garden->wayPoints, garden->scene);
  }
  gardenPerimeterBoxWorkspace_s& boxes = garden->perimeterBoxes;
  if (boxes.positions != nullptr) {
    gl::glMemFree(boxes.positions);
    boxes.positions = nullptr;
    boxes.count = 0;
  }
  gardenPerimeterBoxConstruct(garden);
  gardenPerimeterWorkspace_s& perimeter = garden->perimeter;
  if (perimeter.prevNumEdgeStones > 0) {
    gardenPerimeter_meSetMode(garden, &perimeter, perimeter.wantedMode);
  } else {
    meCreateStones(garden, garden->scene);
  }
  terrain_meUpdateWhiteLine(garden);
  if (live::liveSessionInstIsHosting(0u) != 0) {
    game::gameLiveSessionSyncSendGardenSize(garden);
  }
}
DETIP_NATIVE(sub_824E0D40, gardenMainResetIgnorePlayerPoints);

namespace {

constexpr uint32_t kTagCacheRecountDelay = 120;

// The owner of a pending crate that still counts: tag 42 (a crate), the crate's tag, and unless it is in class 0 or 2
// with a body whose arrived byte is clear.
constexpr uint32_t kOwnerCrateTag = 42;

// The player messages and stats the count reports.
constexpr uint32_t kMsgPlayerSpeciesQuery = 653;
constexpr uint32_t kSpeciesQueryLongest = 4;
constexpr uint32_t kMsgPlayerSetStat = 648;
constexpr uint32_t kStatResidents = 9301;
constexpr uint32_t kStatResidentsRaise = 9302;
constexpr uint32_t kStatClass2 = 9303;
constexpr uint32_t kStatClass2Raise = 9304;
constexpr uint32_t kStatClass27 = 9305;
constexpr uint32_t kStatClass27Raise = 9306;
constexpr uint32_t kStatMostOfOneRaise = 9307;
constexpr uint32_t kStatMostOfOneTag = 9308;
constexpr uint32_t kStatMostOfOne = 9309;
constexpr uint32_t kStatMostOfOneTagSet = 9310;
constexpr uint32_t kStatOldestRaise = 9317;
constexpr uint32_t kStatOldestTag = 9318;
constexpr uint32_t kStatHappiestRaise = 9319;
constexpr uint32_t kStatHappiestTag = 9320;
constexpr uint32_t kStatLongestRaise = 9322;
constexpr uint32_t kStatLongestTag = 9323;
constexpr uint32_t kNoTag = 1;

// The player messages the count sends: a stat set (648: the stat, its value) and the species query (653: the query, the
// tag, the answer).
struct playerStatMsg_s {
  obj::objMsg_s header;
  uint32_t stat;
  uint32_t value;
};

struct playerQueryMsg_s {
  obj::objMsg_s header;
  uint32_t query;
  uint32_t tag;
  uint32_t answer;
};

// A player stat message sent to the active player, when there is one.
void SendPlayerStat(uint32_t stat, uint32_t value) {
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return;
  }
  playerStatMsg_s msg;
  obj::objMsgInit(&msg.header, kMsgPlayerSetStat);
  msg.value = value;
  msg.stat = stat;
  player::playerInstSendMessage(player, &msg);
}

// A stat raised to value; when it was, the tag behind it set as the stat after it.
void RaiseStatWithTag(uint32_t stat, uint32_t value, uint32_t tagStat, uint32_t tag) {
  if (::detip::native::support::supportPinataMsg_RaisePlayerStat(stat, value) != 0) {
    ::detip::native::support::supportPinataMsg_Send_CheekilySetPlayerStat(tagStat, tag);
  }
}

// Whether a pending crate's owner no longer counts toward the garden.
bool CrateGone(const gardenPendingCrate_s* crate) {
  const avatar::avatarInst_s* owner = game::gameIdFindOwner(&crate->id, 1u, 1u);
  if (owner == nullptr || owner->objectInstance.tag != kOwnerCrateTag) {
    return true;
  }
  if (::detip::native::support::supportPinataAnimalGetBaseTag(owner->_pinata.tag) != crate->tag) {
    return true;
  }
  const int32_t tagClass = static_cast<int32_t>(owner->_pinata.tagClass);
  if (tagClass != 0 && tagClass != 2) {
    return false;
  }
  const uint8_t* arrived = avatar::avatarInstGetResidentFlag(owner);
  return arrived != nullptr && *arrived == 0;
}

// The avatar of the first counted node of the scene's avatar list from node on (one not being deleted), or null.
avatar::avatarInst_s* CountedAvatar(ds::dsLinkedListNode_s* node) {
  while (node != nullptr) {
    avatar::avatarInst_s* avatar = reinterpret_cast<avatar::avatarInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(avatar::avatarInst_s, avatarListNode));
    if (avatar->deleteListNode.prevPtr == nullptr) {
      return avatar;
    }
    node = node->nextPtr;
  }
  return nullptr;
}

}  // namespace

// gardenMainUpdateGardenTagTableCache(garden): with the main garden scene on the stack, the pending crates whose owner
// is gone dropped; then, when asked or once the scene clock passed the next recount (120 on), each counted avatar
// inside the garden's region counted by tag, and for the residents (class 0) the most of one tag, the oldest, the
// happiest and the one the player has had longest; the counts are sent to the active player as stats and the records
// raised.
void gardenMainUpdateGardenTagTableCache(gardenMain_s* garden) {
  const app::appSceneUnit_s* mainUnit = AppSceneOfId(app::kAppSceneIdGarden);
  if (mainUnit == nullptr) {
    return;
  }
  app::appScene_s* scene = mainUnit->scene;
  if (scene == nullptr) {
    return;
  }
  ds::dsList2_s* crates = garden->pendingCrates;
  if (crates != nullptr) {
    uint8_t* crate = crates->base;
    uint8_t* end = crates->top;
    while (crate < end) {
      if (CrateGone(reinterpret_cast<const gardenPendingCrate_s*>(crate))) {
        ds::dsList2RemoveBlock(garden->pendingCrates, crate);
        crate -= sizeof(gardenPendingCrate_s);
        end -= sizeof(gardenPendingCrate_s);
      }
      crate += sizeof(gardenPendingCrate_s);
    }
  }
  if (garden->tagTableCacheDirtyFlag == 0 && !(scene->timer.elapsedTicks > garden->tagTableCacheTimeUntilNextUpdate)) {
    return;
  }
  const uint32_t now = scene->timer.elapsedTicks;
  garden->tagTableCacheDirtyFlag = 0;
  garden->tagTableCacheTimeUntilNextUpdate = now + kTagCacheRecountDelay;
  float oldestAge = 0.0f;
  float happiest = 0.0f;
  uint32_t residents = 0;
  int32_t mostOfOne = 0;
  uint32_t class2Count = 0;
  uint32_t class27Count = 0;
  uint32_t mostOfOneTag = kNoTag;
  uint32_t oldestTag = kNoTag;
  uint32_t happiestTag = kNoTag;
  int32_t longest = 0;
  uint32_t longestTag = kNoTag;
  std::vector<int32_t>& tagTableCache = gardenMainTagTableCache(garden).counts;
  std::fill(tagTableCache.begin(), tagTableCache.end(), 0);
  const scene::sceneRegion_s* region = GardenRegion(scene);

  for (avatar::avatarInst_s* avatar = CountedAvatar(scene->obj.avatarListSentinel.nextPtr); avatar != nullptr; avatar = CountedAvatar(avatar->avatarListNode.nextPtr)) {
    const ml::mlVec& pos = avatar->position;
    bool inside;
    if (region->type == scene::kSceneRegionTypeCircle) {
      inside = DistanceXZ(pos, region->circle.position) < region->circle.radius;
    } else if (region->type == scene::kSceneRegionTypeBox) {
      inside = scene::sceneRegionBoxIsInRegionXZ(region, &pos) != 0;
    } else {
      continue;
    }
    if (!inside) {
      continue;
    }
    const int32_t tag = avatar->_pinata.tag;
    const int32_t count = tagTableCache[tag] + 1;
    tagTableCache[tag] = count;
    if (::detip::native::support::supportPinataTagClassify(tag) == 0) {
      ++residents;
      if (count > mostOfOne) {
        mostOfOne = count;
        mostOfOneTag = static_cast<uint32_t>(tag);
      }
      const pinatajuice::pinatajuiceInst_s* juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(avatar->_teamData.get());
      const gardenMain_s* avatarGarden = GardenOfScene(avatar->scene);
      const float age = avatarGarden->playedSecs - juice->creationPlayedTime;
      if (age > oldestAge) {
        oldestAge = age;
        oldestTag = static_cast<uint32_t>(tag);
      }
      // The "happiest" record compares the body's float at +1360, which the pinata body's serialiser names
      // distanceTravelled.
      const float happiness = pinataactor::PinataBodyOf(actor::ActorOf(avatar)->body)->distanceTravelled;
      if (happiness > happiest) {
        happiest = happiness;
        happiestTag = static_cast<uint32_t>(tag);
      }
      int32_t had = 0;
      player::playerInst_s* player = player::playerInstGetCurrentPlayer();
      if (player != nullptr) {
        playerQueryMsg_s query;
        obj::objMsgInit(&query.header, kMsgPlayerSpeciesQuery);
        query.tag = static_cast<uint32_t>(tag);
        query.query = kSpeciesQueryLongest;
        query.answer = 0;
        player::playerInstSendMessage(player, &query);
        had = static_cast<int32_t>(query.answer);
      }
      if (had > longest) {
        longest = had;
        longestTag = static_cast<uint32_t>(tag);
      }
    }
    const int32_t tagClass = ::detip::native::support::supportPinataTagClassify(tag);
    if (tagClass == 2) {
      ++class2Count;
    }
    if (tagClass == 27) {
      ++class27Count;
    }
  }

  SendPlayerStat(kStatResidents, residents);
  ::detip::native::support::supportPinataMsg_RaisePlayerStat(kStatResidentsRaise, residents);
  SendPlayerStat(kStatClass2, class2Count);
  ::detip::native::support::supportPinataMsg_RaisePlayerStat(kStatClass2Raise, class2Count);
  RaiseStatWithTag(kStatMostOfOneRaise, static_cast<uint32_t>(mostOfOne), kStatMostOfOneTag, mostOfOneTag);
  SendPlayerStat(kStatMostOfOne, static_cast<uint32_t>(mostOfOne));
  SendPlayerStat(kStatMostOfOneTagSet, mostOfOneTag);
  SendPlayerStat(kStatClass27, class27Count);
  ::detip::native::support::supportPinataMsg_RaisePlayerStat(kStatClass27Raise, class27Count);
  RaiseStatWithTag(kStatOldestRaise, static_cast<uint32_t>(ml::fpu::ConvertToInt64TowardZero(oldestAge)), kStatOldestTag, oldestTag);
  RaiseStatWithTag(kStatHappiestRaise, static_cast<uint32_t>(ml::fpu::ConvertToInt64TowardZero(happiest)), kStatHappiestTag, happiestTag);
  RaiseStatWithTag(kStatLongestRaise, static_cast<uint32_t>(longest), kStatLongestTag, longestTag);
}
DETIP_NATIVE(sub_824E1208, gardenMainUpdateGardenTagTableCache);

namespace {

// The node types of the garden's members.
constexpr uint32_t kTypePerimeter = static_cast<uint32_t>(-19512);
constexpr uint32_t kTypePerimeterBoxes = static_cast<uint32_t>(-19516);
constexpr uint32_t kTypeWayPoints = static_cast<uint32_t>(-30525);
constexpr uint32_t kTypeName = static_cast<uint32_t>(-19518);
constexpr uint32_t kTypeTotemPole = static_cast<uint32_t>(-30529);
constexpr uint32_t kTypeBouncerBoard = static_cast<uint32_t>(-30528);
constexpr uint32_t kTypeHarvestMenu = static_cast<uint32_t>(-30527);
constexpr uint32_t kTypeObstacle = static_cast<uint32_t>(-30531);
constexpr uint32_t kTypeHiddenItems = static_cast<uint32_t>(-30532);
constexpr uint32_t kTypeMateRecord = 35006;
constexpr uint32_t kTypeGlobalEffects = static_cast<uint32_t>(-30534);
constexpr uint32_t kTypeTrigger = static_cast<uint32_t>(-26516);
constexpr uint32_t kTypeTime = static_cast<uint32_t>(-19442);
constexpr uint32_t kTypeStork = static_cast<uint32_t>(-25500);
constexpr uint32_t kTypeSeedos = static_cast<uint32_t>(-25505);
constexpr uint32_t kTypeDastardos = static_cast<uint32_t>(-25523);
constexpr uint32_t kTypeRuffians = static_cast<uint32_t>(-25508);
constexpr uint32_t kTypeDedos = static_cast<uint32_t>(-25521);
constexpr uint32_t kTypeChallenges = static_cast<uint32_t>(-25530);
constexpr uint32_t kTypeHelpers = static_cast<uint32_t>(-25514);
constexpr uint32_t kTypeDoctor = static_cast<uint32_t>(-25519);
constexpr uint32_t kTypeBuilder = static_cast<uint32_t>(-25532);
constexpr uint32_t kTypeTinker = static_cast<uint32_t>(-25499);
constexpr uint32_t kTypeHunter = static_cast<uint32_t>(-25512);
constexpr uint32_t kTypeStore = static_cast<uint32_t>(-25502);

// The name as a structure of its own: the serialiser takes the name's characters.
int32_t NameSerialise(serialiseStream_s* stream, char (*name)[kGardenNameSize]) {
  return gardenNameWorkspace_Serialise(stream, *name);
}

// A structure holding one pointer (a scene controller's instance, the totem pole), serialised by serialise. A failed
// one fails the stream, and a read clears the pointer.
template <typename T>
void SerialisePointerStructure(serialiseStream_s* stream, Ptr<T>* field, const char* name, uint32_t nodeType, int32_t (*serialise)(serialiseStream_s*, Ptr<T>*)) {
  bool serialised = false;
  if (serialise::serialiseStreamRW_BeginStructureX(stream, field, name, nodeType, 1u) != 0) {
    serialise(stream, field);
    serialised = serialise::serialiseStreamRW_EndStructureX2(stream) != 0;
  }
  if (!serialised) {
    if (stream->streamType == serialise::kStreamRead && field != nullptr) {
      *field = nullptr;
    }
    stream->success = 0;
  }
}

// A scene controller's instance pointer saved as a structure of its own under pointerName.
template <const char* PointerName>
int32_t ControllerSerialise(serialiseStream_s* stream, Ptr<scene::sceneControlObjInst_s>* field) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(*field)));
  serialise::RWPointer(stream, field, PointerName);
  return 1;
}

int32_t ChallengesSerialise(serialiseStream_s* stream, Ptr<void>* field) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(*field)));
  serialise::RWPointer(stream, field, "runtime");
  return 1;
}

constexpr char kStorkController[] = "storkControllerInst";
constexpr char kSeedosController[] = "seedosControllerInst";
constexpr char kDedosController[] = "dedosControllerInst";
constexpr char kHelpersController[] = "helpersControllerInst";
constexpr char kDoctorController[] = "doctorControllerInst";
constexpr char kBuilderController[] = "builderControllerInst";
constexpr char kTinkerController[] = "tinkerControllerInst";
constexpr char kHunterController[] = "hunterControllerInst";
constexpr char kStoreController[] = "storeControllerInst";

// A field a read sets to -1 and any other stream stores back as it is.
template <typename T>
void ResetOnRead(serialiseStream_s* stream, T* field) {
  if (stream->streamType == serialise::kStreamRead) {
    *field = static_cast<T>(-1);
  }
}

}  // namespace

// gardenMainWorkspace_Serialise(stream, garden): the garden's dimensions and flags, then its members each as a
// structure of its own (perimeter, boxes, way points, name, totem pole, bouncer board, harvest menu, obstacle, hidden
// items), the 32 by 32 mate records, the turntables, the global effects, the triggers and clock it points to, the
// generator pointer, the scene controllers, three fields a read resets to -1, and the seconds played. Returns 1.
int32_t gardenMainWorkspace_Serialise(serialiseStream_s* stream, gardenMain_s* garden) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(gardenMain_s)));
  serialise::RWInt(stream, &garden->gardenWidth, "gardenWidth");
  serialise::RWInt(stream, &garden->gardenHalfWidth, "gardenHalfWidth");
  serialise::RWFloat(stream, &garden->gardenArea, "gardenArea");
  serialise::RWInt(stream, &garden->cursorLimitWidth, "cursorLimitWidth");
  serialise::RWInt(stream, &garden->cursorLimitHalfWidth, "cursorLimitHalfWidth");
  serialise::RWInt(stream, &garden->perimeterFixedWidth, "perimeterFixedWidth");
  serialise::RWInt(stream, &garden->perimeterFixedHalfWidth, "perimeterFixedHalfWidth");
  serialise::RWInt(stream, &garden->gardenMaxWidth, "gardenMaxWidth");
  serialise::RWInt(stream, &garden->gardenMaxHalfWidth, "gardenMaxHalfWidth");
  serialise::RWInt(stream, &garden->prevGardenWidth, "prevGardenWidth");
  serialise::RWInt(stream, &garden->prevGardenHalfWidth, "prevGardenHalfWidth");
  serialise::RWInt(stream, &garden->forestHalfWidth, "forestHalfWidth");
  serialise::RWBool(stream, &garden->bgReset, "bgReset");
  serialise::RWBool(stream, &garden->gardenWidthReset, "gardenWidthReset");
  serialise::RWBool(stream, &garden->activeForSave, "activeForSave");

  serialise::RWStructure(stream, &garden->perimeter, "perimeter", kTypePerimeter, 1u, gardenPerimeterWorkspace_Serialise);
  serialise::RWStructure(stream, &garden->perimeterBoxes, "perimeterBoxes", kTypePerimeterBoxes, 1u, gardenPerimeterBoxWorkspace_Serialise);
  serialise::RWStructure(stream, &garden->wayPoints, "wayPoints", kTypeWayPoints, 1u, gardenWayPointWorkspace_Serialise);
  serialise::RWStructure(stream, &garden->name, "name", kTypeName, 1u, NameSerialise);
  SerialisePointerStructure(stream, &garden->totemPole, "totemPole", kTypeTotemPole, gardenTotemPoleWorkspace_Serialise);
  serialise::RWStructure(stream, &garden->bouncerBoard, "bouncerBoard", kTypeBouncerBoard, 1u, gardenBouncerBoardWorkspace_Serialise);
  serialise::RWStructure(stream, &garden->harvestMenu, "harvestMenu", kTypeHarvestMenu, 1u, gardenHarvestMenuWorkspace_Serialise);
  serialise::RWStructure(stream, &garden->obstacle, "obstacle", kTypeObstacle, 1u, gardenObstacleWorkspace_Serialise);
  serialise::RWStructure(stream, &garden->hiddenItems, "hiddenItems", kTypeHiddenItems, 1u, gardenHiddenItemsWorkspace_Serialise);

  gardenMateRecord_s* record = garden->paving.grid;
  for (int32_t row = 0; row < kPavingCells; ++row) {
    stream->isSerialisingLoop = 1;
    for (int32_t column = 0; column < kPavingCells; ++column) {
      serialise::RWStructure(stream, record, "array[x]", kTypeMateRecord, 1u, gardenMateRecord_Serialise);
      ++record;
    }
    stream->isSerialisingLoop = 0;
  }
  serialise::RWInt(stream, &garden->paving.numTurntables, "numTurntables");
  serialise::RWStructure(stream, &garden->globalEffects, "globalEffects", kTypeGlobalEffects, 1u, gardenGlobalEffectsWorkspace_Serialise);

  // The triggers and the clock the garden points to; a failed read drops the pointer (the stream does not fail).
  if (serialise::serialiseStreamRW_BeginStructureX(stream, garden->trigger, "trigger", kTypeTrigger, 1u) != 0) {
    serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(scene::scenePinataTriggerWorkspace_s)));
    serialise::serialiseStreamRW_EndStructureX2(stream);
  } else if (stream->streamType == serialise::kStreamRead) {
    garden->trigger = nullptr;
  }
  if (serialise::serialiseStreamRW_BeginStructureX(stream, garden->time, "time", kTypeTime, 1u) != 0) {
    ::detip::native::support::supportPinataTimeWorkspace_Serialise(stream, garden->time);
    serialise::serialiseStreamRW_EndStructureX2(stream);
  } else if (stream->streamType == serialise::kStreamRead) {
    garden->time = nullptr;
  }
  serialise::RWPointer(stream, &garden->gen, "gen");

  SerialisePointerStructure(stream, &garden->stork, "stork", kTypeStork, ControllerSerialise<kStorkController>);
  SerialisePointerStructure(stream, &garden->seedos, "seedos", kTypeSeedos, ControllerSerialise<kSeedosController>);
  serialise::RWStructure(stream, &garden->dastardos, "dastardos", kTypeDastardos, 1u, entity::scenecontrol::entitySceneControlPinataDastardosWorkspace_Serialise);
  serialise::RWStructure(stream, &garden->ruffians, "ruffians", kTypeRuffians, 1u, entity::scenecontrol::entitySceneControlPinataRuffiansWorkspace_Serialise);
  SerialisePointerStructure(stream, &garden->dedos, "dedos", kTypeDedos, ControllerSerialise<kDedosController>);
  SerialisePointerStructure(stream, &garden->challenges, "challenges", kTypeChallenges, ChallengesSerialise);
  SerialisePointerStructure(stream, &garden->helpers, "helpers", kTypeHelpers, ControllerSerialise<kHelpersController>);
  SerialisePointerStructure(stream, &garden->doctor, "doctor", kTypeDoctor, ControllerSerialise<kDoctorController>);
  SerialisePointerStructure(stream, &garden->builder, "builder", kTypeBuilder, ControllerSerialise<kBuilderController>);
  SerialisePointerStructure(stream, &garden->tinker, "tinker", kTypeTinker, ControllerSerialise<kTinkerController>);
  SerialisePointerStructure(stream, &garden->hunter, "hunter", kTypeHunter, ControllerSerialise<kHunterController>);
  SerialisePointerStructure(stream, &garden->store, "store", kTypeStore, ControllerSerialise<kStoreController>);

  ResetOnRead(stream, &garden->shopBorder);
  ResetOnRead(stream, &garden->shopMenu);
  ResetOnRead(stream, &garden->uiSceneHandle);
  serialise::RWFloat(stream, &garden->playedSecs, "playedSecs");
  budget::SerialiseGardenBudget(stream);  // native only: the garden's budget type (docs/native_budget.md 6.2)
  return 1;
}
DETIP_NATIVE(sub_824E18B0, gardenMainWorkspace_Serialise);

namespace {

// The fence and its panels, posts and gates freed.
void DestructFence(gardenFence_s* fence) {
  scene::scenePinataFencePanels_s* panels = fence->panels;
  if (panels->grid != nullptr) {
    gl::glMemFree(panels->grid);
    panels->grid = nullptr;
  }
  gl::glMemFree(panels);
  scene::scenePinataFencePosts_s* posts = fence->posts;
  if (posts->grid != nullptr) {
    gl::glMemFree(posts->grid);
    posts->grid = nullptr;
  }
  gl::glMemFree(posts);
  gl::glMemFree(fence->gates);
  gl::glMemFree(fence);
}

// A label's texture released: its dbTexture and its renderer texture.
void ReleaseLabel(::detip::native::support::supportPinataLabel_s* label) {
  db::dbTextureReleaseDbTexture(&label->texture);
  render::Release(label->d3dTexture);
  label->d3dTexture = {};
}

// The labels' assets closed, their textures released, and the labels freed.
void DestructLabels(::detip::native::support::supportPinataLabelWorkspace_s* labels) {
  asset::assetManCloseData(labels->tagColours);
  asset::assetManCloseData(labels->globals);
  asset::assetManCloseData(labels->defaultTexture);
  asset::assetManCloseData(labels->plainTexture);
  asset::assetManCloseData(labels->spare);
  ReleaseLabel(&labels->own);
  ReleaseLabel(&labels->current);
  for (::detip::native::support::supportPinataLabel_s& player : labels->players) {
    ReleaseLabel(&player);
  }
  gl::glMemFree(labels);
}

// A dsList2 destructed (inlined): its blocks freed unless they are the spare list's, its fields cleared.
void DestructList(ds::dsList2_s* list) {
  uint8_t* first = list->base;
  if (first != nullptr && reinterpret_cast<uintptr_t>(first) != static_cast<uintptr_t>(-1) && ds::meKeepSpareList(list) == 0) {
    gl::glMemFree(list->base);
  }
  list->base = nullptr;
  list->top = nullptr;
  list->max = nullptr;
  list->listSize = 0;
  list->blockSize = 0;
  list->allocSize = 0;
}

}  // namespace

// The side tables (garden.h). A garden's structure is made cleared by its scene's construct, so the tables are made the
// first time they are asked for. The const forms make them too: the structure keeps a pointer, not the table.
gardenSpeciesFlags_s& gardenBouncerBoardFlags(gardenBouncerBoardWorkspace_s* board) {
  if (board->species == nullptr) {
    gardenSpeciesFlags_s* const flags = New<gardenSpeciesFlags_s>();
    const size_t species = tags::SpeciesCount();
    flags->unlockable.assign(species, 0u);
    flags->unlocked.assign(species, 0u);
    flags->allowed.assign(species, 0u);
    board->species = flags;
  }
  return *board->species;
}

const gardenSpeciesFlags_s& gardenBouncerBoardFlags(const gardenBouncerBoardWorkspace_s* board) {
  return gardenBouncerBoardFlags(const_cast<gardenBouncerBoardWorkspace_s*>(board));
}

gardenTagTableCache_s& gardenMainTagTableCache(gardenMain_s* garden) {
  if (garden->tagTableCache == nullptr) {
    gardenTagTableCache_s* const cache = New<gardenTagTableCache_s>();
    cache->counts.assign(static_cast<size_t>(tags::End()), 0);
    garden->tagTableCache = cache;
  }
  return *garden->tagTableCache;
}

const gardenTagTableCache_s& gardenMainTagTableCache(const gardenMain_s* garden) {
  return gardenMainTagTableCache(const_cast<gardenMain_s*>(garden));
}

// gardenMainDestruct(garden, last): everything the garden made freed or closed: the perimeter's stones and thresholds,
// the fence, the triggers, the labels, the perimeter boxes, the way points, the obstacles, the hidden items and paving
// cleared, the butterfly tables and the clock; the last destruct also clears the award being shown and the shops'
// lists. Then the pending crates and the garden itself are freed.
void gardenMainDestruct(gardenMain_s* garden, uint32_t last) {
  gardenPerimeterWorkspace_s& perimeter = garden->perimeter;
  meDeleteStones(garden, garden->scene, 0u);
  if (perimeter.widthThresholds != nullptr) {
    gl::glMemFree(perimeter.widthThresholds);
    perimeter.widthThresholds = nullptr;
  }
  if (garden->fence != nullptr) {
    DestructFence(garden->fence);
  }
  if (garden->trigger != nullptr) {
    gl::glMemFree(garden->trigger);
  }
  if (garden->label != nullptr) {
    DestructLabels(garden->label);
  }
  gardenPerimeterBoxWorkspace_s& boxes = garden->perimeterBoxes;
  if (boxes.positions != nullptr) {
    gl::glMemFree(boxes.positions);
    boxes.positions = nullptr;
    boxes.count = 0;
  }
  gardenWayPointDestruct(garden);
  if (garden->obstacle.initialised != 0) {
    ds::dsList2Destruct(&garden->obstacle.obstacleList);
    garden->obstacle.initialised = 0;
  }
  gardenHiddenItemsWorkspace_s& hidden = garden->hiddenItems;
  if (hidden.items != nullptr) {
    gl::glMemFree(hidden.items);
    hidden.items = nullptr;
  }
  gl::glMemClear1(&hidden, 0, static_cast<uint32_t>(sizeof(hidden)));
  gl::glMemClear1(&garden->paving, 0, static_cast<uint32_t>(sizeof(garden->paving)));
  gardenButterflyTables_s& tables = garden->butterfly;
  if (tables.table != nullptr) {
    asset::assetManCloseData(tables.table);
    tables.table = nullptr;
  }
  for (const Ptr<const void>& table : tables.tables) {
    if (table != nullptr) {
      asset::assetManCloseData(table);
    }
  }
  if (pinata::pinataClockState_s* time = garden->time; time != nullptr) {
    if (time->curve != nullptr) {
      asset::assetManCloseData(time->curve);
      time->curve = nullptr;
    }
    gl::glMemFree(time);
  }
  if (last != 0) {
    gl::glMemClear1(player::playerAwardsGetPendingAwardRecord(), 0, sizeof(player::playerAwardScript_s));
    for (gardenShopUnit_s& shop : garden->shops) {
      DestructList(&shop.items);
    }
  }
  if (ds::dsList2_s* crates = garden->pendingCrates; crates != nullptr) {
    ds::dsList2Destruct(crates);
    gl::glMemFree(crates);
    garden->pendingCrates = nullptr;
  }
  if (garden->bouncerBoard.species != nullptr) {  // native only: the side tables (garden.h)
    Delete(garden->bouncerBoard.species.get());
    garden->bouncerBoard.species = nullptr;
  }
  if (garden->tagTableCache != nullptr) {
    Delete(garden->tagTableCache.get());
    garden->tagTableCache = nullptr;
  }
  gl::glMemFree(garden);
}
DETIP_NATIVE(sub_824E0A30, gardenMainDestruct);

}  // namespace detip::native::garden
