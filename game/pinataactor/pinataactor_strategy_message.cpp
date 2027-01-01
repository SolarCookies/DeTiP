// pinataactor_strategy_message, native: the pinata actor strategy's messages.

#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_mind.h"
#include "game/pinataactor/pinataactor.h"
#include "game/pinataactor/pinataactor_pending.h"

namespace detip::native::pinataactor {

// _pinataactorStrategyMessageHandler(strategy, msg): the actor strategy handles every message (a tail call, so its
// answer comes back).
uint32_t _pinataactorStrategyMessageHandler(actor::actorStrategyInst_s* strategy, obj::objMsg_s* msg) {
  return actor::_actorStrategyMessageHandler(strategy, msg);
}
DETIP_NATIVE(sub_82511690, _pinataactorStrategyMessageHandler);

}  // namespace detip::native::pinataactor
