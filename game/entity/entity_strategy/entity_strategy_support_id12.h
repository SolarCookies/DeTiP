#pragma once

// entity strategy, native: what the id12 part's strategy files (visit to wretched) share: the pinata actor's own part
// and juice, its body's flag bytes, the selector calls the strategies make on their own selector, and the surface cost
// and garden region steps the original inlines.

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "game/entity/entity_strategy/entity_strategy_choose.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id12.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/pinataactor/pinataactor_body_space.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/stats/stats_types.h"
#include "game/avatar/avatar_types.h"
#include "game/ml/ml_rnd/ml_rnd.h"

namespace detip::native::entity::strategy::id12 {

// The pinata actor's own part of an actor (guest +0xAA0), after its actor part.
inline pinataactor::pinataactorInst_s* PinataActorOf(avatar::avatarInst_s* actor) {
  return reinterpret_cast<pinataactor::pinataactorInst_s*>(reinterpret_cast<uint8_t*>(actor) + PartOffset<pinataactor::pinataactorInst_s>(actor::ActorInstanceSize()));
}

// The garden an actor belongs to (its juice's garden, actor +2728).
inline garden::gardenMain_s* ActorGarden(avatar::avatarInst_s* actor) {
  return PinataActorOf(actor)->juice.garden;
}

using pinatajuice::JuiceOf;

inline stats::statsActorCommon_s* JuiceStats(avatar::avatarInst_s* avatar) {
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
  if (juice == nullptr || juice->statsUnit == nullptr) {
    return nullptr;
  }
  return stats::StatsAs<stats::statsActorCommon_s>(static_cast<stats::statsCommon_s*>(juice->statsUnit->common));
}

// The stats of the pinata actor's own juice (actor +0xAD0, its +0), null without a unit: the actor's parameters to the
// strategies.
inline stats::statsActorCommon_s* OwnStats(avatar::avatarInst_s* actor) {
  stats::statsManagerUnit_s* unit = PinataActorOf(actor)->juice.statsUnit;
  return unit != nullptr ? stats::StatsAs<stats::statsActorCommon_s>(static_cast<stats::statsCommon_s*>(unit->common)) : nullptr;
}

// The body's flag bytes by their guest offset in the body (the pinata body's flags start at +1040).
inline constexpr uint32_t kBodyFlagsStart = 1040;

inline uint8_t& BodyFlag(actor::actorBodyInst_s* body, uint32_t offset) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body)->flags[offset - kBodyFlagsStart];
}

inline uint8_t& ActorBodyFlag(avatar::avatarInst_s* actor, uint32_t offset) {
  return BodyFlag(ActorBody(actor), offset);
}

using pinataactor::BodySize;
using pinataactor::StandSpace;
using entity::DoSomething;
using entity::TryToDo;

// A strategy's parameters as the record its file lays out.
template <typename Params>
const Params* ParamsGet(entityStrategyPinataAnimalInst_s* strategy, uint32_t strategyId) {
  return reinterpret_cast<const Params*>(entityStrategyPinataAnimalIdParamsGet(strategy, strategyId));
}

// The inlined "is rested" test: an animal (tag class 0 or 2) whose body's +1120 flag is clear.
inline bool IsRested(avatar::avatarInst_s* actor) {
  const uint32_t type = actor->_pinata.tagClass;
  return (type == 0 || type == 2) && ActorBody(actor) != nullptr && ActorBodyFlag(actor, 1120) == 0;
}

// The mind's surface costs adjusted (meAdjustSurfaceCosts on its willCrossReluctantSurfaces): boundaries crossed as
// asked, reluctant surfaces avoided by a rested animal (the inlined test of the mind's own actor).
inline void AdjustSurfaceCosts(actor::actorMindInst_s* mind, uint32_t crossBoundary) {
  entityMindPinataAnimal_meAdjustSurfaceCosts(reinterpret_cast<entityMindPinataAnimalInst_s*>(mind), reinterpret_cast<entityMindPinataAnimalInst_s*>(mind)->willCrossReluctantSurfaces, crossBoundary, IsRested(mind->actor) ? 1u : 0u);
}

using ml::NextRandomSeed;

// A timer run down by a step to zero or more (fsel on its negation), as the strategies count their timers down.
inline float CountDown(float timer, float step) {
  const float left = timer - step;
  return std::max(left, 0.0f);
}

}  // namespace detip::native::entity::strategy::id12
