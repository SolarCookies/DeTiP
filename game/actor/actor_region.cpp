// actor_region, native: the exclusion regions of an actor: noticing it entered one it should not be in, its last safe
// position, and the save of its region state.

#include <cstdint>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_body_types.h"
#include "game/actor/actor_pending.h"
#include "game/actor/actor_support.h"
#include "game/ml/ml_serialise.h"
#include "game/obj/obj.h"
#include "game/serialise/serialise.h"

namespace detip::native::actor {

namespace {

constexpr uint32_t kRegionTypeActor = 4;
constexpr uint32_t kMsgInExclusionRegion = 109;
constexpr uint32_t kTypeExcluded = 1;  // the actor type exclusion regions send the message to
constexpr uint32_t kNodeVec = 1014;    // mlVec

}  // namespace

// actorRegionTick(actor): the exclusion region the actor is in looked up; until its last safe position is locked:
// entering one other than its setup region (whose tag is none or the actor's) locks it, otherwise its position becomes
// the last safe one while the body stands still (its input not ignored this frame and neither disabled nor on a disable
// timer). A locked actor with a strategy, of type 1, tells itself (message 109).
void actorRegionTick(avatar::avatarInst_s* actor) {
  actorInst_s* self = ActorOf(actor);
  actorRegion_s* region = &self->_region;
  ml::mlVec position;
  avatar::avatarPosGet(actor, &position);
  scene::sceneRegion_s* current = scene::sceneRegionGetRegionFlags(app::appSceneGetRegionWorkspace(avatar::avatarInstGetScene(actor)), &position, kRegionTypeActor);
  region->currentExclusionRegion = current;
  if (region->lastSafeLocked == 0) {
    bool locks = false;
    if (current != nullptr && current != region->setupExclusionRegion) {
      const uint32_t tag = scene::sceneRegionGetTag(current);
      locks = tag == 0 || tag == AsObj(actor)->tag;
    }
    if (locks) {
      region->lastSafeLocked = 1;
    } else {
      const actorBodyInst_s* body = self->body;
      if (body->_input.ignoreThisFrame == 0 && body->_input.disableCount == 0 && body->_input.disableTimer == 0.0f) {
        region->lastSafePosition = position;
      }
    }
  }
  if (self->strategy != nullptr && self->type == kTypeExcluded && region->lastSafeLocked != 0) {
    obj::objMsg_s msg;
    obj::objMsgInit(&msg, kMsgInExclusionRegion);
    SendMsg(actor, &msg);
  }
}
DETIP_NATIVE(sub_821BE1E0, actorRegionTick);

// actorRegion_Serialise(stream, region): an actor's region state (28 bytes on the guest): boundingRegion,
// setupExclusionRegion, currentExclusionRegion, lastSafePosition, lastSafeLocked.
int32_t actorRegion_Serialise(serialise::serialiseStream_s* stream, actorRegion_s* region) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(actorRegion_s)));
  serialise::RWPointer(stream, &region->boundingRegion, "boundingRegion");
  serialise::RWPointer(stream, &region->setupExclusionRegion, "setupExclusionRegion");
  serialise::RWPointer(stream, &region->currentExclusionRegion, "currentExclusionRegion");
  serialise::RWStructure(stream, &region->lastSafePosition, "lastSafePosition", kNodeVec, 1, ml::mlVec_Serialise);
  serialise::RWBool(stream, &region->lastSafeLocked, "lastSafeLocked");
  return 1;
}
DETIP_NATIVE(sub_821BE308, actorRegion_Serialise);

}  // namespace detip::native::actor
