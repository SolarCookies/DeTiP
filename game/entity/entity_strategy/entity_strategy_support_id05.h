#pragma once

// entity strategy, native: helpers the id05 part's strategy files share besides entity_strategy_support.h (gathered
// into it when the module is done): the pinata body's flag bytes by their guest offset, the actor's juice and stats
// records, the countdown and random draw the strategies inline, and the selector calls.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_strategy/entity_strategy_choose.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id05.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj_types.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/stats/stats_types.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity::id05 {

using namespace strategy;

// The pinata body's flag bytes start at body +1040 (pinataactorBodyInst_s flags); stage 1 names each by its offset.
inline constexpr uint32_t kBodyFlagsOffset = 1040;

inline uint8_t& FlagAt(actor::actorBodyInst_s* body, uint32_t offset) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body)->flags[offset - kBodyFlagsOffset];
}

inline uint8_t& FlagAt(avatar::avatarInst_s* actor, uint32_t offset) {
  return FlagAt(ActorBody(actor), offset);
}

using pinatajuice::JuiceOf;

// The stats record; the original reads through a missing unit from guest address 0, natively it is null then.
inline stats::statsCommon_s* JuiceStats(avatar::avatarInst_s* actor) {
  stats::statsManagerUnit_s* unit = JuiceOf(actor)->statsUnit;
  return unit != nullptr ? static_cast<stats::statsCommon_s*>(unit->common) : nullptr;
}

// A float's bits are not all zero (the original tests the word: -0.0 counts as set).
inline bool IsSet(float value) {
  return std::bit_cast<uint32_t>(value) != 0;
}

// The countdown the strategies inline: a set timer less the step, not below 0 (fsel).
inline void CountDown(float& timer, float step) {
  if (IsSet(timer)) {
    const float left = timer - step;
    timer = std::max(left, 0.0f);
  }
}

// The thread's global random number stepped once, as a float in [0, 1) (RandomUnit(NextRandomSeed()) in stage 1).
inline float RandomUnitStep() {
  return actor::RandomUnit();
}

using ml::NextRandomSeed;

// The step of the actor's current tick (avatarInst_s _timer.secs).
inline float StepOf(const avatar::avatarInst_s* actor) {
  return actor->_timer.secs;
}

using entity::DoSomething;
using entity::TryToDo;

}  // namespace detip::native::entity::id05
