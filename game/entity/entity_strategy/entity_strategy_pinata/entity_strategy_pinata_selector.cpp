// entity_strategy_pinata_selector, native: the strategy selector of a pinata animal (entityStrategyPinataSelector_s):
// its construction from a table of strategies with their parameter assets, the block timers it ticks, and how it picks
// the next strategy: tried directly (TryToDo), or drawn at random by weight among the ones that can be done
// (DoSomething), with the wait strategy when nothing can. The trapped strategies' serialisers live here as in stage 1.

#include <algorithm>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_mind.h"
#include "game/actor/actor_support.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_registry.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_runner.h"
#include "game/entity/entity_strategy/entity_strategy_pending_animal.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/ml/ml_serialise.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/serialise/serialise.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kStrategyIdStand = 1215;
constexpr int32_t kStrategyIdHover = 1123;

// The pinata body's flag bytes the selector reads (pinataactorBodyInst_s.flags, from body +1040).
constexpr uint32_t kBodyFlagIsAirborne = 22;        // body +1062: the wait strategy is the hover
constexpr uint32_t kBodyFlagIsCursorSelected = 24;  // body +1064: the animal picks nothing

// The parameter asset of a strategy, by its name (aid_misc_pinata_actor_animal_strategyid_<name>).
constexpr const char* kParamsAssetFormat = "aid_misc_pinata_actor_animal_strategyid_%s";
constexpr uint32_t kParamsAidSize = 128;

// MeIgnoreBlockTimeNextTryToDo (0x83DBE278).
uint32_t gIgnoreBlockTimeNextTryToDo = 0;

pinataactor::pinataactorBodyInst_s* PinataBody(actor::actorBodyInst_s* body) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body);
}

// The index of strategyId in the table, or the count when it has none.
uint32_t FindIndex(const entityStrategyPinataSelector_s* selector, int32_t strategyId) {
  const uint32_t count = selector->count;
  const entityStrategyPinataSelectorEntry_s* table = selector->table;
  uint32_t i = 0;
  while (i < count && table[i].id != strategyId) {
    ++i;
  }
  return i;
}

// A strategy's IntendToDo slot called on the strategy instance (a custom strategy's runner asked by its id).
float IntendToDo(const entityStrategyPinataSelectorEntry_s* entry, entityStrategyPinataAnimalInst_s* strategy) {
  if (custom::IsCustom(entry->id)) {
    return custom::IntendToDo(strategy, entry->id);
  }
  return entry->intendToDo(strategy);
}

// The 152 required and forbidden bits of a parameter asset as one byte each in the entry.
void UnpackFlags(const entityStrategyPinataAnimalIdParams_s* params, entityStrategyPinataSelectorEntry_s* entry) {
  uint32_t mask = 1;
  for (uint32_t j = 0; j < kStrategyFlagCount; ++j) {
    const uint32_t word = j >> 5;
    const bool forbidden = (params->forbidden[word] & mask) != 0;
    const bool required = (params->required[word] & mask) != 0;
    mask = (mask << 1) | (mask >> 31);
    entry->required[j] = required ? 1 : 0;
    entry->forbidden[j] = forbidden ? 1 : 0;
  }
}

}  // namespace

// The selectors' file static MeIgnoreBlockTimeNextTryToDo: set, the next TryToDo ignores the block time. Native only.
uint32_t& entityStrategyPinataAnimalIgnoreBlockTimeNextTryToDo() {
  return gIgnoreBlockTimeNextTryToDo;
}

// entityStrategyPinataSelectorConstruct(strategy, selector, desc, runtime): the selector takes its count, weights,
// static table and strategy table from desc and keeps runtime. The first selector built on a static table opens each
// strategy's parameter asset (aid_misc_pinata_actor_animal_strategyid_<name>) and unpacks its required and forbidden
// flags; every selector counts itself on the table. A custom strategy has no asset: it takes the flags of the strategy it
// is like.
void entityStrategyPinataSelectorConstruct([[maybe_unused]] entityStrategyPinataAnimalInst_s* strategy, entityStrategyPinataSelector_s* selector, const entityStrategyPinataSelectorDesc_s* desc, entityStrategyPinataSelectorEntryInst_s* runtime) {
  entityStrategyPinataSelectorStatic_s* staticTable = desc->staticTable;
  selector->staticTableActiveEntryIndex = -1;
  selector->runtime = runtime;
  selector->table = desc->table.get();
  const uint32_t count = desc->count;
  selector->count = count;
  selector->staticTable = staticTable;
  selector->weights = desc->weights.get();
  selector->priorityNextStrategy = kStrategyIdNone;
  if (staticTable->selectorCount == 0 && count != 0) {
    for (uint32_t i = 0; i < selector->count; ++i) {
      entityStrategyPinataSelectorEntry_s* entry = &selector->table[i];
      if (custom::IsCustom(entry->id)) {
        custom::UnpackFlags(entry);
        continue;
      }
      char aid[kParamsAidSize];
      asset::assetIdPrintf(aid, kParamsAssetFormat, static_cast<const char*>(entry->name));
      entry->params = static_cast<const entityStrategyPinataAnimalIdParams_s*>(asset::assetManOpen(aid));
      UnpackFlags(entry->params, entry);
    }
  }
  selector->staticTable->selectorCount += 1;
  selector->picked = 0;
}
DETIP_NATIVE(sub_824BFF70, entityStrategyPinataSelectorConstruct);

// entityStrategyPinataSelectorDestruct(selector): the selector uncounted from its static table; the last one closes
// the strategies' parameter assets.
void entityStrategyPinataSelectorDestruct(entityStrategyPinataSelector_s* selector) {
  selector->staticTable->selectorCount -= 1;
  if (selector->staticTable->selectorCount != 0) {
    return;
  }
  for (uint32_t i = 0; i < selector->count; ++i) {
    if (custom::IsCustom(selector->table[i].id)) {
      continue;
    }
    asset::assetManCloseData(selector->table[i].params);
    selector->table[i].params = nullptr;
  }
}
DETIP_NATIVE(sub_824C00A8, entityStrategyPinataSelectorDestruct);

// entityStrategyPinataSelectorTick(strategy, selector): every block timer less the actor's step, down to 0.
void entityStrategyPinataSelectorTick(entityStrategyPinataAnimalInst_s* strategy, entityStrategyPinataSelector_s* selector) {
  const float step = Actor(strategy)->_timer.secs;
  for (uint32_t i = 0; i < selector->count; ++i) {
    entityStrategyPinataSelectorEntryInst_s& timer = selector->runtime[i];
    timer.repeatFailedTimer -= step;
    timer.repeatFailedTimer = std::max(0.0f, timer.repeatFailedTimer);
  }
}
DETIP_NATIVE(sub_824C0130, entityStrategyPinataSelectorTick);

// entityStrategyPinataSelectorTryToDo(strategy, strategyId, selector): 1 when the strategy can be done, is not
// blocked (unless the next try ignores the block time, which this try uses up) and intends to; it then becomes the
// strategy. Else 0.
int32_t entityStrategyPinataSelectorTryToDo(entityStrategyPinataAnimalInst_s* strategy, int32_t strategyId, entityStrategyPinataSelector_s* selector) {
  entityStrategyPinataSelectorEntry_s* entry = nullptr;
  if (meCanDo(strategy, strategyId, selector, &entry) == 0) {
    return 0;
  }
  if (gIgnoreBlockTimeNextTryToDo == 0) {
    const uint32_t index = FindIndex(selector, strategyId);
    if (index < selector->count && selector->runtime[index].repeatFailedTimer > 0.0f) {
      return 0;
    }
  }
  gIgnoreBlockTimeNextTryToDo = 0;
  const float intends = IntendToDo(entry, strategy);
  if (!(intends > 0.0f)) {
    return 0;
  }
  actor::actorStrategyInstSetStrategyId(&strategy->_strategy, static_cast<uint32_t>(entry->id));
  return 1;
}
DETIP_NATIVE(sub_824C0288, entityStrategyPinataSelectorTryToDo);

// entityStrategyPinataSelectorDoSomething(strategy, selector): unless the animal has no strategy (1000) and so returns
// 0, it picks the next one and returns 1: a priority strategy when one is set and can be done, else one drawn among
// those that can be done, else (or while the cursor has selected it) the wait strategy.
int32_t entityStrategyPinataSelectorDoSomething(entityStrategyPinataAnimalInst_s* strategy, entityStrategyPinataSelector_s* selector) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (static_cast<int32_t>(strategy->_strategy.strategyId) == kStrategyIdNone) {
    return 0;
  }
  bool picked = false;
  if (PinataBody(ActorBody(actor))->flags[kBodyFlagIsCursorSelected] == 0) {
    const int32_t priority = selector->priorityNextStrategy;
    entityStrategyPinataSelectorEntryInst_s* runtime = selector->runtime;
    if (priority != kStrategyIdNone) {
      const int32_t tried = entityStrategyPinataSelectorTryToDo(strategy, priority, selector);
      selector->priorityNextStrategy = kStrategyIdNone;
      picked = tried != 0;
    }
    int32_t id = kStrategyIdNone;
    if (!picked && meBuildCanDoTable(strategy, actor, selector, runtime, &selector->totalWeight) != 0 && entityStrategyPinataSelectorSelect(selector, strategy, &id) != 0) {
      actor::actorStrategyInstSetStrategyId(&strategy->_strategy, static_cast<uint32_t>(id));
      selector->picked = 0;
      return 1;
    }
  }
  if (!picked) {
    entityStrategyPinataSelectorGotoWait(strategy, selector);
  }
  selector->picked = 0;
  return 1;
}
DETIP_NATIVE(sub_824C01A0, entityStrategyPinataSelectorDoSomething);

// entityStrategyPinataSelectorGotoWait(strategy, selector): the wait strategy (the hover for an animal in the air, else
// Stand) asked whether it intends to (the answer is not used) and made the strategy. Retail quirk: a table without the
// wait strategy calls the IntendToDo slot read at guest address 12; natively that call is left out.
void entityStrategyPinataSelectorGotoWait(entityStrategyPinataAnimalInst_s* strategy, entityStrategyPinataSelector_s* selector) {
  const int32_t wait = PinataBody(ActorBody(Actor(strategy)))->flags[kBodyFlagIsAirborne] != 0 ? kStrategyIdHover : kStrategyIdStand;
  const uint32_t index = FindIndex(selector, wait);
  if (index < selector->count) {
    IntendToDo(&selector->table[index], strategy);
  }
  actor::actorStrategyInstSetStrategyId(&strategy->_strategy, static_cast<uint32_t>(wait));
}
DETIP_NATIVE(sub_824C0368, entityStrategyPinataSelectorGotoWait);

// entityStrategyPinataSelectorSelect(selector, strategy, outId): strategies drawn at random by weight from those that
// can be done until one intends to: its id in outId and 1. Each one that does not is blocked for its block time and
// taken out of the draw; 0 (outId 1000) once none is left.
int32_t entityStrategyPinataSelectorSelect(entityStrategyPinataSelector_s* selector, entityStrategyPinataAnimalInst_s* strategy, int32_t* outId) {
  entityStrategyPinataSelectorEntryInst_s* runtime = selector->runtime;
  avatar::avatarInst_s* actor = Actor(strategy);
  *outId = kStrategyIdNone;
  for (uint32_t remaining = selector->totalWeight; remaining != 0; remaining = selector->totalWeight) {
    const float draw = actor::RandomUnit() * static_cast<float>(static_cast<int32_t>(remaining));
    const int32_t pick = static_cast<int32_t>(draw);
    const uint32_t index = entityStrategyPinataSelector_mePickByWeight(actor, selector, runtime, remaining, static_cast<uint32_t>(pick));
    entityStrategyPinataSelectorEntry_s* entry = &selector->table[index];
    if (IntendToDo(entry, strategy) > 0.0f) {
      *outId = entry->id;
      return 1;
    }
    entityStrategyPinataSelectorEntryInst_s& timer = runtime[index];
    timer.repeatFailedTimer = entry->blockTime;
    selector->totalWeight -= selector->weights[index];
    timer.canDoScore = 0.0f;
  }
  return 0;
}
DETIP_NATIVE(sub_824C0418, entityStrategyPinataSelectorSelect);

// meBuildCanDoTable(strategy, actor, selector, runtime, outTotal): every strategy's can do score, 0 unless it has a
// weight, is allowed for the actor's tag class, is not blocked and its CanDo says so; outTotal sums the weights scaled
// by the scores (truncated). 1 when the total is not 0.
int32_t meBuildCanDoTable(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, entityStrategyPinataSelector_s* selector, entityStrategyPinataSelectorEntryInst_s* runtime, uint32_t* outTotal) {
  *outTotal = 0;
  for (uint32_t i = 0; i < selector->count; ++i) {
    entityStrategyPinataSelectorEntryInst_s& timer = runtime[i];
    timer.canDoScore = 0.0f;
    const uint32_t weight = selector->weights[i];
    if (static_cast<int32_t>(weight) <= 0) {
      continue;
    }
    entityStrategyPinataSelectorEntry_s* entry = &selector->table[i];
    const int32_t type = static_cast<int32_t>(actor->_pinata.tagClass);
    int32_t allowed = 0;
    if (type == 0) {
      allowed = entry->allowedForType0;
    } else if (type == 2) {
      allowed = entry->allowedForType2;
    } else {
      continue;
    }
    if (allowed == 0 || timer.repeatFailedTimer > 0.0f) {
      continue;
    }
    const float score = meCallCanDoFunc(strategy, actor, entry);
    timer.canDoScore = score;
    if (!(score > 0.0f)) {
      continue;
    }
    const float scaled = static_cast<float>(static_cast<int32_t>(weight)) * score;
    *outTotal += static_cast<uint32_t>(ml::fpu::ConvertToInt64TowardZero(scaled));
  }
  return *outTotal != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_824C0590, meBuildCanDoTable);

// entityStrategyPinataSelector_mePickByWeight(actor, selector, runtime, total, pick) (name proposed): the strategy
// whose share of the weights (in table order, counting only strategies with a score) holds pick; the count when none
// does.
uint32_t entityStrategyPinataSelector_mePickByWeight([[maybe_unused]] avatar::avatarInst_s* actor, entityStrategyPinataSelector_s* selector, entityStrategyPinataSelectorEntryInst_s* runtime, [[maybe_unused]] uint32_t total, uint32_t pick) {
  const uint32_t count = selector->count;
  const uint16_t* weights = selector->weights;
  const float at = static_cast<float>(pick);
  uint32_t start = 0;
  for (uint32_t i = 0; i < count; ++i) {
    if (runtime[i].canDoScore == 0.0f) {
      continue;
    }
    const uint32_t weight = weights[i];
    if (!(at < static_cast<float>(start)) && at < static_cast<float>(weight + start)) {
      return i;
    }
    start += weight;
  }
  return count;
}
DETIP_NATIVE(sub_824C06B0, entityStrategyPinataSelector_mePickByWeight);

// entityStrategyPinataAnimalTrappedAttract_Serialise(stream, trapped): a trapped animal drawing attention (28 bytes):
// exitWp, warningTimer, warningsGiven, hasCalledRuffian, couldBeDirected.
int32_t entityStrategyPinataAnimalTrappedAttract_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalTrappedAttract_s* trapped) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entityStrategyPinataAnimalTrappedAttract_s));
  serialise::RWStructure(stream, &trapped->exitWp, "exitWp", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  serialise::RWFloat(stream, &trapped->warningTimer, "warningTimer");
  serialise::RWInt(stream, &trapped->warningsGiven, "warningsGiven");
  serialise::RWBool(stream, &trapped->hasCalledRuffian, "hasCalledRuffian");
  serialise::RWBool(stream, &trapped->couldBeDirected, "couldBeDirected");
  return 1;
}
DETIP_NATIVE(sub_824BFC28, entityStrategyPinataAnimalTrappedAttract_Serialise);

// entityStrategyPinataAnimalTrappedByGate_Serialise(stream, trapped): an animal trapped behind a gate (8 bytes):
// warningTimer, warningsGiven.
int32_t entityStrategyPinataAnimalTrappedByGate_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalTrappedByGate_s* trapped) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entityStrategyPinataAnimalTrappedByGate_s));
  serialise::RWFloat(stream, &trapped->warningTimer, "warningTimer");
  serialise::RWInt(stream, &trapped->warningsGiven, "warningsGiven");
  return 1;
}
DETIP_NATIVE(sub_824BFE20, entityStrategyPinataAnimalTrappedByGate_Serialise);

}  // namespace detip::native::entity
