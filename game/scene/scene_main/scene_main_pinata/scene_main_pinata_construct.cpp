// scene_main_pinata_construct, native: the pinata game's workspace made for a scene (its garden, its target lists, the
// shadow settings and lighting callbacks, its screen masks, its cursor targets and its animation manager) and
// serialised, and the requirement tests of the pinata scene (garden surface cover, garden value and type, play time,
// the player's events and stats, the animal generator, the player's role, tags and tricks). The tests are run by the
// requirements evaluator through its function table (requirements_met.cpp), as requirements::requirementsTestFunc.

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "game/anim/anim_pending.h"
#include "game/app/app_trap_areas.h"
#include "game/asset/asset.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_memorycontainer.h"
#include "game/generator2/generator2.h"
#include "game/generator2/generator2_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/light/light.h"
#include "game/obj/obj_types.h"
#include "game/requirements/requirements.h"
#include "game/rendermanager/rendermanager_screenmask_types.h"
#include "game/requirements/requirements_support.h"
#include "game/scene/scene_pinata.h"
#include "game/scene/scene_pinata_pending.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/tags/tags.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

using requirements::reqAnimal_Structure_s;
using requirements::requirementsTestStack_s;

constexpr int32_t kDefaultGardenType = 29;
constexpr uint32_t kAppSceneUnitCount = 5;
constexpr int32_t kPercentAll = 100;
constexpr float kTicksPerSecond = 60.0f;  // 0x821611C0

// The cover a garden's diggable surface reports: eight bands of its area sampled in hundredths, and the surface tag of
// each band; a tag's cover is counted in hundredths up to 100, then made tens of percent.
constexpr uint32_t kObjDefPinataBg = 23;
constexpr float kCoverStep = 0.01f;  // 0x820E62A4
constexpr int32_t kCoverSamples = 100;
constexpr uint32_t kCoverScale = 10;
constexpr int32_t kTagBand0 = 677;
constexpr int32_t kTagBand1 = 664;
constexpr int32_t kTagBand2A = 674;
constexpr int32_t kTagBand2B = 675;
constexpr int32_t kTagBand3 = 667;
constexpr int32_t kTagBand4 = 669;
constexpr int32_t kTagBand5 = 665;
constexpr int32_t kTagBand6 = 666;
constexpr int32_t kTagBand7 = 673;

// The pinata workspace's flags, all set.
constexpr uint8_t kFlagSet = 1;

// The target lists' blocks, taken 512 at a time.
constexpr uint32_t kTargetAllocBlocksShift = 9;

// The garden as the construct starts it: the clock starting at noon.
constexpr float kGardenDayStart = 43200.0f;  // 0x821618F0
constexpr int32_t kNoHandle = -1;

// The shadow settings the pinata game uses.
constexpr float kShadowBias = 0.0002f;           // 0x8216113C
constexpr float kShadowMapSize = 512.0f;         // 0x821612C4
constexpr float kShadowSlopeBias = 0.0012f;      // 0x821612C0
constexpr float kShadowFieldOfView = 90.0f;      // 0x82133594

// The screen masks' limit once made.
constexpr int32_t kScreenMaskLimit = 0xFFFF;

// The cursor targets as made.
constexpr int32_t kCursorTargetsWordA = 8;
constexpr int32_t kCursorTargetsWordB = 60;
constexpr int32_t kTargetListNoLimit = -1;
constexpr uint32_t kCursorPadKind = 1;

constexpr const char* kFightGlobalRef = "fightglobal";  // 0x8213C9AC

// The workspace's serialised node types.
constexpr uint32_t kNodeControllers = 0xFFFF985Bu;  // -26533
constexpr uint32_t kNodeTargets = 0xFFFF9865u;      // -26523
constexpr uint32_t kNodeIMap = 0xFFFF9863u;         // -26525
constexpr uint32_t kNodeAStar = 0xFFFF985Fu;        // -26529
constexpr uint32_t kNodeFoodSource = 0xFFFF985Du;   // -26531
constexpr uint32_t kNodeGarden = 0xFFFF9859u;       // -26535
constexpr uint32_t kNodeAStarHeader = 0xFFFF9860u;  // -26528

// The evaluator's tested value set to 1 when the test found something.
void SetTestedIfFound(const requirementsTestStack_s& stack, uint32_t found) {
  if (stack.tested != nullptr && found != 0) {
    *stack.tested = 1;
  }
}

// The cover found stored into the evaluator's tested value when both are there; whether it reaches the entry's minimum.
int32_t ReachesCover(const requirementsTestStack_s& stack, uint32_t minimum, uint32_t cover) {
  if (stack.tested != nullptr && cover != 0) {
    *stack.tested = cover;
  }
  return cover >= minimum ? 1 : 0;
}

// A float stored into bytes another module leaves unnamed.
void StoreFloat(uint8_t* bytes, float value) {
  std::memcpy(bytes, &value, sizeof(value));
}

// One of the target workspace's page lists: an empty container, no free blocks, taking 512 blocks at a time.
void ConstructTargetList(ds::dsPageList_s* list, uint32_t blockSize) {
  ds::dsMemoryContainerConstruct(&list->memoryContainer, 0u);
  list->freeListSentinel.first = nullptr;
  list->freeListSentinel.last = nullptr;
  list->blockSize = blockSize;
  list->numFreeBlocks = 0;
  list->memoryContainer.allocSize = blockSize << kTargetAllocBlocksShift;
}

// The screen mask manager's lists emptied and no masks.
void ClearScreenMasks(rendermanager::rendermanagerScreenMaskManager_s* masks) {
  for (uint32_t k = 0; k < rendermanager::kTickParities; ++k) {
    masks->rendered[k] = 0;
    masks->busy[k] = 0;
    masks->spawnTick[k] = 0;
    masks->fenceWanted[k] = 0;
    masks->resultA[k] = 0;
    masks->resultB[k] = 0;
  }
  masks->queryCount = 0;
  masks->queriesPaused = 0;
  masks->lastQueryFence = kScreenMaskLimit;
}

// A new empty dsList2 of blockSize byte blocks.
ds::dsList2_s* NewList2(uint32_t blockSize, uint32_t allocSize) {
  ds::dsList2_s* const list = static_cast<ds::dsList2_s*>(gl::glMemAlloc(sizeof(ds::dsList2_s)));
  ds::dsList2ConstructX(list, static_cast<int32_t>(blockSize), static_cast<int32_t>(allocSize), 0);
  return list;
}

// A structure a workspace points at: begun on the pointer's target, its own serialiser run and the end not checked; a
// read whose begin fails forgets the pointer, and the stream's success is left alone.
template <typename T>
void SerialisePointerMember(serialise::serialiseStream_s* stream, Ptr<T>* field, const char* name, uint32_t nodeType, int32_t (*serialiseFunc)(serialise::serialiseStream_s*, T*)) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, field->get(), name, nodeType, 1) != 0) {
    serialiseFunc(stream, field->get());
    serialise::serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  if (stream->streamType == serialise::kStreamRead) {
    *field = nullptr;
  }
}

// A member structure between a begin and an end, `body` run when the begin succeeds; a failed begin or end clears the
// member on a read and fails the stream.
template <typename Body>
void SerialiseMember(serialise::serialiseStream_s* stream, void* member, uint32_t size, const char* name, uint32_t nodeType, Body body) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, member, name, nodeType, 1) != 0) {
    body();
    if (serialise::serialiseStreamRW_EndStructureX2(stream) != 0) {
      return;
    }
  }
  serialise::serialiseStreamRW_Failed(stream, member, size);
}

// The same with the end not checked and the structure not registered (the sub structure macro).
template <typename Body>
void SerialiseSubStructure(serialise::serialiseStream_s* stream, void* member, uint32_t size, const char* name, uint32_t nodeType, Body body) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, member, name, nodeType, 0) != 0) {
    body();
    serialise::serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  serialise::serialiseStreamRW_Failed(stream, member, size);
}

}  // namespace

// meGardenSurfaceCoverSingle(self, result, cursor): the garden's cover of the entry's tag at least its area.
int32_t meGardenSurfaceCoverSingle(garden::gardenMain_s* self, [[maybe_unused]] int32_t result, const reqAnimal_Structure_s** cursor, [[maybe_unused]] int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, const requirementsTestStack_s& stack) {
  const requirements::reqAnimal_GardenSurfaceCoverSingle_s& entry = requirements::StepCursor(cursor).gardenSurfaceCoverSingle;
  const uint32_t cover = req_meGetGardenSurfaceCoverOfTag(self, entry.tag);
  return ReachesCover(stack, entry.area, cover);
}
DETIP_NATIVE(sub_825397C8, meGardenSurfaceCoverSingle);

// meGardenSurfaceCoverMultipleTagGroup(self, result, cursor): the garden's cover summed over the tags of the entry's tag
// group at least the entry's area. The group stays open, as in the original.
int32_t meGardenSurfaceCoverMultipleTagGroup(garden::gardenMain_s* self, [[maybe_unused]] int32_t result, const reqAnimal_Structure_s** cursor, [[maybe_unused]] int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, const requirementsTestStack_s& stack) {
  const requirements::reqAnimal_GardenSurfaceCoverMultipleTagGroup_s& entry = requirements::StepCursor(cursor).gardenSurfaceCoverMultipleTagGroup;
  const support::supportPinataTagGroup_Unit_s* const group = support::supportPinataTagGroupOpenAssetEx(entry.surfaceTagGroup, 1u);
  uint32_t count = requirements::GroupTagCount(group);
  uint32_t cover = 0;
  for (uint32_t index = 0; count != 0; ++index, --count) {
    cover += req_meGetGardenSurfaceCoverOfTag(self, requirements::GroupTag(group, index));
  }
  return ReachesCover(stack, entry.area, cover);
}
DETIP_NATIVE(sub_82539828, meGardenSurfaceCoverMultipleTagGroup);

// meGardenSurfaceCoverMultiple(self, result, cursor): as meGardenSurfaceCoverSingle for a GardenSurfaceCoverMultiple
// entry.
int32_t meGardenSurfaceCoverMultiple(garden::gardenMain_s* self, [[maybe_unused]] int32_t result, const reqAnimal_Structure_s** cursor, [[maybe_unused]] int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, const requirementsTestStack_s& stack) {
  const requirements::reqAnimal_GardenSurfaceCoverMultiple_s& entry = requirements::StepCursor(cursor).gardenSurfaceCoverMultiple;
  const uint32_t cover = req_meGetGardenSurfaceCoverOfTag(self, entry.tag);
  return ReachesCover(stack, entry.area, cover);
}
DETIP_NATIVE(sub_825398C0, meGardenSurfaceCoverMultiple);

// meGardenValue(self, result, cursor, percent): the active player's garden value (0 without a player) at least the
// entry's. Sets the tested flag.
int32_t meGardenValue([[maybe_unused]] garden::gardenMain_s* self, [[maybe_unused]] int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, const requirementsTestStack_s& stack) {
  const player::playerInst_s* const active = player::playerInstGetCurrentPlayer();
  const requirements::reqAnimal_GardenValue_s& entry = requirements::StepCursor(cursor).gardenValue;
  if (requirements::CountDownRepeat(stack)) {
    return 1;
  }
  const uint32_t value = active != nullptr ? player::playerInstGetGardenValue(active) : 0u;
  requirements::SetTestedFlag(stack);
  if (!(value < entry.value)) {
    *percent = kPercentAll;
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_82539920, meGardenValue);

// mePlayerIsClient(self, result, cursor): whether this machine is a client of session 0.
int32_t mePlayerIsClient([[maybe_unused]] garden::gardenMain_s* self, [[maybe_unused]] int32_t result, const reqAnimal_Structure_s** cursor, [[maybe_unused]] int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, const requirementsTestStack_s& stack) {
  requirements::StepCursor(cursor);
  if (requirements::CountDownRepeat(stack)) {
    return 1;
  }
  return static_cast<int32_t>(live::liveSessionInstIsClient(0u));
}
DETIP_NATIVE(sub_82539C90, mePlayerIsClient);

// meCurrentGardenIsOfType(self, result, cursor): whether the app scene unit holding self's scene is of the entry's type;
// without a scene or a unit holding it, whether the type is the default 29.
int32_t meCurrentGardenIsOfType(garden::gardenMain_s* self, [[maybe_unused]] int32_t result, const reqAnimal_Structure_s** cursor, [[maybe_unused]] int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, [[maybe_unused]] const requirementsTestStack_s& stack) {
  const requirements::reqAnimal_CurrentGardenIsOfType_s& entry = requirements::StepCursor(cursor).currentGardenIsOfType;
  const app::appScene_s* const scene = garden::gardenMainGetScene(self);
  if (scene != nullptr) {
    for (uint32_t unit = 0; unit < kAppSceneUnitCount; ++unit) {
      if (scene == app::appSceneWorkspaceGetUnitScene(unit)) {
        return static_cast<uint32_t>(entry.id) == static_cast<uint32_t>(app::TrapAreaLike(app::appSceneWorkspaceGetUnitType(unit))) ? 1 : 0;
      }
    }
  }
  return entry.id == kDefaultGardenType ? 1 : 0;
}
DETIP_NATIVE(sub_82539CD0, meCurrentGardenIsOfType);

// SelfIsOfTag(self, result, cursor): whether the actor has the entry's tag, result when it has another;
// without an actor, whether the tag is the one requirementsMetFromTag evaluates for.
int32_t SelfIsOfTag([[maybe_unused]] garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, [[maybe_unused]] int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, const requirementsTestStack_s& stack) {
  const requirements::reqAnimal_SelfIsOfTag_s& entry = requirements::StepCursor(cursor).selfIsOfTag;
  const avatar::avatarInst_s* const actor = stack.actor;
  const uint32_t tag = static_cast<uint32_t>(entry.tag);
  if (actor == nullptr) {
    return static_cast<uint32_t>(requirements::requirementsMetFromTagTag()) == tag ? 1 : 0;
  }
  if (static_cast<uint32_t>(avatar::avatarInstGetTag(actor)) == tag) {
    return 1;
  }
  return result;
}
DETIP_NATIVE(sub_82539D40, SelfIsOfTag);

// meDummy(self, result, cursor): an entry that always passes.
int32_t meDummy([[maybe_unused]] garden::gardenMain_s* self, [[maybe_unused]] int32_t result, const reqAnimal_Structure_s** cursor, [[maybe_unused]] int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, [[maybe_unused]] const requirementsTestStack_s& stack) {
  requirements::StepCursor(cursor);
  return 1;
}
DETIP_NATIVE(sub_82539D90, meDummy);

// LearntTrick(self, result, cursor): whether the actor has learnt at least the entry's count of its two tricks.
int32_t LearntTrick([[maybe_unused]] garden::gardenMain_s* self, [[maybe_unused]] int32_t result, const reqAnimal_Structure_s** cursor, [[maybe_unused]] int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, const requirementsTestStack_s& stack) {
  const requirements::reqAnimal_LearntTrick_s& entry = requirements::StepCursor(cursor).learntTrick;
  if (requirements::CountDownRepeat(stack)) {
    return 1;
  }
  const avatar::avatarInst_s* const actor = stack.actor;
  if (actor == nullptr) {
    return 0;
  }
  const entity::entityBodyPinataInst_s* const body = avatar::avatarInstGetBody(actor);
  const int32_t learnt = (entity::entityBodyGetTrickLearnt(body, 1) == 1 ? 1 : 0) + (entity::entityBodyGetTrickLearnt(body, 0) == 1 ? 1 : 0);
  return learnt >= entry.tricks ? 1 : 0;
}
DETIP_NATIVE(sub_82539DA8, LearntTrick);

// CouchSocialGamePlayTimeReached(self, result, cursor, percent): whether the active player has played at least the
// entry's minutes and seconds. Sets the tested flag.
int32_t CouchSocialGamePlayTimeReached([[maybe_unused]] garden::gardenMain_s* self, [[maybe_unused]] int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, const requirementsTestStack_s& stack) {
  const requirements::reqAnimal_CouchSocialGamePlayTimeReached_s& entry = requirements::StepCursor(cursor).couchSocialGamePlayTimeReached;
  if (requirements::CountDownRepeat(stack)) {
    return 1;
  }
  const float played = player::playerInstGetPlayTimeTicks(player::playerInstGetCurrentPlayer());
  const uint32_t seconds = entry.minutes * 60 + entry.seconds;
  const float needed = static_cast<float>(seconds) * kTicksPerSecond;
  requirements::SetTestedFlag(stack);
  if (played < needed) {
    return 0;
  }
  *percent = kPercentAll;
  return 1;
}
DETIP_NATIVE(sub_82539550, CouchSocialGamePlayTimeReached);

// req_meGetGardenSurfaceCoverOfTag(self, tag): how much of the garden's diggable surface (its scene's first background,
// when that is the surface) the tag covers, in tens of percent: the surface's coverage bands sampled in hundredths, the
// hundredths falling in the tag's band counted until the band ends. 0 without a surface.
uint32_t req_meGetGardenSurfaceCoverOfTag(garden::gardenMain_s* self, int32_t tag) {
  if (self == nullptr) {
    return 0;
  }
  const avatar::avatarInst_s* const background = app::appSceneGetFirstBackground(garden::gardenMainGetScene(self));
  if (background == nullptr || reinterpret_cast<const obj::objInst_s*>(background)->defId != kObjDefPinataBg) {
    return 0;
  }
  const diggablesurface::diggablesurfaceInst_s* const surface = avatar::avatarInstGetDiggableSurface(background);
  if (surface == nullptr) {
    return 0;
  }
  float longGrass = 0.0f;
  float grass = 0.0f;
  float water = 0.0f;
  float soil = 0.0f;
  float hardSoil = 0.0f;
  float snow = 0.0f;
  float sand = 0.0f;
  float outside = 0.0f;
  diggablesurface::diggablesurfaceInstGetCoverageStats(surface, &longGrass, &grass, &water, &soil, &hardSoil, &snow, &sand, &outside);

  // The band thresholds: each band's share added to the ones before it.
  const float band0 = hardSoil;
  const float band1 = soil + band0;
  const float band2 = water + band1;
  const float band3 = grass + band2;
  const float band4 = longGrass + band3;
  const float band5 = band4 + sand;
  const float band6 = snow + band5;
  uint32_t count = 0;
  float sample = kCoverStep;
  for (int32_t i = 0; i < kCoverSamples; ++i, sample = sample + kCoverStep) {
    bool match;
    if (sample < band0) {
      // The first band counts its tag but never ends the count.
      if (tag == kTagBand0) {
        ++count;
      }
      continue;
    } else if (sample < band1) {
      match = tag == kTagBand1;
    } else if (sample < band2) {
      match = tag == kTagBand2A || tag == kTagBand2B;
    } else if (sample < band3) {
      match = tag == kTagBand3;
    } else if (sample < band4) {
      match = tag == kTagBand4;
    } else if (sample < band5) {
      match = tag == kTagBand5;
    } else if (sample < band6) {
      match = tag == kTagBand6;
    } else {
      match = tag == kTagBand7;
    }
    if (match) {
      ++count;
    } else if (count != 0) {
      break;
    }
  }
  return count * kCoverScale;
}
DETIP_NATIVE(sub_82539628, req_meGetGardenSurfaceCoverOfTag);

// mePlayerHasEvent(self, result, cursor, percent): whether the active player's history has the entry's event with its
// tag at least the entry's count of times. Sets the tested flag when it has any.
int32_t mePlayerHasEvent([[maybe_unused]] garden::gardenMain_s* self, [[maybe_unused]] int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, const requirementsTestStack_s& stack) {
  const requirements::reqAnimal_PlayerHasEvent_s& entry = requirements::StepCursor(cursor).playerHasEvent;
  const player::playerHistory_s* const history = player::playerInstGetHistory(player::playerInstGetCurrentPlayer());
  if (requirements::CountDownRepeat(stack)) {
    return 1;
  }
  const uint32_t count = player::playerHistoryGetEventCount(history, static_cast<uint32_t>(entry.eventId), entry.tag);
  SetTestedIfFound(stack, count);
  if (count < entry.count) {
    return 0;
  }
  *percent = kPercentAll;
  return 1;
}
DETIP_NATIVE(sub_825399D0, mePlayerHasEvent);

// mePlayerHasStat(self, result, cursor, percent): whether the active player's stat is at least the entry's count.
// Sets the tested flag when the stat is not 0.
int32_t mePlayerHasStat([[maybe_unused]] garden::gardenMain_s* self, [[maybe_unused]] int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, const requirementsTestStack_s& stack) {
  const requirements::reqAnimal_PlayerHasStat_s& entry = requirements::StepCursor(cursor).playerHasStat;
  if (requirements::CountDownRepeat(stack)) {
    return 1;
  }
  const uint32_t stat = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(static_cast<uint32_t>(entry.stat), player::playerInstGetCurrentPlayer());
  SetTestedIfFound(stack, stat);
  if (stat < entry.count) {
    return 0;
  }
  *percent = kPercentAll;
  return 1;
}
DETIP_NATIVE(sub_82539AB8, mePlayerHasStat);

// meAnimalGeneratorFlagSet(self, result, cursor, percent): for the entry's tag, with the entry's resident flag set,
// whether the garden's generator has the animal resident (an unclassified tag the generator uses); else whether the
// species has visited.
int32_t meAnimalGeneratorFlagSet(garden::gardenMain_s* self, [[maybe_unused]] int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, const requirementsTestStack_s& stack) {
  const requirements::reqAnimal_AnimalGeneratorFlagSet_s& entry = requirements::StepCursor(cursor).animalGeneratorFlagSet;
  if (requirements::CountDownRepeat(stack)) {
    return 1;
  }
  const int32_t tag = entry.tag;
  uint32_t set;
  if (entry.resident != 0) {
    const generator2::generator2Generator_s* const generator = garden::gardenMainGetGenerator(self);
    if (generator == nullptr) {
      return 0;
    }
    const generator2::generator2ActiveList_s* const animals = generator->activeList;
    if (support::supportPinataTagClassify(tag) != 0) {
      set = 0;
    } else {
      // The guest reads through a null active list; natively an animal there counts as not set.
      const generator2::generator2ActivationData_s* const animal = animals != nullptr ? &animals->activeData[tags::SpeciesOf(tag)] : nullptr;
      set = (animal == nullptr || animal->isUsable == 0) ? 0u : animal->hasBeenResident;
    }
  } else {
    set = generator2::generator2GeneratorGetSpeciesHasVisited(garden::gardenMainGetGenerator(self), tag);
  }
  if (set == 0) {
    return 0;
  }
  *percent = kPercentAll;
  return 1;
}
DETIP_NATIVE(sub_82539B90, meAnimalGeneratorFlagSet);

// sceneMainPinataConstruct(scene): the pinata workspace of a scene: its flags set, its target lists, the shadow
// settings and the avatars' lighting callback, on the first scene the stats, meters and generator peek numbering, the
// garden (with a list of the crates on their way on a client), the screen masks and the scene's lighting callback, the
// cursor targets and pad, the animation manager's lists, and the fight globals opened.
scenePinata_s* sceneMainPinataConstruct(app::appScene_s* scene) {
  scenePinata_s* const pinata = static_cast<scenePinata_s*>(gl::glMemAllocCleared(sizeof(scenePinata_s)));
  pinata->scene = scene;
  for (int i = 0; i < kScenePinataFlags; ++i) {
    pinata->flags[i] = kFlagSet;
  }
  pinata->flagsScene = scene;

  ds::dsHandleWorkspace_s* const handles = &pinata->scene->handleWorkspace;
  ConstructTargetList(&pinata->targets.groupList, scenePinataTargetGroupSize());
  ConstructTargetList(&pinata->targets.targetList, scenePinataTargetSize());
  sceneAvatarPreRenderCallback() = scenePinataLightingAvatarPreRenderSetupCallback;
  pinata->targets.handleWorkspace = handles;
  light::lightShadowShadowBuffers_s* const shadowBuffers = light::lightShadowGetShadowBuffers();
  light::lightShadowShadowBufferDual_s* const dual = light::lightShadowGetShadowBufferDual();
  StoreFloat(&shadowBuffers->unknown_D310[0], kShadowBias);
  StoreFloat(&shadowBuffers->unknown_D310[4], kShadowBias);
  dual->innerRadius = kShadowFieldOfView;
  dual->outerRadius = kShadowMapSize;
  StoreFloat(&dual->unknown_08[4], kShadowBias);
  StoreFloat(&dual->unknown_08[8], kShadowSlopeBias);
  StoreFloat(&dual->unknown_08[0], kShadowBias);

  // The first scene numbers the generator's usable tags for its peek list, once. A garden's save holds the list by these
  // numbers, so a mod's species get none: the save would mean others with another set of mods.
  if (app::appSceneGetCount() == 0) {
    stats::statsManagerInit();
    support::supportPinataHappyMeterInit();
    support::supportPinataSweetNSourMeterInit();
    scenePinataPeek_s* const peek = scenePinataGetPeek();
    if (peek->count == 0) {
      peek->speciesIndex.assign(tags::kBaseSpeciesCount, 0u);
      for (uint32_t i = 0; i < tags::kBaseSpeciesCount; ++i) {
        if (support::supportPinataTagIsUsable(tags::SpeciesTag(i)) != 0) {
          const uint32_t index = peek->count;
          peek->speciesIndex[i] = index;
          peek->count = index + 1;
        }
      }
    }
  }

  garden::gardenMain_s* const garden = static_cast<garden::gardenMain_s*>(gl::glMemAllocCleared(garden::gardenMainWorkspaceSize()));
  app::appScene_s* const owner = pinata->scene;
  garden::gardenMainSetScene(garden, owner);
  garden::gardenMainActiveForSave(garden) = 0;
  garden::gardenMainShopBorderId(garden) = kNoHandle;
  garden::gardenMainTagCacheDirty(garden) = 1;
  garden::gardenMainTimeStart(garden) = kGardenDayStart;
  garden::gardenMainTagCacheNext(garden) = owner->timer.elapsedTicks;
  garden::gardenMainUnknown34(garden) = kNoHandle;
  garden::gardenMainUnknown38(garden) = kNoHandle;
  garden::gardenMainChallenges(garden) = nullptr;
  if (live::liveSessionInstIsClient(0u) != 0) {
    const uint32_t crateSize = garden::gardenMainPendingCrateSize();
    garden::gardenMainPendingCrates(garden) = NewList2(crateSize, crateSize);
  } else {
    garden::gardenMainPendingCrates(garden) = nullptr;
  }
  pinata->garden = garden;

  rendermanager::rendermanagerScreenMaskManager_s* const masks = static_cast<rendermanager::rendermanagerScreenMaskManager_s*>(gl::glMemAllocCleared(sizeof(rendermanager::rendermanagerScreenMaskManager_s)));
  masks->made = 1;
  masks->commandBuffers[0] = 0;
  masks->commandBuffers[1] = 0;
  ClearScreenMasks(masks);
  scene->doneCallback = scenePinataLightingPreRenderSetupCallback;
  pinata->screenMasks = masks;

  // The cursor targets: three target lists, then the cursor's pad.
  scenePinataCursorTargets_s* const targets = &pinata->cursorTargets;
  targets->active = 1;
  targets->cursorShown = nullptr;
  targets->cursorOther = nullptr;
  targets->unknown_2C = 0;
  targets->unknown_1C = kCursorTargetsWordA;
  targets->unknown_20 = kCursorTargetsWordB;
  targets->unknown_28 = 0;
  for (Ptr<cursor::cursorInst_s>& slot : targets->cursorsByKey) {
    slot = nullptr;
  }
  for (Ptr<cursor::cursorTargetList_s>& slot : targets->targetLists) {
    cursor::cursorTargetList_s* const list = static_cast<cursor::cursorTargetList_s*>(gl::glMemAlloc(sizeof(cursor::cursorTargetList_s)));
    slot = list;
    list->previous = nullptr;
    list->first = nullptr;
    slot->max = kTargetListNoLimit;
  }
  targets->padActive = 1;
  targets->unknown_C8 = 0;
  targets->unknown_CC = 0;
  pad::padInfoInit(&targets->pad, kCursorPadKind, 0u);
  targets->padFlag = 0;

  // The animation manager: the newly registered list and the two lists of avatars animated on alternate ticks.
  scenePinataRenderJobs_s* const jobs = &pinata->renderJobs;
  jobs->newlyRegisteredList = NewList2(sizeof(Ptr<avatar::avatarInst_s>), 0u);
  for (Ptr<ds::dsList2_s>& list : jobs->avatarLists) {
    list = NewList2(sizeof(Ptr<avatar::avatarInst_s>), 0u);
  }
  jobs->totalNumAvatars = 0;
  jobs->curTickList = 0;
  jobs->curInsertList = 0;

  uint8_t aid[8] = {};
  game::gameAssetRefGetAid(kFightGlobalRef, aid);
  pinata->fightGlobal = asset::assetManOpen_821D1CD0(aid);
  return pinata;
}
DETIP_NATIVE(sub_82539E28, sceneMainPinataConstruct);

// sceneMainPinataWorkspace_Serialise(stream, pinata): the controllers' and targets' sizes, the imap and the garden
// behind their pointers, the lighting mode, the astar workspace, the food sources and the generator's pointer.
// Always 1.
int32_t sceneMainPinataWorkspace_Serialise(serialise::serialiseStream_s* stream, scenePinata_s* pinata) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(scenePinata_s));
  SerialiseMember(stream, &pinata->controllers, sizeof(pinata->controllers), "controllers", kNodeControllers, [&] { serialiseStreamSetStructureSizeIfUnset(stream, sizeof(pinata->controllers)); });
  SerialiseMember(stream, &pinata->targets, sizeof(pinata->targets), "targetWorkspace", kNodeTargets, [&] { serialiseStreamSetStructureSizeIfUnset(stream, sizeof(pinata->targets)); });
  SerialisePointerMember(stream, &pinata->iMap, "imap", kNodeIMap, scenePinataIMapWorkspace_Serialise);
  SerialiseSubStructure(stream, &pinata->lighting, sizeof(pinata->lighting), "lighting", kNodeSubStructure, [&] { scenePinataLightingWorkspace_Serialise(stream, &pinata->lighting); });
  SerialiseMember(stream, &pinata->aStar, sizeof(pinata->aStar), "aStar", kNodeAStar, [&] { scenePinataAStarPPWorkspace_Serialise(stream, &pinata->aStar); });
  SerialiseMember(stream, &pinata->foodSource, sizeof(pinata->foodSource), "foodSource", kNodeFoodSource, [&] { scenePinataFoodSourceWorkspace_Serialise(stream, &pinata->foodSource); });
  SerialisePointerMember(stream, &pinata->garden, "garden", kNodeGarden, garden::gardenMainWorkspace_Serialise);
  RWPointer(stream, &pinata->generator, "generator");
  return 1;
}
DETIP_NATIVE(sub_8253A1E0, sceneMainPinataWorkspace_Serialise);

// scenePinataAStarPPWorkspace_Serialise(stream, aStar): the header's size, the grid's node counts, and the addresses of
// its four node buffers (by name only). Always 1.
int32_t scenePinataAStarPPWorkspace_Serialise(serialise::serialiseStream_s* stream, scenePinataAStarPPWorkspace_s* aStar) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(scenePinataAStarPPWorkspace_s));
  constexpr uint32_t kHeaderSize = offsetof(scenePinataAStarPPWorkspace_s, numNodesBaseX);
  SerialiseMember(stream, aStar, kHeaderSize, "__pinataAStar", kNodeAStarHeader, [&] { serialiseStreamSetStructureSizeIfUnset(stream, kHeaderSize); });
  RWInt(stream, &aStar->numNodesBaseX, "numNodesBaseX");
  RWInt(stream, &aStar->numNodesBaseZ, "numNodesBaseZ");
  RWInt(stream, &aStar->numNodesOverlayX, "numNodesOverlayX");
  RWInt(stream, &aStar->numNodesOverlayZ, "numNodesOverlayZ");
  for (Ptr<void>& table : aStar->proximityTables) {
    serialiseStreamRW_AddressX(stream, table.get(), "name");
  }
  return 1;
}
DETIP_NATIVE(sub_8253A590, scenePinataAStarPPWorkspace_Serialise);

}  // namespace detip::native::scene
