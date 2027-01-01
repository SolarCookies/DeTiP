// actor_strategy_inst, native: an actor's strategy: its construction, changing it (the old one released, the mind's
// goals cleared, the new one started), and its save.

#include "game/actor/actor_mind.h"
#include "game/actor/actor_mind_pending.h"
#include "game/actor/actor_support.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_animal.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::actor {

namespace {

void SerialiseStrategyId(serialise::serialiseStream_s* stream, uint32_t* id, const char* name) {
  uint32_t saved = static_cast<uint32_t>(entity::custom::SavedId(static_cast<int32_t>(*id)));
  serialise::RWIntLeaveSuccess(stream, &saved, name);
  if (stream->streamType == serialise::kStreamRead || stream->streamType == serialise::kStreamReadStub) {
    *id = saved;
  }
}

}  // namespace

// _actorStrategyInstConstruct(strategy, params, fromStream): the strategy's actor (unless it is read from a stream);
// its initial, default and previous strategy the parameters' one, its current one none. Always succeeds.
int32_t _actorStrategyInstConstruct(actorStrategyInst_s* strategy, const actorStrategyParams_s* params, int32_t fromStream) {
  if (fromStream == 0) {
    strategy->actor = params->actor;
  }
  const uint32_t id = actorStrategyIdGetIdFromDb(params->strategyName);
  strategy->defaultStrategyId = id;
  strategy->previousStrategyId = id;
  strategy->initialStrategyId = id;
  strategy->strategyId = kStrategyIdNone;
  return 1;
}
DETIP_NATIVE(sub_821BEE60, _actorStrategyInstConstruct);

// actorStrategyInstSetStrategyId(strategy, id) (IDA: rex_actorStrategyInstSetStrategyId): the current strategy
// released (told the next one), the new one current and the old one previous, the actor's mind's goals cleared, and
// the new strategy started (told the previous one). The class table is read again for the start, as the original does.
void actorStrategyInstSetStrategyId(actorStrategyInst_s* strategy, uint32_t id) {
  FuncsOf<actorStrategyFunc_s>(AsObj(strategy))->releaseStrategy(strategy, strategy->strategyId, id);
  const uint32_t previous = strategy->strategyId;
  avatar::avatarInst_s* actor = strategy->actor;
  strategy->strategyId = id;
  strategy->previousStrategyId = previous;
  actorMindInst_s* mind = ActorOf(actor)->mind;
  if (mind != nullptr) {
    actorMindGoalListClear(mind);
  }
  FuncsOf<actorStrategyFunc_s>(AsObj(strategy))->initialiseStrategy(strategy, id, strategy->previousStrategyId);
}
DETIP_NATIVE(sub_821BEEC0, actorStrategyInstSetStrategyId);

// actorStrategyInst_Serialise(stream, strategy): an actor's strategy (128 bytes on the guest): actor,
// initialStrategyId, defaultStrategyId, strategyId, previousStrategyId, cameraInterest, disableStrategyChanges. Native
// only: a custom strategy is written as Stand, so the save loads without the mod (strategy_animal.h).
int32_t actorStrategyInst_Serialise(serialise::serialiseStream_s* stream, actorStrategyInst_s* strategy) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(actorStrategyInst_s)));
  RWPointer(stream, &strategy->actor, "actor");
  RWIntLeaveSuccess(stream, &strategy->initialStrategyId, "initialStrategyId");
  RWIntLeaveSuccess(stream, &strategy->defaultStrategyId, "defaultStrategyId");
  SerialiseStrategyId(stream, &strategy->strategyId, "strategyId");
  SerialiseStrategyId(stream, &strategy->previousStrategyId, "previousStrategyId");
  RWByte(stream, &strategy->cameraInterest, "cameraInterest");
  RWByte(stream, &strategy->disableStrategyChanges, "disableStrategyChanges");
  return 1;
}
DETIP_NATIVE(sub_821BEF48, actorStrategyInst_Serialise);

}  // namespace detip::native::actor
