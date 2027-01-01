// pinataactor_strategy_inst, native: the pinata actor strategy's instance.

#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_strategy_types.h"
#include "game/pinataactor/pinataactor.h"
#include "game/pinataactor/pinataactor_support.h"

namespace detip::native::pinataactor {

namespace {

constexpr uint32_t kStrategyCounted = 1032;  // the strategy whose starts the instance counts

}  // namespace

// _pinataactorStrategyInstInitialiseStrategy(strategy, strategyId, previousStrategyId): starting strategy 1032 counts
// one more start, in the byte at +125 (the actor strategy's disableStrategyChanges).
void _pinataactorStrategyInstInitialiseStrategy(actor::actorStrategyInst_s* strategy, uint32_t strategyId, [[maybe_unused]] uint32_t previousStrategyId) {
  if (strategyId == kStrategyCounted) {
    strategy->disableStrategyChanges = static_cast<uint8_t>(strategy->disableStrategyChanges + 1);
  }
}
DETIP_NATIVE(sub_82511678, _pinataactorStrategyInstInitialiseStrategy);

}  // namespace detip::native::pinataactor
