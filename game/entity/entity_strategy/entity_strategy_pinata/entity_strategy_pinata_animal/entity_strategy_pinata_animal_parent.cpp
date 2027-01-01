// entity_strategy_pinata_animal_parent, native: a baby animal's parent: the tick that picks the parent to stay near
// (the closest in range with the most babies) and drops it once out of range, and the questions the strategies ask it.

#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_list.h"
#include "game/entity/entity_strategy/entity_strategy_pending_animal.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats_types.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kBodyFlagNearParent = 66;  // body +1106: the parent answered that it is with its baby
constexpr uint32_t kBodyFlagIsNotPest = 80;   // body +1120

constexpr uint32_t kRelationshipParent = 3;
constexpr uint32_t kMsgWithBaby = 526;  // +4: the answer
constexpr uint32_t kMsgIsAtHome = 532;  // +4: the answer
constexpr uint32_t kMsgIsMating = 534;  // +4 the parent itself, +8: the answer

struct entityStrategyMsgAnswer_s {
  obj::objMsg_s header;
  int32_t answer;
};

struct entityStrategyMsgIsMating_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> parent;
  int32_t answer;
};

pinataactor::pinataactorBodyInst_s* PinataBody(actor::actorBodyInst_s* body) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body);
}

// The parent range of the actor's stats (+1296 of its stats record). Stage 1 reads it at guest address 1296 when the
// actor has no stats; natively a missing record gives 0.
float ParentRange(avatar::avatarInst_s* actor) {
  const pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(actor);
  if (juice == nullptr || juice->statsUnit == nullptr) {
    return 0.0f;
  }
  return *stats::statsActorCommonGetRange(stats::StatsAs<stats::statsActorCommon_s>(static_cast<const stats::statsCommon_s*>(juice->statsUnit->common)));
}

// A question asked of the parent: its answer word. Retail quirk: the answer of message 532 is not cleared before the
// message is sent; natively it starts at 0.
uint32_t AskParent(avatar::avatarInst_s* parent, uint32_t id) {
  if (id == kMsgIsMating) {
    entityStrategyMsgIsMating_s msg{};
    obj::objMsgInit(&msg.header, id);
    msg.parent = parent;
    msg.answer = 0;
    actor::SendMsg(parent, &msg.header);
    return static_cast<uint32_t>(msg.answer);
  }
  entityStrategyMsgAnswer_s msg{};
  obj::objMsgInit(&msg.header, id);
  if (id == kMsgWithBaby) {
    msg.answer = 0;
  }
  actor::SendMsg(parent, &msg.header);
  return static_cast<uint32_t>(msg.answer);
}

}  // namespace

// entityStrategyPinataAnimalParentTick(strategy): without a parent, the closest one in range (an animal that is not a
// pest) with the most babies is picked from the actor's parent relationships. With one, it is dropped once out of range
// (unless that is switched off); in range, the body notes whether the parent says it is with its baby.
void entityStrategyPinataAnimalParentTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  pinataactor::pinataactorBodyInst_s* body = PinataBody(ActorBody(actor));
  body->flags[kBodyFlagNearParent] = 0;
  avatar::avatarInst_s* parent = strategy->_parent.currentParent;
  if (parent == nullptr) {
    pinatajuice::pinatajuiceRelationQuery_s query{kRelationshipParent, 0, nullptr};
    ds::dsListIterateAll(pinatajuice::JuiceOf(actor)->juiceRelations.units, pinatajuice::meCountById, &query);
    const int32_t count = static_cast<int32_t>(query.result);
    const float range = ParentRange(actor);
    int32_t most = -1;
    for (int32_t i = 0; i < count; ++i) {
      avatar::avatarInst_s* candidate = pinatajuice::pinatajuiceGetActorFromRelationship(pinatajuice::JuiceOf(actor), kRelationshipParent, i);
      if (candidate->scene == nullptr) {
        continue;
      }
      const int32_t type = static_cast<int32_t>(candidate->_pinata.tagClass);
      if (type == 0 || type == 2) {
        actor::actorBodyInst_s* candidateBody = ActorBody(candidate);
        if (candidateBody != nullptr && PinataBody(candidateBody)->flags[kBodyFlagIsNotPest] == 0) {
          continue;
        }
      }
      const int32_t babies = support::supportPinataMsg_Send_GetBabyCount(candidate);
      const float distance = avatar::avatarPosGetDistanceToAvatar(actor, candidate);
      if (distance < range && babies > most) {
        strategy->_parent.currentParent = candidate;
        most = babies;
      }
    }
    return;
  }
  if (strategy->_parent.disableVoidTick != 0) {
    return;
  }
  const float range = ParentRange(actor);
  const float distance = avatar::avatarPosGetDistanceToAvatar(actor, parent);
  if (!(distance < range)) {
    strategy->_parent.currentParent = nullptr;
    return;
  }
  entityStrategyMsgAnswer_s msg{};
  obj::objMsgInit(&msg.header, kMsgWithBaby);
  msg.answer = 0;
  actor::SendMsg(parent, &msg.header);
  if (msg.answer != 0) {
    body->flags[kBodyFlagNearParent] = 1;
  }
}
DETIP_NATIVE(sub_824AF518, entityStrategyPinataAnimalParentTick);

// entityStrategyPinataAnimalParentIsAtHome(strategy): the parent's answer to message 532, 0 without a parent.
uint32_t entityStrategyPinataAnimalParentIsAtHome(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* parent = strategy->_parent.currentParent;
  if (parent == nullptr) {
    return 0;
  }
  return AskParent(parent, kMsgIsAtHome);
}
DETIP_NATIVE(sub_824AF6D8, entityStrategyPinataAnimalParentIsAtHome);

// entityStrategyPinataAnimalParentIsMating(strategy): the parent's answer to message 534, 0 without a parent.
uint32_t entityStrategyPinataAnimalParentIsMating(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* parent = strategy->_parent.currentParent;
  if (parent == nullptr) {
    return 0;
  }
  return AskParent(parent, kMsgIsMating);
}
DETIP_NATIVE(sub_824AF748, entityStrategyPinataAnimalParentIsMating);

// entityStrategyPinataAnimalParentIsWithBaby(strategy) (name proposed, IDA sub_824AF7C8): the parent's answer to
// message 526, the one the tick notes in the body, 0 without a parent.
uint32_t entityStrategyPinataAnimalParentIsWithBaby(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* parent = strategy->_parent.currentParent;
  if (parent == nullptr) {
    return 0;
  }
  return AskParent(parent, kMsgWithBaby);
}
DETIP_NATIVE(sub_824AF7C8, entityStrategyPinataAnimalParentIsWithBaby);

// entityStrategyPinataAnimalParent_Serialise(stream, parent): parentAngle, currentParent, disableVoidTick (12 bytes).
int32_t entityStrategyPinataAnimalParent_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalParent_s* parent) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entityStrategyPinataAnimalParent_s));
  serialise::RWFloat(stream, &parent->parentAngle, "parentAngle");
  serialise::RWPointer(stream, &parent->currentParent, "currentParent");
  serialise::RWBool(stream, &parent->disableVoidTick, "disableVoidTick");
  return 1;
}
DETIP_NATIVE(sub_824AF840, entityStrategyPinataAnimalParent_Serialise);

}  // namespace detip::native::entity
