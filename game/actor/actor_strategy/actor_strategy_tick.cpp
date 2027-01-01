// actor_strategy_tick, native: the strategy class's tick.

#include "game/actor/actor_mind.h"
#include "game/actor/actor_mind_pending.h"
#include "game/actor/actor_support.h"
#include "core/native.h"

namespace detip::native::actor {

// _actorStrategyTick(strategy): with no strategy (id 1000 in the low half word), every pad on the chain from the
// actor's virtual pad ticked (each pad's link is at its +0, its own tick at +0xFC).
void _actorStrategyTick(actorStrategyInst_s* strategy) {
  if ((strategy->strategyId & 0xFFFF) != kStrategyIdNone) {
    return;
  }
  for (pad::padInfo_s* pad = ActorOf(strategy->actor)->_vpad.pad; pad != nullptr; pad = reinterpret_cast<pad::padInfo_s*>(pad::padInfoGetNode(pad)->nextPtr.get())) {
    pad::padInfoCallTick(pad);
  }
}
DETIP_NATIVE(sub_821BF600, _actorStrategyTick);

}  // namespace detip::native::actor
