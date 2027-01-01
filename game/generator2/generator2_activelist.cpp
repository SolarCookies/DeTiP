// generator2_activelist, native: the active list, what the generator knows of every species: their counts in the
// garden, the penalty timers, the visit calendar test, the events that change a species, and the memories a resident
// leaves, and the list's serialisers.

#include <algorithm>
#include <bit>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <vector>

#include "game/anim/anim_types.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list.h"
#include "game/entity/entity_body_types.h"
#include "game/garden/garden_types.h"
#include "game/generator2/generator2.h"
#include "game/generator2/generator2_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/modding/worlds/world_visitors.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/requirements/requirements.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/tags/tags.h"
#include "game/tags/tags_save.h"
#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::generator2 {

namespace {

namespace fpu = ml::fpu;

constexpr float kDaysPerSecond = std::bit_cast<float>(0x37422E45u);  // 1 / 86400, 0x82161198
constexpr float kMinute = 60.0f;                                     // 0x821611C0

// The body flags the counts read (the pinata body's bytes at +1067 and +1120): the animal does not count as a
// visitor, and it should be resident.
constexpr uint32_t kBodyFlagNotAVisitor = 27;
constexpr uint32_t kBodyFlagWantResident = pinataactor::kFlagWantResident;

// The species that may visit any time once the story's player has stat 9190.
constexpr int32_t kTagStatGated = 140;
constexpr uint32_t kStatAnyTimeVisits = 9190;

// generator2ActiveListSetEvent's events (names proposed after what each sets).
constexpr uint32_t kEventAppeared = 0;
constexpr uint32_t kEventAppearancePending = 1;
constexpr uint32_t kEventVisited = 2;
constexpr uint32_t kEventVisitQuick = 4;
constexpr uint32_t kEventEaten = 6;
constexpr uint32_t kEventDied = 7;
constexpr uint32_t kEventDeactivate = 8;
constexpr uint32_t kEventSold = 9;
constexpr uint32_t kEventSoldShort = 10;
constexpr uint32_t kEventSoldAgain = 11;
constexpr uint32_t kEventBlocked = 12;
constexpr uint32_t kEventPassedObstacle = 13;

// The requirement kinds the generator tests (requirementsExist and requirementsMetFromTag).
constexpr uint32_t kReqAppear = 0;
constexpr uint32_t kReqEnter = 1;
constexpr uint32_t kReqPreActive = 7;
constexpr uint32_t kReqObstacle = 25;
constexpr uint32_t kReqMemories = 5;  // the requirement a juice's memories are kept for (its just for fun one: justForFun5)

constexpr float kAppearedPenalty = 14400.0f;   // four hours, 0x82161CA4
constexpr float kSoldPenalty = 129600.0f;      // a day and a half, 0x82161CA0
constexpr float kSoldPenaltyShort = 43200.0f;  // half a day, 0x821618F0

// The anim events timeline every species keeps open over its calendar.
constexpr const char* kTimelineFormat = "aid_animevents_pinata_actor_animal_%s_timeline";  // 0x82137E3C

// The stats word at +668: the low half word is the animal level.
constexpr uint32_t kAnimalLevelMask = 0xFFFFu;

// The thread's random float in [1, 2) less 1, plus 1 again, as the activation's wait is drawn.
int32_t DrawPreActiveWait() {
  const float unit = RandomUnit();
  return fpu::ConvertToInt32TowardZero(static_cast<double>(unit + 1.0f));
}

// The first pinata of the scene with the id, null for none. Natively a missing scene has none; the original reads the
// list at guest address 1652 without one.
avatar::avatarInst_s* FirstPinataOfScene(int32_t sceneId) {
  const app::appScene_s* scene = app::appSceneGetSceneById(sceneId);
  return scene != nullptr ? app::appSceneGetFirstPinata(scene) : nullptr;
}

// The time of day as a share of the day.
float DayShare(const garden::gardenMain_s* gardenMain) {
  return pinata::pinataClockStateGetSecondsOfDay(garden::gardenMainGetClockState(gardenMain)) * kDaysPerSecond;
}

// Whether a time lies in the window from now to later, the window wrapping past midnight when later is before now;
// an empty window when the two are equal.
bool InWindow(float time, float now, float later) {
  if (later == now) {
    return false;
  }
  if (later > now) {
    return !(time < now) && time < later;
  }
  return !(time < now) || time < later;
}

// The requirement a juice's actor counts its memories by: the just for fun one in that mode when it has one, else its
// own.
const requirements::reqAnimal_Structure_s* JuiceRequirements(const pinatajuice::pinatajuiceInst_s* juice) {
  const requirements::requirementsManagerUnit_s* unit = juice->requirementsUnit;
  const requirements::reqAnimal_Structure_s* found = nullptr;
  if (unit != nullptr) {
    if (player::playerInstGetJustForFunFlag() != 0) {
      found = unit->justForFun5;
    }
    if (found == nullptr) {
      found = unit->requirements[kReqMemories];
    }
  }
  return found;
}

}  // namespace

// generator2ActiveList_meUpdateAnimalCounts(gardenMain, sceneId, activeList): every species' counts recounted from the
// pinatas of the scene with that id. One in state 0 or 2 whose body says it does not live in the garden is a non
// resident, and counts towards the total of visitors unless its body says it is no visitor; every other one is a
// resident.
void generator2ActiveList_meUpdateAnimalCounts(garden::gardenMain_s* gardenMain, int32_t sceneId, generator2ActiveList_s* activeList) {
  for (generator2ActivationData_s& entry : ActiveSpecies(activeList)) {
    entry.numResident = 0;
    entry.numNonResident = 0;
  }
  activeList->totalNonVisitors = 0;
  for (avatar::avatarInst_s* avatar = FirstPinataOfScene(sceneId); avatar != nullptr; avatar = avatar::avatarInstGetNextPinata(avatar)) {
    generator2ActivationData_s* entry = Species(activeList, avatar::avatarInstGetTag(avatar));
    if (entry == nullptr) {
      continue;
    }
    const int32_t state = avatar::avatarInstGetState(avatar);
    const entity::entityBodyPinataInst_s* body = avatar::avatarInstGetBody(avatar);
    if ((state == 0 || state == 2) && body != nullptr && body->pinataBody.flags[kBodyFlagWantResident] == 0) {
      ++entry->numNonResident;
      if (avatar::avatarInstGetBody(avatar)->pinataBody.flags[kBodyFlagNotAVisitor] == 0) {
        ++activeList->totalNonVisitors;
      }
    } else {
      ++entry->numResident;
    }
  }
}
DETIP_NATIVE(sub_824EAF38, generator2ActiveList_meUpdateAnimalCounts);

// generator2ActiveListTick(gardenMain, sceneId, activeList, reqsToUpdate): the counts recounted, then reqsToUpdate
// usable species (all of them for -1) updated from the one checked next, wrapping at the last, and every species' three penalty
// timers run down by the garden's step to no less than 0. Retail quirk kept: an unusable species does not count towards
// reqsToUpdate, so a list with no usable species never ends the loop.
void generator2ActiveListTick(garden::gardenMain_s* gardenMain, int32_t sceneId, generator2ActiveList_s* activeList, int32_t reqsToUpdate) {
  const int32_t species = static_cast<int32_t>(tags::SpeciesCount());
  const int32_t count = reqsToUpdate == -1 ? species : reqsToUpdate;
  generator2ActiveList_meUpdateAnimalCounts(gardenMain, sceneId, activeList);
  for (int32_t updated = 0; updated < count; ++updated) {
    generator2ActivationData_s* entry = &activeList->activeData[activeList->runtime.checkIdx];
    if (entry->isUsable != 0) {
      generator2ActiveList_meUpdateEntry(gardenMain, sceneId, activeList, entry);
    } else {
      --updated;
    }
    const int32_t next = activeList->runtime.checkIdx + 1;
    activeList->runtime.checkIdx = next;
    if (next == species) {
      activeList->runtime.checkIdx = 0;
    }
  }
  const float step = pinata::pinataClockStateGetSecondsDelta(garden::gardenMainGetClockState(gardenMain));
  for (generator2ActivationData_s& entry : ActiveSpecies(activeList)) {
    for (float* timer : {&entry.beenEatenTimer, &entry.diedPenaltyTimer, &entry.soldPenaltyTimer}) {
      const float left = *timer - step;
      *timer = std::max(left, 0.0f);
    }
  }
}
DETIP_NATIVE(sub_824EA510, generator2ActiveListTick);

// generator2ActiveListCanVisitAt(gardenMain, activeList, tag, offset) (name proposed): whether the species may visit
// between now and `offset` days from now (the time of day wrapped past 1). 1 for a species not in play, and for tag
// 140 once the story's player has stat 9190; 0 while the species' calendar holds it off. Otherwise the first calendar
// event that sets the no visit flag in the window decides (its start value clear means yes); none means yes.
uint32_t generator2ActiveListCanVisitAt(const garden::gardenMain_s* gardenMain, generator2ActiveList_s* activeList, int32_t tag, float offset) {
  const generator2ActivationData_s* entry = Species(activeList, tag);
  if (entry == nullptr) {
    return 1;
  }
  if (tag == kTagStatGated && support::supportPinataScript_meIsStatSet() != 0) {
    return 1;
  }
  const float now = DayShare(gardenMain);
  if (entry->timeCtrl.flags[kTimeCtrlFlagNoVisit] != 0) {
    return 0;
  }
  float later = now + offset;
  if (later > 1.0f) {
    later -= 1.0f;
  }
  for (const anim::animEvent_Common_Structure_s* calendar = entry->timeCtrl.events; calendar->eventId != 0; calendar = anim::animEventNext(calendar)) {
    const uint16_t type = calendar->eventId;
    const bool setsFlag = type == support::kTimeCtrlSetFlag || type == support::kTimeCtrlSetFlagStartEnd;
    const anim::animEventExtra_PinataTime_SetFlagDuration_s& setFlag = anim::animEventAs<support::supportPinataTimeCtrlSetFlagEvent_s>(calendar)->extra;
    if (InWindow(calendar->cycle, now, later) && setsFlag && static_cast<uint32_t>(setFlag.flagId) == kTimeCtrlFlagNoVisit) {
      return setFlag.set == 0 ? 1u : 0u;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_824EA838, generator2ActiveListCanVisitAt);

// generator2ActiveListCreate(eatenBoostMinutes, diedPenaltyMinutes): a cleared active list: the two times in seconds,
// the check from the first species, and each species' tag and whether it is usable; a usable one gets its animal level
// from its stats and its anim events timeline opened into its time control. Natively a species without stats is given
// level 0 and no use count is taken back; the original reads its level at guest address 668 and lowers the word at 8.
generator2ActiveList_s* generator2ActiveListCreate(float eatenBoostMinutes, float diedPenaltyMinutes) {
  auto* activeList = static_cast<generator2ActiveList_s*>(gl::glMemAllocCleared(sizeof(generator2ActiveList_s)));
  activeList->activeData = static_cast<generator2ActivationData_s*>(gl::glMemAllocCleared(tags::SpeciesCount() * static_cast<uint32_t>(sizeof(generator2ActivationData_s))));
  activeList->eatenBoostTime = eatenBoostMinutes * kMinute;
  activeList->diedPenaltyTime = diedPenaltyMinutes * kMinute;
  activeList->runtime.checkIdx = 0;
  activeList->runtime.timeCtrlUpdate = 0;
  for (uint32_t index = 0; index < tags::SpeciesCount(); ++index) {
    const int32_t tag = tags::SpeciesTag(index);
    generator2ActivationData_s& data = activeList->activeData[index];
    const int32_t usable = support::supportPinataTagIsUsable(tag);
    data.tag = tag;
    data.isUsable = static_cast<uint32_t>(usable);
    if (usable != 0) {
      stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
      const stats::statsCommon_s* stats = unit != nullptr ? unit->common.get() : nullptr;
      data.animalLevel = stats != nullptr ? static_cast<int32_t>(stats::statsGetAnimalLevelWord(stats) & kAnimalLevelMask) : 0;
      if (unit != nullptr) {
        --unit->refCount;
      }
      char aid[stats::kAidTextSize];
      stats::statsCommonGetAid(stats, aid, kTimelineFormat);
      support::supportPinataTimeCtrl_s& timeCtrl = data.timeCtrl;
      gl::glMemClear1(&timeCtrl, 0, sizeof(timeCtrl));
      timeCtrl.events = static_cast<const anim::animEvent_Common_Structure_s*>(asset::assetManOpen(aid));
      timeCtrl.offset = 0.0f;
      timeCtrl.owner = nullptr;
      timeCtrl.lastCycle = 0.0f;
      support::supportPinataTimeCtrlAlloc(&timeCtrl, 0.0f);
    } else {
      data.animalLevel = -1;
    }
    for (generator2ActivationResidentData_s& resident : data.residentReqData) {
      resident.memory = nullptr;
      resident.usedByUniqueId = 0;
    }
  }
  return activeList;
}
DETIP_NATIVE(sub_824EA3C0, generator2ActiveListCreate);

// generator2ActiveListSetEvent(activeList, tag, event, sceneId, value) (name proposed): an event of a usable animal
// species: it appeared (the first time its pre active requirement drops its activation; away from the gardens of scene
// 33 and 34 it is penalised for four hours), its appearance is pending, it visited (no penalty), a quick visit, it was
// eaten (the eaten boost added), it died (the died penalty), it is deactivated, it was sold (a day and a half, or half a
// day at most), it is blocked or passed an obstacle (when it has that requirement). Returns what the original leaves in
// r3: the classify's or the requirement test's result.
uint32_t generator2ActiveListSetEvent(generator2ActiveList_s* activeList, int32_t tag, uint32_t event, int32_t sceneId, uint32_t value) {
  uint32_t result = static_cast<uint32_t>(support::supportPinataTagClassify(tag));
  if (result != 0) {
    return result;
  }
  generator2ActivationData_s* entry = SpeciesEntry(activeList, tag);
  if (entry->isUsable == 0) {
    return result;
  }
  switch (event) {
    case kEventAppeared:
      if (entry->hasAppeared == 0) {
        result = static_cast<uint32_t>(requirements::requirementsExist(tag, kReqPreActive));
        if (result != 0) {
          entry->isActivated = 0;
        }
        entry->hasAppeared = 1;
      }
      if (!IsTrapAreaScene(sceneId)) {
        entry->diedPenaltyTimer = kAppearedPenalty;
      }
      break;
    case kEventAppearancePending:
      entry->isAppearancePending = value;
      break;
    case kEventVisited:
      entry->hasVisited = 1;
      entry->diedPenaltyTimer = 0.0f;
      break;
    case kEventVisitQuick:
      entry->visitQuick = value;
      break;
    case kEventEaten:
      entry->beenEatenTimer += activeList->eatenBoostTime;
      entry->diedPenaltyTimer = 0.0f;
      break;
    case kEventDied:
      entry->diedPenaltyTimer = activeList->diedPenaltyTime;
      break;
    case kEventDeactivate:
      entry->isActivated = 0;
      break;
    case kEventSold:
    case kEventSoldAgain:
      entry->soldPenaltyTimer = kSoldPenalty;
      break;
    case kEventSoldShort: {
      entry->soldPenaltyTimer = std::max(entry->soldPenaltyTimer, kSoldPenaltyShort);
      break;
    }
    case kEventBlocked:
      result = static_cast<uint32_t>(requirements::requirementsExist(tag, kReqObstacle));
      if (result != 0) {
        entry->isBlocked = value;
      }
      break;
    case kEventPassedObstacle:
      result = static_cast<uint32_t>(requirements::requirementsExist(tag, kReqObstacle));
      if (result != 0) {
        entry->hasPassedObstacle = value;
      }
      break;
    default:
      break;
  }
  return result;
}
DETIP_NATIVE(sub_824EA650, generator2ActiveListSetEvent);

// generator2ActiveListStoreMemories(activeList, juice) (name proposed): a usable animal species keeps what the actor's
// requirements remember. A resident slot already holding the actor's memories (by its avatar's unique id) has them
// copied in afresh and is let go; else a free slot gets a new memory (a list of 36 byte units) when any of the memories
// is of an event requirement, and they are copied in.
void generator2ActiveListStoreMemories(generator2ActiveList_s* activeList, pinatajuice::pinatajuiceInst_s* juice) {
  const int32_t tag = juice->tag;
  if (support::supportPinataTagClassify(tag) != kClassAnimal) {
    return;
  }
  generator2ActivationData_s* entry = SpeciesEntry(activeList, tag);
  if (entry->isUsable == 0) {
    return;
  }
  const uint16_t uniqueId = avatar::avatarInstGetUniqueId(juice->avatar);
  const requirements::reqAnimal_Structure_s* requirement = JuiceRequirements(juice);
  generator2ActivationResidentData_s* free = nullptr;
  for (generator2ActivationResidentData_s& slot : entry->residentReqData) {
    if (slot.usedByUniqueId == uniqueId) {
      ds::dsList_s* list = slot.memory->memory;
      list->listSize = 0;
      list->top = list->base;
      requirements::requirementsMemoryCopyMemories(juice->memoryRequirements, slot.memory, requirement);
      slot.usedByUniqueId = 0;
      return;
    }
    if (!slot.memory && free == nullptr) {
      free = &slot;
    }
  }
  if (free == nullptr) {
    return;
  }
  const ds::dsList_s* memories = juice->memoryRequirements->memory;
  for (const uint8_t* memory = memories->base; memory < memories->top.get(); memory += memories->blockSize) {
    const auto* remembered = reinterpret_cast<const requirements::requirementsMemory_s*>(memory);
    if (requirements::requirementsGetIsEventRequirement(requirement, remembered->eventId, remembered->tag) == 0) {
      continue;
    }
    auto* block = static_cast<requirements::requirementsMemoryUnit_s*>(gl::glMemAlloc(sizeof(requirements::requirementsMemoryUnit_s)));
    block->memory = ds::dsListAllocX(sizeof(requirements::requirementsMemory_s), 1);
    free->memory = block;
    requirements::requirementsMemoryCopyMemories(juice->memoryRequirements, block, requirement);
    return;
  }
}
DETIP_NATIVE(sub_824EA9B8, generator2ActiveListStoreMemories);

// generator2ActiveList_meUpdateEntry(gardenMain, sceneId, activeList, data): one species' activation brought up to
// date. An inactive species not barred by the garden (and just for fun, one whose requirements say so) counts down its
// pre active wait, or starts one once its pre active requirement is met; else meeting its appearance requirement draws
// a wait and activates it when the scene's generator still has starting animal slots. An active pest whose appearance
// requirement fails is deactivated. An active species that has appeared tests its obstacle (outside just for fun) and
// its entry requirements; its residency start is whether a resident slot holds memories not yet claimed. Its time
// control ticks with the time of day, and a species its calendar holds off has its failed attempts cleared (tag 140 not
// once the stats player has stat 9190).
void generator2ActiveList_meUpdateEntry(garden::gardenMain_s* gardenMain, int32_t sceneId, generator2ActiveList_s* activeList, generator2ActivationData_s* data) {
  static_cast<void>(activeList);
  const std::optional<bool> comes = modding::worlds::VisitorComes(sceneId, data->tag);  // native only: who comes to a mod's world
  auto met = [&](uint32_t index) { return comes ? static_cast<uint32_t>(*comes) : static_cast<uint32_t>(requirements::requirementsMetFromTag(gardenMain, data->tag, index, nullptr, nullptr)); };
  bool update = data->isActivated == 0;
  if (update && gardenMain->bouncerBoard.board != nullptr && garden::gardenMainGetSpeciesBarred(gardenMain, data->tag) != 0) {
    update = false;
  }
  if (update && player::playerInstGetJustForFunFlag() != 0) {
    const int32_t tag = data->tag;
    if (support::supportPinataTagClassify(tag) == kClassAnimal) {
      requirements::requirementsManagerUnit_s* unit = requirements::requirementsManagerOpen(tag);
      if (unit == nullptr) {
        update = false;
      } else {
        const requirements::reqAnimal_Structure_s* justForFun = unit->justForFun5;
        --unit->refCount;
        update = justForFun != nullptr;
      }
    }
  }
  if (update) {
    const int32_t wait = data->preActiveWait;
    if (wait > 0) {
      data->preActiveWait = wait - 1;
      if (wait - 1 <= 0) {
        data->isActivated = 1;
      }
    } else if (data->hasAppeared == 0 && requirements::requirementsExist(data->tag, kReqPreActive) != 0) {
      if (player::playerInstGetJustForFunFlag() != 0 || met(kReqPreActive) != 0) {
        data->preActiveWait = DrawPreActiveWait();
      }
    } else if (met(kReqAppear) != 0) {
      data->preActiveWait = DrawPreActiveWait();
      // Natively a missing scene or generator activates nothing; the original reads guest address 18944 onwards.
      const app::appScene_s* scene = app::appSceneGetSceneById(sceneId);
      const generator2Generator_s* generator = scene != nullptr ? scene::scenePinataGetGenerator(app::appSceneGetPinata(scene)) : nullptr;
      if (generator != nullptr && generator->startingAnimalsSlots > 0) {
        data->isActivated = 1;
      }
    }
  }
  if (data->isActivated != 0 && support::supportPinataTagIsPest(data->tag) != 0 && met(kReqAppear) == 0) {
    data->isActivated = 0;
  }
  if (data->isActivated != 0) {
    const uint32_t appeared = data->hasAppeared;
    data->isBlocked = 0;
    if (appeared != 0) {
      if (player::playerInstGetJustForFunFlag() == 0 && data->hasPassedObstacle == 0 && requirements::requirementsExist(data->tag, kReqObstacle) != 0) {
        data->isBlocked = met(kReqObstacle) == 0 ? 1u : 0u;
      }
      if (data->isBlocked == 0) {
        data->reqsMetEnter = met(kReqEnter);
      }
    }
  }
  bool started = false;
  for (const generator2ActivationResidentData_s& slot : data->residentReqData) {
    if (slot.memory && slot.usedByUniqueId == 0) {
      started = true;
      break;
    }
    data->hasStartedResidencyReqs = 0;
  }
  if (started) {
    data->hasStartedResidencyReqs = 1;
  }
  support::supportPinataTimeCtrlTick(&data->timeCtrl, DayShare(gardenMain));
  if (data->timeCtrl.flags[kTimeCtrlFlagNoVisit] == 0) {
    return;
  }
  if (data->tag == kTagStatGated && support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatAnyTimeVisits, StatsPlayer()) != 0) {
    return;
  }
  data->numFailedAttemptsToday = 0;
}
DETIP_NATIVE(sub_824EAB58, generator2ActiveList_meUpdateEntry);

// generator2ActiveListRuntime_Serialise(stream, runtime): the species checked next and the time control update.
int32_t generator2ActiveListRuntime_Serialise(serialise::serialiseStream_s* stream, generator2ActiveListRuntime_s* runtime) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(generator2ActiveListRuntime_s));
  RWInt(stream, &runtime->checkIdx, "checkIdx");
  RWInt(stream, &runtime->timeCtrlUpdate, "timeCtrlUpdate");
  return 1;
}
DETIP_NATIVE(sub_824EB880, generator2ActiveListRuntime_Serialise);

// generator2ActivationResidentData_Serialise(stream, data): the requirements memory, a structure of its own that a read
// stream makes when it holds one, then the unique id of who uses it. The memory's begin is the read's or the write's
// own, which leaves the stream's success alone; a read replaces the memory pointer without freeing what it held.
int32_t generator2ActivationResidentData_Serialise(serialise::serialiseStream_s* stream, generator2ActivationResidentData_s* data) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(generator2ActivationResidentData_s));
  const uint32_t type = stream->streamType;
  if (type == kStreamRead || type == kStreamReadStub) {
    serialiseTreeNode_s* const node = serialiseStreamReadFindStructureNodeX(stream, kNodeResidentMemory, kNameResidentMemory, 1);
    if (node != nullptr) {
      auto* const memory = static_cast<requirements::requirementsMemoryUnit_s*>(gl::glMemAllocCleared(sizeof(requirements::requirementsMemoryUnit_s)));
      serialiseStreamReadBeginStructureX2(stream, node, memory, kNameResidentMemory, kNodeResidentMemory);
      data->memory = memory;
      requirements::requirementsMemoryUnit_Serialise(stream, memory);
      serialiseStreamRW_EndStructureX2(stream);
    }
  } else {
    requirements::requirementsMemoryUnit_s* const memory = data->memory;
    if (memory != nullptr) {
      serialiseStreamWriteBeginStructureX(stream, memory, kNameResidentMemory, kNodeResidentMemory, 1);
      requirements::requirementsMemoryUnit_Serialise(stream, memory);
      serialiseStreamRW_EndStructureX2(stream);
    }
  }
  RWShort(stream, &data->usedByUniqueId, "usedByUniqueId");
  return 1;
}
DETIP_NATIVE(sub_824EB070, generator2ActivationResidentData_Serialise);

// generator2ActivationData_Serialise(stream, data): the tag (its result not kept), the twelve flags, the three timers,
// the four counts and the two resident data in a serialising loop.
int32_t generator2ActivationData_Serialise(serialise::serialiseStream_s* stream, generator2ActivationData_s* data) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(generator2ActivationData_s));
  RWTagLeaveSuccess(stream, &data->tag, "tag");
  RWBool(stream, &data->isUsable, "isUsable");
  RWBool(stream, &data->preActiveWait, "preActiveWait");
  RWBool(stream, &data->isActivated, "isActivated");
  RWBool(stream, &data->isAppearancePending, "isAppearancePending");
  RWBool(stream, &data->hasAppeared, "hasAppeared");
  RWBool(stream, &data->isBlocked, "isBlocked");
  RWBool(stream, &data->hasPassedObstacle, "hasPassedObstacle");
  RWBool(stream, &data->hasVisited, "hasVisited");
  RWBool(stream, &data->hasBeenResident, "hasBeenResident");
  RWBool(stream, &data->hasStartedResidencyReqs, "hasStartedResidencyReqs");
  RWBool(stream, &data->reqsMetEnter, "reqsMetEnter");
  RWBool(stream, &data->visitQuick, "visitQuick");
  RWFloat(stream, &data->beenEatenTimer, "beenEatenTimer");
  RWFloat(stream, &data->diedPenaltyTimer, "diedPenaltyTimer");
  RWFloat(stream, &data->soldPenaltyTimer, "soldPenaltyTimer");
  RWInt(stream, &data->numResident, "numResident");
  RWInt(stream, &data->numNonResident, "numNonResident");
  RWInt(stream, &data->animalLevel, "animalLevel");
  RWInt(stream, &data->numFailedAttemptsToday, "numFailedAttemptsToday");
  stream->isSerialisingLoop = 1;
  for (generator2ActivationResidentData_s& resident : data->residentReqData) {
    RWStructure(stream, &resident, "residentReqData", kNodeResidentData, 1, generator2ActivationResidentData_Serialise);
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_824EB1C8, generator2ActivationData_Serialise);

namespace {

// The saved species records read each into the species its tag names (native only, docs/native_tags.md 3.5): the
// records follow the stream's current node; each one's tag is mapped through the load's dictionary, and a record whose
// species the registry lacks, or that names a species already read, is passed over.
void ReadSpeciesByTag(serialise::serialiseStream_s* stream, generator2ActiveList_s* activeList) {
  using namespace serialise;
  std::vector<bool> read(tags::SpeciesCount(), false);
  serialiseTreeNode_s* node = stream->currentNode;
  for (; node != nullptr; node = node->nextSibling) {
    if (node->type != static_cast<uint16_t>(kNodeActivationData)) {
      break;
    }
    uint32_t saved = 0;
    if (serialiseTreeNodeGetTag(node->firstChild, "tag", &saved, kNodeTag, 0) == nullptr) {
      serialiseTreeNodeGetInt(node->firstChild, "tag", &saved, 0);
    }
    int32_t tag = static_cast<int32_t>(saved);
    if (const tags::LoadDictionary* load = tags::CurrentLoad(); load != nullptr) {
      bool missing = false;
      tag = load->Map(tag, &missing);
    }
    const int32_t species = tags::SpeciesOf(tag);
    if (species < 0 || read[static_cast<size_t>(species)]) {
      continue;
    }
    read[static_cast<size_t>(species)] = true;
    generator2ActivationData_s* const data = &activeList->activeData[species];
    if (serialiseStreamReadBeginStructureX2(stream, node, data, "activeData", kNodeActivationData) != 0) {
      generator2ActivationData_Serialise(stream, data);
      serialiseStreamRW_EndStructureX2(stream);
    }
  }
  stream->currentNode = node;
}

}  // namespace

// generator2ActiveList_Serialise(stream, activeList): every species (166 in the base game) in a serialising loop, the
// runtime, the two times and the total of visitors. The original reads the species back by their place; natively each
// saved record goes to the species its tag names now (docs/native_tags.md 3.5), the same place for the base game, and a
// record of a species the registry lacks is left out.
int32_t generator2ActiveList_Serialise(serialise::serialiseStream_s* stream, generator2ActiveList_s* activeList) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(generator2ActiveList_s));
  stream->isSerialisingLoop = 1;
  if (stream->streamType == kStreamRead) {
    ReadSpeciesByTag(stream, activeList);
  } else {
    for (generator2ActivationData_s& data : ActiveSpecies(activeList)) {
      RWStructure(stream, &data, "activeData", kNodeActivationData, 1, generator2ActivationData_Serialise);
    }
  }
  stream->isSerialisingLoop = 0;
  RWStructure(stream, &activeList->runtime, "runtime", kNodeActiveListRuntime, 1, generator2ActiveListRuntime_Serialise);
  RWFloat(stream, &activeList->eatenBoostTime, "eatenBoostTime");
  RWFloat(stream, &activeList->diedPenaltyTime, "diedPenaltyTime");
  RWInt(stream, &activeList->totalNonVisitors, "totalNonVisitors");
  return 1;
}
DETIP_NATIVE(sub_824EB970, generator2ActiveList_Serialise);

}  // namespace detip::native::generator2
