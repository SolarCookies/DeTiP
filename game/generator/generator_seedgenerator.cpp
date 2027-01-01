// generator_seedgenerator, native: the seed generator: one 20 byte unit for each seed species (tags 431 to 496) saying
// whether the species can grow from seed and its worth, the pick of a species to hand out, and the serialisers of the
// units.

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_seedos_types.h"
#include "game/generator/generator.h"
#include "game/generator/generator_pending.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/tags/tags_save.h"
#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::generator {

namespace {

namespace fpu = ml::fpu;

constexpr uint32_t kSeedGeneratorObjDefId = 138;  // the Seedos controller's object definition
constexpr uint32_t kGameEventSeedUnlocked = 14;   // the game event sent with the tag when a new seed is handed out
constexpr int32_t kNoSeed = 1;

// The seed generator a Seedos controller holds (guest +0x1434).
generatorSeedGeneratorInst_s* SeedGeneratorOf(const scene::sceneControl_s* controller) {
  return reinterpret_cast<const entity::scenecontrol::entitySceneControlPinataSeedosInst_s*>(controller)->seedGenerator;
}

// Whether a unit is a usable species of the kind asked for, worth no more than maxPoints.
bool UnitMatches(const generatorSeedGeneratorListUnit_s& unit, int32_t maxPoints, int32_t isWeed) {
  if (unit.isUsable == 0) {
    return false;
  }
  if (unit.playerPoints > maxPoints) {
    return false;
  }
  return static_cast<int32_t>(unit.isWeed) == isWeed;
}

}  // namespace

// generatorSeedGeneratorConstruct(): the seed generator's units, allocated: every seed species asked whether it is
// usable once first, then each unit filled from the species' stats (their use count taken back afterwards). Natively a
// species without stats is worth 0, no weed, and takes no use count back; the original reads guest address 932 and 896
// for it and lowers the word at 8.
generatorSeedGeneratorInst_s* generatorSeedGeneratorConstruct() {
  auto* inst = static_cast<generatorSeedGeneratorInst_s*>(gl::glMemAlloc(sizeof(generatorSeedGeneratorInst_s)));
  for (int32_t tag = kFirstSeedTag; tag < kSeedTagEnd; ++tag) {
    support::supportPinataTagIsUsable(tag);
  }
  generatorSeedGeneratorListUnit_s* unit = inst->unit;
  for (int32_t tag = kFirstSeedTag; tag < kSeedTagEnd; ++tag, ++unit) {
    unit->tag = tag;
    if (support::supportPinataTagIsUsable(tag) == 0) {
      unit->isUsable = 0;
      unit->playerPoints = 0;
      unit->isWeed = 0;
      unit->runtime.newSeed = 1;
      continue;
    }
    stats::statsManagerUnit_s* handle = stats::meLoadStats(tag);
    const stats::statsCommon_s* stats = handle != nullptr ? handle->common.get() : nullptr;
    unit->isUsable = 1;
    const int32_t points = stats != nullptr ? stats::statsSeedGetPlayerPoints(stats) : 0;
    unit->playerPoints = points;
    unit->isWeed = stats != nullptr ? stats::statsSeedGetIsWeed(stats) : 0u;
    unit->runtime.newSeed = points < 1 ? 0u : 1u;
    if (handle != nullptr) {
      --handle->refCount;
    }
  }
  return inst;
}
DETIP_NATIVE(sub_824E9DB0, generatorSeedGeneratorConstruct);

// generatorSeedGeneratorGetSeedTag(gardenMain, maxPoints, isWeed): the tag of a seed species to hand out: a usable
// species (a weed or not, as asked) worth no more than maxPoints. One new seed waiting to be handed out first wins (the
// first such, its wait cleared, a game event 14 and its journal entry unlock sent), else one of the matches at random.
// Returns 1 when the garden has no seed generator or nothing matches. The seed generator is the garden's Seedos
// controller's, else that of the scene's controller of object definition 138.
int32_t generatorSeedGeneratorGetSeedTag(const garden::gardenMain_s* gardenMain, int32_t maxPoints, int32_t isWeed) {
  generatorSeedGeneratorInst_s* units = nullptr;
  const scene::sceneControl_s* controller = garden::gardenMainGetSeedosController(gardenMain);
  if (controller != nullptr) {
    units = SeedGeneratorOf(controller);
  } else {
    const scene::sceneControl_s* found = scene::sceneControlFindControllerFromObjDefId(app::appSceneGetControllers(garden::gardenMainGetScene(gardenMain)), kSeedGeneratorObjDefId);
    if (found != nullptr) {
      units = SeedGeneratorOf(found);
    }
  }
  if (units == nullptr) {
    return kNoSeed;
  }
  int32_t matches = 0;
  for (generatorSeedGeneratorListUnit_s& unit : units->unit) {
    if (!UnitMatches(unit, maxPoints, isWeed)) {
      continue;
    }
    if (unit.runtime.newSeed != 0) {
      support::supportPinataGameEvent_s event{};
      event.type = kGameEventSeedUnlocked;
      event.alert[0] = static_cast<uint32_t>(unit.tag);
      support::supportPinataMsg_Send_GameEvent(&event);
      support::supportPinataMsg_Send_JournalEntryUnlock(unit.tag);
      unit.runtime.newSeed = 0;
      return unit.tag;
    }
    ++matches;
  }
  if (matches == 0) {
    return kNoSeed;
  }
  const float unit = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr()) - 1.0f;
  int32_t pick = fpu::ConvertToInt32TowardZero(unit * static_cast<float>(matches));
  // The pick'th match counted from 0; the walk has no end of its own, as in the original (pick is always below the
  // matches counted above, so it ends among the units).
  for (uint32_t i = 0;; ++i) {
    const generatorSeedGeneratorListUnit_s& entry = units->unit[i];
    if (!UnitMatches(entry, maxPoints, isWeed) || entry.runtime.newSeed != 0) {
      continue;
    }
    const bool found = pick <= 0;
    --pick;
    if (found) {
      return entry.tag;
    }
  }
}
DETIP_NATIVE(sub_824E9E90, generatorSeedGeneratorGetSeedTag);

namespace {

// The structure node types of the seed generator (the guest's serialiseTreeNodeTypeGetSerialiseFunction table).
constexpr uint32_t kNodeInst = 0xFFFFB7A6;             // li r6,-18522
constexpr uint32_t kNodeListUnit = 0xFFFFB7A7;         // li r6,-18521
constexpr uint32_t kNodeListUnitRuntime = 0xFFFFB7A8;  // li r6,-18520

}  // namespace

// generatorSeedGeneratorListUnitRuntime_Serialise(stream, runtime): its one bool. Returns 1.
int32_t generatorSeedGeneratorListUnitRuntime_Serialise(serialise::serialiseStream_s* stream, generatorSeedGeneratorListUnitRuntime_s* runtime) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(generatorSeedGeneratorListUnitRuntime_s));
  RWBool(stream, &runtime->newSeed, "newSeed");
  return 1;
}
DETIP_NATIVE(sub_824EA070, generatorSeedGeneratorListUnitRuntime_Serialise);

// generatorSeedGeneratorListUnit_Serialise(stream, unit): a seed generator unit: its tag (its result dropped), the
// usable flag, the player points, the weed flag, and its runtime (a structure, cleared on a failed read). Returns 1.
int32_t generatorSeedGeneratorListUnit_Serialise(serialise::serialiseStream_s* stream, generatorSeedGeneratorListUnit_s* unit) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(generatorSeedGeneratorListUnit_s));
  RWTagLeaveSuccess(stream, &unit->tag, "tag");
  RWBool(stream, &unit->isUsable, "isUsable");
  RWInt(stream, &unit->playerPoints, "playerPoints");
  RWBool(stream, &unit->isWeed, "isWeed");
  RWStructure(stream, &unit->runtime, "runtime", kNodeListUnitRuntime, 1, generatorSeedGeneratorListUnitRuntime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_824EA108, generatorSeedGeneratorListUnit_Serialise);

// generatorSeedGeneratorInst_Serialise(stream, inst): the 66 units, each a member structure, in a serialising loop.
// Returns 1.
int32_t generatorSeedGeneratorInst_Serialise(serialise::serialiseStream_s* stream, generatorSeedGeneratorInst_s* inst) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(generatorSeedGeneratorInst_s));
  stream->isSerialisingLoop = 1;
  for (generatorSeedGeneratorListUnit_s& unit : inst->unit) {
    RWStructure(stream, &unit, "seedList", kNodeListUnit, 1, generatorSeedGeneratorListUnit_Serialise);
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_824EA2F0, generatorSeedGeneratorInst_Serialise);

// The seed generator's structure types installed in the serialise node type table, as the guest's constant table has
// them (native only). Run once before a save is loaded.
void generatorSerialiseInstall() {
  using serialise::serialiseTreeNodeTypeSetSerialiseFunction;
  serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kNodeInst), serialise::SerialiseFuncOf<generatorSeedGeneratorInst_s, generatorSeedGeneratorInst_Serialise>);
  serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kNodeListUnit), serialise::SerialiseFuncOf<generatorSeedGeneratorListUnit_s, generatorSeedGeneratorListUnit_Serialise>);
  serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kNodeListUnitRuntime), serialise::SerialiseFuncOf<generatorSeedGeneratorListUnitRuntime_s, generatorSeedGeneratorListUnitRuntime_Serialise>);
}

}  // namespace detip::native::generator
