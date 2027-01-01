// generator2_generator, native: the visitor generator: which species may come to the garden, which have come, visited
// or died, when the next visitor slot opens, a sighting's award (sent to the session's boxes and taken from them), and
// the generator's frame.

#include <bit>
#include <cstdint>

#include "game/asset/asset.h"
#include "game/budget/budget_dump.h"
#include "game/cheats/cheats.h"
#include "game/cursor/cursor_colours.h"
#include "game/debug/debug_action.h"
#include "game/debug/debug_cursor.h"
#include "game/debug/debug_nav.h"
#include "game/debug/debug_plant.h"
#include "game/debug/debug_prop.h"
#include "game/debug/debug_spawn.h"
#include "game/debug/debug_camera.h"
#include "game/debug/debug_compete.h"
#include "game/debug/debug_disintegrate.h"
#include "game/debug/debug_splash.h"
#include "game/debug/debug_romance.h"
#include "game/debug/debug_time.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/generator2/generator2.h"
#include "game/generator2/generator2_support.h"
#include "game/generator2/generator2_net.h"
#include "game/game/game.h"
#include "game/live/live.h"
#include "game/net/net_pack.h"
#include "game/support/support_core.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/requirements/requirements.h"
#include "game/serialise/serialise.h"
#include "ml/ml_fpu.h"
#include "platform/platform_input_script.h"
#include "core/native.h"

namespace detip::native::generator2 {

namespace {

namespace fpu = ml::fpu;
using constant::kOne;
using constant::kTwo;
using constant::kZero;

constexpr float kVisitDelay = 20.0f;   // 0x8215C718
constexpr float kDayStarts = 21600.0f;  // six in the morning, 0x82161D64
constexpr float kDayHoursFrom = 6.0f;   // 0x821319B0
constexpr float kDayHoursTo = 18.0f;    // 0x8212B3E0
constexpr float kMinutesToDays = std::bit_cast<float>(0x3A360B61u);  // 1 / 1440, 0x821617DC
constexpr float kWormSpread = 0.5f;     // 0x820CC70C
constexpr float kWormBase = 0.75f;      // 0x8212BF74

constexpr uint32_t kStatHasAppeared = 1;         // the auto player stat of a species' sighting
constexpr uint32_t kStatTutorialGarden = 9032;   // the player is in the tutorial's garden
constexpr uint32_t kRequirementsSighting = 25;   // a species with an award of its own sighting
constexpr uint32_t kEventSighting = 1;           // the player history's sighting event
constexpr uint32_t kGameEventSighting = 5;
constexpr uint32_t kEventAppeared = 0;           // generator2ActiveListSetEvent's appeared event
constexpr uint32_t kCreateListBlockSize = sizeof(generator2CreateListUnit_s);
// The pinata workspace's debug switches at 0x83DBE2C4 (nonzero stops the generators) and 0x83DBE2D8 (nonzero leaves
// only their create lists). The retail binary only reads them, so they stay 0.
uint32_t generatorsOff = 0;
uint32_t generatorsCreateOnly = 0;

constexpr int32_t kTagWorm = 135;                // the tutorial's worms
constexpr int32_t kTagTutorialNext = 54;         // the tutorial's next species
constexpr uint32_t kMsgResidentCheck = 529;      // objMsg_s id, 4 bytes: the id alone

// The sighting's game event (event 5, alert flags 1, the avatar its first field).
void SendSightingEvent(avatar::avatarInst_s* avatar) {
  support::supportPinataGameEvent_s event{};
  event.fields[0].pointer = avatar;
  event.alert[3] = 1;
  event.alert[1] = 1;
  event.type = kGameEventSighting;
  event.alert[2] = 1;
  event.alert[4] = 0;
  event.alert[5] = 0;
  event.alert[6] = 0;
  event.alert[7] = 0;
  event.alert[0] = 1;
  support::supportPinataMsg_Send_GameEvent(&event);
}

// The time a scene's clock moved this frame: none while it is paused, else its scale of the frame's step.
float SceneStep(const scene::sceneTime_s* time) {
  if (scene::sceneTimeGetPause(time) > kZero) {
    return kZero;
  }
  return scene::sceneTimeGetScale(time) * app::appGetDeltaTick();
}

// The number of pinatas of `tag` in the generator's scene.
int32_t CountWithTag(const generator2Generator_s* generator, int32_t tag) {
  return scene::scenePinataCountGetNumWithTag(generator->sceneId, tag, &kCountFilter, 0u, 0u, 1u);
}

// The tutorial's garden: nothing while its script says nothing happens; else the species are ticked, the preferred
// slot generates when the slot timer runs out (then every 2), worms keep coming once they appeared (one more while
// there are fewer than two, every 0.75 to 1.25 of the worm slot time), species 54 comes back when none is left, and
// each time the resident check timer runs out (then every 20) every animal is asked for its resident check (529).
// Returns whether the create list ticks after it. The scene of the generator's id is taken to exist (the original reads
// its clock at guest address 3104 without one); natively a missing one has no pinatas to ask.
bool TickTutorial(garden::gardenMain_s* gardenMain, generator2Generator_s* generator) {
  scene::sceneTime_s* time = app::appSceneGetTime(app::appSceneGetSceneById(generator->sceneId));
  if (support::supportPinataScriptGetNothingHappens() != 0) {
    return false;
  }
  generator2ActiveListTick(gardenMain, generator->sceneId, generator->activeList, 1);
  generator2GeneratorRuntime_s& runtime = generator->runtime;
  const float slotTimer = runtime.tutorialTimeToNextSlot;
  if (!(slotTimer > kZero)) {
    generator2SlotPreferredGenerate(gardenMain, generator, generator->slotMan, generator->activeList, 1u);
    runtime.tutorialTimeToNextSlot = kTwo;
  } else {
    runtime.tutorialTimeToNextSlot = slotTimer - SceneStep(time);
    if (generator2GeneratorGetSpeciesHasAppeared(generator, kTagWorm) != 0) {
      const int32_t worms = CountWithTag(generator, kTagWorm);
      const float wormTimer = runtime.tutorialTimeToNextWorm;
      if (wormTimer > kZero) {
        runtime.tutorialTimeToNextWorm = wormTimer - SceneStep(time);
      } else {
        if (worms < 2) {
          generator2CreateListAdd(generator, gardenMain, kTagWorm, 0u);
        }
        const float unit = RandomUnit();
        runtime.tutorialTimeToNextWorm = fpu::MulAdd(unit, kWormSpread, kWormBase) * generator->tutorialWormSlotTime;
      }
    }
  }
  if (generator2GeneratorGetSpeciesHasAppeared(generator, kTagTutorialNext) != 0 && CountWithTag(generator, kTagTutorialNext) == 0) {
    generator2CreateListAdd(generator, gardenMain, kTagTutorialNext, 0u);
  }
  if (scene::sceneTimerCountDown(time, &runtime.tutorialTimeToResidentCheck) == 0) {
    return true;
  }
  runtime.tutorialTimeToResidentCheck = kVisitDelay;
  const app::appScene_s* scene = app::appSceneGetSceneById(generator->sceneId);
  avatar::avatarInst_s* first = scene != nullptr ? app::appSceneGetFirstPinata(scene) : nullptr;
  for (avatar::avatarInst_s* avatar = first; avatar != nullptr; avatar = avatar::avatarInstGetNextPinata(avatar)) {
    if (support::supportPinataTagClassify(avatar::avatarInstGetTag(avatar)) != kClassAnimal) {
      continue;
    }
    obj::objMsg_s msg{};
    obj::objMsgInit(&msg, kMsgResidentCheck);
    obj::objInstSendMsg(AsObjInst(avatar), &msg);
  }
  return true;
}

}  // namespace

// generator2GeneratorSetPendingAppearance(generator, tag): the species' appearance marked pending, unless the stats
// player's auto stats already have its sighting.
void generator2GeneratorSetPendingAppearance(generator2Generator_s* generator, int32_t tag) {
  if (support::supportPinataMsg_Send_QueryAutoPlayerStat(kStatHasAppeared, tag, StatsPlayer()) != 0) {
    return;
  }
  generator2ActivationData_s* entry = Species(generator->activeList, tag);
  if (entry != nullptr) {
    entry->isAppearancePending = 1;
  }
}
DETIP_NATIVE(sub_824ECA50, generator2GeneratorSetPendingAppearance);

// generator2GeneratorGetSpeciesHasAppeared(generator, tag): whether the species has appeared, 0 for one not in play.
uint32_t generator2GeneratorGetSpeciesHasAppeared(const generator2Generator_s* generator, int32_t tag) {
  const generator2ActivationData_s* entry = Species(generator->activeList, tag);
  return entry != nullptr ? entry->hasAppeared : 0u;
}
DETIP_NATIVE(sub_824ECD30, generator2GeneratorGetSpeciesHasAppeared);

// generator2GeneratorSetAnimalHasVisited(generator, avatar): the avatar's species has visited and its death penalty is
// over; either way the resident check waits 20 seconds.
void generator2GeneratorSetAnimalHasVisited(generator2Generator_s* generator, const avatar::avatarInst_s* avatar) {
  generator2ActivationData_s* entry = Species(generator->activeList, avatar::avatarInstGetTag(avatar));
  if (entry != nullptr) {
    entry->hasVisited = 1;
    entry->diedPenaltyTimer = kZero;
  }
  generator->runtime.tutorialTimeToResidentCheck = kVisitDelay;
}
DETIP_NATIVE(sub_824ECDA0, generator2GeneratorSetAnimalHasVisited);

// generator2GeneratorGetSpeciesHasVisited(generator, tag): whether the species has visited, 0 without a generator or
// for a species not in play.
uint32_t generator2GeneratorGetSpeciesHasVisited(const generator2Generator_s* generator, int32_t tag) {
  if (generator == nullptr) {
    return 0;
  }
  const generator2ActivationData_s* entry = Species(generator->activeList, tag);
  return entry != nullptr ? entry->hasVisited : 0u;
}
DETIP_NATIVE(sub_824ECE40, generator2GeneratorGetSpeciesHasVisited);

// generator2GeneratorSetSpeciesCanDoQuickVisit(generator, tag, canDo): whether the species may visit quickly.
void generator2GeneratorSetSpeciesCanDoQuickVisit(generator2Generator_s* generator, int32_t tag, uint32_t canDo) {
  generator2ActivationData_s* entry = Species(generator->activeList, tag);
  if (entry != nullptr) {
    entry->visitQuick = canDo;
  }
}
DETIP_NATIVE(sub_824ECEB8, generator2GeneratorSetSpeciesCanDoQuickVisit);

// generator2GeneratorSetSpeciesHasDied(generator, tag): the species' death penalty starts at the active list's.
void generator2GeneratorSetSpeciesHasDied(generator2Generator_s* generator, int32_t tag) {
  const generator2ActiveList_s* activeList = generator->activeList;
  generator2ActivationData_s* entry = Species(activeList, tag);
  if (entry != nullptr) {
    entry->diedPenaltyTimer = activeList->diedPenaltyTime;
  }
}
DETIP_NATIVE(sub_824ECF18, generator2GeneratorSetSpeciesHasDied);

// generator2GeneratorAreVisitRequirementsMet(generator, tag): whether the species meets its requirements to come in.
uint32_t generator2GeneratorAreVisitRequirementsMet(const generator2Generator_s* generator, int32_t tag) {
  const generator2ActivationData_s* entry = Species(generator->activeList, tag);
  return entry != nullptr ? entry->reqsMetEnter : 0u;
}
DETIP_NATIVE(sub_824ECF78, generator2GeneratorAreVisitRequirementsMet);

// generator2GeneratorAddSpeciesNonResident(generator, tag) (name proposed): one more of the species in the garden not
// living there.
void generator2GeneratorAddSpeciesNonResident(generator2Generator_s* generator, int32_t tag) {
  generator2ActivationData_s* entry = Species(generator->activeList, tag);
  if (entry != nullptr) {
    ++entry->numNonResident;
  }
}
DETIP_NATIVE(sub_824ECFE8, generator2GeneratorAddSpeciesNonResident);

// generator2GeneratorGetSpeciesNumAnimals(generator, tag, unused, numNonResident) (name proposed): how many of the
// species are in the garden, those not living there into numNonResident when given. Natively a species not in play
// has none; the original reads its counts at guest address 64 and 68.
int32_t generator2GeneratorGetSpeciesNumAnimals(const generator2Generator_s* generator, int32_t tag, uint32_t unused, int32_t* numNonResident) {
  static_cast<void>(unused);
  const generator2ActivationData_s* entry = nullptr;
  if (support::supportPinataTagClassify(tag) == kClassAnimal) {
    const generator2ActivationData_s* candidate = SpeciesEntry(generator->activeList, tag);
    if (candidate->isUsable != 0) {
      entry = candidate;
    }
  }
  const int32_t nonResident = entry != nullptr ? entry->numNonResident : 0;
  const int32_t resident = entry != nullptr ? entry->numResident : 0;
  if (numNonResident != nullptr) {
    *numNonResident = nonResident;
  }
  return nonResident + resident;
}
DETIP_NATIVE(sub_824ED048, generator2GeneratorGetSpeciesNumAnimals);

// generator2Generator_meGenerateNextSlotTime(generator): the time to the next visitor slot. While starting animal
// slots are left one is used and the next slot opens at once; otherwise it is the slot time of the scene's animals (see
// NextSlotSeconds). Either way one more slot is used today.
void generator2Generator_meGenerateNextSlotTime(generator2Generator_s* generator) {
  const int32_t skip = generator->startingAnimalsSlots;
  if (skip > 0) {
    generator->startingAnimalsSlots = skip - 1;
    generator->runtime.timeToNextSlot = kZero;
  } else {
    const int32_t animals = CountVisitors(generator->sceneId);
    const float unit = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr()) - kOne;
    generator->runtime.timeToNextSlot = NextSlotSeconds(animals, generator->fullNumAnimals, generator->emptyMeanSlotTime, generator->fullMeanSlotTime, generator->timeRandomFactor, unit);
  }
  ++generator->runtime.slotsUsedToday;
}
DETIP_NATIVE(sub_824ED1F0, generator2Generator_meGenerateNextSlotTime);

// meTickSlotGeneration(gardenMain, generator): the visitor slots ticked. When the day starts (the time of day passes
// six in the morning) a new slot time is drawn if today's slots ran out, and none are used. While slots are left the
// time to the next one runs down by the step (slower at night, outside 6 to 18 hours); when it runs out the next is
// drawn and a slot starts (one that brings nobody gives its slot back), and the peek may create an animal.
void meTickSlotGeneration(garden::gardenMain_s* gardenMain, generator2Generator_s* generator) {
  const pinata::pinataClockState_s* time = garden::gardenMainGetClockState(gardenMain);
  const float now = pinata::pinataClockStateGetSecondsOfDay(time);
  const float before = pinata::pinataClockStateGetSecondsOfDayBefore(time);
  float step = pinata::pinataClockStateGetSecondsDelta(time);
  generator2GeneratorRuntime_s& runtime = generator->runtime;
  if (now != before) {
    bool dayStarted = false;
    if (now > before) {
      dayStarted = !(before > kDayStarts) && now > kDayStarts;
    } else {
      dayStarted = !(before > kDayStarts) || now > kDayStarts;
    }
    if (dayStarted) {
      if (runtime.slotsUsedToday > generator->maxSlotsPerDay) {
        generator2Generator_meGenerateNextSlotTime(generator);
      }
      runtime.slotsUsedToday = 0;
    }
  }
  if (support::supportPinataTimeIsBetweenHours(time, kDayHoursFrom, kDayHoursTo) == 0) {
    step = step / generator->nightSlotTimeScale;
  }
  if (runtime.slotsUsedToday > generator->maxSlotsPerDay) {
    return;
  }
  const float left = runtime.timeToNextSlot - step;
  runtime.timeToNextSlot = left;
  if (left > kZero) {
    return;
  }
  generator2Generator_meGenerateNextSlotTime(generator);
  if (generator2SlotStartSlot(gardenMain, generator, generator->slotMan, generator->activeList) == 0) {
    --runtime.slotsUsedToday;
  }
  const generator2Peek_s* peek = generator->peekMan;
  if (peek != nullptr) {
    generator2PeekTickCreateAnimal(gardenMain, generator, peek, generator->activeList);
  }
}
DETIP_NATIVE(sub_824ED0C0, meTickSlotGeneration);

// meGenerator2GeneratorCheckSightingAwardCheck(avatar, tag, force): a sighting of the species checked for its award.
// A client leaves a species with a sighting requirement to the host unless forced. An animal species is looked up in
// the auto player stats and the sighting counted and sent; then, when it is new to the stats and the player's history
// (or forced), the sighting's game event and the species' journal entry follow.
void meGenerator2GeneratorCheckSightingAwardCheck(avatar::avatarInst_s* avatar, int32_t tag, int32_t force) {
  player::playerInst_s* player = StatsPlayer();
  const int32_t exists = requirements::requirementsExist(tag, kRequirementsSighting);
  if (live::liveSessionInstIsClient(0u) != 0 && exists != 0 && force == 0) {
    return;
  }
  uint32_t hadIt = 1;
  if (support::supportPinataTagClassify(tag) == kClassAnimal) {
    hadIt = support::supportPinataMsg_Send_QueryAutoPlayerStat(kStatHasAppeared, tag, StatsPlayer());
    meGenerator2GeneratorCheckSightingAwardSet(avatar, tag, hadIt, exists);
  }
  if (player == nullptr || (hadIt != 0 && force == 0)) {
    return;
  }
  if (player::playerHistoryGetEventCount(player::playerInstGetHistory(player), kEventSighting, tag) != 0 && force == 0) {
    return;
  }
  if (avatar != nullptr) {
    SendSightingEvent(avatar);
  }
  support::supportPinataMsg_Send_JournalEntryUnlock(tag);
}
DETIP_NATIVE(sub_824EDB78, meGenerator2GeneratorCheckSightingAwardCheck);

// generator2GeneratorSetAnimalAppearedSuccessfully(avatar, appeared): an avatar of a pending species appeared. The
// first time, its sighting is credited as the award check does (unless a client leaves it to the host), and the
// species' appeared event goes to the active list. An avatar that did not appear clears the pending flag.
void generator2GeneratorSetAnimalAppearedSuccessfully(avatar::avatarInst_s* avatar, int32_t appeared) {
  const int32_t tag = avatar::avatarInstGetTag(avatar);
  generator2Generator_s* generator = scene::scenePinataGetGenerator(app::appSceneGetPinata(avatar::avatarInstGetScene(avatar)));
  generator2ActiveList_s* activeList = generator->activeList;
  generator2ActivationData_s* entry = Species(activeList, tag);
  if (appeared == 0) {
    if (entry != nullptr) {
      entry->isAppearancePending = 0;
    }
    return;
  }
  if (entry != nullptr && entry->hasAppeared == 0 && entry->isAppearancePending != 0) {
    player::playerInst_s* player = StatsPlayer();
    const int32_t exists = requirements::requirementsExist(tag, kRequirementsSighting);
    if (live::liveSessionInstIsClient(0u) == 0 || exists == 0) {
      uint32_t hadIt = 1;
      if (support::supportPinataTagClassify(tag) == kClassAnimal) {
        hadIt = support::supportPinataMsg_Send_QueryAutoPlayerStat(kStatHasAppeared, tag, StatsPlayer());
        meGenerator2GeneratorCheckSightingAwardSet(avatar, tag, hadIt, exists);
      }
      if (player != nullptr && hadIt == 0 && player::playerHistoryGetEventCount(player::playerInstGetHistory(player), kEventSighting, tag) == 0) {
        SendSightingEvent(avatar);
        support::supportPinataMsg_Send_JournalEntryUnlock(tag);
      }
    }
  }
  generator2ActiveListSetEvent(generator->activeList, tag, kEventAppeared, generator->sceneId, 1u);
}
DETIP_NATIVE(sub_824ECB08, generator2GeneratorSetAnimalAppearedSuccessfully);

// generator2GeneratorCreate(sceneId, settings, slotSettings, peekSettings, historySettings, visitSettings): a new
// generator for the scene: its active list (the two times in minutes), slot, peek and history (none for the tutorial's
// scenes), visit (its minimum awake time from minutes to days) and create list, its slot counts and times from the
// settings, and its first slot time.
generator2Generator_s* generator2GeneratorCreate(int32_t sceneId, const generator2GeneratorSettings_s* settings, const generator2SlotSettings_s* slotSettings, const generator2Peek_s* peekSettings, const generator2HistorySettings_s* historySettings, const generator2VisitSettings_s* visitSettings) {
  auto* generator = static_cast<generator2Generator_s*>(gl::glMemAlloc(sizeof(generator2Generator_s)));
  generator->sceneId = sceneId;
  const float diedPenalty = static_cast<float>(static_cast<double>(settings->diedPenaltyMinutes));
  const float eatenBoost = static_cast<float>(static_cast<double>(settings->eatenBoostMinutes));
  generator->activeList = generator2ActiveListCreate(eatenBoost, diedPenalty);
  generator->slotMan = generator2SlotCreate(slotSettings);
  if (IsTrapAreaScene(generator->sceneId)) {
    generator->peekMan = nullptr;
    generator->historyMan = nullptr;
  } else {
    auto* peek = static_cast<generator2Peek_s*>(gl::glMemAlloc(sizeof(generator2Peek_s)));
    *peek = *peekSettings;
    generator->peekMan = peek;
    generator->historyMan = generator2PeekCreate(historySettings);
  }
  const int32_t visitScene = generator->sceneId;
  auto* visit = static_cast<generator2Visit_s*>(gl::glMemAlloc(sizeof(generator2Visit_s)));
  visit->emptyMeanSlotTime = visitSettings->emptyMeanSlotTime;
  visit->fullMeanSlotTime = visitSettings->fullMeanSlotTime;
  visit->fullNumAnimals = visitSettings->fullNumAnimals;
  visit->timeRandomFactor = visitSettings->timeRandomFactor;
  visit->nightSlotTimeScale = visitSettings->nightSlotTimeScale;
  visit->runtime.currVisitSlot = 0;
  visit->minAwakeTimeLeft = static_cast<float>(static_cast<double>(visitSettings->minAwakeMinutes)) * kMinutesToDays;
  generator2VisitCreate(visit, visitScene);
  generator->visitMan = visit;
  generator->createList = ds::dsListAllocX(kCreateListBlockSize, 1);
  const bool trapArea = IsTrapAreaScene(generator->sceneId);
  generator->startingAnimalsSlots = trapArea ? settings->startingAnimals : 0;
  generator->startingAnimalsCreate = trapArea ? settings->startingAnimals : 0;
  generator->maximumStartingAnimals = trapArea ? settings->startingAnimals : 0;
  generator->animalsWaitingForBundle = 0;
  generator->maxSlotsPerDay = settings->maxSlotsPerDay;
  generator->emptyMeanSlotTime = settings->emptyMeanSlotTime;
  generator->fullMeanSlotTime = settings->fullMeanSlotTime;
  generator->fullNumAnimals = settings->fullNumAnimals;
  generator->timeRandomFactor = settings->timeRandomFactor;
  generator->nightSlotTimeScale = settings->nightSlotTimeScale;
  const float time = settings->tutorialWormSlotTime;
  generator->tutorialWormSlotTime = time;
  generator->runtime.slotsUsedToday = 0;
  generator->runtime.tutorialTimeToNextWorm = time;
  generator->runtime.tickRequirementsThisFrame = -1;
  generator->runtime.tutorialTimeToNextSlot = kTwo;
  generator->runtime.tutorialTimeToResidentCheck = kVisitDelay;
  generator2Generator_meGenerateNextSlotTime(generator);
  return generator;
}
DETIP_NATIVE(sub_824EC258, generator2GeneratorCreate);

// generator2GeneratorDelete(generatorPtr): the generator and all it holds freed: each species' resident requirement
// memories and calendar asset, the active list, slot, peek, history (destructed first), visit, and the create list
// with each block's bundles; the pointer cleared.
void generator2GeneratorDelete(Ptr<generator2Generator_s>* generatorPtr) {
  generator2Generator_s* generator = *generatorPtr;
  if (generator == nullptr) {
    return;
  }
  if (generator->activeList) {
    for (generator2ActivationData_s& entry : ActiveSpecies(generator->activeList)) {
      for (generator2ActivationResidentData_s& resident : entry.residentReqData) {
        requirements::requirementsMemoryUnit_s* memory = resident.memory;
        if (memory != nullptr) {
          gl::glMemFree(memory->memory);
          gl::glMemFree(memory);
          resident.memory = nullptr;
        }
      }
      if (entry.timeCtrl.events) {
        asset::assetManCloseData(entry.timeCtrl.events);
      }
    }
    gl::glMemFree(generator->activeList->activeData);  // native only: the entries are an allocation of their own
    gl::glMemFree(generator->activeList);
    generator->activeList = nullptr;
  }
  if (generator->slotMan) {
    gl::glMemFree(generator->slotMan);
    generator->slotMan = nullptr;
  }
  if (generator->peekMan) {
    gl::glMemFree(generator->peekMan);
    generator->peekMan = nullptr;
  }
  if (generator->historyMan) {
    ds::dsList2Destruct(&generator->historyMan->animalInfoList);
    gl::glMemFree(generator->historyMan);
    generator->historyMan = nullptr;
  }
  if (generator->visitMan) {
    gl::glMemFree(generator->visitMan);
    generator->visitMan = nullptr;
  }
  ds::dsListIterateAll(generator->createList, [](void* block, void*) { meFreeBlock(static_cast<generator2CreateListUnit_s*>(block)); }, nullptr);
  gl::glMemFree(generator->createList);
  generator->createList = nullptr;
  gl::glMemFree(generator);
  *generatorPtr = nullptr;
}
DETIP_NATIVE(sub_824EC4B0, generator2GeneratorDelete);

// Native only: the test options' garden frame (game/debug, budget_dump.h), each doing nothing unless its option was
// given. The generator's frame runs it first; a client in the host's garden has no generator, so the garden's scene
// control runs it there instead (generator null: --spawn-pinata asks no generator there).
void generator2GeneratorTickTestOptions(garden::gardenMain_s* gardenMain, generator2Generator_s* generator) {
  platform::input::InputScriptNote(platform::input::RouteSign::kState, "garden");  // a test route's "wait garden"
  debug::debugSpawnTick(gardenMain, generator);  // --spawn-pinata
  debug::debugCursorTick(gardenMain);  // --cursor-to
  debug::debugPlantTick(gardenMain);  // --plant-seed
  debug::debugPropTick(gardenMain);  // --place-prop
  debug::debugTimeTick(gardenMain);  // --garden-time
  debug::debugRomanceTick(gardenMain);  // --romance
  debug::debugDisintegrateTick(gardenMain);  // --disintegrate
  debug::debugCameraToolTick(gardenMain);  // --camera-tool
  debug::debugActionTick(gardenMain);  // --tool, --cursor-at, --action and --census
  debug::debugCompeteTick(gardenMain);  // --compete
  debug::debugSplashTick(gardenMain);  // --water-splash
  budget::budgetDumpTick();  // --budget-dump
  debug::debugNavTick(gardenMain);  // the navigation debug view
}

// generator2GeneratorTick(gardenMain, generator): the visitor generator's frame, unless generators are off or this
// client is in the host's garden. Outside the tutorial's garden the species are ticked (all of them every other frame),
// the slots generate, and the visit timer runs down (slower at night) to draw the next visit; the tutorial's garden runs
// its own steps (TickTutorial). Then the create list ticks.
void generator2GeneratorTick(garden::gardenMain_s* gardenMain, generator2Generator_s* generator) {
  generator2GeneratorTickTestOptions(gardenMain, generator);  // native only
  cheats::cheatsGardenTick(gardenMain);  // native only: the cheats (docs/native_cheats.md)
  cursor::cursorColoursGardenTick(gardenMain);  // native only: the player's cursor colours
  if (generatorsOff != 0) {
    return;
  }
  if (live::liveSessionInstIsClient(0u) != 0 && garden::gardenMainGetGarden() == gardenMain) {
    return;
  }
  if (generatorsCreateOnly == 0) {
    if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatTutorialGarden, StatsPlayer()) != 0) {
      if (!TickTutorial(gardenMain, generator)) {
        return;
      }
    } else {
      int32_t reqs = generator->runtime.tickRequirementsThisFrame;
      if (reqs != -1) {
        reqs = reqs != 0 ? 1 : 0;
      }
      generator2ActiveListTick(gardenMain, generator->sceneId, generator->activeList, reqs);
      generator->runtime.tickRequirementsThisFrame = generator->runtime.tickRequirementsThisFrame == 0 ? 1 : 0;
      meTickSlotGeneration(gardenMain, generator);
      generator2Visit_s* visit = generator->visitMan;
      if (visit != nullptr) {
        const pinata::pinataClockState_s* time = garden::gardenMainGetClockState(gardenMain);
        const int32_t sceneId = generator->sceneId;
        float step = pinata::pinataClockStateGetSecondsDelta(time);
        if (support::supportPinataTimeIsBetweenHours(time, kDayHoursFrom, kDayHoursTo) == 0) {
          step = step / visit->nightSlotTimeScale;
        }
        const float left = visit->runtime.timeToNextSlot - step;
        visit->runtime.timeToNextSlot = left;
        if (!(left > kZero)) {
          ++visit->runtime.currVisitSlot;
          generator2VisitCreate(visit, sceneId);
        }
      }
    }
  }
  generator2CreateListTick(generator, gardenMain);
}
DETIP_NATIVE(sub_824EC648, generator2GeneratorTick);

// generator2GeneratorRuntime_Serialise(stream, runtime): the slots used today, the time to the next slot, whether the
// requirements tick this frame and the tutorial's three times.
int32_t generator2GeneratorRuntime_Serialise(serialise::serialiseStream_s* stream, generator2GeneratorRuntime_s* runtime) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(generator2GeneratorRuntime_s));
  RWInt(stream, &runtime->slotsUsedToday, "slotsUsedToday");
  RWFloat(stream, &runtime->timeToNextSlot, "timeToNextSlot");
  RWInt(stream, &runtime->tickRequirementsThisFrame, "tickRequirementsThisFrame");
  RWFloat(stream, &runtime->tutorialTimeToNextWorm, "tutorialTimeToNextWorm");
  RWFloat(stream, &runtime->tutorialTimeToNextSlot, "tutorialTimeToNextSlot");
  RWFloat(stream, &runtime->tutorialTimeToResidentCheck, "tutorialTimeToResidentCheck");
  return 1;
}
DETIP_NATIVE(sub_824ED390, generator2GeneratorRuntime_Serialise);

namespace {

// A manager the generator points to, as a registered structure: serialised when its begin succeeds (the end's result
// not kept), the pointer cleared on a read whose begin fails.
template <typename T>
void SerialiseManager(serialise::serialiseStream_s* stream, Ptr<T>* manager, const char* name, uint32_t nodeType, int32_t (*serialise)(serialise::serialiseStream_s*, T*)) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, manager->get(), name, nodeType, 1) != 0) {
    serialise(stream, *manager);
    serialise::serialiseStreamRW_EndStructureX2(stream);
  } else if (stream->streamType == serialise::kStreamRead) {
    *manager = nullptr;
  }
}

}  // namespace

// generator2Generator_Serialise(stream, generator): the scene id (its result not kept), the five managers by pointer,
// the eight counts, the three times and the runtime.
int32_t generator2Generator_Serialise(serialise::serialiseStream_s* stream, generator2Generator_s* generator) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(generator2Generator_s));
  RWIntLeaveSuccess(stream, &generator->sceneId, "sceneId");
  SerialiseManager(stream, &generator->activeList, "activeList", kNodeActiveList, generator2ActiveList_Serialise);
  SerialiseManager(stream, &generator->slotMan, "slotMan", kNodeSlot, generator2Slot_Serialise);
  SerialiseManager(stream, &generator->peekMan, "peekMan", kNodePeek, generator2Peek_Serialise);
  SerialiseManager(stream, &generator->visitMan, "visitMan", kNodeVisit, generator2Visit_Serialise);
  SerialiseManager(stream, &generator->historyMan, "historyMan", kNodeHistoryMan, generator2History_Serialise);
  RWInt(stream, &generator->startingAnimalsSlots, "startingAnimalsSlots");
  RWInt(stream, &generator->startingAnimalsCreate, "startingAnimalsCreate");
  RWInt(stream, &generator->maximumStartingAnimals, "maximumStartingAnimals");
  RWInt(stream, &generator->animalsWaitingForBundle, "animalsWaitingForBundle");
  RWInt(stream, &generator->maxSlotsPerDay, "maxSlotsPerDay");
  RWInt(stream, &generator->emptyMeanSlotTime, "emptyMeanSlotTime");
  RWInt(stream, &generator->fullMeanSlotTime, "fullMeanSlotTime");
  RWInt(stream, &generator->fullNumAnimals, "fullNumAnimals");
  RWFloat(stream, &generator->timeRandomFactor, "timeRandomFactor");
  RWFloat(stream, &generator->nightSlotTimeScale, "nightSlotTimeScale");
  RWFloat(stream, &generator->tutorialWormSlotTime, "tutorialWormSlotTime");
  RWStructure(stream, &generator->runtime, "runtime", kNodeGeneratorRuntime, 1, generator2GeneratorRuntime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_824ED5B0, generator2Generator_Serialise);

// The visitor generator's structure types installed in the serialise node type table, as the guest's constant table
// has them (native only). Run once before a save is loaded.
void generator2SerialiseInstall() {
  using serialise::serialiseTreeNodeTypeSetSerialiseFunction;
  serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kNodeActivationData), serialise::SerialiseFuncOf<generator2ActivationData_s, generator2ActivationData_Serialise>);
  serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kNodeResidentData), serialise::SerialiseFuncOf<generator2ActivationResidentData_s, generator2ActivationResidentData_Serialise>);
  serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kNodeActiveList), serialise::SerialiseFuncOf<generator2ActiveList_s, generator2ActiveList_Serialise>);
  serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kNodeActiveListRuntime), serialise::SerialiseFuncOf<generator2ActiveListRuntime_s, generator2ActiveListRuntime_Serialise>);
  serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kNodeGenerator), serialise::SerialiseFuncOf<generator2Generator_s, generator2Generator_Serialise>);
  serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kNodeGeneratorRuntime), serialise::SerialiseFuncOf<generator2GeneratorRuntime_s, generator2GeneratorRuntime_Serialise>);
  serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kNodeHistoryMan), serialise::SerialiseFuncOf<generator2History_s, generator2History_Serialise>);
  serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kNodePeekAnimalInfo), serialise::SerialiseFuncOf<generator2PeekAnimalInfo_s, generator2PeekAnimalInfo_Serialise>);
  serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kNodePeek), serialise::SerialiseFuncOf<generator2Peek_s, generator2Peek_Serialise>);
  serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kNodeSlot), serialise::SerialiseFuncOf<generator2Slot_s, generator2Slot_Serialise>);
  serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kNodeSlotLevelChances), serialise::SerialiseFuncOf<generator2SlotPlayerLevelChances_s, generator2SlotPlayerLevelChances_Serialise>);
  serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kNodeVisit), serialise::SerialiseFuncOf<generator2Visit_s, generator2Visit_Serialise>);
  serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kNodeVisitRuntime), serialise::SerialiseFuncOf<generator2VisitRuntime_s, generator2VisitRuntime_Serialise>);
}

namespace {

constexpr uint32_t kMsgRemoteSighting = 398;
constexpr uint32_t kHandledNoOwner = 0x00140A05;  // what the handler answers when the avatar is not known here
constexpr uint32_t kPackSightingTag = 0x110;      // the pinata packs' tag pack (0x83DBE370 + 272)
constexpr uint32_t kSightingStat = 1;
constexpr uint32_t kSessionChannel = 6;

}  // namespace

// meGenerator2GeneratorCheckSightingAwardSet(avatar, tag, hadIt, exists): the sighting counted in the player's stats
// (unless this box is a session's client and the tag has requirements); then, unless this box is a client of a running
// session or the avatar is in a sub garden, the sighting sent to the session (message 398): the avatar's id, its tag
// and whether it is new (not had before and with requirements).
void meGenerator2GeneratorCheckSightingAwardSet(avatar::avatarInst_s* avatar, int32_t tag, uint32_t hadIt, int32_t exists) {
  if (exists == 0 || live::liveSessionInstIsClient(0u) == 0) {
    support::supportPinataMsg_Send_IncDecAutoPlayerStat(kSightingStat, tag, 1);
  }
  // liveSessionInstIsHosting(0), inlined: no session, one in no mode, or one this box hosts.
  if (live::liveSessionInstIsHosting(0u) == 0) {
    return;
  }
  if (support::supportSceneIsThisASubGardenScene(avatar->scene) != 0) {
    return;
  }
  // The original takes the data buffer with the 0 the sub garden test leaves in r3 (not cleared).
  auto* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  uint32_t bits = net::netPackCommonAvatarTo(buffer, &avatar->objectInstance._id.complete, 0, 1);
  bits = net::netPackPinataCompressSupportPinataTagTo(buffer, static_cast<uint32_t>(avatar->_pinata.tag), bits) + bits;
  const uint32_t isNew = hadIt == 0 && exists != 0 ? 1u : 0u;
  bits = net::netPackPinataCompressBoolTo(buffer, isNew, bits) + bits;
  live::liveSessionSendMessage(0, 2, 0xFFFFFFFFu, 1, kMsgRemoteSighting, kSessionChannel, nullptr, buffer, bits);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824EDCE8, meGenerator2GeneratorCheckSightingAwardSet);

// generator2GeneratorHandleRemoteSighting(msg, size): a sighting from another box: the avatar's id, its tag and
// whether it was new; the award checked here for the avatar when it is known (0), else 0x00140A05.
uint32_t generator2GeneratorHandleRemoteSighting(live::liveMsg_s* msg, uint32_t size) {
  auto* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  live::liveMsgsInstUnpackUsingStaticBufferForEx(reinterpret_cast<const uint8_t*>(msg), nullptr, buffer, nullptr, size);
  obj::gameIdComplete_s id{};
  uint32_t tag = 0;
  uint32_t isNew = 0;
  const uint32_t bits = net::netPackCommonAvatarFrom(buffer, &id, 0, 1);
  const net::netPackInst_s* tagPack = net::netPackPinataGetPack(kPackSightingTag);
  net::netPackInstCompressFrom(tagPack, buffer, &tag, 0, bits);
  net::netPackPinataCompressBoolFrom(buffer, &isNew, tagPack->firstEntry->sizeInBits + bits);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
  avatar::avatarInst_s* avatar = game::gameIdFindOwner(&id, 1, 1);
  if (avatar == nullptr) {
    return kHandledNoOwner;
  }
  meGenerator2GeneratorCheckSightingAwardCheck(avatar, static_cast<int32_t>(tag), static_cast<int32_t>(isNew));
  return 0;
}
DETIP_NATIVE(sub_824EDE38, generator2GeneratorHandleRemoteSighting);

}  // namespace detip::native::generator2
