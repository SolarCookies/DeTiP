#pragma once

// entity strategy, native: helpers the id10 part's strategy files share (to be gathered into entity_strategy_support.h
// when the module is done): the pinata body's flag bytes by their guest offset, the smash release the smashing
// strategies inline, and the message layouts they read.

#include <cstdint>

#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_support.h"
#include "game/asset/asset.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_inst.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_seedos_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_stork_types.h"
#include "game/entity/entity_strategy/entity_strategy_choose.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id10.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/obj/obj_types.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/stats/stats_types.h"

namespace detip::native::entity::strategy {

// The pinata body's flag bytes (pinataactorBodyInst_s.flags, guest +1040 on) by the guest offset stage 1 names them by.
inline constexpr uint32_t kBodyFlagsOffset = 1040;

inline uint8_t& BodyFlag(actor::actorBodyInst_s* body, uint32_t guestOffset) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body)->flags[guestOffset - kBodyFlagsOffset];
}

// The player whose seed generator picks Seedos's seeds: the tutorial's player in a tutorial or just for fun when it
// has one, else the local player.
inline player::playerInst_s* SeedPlayer() {
  if ((player::playerInstGetTutorialFlag() != 0 || player::playerInstGetJustForFunFlag() != 0) && player::playerInstGetTutorialPlayer() != nullptr) {
    return player::playerInstGetTutorialPlayer();
  }
  return player::playerInstGetLocalPlayer();
}

// The garden's Seedos scene control (the garden's +19224).
inline scenecontrol::entitySceneControlPinataSeedosInst_s* SeedosOf(const garden::gardenMain_s* garden) {
  return reinterpret_cast<scenecontrol::entitySceneControlPinataSeedosInst_s*>(garden::gardenMainGetSeedosController(garden));
}

// The mind's surface costs adjusted (support2's AdjustSurfaceCosts as stage 1 inlines it): reluctant surfaces as the
// mind has them, boundaries crossed or not as asked, the exterior crossed by an animal or kind 2 avatar whose body's
// +1120 flag is clear (the inlined "is tired" test of the mind's own actor; any other is tired).
inline void AdjustSurfaceCosts(actor::actorMindInst_s* mind, uint32_t crossBoundary) {
  avatar::avatarInst_s* actor = mind->actor;
  const uint32_t kind = actor->_pinata.tagClass;
  uint32_t tired = 1;
  if ((kind == 0 || kind == 2) && ActorBody(actor) != nullptr) {
    tired = BodyFlag(ActorBody(actor), 1120);
  }
  auto* animalMind = reinterpret_cast<entityMindPinataAnimalInst_s*>(mind);
  entityMindPinataAnimal_meAdjustSurfaceCosts(animalMind, animalMind->willCrossReluctantSurfaces, crossBoundary, tired == 0 ? 1u : 0u);
}

// The actor's position (avatarPosGet).
inline ml::mlVec AvatarPos(const avatar::avatarInst_s* avatar) {
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  return pos;
}

// Leaving a smash: the opponent asked for (the answer is dropped), the smash marked released and its assets freed.
inline void ReleaseSmash(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor) {
  support::supportPinataMsg_Send_GetOpponent(actor);
  strategy->_smash.mode = 4;
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&strategy->_smash.loadUnit.unit);
}

// A message about an avatar, at +4 (a yoink 160, a removal 316 and 317 and others).
struct MsgAvatar_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
};

// Message 11: an action done to the actor; its action's kind at +8 is the goal or anim event (actor_strategy_types.h).
using MsgAction_s = actor::actorStrategyMsgAction_s;

}  // namespace detip::native::entity::strategy

// The helpers of the strategy files sleep to storkdeliveregg, in a namespace of their own so they never meet the other
// parts' helpers of the same name.
namespace detip::native::entity::strategy::id10 {

using entity::TryToDo;
using entity::DoSomething;

// The stats of the actor's own juice (its stats unit, guest actor +0xAD0, whose +0 the strategies read as the owner
// record), null without a unit.
inline stats::statsActorCommon_s* ActorStats(avatar::avatarInst_s* actor) {
  return stats::StatsAs<stats::statsActorCommon_s>(pinataactor::OwnJuiceStats(actor));
}

// The rested test the strategies inline: an animal or kind 2 avatar with a body whose +1120 flag is clear.
inline bool IsRested(avatar::avatarInst_s* actor) {
  const uint32_t kind = actor->_pinata.tagClass;
  actor::actorBodyInst_s* body = ActorBody(actor);
  return (kind == 0 || kind == 2) && body != nullptr && BodyFlag(body, 1120) == 0;
}

// The garden's stork scene control.
inline scenecontrol::entitySceneControlPinataStorkInst_s* StorkOf(garden::gardenMain_s* garden) {
  return *garden::gardenMainGetStorkController(garden);
}

// A land anywhere goal (43): in the fly region, giving up after timeOut seconds, not only after a failed goal and not
// onto reluctant surfaces.
inline actor::actorMindGoal_s* AddLandAnywhere(actor::actorMindInst_s* mind, int32_t region, float timeOut) {
  actor::actorMindGoal_s* goal = AddGoal(mind, actor::actorMindGoalId_LandAnywhere);
  actor::actorMindGoal_LandAnywhere_Extra_s& extra = GoalAs<actor::actorMindGoal_LandAnywhere_s>(goal)->extra;
  extra.runOnlyIfLastGoalFailed = 0;
  extra.canLandOnReluctantSurface = 0;
  extra._common.flyRegion = region;
  extra.timeOutTimer = timeOut;
  return goal;
}

// A climb around goal (20) on the actor's path or target: its directions as given, no stop times.
inline actor::actorMindGoal_s* AddClimbAround(actor::actorMindInst_s* mind, int32_t direction, int32_t postEscapeDirection) {
  actor::actorMindGoal_s* goal = AddGoal(mind, actor::actorMindGoalId_ClimbAround);
  actor::actorMindGoal_ClimbAround_Extra_s& extra = GoalAs<actor::actorMindGoal_ClimbAround_s>(goal)->extra;
  extra.direction = direction;
  extra.postEscapeDirection = postEscapeDirection;
  extra.stopMinTime = 0.0f;
  extra.stopMaxTime = 0.0f;
  return goal;
}

}  // namespace detip::native::entity::strategy::id10
