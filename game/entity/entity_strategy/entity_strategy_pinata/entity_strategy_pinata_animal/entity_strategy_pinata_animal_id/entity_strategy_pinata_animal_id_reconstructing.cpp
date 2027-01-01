// entity_strategy_pinata_animal_id_reconstructing, native: the strategy where a smashed animal falls to pieces and puts
// itself back together (stage 1 game/entity/entity_strategy/entity_strategy_pinata/entity_strategy_pinata_animal/entity_strategy_pinata_animal_id/entity_strategy_pinata_animal_id_reconstructing.cpp).

#include <algorithm>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_feelings.h"
#include "game/entity/entity_strategy/entity_strategy_choose.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id09.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/generator2/generator2_types.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/requirements/requirements_types.h"
#include "game/scene/scene_sfx.h"
#include "game/stats/stats_types.h"
#include "game/tags/tags.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

// The pinata body's flag bytes this strategy reads (pinataactorBodyInst_s.flags, by their guest offset less 1040).
constexpr uint32_t kFlag8 = 8;               // +1048 cleared as the animal falls to pieces
constexpr uint32_t kFlag26 = 26;             // +1066 likewise
constexpr uint32_t kFlagTired = 80;          // +1120
constexpr uint32_t kFlagReformed = 93;       // +1133
constexpr uint32_t kFlagInGarden = 99;       // +1139
constexpr uint32_t kFlagLanded = 100;        // +1140
constexpr uint32_t kFlagReconstructing = 116;  // +1156

constexpr uint32_t kMsgQueryA = 624;  // answered at +4: cleared while reconstructing
constexpr uint32_t kMsgQueryB = 625;

constexpr uint32_t kSubStateExplode = 49;  // in pieces
constexpr uint32_t kSubStateReform = 151;  // putting itself back together
constexpr uint32_t kStrategyReconstructing = 1187;
constexpr int32_t kStrategyAfterReformA = 1096;
constexpr int32_t kStrategyAfterReformB = 1235;
constexpr uint32_t kStatReconstructed = 9032;

// The avatar's sound channel the reconstruction sound plays on, and the channels the reconstruction leaves alone.
constexpr uint32_t kReconstructionChannel = 7;

constexpr float kRecordTimer = 129600.0f;  // 0x82161CA0: 36 hours

// The sweets a pest drops as it falls to pieces, by its stats' sweet count index (the table at 0x820D5EF8).
constexpr uint32_t kSweetCounts[] = {0, 1, 1, 1, 1, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 0};

uint8_t* Flags(actor::actorBodyInst_s* body) {
  return pinataactor::PinataBodyOf(body)->flags;
}

// The sound channels' volumes set from the avatar's volume scale, scaled (by 0 while it is in pieces) and kept at 1
// or less (a NaN becomes 1); channels 2, 5 and 7 are left alone.
void SetChannelVolumes(avatar::avatarInst_s* actor, bool scaled) {
  for (uint32_t channel = 0; channel < avatar::kSfxChannels; ++channel) {
    if (channel == 2 || channel == 5 || channel == 7) {
      continue;
    }
    float value = actor->_sfx.volumeScale;
    if (scaled) {
      value *= 0.0f;
    }
    value = std::min(1.0f, value);
    actor->_sfx.channelData[channel].sfxUnit.runTimeVolumeScale = value;
  }
}

// A normal or hungry animal whose body's flag 80 is clear (the inlined "is rested" test).
bool IsRested(avatar::avatarInst_s* actor) {
  const uint32_t tagClass = actor->_pinata.tagClass;
  if (tagClass != 0 && tagClass != 2) {
    return false;
  }
  actor::actorBodyInst_s* body = ActorBody(actor);
  return body != nullptr && Flags(body)[kFlagTired] == 0;
}

// The stats of the animal's juice, null when it has no juice or no stats.
stats::statsCommon_s* JuiceStats(avatar::avatarInst_s* actor) {
  pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(actor);
  if (juice == nullptr || juice->statsUnit == nullptr) {
    return nullptr;
  }
  return juice->statsUnit->common;
}

}  // namespace

// entityStrategyPinataAnimalIdReconstructingRelease(strategy): the reconstruction sound stopped (unless the avatar is
// in its scene's delete list), abilities 5, 6, 3 and 4 enabled again, the body no longer reconstructing and its
// feelings cleared.
void entityStrategyPinataAnimalIdReconstructingRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  scene::sceneSfxUnit_s* unit = &actor->_sfx.channelData[kReconstructionChannel].sfxUnit;
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (scene::sceneSfxUnitIsActive(scene::appSceneGetSfxWorkspace(actor->scene), unit) != 0 && actor->deleteListNode.prevPtr == nullptr) {
    scene::sceneSfxUnitRelease(scene::appSceneGetSfxWorkspace(actor->scene), unit);
  }
  support::supportPinataMsg_Send_AbilityModify(actor, 5, 1);
  support::supportPinataMsg_Send_AbilityModify(actor, 6, 1);
  support::supportPinataMsg_Send_AbilityModify(actor, 3, 1);
  support::supportPinataMsg_Send_AbilityModify(actor, 4, 1);
  Flags(body)[kFlagReconstructing] = 0;
  entityBodyPinataAnimalFeelingsClearAll(EntityAnimalBodyOf(body));
}
DETIP_NATIVE(sub_8248A5B0, entityStrategyPinataAnimalIdReconstructingRelease);

// entityStrategyPinataAnimalIdReconstructingMessage(strategy, msg): queries 624 and 625 answered with 0.
void entityStrategyPinataAnimalIdReconstructingMessage([[maybe_unused]] entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  if (msg->id == kMsgQueryA || msg->id == kMsgQueryB) {
    pinataactor::AsWords(msg)->arg[0] = 0;
  }
}
DETIP_NATIVE(sub_8248A918, entityStrategyPinataAnimalIdReconstructingMessage);

// entityStrategyPinataAnimalIdReconstructingInit(strategy): any home visit given up, the body reconstructing; the first
// time a rested animal that is no pest and of class 0 is smashed (player stat 9032 clear) its species record's sold
// penalty timer is set to 36 hours. Abilities 5, 6, 3 and 4 are disabled, the juice's requirement memory emptied, and
// it falls to pieces.
void entityStrategyPinataAnimalIdReconstructingInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  entityStrategyPinataAnimalHomeFailX(strategy);
  entityStrategyPinataAnimalHomeStrategyChanged(strategy);
  Flags(body)[kFlagReconstructing] = 1;
  strategy->_visit.hasTriedToVisit = 1;  // set while reconstructing (meShouldAbortFlying skips its first test)
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatReconstructed, player::playerInstGetCurrentPlayer()) == 0 && IsRested(actor)) {
    const int32_t tag = actor->_pinata.tag;
    if (support::supportPinataTagIsPest(tag) == 0) {
      generator2::generator2ActivationData_s* records = scene::scenePinataGetGenerator(app::appSceneGetPinata(actor->scene))->activeList->activeData;
      if (support::supportPinataTagClassify(tag) == 0) {
        generator2::generator2ActivationData_s* record = &records[tags::SpeciesOf(tag)];
        if (record->isUsable != 0 && record != nullptr) {
          record->soldPenaltyTimer = kRecordTimer;
        }
      }
    }
  }
  Flags(body)[kFlag8] = 0;
  Flags(body)[kFlag26] = 0;
  support::supportPinataMsg_Send_AbilityModify(actor, 5, 0);
  support::supportPinataMsg_Send_AbilityModify(actor, 6, 0);
  support::supportPinataMsg_Send_AbilityModify(actor, 3, 0);
  support::supportPinataMsg_Send_AbilityModify(actor, 4, 0);
  ds::dsList_s* memory = avatar::avatarInstGetJuice(actor)->memoryRequirements->memory;
  uint8_t* first = memory->base;
  memory->listSize = 0;
  memory->top = first;
  entityStrategyPinataAnimalIdReconstructing_meSetSubState(strategy, kSubStateExplode);
}
DETIP_NATIVE(sub_8248A438, entityStrategyPinataAnimalIdReconstructingInit);

// entityStrategyPinataAnimalIdReconstructingTick(strategy): in pieces the sound channels are held at 0; once its goals
// are done an animal that landed outside the garden reforms where it is, else it reforms at a point in the garden's
// perimeter. Reformed, it is marked so and tries strategies 1096 and 1235 before picking something else.
void entityStrategyPinataAnimalIdReconstructingTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t subState = strategy->subState;
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (subState == static_cast<int32_t>(kSubStateExplode)) {
    SetChannelVolumes(actor, true);
    if (!GoalListEmpty(mind)) {
      return;
    }
    actor::actorBodyInst_s* body = ActorBody(actor);
    if (Flags(body)[kFlagInGarden] == 0 && Flags(body)[kFlagLanded] != 0) {
      avatar::avatarInst_s* bodyActor = Body(strategy)->actor;
      strategy->subState = static_cast<int32_t>(kSubStateReform);
      support::supportPinataActorExplodeReformWaitForEnd(bodyActor);
      SetChannelVolumes(actor, false);
      return;
    }
    ml::mlVec pos;
    ml::mlVec reform;
    avatar::avatarPosGet(actor, &pos);
    if (entityStrategyPinataAnimalGardenGetPosInPerimeter(actor, &pos, &reform, 0) == 0) {
      reform = pos;
    }
    support::supportPinataActorMindGoalAdd_ReformAtPositionX(ActorMind(actor), &reform);
    return;
  }
  if (subState != static_cast<int32_t>(kSubStateReform) || !GoalListEmpty(mind)) {
    return;
  }
  Flags(ActorBody(actor))[kFlagReformed] = 1;
  if (TryToDo(strategy, kStrategyAfterReformA) != 0) {
    return;
  }
  if (TryToDo(strategy, kStrategyAfterReformB) != 0) {
    return;
  }
  entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
}
DETIP_NATIVE(sub_8248A658, entityStrategyPinataAnimalIdReconstructingTick);

// entityStrategyPinataAnimalIdReconstructing_meSetSubState(strategy, subState): in pieces the animal explodes (no
// longer resident), dropping sweets unless happy meter events are held: a pest drops its stats' count of sweets, a
// tired animal or other avatar its good sweets and life sweet. The reform waits for the explode to end.
void entityStrategyPinataAnimalIdReconstructing_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  avatar::avatarInst_s* actor = Body(strategy)->actor;
  strategy->subState = static_cast<int32_t>(state);
  if (state == kSubStateReform) {
    support::supportPinataActorExplodeReformWaitForEnd(actor);
    return;
  }
  if (state != kSubStateExplode) {
    return;
  }
  const auto* params = reinterpret_cast<const ReconstructingParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyReconstructing));
  if (entityBodyPinataGetHappyMeterEventsHeld() == 0) {
    if (support::supportPinataTagIsPest(actor->_pinata.tag) != 0) {
      const uint32_t count = kSweetCounts[stats::statsCommonGetSweetCountIndex(JuiceStats(actor)) & 0xFFFFu];
      // The original also passes 0.8 and 1.4 (0x8204CCD0, 0x8212D028) in f1 and f2; the callee reads neither.
      support::meCreateItemsInsideAvatar(actor, 0, 1, nullptr, count);
    } else if (!IsRested(actor)) {
      support::supportPinataAvatarCreateGoodSweetsAndLifeSweet(actor);
    }
  }
  support::supportPinataMsg_Send_SetResident(actor, 0, 1);
  support::supportPinataActorExplodeBegin(actor, reinterpret_cast<const char*>(params->explode), 1);
}
DETIP_NATIVE(sub_8248A938, entityStrategyPinataAnimalIdReconstructing_meSetSubState);

}  // namespace detip::native::entity
