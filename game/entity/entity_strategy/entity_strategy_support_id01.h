#pragma once

// entity strategy, native: helpers the id01 part's strategy files share besides entity_strategy_support.h (gathered
// into it when the module is done): the pinata body's flag bytes by their guest offset, the actor's juice and stats
// records, the random draw the strategies inline and the messages several strategies send.

#include <cstdint>

#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_strategy/entity_strategy_choose.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id01.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/stats/stats_types.h"

namespace detip::native::entity::strategy {

// Dastardos' tag (supportPinataTag_e).
inline constexpr int32_t kTagDastardos = 402;

// The pinata body's flag bytes start at body +1040 (pinataactorBodyInst_s flags); stage 1 names each by its offset.
inline constexpr uint32_t kBodyFlagsOffset = 1040;

inline uint8_t& BodyFlag(actor::actorBodyInst_s* body, uint32_t offset) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body)->flags[offset - kBodyFlagsOffset];
}

inline uint8_t& BodyFlag(avatar::avatarInst_s* actor, uint32_t offset) {
  return BodyFlag(ActorBody(actor), offset);
}

using pinatajuice::JuiceOf;

inline stats::statsActorCommon_s* ActorStats(avatar::avatarInst_s* actor) {
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  if (juice == nullptr || juice->statsUnit == nullptr) {
    return nullptr;
  }
  return stats::StatsAs<stats::statsActorCommon_s>(static_cast<stats::statsCommon_s*>(juice->statsUnit->common));
}

using ml::RandomUnit;

// objMsg_e 517: an emotion set on the avatar ({emotion, amount}).
struct entityMsgSetEmotion_s {
  obj::objMsg_s header;
  uint32_t emotion;  // +0x04
  int32_t amount;    // +0x08
};

inline constexpr uint32_t kMsgSetEmotion = 517;

using entity::DoSomething;
using entity::TryToDo;

// A message to an avatar through its class.
inline uint32_t SendToAvatar(avatar::avatarInst_s* avatar, obj::objMsg_s* msg) {
  return actor::SendMsg(avatar, msg);
}

}  // namespace detip::native::entity::strategy

namespace detip::native::entity {

// meIsHouseBlockAcceptable(context, block) (sub_82442C28, entity_strategy_pinata_animal_id_build.cpp): meFindClose's
// extra test of a house block not yet taken. The context is the search's extra value, which the test never reads.
int32_t meIsHouseBlockAcceptable(void* context, avatar::avatarInst_s* block);

}  // namespace detip::native::entity
