// pinataactor_body_netsync, native: what the pinata body keeps for the other box: the state transition it wants sent
// with the next update.

#include <cstdint>

#include "game/pinataactor/pinataactor_body/pinataactor_body_support.h"
#include "core/native.h"

namespace detip::native::pinataactor {

namespace {

constexpr uint32_t kDirtyStateTransition = 0x80000;  // objInst_s _netsync.actualDirtyFlags: the transition changed

}  // namespace

// pinataactorBodyNetSyncSetWantedStateTransition(body, transition): for an actor of this box, the wanted state
// transition kept for the next update, and a changed one marks the actor dirty.
void pinataactorBodyNetSyncSetWantedStateTransition(pinataactorBodyInst_s* body, uint32_t transition) {
  avatar::avatarInst_s* actor = ActorOfBody(body);
  obj::objInst_s* inst = actor::AsObj(actor);
  if (!IsLocalAnswer(LocalAnswer(inst))) {
    return;
  }
  const uint32_t previous = body->_netsync.wantedStateTransition;
  body->_netsync.isStateTransitionSet = 1;
  if (previous != transition) {
    inst->_netsync.actualDirtyFlags |= kDirtyStateTransition;
  }
  body->_netsync.wantedStateTransition = transition;
}
DETIP_NATIVE(sub_82503360, pinataactorBodyNetSyncSetWantedStateTransition);

}  // namespace detip::native::pinataactor
