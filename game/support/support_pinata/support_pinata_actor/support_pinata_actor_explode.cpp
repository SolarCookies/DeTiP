// support_pinata_actor_explode, native: a pinata bursting (the goals that play the explosion) and waiting to stand
// again once it has reformed.

#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_mind_goal.h"
#include "game/avatar/avatar.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_actor_pending.h"
#include "game/support/support_pinata_actor_support.h"

namespace detip::native::support {

using namespace pinata_actor;

namespace {

constexpr uint32_t kSfxExplode = 7;
constexpr uint32_t kMsgReformWait = 148;

}  // namespace

// supportPinataActorExplodeBegin(actor, sfx, pause): the actor's goals replaced by the explosion (after a quick stand
// when asked), with hits off; the sound plays when one is given.
void supportPinataActorExplodeBegin(avatar::avatarInst_s* actor, const char* sfx, uint32_t pause) {
  actor::actorMindInst_s* mind = Mind(actor);
  entity::entityBodyPinataInst_s* body = PinataBody(actor);
  actor::actorMindGoalListClear(mind);
  Flag(body, kFlagExploded) = 0;
  if (pause != 0) {
    actor::actorMindGoalAdd(mind, actor::actorMindGoalId_GetStandingQuick);
  }
  AddTransitionGoal(mind, kTransitionExplode);
  supportPinataActorMindGoalAdd_SetHitsEnabledX(mind, 0);
  if (sfx != nullptr) {
    avatar::avatarSfxRequestExecDefault(actor, kSfxExplode, sfx, 0, 0, 0, 1.0f);
  }
}
DETIP_NATIVE(sub_8254E6E0, supportPinataActorExplodeBegin);

// supportPinataActorExplodeReformWaitForEnd(actor): hits on again and a goal that waits for the reformed pinata to
// stand; the box that owns the actor tells the other boxes (message 148, its game id).
void supportPinataActorExplodeReformWaitForEnd(avatar::avatarInst_s* actor) {
  actor::actorMindInst_s* mind = Mind(actor);
  entity::entityBodyPinataInst_s* body = PinataBody(actor);
  supportPinataActorMindGoalAdd_SetHitsEnabledX(mind, 1);
  Flag(body, kFlagExploded) = 1;
  AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
  if (!IsLocal(actor)) {
    return;
  }
  uint8_t* buffer = NewMessage(actor);
  SendToSessionMembers(kMsgReformWait, buffer, kGameIdBits, kPinataChannel);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8254E790, supportPinataActorExplodeReformWaitForEnd);

}  // namespace detip::native::support
