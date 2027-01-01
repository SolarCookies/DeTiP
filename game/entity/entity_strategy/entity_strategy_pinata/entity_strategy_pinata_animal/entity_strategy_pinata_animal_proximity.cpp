// entity_strategy_pinata_animal_proximity, native: an animal's reactions to the avatars near it (scared, angered,
// avoiding or made happy), checked against every other avatar of the scene once every 64 frames.

#include <cstddef>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_support.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_animal.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_animal.h"
#include "game/scene/scene_obj_types.h"
#include "game/stats/stats_types.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

// The pinata body's flag bytes (pinataactorBodyInst_s.flags, from body +1040) that keep the animal from reacting.
constexpr uint32_t kBodyFlagHeld = 8;          // body +1048
constexpr uint32_t kBodyFlagBusy = 20;         // body +1060
constexpr uint32_t kBodyFlagAttached = 52;     // body +1092
constexpr uint32_t kBodyFlagInteracting = 56;  // body +1096

// The actor body flag bit of a move under control (the bit array's byte 4, bit 0x20).
constexpr uint32_t kBodyMoveControlledByte = 4;
constexpr uint8_t kBodyMoveControlledBit = 0x20;

constexpr int32_t kTagNoReactions = 385;
constexpr uint32_t kMsgIsAtHome = 532;  // +4: the answer

struct entityStrategyMsgIsAtHome_s {
  obj::objMsg_s header;
  int32_t answer;
};

// A proximity reaction (the table at 0x820E6CF8, 12 bytes each): whether it is limited to the stats' range, the
// eligibility test (actor, other, outValue) and the reaction (actor, other, value). The original calls each test with
// the actor, the other and outValue in r3, r4 and r6 (r5 is left as it was and none reads the distance it leaves in f1)
// and each reaction with the actor and the other in r3 and r4 and the value in f1; the adapters below pass each support
// function what it reads. Stage 1 passed outValue in r5, where no test looks for it.
using proximityIsEligableFunc = int32_t (*)(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, float* outValue);
using proximityReactionFunc = void (*)(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, float value);

struct proximityReaction_s {
  int32_t inRangeOnly;
  proximityIsEligableFunc isEligable;
  proximityReactionFunc reaction;
};

int32_t ScareDirectIsEligable(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, float* outValue) {
  return support::supportPinataAnimalScareDirectIsEligable(actor, other, 0, outValue);
}

int32_t ScareIndirectIsEligable(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, float* outValue) {
  return support::supportPinataAnimalScareIndirectIsEligable(actor, other, 0, outValue);
}

int32_t ScareNaturalFearIsEligable(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, float* outValue) {
  return support::supportPinataAnimalScareNaturalFearIsEligable(actor, other, 0, outValue);
}

int32_t AngerIndirectIsEligable(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, float* outValue) {
  return support::supportPinataAnimalAngerIndirectIsEligable(actor, other, 0, outValue);
}

void AngerIndirectReaction(avatar::avatarInst_s* actor, [[maybe_unused]] avatar::avatarInst_s* other, float value) {
  support::supportPinataAnimalAngerIndirectReaction(actor, value);
}

// The animosity test writes no value; the avoid reaction does not read one.
int32_t AnimosityIsEligable(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, [[maybe_unused]] float* outValue) {
  return static_cast<int32_t>(support::supportPinataActorAnimosityIsEligable(actor, other));
}

// The avoid message carries the other avatar (the table entry is supportPinataActorAvoidSendAvoidMsg itself, called with
// the other in r4), which the animal strategy takes as its rival target.
void AvoidReaction(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, [[maybe_unused]] float value) {
  support::supportPinataActorAvoidSendAvoidMsg(actor, other);
}

int32_t HappinessIndirectIsEligable(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, float* outValue) {
  return support::supportPinataAnimalHappinessIndirectIsEligable(actor, other, 0, outValue);
}

void HappinessDirectReaction(avatar::avatarInst_s* actor, [[maybe_unused]] avatar::avatarInst_s* other, float value) {
  support::supportPinataAnimalHappinessDirectReaction(actor, value);
}

// Scare direct, scare indirect, natural fear, anger indirect, animosity (avoid) and happiness.
constexpr proximityReaction_s kReactions[] = {
    {1, ScareDirectIsEligable, support::supportPinataAnimalScareDirectReaction},
    {1, ScareIndirectIsEligable, support::supportPinataAnimalScareIndirectReaction},
    {1, ScareNaturalFearIsEligable, support::supportPinataAnimalScareNaturalFearReaction},
    {1, AngerIndirectIsEligable, AngerIndirectReaction},
    {1, AnimosityIsEligable, AvoidReaction},
    {1, HappinessIndirectIsEligable, HappinessDirectReaction},
};

// The first node from node on (itself included) whose avatar is live (not in the delete list), null at the end.
ds::dsLinkedListNode_s* NextLiveNode(ds::dsLinkedListNode_s* node) {
  for (; node != nullptr; node = node->nextPtr) {
    if (avatar::avatarInstFromListNode(node)->deleteListNode.prevPtr == nullptr) {
      return node;
    }
  }
  return nullptr;
}

// The range of the actor's stats (+1296 of its stats record). Stage 1 reads it at guest address 1296 when the actor has
// no stats; natively a missing record gives 0.
float StatsRange(avatar::avatarInst_s* actor) {
  const pinatajuice::pinatajuiceInst_s* juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(static_cast<void*>(actor->_teamData));
  if (juice == nullptr || juice->statsUnit == nullptr) {
    return 0.0f;
  }
  return *stats::statsActorCommonGetRange(stats::StatsAs<stats::statsActorCommon_s>(static_cast<const stats::statsCommon_s*>(juice->statsUnit->common)));
}

}  // namespace

// entityStrategyPinataAnimalProximityTick(strategy): on the animal's frame of 64, an animal free to react (not busy,
// held, interacting, attached or under move control, available for interaction, not of tag 385) checks every other
// avatar: the first reaction it is eligible for (in range where the reaction asks for it, the other not a decoy and not
// at home) runs. Frame rate note: the checks happen once every 64 rendered frames, so more often above 30 fps.
void entityStrategyPinataAnimalProximityTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (strategy->_proximity.disabledCount != 0) {
    return;
  }
  const uint32_t frameCount = app::appSceneGetPinataSceneTick(actor->scene);
  if (((frameCount ^ strategy->_proximity.proximityTickKey) & 0x3F) != 0) {
    return;
  }
  actor::actorBodyInst_s* body = ActorBody(actor);
  const uint8_t* flags = reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body)->flags;
  if (flags[kBodyFlagBusy] != 0 || (body->_flag.bitArray.base[kBodyMoveControlledByte] & kBodyMoveControlledBit) != 0 || flags[kBodyFlagHeld] != 0 || flags[kBodyFlagInteracting] != 0 || flags[kBodyFlagAttached] != 0) {
    return;
  }
  if (support::supportPinataMsg_Send_IsAvailableForInteraction(actor) == 0 || actor->_pinata.tag == kTagNoReactions) {
    return;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  const float range = StatsRange(actor);
  const float rangeSqr = range * range;
  scene::sceneObjWorkspace_s* objects = app::appSceneGetObj(actor->scene);
  for (ds::dsLinkedListNode_s* node = NextLiveNode(objects->avatarListSentinel.nextPtr); node != nullptr; node = NextLiveNode(node->nextPtr)) {
    avatar::avatarInst_s* other = avatar::avatarInstFromListNode(node);
    if (other == actor) {
      continue;
    }
    const float distanceSqr = avatar::avatarPosGetDistanceToAvatarSqr(actor, other);
    for (const proximityReaction_s& reaction : kReactions) {
      if (support::supportPinataObjIsDecoy(other) != 0) {
        continue;
      }
      if (reaction.inRangeOnly != 0 && distanceSqr > rangeSqr) {
        continue;
      }
      // Retail quirk: the answer word is not cleared before the message is sent; natively it starts at 0.
      entityStrategyMsgIsAtHome_s msg{};
      obj::objMsgInit(&msg.header, kMsgIsAtHome);
      actor::SendMsg(other, &msg.header);
      if (msg.answer != 0) {
        continue;
      }
      float value = 0.0f;
      if (reaction.isEligable(actor, other, &value) == 0) {
        continue;
      }
      reaction.reaction(actor, other, value);
      break;
    }
  }
}
DETIP_NATIVE(sub_824AFAB8, entityStrategyPinataAnimalProximityTick);

}  // namespace detip::native::entity
