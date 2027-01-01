#pragma once

// entity strategy, native: helpers the id11 part's strategy files share besides entity_strategy_support.h (to be
// gathered into it when the module is done): the pinata body's flag bytes by their guest offset, the actor's juice,
// scene and garden, the message send the strategies inline, the timer count down and the tags they test.

#include <cstdint>

#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id11.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_types.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/tags/ruffian_tags.h"

namespace detip::native::entity::strategy {

// The pinata body's flag bytes (pinataactorBodyInst_s.flags, guest +1040 on), by the guest offset stage 1 names them.
inline constexpr uint32_t kPinataBodyFlagsOffset = 1040;

inline pinataactor::pinataactorBodyInst_s* PinataBody(actor::actorBodyInst_s* body) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body);
}

inline uint8_t& PinataBodyFlag(actor::actorBodyInst_s* body, uint32_t guestOffset) {
  return PinataBody(body)->flags[guestOffset - kPinataBodyFlagsOffset];
}

inline uint8_t& PinataBodyFlag(avatar::avatarInst_s* actor, uint32_t guestOffset) {
  return PinataBodyFlag(ActorBody(actor), guestOffset);
}

// The body's size: its actor's scale (avatar +184, the scale's z) times the body's radius (+1012).
inline float BodySize(actor::actorBodyInst_s* body) {
  return static_cast<avatar::avatarInst_s*>(body->actor)->scale.z * body->radius;
}

using pinatajuice::JuiceOf;

inline app::appScene_s* AvatarScene(avatar::avatarInst_s* avatar) {
  return avatar->scene;
}

// The garden of the avatar's scene (the pinata workspace +2276 of the scene's +18944).
inline garden::gardenMain_s* AvatarGarden(avatar::avatarInst_s* avatar) {
  return app::appSceneGetGarden(AvatarScene(avatar));
}

// A message sent to an avatar through its class's message slot.
inline void SendToAvatar(avatar::avatarInst_s* avatar, obj::objMsg_s* msg) {
  actor::SendMsg(avatar, msg);
}

// The "is rested" test the strategies inline: a normal or hungry avatar (tag class 0 or 2) whose body's +1120 flag is
// clear.
inline bool IsRested(avatar::avatarInst_s* actor) {
  const int32_t type = static_cast<int32_t>(actor->_pinata.tagClass);
  actor::actorBodyInst_s* body = ActorBody(actor);
  return (type == 0 || type == 2) && body != nullptr && PinataBodyFlag(body, 1120) == 0;
}

using tags::IsRuffianTag;

// A timer counted down by an avatar's step, never below zero; left alone while all its bits are clear (the original
// tests the word). Whether it just reached zero.
inline bool CountDownTo0(float* timer, const avatar::avatarInst_s* avatar) {
  if (*reinterpret_cast<const uint32_t*>(timer) == 0) {
    return false;
  }
  const float left = *timer - avatar->_timer.secs;
  const float counted = -left >= 0.0f ? 0.0f : left;
  *timer = counted;
  return counted == 0.0f;
}

// objMsg_e 11: an action done to the actor; its action's kind (a half word at +8 of the action at +12).
struct entityMsgAction_s {
  obj::objMsg_s header;
  uint8_t unknown_04[8];
  Ptr<const actor::actorStrategyActionData_s> action;  // +0x0C
};

inline constexpr uint32_t kMsgAction = 11;
inline constexpr uint32_t kMsgYoinkA = 160;
inline constexpr uint32_t kMsgYoinkB = 316;
inline constexpr uint32_t kMsgYoinkC = 317;

}  // namespace detip::native::entity::strategy
