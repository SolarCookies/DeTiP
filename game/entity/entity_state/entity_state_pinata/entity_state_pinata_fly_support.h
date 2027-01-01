#pragma once

// entity state pinata fly, native: what the fly, fly into, fight, impact and explode states share: the ways from a
// state to its body, actor, juice and stats, the local test of an actor, the pinata body flags they set and the node
// types their serialisers save structures under.

#include <cstdint>

#include "game/actor/actor_body/actor_body_support.h"
#include "game/actor/actor_support.h"
#include "game/avatar/avatar_message_support.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_support.h"
#include "game/entity/entity_types.h"
#include "game/pinataactor/pinataactor_body/pinataactor_body_support.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_pinata_target_types.h"
#include "game/stats/stats_types.h"

namespace detip::native::entity::statepinata {

// The node types of the structures these states save (serialiseTreeNodeType_e has no names for the game's own types).
inline constexpr uint32_t kNodeButtonTransition = static_cast<uint32_t>(-24522);  // supportPinataActorStateButtonTransition_s
inline constexpr uint32_t kNodeStand = static_cast<uint32_t>(-24520);             // supportPinataActorStateStand_s
inline constexpr uint32_t kNodeAssetIdText = 1001;                                // an assetId_s kept as its text

// The bytes of an asset id's text in the state structures.
inline constexpr uint32_t kAidTextBytes = 128;

// The pinata body flags (pinataactorBody's flag bytes from +1040) these states read or set.
inline constexpr uint32_t kFlagCleared5 = 5;           // +0x415 cleared when flying starts
inline constexpr uint32_t kFlagFlying = 18;            // +0x422
inline constexpr uint32_t kFlagHovering = 22;          // +0x426
inline constexpr uint32_t kFlagFighting = 30;          // +0x42E
inline constexpr uint32_t kFlagAnimHover = 31;         // +0x42F set while the hover anim plays
inline constexpr uint32_t kFlagFightLock = 37;         // +0x435
inline constexpr uint32_t kFlagOnPathNode = 52;        // +0x444
inline constexpr uint32_t kFlagCleared56 = 56;         // +0x448 cleared when flying starts
inline constexpr uint32_t kFlagKnockedBack = 63;       // +0x44F also set while a fly state hovers
inline constexpr uint32_t kFlagCleared67 = 67;         // +0x453 cleared when flying starts
inline constexpr uint32_t kFlagGrounded = 83;          // +0x463 a flyer keeps its gravity and does not hover
inline constexpr uint32_t kFlagDizzy = 91;             // +0x46B the fight starts dizzy
inline constexpr uint32_t kFlagNoSafeLanding = 99;     // +0x473 the body is not moved to a safe spot on landing
inline constexpr uint32_t kFlagNoSafeLanding2 = 100;   // +0x474
inline constexpr uint32_t kFlagGlide = 112;            // +0x480 the fly state turns at its gliding rate
inline constexpr uint32_t kFlagArrived = 114;          // +0x482 the exploded pieces arrived
inline constexpr uint32_t kFlagHidden = 115;           // +0x483

// The disable bit a state sets in its body's target group (scenePinataTargetDisableMask_State).
inline constexpr uint8_t kTargetDisableState = 2;

// The body a state runs on, as the actor body and as the entity pinata body it is.
inline actor::actorBodyInst_s* ActorBody(actor::actorStateInst_s* state) {
  return state->body;
}

inline entityBodyPinataInst_s* PinataBody(actor::actorStateInst_s* state) {
  return EntityPinataBodyOf(state->body.get());
}

// An actor's own body (its +0x970), as the actor body and as the entity pinata body it is.
inline actor::actorBodyInst_s* ActorBodyOf(avatar::avatarInst_s* actor) {
  return actor::ActorOf(actor)->body;
}

using avatar::IsLocal;
using pinatajuice::JuiceOf;

// The actor's stats data (its pinata juice's stats unit, +0xAD0, then the unit's data), null without a unit. The
// original reads from guest address 0 on when there is none; natively a missing unit is not dereferenced here, the
// callers read through the pointer as the original does.
inline const stats::statsActorCommon_s* ActorStats(avatar::avatarInst_s* actor) {
  return stats::StatsAs<stats::statsActorCommon_s>(pinataactor::ActorStats(actor));
}

// The target group of a body with the state's disable bit set or cleared (its handle at +0x938, the handle's object,
// then the group's +0x20).
inline void SetTargetGroupDisabled(entityBodyPinataInst_s* body, bool disabled) {
  ds::dsHandleUnit_s* handle = body->targetGroup;
  if (handle == nullptr) {
    return;
  }
  auto* group = static_cast<scene::scenePinataTargetGroupUnit_s*>(handle->object.get());
  if (group == nullptr) {
    return;
  }
  const uint8_t mask = group->disableMask;
  group->disableMask = static_cast<uint8_t>(disabled ? (mask | kTargetDisableState) : (mask & ~kTargetDisableState));
}

}  // namespace detip::native::entity::statepinata
