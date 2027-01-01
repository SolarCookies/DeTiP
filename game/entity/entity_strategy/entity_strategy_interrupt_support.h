#pragma once

// entity strategy, native: what the interrupt part's files share (the message, interrupt, interest, investigate
// reaction, directed and smash files): the pinata body's flag bytes by their guest offset, an avatar's juice and stats,
// its tag and tag class, and a message built and sent to an avatar.

#include <cstdint>

#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/stats/stats_types.h"
#include "game/entity/entity_strategy/entity_strategy_interrupt_scene.h"

namespace detip::native::entity::strategy {

// The pinata body's flag bytes start at +1040 (pinataactorBodyInst_s.flags); stage 1 names each by its offset in the
// body, as these helpers take it.
inline constexpr uint32_t kBodyFlagsOffset = 1040;

inline uint8_t& BodyFlag(actor::actorBodyInst_s* body, uint32_t offset) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body)->flags[offset - kBodyFlagsOffset];
}

inline pinataactor::pinataactorBodyInst_s* PinataBody(actor::actorBodyInst_s* body) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body);
}

inline entityBodyPinataAnimalInst_s* AsAnimalBody(actor::actorBodyInst_s* body) {
  return reinterpret_cast<entityBodyPinataAnimalInst_s*>(body);
}

using pinatajuice::JuiceOf;

// An avatar's stats through its juice's stats unit (pinataactorGetStats inlined), null without one.
inline const stats::statsCommon_s* Stats(const avatar::avatarInst_s* avatar) {
  const stats::statsManagerUnit_s* unit = JuiceOf(avatar)->statsUnit;
  return unit != nullptr ? static_cast<const stats::statsCommon_s*>(unit->common) : nullptr;
}

// The avatar's pinata tag and its class (avatarInst_s._pinata: 0 an animal, 2 a helper, 18 a house and so on).
inline int32_t Tag(const avatar::avatarInst_s* avatar) {
  return avatar->_pinata.tag;
}

inline int32_t TagClass(const avatar::avatarInst_s* avatar) {
  return static_cast<int32_t>(avatar->_pinata.tagClass);
}

// A message of `Msg`'s layout, its id set (objMsgInit) and its fields cleared, sent to the avatar through its class.
template <typename Msg>
inline Msg MakeMsg(uint32_t id) {
  Msg msg{};
  obj::objMsgInit(&msg.header, id);
  return msg;
}

template <typename Msg>
inline uint32_t SendTo(avatar::avatarInst_s* avatar, Msg* msg) {
  return actor::SendMsg(avatar, &msg->header);
}

// A float of a 32 bit integer as the original converts it (fcfid, then frsp).
inline float FloatOfSigned(int32_t value) {
  return static_cast<float>(value);
}

inline float FloatOfUnsigned(uint32_t value) {
  return static_cast<float>(value);
}

}  // namespace detip::native::entity::strategy
