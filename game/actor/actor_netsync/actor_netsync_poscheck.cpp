// actor_netsync_poscheck, native: a remote actor's position kept to where dead reckoning puts it.

#include <cstdint>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_netsync/actor_netsync_support.h"
#include "game/actor/actor_pending.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice_types.h"

namespace detip::native::actor {

namespace {

constexpr uint32_t kMsgCanFall = 77;   // answered at +4: nonzero when the actor keeps its height

// The state's net sync bits (actorStateInst_s +0x78) that keep the actor off the ground: bits 0 and 2.
constexpr uint32_t kStateKeepsHeight = 7u & ~2u;

}  // namespace

// actorNetSyncPosCheckTick(actor): unless the actor is carried (its juice's carrier id is set), the body's wanted
// position the dead reckoned one; falling by gravity over the time step unless the actor says it keeps its height, its
// state keeps it off the ground, or it is under water.
void actorNetSyncPosCheckTick(avatar::avatarInst_s* actor) {
  if (avatar::avatarInstGetJuice(actor)->pickup.pickedUpBy.id.id != 0) {
    return;
  }
  actorInst_s* self = ActorOf(actor);
  actorBodyInst_s* body = self->body;
  ml::mlVec position;
  ml::mlVec reckoned;
  avatar::avatarPosGet(actor, &position);
  net::netDeadReckoningGenerateNewPos(&self->_netsync.deadReckoning, &position, &reckoned);
  actorMsgAnswer_s msg;
  obj::objMsgInit(&msg.msg, kMsgCanFall);
  msg.answer = 0;
  SendMsg(actor, &msg.msg);
  bool falls = msg.answer == 0;
  if (falls) {
    const actorStateInst_s* state = body->_state.controller;
    const uint32_t flags = state != nullptr ? state->netSyncUnknown_78 : 0;
    falls = (flags & kStateKeepsHeight) == 0 && body->_hit.water.isUnderWater == 0;
  }
  float y;
  if (falls) {
    const float step = avatar::avatarInstGetTimerSecs(actor);
    const float fall = body->_move.gravity * step;
    y = reckoned.y + fall * step;
  } else {
    y = reckoned.y;
  }
  actorBodyInst_s* target = ActorOf(actor)->body;
  if (target != nullptr) {
    target->position.wanted = {reckoned.x, y, reckoned.z};
  }
}
DETIP_NATIVE(sub_821BD7D0, actorNetSyncPosCheckTick);

}  // namespace detip::native::actor
