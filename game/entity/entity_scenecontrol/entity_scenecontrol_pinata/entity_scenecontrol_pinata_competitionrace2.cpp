// entity_scenecontrol_pinata_competitionrace2, native: the pinata race scene controller. The race keeps four racers
// running down lanes of a track that wraps under them, the items on the track, the drops the racers carry, the start
// lights, the hud, the podium cutscene and the results. Its draw is in entity_scenecontrol_pinata_competitionrace2_draw.cpp.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/app/app_frame_rate.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/avatar/avatar.h"
#include "game/cam/cam.h"
#include "game/db/db_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_fx/entity_avatar_fx_explodeparts.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cameratarget/entity_avatar_pinata_cameratarget_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competition_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competition_sounds.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competitionrace2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/support/support_pinata_competition.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_competition/ui_xui_ingame_competition_lobby_data.h"
#include "game/support/support_pinata_label_types.h"
#include "game/garden/garden.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_model.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/prim/prim_types.h"
#include "game/scenegraph/scenegraph_types.h"
#include "game/marker/marker.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/stats/stats.h"
#include "game/tags/tags.h"
#include "lib/crt/crt.h"
#include "ml/ml_fpu.h"
#include "ml/ml_rsqrt.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_verlet.h"

namespace detip::native::entity::scenecontrol {

namespace fpu = ml::fpu;

namespace {

using Race = entitySceneControlPinataCompetitionRace2Inst_s;
using RaceParams = entitySceneControlPinataCompetitionRace2Params_s;

constexpr float kFloatMax = std::bit_cast<float>(0x7F7FFFFFu);  // 0x82161304
constexpr float kFloatMin = std::bit_cast<float>(0x00800000u);  // 0x821614E8
constexpr float kListenRadius = 1500.0f;       // 0x821614A4

// The scene's mode while it goes away.
constexpr int32_t kSceneGoingAway = 9;

// The racers' colours (0x820E8FFC, 0x820E8FE8, 0x820E9008, 0x820E9004) and no colour (0x820E8FF8).
constexpr ml::mlColour_s kRacerColours[kRaceRacerCount] = {{0x00, 0x00, 0x00, 0xFF}, {0xFF, 0x00, 0x00, 0xFF}, {0x00, 0x00, 0x20, 0xFF}, {0x00, 0x60, 0x00, 0xFF}};
constexpr ml::mlColour_s kColourNone = {0xFF, 0xFF, 0xFF, 0xFF};

// The hud's lap counter and the racers' slot keys.
constexpr uint32_t kKeyPlayer = 22549;

float IntToFloat(int64_t value) {
  return static_cast<float>(static_cast<double>(value));
}

// The low word fctidz leaves of a float (stfiwx after fctidz).
int32_t LowWordTowardZero(float value) {
  return static_cast<int32_t>(static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(value))));
}

// Whether the race's scene is there and not going away.
bool SceneLive(const Race* race) {
  app::appScene_s* const scene = race->base.scene;
  return scene != nullptr && app::appSceneGetMode(scene) != kSceneGoingAway;
}

// A new avatar marked to sync over the network and told whether it can sync at all.
void MarkSynced(avatar::avatarInst_s* avatar) {
  obj::objInst_s* const object = &avatar->objectInstance;
  object->_netsync.properties |= 1u;
  object->_netsync.canUpdate = obj::meObjNetSyncCanSyncAtAll(object);
}

// The avatar at block `index` of a list of avatars.
avatar::avatarInst_s* AvatarAt(const ds::dsList2_s* list, uint32_t index) {
  return *reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(list->base.get() + static_cast<uint32_t>(list->blockSize) * index);
}

// The inlined dsList2Destruct: the data freed unless the list has none or keeps it as a spare, then the list emptied.
void ListDestruct(ds::dsList2_s* list) {
  uint8_t* const base = list->base;
  if (base != nullptr && ds::meKeepSpareList(list) == 0) {
    gl::glMemFree(list->base);
  }
  list->base = nullptr;
  list->top = nullptr;
  list->max = nullptr;
  list->listSize = 0;
  list->blockSize = 0;
  list->allocSize = 0;
}

// The inlined dsList2RemoveBlock of block `index`: the blocks after it moved down over it, the list one block shorter.
// The count is a half word that wraps; the block size is read again after the move.
void ListRemoveIndex(ds::dsList2_s* list, uint32_t index) {
  const uint32_t blockSize = list->blockSize;
  uint8_t* const block = list->base.get() + blockSize * index;
  uint8_t* const last = list->top.get() - blockSize;
  if (block < last) {
    std::memmove(block, block + blockSize, static_cast<std::size_t>(last - block));
  }
  list->listSize = static_cast<uint16_t>(list->listSize + 0xFFFFu);
  list->top = list->top.get() - list->blockSize;
}

// The racer of the race's table an entry is (0 to 3), 0 when it is none of them.
int32_t RacerIndex(const Race* race, const competitionRace2Racer_s* entry) {
  for (uint32_t i = 0; i < kRaceRacerCount; ++i) {
    if (entry == &race->racers[i]) {
      return static_cast<int32_t>(i);
    }
  }
  return 0;
}

// The camera's focus callback (camVirt_s +0x70, competitionRace2GetStartPos at 0x823B3B58) and its data (+0x74).
void RaceFocus(ml::mlVec* out, void* data) {
  competitionRace2GetStartPos(out, static_cast<const Race*>(data));
}

// The class's own steps, defined further on.
void meHandlePlayerLeftMessage(Race* race, uint8_t player);
void competitionRace2TickRacing(Race* race);
void competitionRace2ShowResults(Race* race);
void competitionRace2StartPodium(Race* race);
void meSetupActualPlayerAvatars(Race* race);
void competitionRace2CameraTick(Race* race);
void meSetupSurfaceData_ClusterEffect(Race* race);
void competitionRace2PlaceTrackPieces(Race* race);
void competitionRace2WrapTrackPieces(Race* race);

// The inlined sceneAvatarRemoveInstX: the scene's own native version.
void RemoveAvatar(avatar::avatarInst_s* avatar) {
  scene::sceneAvatarRemoveInstX(avatar);
}

// The race whose racers competitionRace2CompareRacers compares (0x83DBDBE8), set around the sort.
Race*& SortingRace() {
  static Race* race = nullptr;
  return race;
}

}  // namespace

namespace {

// The XUI classes of the race's scenes, looked up by name on first use (the guest's statics at 0x83D1FAAC and
// 0x83D1FAA8 for the hud, 0x83A5608C and 0x83A56088 for the results scene).
struct XuiClassPair {
  ui::uiXuiClass_s* own = nullptr;
  ui::uiXuiClass_s* base = nullptr;
};

XuiClassPair& HudClasses() {
  static XuiClassPair classes;
  return classes;
}

XuiClassPair& SceneClasses() {
  static XuiClassPair classes;
  return classes;
}

// The inlined X__GetObjectFromHandle of a ui class: the class and its base class looked up on the first call, then the
// handle's object. Retail leaves its frame's slot as it was when the handle is not an object; natively that is null.
void* ObjectOfClass(uint32_t handle, XuiClassPair& classes, const char16_t* name) {
  if (classes.own == nullptr) {
    classes.own = ui::uiXuiFindClass(name);
    classes.base = ui::uiXuiFindClass(u"XuiScene");
  }
  void* object = nullptr;
  ui::uiXuiObjectFromHandle(handle, &object);
  return object;
}

}  // namespace

// CompetitionHud__MeEnsureCompetitionHud(handle): the CompetitionHud object of a handle; the class and its XuiScene
// base are looked up on the first call.
ui::uiCompetitionHud_s* CompetitionHud__MeEnsureCompetitionHud(uint32_t handle) {
  return static_cast<ui::uiCompetitionHud_s*>(ObjectOfClass(handle, HudClasses(), u"CompetitionHud"));
}
DETIP_NATIVE(sub_823AF970, CompetitionHud__MeEnsureCompetitionHud);

// competitionRace2CompetitorFinishLap(competitor): one lap less, the competitor's lights refreshed and its lap marker
// collected; with no laps left a marker not yet hidden is hidden.
void competitionRace2CompetitorFinishLap(competitionRace2Competitor_s* competitor) {
  --competitor->laps;
  competitionRace2CompetitorShowLaps(competitor);
  competitionRace2CompetitorCollect(competitor, competitor->lapMarker, 0);
  if (competitor->laps != 0) {
    return;
  }
  avatar::avatarInst_s* const lane = competitor->lapMarker;
  const int32_t count = lane->_draw.hide;
  if (count <= 0) {
    lane->_draw.hide = count + 1;
  }
}
DETIP_NATIVE(sub_823B02B8, competitionRace2CompetitorFinishLap);

// competitionRace2CompetitorGetGroundPos(competitor, unused, out, pos): pos (or, when null, the competitor's avatar's
// position) with the competitor's height taken off z.
void competitionRace2CompetitorGetGroundPos(const competitionRace2Competitor_s* competitor, [[maybe_unused]] uint32_t unused, ml::mlVec* out, const ml::mlVec* pos) {
  ml::mlVec at;
  if (pos != nullptr) {
    at = *pos;
  } else {
    avatar::avatarPosGet(competitor->avatar, &at);
  }
  const float ground = at.z - competitor->radius;
  *out = {at.x, at.y, ground};
}
DETIP_NATIVE(sub_823B0330, competitionRace2CompetitorGetGroundPos);

// competitionRace2FindCompetitorAt(competitor, other): the first of the race's racers (the competitor's own avatar left
// out) whose solid volume meets the other avatar's on the ground, or null.
avatar::avatarInst_s* competitionRace2FindCompetitorAt(const competitionRace2Competitor_s* competitor, avatar::avatarInst_s* other) {
  avatar::avatarInst_s* found = nullptr;
  for (uint32_t i = 0; i < kRaceRacerCount && found == nullptr; ++i) {
    avatar::avatarInst_s* const racer = competitor->race->racers[i].avatar;
    if (racer == competitor->avatar.get()) {
      continue;
    }
    if (support::supportAvatarVolumeAreSolidIntersectingOtherAvatarXZ(racer, other) != 0) {
      found = racer;
    }
  }
  return found;
}
DETIP_NATIVE(sub_823B0398, competitionRace2FindCompetitorAt);

namespace {

// meGetSize(sizeInfo): the race's instance and parameter sizes (6984 and 1480 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<Race, RaceParams>(sizeInfo);
}
DETIP_NATIVE(sub_823B0720, meGetSize);

}  // namespace

// competitionRace2GetStartPos(out, race): the camera's focus.
void competitionRace2GetStartPos(ml::mlVec* out, const Race* race) {
  *out = race->startPos;
}
DETIP_NATIVE(sub_823B3B58, competitionRace2GetStartPos);

// competitionRace2TrackItemFree(item): the item's avatar leaves the scene (unless it was going already) and is
// forgotten, then both load units of its assets have their bundles freed and are let go.
void competitionRace2TrackItemFree(competitionRace2TrackItem_s* item) {
  avatar::avatarInst_s* const avatar = item->avatar;
  if (avatar != nullptr) {
    RemoveAvatar(avatar);
    item->avatar = nullptr;
  }
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(item->unitA);
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(item->unitB);
  gl::glMemFree(item->unitB);
  gl::glMemFree(item->unitA);
  item->unitB = nullptr;
  item->unitA = nullptr;
}
DETIP_NATIVE(sub_823AF810, competitionRace2TrackItemFree);

// competitionRace2TrackItemDestroy(item): a track item a racer ran into. Its avatar bursts into parts (spin 1, gravity
// 0.5) when its model's scene graph has extended joints to break into (as the crate's test) and it is in a scene, then
// the item is freed. Returns the effect on the racer by the item's kind: 904
// for kind 870, 905 for kind 900, else 901.
int32_t competitionRace2TrackItemDestroy(competitionRace2TrackItem_s* item) {
  avatar::avatarInst_s* const avatar = item->avatar;
  const db::dbModel_s* const model = avatar->_model.model;
  const scenegraph::dbScenegraph_s* const parts = model != nullptr ? model->runtime->scenegraph.get() : nullptr;
  if (parts != nullptr && parts->numExtendedJoints != 0 && avatar->scene != nullptr) {
    auto* const params = static_cast<entity::entityAvatarFxExplodePartsParams_s*>(gl::glMemAlloc(entity::entityAvatarFxExplodePartsParamsSize()));
    entity::entityAvatarFxExplodePartsParamsInit(params, avatar);
    params->spin = 1.0f;
    params->gravity = 0.5f;
    obj::objFactoryNewInstX(reinterpret_cast<obj::objParams_s*>(params));
    gl::glMemFree(params);
  }
  competitionRace2TrackItemFree(item);
  switch (item->kind) {
    case 870:
      return 904;
    case 900:
      return 905;
    default:
      return 901;
  }
}
DETIP_NATIVE(sub_823AF890, competitionRace2TrackItemDestroy);

// competitionRace2CompetitorCollect(competitor, pickup, remove): the competitor's avatar runs its callout 21 on the
// pickup, with the pickup's position and its scale's z in the effects' op code runtime (flags 1 and 64);
// the pickup leaves the scene when remove is set.
void competitionRace2CompetitorCollect(competitionRace2Competitor_s* competitor, avatar::avatarInst_s* pickup, uint32_t remove) {
  constexpr int32_t kCalloutCollect = 21;
  avatar::dbOpCodeRunTime_s* const params = avatar::avatarGetFxRunTime();
  params->wp = pickup->position;
  params->flags = avatar::kRunTimeHasWp | avatar::kRunTimeHasScale;
  params->scale = pickup->scale.z;
  avatar::avatarInst_s* const avatar = competitor->avatar;
  avatar::avatarCalloutExec(&avatar->_callout, kCalloutCollect, nullptr, params, avatar, pickup);
  if (remove != 0) {
    RemoveAvatar(pickup);
  }
}
DETIP_NATIVE(sub_823B0590, competitionRace2CompetitorCollect);

// competitionRace2CompetitorShowLaps(competitor): the three lap lights of the competitor's hud slot, lit for the laps it
// has left. Only while the ui shows a scene: the first id of its scene list, not -1, not 0xEEEEEEEE and inside the
// handle table.
void competitionRace2CompetitorShowLaps(const competitionRace2Competitor_s* competitor) {
  ui::uiXuiHandleManager_s* const manager = ui::uiXuiSystemGetHandleManager(ui::uiSystemInstGetXuiSystem());
  const uint32_t id = ui::uiXuiHandleManagerGetFirstSceneId(manager);
  if (id == 0xFFFFFFFFu || id == 0xEEEEEEEEu || (id & 0xFFFF0000u) >= 0x960000u) {
    return;
  }
  ui::uiCompetitionHud_s* const hud = CompetitionHud__MeEnsureCompetitionHud(ui::uiXuiHandleManagerGetObj(manager, id));
  const uint32_t slot = entity::CompetitorOf(competitor->avatar)->padNumber;
  const int32_t laps = competitor->laps;
  for (int32_t i = 0; i < 3; ++i) {
    ui::uiXuiElementSetShow(*ui::CompetitionHudLapLight(hud, slot, static_cast<uint32_t>(i)), i < laps ? 1u : 0u);
  }
}
DETIP_NATIVE(sub_823B0648, competitionRace2CompetitorShowLaps);

// competitionRace2CompetitorCollectAt(competitor, avatar, index): whether one of the race's other racers reached the
// avatar first. A racer one of whose carried avatars touches it collects that one and drops it from its list; failing
// that, a racer with laps left whose lap marker (not hidden) touches it finishes a lap. When one did, the competitor
// collects the avatar itself and drops block `index` of its own dropped list. Returns whether one did.
int32_t competitionRace2CompetitorCollectAt(competitionRace2Competitor_s* competitor, avatar::avatarInst_s* avatar, uint32_t index) {
  int32_t found = 0;
  for (uint32_t r = 0; r < kRaceRacerCount && found == 0; ++r) {
    avatar::avatarInst_s* const racer = competitor->race->racers[r].avatar;
    if (racer == competitor->avatar.get()) {
      continue;
    }
    competitionRace2Competitor_s* const other = &entity::CompetitorOf(racer)->race;
    const int32_t count = static_cast<int32_t>(other->dropped.listSize);
    for (int32_t i = 0; i < count && found == 0; ++i) {
      avatar::avatarInst_s* const carried = AvatarAt(&other->dropped, static_cast<uint32_t>(i));
      if (support::supportAvatarVolumeAreSolidIntersectingOtherAvatarXZ(carried, avatar) != 0) {
        found = 1;
        competitionRace2CompetitorCollect(other, AvatarAt(&other->dropped, static_cast<uint32_t>(i)), 1);
        ds::dsList2RemoveBlock(&other->dropped, other->dropped.base.get() + static_cast<uint32_t>(other->dropped.blockSize) * static_cast<uint32_t>(i));
      }
    }
    if (found != 0 || other->laps <= 0) {
      continue;
    }
    avatar::avatarInst_s* const lane = other->lapMarker;
    if (lane == nullptr || lane->_draw.hide > 0) {
      continue;
    }
    if (support::supportAvatarVolumeAreSolidIntersectingOtherAvatarXZ(lane, avatar) != 0) {
      competitionRace2CompetitorFinishLap(other);
      found = 1;
    }
  }
  if (found == 0) {
    return 0;
  }
  competitionRace2CompetitorCollect(competitor, avatar, 1);
  ListRemoveIndex(&competitor->dropped, index);
  return found;
}
DETIP_NATIVE(sub_823B0400, competitionRace2CompetitorCollectAt);

// competitionRace2GetHudWindow(race, out): the window of the track the hud shows around the middle of the racers'
// span, in whole laps of cells: out[0] the lap the middle falls in, out[1] the neighbour lap the middle is nearer to,
// both times the map's scale and 2. Returns 0 when the span starts inside the middle's lap and reaches past its
// start, else 1. The original traps on a lap of no cells.
int32_t competitionRace2GetHudWindow(const Race* race, float* out) {
  const int32_t low = race->windowFront;
  const int32_t high = race->windowBack;
  const uint32_t cell = race->tuning.cellsPerLap;
  if (cell == 0) {
    std::abort();
  }
  const int32_t middle = (low + high) / 2;
  const uint32_t cellIndex = static_cast<uint32_t>(middle) / cell;
  const uint32_t start = cell * cellIndex;
  int32_t result = 1;
  if (high > 0 && static_cast<int32_t>(static_cast<uint32_t>(high) - start) > 0 && static_cast<int32_t>(static_cast<uint32_t>(low) - start) < static_cast<int32_t>(cell)) {
    result = 0;
  }
  out[0] = IntToFloat(static_cast<int32_t>(start)) * race->mapScale * 2.0f;
  const uint32_t into = static_cast<uint32_t>(middle) - cellIndex * race->tuning.cellsPerLap;
  uint32_t next = cellIndex - 1;
  if (into >= (race->tuning.cellsPerLap >> 1)) {
    next = cellIndex + 1;
  }
  out[1] = IntToFloat(static_cast<int32_t>(next * race->tuning.cellsPerLap)) * race->mapScale * 2.0f;
  return result;
}
DETIP_NATIVE(sub_823B1D98, competitionRace2GetHudWindow);

// competitionRace2FindNearestRival(race, avatar, lane, gap): of the racers in the lane other than the avatar, the one
// nearest it along the track (null for none); *gap gets how far ahead of the avatar it is (FLT_MAX for none). A NaN gap
// is taken.
avatar::avatarInst_s* competitionRace2FindNearestRival(const Race* race, avatar::avatarInst_s* avatar, uint32_t lane, float* gap) {
  avatar::avatarInst_s* nearest = nullptr;
  *gap = kFloatMax;
  for (uint32_t i = 0; i < kRaceRacerCount; ++i) {
    avatar::avatarInst_s* const racer = race->racers[i].avatar;
    if (racer == avatar || lane != entity::CompetitorOf(racer)->lane.lane) {
      continue;
    }
    const float ahead = entity::CompetitorOf(racer)->distance - entity::CompetitorOf(avatar)->distance;
    if (!(std::fabs(*gap) <= std::fabs(ahead))) {
      *gap = ahead;
      nearest = racer;
    }
  }
  return nearest;
}
DETIP_NATIVE(sub_823B3D30, competitionRace2FindNearestRival);

// competitionRace2CompareRacers(a, b): the sort of the racers (pointers to racer entries of the race being sorted): the
// one further along the track first, then the lower racer, a coin toss between the same one.
int32_t competitionRace2CompareRacers(const void* a, const void* b) {
  const competitionRace2Racer_s* const first = *static_cast<const Ptr<competitionRace2Racer_s>*>(a);
  const competitionRace2Racer_s* const second = *static_cast<const Ptr<competitionRace2Racer_s>*>(b);
  const float firstDistance = entity::CompetitorOf(first->avatar)->distance;
  const float secondDistance = entity::CompetitorOf(second->avatar)->distance;
  if (!(firstDistance <= secondDistance)) {
    return -1;
  }
  if (firstDistance < secondDistance) {
    return 1;
  }
  const Race* const race = SortingRace();
  const int32_t firstIndex = RacerIndex(race, first);
  const int32_t secondIndex = RacerIndex(race, second);
  if (firstIndex < secondIndex) {
    return -1;
  }
  if (firstIndex > secondIndex) {
    return 1;
  }
  return static_cast<int32_t>(ml::NextRandomSeed()) > 0 ? -1 : 1;
}
DETIP_NATIVE(sub_823B40C0, competitionRace2CompareRacers);

// competitionRace2RacerHitTrackItems(race, racer): the first track item in the racer's lane at its whole distance (or
// one before it) is destroyed and dropped from the list; the host then applies the item's effect to the racer (how 3
// for effect 904, else 1) and stops looking.
void competitionRace2RacerHitTrackItems(Race* race, competitionRace2Racer_s* racer) {
  ds::dsList2_s* const items = &race->items;
  if (items->listSize == 0) {
    return;
  }
  bool looking = true;
  uint32_t i = 0;
  while (looking) {
    auto* const item = reinterpret_cast<competitionRace2TrackItem_s*>(items->base.get() + static_cast<uint32_t>(items->blockSize) * i);
    if (item->avatar != nullptr) {
      avatar::avatarInst_s* const avatar = racer->avatar;
      const uint32_t distance = static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(entity::CompetitorOf(avatar)->distance)));
      const uint32_t itemDistance = item->distance;
      if (item->lane == entity::CompetitorOf(avatar)->lane.lane && (itemDistance == distance || itemDistance - 1 == distance)) {
        const int32_t effect = competitionRace2TrackItemDestroy(item);
        item->avatar = nullptr;
        ds::dsList2RemoveBlockQuick(items, item);
        if (live::liveSessionInstIsHosting(1) != 0) {
          const uint32_t how = effect == 904 ? 3u : 1u;
          entity::entityAvatarPinataCompetitor_meTakePlace(racer->avatar, static_cast<uint32_t>(effect), how);
          looking = false;
        }
      }
    }
    ++i;
    if (!(i < items->listSize)) {
      break;
    }
  }
}
DETIP_NATIVE(sub_823B46C0, competitionRace2RacerHitTrackItems);

namespace {

// The plane the race's track lies on (floats at 0x8210A9EC: +8 and +24 the centre).
constexpr float kTrackCentreY = 10.0f;
constexpr float kTrackCentreX = 400.0f;

// The current camera's position, the origin without one.
ml::mlVec CurrentCameraPos() {
  const cam::camVirt_s* const camera = cam::camMainGetWorkspace()->virtCam;
  return camera != nullptr ? camera->pos : ml::mlVec{0.0f, 0.0f, 0.0f};
}

// meInstPreTilingDraw(inst): the scene's sun shadow around the current camera, brought onto the track's plane (with a
// radius of 1500, which the pass does not read).
void meInstPreTilingDraw(Race* inst) {
  const ml::mlVec camera = CurrentCameraPos();
  const float height = (camera.y - kTrackCentreY) * 0.0f + (camera.x - kTrackCentreX) * 0.0f + camera.z;
  const float along = height * 0.0f;
  ml::mlVec focus{along + kTrackCentreX, along + kTrackCentreY, height};
  scene::scenePinataLightingDirectionalShadowingPreTilingPassEx(inst->base.scene, &focus, kListenRadius);
}
DETIP_NATIVE(sub_823B47C0, meInstPreTilingDraw);

}  // namespace

// competitionRace2SoundPlay(race, index): looping sound `index` of the race starts again.
void competitionRace2SoundPlay(Race* race, uint32_t index) {
  competition::PlaySound(race->base.scene, race->sounds, kRaceSoundCount, index);
}
DETIP_NATIVE(sub_823B4868, competitionRace2SoundPlay);

// competitionRace2SoundsTick(race): the race's looping sounds fade.
void competitionRace2SoundsTick(Race* race) {
  competition::TickSounds(race->base.scene, race->sounds, kRaceSoundCount);
}
DETIP_NATIVE(sub_823B4958, competitionRace2SoundsTick);

// competitionRace2SetPlayerPrompt(race, unused, xuid): the hud's button prompt 22531 of the local player's lobby slot
// (4 when it has none), enabled in a running session for a player (xuid not 0), highlighted when that player is not the
// local one. A callback: it returns what the hud's prompt call answered, or 0 when there is no lobby or local user
// (the original leaves the race in r3 then).
uint32_t competitionRace2SetPlayerPrompt(Race* race, [[maybe_unused]] uint32_t unused, uint64_t xuid) {
  constexpr uint32_t kPromptPlayer = 22531;
  constexpr uint32_t kPromptKind = 6;
  ui::uiCompetitionLobby_s* const lobby = support::supportPinataCompetitionGetWorkspace()->lobby;
  if (lobby == nullptr) {
    return 0;
  }
  const uint32_t player = ui::uiSystemInstGetUserIndex();
  if (live::liveUserGroupGetMember(player) == 0) {
    return 0;
  }
  uint32_t slot = 0;
  while (slot < 4 && ui::CompetitionLobbySlotGetUser(ui::CompetitionLobbyGetSlot(lobby, slot)) != player) {
    ++slot;
  }
  const uint64_t* const own = live::liveUserGroupGetMemberXuid(player);
  if (own == nullptr) {
    return 0;
  }
  const uint32_t inSession = live::liveSessionsGetRunningState() == 1 ? 1u : 0u;
  const uint32_t enabled = inSession & (xuid != 0 ? 1u : 0u);
  const uint32_t highlighted = (*own != xuid ? 1u : 0u) & enabled;
  // The original returns what the prompts leave in r3; they return nothing.
  ui::CompetitionHud_SetSlotPrompts(race->hud, slot, kPromptPlayer, enabled, highlighted, kPromptKind);
  return 0;
}
DETIP_NATIVE(sub_823B5628, competitionRace2SetPlayerPrompt);

// entitySceneControlPinataCompetitionRace2_meCompetitionMessageHandler(sender, msg, size, address, race): the race's competition
// messages: 433 puts the race in mode 3; 438 brings each racer's three results and refreshes its avatar, then mode 5;
// 439 finishes the race. Returns 0.
uint32_t entitySceneControlPinataCompetitionRace2_meCompetitionMessageHandler([[maybe_unused]] live::liveSessionUser_s* sender, const uint8_t* msg, uint32_t size, [[maybe_unused]] const live::liveNetworkAddress_s* address, void* user) {
  Race* const race = static_cast<Race*>(user);
  uint32_t id = 0;
  net::netPackInstCompressFrom(live::liveMsgsGetNetPack(), msg, &id, 0, size);
  switch (static_cast<int32_t>(id & 0xFFFFu)) {
    case 433:
      meSetRaceMode(race, 3);
      break;
    case 438: {
      competitionRace2ResultsMsg_s results{};
      live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, &results, nullptr, nullptr, size);
      for (uint32_t i = 0; i < kRaceRacerCount; ++i) {
        competitionRace2Racer_s* const racer = &race->racers[i];
        racer->place = results.place[i];
        racer->reverse = results.reverse[i];
        racer->rank = results.rank[i];
        entity::entityAvatarPinataCompetitor_meResetReactions(racer->avatar);
      }
      meSetRaceMode(race, 5);
      break;
    }
    case 439: {
      uint8_t ignored[16];
      live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, ignored, nullptr, nullptr, size);
      competitionRace2Finish(race);
      break;
    }
    default:
      break;
  }
  return 0;
}
DETIP_NATIVE(sub_823B5990, entitySceneControlPinataCompetitionRace2_meCompetitionMessageHandler);

// competitionRace2CreateRacer(race, tag): a racer avatar of the tag from the race's avatar parameters: the tag's default
// model, the race as its owner, in the race's scene, synced. Returns the avatar, or null.
avatar::avatarInst_s* competitionRace2CreateRacer(Race* race, int32_t tag) {
  uint8_t aid[obj::kAidSize];
  obj::objParams_s* const params = obj::objParamsAssetOpenDuplicate(race->racerParamsAid);
  competitionRace2RacerParams_s* const racer = &entity::CompetitorParamsOf(params)->race;
  racer->tag = tag;
  racer->race = race;
  racer->mode = 4;
  racer->padIndex = 255;
  racer->user = 0xFF;
  racer->slot = 0xFFFFFFFFu;
  stats::statsManagerUnit_s* const unit = stats::meLoadStats(tag);
  stats::statsCommonGetDefaultModelAid(tag, aid);
  --unit->refCount;
  CopyAssetId(reinterpret_cast<avatar::avatarParams_s*>(params)->modelAid, aid);
  racer->role = 1;
  params->scene = race->base.scene;
  auto* const avatar = reinterpret_cast<avatar::avatarInst_s*>(obj::objFactoryNewInstX(params));
  gl::glMemFree(params);
  if (avatar != nullptr) {
    MarkSynced(avatar);
  }
  return avatar;
}
DETIP_NATIVE(sub_823B68C8, competitionRace2CreateRacer);

// competitionRace2CompetitorFree(competitor): the avatars of both the competitor's lists leave the scene, the lists are
// destroyed and the competitor's lap marker leaves the scene and is forgotten.
void competitionRace2CompetitorFree(competitionRace2Competitor_s* competitor) {
  for (ds::dsList2_s* const list : {&competitor->carried, &competitor->dropped}) {
    for (uint8_t* block = list->base; block < list->top.get(); block += list->blockSize) {
      RemoveAvatar(*reinterpret_cast<Ptr<avatar::avatarInst_s>*>(block));
    }
  }
  ListDestruct(&competitor->carried);
  ListDestruct(&competitor->dropped);
  avatar::avatarInst_s* const marker = competitor->lapMarker;
  if (marker != nullptr) {
    RemoveAvatar(marker);
  }
  competitor->lapMarker = nullptr;
}
DETIP_NATIVE(sub_823AFBA8, competitionRace2CompetitorFree);

namespace {

// The inlined class search of a tag in the class data (0x82BA4280), which the boot sorts by last tag before any race:
// the classifier's own search. (Until 2026-12-19 it searched an unsorted copy of the image's table.)
int32_t BudgetClassInlined(int32_t tag) {
  return support::supportPinataTagClassify(tag);
}

// The first marker of a type among the scene's markers: the list's first when it is of the type, else the next of the
// type after it; null for an empty list.
marker::marker_Common_Structure_s* FirstMarkerOfType(marker::markerList_s* markers, uint32_t type) {
  if (markers->numMarkers == 0) {
    return nullptr;
  }
  auto* const first = marker::markerListFirstRecord(markers);
  if (first->markerId == type) {
    return first;
  }
  return marker::markerListGetNextOfType(markers, first, type);
}

// The next avatar the scene ticks from a node of its avatar list: the first from `node` on that is not on its way out
// (its delete node's links clear), or null.
ds::dsLinkedListNode_s* NextTickedNode(ds::dsLinkedListNode_s* node) {
  while (node != nullptr && reinterpret_cast<avatar::avatarInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(avatar::avatarInst_s, avatarListNode))->deleteListNode.prevPtr != nullptr) {
    node = node->nextPtr;
  }
  return node;
}

// The race's tune taken off the scene's stream stack (when one plays) and forgotten.
void PopTune(Race* race) {
  scene::sceneStreamWorkspace_s* const streams = app::appSceneGetStreams(race->base.scene);
  if (scene::sceneStreamGetTuneCount(streams) != 0) {
    scene::mePopRefAtHeadOfStack(streams, scene::sceneStreamGetTuneStack(streams));
  }
  race->tuneRef = -1;
}

// The race's tune pushed on the scene's stream stack at full volume.
void PushTune(Race* race, uint32_t* tune) {
  race->tuneRef = scene::sceneStreamStackPushTune(app::appSceneGetStreams(race->base.scene), tune, 1.0f, 0);
}

// Every playing looping sound of the race released, its fade ended.
void StopSounds(Race* race) {
  for (competitionLoopingSound_s& sound : race->sounds) {
    if (competition::IsPlaying(&sound)) {
      competition::ReleaseSound(race->base.scene, &sound);
      sound.fadeLeft = 0.0f;
    }
  }
}

// The three effect emitters a racer holds released.
void ReleaseEmitters(avatar::avatarInst_s* avatar) {
  for (uint32_t i = 0; i < 3; ++i) {
    uint32_t& ref = entity::CompetitorOf(avatar)->emitterRefs[entity::kCompetitorReactionEmitter + i];
    if (ref != 0) {
      avatar::avatarEmitterReleaseFromRef(avatar, ref);
      ref = 0;
    }
  }
}

// The hud's start light one on (0 to 3, wrapping); nonzero when the lights are done.
uint32_t NextStartLight(ui::uiCompetitionHud_s* hud) {
  int32_t* const light = ui::CompetitionHudStartLight(hud);
  ++*light;
  if (*light > 3) {
    *light = 0;
  }
  return ui::CompetitionHud_ShowMessage(hud, static_cast<uint32_t>(*light));
}

// The scene's one shot sound of a hash at full volume.
void PlayOneShot(Race* race, const uint32_t* hash) {
  scene::sceneSfxOneShotHash(race->base.scene, hash, nullptr, nullptr, 1.0f);
}

// The hud's lap counter: the current lap over the laps of the race (L"%i" each), through the ui's text buffer.
void ShowLapCounter(ui::uiCompetitionHud_s* hud, uint32_t lap, uint32_t laps) {
  char16_t* const text = ui::uiGetTextBuffer();
  gl::glStringUnicodePrintf(text, 2048, u"%i", lap);
  ui::XuiTextElementSetText(ui::CompetitionHudLapText(hud), text);
  gl::glStringUnicodePrintf(text, 2048, u"%i", laps);
  ui::XuiTextElementSetText(ui::CompetitionHudLapsText(hud), text);
}

// The inlined glModelTexOverrideFree of a texture override of the race: its time and textures cleared, its mapping
// looked up once (by its name in its scenegraph), that mapping's own texture put back, and the override freed.
void FreeTextureOverride(gl::glModelTexOverride_s* texOverride) {
  gl::glModelTexOverrideRestore(texOverride);
  gl::glMemFree(texOverride);
}

// The live session the competition runs in, null for none.
live::liveSessionInst_s* RunningSession() {
  return live::liveSessionsGetInstanceSlot(1)->get();
}

// The message to each connected member of the running session (liveMsgsOutboxSendEx(0, 101, 1, msgId, channel,
// header, 0, 0, address, 0, 1, 0, 0)). The header's size is the message id's, so the outbox does not take it.
void SendHeaderToSessionMembers(uint32_t messageId, uint32_t channel, const void* header, [[maybe_unused]] uint32_t headerSize) {
  live::liveSessionInst_s* const session = RunningSession();
  if (session == nullptr) {
    return;
  }
  const int32_t state = live::liveSessionInstGetState(session);
  if (state != 2 && state != 4 && state != 3) {
    return;
  }
  const int32_t count = live::liveSessionInstGetMemberCount(session);
  live::liveSessionGroup_s* const members = live::liveSessionInstGetMembers(session);
  for (int32_t i = 0; i < count; ++i) {
    const int8_t member = static_cast<int8_t>(live::liveSessionInstGetMemberKey(session, static_cast<uint32_t>(i)));
    const live::liveConnection_s* const connection = live::liveSessionGroupGetConnection(members, member);
    if (connection == nullptr || (live::liveConnectionGetFlags(connection) & 1u) == 0) {
      continue;
    }
    void* const address = live::liveSessionGroupGetAddress(members, static_cast<uint32_t>(static_cast<uint8_t>(member)));
    if (address == nullptr) {
      continue;
    }
    live::liveMsgsOutboxSendEx(0, 101, 1, messageId, channel, header, nullptr, 0, address, 0, 1, 0, 0);
  }
}

// liveSessionSendMessage(1, 2, -1, 1, msgId, 4, data, 0, 0).
void SendRaceMessage(uint32_t messageId, const void* data, uint32_t dataSize) {
  live::liveSessionSendMessage(1, 2, 0xFFFFFFFFu, 1, messageId, 4, data, dataSize, 0);
}

}  // namespace

// competitionRace2CompetitorInit(competitor, avatar, race): a competitor set up for its avatar: no spin yet at 8 pi,
// the avatar's bounding cylinder height, its two lists of avatars, and its lap marker: a prop of tag 904 at the
// avatar's feet, owned by the avatar, synced, in mode 15, its hide count one up. Returns the new count, as the
// original leaves it in r3.
int32_t competitionRace2CompetitorInit(competitionRace2Competitor_s* competitor, avatar::avatarInst_s* avatar, Race* race) {
  constexpr int32_t kTagLapMarker = 904;
  constexpr uint32_t kPropMode = 15;
  constexpr float kSpinRate = std::bit_cast<float>(0x41C90FDBu);  // 0x821616C0, 8 pi
  prim::PrimCylinder_s cylinder{};
  ml::mlVec pos;
  competitor->spin = 0.0f;
  competitor->avatar = avatar;
  competitor->spinRate = kSpinRate;
  competitor->race = race;
  avatar::avatarVolumeUpdate(avatar);
  avatar::avatarVolumeCalculateBoundingCylinderX(competitor->avatar, &cylinder, 0xFFFFFFFFu, 0, 1);
  competitor->radius = cylinder.radius;
  ds::dsList2ConstructX(&competitor->carried, sizeof(Ptr<avatar::avatarInst_s>), 3, 0);
  ds::dsList2ConstructX(&competitor->dropped, sizeof(Ptr<avatar::avatarInst_s>), 3, 0);
  avatar::avatarPosGet(competitor->avatar, &pos);
  pos.z -= competitor->radius;
  garden::gardenBudgetSetException(kTagLapMarker, BudgetClassInlined(kTagLapMarker));
  const ml::mlRot_s zeroRot{};
  competitor->lapMarker = spawn::spawn_supportPinataCreateGeneralEx(avatar->scene, &pos, &zeroRot, kTagLapMarker, avatar, 16, 1.0f, 1.0f);
  MarkSynced(competitor->lapMarker);
  garden::gardenBudgetSetException(1, 46);
  MarkSynced(competitor->lapMarker);
  entity::entityAvatarPinataPropSetMode(competitor->lapMarker, kPropMode);
  avatar::avatarInst_s* const marker = competitor->lapMarker;
  ++marker->_draw.hide;
  return marker->_draw.hide;
}
DETIP_NATIVE(sub_823AF9E8, competitionRace2CompetitorInit);

// competitionRace2CompetitorTick(competitor, pos): the competitor's spin turns on by its avatar's step times the rate,
// its lap marker and the avatars it carries follow it on the ground (to pos when given, else to its avatar). Each
// avatar it dropped moves on by its velocity; one another racer reached first is that racer's, one a racer stands on
// knocks that racer, one 2500 or more from the competitor's avatar is gone (both collected and dropped from the
// list). With laps left, a racer on the lap marker is knocked and the competitor's lap is done: its lights and the
// marker's collect callout, the marker hidden when the last lap was done and it was not hidden yet.
void competitionRace2CompetitorTick(competitionRace2Competitor_s* competitor, const ml::mlVec* pos) {
  constexpr float kGoneDistance = 2500.0f;  // 0x82161700
  ml::mlVec ground;
  ml::mlVec at;
  avatar::avatarInst_s* const avatar = competitor->avatar;
  competitor->spin += avatar->_timer.secs * competitor->spinRate;
  competitionRace2CompetitorGetGroundPos(competitor, 0, &ground, pos);
  avatar::avatarPosSet(competitor->lapMarker, &ground);
  for (uint32_t i = 0; i < competitor->carried.listSize; ++i) {
    avatar::avatarInst_s* const carried = AvatarAt(&competitor->carried, i);
    if (pos != nullptr) {
      at = *pos;
    } else {
      avatar::avatarPosGet(competitor->avatar, &at);
    }
    const float height = competitor->radius;
    ground = {at.x, at.y, at.z - height};
    avatar::avatarPosSet(carried, &ground);
  }
  if (competitor->dropped.listSize != 0) {
    ds::dsList2_s* const list = &competitor->dropped;
    // Frame rate fix: the original moves what was thrown by its whole velocity each frame, so above 30 fps it flew faster
    // than the racers it was thrown at. Moved by the frame's console frames instead.
    const float frames = frame_rate::ConsoleFrames(frame_rate::FrameSeconds());
    for (int32_t i = 0; i < static_cast<int32_t>(competitor->dropped.listSize); ++i) {
      uint8_t* const block = list->base.get() + static_cast<uint32_t>(list->blockSize) * static_cast<uint32_t>(i);
      avatar::avatarInst_s* const dropped = *reinterpret_cast<Ptr<avatar::avatarInst_s>*>(block);
      const ml::mlVec vector = dropped->velocity * frames;
      avatar::avatarPosGet(dropped, &ground);
      const ml::mlVec place = vector + ground;
      ground = place;
      avatar::avatarPosSet(dropped, &ground);
      if (competitionRace2CompetitorCollectAt(competitor, dropped, static_cast<uint32_t>(i)) == 0) {
        bool gone = true;
        avatar::avatarInst_s* const racer = competitionRace2FindCompetitorAt(competitor, dropped);
        if (racer != nullptr) {
          entity::entityAvatarPinataCompetitor_meKnock(racer);
        } else {
          avatar::avatarPosGet(competitor->avatar, &at);
          const float distance = DistanceXZ(at, place);
          gone = !(distance < kGoneDistance);
        }
        if (gone) {
          competitionRace2CompetitorCollect(competitor, dropped, 1);
          ds::dsList2RemoveBlockQuick(list, block);
          --i;
        }
      }
    }
  }
  if (competitor->laps <= 0) {
    return;
  }
  avatar::avatarInst_s* const racer = competitionRace2FindCompetitorAt(competitor, competitor->lapMarker);
  if (racer == nullptr) {
    return;
  }
  entity::entityAvatarPinataCompetitor_meKnock(racer);
  --competitor->laps;
  competitionRace2CompetitorShowLaps(competitor);
  competitionRace2CompetitorCollect(competitor, competitor->lapMarker, 0);
  if (competitor->laps != 0) {
    return;
  }
  avatar::avatarInst_s* const marker = competitor->lapMarker;
  const int32_t count = marker->_draw.hide;
  if (count <= 0) {
    marker->_draw.hide = count + 1;
  }
}
DETIP_NATIVE(sub_823AFD18, competitionRace2CompetitorTick);

// competitionRace2CompetitorDrop(competitor, thrown, send): with laps left, the competitor drops one: a prop of its tag
// at its height along its avatar's facing (behind it when not thrown, and 15 up), thrown on at 75 a second along the
// facing when thrown, owned by its avatar, synced, standing ("stand1"), kept in its dropped list; the lap lights go one
// down and a last lap hides the marker. Sent to the session (message 446) when asked. Returns 1, or 0 with no laps
// left.
int32_t competitionRace2CompetitorDrop(competitionRace2Competitor_s* competitor, uint32_t thrown, uint32_t send) {
  constexpr uint32_t kMsgDrop = 446;
  constexpr uint32_t kPropMode = 15;
  constexpr float kThrowSpeed = 75.0f;  // 0x82BF8010, a float of the race's tuning data
  if (competitor->laps <= 0) {
    return 0;
  }
  ml::mlVec pos;
  ml::mlVec velocity;
  ml::mlRot_s rot;
  avatar::avatarRotGetDirectionVector(competitor->avatar, &velocity);
  const float inverse = ml::mlFastInvSqrt(LengthSq(velocity));
  const ml::mlVec normal = velocity * inverse;
  const float radius = competitor->radius;
  ml::mlVec offset = normal * radius;
  ml::mlVec speed{};
  if (thrown == 0) {
    offset *= -1.0f;
  } else {
    speed = normal * kThrowSpeed;
  }
  velocity = speed;
  avatar::avatarPosGet(competitor->avatar, &pos);
  --competitor->laps;
  pos.x += offset.x;
  pos.y = offset.y + 15.0f;
  pos.z += offset.z;
  competitionRace2CompetitorShowLaps(competitor);
  avatar::avatarRotGetPYR(competitor->lapMarker, &rot);
  const int32_t tag = competitor->tag;
  garden::gardenBudgetSetException(tag, support::supportPinataTagClassify(tag));
  avatar::avatarInst_s* const owner = competitor->avatar;
  avatar::avatarInst_s* const prop = spawn::spawn_supportPinataCreateGeneralEx(owner->scene, &pos, &rot, competitor->tag, owner, 16, 1.0f, 1.0f);
  MarkSynced(prop);
  garden::gardenBudgetSetException(1, 46);
  MarkSynced(prop);
  entity::entityAvatarPinataPropSetMode(prop, kPropMode);
  if (prop->_anim.table != nullptr) {
    const anim::animTableEntry_s* const entry = avatar::avatarAnimTableGetAnimTableEntry(prop, "stand1", nullptr);
    if (entry != nullptr) {
      avatar::avatarAnimTableSetAnimFromExternTableEntry(prop, prop->_anim.table, entry);
    }
  }
  if (competitor->laps == 0) {
    avatar::avatarInst_s* const marker = competitor->lapMarker;
    const int32_t count = marker->_draw.hide;
    if (count <= 0) {
      marker->_draw.hide = count + 1;
    }
  }
  avatar::avatarPosSet(prop, &pos);
  avatar::avatarVelocitySet(prop, &velocity);
  *static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsList2Insert(&competitor->dropped)) = prop;
  if (send != 0) {
    competitionRace2DropMsg_s msg;
    msg.hudSlot = entity::CompetitorOf(competitor->avatar)->padNumber;
    msg.pos = pos;
    msg.velocity = speed;
    msg.thrown = thrown;
    SendRaceMessage(kMsgDrop, &msg, sizeof(msg));
  }
  return 1;
}
DETIP_NATIVE(sub_823AFFC8, competitionRace2CompetitorDrop);

namespace {

// meInstConstruct(inst, params): the race from its parameters: the tuning block and the anim overrides (a misc asset), the
// tunes' and sounds' hashes, the track's textures opened, the racers with no place yet, the race's camera made the
// view, the camera's start position, the three looping sounds, the hud scene opened with its lap counter at 1 of the
// competition's laps, the race's live messages (423 to 456) handled, the track item list, and the audio's distance
// scale. Always 1.
int32_t meInstConstruct(Race* inst, const RaceParams* params, [[maybe_unused]] int32_t isSerialising) {
  constexpr uint32_t kSceneHud = 106;
  // The parameters' asset ids opened into the instance's texture slots, in the original's order.
  static constexpr struct {
    uint32_t aid;
    uint32_t texture;
  } kAssets[kRaceAssetCount] = {{0, 0}, {1, 1}, {2, 2}, {3, 3}, {4, 4}, {5, 5}, {7, 7}, {8, 9}, {6, 6}, {9, 11}, {10, 12}, {11, 13}, {12, 14}};
  inst->floatMax = kFloatMax;
  inst->floatMin = kFloatMin;
  if (&inst->tuning != &params->tuning) {
    inst->tuning = params->tuning;
  }
  void* const overrides = asset::assetManOpen_821D1CD0(params->trackAid);
  CopyAssetId(inst->cutsceneAid, params->cutsceneAid);
  inst->cutscene = nullptr;
  // Retail copies the overrides from address 0 when they did not open; natively overrides that did not open leave the
  // rows cleared.
  if (overrides != nullptr) {
    std::memcpy(&inst->animOverrides, overrides, sizeof(inst->animOverrides));
  } else {
    std::memset(&inst->animOverrides, 0, sizeof(inst->animOverrides));
  }
  asset::assetManCloseData(overrides);
  inst->startTune = params->tunes[0];
  inst->raceTune = params->tunes[1];
  inst->podiumTune = params->tunes[2];
  inst->finishOneShot = params->tunes[3];
  inst->lightOneShot = params->tunes[4];
  inst->unknown_138 = params->tunes[5];
  inst->leadLap = 0;
  inst->unknown_1968 = 0;
  inst->trackPiecesPlaced = 0;
  inst->wrapCell = 171;
  inst->groundVertices = render::BufferId{};
  inst->groundIndices = render::BufferId{};
  inst->layoutTexture = render::TextureId{};
  inst->bankTexture = render::TextureId{};
  for (const auto& entry : kAssets) {
    inst->textures[entry.texture] = static_cast<db::dbTexture_s*>(asset::assetManOpen_821D1CD0(params->assetAids[entry.aid]));
  }
  for (competitionRace2Racer_s& racer : inst->racers) {
    racer.place = 3;
    racer.rank = 3;
    racer.reverse = 0;
  }
  cam::camVirtInit(&inst->camera, "Race2 Camera", 1);
  cam::camManConnect(0, &inst->camera);
  cam::camManSetCameraViewX(0, "Race2 Camera");
  cam::camVirtSetFocusCallback(&inst->camera, RaceFocus, inst);
  ds::dsList2ConstructX(&inst->texOverrides, sizeof(Ptr<gl::glModelTexOverride_s>), 10, 0);
  inst->startPos = {0.0f, 0.0f, 0.0f};
  inst->tuneRef = -1;
  for (uint32_t i = 0; i < kRaceSoundCount; ++i) {
    competitionLoopingSound_s& sound = inst->sounds[i];
    gl::glMemClear1(&sound.unit, 0, sizeof(sound.unit));
    sound.unit.rpc.value = -1.0f;
    sound.unit.sfxRef = {};
    sound.unit.isFirstFrame = 1;
    sound.unit.rpc.variable[0] = 0;
    sound.fadeLeft = 0.0f;
    sound.volume = 1.0f;
    // The fade and the token: the race's start (5 seconds), its lap (5) and its finish (15).
    if (i == 0) {
      sound.fadeLength = 5.0f;
      sound.token = params->startSoundToken;
    } else if (i == 1) {
      sound.fadeLength = 5.0f;
      sound.token = params->lapSoundToken;
    } else {
      sound.fadeLength = 15.0f;
      sound.token = params->startSoundToken;
    }
  }
  inst->lastShadowValid = 0;
  inst->startsIdle = 0;
  // The original hands every member the seeds value 1 (support's definition still takes it by address).
  uint32_t seeds = 1;
  support::supportPinataCompetitionGetRandomNumberSeeds(0xFFFFFFFFu, &seeds);
  // The hud scene: its init with the race as its owner and the hud's block (the original's frame, the arena here).
  competitionRace2HudInit_s* const hudInit = New<competitionRace2HudInit_s>();
  ui::uiXuiSceneCreateInit_s* const init = New<ui::uiXuiSceneCreateInit_s>();
  init->owner = reinterpret_cast<obj::objInst_s*>(inst);
  hudInit->unknown_04 = 1;
  init->user = 0xFF;
  hudInit->callback = competitionRace2ButtonPromptCallback;
  init->parent = 0xFFFFFFFFu;
  init->data = hudInit;
  init->rendersToTexture = 0;
  uint32_t handle = 0;
  ui::uiXuiSystem_s* const system = ui::uiSystemInstGetXuiSystem();
  const uint32_t hudScene = ui::uiXuiSystemCreateScene(system, kSceneHud, &handle, init, 0, 0);
  ui::uiXuiSceneNavigateFirst(ui::uiXuiSystemGetRootHandle(system), handle, init->user);
  void* const hud = ObjectOfClass(ui::uiXuiHandleManagerGetObj(ui::uiXuiSystemGetHandleManager(system), hudScene), HudClasses(), u"CompetitionHud");
  Delete(init);
  Delete(hudInit);
  inst->results = nullptr;
  inst->hud = static_cast<ui::uiCompetitionHud_s*>(hud);
  inst->messageHandler = live::liveMsgsInboxRegisterHandler(entitySceneControlPinataCompetitionRace2_meCompetitionMessageHandler, 423, 456, 0, inst);
  CopyAssetId(inst->racerParamsAid, params->racerParamsAid);
  support::supportPinataCompetitionWorkspace_s* const competition = support::supportPinataCompetitionGetWorkspace();
  inst->laps = static_cast<int32_t>(competition->laps);
  ShowLapCounter(inst->hud, 1, competition->laps);
  inst->pointSeed = competition->shared[support::kCompetitionSharedClusterPointSeed];
  inst->nextPlace = 0;
  inst->finished = 0;
  inst->surfaceSeed = competition->shared[support::kCompetitionSharedClusterSurfaceSeed];
  ds::dsList2ConstructX(&inst->items, sizeof(competitionRace2TrackItem_s), 20, 0);
  audio::audioWorkspaceSetDistanceScalar(0, params->audioDistanceScale * audio::audioMainGetDistanceScalar());
  return 1;
}
DETIP_NATIVE(sub_823B07D8, meInstConstruct);

// meInstDestruct(inst): the race let go: its texture overrides, the surface grid, its live message handler, its four
// render resources, the track's textures, the racers' names, the camera, the track items, the audio's distance scale
// put back and the results' screen blur forgotten.
void meInstDestruct(Race* inst) {
  ds::dsList2_s* const overrides = &inst->texOverrides;
  uint8_t* const end = inst->texOverrides.top;
  if (end != inst->texOverrides.base.get()) {
    for (uint8_t* block = overrides->base; block < end; block += sizeof(Ptr<gl::glModelTexOverride_s>)) {
      auto* const slot = reinterpret_cast<Ptr<gl::glModelTexOverride_s>*>(block);
      FreeTextureOverride(*slot);
      *slot = nullptr;
    }
  }
  ds::dsList2Destruct(overrides);
  for (uint32_t i = 0; i < inst->tuning.rows; ++i) {
    gl::glMemFree(inst->surfaceGrid.get()[i]);
    inst->surfaceGrid.get()[i] = nullptr;
  }
  gl::glMemFree(inst->surfaceGrid);
  inst->surfaceGrid = nullptr;
  if (inst->messageHandler != 0) {
    live::liveMsgsInboxUnregisterHandler(inst->messageHandler);
  }
  inst->messageHandler = 0;
  competitionRace2ReleaseSetupMeshes(inst);
  if (inst->groundVertices) {
    render::Release(inst->groundVertices);
    inst->groundVertices = render::BufferId{};
  }
  if (inst->groundIndices) {
    render::Release(inst->groundIndices);
    inst->groundIndices = render::BufferId{};
  }
  if (inst->layoutTexture) {
    render::Release(inst->layoutTexture);
    inst->layoutTexture = render::TextureId{};
  }
  if (inst->bankTexture) {
    render::Release(inst->bankTexture);
    inst->bankTexture = render::TextureId{};
  }
  for (const uint32_t texture : {0u, 1u, 2u, 3u, 4u, 5u, 7u, 9u, 11u, 12u, 13u, 14u, 6u}) {
    asset::assetManCloseData(inst->textures[texture]);
    inst->textures[texture] = nullptr;
  }
  for (competitionRace2Racer_s& racer : inst->racers) {
    if (racer.name != nullptr) {
      gl::glMemFree(racer.name);
    }
    racer.name = nullptr;
  }
  cam::camVirtSetFocusCallback(&inst->camera, nullptr, nullptr);
  cam::camManDisconnect(&inst->camera);
  ds::dsList2_s* const items = &inst->items;
  for (uint32_t i = 0; i < items->listSize; ++i) {
    competitionRace2TrackItemFree(reinterpret_cast<competitionRace2TrackItem_s*>(items->base.get() + static_cast<uint32_t>(items->blockSize) * i));
  }
  ListDestruct(items);
  audio::audioWorkspaceSetDistanceScalar(0, audio::audioMainGetDistanceScalar());
  fx::effectScreenBlur* const blur = inst->blur;
  if (blur != nullptr) {
    fx::effectScreenBlurRelease(blur);
    inst->blur = nullptr;
  }
}
DETIP_NATIVE(sub_823B0D98, meInstDestruct);

// meInstMessage(inst, msg): the controller leaving (167) stops the looping sounds and frees the podium cutscene;
// starting (163, unless the scene is going away) sets the track's scale (40), the surface, the racers' scale (half of
// it), colours and lane values, the first mode (1, or 0 when it starts idle), the camera and the scene's done
// callback; a player leaving (128, when its +5 is 1) is handled; leaving the race (181) closes the hud and the
// results; 711 waits for the graphics thread and frees every texture override. Then the scene controller's handling.
void meInstMessage(Race* inst, obj::objMsg_s* msg) {
  switch (static_cast<int32_t>(msg->id)) {
    case 167: {
      app::appScene_s* const scene = inst->base.scene;
      StopSounds(inst);
      if (inst->cutscene != nullptr) {
        cutscene::cutsceneInstFree(inst->cutscene, app::appSceneGetCutscenes(scene));
        inst->cutscene = nullptr;
      }
      break;
    }
    case 163: {
      if (!SceneLive(inst)) {
        break;
      }
      inst->scale = 40.0f;
      inst->mapScale = 40.0f;
      meSetupSurfaceData_ClusterEffect(inst);
      for (uint32_t i = 0; i < kRaceRacerCount; ++i) {
        competitionRace2Racer_s& racer = inst->racers[i];
        racer.laneParamA = 4;
        racer.laneParamB = 1;
        racer.scale = inst->scale * 0.5f;
        racer.colour = kRacerColours[i];
      }
      meSetRaceMode(inst, inst->startsIdle != 0 ? 0u : 1u);
      competitionRace2CameraTick(inst);
      app::appSceneSetDoneCallback(inst->base.scene, meSetDoneCallback);
      break;
    }
    case 128: {
      const auto* const left = reinterpret_cast<const uint8_t*>(msg);
      if (left[5] == 1) {
        meHandlePlayerLeftMessage(inst, left[4]);
      }
      break;
    }
    case 181: {
      ui::CompetitionHud_Close(inst->hud, 0);
      inst->hud = nullptr;
      ui::uiXuiScene_s* const results = inst->results;
      if (results != nullptr) {
        ui::uiXuiSceneMeCloseFromHandle(results);
        const uint32_t object = ui::uiXuiHandleManagerGetObj(ui::uiXuiSystemGetHandleManager(ui::uiXuiSceneGetSystem(results)), ui::uiXuiSceneGetHandle(results));
        if (object != 0) {
          ui::uiXuiSceneInterruptTransitions(object);
          ui::uiXuiDestroyObject(object);
        }
        inst->results = nullptr;
      }
      break;
    }
    case 711: {
      // Every override taken off the front of the list (its texture put back first), as many times as it had them.
      ds::dsList2_s* const overrides = &inst->texOverrides;
      uint8_t* const first = overrides->base;
      uint8_t* const top = overrides->top;
      app::appScene_s* const scene = inst->base.scene;
      if (first < top) {
        for (std::size_t left = static_cast<std::size_t>((top - first - 1) / static_cast<std::ptrdiff_t>(sizeof(Ptr<gl::glModelTexOverride_s>))) + 1; left != 0; --left) {
          scene::sceneMainPinataStallUntilGraphicsThreadIdle(scene);
          gl::glModelTexOverride_s* const texOverride = *reinterpret_cast<Ptr<gl::glModelTexOverride_s>*>(first);
          gl::glModelTexOverrideReplaceTexture(texOverride, nullptr, 0);
          gl::glMemFree(texOverride);
          ds::dsList2RemoveBlock(overrides, first);
        }
      }
      break;
    }
    default:
      break;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823B1198, meInstMessage);

// The verlet systems of an avatar's model membranes moved by a matrix (each unit's system, +8 of its 112 bytes on the
// guest).
void TransformMembranes(avatar::avatarInst_s* avatar, const ml::mlMtx44* mtx) {
  ds::dsList_s* const units = avatar->_model.membraneList.unitList;
  if (units == nullptr) {
    return;
  }
  uint8_t* const end = units->top;
  for (uint8_t* unit = units->base; unit < end; unit += units->blockSize) {
    ml::mlVerletTransform(&reinterpret_cast<avatar::avatarModelMembraneUnit_s*>(unit)->system, mtx);
  }
}

// competitionRace2PlaceTrackPieces(race): once (trackPiecesPlaced marks it done), every avatar the scene ticks that is
// a piece of the track (all but classes 12, 23, 32 and 63) moved back by the race's laps of cells at twice the track's
// scale, its matrix rebuilt and the verlets of its model's membranes transformed. Retail quirk: by a zeroed matrix,
// not the move.
void competitionRace2PlaceTrackPieces(Race* race) {
  ml::mlVec pos;
  ml::mlMtx44 mtx;
  if (race->trackPiecesPlaced != 0) {
    return;
  }
  for (ds::dsLinkedListNode_s* node = NextTickedNode(app::appSceneGetFirstAvatarNode(race->base.scene)); node != nullptr; node = NextTickedNode(node->nextPtr)) {
    avatar::avatarInst_s* const avatar = avatar::avatarInstFromListNode(node);
    const uint32_t kind = avatar->objectInstance.defId;
    if (kind == 12 || kind == 23 || kind == 32 || kind == 63) {
      continue;
    }
    avatar::avatarPosGet(avatar, &pos);
    const float back = race->scale * 2.0f;
    const float cells = static_cast<float>(static_cast<uint32_t>(race->laps) * race->tuning.cellsPerLap);
    pos.z -= cells * back;
    avatar::avatarPosSet(avatar, &pos);
    avatar::avatarMtxBuild(avatar);
    const ds::dsList_s* const units = avatar->_model.membraneList.unitList;
    if (units == nullptr || units->listSize == 0) {
      continue;
    }
    std::memset(&mtx, 0, sizeof(mtx));
    TransformMembranes(avatar, &mtx);
  }
  race->trackPiecesPlaced = 1;
}
DETIP_NATIVE(sub_823B1440, competitionRace2PlaceTrackPieces);

// competitionRace2WrapTrackPieces(race): every avatar the scene ticks that fell behind the camera's window moves a lap
// on (a lap of cells at twice the track's scale), its matrix rebuilt and its membranes' verlets moved by the same.
// Classes 12 and 32 stay; class 23 moves once the window's back reached its wrap cell (then a lap on); the others move
// when their far end (their extent's sphere radius on) is behind the window's back.
void competitionRace2WrapTrackPieces(Race* race) {
  ml::mlVec pos;
  ml::mlMtx44 mtx;
  for (ds::dsLinkedListNode_s* node = NextTickedNode(app::appSceneGetFirstAvatarNode(race->base.scene)); node != nullptr; node = NextTickedNode(node->nextPtr)) {
    avatar::avatarInst_s* const avatar = avatar::avatarInstFromListNode(node);
    const float length = avatar->_extent.proximitySphereRadius;
    avatar::avatarPosGet(avatar, &pos);
    const int32_t kind = static_cast<int32_t>(avatar->objectInstance.defId);
    bool wrap = false;
    if (kind == 23) {
      const int32_t back = race->windowBack;
      wrap = !(back < race->wrapCell) && back > 0;
    } else if (kind != 12 && kind != 32) {
      const int32_t back = race->windowBack;
      const float end = pos.z + length;
      const float limit = race->scale * IntToFloat(back) * 2.0f;
      wrap = end < limit && back > 0;
    }
    avatar::avatarPosGet(avatar, &pos);
    if (!wrap) {
      continue;
    }
    const uint32_t lap = race->tuning.cellsPerLap;
    pos.z += race->scale * 2.0f * static_cast<float>(lap);
    if (kind == 23) {
      race->wrapCell = static_cast<int32_t>(lap + static_cast<uint32_t>(race->wrapCell));
    }
    avatar::avatarPosSet(avatar, &pos);
    avatar::avatarMtxBuild(avatar);
    const ds::dsList_s* const units = avatar->_model.membraneList.unitList;
    if (units == nullptr || units->listSize == 0) {
      continue;
    }
    const float move = race->scale * 2.0f * static_cast<float>(race->tuning.cellsPerLap);
    d3dx::D3DXMatrixTranslation(&mtx, 0.0f, 0.0f, move);
    TransformMembranes(avatar, &mtx);
  }
}
DETIP_NATIVE(sub_823B16C8, competitionRace2WrapTrackPieces);

// meInstTick(inst): by the race's mode: 1 waits for the start (every player of the session ready on the host, then mode
// 2), 3 runs the start lights (mode 4 when they are done), 4 races, 5 starts the podium (the tunes, the hud's lights
// off, mode 6), 6 plays the podium cutscene, shows the results when it ended and keeps the camera's window around the
// camera. Then the racers hit the track items, the hud's speedometers, the presence, the camera, the track pieces, the
// sounds and the scene controller's clock.
void meInstTick(Race* inst) {
  constexpr float kSpeedometerMax = 25.0f;  // 0x8212D030
  if (!SceneLive(inst)) {
    return;
  }
  app::appScene_s* const scene = inst->base.scene;
  const float step = SceneStep(scene);
  switch (inst->mode) {
    case 1: {
      if (scene::sceneTimerCountDown(app::appSceneGetTime(scene), &inst->startTimer) == 0) {
        break;
      }
      if (live::liveSessionInstIsHosting(1) != 0) {
        bool ready = true;
        for (uint32_t member = 0; member < 4; ++member) {
          if (live::liveSessionGroupUserIsSet(1, member) != 0 && support::meGetLobbySlotValueForMember(member) == 0) {
            ready = false;
          }
        }
        if (ready) {
          meSetRaceMode(inst, 2);
        }
      }
      inst->startTimer = 2.0f;
      break;
    }
    case 3: {
      if (scene::sceneTimerCountDown(app::appSceneGetTime(scene), &inst->lightTimer) == 0) {
        break;
      }
      if (NextStartLight(inst->hud) != 0) {
        meSetRaceMode(inst, 4);
        break;
      }
      inst->lightTimer = inst->tuning.lightInterval;
      PlayOneShot(inst, &inst->lightOneShot);
      break;
    }
    case 4:
      competitionRace2TickRacing(inst);
      break;
    case 5: {
      competitionRace2StartPodium(inst);
      PushTune(inst, &inst->podiumTune);
      competitionRace2SoundPlay(inst, 2);
      cam::camVirtSetFocusCallback(&inst->camera, nullptr, nullptr);
      ui::uiCompetitionHud_s* const hud = inst->hud;
      for (uint32_t slot = 0; slot < 4; ++slot) {
        ui::uiXuiElementSetShow(*ui::CompetitionHudSlotMeter(hud, slot), 0);
        if (ui::CompetitionHudGetMode(hud) != 1) {
          continue;
        }
        for (uint32_t light = 0; light < 3; ++light) {
          // Retail quirk: cntlzw twice, so a light shows only for an index with its top bit set: never.
          const uint32_t show = (static_cast<uint32_t>(std::countl_zero(static_cast<uint32_t>(std::countl_zero(light)))) >> 5) & 1u;
          ui::uiXuiElementSetShow(*ui::CompetitionHudLapLight(hud, slot, light), show);
        }
      }
      if (ui::CompetitionHudGetMode(hud) == 1) {
        ui::uiXuiElementSetShow(*ui::CompetitionHudLapsElement(hud), 0);
      }
      meSetRaceMode(inst, 6);
      break;
    }
    case 6: {
      if (inst->cutscene == nullptr) {
        break;
      }
      cutscene::cutsceneInstTick(inst->cutscene, &inst->camera, step);
      cutscene::cutsceneStackNode_s* const cutscene = inst->cutscene;
      if (!(cutscene::cutsceneInstGetTime(cutscene) < cutscene::cutsceneInstGetLength(cutscene)) && inst->results == nullptr && *game::gameLiveSessionPropertiesMode() == 0 && ui::uiXuiSystemGetModalScene(ui::uiSystemInstGetXuiSystem()) == -1) {
        competitionRace2ShowResults(inst);
      }
      const float scale = inst->scale;
      const float behind = scale * 20.0f;
      const float ahead = scale * 40.0f;
      const float cell = scale * 2.0f;
      inst->windowBack = LowWordTowardZero((CurrentCameraPos().z - behind) / cell - 3.0f);
      inst->windowFront = LowWordTowardZero((CurrentCameraPos().z + ahead) / cell + 3.0f);
      break;
    }
    default:
      break;
  }
  for (competitionRace2Racer_s& racer : inst->racers) {
    competitionRace2RacerHitTrackItems(inst, &racer);
  }
  if (inst->hud != nullptr) {
    for (uint32_t slot = 0; slot < kRaceRacerCount; ++slot) {
      avatar::avatarInst_s* const avatar = inst->racers[slot].avatar;
      const competitionRace2Tuning_s* const stats = entity::CompetitorOf(avatar)->course.get();
      const float base = stats->baseSpeed;
      const float top = stats->hopScale * base + base + stats->coastScale * base;
      // meGetSpeed's second argument only reaches the spline's segment search, which does not read it.
      const float speed = entity::entityAvatarPinataCompetitor_meGetSpeed(avatar, 0);
      const float clamped = std::min(std::max(0.0f, speed), top);
      const float share = clamped / top;
      const int32_t value = fpu::ConvertToInt32TowardZero(static_cast<double>(share * kSpeedometerMax));
      ui::CXuiSlider__SetValue(ui::CompetitionHudSlotMeter(inst->hud, slot), value);
    }
  }
  player::playerTickPresenceOfActivePlayer();
  if (inst->cutscene == nullptr) {
    competitionRace2CameraTick(inst);
  }
  if (inst->mode != 6) {
    competitionRace2WrapTrackPieces(inst);
  }
  competitionRace2SoundsTick(inst);
  SceneControlTick(&inst->base, SceneStep(inst->base.scene));
}
DETIP_NATIVE(sub_823B18F0, meInstTick);

}  // namespace

// competitionRace2FindRacerAhead(race, avatar, gap): of the other racers in the avatar's lane and row that are not out
// (drive mode 3), the one nearest ahead of it along the track: *gap (as it came in) takes how far ahead each nearer one
// is. Returns that racer's avatar, or null. A NaN gap is taken.
avatar::avatarInst_s* competitionRace2FindRacerAhead(const Race* race, avatar::avatarInst_s* avatar, float* gap) {
  const entity::entityAvatarPinataCompetitorInst_s* const own = entity::CompetitorOf(avatar);
  const competitionRace2Racer_s* found = nullptr;
  for (const competitionRace2Racer_s& entry : race->racers) {
    avatar::avatarInst_s* const racer = entry.avatar;
    if (racer == avatar) {
      continue;
    }
    const entity::entityAvatarPinataCompetitorInst_s* const other = entity::CompetitorOf(racer);
    if (own->lane.lane != other->lane.lane || own->lane.targetLane != other->lane.targetLane) {
      continue;
    }
    const float ahead = other->distance - own->distance;
    if (other->slip.state == 3 || ahead < 0.0f) {
      continue;
    }
    if (!(*gap <= ahead)) {
      *gap = ahead;
      found = &entry;
    }
  }
  return found != nullptr ? found->avatar.get() : nullptr;
}
DETIP_NATIVE(sub_823B3B78, competitionRace2FindRacerAhead);

namespace {

// meHandlePlayerLeftMessage(race, player): the racer of a player who left goes to the AI (mode 3, its pad released) and
// is no one's; its hud slot shows the back button, the start message and is disabled and hidden. Then the podium's texture
// overrides showing the player's label are freed, the renderer's jobs finished first.
void meHandlePlayerLeftMessage(Race* race, uint8_t player) {
  constexpr int32_t kModeAi = 3;
  const int32_t who = static_cast<int8_t>(player);
  app::appScene_s* const scene = race->base.scene;
  competitionRace2Racer_s* entry = nullptr;
  uint32_t slot = 0;
  for (uint32_t i = 0; i < kRaceRacerCount && entry == nullptr; ++i) {
    competitionRace2Racer_s* const racer = &race->racers[i];
    if (static_cast<int8_t>(entity::CompetitorOf(racer->avatar)->user) == who) {
      entry = racer;
      slot = i;
    }
  }
  if (entry != nullptr) {
    avatar::avatarInst_s* const avatar = entry->avatar;
    entity::entityAvatarPinataCompetitorInst_s* const part = entity::CompetitorOf(avatar);
    if (part->mode != kModeAi) {
      part->mode = kModeAi;
      entity::entityAvatarPinataCompetitor_meReleasePad(avatar);
    }
    part->user = 0xFF;
    ui::uiCompetitionHud_s* const hud = race->hud;
    ui::uiXuiButton_s* const button = ui::CompetitionHudSlotButton(hud, slot);
    if (ui::uiButtonGetPressKey(button) != kKeyPlayer) {
      ui::XuiClass_Button_c__SetPressKey(reinterpret_cast<ui::uiXuiButton_s*>(button), kKeyPlayer);
      ui::CompetitionHud___MeSetVisual(hud, ui::CompetitionHudSlotVisual(hud, slot), u"comp_button_back");
    }
    char16_t* const text = ui::uiGetTextBuffer();
    ui::CompetitionHud__SetStartMessage(hud, 8, text, 2048);
    ui::uiSetText(ui::uiXuiButtonGetHandle(button), text);
    ui::uiXuiControlSetEnable(ui::uiXuiButtonGetHandle(button), 0);
    ui::uiXuiElementSetShow(ui::uiXuiButtonGetHandle(button), 0);
  }
  ui::uiCompetitionLobby_s* const lobby = support::supportPinataCompetitionGetWorkspace()->lobby;
  if (lobby == nullptr) {
    return;
  }
  // The player passed sign extended, as the original's extsb leaves it.
  const void* const label = ui::CompetitionLobby_meSlotLabelTexture(lobby, who);
  if (label == nullptr) {
    return;
  }
  ds::dsList2_s* const overrides = &race->texOverrides;
  uint8_t* top = overrides->top;
  for (uint8_t* block = overrides->base; block < top; block += sizeof(Ptr<gl::glModelTexOverride_s>)) {
    gl::glModelTexOverride_s* const texOverride = *reinterpret_cast<Ptr<gl::glModelTexOverride_s>*>(block);
    if (gl::glModelTexOverrideGetTexture(texOverride) != label) {
      continue;
    }
    rendermanager::rendermanagerSystemPinataWaitForAllJobsToFinish(scene::sceneGetScreenMaskManager(scene), app::appSceneGetRenderManager(scene), 0);
    rendermanager::rendermanagerSystemPinataFlushPendingVisQueries(scene::sceneGetScreenMaskManager(scene));
    FreeTextureOverride(texOverride);
    ds::dsList2RemoveBlock(overrides, block);
    block -= sizeof(Ptr<gl::glModelTexOverride_s>);
    top -= sizeof(Ptr<gl::glModelTexOverride_s>);
  }
}
DETIP_NATIVE(sub_823B3E50, meHandlePlayerLeftMessage);

// competitionRace2TickRacing(race): the race running: the leader's lap (by the furthest distance) and the racers that
// finished their laps this frame (the first one's sound, its avatar refreshed, each the next place; several at once
// sorted by competitionRace2CompareRacers into consecutive places). The lap sound when the leader starts a new lap, the
// hud's lap counter, the racers kept within the camera's window behind the leader and shown on the hud's map. With
// all four finished (and a session, when one runs, past its +0x1E4), the places go to the session (message 438) and
// the race goes to mode 5.
void competitionRace2TickRacing(Race* race) {
  constexpr uint32_t kMsgResults = 438;
  constexpr float kMapScale = std::bit_cast<float>(0x3FA66666u);  // 0x821300B0, 1.3
  ml::mlVec pos;
  ds::dsList2_s finishers{};
  float leader = 0.0f;
  uint32_t leaderLap = 0;
  bool listed = false;
  const uint32_t firstPlace = race->nextPlace;
  for (competitionRace2Racer_s& entry : race->racers) {
    avatar::avatarInst_s* const avatar = entry.avatar;
    if (avatar == nullptr) {
      continue;
    }
    const float distance = entity::CompetitorOf(avatar)->distance;
    const uint32_t lap = static_cast<uint32_t>(fpu::ConvertToInt32TowardZero(static_cast<double>(distance / static_cast<float>(race->tuning.cellsPerLap))));
    if (distance > leader) {
      leader = distance;
      leaderLap = lap;
    }
    if (entity::CompetitorOf(avatar)->state != 1 || static_cast<int32_t>(lap) < race->laps) {
      continue;
    }
    if (race->finished == 0) {
      PlayOneShot(race, &race->finishOneShot);
    }
    entity::entityAvatarPinataCompetitor_meResetReactions(entry.avatar);
    entry.place = firstPlace;
    entry.rank = race->nextPlace;
    entry.reverse = 4 - firstPlace;
    const uint32_t finished = race->finished;
    ++race->nextPlace;
    race->finished = finished + 1;
    if (!listed) {
      gl::glMemClear1(&finishers, 0, sizeof(finishers));
      ds::dsList2ConstructX(&finishers, sizeof(Ptr<competitionRace2Racer_s>), 4, 0);
      listed = true;
    }
    *static_cast<Ptr<competitionRace2Racer_s>*>(ds::dsList2Insert(&finishers)) = &entry;
  }
  if (listed) {
    if (finishers.listSize > 1) {
      SortingRace() = race;
      if (finishers.top.get() > finishers.base.get()) {
        crt::qsort(finishers.base, finishers.listSize, finishers.blockSize, competitionRace2CompareRacers);
      }
      SortingRace() = nullptr;
      uint32_t place = firstPlace;
      uint32_t reverse = 4 - firstPlace;
      for (int32_t k = 0; k < static_cast<int32_t>(finishers.listSize); ++k) {
        competitionRace2Racer_s* const entry = *reinterpret_cast<Ptr<competitionRace2Racer_s>*>(finishers.base.get() + static_cast<uint32_t>(finishers.blockSize) * static_cast<uint32_t>(k));
        entry->place = place;
        entry->reverse = reverse;
        entry->rank = place;
        ++place;
        --reverse;
      }
    }
    ListDestruct(&finishers);
  }
  const int32_t lead = static_cast<int32_t>(leaderLap);
  if (race->leadLap < lead && race->laps != 1 && lead < race->laps) {
    competitionRace2SoundPlay(race, 1);
  }
  const int32_t laps = race->laps;
  race->leadLap = static_cast<int32_t>(leaderLap);
  const int32_t shownLap = std::min(lead + 1, laps);
  ShowLapCounter(race->hud, static_cast<uint32_t>(shownLap), static_cast<uint32_t>(laps));
  float tail = leader - static_cast<float>(race->tuning.leadWindow);
  tail = std::max(tail, 0.0f);
  for (competitionRace2Racer_s& entry : race->racers) {
    avatar::avatarInst_s* const avatar = entry.avatar;
    if (avatar == nullptr) {
      continue;
    }
    if (entity::CompetitorOf(avatar)->distance < tail) {
      entity::CompetitorOf(avatar)->distance = tail;
    }
    ui::uiCompetitionHud_s* const hud = race->hud;
    if (hud == nullptr) {
      continue;
    }
    entity::entityAvatarPinataCompetitor_meGetLocalPos(entry.avatar, &pos, 0);
    ui::CompetitionHud__FadeSlotsNearPosition(hud, &pos, race->mapScale * kMapScale);
  }
  if (race->finished < 4) {
    return;
  }
  live::liveSessionInst_s* const session = RunningSession();
  if (session != nullptr && live::liveSessionInstGetState(session) != 0 && live::liveSessionInstGetResultsReady(session) == 0) {
    return;
  }
  competitionRace2ResultsMsg_s results;
  for (uint32_t i = 0; i < kRaceRacerCount; ++i) {
    const competitionRace2Racer_s& entry = race->racers[i];
    results.reverse[i] = entry.reverse;
    results.place[i] = entry.place;
    results.rank[i] = entry.rank;
  }
  SendHeaderToSessionMembers(kMsgResults, 4, &results, sizeof(results));
  meSetRaceMode(race, 5);
}
DETIP_NATIVE(sub_823B41E0, competitionRace2TickRacing);

}  // namespace

// meSetRaceMode(race, mode): the mode left lets its tune go (3, 4 and 6) and its sounds (6); the new one: 1 waits to
// start (2 seconds) with the players' avatars, the scenery and the track items set up and the camera on the start
// position; 2 tells the session (message 433) and goes on to 3; 3 starts the lights with the start tune and sounds; 4
// lets the racers go (their emitters released, racing, their speed boosts reset), the local player's hud prompt, the
// race tune; 7 refreshes the racers' avatars.
void meSetRaceMode(Race* race, uint32_t mode) {
  constexpr uint32_t kMsgStart = 433;
  constexpr float kStartBoost = std::bit_cast<float>(0x3D4CCCCDu);  // 0x820CC434, 0.05
  for (;;) {
    const int32_t old = race->mode;
    if (old == 3 || old == 4) {
      PopTune(race);
    } else if (old == 6) {
      PopTune(race);
      StopSounds(race);
    }
    race->mode = static_cast<int32_t>(mode);
    if (mode != 2) {
      break;
    }
    SendRaceMessage(kMsgStart, nullptr, 0);
    mode = 3;
  }
  switch (static_cast<int32_t>(mode)) {
    case 1: {
      race->startTimer = 2.0f;
      if (!SceneLive(race)) {
        return;
      }
      meSetupActualPlayerAvatars(race);
      competitionRace2CreateTrackSpectators(race);
      competitionRace2CreateTrackItems(race);
      cam::camVirtSetFocusCallback(&race->camera, RaceFocus, race);
      return;
    }
    case 3:
      NextStartLight(race->hud);
      race->lightTimer = race->tuning.lightInterval;
      PushTune(race, &race->startTune);
      competitionRace2SoundPlay(race, 0);
      PlayOneShot(race, &race->lightOneShot);
      return;
    case 4: {
      for (competitionRace2Racer_s& racer : race->racers) {
        avatar::avatarInst_s* const avatar = racer.avatar;
        if (avatar == nullptr) {
          continue;
        }
        ReleaseEmitters(avatar);
        entity::entityAvatarPinataCompetitorInst_s* const part = entity::CompetitorOf(avatar);
        part->drive.finishTimer = 0.0f;
        part->state = 1;
        part->drive.progress = 0.0f;
        part->syncTimer = kStartBoost;
      }
      ui::uiCompetitionLobby_s* const lobby = support::supportPinataCompetitionGetWorkspace()->lobby;
      if (lobby != nullptr) {
        const uint32_t player = ui::uiSystemInstGetUserIndex();
        for (uint32_t slot = 0; slot < 4; ++slot) {
          ui::uiCompetitionLobbySlot_s* const lobbySlot = ui::CompetitionLobbyGetSlot(lobby, slot);
          if (ui::CompetitionLobbySlotGetUser(lobbySlot) != player) {
            continue;
          }
          ui::uiCompetitionHud_s* const hud = race->hud;
          const uint32_t show = ui::CompetitionLobbySlotGetPlayer(lobbySlot) > -1 ? 1u : 0u;
          ui::CompetitionHud__SetButtonPrompt(hud, ui::CompetitionHudSlotButton(hud, slot), ui::CompetitionHudSlotVisual(hud, slot), show, kKeyPlayer, 8);
          break;
        }
      }
      PushTune(race, &race->raceTune);
      return;
    }
    case 7:
      for (competitionRace2Racer_s& racer : race->racers) {
        entity::entityAvatarPinataCompetitor_meResetReactions(racer.avatar);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_823B4A60, meSetRaceMode);

namespace {

// competitionRace2ShowResults(race): the results screen: the stat 9258 cleared, a row a racer (its place, its name and
// xuid) sorted by creditsCompareWords; a racer whose lobby player is this box's gets its place's points (the lobby's
// points table) added to its juice's score, sent on and synced. The results scene opened for the signed in user and
// kept, and a screen blur behind it, made once.
void competitionRace2ShowResults(Race* race) {
  constexpr uint32_t kSceneResults = 105;
  constexpr uint32_t kStatResults = 9258;
  constexpr float kBlurStrength = std::bit_cast<float>(0x3E99999Au);  // 0x8210AA10, 0.3
  // The rows and the scene's blocks (the original's frame, the arena here).
  ds::dsList2_s* const rows = New<ds::dsList2_s>();
  competitionResultsInit_s* const callbacks = New<competitionResultsInit_s>();
  ui::uiXuiSceneCreateInit_s* const init = New<ui::uiXuiSceneCreateInit_s>();
  callbacks->race = race;
  callbacks->border = creditsBorderSetSubState6;
  callbacks->prompt = competitionRace2SetPlayerPrompt;
  callbacks->unknown_0C = 0;
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatResults);
  ds::dsList2ConstructX(rows, sizeof(competitionResultsRow_s), 4, 0);
  for (uint32_t i = 0; i < kRaceRacerCount; ++i) {
    competitionRace2Racer_s* const racer = &race->racers[i];
    auto* const row = static_cast<competitionResultsRow_s*>(ds::dsList2Insert(rows));
    row->name = racer->name;
    row->xuid = racer->xuid;
    row->place = racer->place + 1;
    // Retail quirk: the lobby is not tested for null here.
    ui::uiCompetitionLobby_s* const lobby = support::supportPinataCompetitionGetWorkspace()->lobby;
    avatar::avatarInst_s* const player = ui::CompetitionLobbySlotGetAvatar(ui::CompetitionLobbyGetSlot(lobby, i));
    if (player == nullptr) {
      continue;
    }
    auto* const juice = static_cast<pinatajuice::pinatajuiceInst_s*>(player->_teamData.get());
    const float* const points = ui::CompetitionLobbyGetPlacePoints(lobby);
    avatar::avatarInst_s* const owner = juice->avatar;
    float* const score = pinatajuice::pinatajuiceGetCompetitionScore(juice);
    const float before = *score;
    const float after = points[racer->place] + before;
    const obj::gameIdComplete_s& id = owner->objectInstance._id.complete;
    if (static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save)) != -1) {
      continue;
    }
    if (before == after) {
      continue;
    }
    *score = after;
    support::supportPinataMsg_Send_ValueChanged(owner);
    pinatajuice::pinatajuice_meSyncDirtyRelations(juice);
  }
  if (rows->top.get() > rows->base.get()) {
    crt::qsort(rows->base, rows->listSize, rows->blockSize, creditsCompareWords);
  }
  init->owner = reinterpret_cast<obj::objInst_s*>(race);
  init->rendersToTexture = 0;
  uint32_t handle = 0;
  callbacks->rows = rows;
  init->parent = 0xFFFFFFFFu;
  init->data = callbacks;
  ui::uiXuiSystem_s* const system = ui::uiSystemInstGetXuiSystem();
  init->user = static_cast<uint8_t>(ui::uiSystemInstGetUserIndex());
  const uint32_t resultsScene = ui::uiXuiSystemCreateScene(system, kSceneResults, &handle, init, 0, 0);
  ui::uiXuiSceneNavigateFirst(ui::uiXuiSystemGetRootHandle(system), handle, init->user);
  ListDestruct(rows);
  void* const results = ObjectOfClass(ui::uiXuiHandleManagerGetObj(ui::uiXuiSystemGetHandleManager(system), resultsScene), SceneClasses(), u"XuiClass_Scene");
  Delete(init);
  Delete(callbacks);
  Delete(rows);
  race->results = static_cast<ui::uiXuiScene_s*>(results);
  if (race->blur != nullptr) {
    return;
  }
  race->blur = fx::effectScreenBlurNew(race->base.scene, 1, 1, kBlurStrength, kBlurStrength, 1.0f);
}
DETIP_NATIVE(sub_823B4DF0, competitionRace2ShowResults);

// The texture of the signed in player's label (the label of player -1), what a podium place shows without its own.
const void* DefaultLabelTexture() {
  return &support::supportPinataLabelGetPlayersLabelTexture(0xFFFFFFFFu)->texture;
}

// competitionRace2StartPodium(race): the racers on the podium markers (type 21, in place order): each one's emitters
// released and its effects killed, then by its rank cheering (first, race mode 4), disappointed (last, mode 6) or a
// random disappointment (mode 5); its lap marker hidden, its colour cleared, placed and turned to its marker, sized to
// 3.3 times its species' podium size. The local winner gets stat 9259. Then the track pieces placed, the podium
// cutscene started on the race's camera, and the first three podium signs ("tagsign%i") show their players' labels.
void competitionRace2StartPodium(Race* race) {
  constexpr uint32_t kMarkerPodium = 21;
  constexpr uint32_t kStatWin = 9259;
  constexpr float kPodiumScale = std::bit_cast<float>(0x40533333u);  // 0x821300B4, 3.3
  app::appScene_s* const scene = race->base.scene;
  marker::markerList_s* const markers = scene::sceneMarkerWorkspaceGetList(app::appSceneGetMarkers(scene));
  marker::marker_Common_Structure_s* next = FirstMarkerOfType(markers, kMarkerPodium);
  for (int32_t place = 0; place < 4; ++place) {
    marker::marker_Common_Structure_s* const marker = next;
    next = marker::markerListGetNextOfType(markers, next, kMarkerPodium);
    competitionRace2Racer_s* entry = nullptr;
    for (competitionRace2Racer_s& racer : race->racers) {
      if (static_cast<int32_t>(racer.rank) == place) {
        entry = &racer;
        break;
      }
    }
    if (entry == nullptr) {
      continue;
    }
    stats::statsManagerUnit_s* const stats = stats::meLoadStats(entity::CompetitorOf(entry->avatar)->tag);
    const stats::statsCommon_s* const record = stats != nullptr ? stats->common.get() : nullptr;
    avatar::avatarInst_s* const avatar = entry->avatar;
    const int32_t rank = static_cast<int32_t>(entry->rank);
    ReleaseEmitters(avatar);
    entity::CompetitorOf(avatar)->state = rank == 0 ? 4 : rank == 3 ? 6 : 5;
    for (uint32_t effect = 0; effect < 6; ++effect) {
      entity::entityAvatarPinataCompetitor_meKillEffect(avatar, effect);
    }
    if (rank == 0) {
      entity::entityAvatarPinataCompetitor_meCheer(avatar);
    } else if (rank == 3) {
      entity::entityAvatarPinataCompetitor_meDisappoint(avatar);
    } else {
      entity::entityAvatarPinataCompetitor_mePlayRandomDisappointment(avatar);
    }
    avatar::avatarInst_s* const lapMarker = entity::CompetitorOf(avatar)->race.lapMarker;
    if (lapMarker != nullptr && lapMarker->_draw.hide <= 0) {
      ++lapMarker->_draw.hide;
    }
    avatar->_draw.blend.r = 0xFF;
    avatar->_draw.blend.g = 0xFF;
    avatar->_draw.blend.b = 0xFF;
    avatar->_draw.colour = kColourNone;
    avatar->_draw.useOpaqueDithering = 0;
    // Retail reads the position of a missing marker (fewer markers than places) from address 8; natively a missing
    // marker leaves the racer where it is.
    if (marker != nullptr) {
      avatar::avatarPosSet(entry->avatar, &marker->pos);
      avatar::avatarRotSetPYR(entry->avatar, &marker->pyr);
    }
    const float size = stats::statsCommonGetPodiumSize(record) * kPodiumScale;
    avatar::avatarInst_s* const body = entry->avatar;
    if (body->scale.x != size || body->scale.y != size || body->scale.z != size) {
      const uint32_t flags = body->objectInstance._netsync.actualDirtyFlags;
      body->scale.x = size;
      body->scale.y = size;
      body->_mtx.isValid = 0;
      body->scale.z = size;
      body->objectInstance._netsync.actualDirtyFlags = flags | avatar::kDirtyScale;
    }
    if (entry->place == 0) {
      const uint32_t key = ui::uiSystemGetDefaultUserSessionKey(1);
      if (static_cast<int8_t>(key) == static_cast<int8_t>(entry->user)) {
        support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatWin);
      }
    }
    --stats->refCount;
  }
  race->camera.flags = cam::kCamVirtOwnAspect;
  competitionRace2PlaceTrackPieces(race);
  cutscene::cutsceneStackNode_s* const cutscene = cutscene::cutsceneInstCreate(app::appSceneGetCutscenes(scene), race->cutsceneAid, 0, 1.0f, &race->camera, nullptr, 1);
  race->cutscene = cutscene;
  // The podium: the cutscene's second actor (its actors +72, 120 bytes each).
  avatar::avatarInst_s* const podium = cutscene::cutsceneInstGetActor(cutscene, 1);
  ui::uiCompetitionLobby_s* const lobby = support::supportPinataCompetitionGetWorkspace()->lobby;
  if (lobby == nullptr) {
    return;
  }
  char signName[2048];
  for (uint32_t i = 0; i < kRaceRacerCount; ++i) {
    const int32_t rank = static_cast<int32_t>(race->racers[i].rank);
    if (rank >= 3) {
      continue;
    }
    libcmt::sprintf_s(signName, sizeof(signName), "tagsign%i", rank + 1);
    gl::glModelTexOverride_s* const texOverride = gl::glModelTexOverrideAlloc(podium->_model.draw, signName);
    *static_cast<Ptr<gl::glModelTexOverride_s>*>(ds::dsList2Insert(&race->texOverrides)) = texOverride;
    ui::uiCompetitionLobbySlot_s* const slot = ui::CompetitionLobbyGetSlot(lobby, i);
    const void* texture = nullptr;
    if (ui::CompetitionLobbySlotGetPlayer(slot) > -1) {
      const void* const label = ui::CompetitionLobbySlotGetLabelTexture(slot);
      texture = label != nullptr ? label : DefaultLabelTexture();
    } else {
      texture = ui::CompetitionLobbySlotGetTexture(slot);
    }
    if (texture == nullptr) {
      texture = DefaultLabelTexture();
    }
    gl::glModelTexOverrideReplaceTexture(texOverride, const_cast<void*>(texture), 0);
    gl::glModelTexOverrideUpdate(texOverride, 0.0f);
  }
}
DETIP_NATIVE(sub_823B5128, competitionRace2StartPodium);

// The anim speeds of a racer of `tag` (the guest's race + 0x69C + 28 x tag): rows of 28 bytes from the tuning's +0x3FC,
// so tags 0 to 2 read the tuning's last 84 bytes and the rest the anim overrides that follow it (tag 3 their first row).
// There are rows only for the game's species, so a mod's runs at the speeds of the one it is modelled on, and one that is
// modelled on none at the plain speeds, a row of ones as most of the game's are.
const competitionRace2AnimSpeeds_s* RaceAnimSpeeds(const Race* race, int32_t tag) {
  static constexpr competitionRace2AnimSpeeds_s kPlain = {.speeds = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f}};
  const int32_t row = tags::BehaviourTag(tag);
  if (row >= tags::kBaseEnd) {
    return &kPlain;
  }
  const auto* const table = reinterpret_cast<const uint8_t*>(&race->tuning) + kRaceAnimSpeedTable;
  return reinterpret_cast<const competitionRace2AnimSpeeds_s*>(table + static_cast<intptr_t>(row) * static_cast<intptr_t>(sizeof(competitionRace2AnimSpeeds_s)));
}

// A racer's name: a wide copy of `text` (its length and the terminator).
void SetRacerName(competitionRace2Racer_s* entry, const char16_t* text) {
  const uint32_t length = xapi::lstrlenW(text);
  auto* const name = static_cast<char16_t*>(gl::glMemAlloc((length + 1) * 2));
  entry->name = name;
  libcmt::wcsncpy_s(name, length + 1, text, length);
}

// meSetupActualPlayerAvatars(race): the four racers' avatars made from the race's avatar parameters: each filled by
// supportPinataCompetitionFillParams for its slot, in the race's scene with the race's model and its tuning block, its
// lane values and its tag's anim speeds; the lobby slot told, the avatar synced, its user, its name and xuid from the
// session for a session member, else the lobby player's name; its lane and row by its slot (3, 5, 7 or 1).
void meSetupActualPlayerAvatars(Race* race) {
  static constexpr uint32_t kLanes[4] = {3, 5, 7, 1};
  obj::objParams_s* const params = obj::objParamsAssetOpenDuplicate(race->racerParamsAid);
  competitionRace2RacerParams_s* const racerParams = &entity::CompetitorParamsOf(params)->race;
  racerParams->race = race;
  racerParams->tuning = &race->tuning;
  for (uint32_t i = 0; i < kRaceRacerCount; ++i) {
    competitionRace2Racer_s* const entry = &race->racers[i];
    support::supportPinataCompetitionFillParams(i, params);
    params->scene = race->base.scene;
    CopyAssetId(reinterpret_cast<avatar::avatarParams_s*>(params)->calloutAid, race->tuning.racerModelAid);
    racerParams->laneParamA = entry->laneParamA;
    racerParams->laneParamB = entry->laneParamB;
    racerParams->role = 0;
    racerParams->animSpeeds = RaceAnimSpeeds(race, racerParams->tag);
    const uint32_t definition = obj::objDefGetIdFromClassName(params->classId + obj::kClassIdPrefixLength);
    obj::objInst_s* created = nullptr;
    if (definition != 0) {
      obj::objFactoryCreate(definition, params, &created, nullptr);
    }
    auto* const avatar = reinterpret_cast<avatar::avatarInst_s*>(created);
    entry->avatar = avatar;
    if (avatar == nullptr) {
      continue;
    }
    ui::XuiCompetitionLobbySlot__ApplyAvatarData(ui::CompetitionLobbyGetSlot(support::supportPinataCompetitionGetWorkspace()->lobby, i), avatar);
    MarkSynced(entry->avatar);
    entry->user = racerParams->user;
    const int32_t user = static_cast<int8_t>(racerParams->user);
    bool member = false;
    if (user > -1) {
      live::liveSessionInst_s* const session = RunningSession();
      member = session != nullptr && live::liveSessionGroupGetConnection(live::liveSessionInstGetMembers(session), static_cast<int8_t>(user)) != nullptr;
    }
    if (member) {
      SetRacerName(entry, live::liveSessionGroupUserGetTag(1, racerParams->user));
      entry->xuid = live::liveSessionGroupUserGetId(1, racerParams->user);
    } else {
      ui::uiCompetitionLobbySlot_s* const slot = ui::CompetitionLobbyGetSlot(support::supportPinataCompetitionGetWorkspace()->lobby, racerParams->slot);
      SetRacerName(entry, ui::CompetitionLobbySlotGetPlayerName(slot));
      entry->xuid = 0;
    }
    const uint32_t lane = kLanes[racerParams->slot];
    entity::CompetitorOf(entry->avatar)->lane.lane = lane;
    entity::CompetitorOf(entry->avatar)->lane.targetLane = lane;
  }
  gl::glMemFree(params);
}
DETIP_NATIVE(sub_823B5708, meSetupActualPlayerAvatars);

// competitionRace2CameraTick(race): the camera's focus at the average local position of the racers still racing (state
// 1), its position from the tuning block: across by the span between the first and the last racer (at most the lead
// window) and along at the last racer plus twice the track's scale; the window of cells the track keeps from 20 behind
// to 40 ahead of it, 3 more each way.
void competitionRace2CameraTick(Race* race) {
  if (!SceneLive(race)) {
    return;
  }
  ml::mlVec pos;
  avatar::avatarInst_s* const first = race->racers[0].avatar;
  float nearest = entity::CompetitorOf(first)->distance;
  float furthest = nearest;
  ml::mlVec sum{};
  int32_t racing = 0;
  entity::entityAvatarPinataCompetitor_meGetLocalPos(first, &pos, 1);
  float lastZ = pos.z;
  if (entity::CompetitorOf(first)->mode == 1) {
    racing = 1;
    sum.x = pos.x;
    sum.y = pos.y;
    sum.z = lastZ;
  }
  for (uint32_t i = 1; i < kRaceRacerCount; ++i) {
    avatar::avatarInst_s* const avatar = race->racers[i].avatar;
    if (avatar == nullptr) {
      continue;
    }
    const float distance = entity::CompetitorOf(avatar)->distance;
    entity::entityAvatarPinataCompetitor_meGetLocalPos(avatar, &pos, 1);
    const float z = pos.z;
    if (entity::CompetitorOf(avatar)->mode == 1) {
      ++racing;
      sum.x += pos.x;
      sum.y += pos.y;
      sum.z += z;
    }
    if (distance < nearest) {
      lastZ = z;
      nearest = distance;
    }
    furthest = std::max(furthest, distance);
  }
  if (racing <= 0) {
    return;
  }
  float span = furthest - nearest;
  const float share = 1.0f / IntToFloat(racing);
  race->startPos = sum * share;
  const float window = static_cast<float>(race->tuning.leadWindow);
  span = std::min(span, window);
  const float spread = span / window;
  const float across = race->tuning.cameraAcrossMax - race->tuning.cameraAcrossMin;
  cam::camVirt_s* const camera = &race->camera;
  const float centre = race->scale * 2.0f + lastZ;
  const float offset = across * spread;
  camera->pos = {race->tuning.cameraPos.x, race->tuning.cameraPos.y + offset, race->tuning.cameraPos.z + centre};
  camera->rot = race->tuning.cameraRot;
  const float scaleAgain = race->scale;
  const float cell = scaleAgain * 2.0f;
  const float back = centre - scaleAgain * 20.0f;
  const float front = centre + scaleAgain * 40.0f;
  race->windowBack = LowWordTowardZero(back / cell - 3.0f);
  race->windowFront = LowWordTowardZero(front / cell + 3.0f);
}
DETIP_NATIVE(sub_823B5A90, competitionRace2CameraTick);

// meSetupSurfaceData_ClusterEffect(race): the surface grid (rows of cellsPerLap cells, every cell 4) and a cluster
// surface over the track's width less its margin on both sides, the tuning's points a cluster: its cells given out
// with the competition's surface seed, its points placed with its point seed, the cluster algorithm run for the
// tuning's passes, each row copied into the grid past the margin; then the surface's render resources made
// (meSetupDirectXStuff).
void meSetupSurfaceData_ClusterEffect(Race* race) {
  race->surfaceGrid = static_cast<Ptr<uint32_t>*>(gl::glMemAllocCleared(race->tuning.rows * static_cast<uint32_t>(sizeof(Ptr<uint32_t>))));
  for (uint32_t row = 0; row < race->tuning.rows; ++row) {
    const uint32_t bytes = race->tuning.cellsPerLap * 4;
    race->surfaceGrid.get()[row] = static_cast<uint32_t*>(gl::glMemAllocCleared(bytes));
    uint32_t* cell = race->surfaceGrid.get()[row];
    for (uint32_t left = bytes; left != 0; left -= 4) {
      *cell = 4;
      ++cell;
    }
  }
  support::supportPinataClusteredSurface_s surface{};
  surface.step = race->tuning.clusterBias;
  surface.overflowCluster = 4;
  surface.clusters = 5;
  const uint32_t rows = race->tuning.rows;
  surface.height = static_cast<int32_t>(rows);
  surface.pointsPerCluster = static_cast<int32_t>(race->tuning.pointsPerCluster);
  const uint32_t pointSeed = race->pointSeed;
  const uint32_t surfaceSeed = race->surfaceSeed;
  const uint32_t passes = race->tuning.clusterPasses;
  const uint32_t width = race->tuning.cellsPerLap;
  const float margin = race->tuning.runUp;
  const int32_t columns = fpu::ConvertToInt32TowardZero(static_cast<double>(static_cast<float>(width) - margin * 2.0f));
  surface.width = columns;
  surface.grid = static_cast<uint32_t*>(gl::glMemAllocCleared(static_cast<uint32_t>(columns) * rows * 4));
  support::supportPinataClusteredSurfaceInit(&surface, surfaceSeed);
  support::meInitRandomiseClusterPoints(&surface, pointSeed);
  surface.timerCount = passes;
  surface.timer = 0.0f;
  if (static_cast<int32_t>(passes) > 0) {
    do {
      support::meRunClusterAlgorithm(&surface);
    } while (static_cast<int32_t>(surface.timerCount) > 0);
  }
  const uint32_t skip = static_cast<uint32_t>(LowWordTowardZero(race->tuning.runUp));
  Ptr<uint32_t>* const grid = race->surfaceGrid;
  for (int32_t row = 0; row < surface.height; ++row) {
    const uint32_t count = static_cast<uint32_t>(surface.width);
    const uint32_t* const src = surface.grid.get() + static_cast<uint32_t>(row) * count;
    uint32_t* const dst = grid[row].get() + skip;
    const uint32_t size = count * 4;
    if (size != 0 && dst != src) {
      std::memcpy(dst, src, size);
    }
  }
  gl::glMemFree(surface.grid);
  surface.grid = nullptr;
  meSetupDirectXStuff(race);
}
DETIP_NATIVE(sub_823B69E8, meSetupSurfaceData_ClusterEffect);

// The spectators and the track items.

// The inlined supportPinataTagClassify table lookups and its "no class".
constexpr int32_t kClassNone = 46;

// The seed of the spectators or the items: the competition's shared one, else the time since start up.
uint32_t RaceSeed(uint32_t shared) {
  if (shared != 0) {
    return shared;
  }
  return static_cast<uint32_t>(platform::QueryPerformanceCounter() - platform::StartupPerformanceCounter());
}

// The avatar's animation set to a random point of its stream 0's cycle by the thread's random seed (drawn even when the
// avatar has no mixer).
void StartAtRandomCycle(avatar::avatarInst_s* avatar) {
  const uint32_t seed = ml::NextRandomSeed();
  anim::animMixer_s* const mixer = avatar->_anim.mixer;
  if (mixer != nullptr) {
    avatar::animMixerSetStreamCycle(mixer, 0, ml::RandomUnit(seed));
  }
}

// A spectator placed at its marker's position, turned by its rotation and started at a random point of its animation.
void PlaceSpectator(avatar::avatarInst_s* spectator, const marker::marker_Common_Structure_s* marker) {
  avatar::avatarPosSet(spectator, &marker->pos);
  avatar::avatarRotSetPYR(spectator, &marker->pyr);
  StartAtRandomCycle(spectator);
}

// meFindClose over the whole garden (from the origin, no radius) for the actors of a pinata class, into `found` (made
// here, a dsList2 of avatars), the race as its extra value. The original's inlined setup matches the class
// (meMatchPinataClass, only actors when the class is an actor class), or with no class (46) a tag other than 1
// (meMatchPinataTag), else anything.
void FindGardenActors(app::appScene_s* garden, Race* race, const int32_t* tagClass, const int32_t* tag, ds::dsList2_s* found) {
  static constexpr scene::scenePinataSearchFlags_s kFindClasses{0x800, 4, 0};  // 0x820DA098
  ds::dsList2ConstructX(found, sizeof(Ptr<avatar::avatarInst_s>), 0, 0);
  uint32_t actorsOnly = 0;
  scene::scenePinataSearchMatchFunc match = nullptr;
  const void* matchData = nullptr;
  if (*tagClass != kClassNone) {
    matchData = tagClass;
    match = scene::meMatchPinataClass;
    actorsOnly = support::supportPinataTagClassObjType(static_cast<uint32_t>(*tagClass)) == 1 ? 1u : 0u;
  } else if (*tag != 1) {
    const int32_t classified = support::supportPinataTagClassify(*tag);
    const int32_t type = classified != kClassNone ? support::supportPinataTagClassObjType(static_cast<uint32_t>(classified)) : 0;
    match = scene::meMatchPinataTag;
    actorsOnly = type == 1 ? 1u : 0u;
    matchData = tag;
  }
  const ml::mlVec origin{0.0f, 0.0f, 0.0f};
  scene::meFindClose(garden, nullptr, &origin, actorsOnly, match, matchData, &kFindClasses, 0, 0.0f, nullptr, 1, nullptr, race, found);
}

// The inlined stats asset name of a tag: "aid_statspinata_pinata_<type>_<class>_<n>", with the tag's class from the
// inlined class search, the name of the class's type (Actor, Background or Avatar, else Unknown) and n the tag's place
// in its class, natively a mod tag's token. With no class (46) both names are Unknown and n is the tag less one.
void PrintStatsAidName(char* name, int32_t tag) {
  const int32_t tagClass = BudgetClassInlined(tag);
  const char* typeName = "Unknown";
  const char* className = "Unknown";
  int32_t firstTag = 1;
  if (tagClass != kClassNone) {
    className = support::supportPinataTagClassName(tagClass);
    firstTag = support::supportPinataTagClassFirstTag(tagClass);
    switch (support::supportPinataTagClassObjType(static_cast<uint32_t>(tagClass))) {
      case 1:
        typeName = "Actor";
        break;
      case 2:
        typeName = "Background";
        break;
      case 3:
        typeName = "Avatar";
        break;
      default:
        break;
    }
  }
  if (const std::string& token = tags::Token(tag); !token.empty()) {
    asset::assetIdPrintf(name, "aid_statspinata_pinata_%s_%s_%s", typeName, className, token.c_str());
    return;
  }
  asset::assetIdPrintf(name, "aid_statspinata_pinata_%s_%s_%d", typeName, className, tag - firstTag);
}

// The stats bundles of a tag loaded into a load unit.
void LoadTagStats(int32_t tag, asset::assetDbPackageManagerLoadUnit_s* unit) {
  char name[128];
  uint8_t aid[obj::kAidSize];
  PrintStatsAidName(name, tag);
  asset::statsCommonGetStatsAidFromTag(name, aid);
  asset::assetDbPackageManagerLoadBundlesX(aid, unit, 0, 0);
}

// One track item (kind 870) in a lane at `lap` laps on: a new block of the race's item list owned by the race, two load
// units with the stats of tags 904 and 901, and the item made at its place on the track (x across the lanes, z along
// the track by the track's scale) with its whole distance in cells.
void CreateTrackItem(Race* race, const competitionRace2ItemRow_s* row, float lap, uint32_t lane) {
  constexpr int32_t kTagStatsA = 904;
  constexpr int32_t kTagStatsB = 901;
  auto* const item = static_cast<competitionRace2TrackItem_s*>(ds::dsList2InsertAndClear(&race->items));
  ml::mlVec pos;
  pos.y = 0.0f;
  item->race = race;
  const uint32_t cells = race->tuning.cellsPerLap;
  const float along = lap + row->lapFraction;
  const float distance = along * static_cast<float>(cells);
  pos.z = distance * race->scale * 2.0f;
  const float mapScale = race->mapScale;
  pos.x = IntToFloat(static_cast<int32_t>(lane)) * mapScale * 2.0f + mapScale;
  item->unitA = static_cast<asset::assetDbPackageManagerLoadUnit_s*>(gl::glMemAlloc(asset::assetDbPackageManagerLoadUnitSize()));
  item->unitB = static_cast<asset::assetDbPackageManagerLoadUnit_s*>(gl::glMemAlloc(asset::assetDbPackageManagerLoadUnitSize()));
  LoadTagStats(kTagStatsA, item->unitA);
  LoadTagStats(kTagStatsB, item->unitB);
  competitionRace2TrackItemCreate(item, race->tuning.itemScale, &pos, lane, static_cast<uint32_t>(LowWordTowardZero(distance)));
}

}  // namespace

// competitionRace2CreateTrackSpectators(race): the crowd along the track. Unless the race starts idle, each marker of
// type 41 gets a copy of one of the four racers at random, and each of type 42 a copy of an animal of the garden at
// random (both by the race's seed, tag 29 left out); each marker of type 45 whose helper tag a helper of the garden has
// is made into that helper (the marker run as an avatar marker, type 3). Every spectator starts its animation at a
// random point.
void competitionRace2CreateTrackSpectators(Race* race) {
  constexpr uint32_t kMarkerRacerFan = 41;
  constexpr uint32_t kMarkerAnimalFan = 42;
  constexpr uint32_t kMarkerHelper = 45;
  constexpr uint16_t kMarkerTypeAvatar = 3;
  constexpr int32_t kTagNoSpectator = 29;
  constexpr int32_t kClassAnimal = 0;
  constexpr int32_t kClassHelper = 2;
  constexpr int32_t kTagAny = 1;
  app::appScene_s* const scene = race->base.scene;
  marker::markerList_s* const markers = scene::sceneMarkerWorkspaceGetList(app::appSceneGetMarkers(scene));
  marker::marker_Common_Structure_s* marker = FirstMarkerOfType(markers, kMarkerRacerFan);
  uint32_t seed = RaceSeed(support::supportPinataCompetitionGetWorkspace()->shared[support::kCompetitionSharedSpectatorSeed]);
  if (race->startsIdle != 0) {
    return;
  }
  for (; marker != nullptr; marker = marker::markerListGetNextOfType(markers, marker, kMarkerRacerFan)) {
    seed = seed * ml::rnd::kMultiplier + ml::rnd::kIncrement;
    const int32_t pick = static_cast<int32_t>(ml::RandomUnit(seed) * 4.0f);
    avatar::avatarInst_s* const racer = race->racers[pick].avatar;
    if (racer == nullptr || entity::CompetitorOf(racer)->tag == kTagNoSpectator) {
      continue;
    }
    avatar::avatarInst_s* const spectator = competitionRace2CreateRacer(race, entity::CompetitorOf(racer)->tag);
    if (spectator != nullptr) {
      PlaceSpectator(spectator, marker);
    }
  }
  marker::marker_Common_Structure_s* fanMarker = FirstMarkerOfType(markers, kMarkerAnimalFan);
  app::appScene_s* const garden = app::appSceneGetSceneById(1);
  ds::dsList2_s animals{};
  int32_t tagClass = kClassAnimal;
  int32_t tag = kTagAny;
  FindGardenActors(garden, race, &tagClass, &tag, &animals);
  if (animals.listSize != 0) {
    for (; fanMarker != nullptr; fanMarker = marker::markerListGetNextOfType(markers, fanMarker, kMarkerAnimalFan)) {
      const uint32_t count = animals.listSize;
      seed = seed * ml::rnd::kMultiplier + ml::rnd::kIncrement;
      const int32_t pick = static_cast<int32_t>(ml::RandomUnit(seed) * static_cast<float>(count));
      avatar::avatarInst_s* const animal = *reinterpret_cast<Ptr<avatar::avatarInst_s>*>(animals.base.get() + static_cast<uint32_t>(pick) * animals.blockSize);
      if (animal->_pinata.tag == kTagNoSpectator) {
        continue;
      }
      avatar::avatarInst_s* const spectator = competitionRace2CreateRacer(race, animal->_pinata.tag);
      if (spectator != nullptr) {
        PlaceSpectator(spectator, fanMarker);
      }
    }
    ds::dsList2Destruct(&animals);
  }
  ds::dsList2_s helpers{};
  tag = kTagAny;
  tagClass = kClassHelper;
  FindGardenActors(garden, race, &tagClass, &tag, &helpers);
  if (helpers.listSize == 0) {
    return;
  }
  auto* helperMarker = reinterpret_cast<competitionRace2HelperMarker_s*>(FirstMarkerOfType(markers, kMarkerHelper));
  uint8_t* top = helpers.top;
  while (helperMarker != nullptr) {
    const int32_t helperTag = helperMarker->helperTag;
    uint8_t* entry = helpers.base;
    while (entry < top && (*reinterpret_cast<Ptr<avatar::avatarInst_s>*>(entry))->_pinata.tag != helperTag) {
      entry += helpers.blockSize;
    }
    if (entry < top) {
      competitionRace2HelperMarker_s copy = *helperMarker;
      copy.avatar.common.markerId = kMarkerTypeAvatar;
      avatar::avatarInst_s* const helper = marker::markerAvatarExecute(&copy.avatar, scene);
      if (helper != nullptr) {
        StartAtRandomCycle(helper);
      }
      top = helpers.top;
    }
    helperMarker = reinterpret_cast<competitionRace2HelperMarker_s*>(marker::markerListGetNextOfType(markers, &helperMarker->avatar.common, kMarkerHelper));
  }
  ds::dsList2Destruct(&helpers);
}
DETIP_NATIVE(sub_823B5CC8, competitionRace2CreateTrackSpectators);

// competitionRace2CreateTrackItems(race): the track items of every lap: for each placement row of the tuning block
// whose lap fraction is above 0, an item in each of the lanes 1, 3, 5 and 7 at that fraction of the lap. The
// competition's item seed is taken as the spectators' seed is, but nothing draws from it: only its clock read is left.
void competitionRace2CreateTrackItems(Race* race) {
  static constexpr uint32_t kItemLanes[4] = {1, 3, 5, 7};  // 0x821300C4
  RaceSeed(support::supportPinataCompetitionGetWorkspace()->shared[support::kCompetitionSharedItemSeed]);
  for (int32_t lap = 0; lap < race->laps; ++lap) {
    for (const competitionRace2ItemRow_s& row : race->tuning.itemRows) {
      if (!(row.lapFraction > 0.0f)) {
        continue;
      }
      const float lapStart = IntToFloat(lap);
      for (const uint32_t lane : kItemLanes) {
        CreateTrackItem(race, &row, lapStart, lane);
      }
    }
  }
}
DETIP_NATIVE(sub_823B6330, competitionRace2CreateTrackItems);

// entitySceneControlPinataCompetitionRace2ClassFuncGet(): the class table, filled on the first call: the scene
// controller's functions, then the class's own (its draw is the scene pass 0xB0, its pre tiling draw 0xB4).
obj::objFunc_s* entitySceneControlPinataCompetitionRace2ClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    funcs.tick = TickSlot<meInstTick>;
    funcs.drawScene = DrawSlot<entitySceneControlPinataCompetitionRace2_meInstDraw>;
    funcs.unknown_B4 = TickSlot<meInstPreTilingDraw>;
  });
}
DETIP_NATIVE(sub_823B0738, entitySceneControlPinataCompetitionRace2ClassFuncGet);

app::appScene_s* entitySceneControlPinataCompetitionRace2GetScene(Race* race) {
  return race->base.scene;
}

// The show keeps the same records as competitionShowSound_s; its fade code walks these three.
competitionShowSound_s* entitySceneControlPinataCompetitionRace2GetSounds(Race* race) {
  return reinterpret_cast<competitionShowSound_s*>(race->sounds);
}

ui::uiCompetitionHud_s* entitySceneControlPinataCompetitionRace2GetHud(Race* race) {
  return race->hud;
}

ui::uiXuiObject_s* entitySceneControlPinataCompetitionRace2GetResults(Race* race) {
  return reinterpret_cast<ui::uiXuiObject_s*>(race->results.get());
}

// The race's getter handed to the class table (native only, unmarked). The race has no serialiser of its own.
void entitySceneControlPinataCompetitionRace2Install() {
  obj::objDefSetClassFuncGet(kDefIdPinataCompetitionRace2, entitySceneControlPinataCompetitionRace2ClassFuncGet);
}

}  // namespace detip::native::entity::scenecontrol
