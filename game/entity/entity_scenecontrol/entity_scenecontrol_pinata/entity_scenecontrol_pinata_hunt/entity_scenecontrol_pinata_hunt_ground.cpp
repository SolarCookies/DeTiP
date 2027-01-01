// entity_scenecontrol_pinata_hunt_ground, native: the hunt's approach on the ground, and the scare that sends the prey
// off.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_hunt.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_hunt_support.h"
#include "game/entity/entity_strategy/entity_strategy_decl_animal.h"
#include "game/entity/entity_strategy/entity_strategy_decl_move.h"
#include "game/scene/scene_misc.h"

namespace detip::native::entity::scenecontrol {

namespace {

using namespace hunt;
using Inst = entitySceneControlPinataHuntInst_s;

constexpr uint32_t kAbilityRun = 3;
constexpr uint32_t kAbilityHide = 4;
constexpr float kFlyAroundSeconds = 10.0f;  // 0x8210A9F4
constexpr float kScaredSeconds = 3.0f;      // 0x8212B3DC

constexpr const char* kTransitionScare = "supportPinataActorStateTransition_Scare";
constexpr const char* kTransitionDisappoint = "supportPinataActorStateTransition_Disappoint";

// The line of sight test of the scene's visibility tests (their checkEx) from the hunter to the prey: true when it
// sees it, and when there is no test.
bool HunterSeesPrey(Inst* inst) {
  ml::mlVec hunterPos;
  ml::mlVec preyPos;
  ml::mlVec lastClear;
  avatar::avatarPosGet(inst->hunter, &hunterPos);
  avatar::avatarPosGet(inst->prey, &preyPos);
  const scene::sceneVisibilityCheckExFunc test = scene::sceneVisibilityGetStaticWorkspace()->checkExFn;
  app::appScene_s* const scene = inst->hunter->scene;
  if (test == nullptr) {
    return true;
  }
  return test(scene, &hunterPos, &preyPos, 0, &lastClear, nullptr) != 0;
}

}  // namespace

// entityScenecontrolPinataHuntGroundUpdateApproach(inst): the hunter walks up to the prey; returns the next mode. When
// the walk ends: the prey got away (16) when the walk failed, 6 for sick prey, 3 when both fly; else, while the prey
// has not recovered, 6 when the hunter sees it and 16 when not. A recovered prey that is seen (or once the walk ended)
// gets away: a flyer flies around for 10 seconds, else it is scared off; 16. A prey that was sick and no longer is
// marks itself recovered (4 when both fly). Else the mode stays.
int32_t entityScenecontrolPinataHuntGroundUpdateApproach(entitySceneControlPinataHuntInst_s* inst) {
  entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(inst->hunter);
  actor::actorMindInst_s* const preyMind = Mind(inst->prey);
  float sickness = 0.0f;
  const int32_t sick = support::supportPinataMsg_Send_GetSick(inst->preyAvatar, &sickness);
  uint32_t result = 0;
  bool walkEnded = false;
  if (entityStrategyPinataAnimalMoveTickX(strategy, &result) != 0) {
    if (result == 0) {
      return kHuntModeOver;
    }
    if (sick != 0) {
      return kHuntModeSick;
    }
    if (inst->hunterCanFly != 0 && inst->preyCanFly != 0) {
      return kHuntModeBothFly;
    }
    if (inst->huntWillFail == 0) {
      ml::mlVec preyPos;
      avatar::avatarPosGet(inst->prey, &preyPos);
      return scene::sceneVisibilityAStarCheckFromAvatarToAvatar(inst->hunterAvatar, inst->preyAvatar, 1, nullptr, SurfaceTable(inst->hunter)) != 0 ? kHuntModeSick : kHuntModeOver;
    }
    walkEnded = true;
  }
  if (inst->huntWillFail != 0) {
    if (!HunterSeesPrey(inst) && !walkEnded) {
      return static_cast<int32_t>(inst->mode);
    }
    if (inst->preyCanFly == 0) {
      entitySceneControlPinataHuntGroundScarePrey(inst);
      return kHuntModeOver;
    }
    actor::actorMindGoalListClear(preyMind);
    AddTransition(preyMind, kTransitionScare);
    support::supportPinataActorMindGoalAdd_FlyAroundX(preyMind, kFlyAroundSeconds);
    return kHuntModeOver;
  }
  if (inst->preyWasSick != 0 && sick == 0) {
    if (inst->hunterCanFly != 0 && inst->preyCanFly != 0) {
      return kHuntModeBothFlyRecovered;
    }
    inst->huntWillFail = 1;
  }
  return static_cast<int32_t>(inst->mode);
}
DETIP_NATIVE(sub_823DF448, entityScenecontrolPinataHuntGroundUpdateApproach);

// entitySceneControlPinataHuntGroundScarePrey(inst): the hunt ends with the prey scared off: the hunter disappointed (a
// state transition, then a wait until he stands), the prey no longer hunted and free of the controller, scared away
// from the hunter's position for 3 seconds and back to its own business, its run and hide abilities given back; the
// prey is no longer the hunt's.
void entitySceneControlPinataHuntGroundScarePrey(entitySceneControlPinataHuntInst_s* inst) {
  ml::mlVec pos;
  avatar::avatarInst_s* const prey = inst->prey;
  entityStrategyPinataAnimalInst_s* const preyStrategy = AnimalStrategy(prey);
  actor::actorMindInst_s* const hunterMind = Mind(inst->hunter);
  avatar::avatarPosGet(inst->hunter, &pos);
  AddTransition(hunterMind, kTransitionDisappoint);
  AddWaitForStanding(hunterMind);
  BodyFlag(prey, kFlagHunted) = 0;
  entityStrategyPinataAnimalControllerSet(preyStrategy, nullptr);
  support::supportPinataMsg_Send_SetScared(inst->preyAvatar, &pos, inst->hunterAvatar, 1, kScaredSeconds);
  entityStrategyPinataSelectorDoSomething(preyStrategy, &preyStrategy->_selector);
  if (inst->preyAvatar != nullptr) {
    support::supportPinataMsg_Send_AbilityModify(inst->preyAvatar, kAbilityRun, 1);
    support::supportPinataMsg_Send_AbilityModify(inst->preyAvatar, kAbilityHide, 1);
  }
  inst->prey = nullptr;
  inst->preyAvatar = nullptr;
}
DETIP_NATIVE(sub_823DF660, entitySceneControlPinataHuntGroundScarePrey);

}  // namespace detip::native::entity::scenecontrol
