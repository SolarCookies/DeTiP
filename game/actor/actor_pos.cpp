// actor_pos, native: setting an actor's position (its body's wanted position follows) and rebuilding its matrix.

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_body_types.h"
#include "game/actor/actor_pending.h"
#include "game/actor/actor_support.h"

namespace detip::native::actor {

// actorPosSet(actor, pos): the avatar's position set, the body's wanted position made the avatar's (through the body's
// actor, whose own body takes it), and the matrix rebuilt.
void actorPosSet(avatar::avatarInst_s* actor, const ml::mlVec* pos) {
  avatar::avatarPosSet(actor, pos);
  actorBodyInst_s* body = ActorOf(actor)->body;
  if (body != nullptr) {
    avatar::avatarInst_s* bodyActor = body->actor;
    ml::mlVec local;
    avatar::avatarPosGet(bodyActor, &local);
    actorBodyInst_s* target = ActorOf(bodyActor)->body;
    if (target != nullptr) {
      target->position.wanted = local;
    }
  }
  avatar::avatarMtxBuild(actor);
}
DETIP_NATIVE(sub_821BE170, actorPosSet);

}  // namespace detip::native::actor
