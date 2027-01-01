// support_pinata_actor_animosity, native: whether two pinatas may take against each other, and the serialiser of the
// actor's accessory workspace that links next to it.

#include <cstdint>

#include "core/native.h"
#include "game/ds/ds_serialise.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_actor_pending.h"
#include "game/support/support_pinata_actor_support.h"
#include "game/tags/tags_save.h"

namespace detip::native::support {

using namespace pinata_actor;

namespace {

constexpr uint32_t kReactionFightBack = 1024;  // the actor reacts to the other by fighting
constexpr uint32_t kReactionAttack = 4096;     // the other reacts to the actor by attacking

constexpr uint32_t kStateNormal = 0;
constexpr uint32_t kStateHungry = 2;

}  // namespace

// supportPinataActorAccessoryWorkspace_Serialise(stream, workspace): the accessory workspace's tag (whose result the
// original does not keep) and its accessory list, each accessory by its own serialiser. Returns 1.
int32_t supportPinataActorAccessoryWorkspace_Serialise(serialise::serialiseStream_s* stream, pinataactor::pinataactorAccessories_s* workspace) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(pinataactor::pinataactorAccessories_s)));
  serialise::RWTagLeaveSuccess(stream, &workspace->tag, "tag");
  for (uint8_t* accessory = ds::dsListSerialiseInitX(stream, &workspace->list, static_cast<int32_t>(sizeof(pinataactor::pinataactorAccessory_s)), "accessoryList", 0); accessory != nullptr; accessory = ds::dsListSerialiseLoopX(stream, workspace->list, accessory)) {
    pinataactor::supportPinataActorAccessory_Serialise(stream, reinterpret_cast<pinataactor::pinataactorAccessory_s*>(accessory));
  }
  return 1;
}
DETIP_NATIVE(sub_8254E240, supportPinataActorAccessoryWorkspace_Serialise);

// supportPinataActorAnimosityIsEligable(actor, other): nonzero when the actor may come to dislike the other. Never in
// just for fun mode, nor when the actor is not in its normal state or the other is neither normal nor hungry. Both
// must be free to fight, the other must not be the actor's child, and one of them must react to the other with a
// fight.
uint32_t supportPinataActorAnimosityIsEligable(avatar::avatarInst_s* actor, avatar::avatarInst_s* other) {
  if (player::playerInstGetJustForFunFlag() != 0) {
    return 0;
  }
  const uint32_t otherState = other->_pinata.tagClass;
  if (actor->_pinata.tagClass != kStateNormal) {
    return 0;
  }
  if (otherState != kStateNormal && otherState != kStateHungry) {
    return 0;
  }
  uint32_t eligible = 1;
  if (supportPinataActorIsAvailableToFight(actor) == 0) {
    eligible = 0;
  }
  if (supportPinataActorIsAvailableToFight(other) == 0) {
    return 0;
  }
  if (supportPinataMsg_Send_IsActorMyChild(actor, other) != 0) {
    return 0;
  }
  if (supportPinataObjHasReactionTo(actor, other, kReactionFightBack) != 0) {
    return eligible;
  }
  if (supportPinataObjHasReactionTo(other, actor, kReactionAttack) != 0) {
    return eligible;
  }
  return 0;
}
DETIP_NATIVE(sub_8254E318, supportPinataActorAnimosityIsEligable);

}  // namespace detip::native::support
