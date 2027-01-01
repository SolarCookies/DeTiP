#pragma once

// support_avatar, native: what the support_avatar files share: the actor body an avatar has (its actor part's body,
// guest +0x970) as the pinata body it is in the game, and room for a message built in place. The helpers live in
// support::avatar_support so they cannot collide with another support group's.

#include <cstdint>

#include "game/actor/actor_types.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/entity/entity_body_types.h"
#include "game/fx/fx_types.h"
#include "game/obj/obj.h"

namespace detip::native::support::avatar_support {

// The actor's own part of an avatar (guest +0x960) and its body (+0x970). The original reads it without asking whether
// the avatar is an actor.
inline actor::actorInst_s* ActorPartOf(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<actor::actorInst_s*>(reinterpret_cast<uint8_t*>(avatar) + entity::avatar_support::AvatarPartOffset<actor::actorInst_s>());
}

inline entity::entityBodyPinataInst_s* PinataBodyOf(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<entity::entityBodyPinataInst_s*>(ActorPartOf(avatar)->body.get());
}

// The emitter an effect handle names in a scene's effect workspace (the list in bits 8 to 15, the slot in bits 0 to 7)
// marked to be deleted once it is done (its flags at +0x20 or'd with 8), as the support files do once an asset made one.
inline void FlagEmitterDeleteWhenDone(const fx::fxNextGenSceneWorkspace_s* workspace, int32_t handle) {
  const uint32_t list = static_cast<uint32_t>(handle >> 8) & 0xFFu;
  const uint32_t slot = static_cast<uint32_t>(handle) & 0xFFu;
  fx::fxNextGenEmitter_s* emitter = workspace->lists[list]->slots[slot];
  emitter->flags |= fx::kEmitterDeleteWhenDone;
}

// Room for a message built in place, as the original builds one on its frame: objMsgInit clears the bytes its id's size
// gives, which may be more than the native struct of the message holds.
struct MsgStorage_s {
  alignas(16) uint8_t bytes[256];
};

// A message of type Msg (an objMsg_s head and its own fields) built in storage with objMsgInit.
template <typename Msg>
inline Msg* NewMsg(MsgStorage_s& storage, uint32_t id) {
  static_assert(sizeof(Msg) <= sizeof(MsgStorage_s::bytes));
  Msg* msg = reinterpret_cast<Msg*>(storage.bytes);
  obj::objMsgInit(&msg->head, id);
  return msg;
}

}  // namespace detip::native::support::avatar_support
