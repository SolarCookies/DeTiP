// entity mind pinata animal releasegoal, native (stage 1 game/entity/entity_mind/entity_mind_pinata/
// entity_mind_pinata_animal/entity_mind_pinata_animal_releasegoal.cpp): the end of an animal mind's goal: the land
// targets, handles and memory it held let go, then the basic pinata mind's release.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_releasegoal.h"

#include "core/native.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/ds/ds_handle.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_inst.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/scene/scene_pinata_target.h"

namespace detip::native::entity {

namespace {

using namespace actor;

// The goal's target handle released (dsHandleCompare, the beta's name for the release) through the handle workspace
// of the scene's pinata targets.
void ReleaseHandle(scene::scenePinataTargetWorkspace_s* targets, Ptr<ds::dsHandleUnit_s>* field) {
  ds::dsHandleUnit_s* handle = *field;
  ds::dsHandleCompare(targets->handleWorkspace, &handle);
  *field = handle;
}

// A landing goal's land circle let go: the body's land target too when it is the same, then unregistered from the
// body's personal target group, and the goal's target handle released.
void ReleaseLandCircle(actorMindInst_s* mind, actorMindGoal_LandAtTarget_Extra_s* extra, actorMindGoal_LandAtPoint_Runtime_s* runtime) {
  avatar::avatarInst_s* const actor = mind->actor;
  app::appScene_s* const scene = actor->scene;
  entityBodyPinataInst_s* const body = EntityPinataBodyOf(ActorPart(actor)->body.get());
  scene::scenePinataTargetWorkspace_s* const targets = &PinataGame(scene)->targets;
  ds::dsHandleUnit_s* const group = body->personalTargetGroup;
  scene::scenePinataTargetHandle_s* const circle = &runtime->pointHandle;
  if (*circle != nullptr) {
    app::appScene_s* const bodyScene = body->pinataBody.actorBody.actor->scene;
    if (bodyScene != nullptr) {
      scenePinataTargetGroupHandleValidate(&PinataGame(bodyScene)->targets, &body->landTarget);  // entityBodyPinataGetLandTarget
    }
    if (*circle == body->landTarget) {
      const scene::scenePinataTargetHandle_s none = nullptr;
      entityBodyPinataSetLandTarget(body, &none);
    }
    const scene::scenePinataTargetHandle_s groupHandle = group;
    const scene::scenePinataTargetHandle_s targetHandle = *circle;
    scene::scenePinataTargetGroupUnregisterTarget(targets, &groupHandle, &targetHandle);
  }
  ReleaseHandle(targets, &extra->handle);
}

}  // namespace

// _entityMindPinataAnimalReleaseGoal(mind, goal): a fly to destination or land at point goal lets go of its land
// circle (the body's land target too, when it is the same) and unregisters it, then releases its target handle; a land
// at target goal releases its handle; a land anywhere goal that made the animal cross reluctant surfaces stops it; a
// meander goal frees its path. Then the basic pinata mind's release.
void _entityMindPinataAnimalReleaseGoal(actorMindInst_s* mind, actorMindGoal_s* goal) {
  switch (goal->id) {
    case actorMindGoalId_FlyToDestination: {
      auto* const fly = reinterpret_cast<actorMindGoal_FlyToDestination_s*>(goal);
      ReleaseLandCircle(mind, &fly->extra._landAtTarget, &fly->runtime);
      break;
    }
    case actorMindGoalId_LandAtPoint: {
      auto* const land = reinterpret_cast<actorMindGoal_LandAtPoint_s*>(goal);
      ReleaseLandCircle(mind, &land->extra._landAtTarget, &land->runtime);
      break;
    }
    case actorMindGoalId_LandAtTarget: {
      auto* const land = reinterpret_cast<actorMindGoal_LandAtTarget_s*>(goal);
      ReleaseHandle(&PinataGame(mind->actor->scene)->targets, &land->extra.handle);
      break;
    }
    case actorMindGoalId_LandAnywhere: {
      auto* const land = reinterpret_cast<actorMindGoal_LandAnywhere_s*>(goal);
      if (land->extra.canLandOnReluctantSurface != 0 && land->runtime.wasPreparedToCrossReluctant == 0) {
        entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(EntityAnimalMindOf(mind), 0);
      }
      break;
    }
    case actorMindGoalId_MeanderToDestination: {
      auto* const meander = reinterpret_cast<actorMindGoal_MeanderToDestination_s*>(goal);
      ds::dsList_s* const path = meander->runtime.path;
      if (path != nullptr) {
        gl::glMemFree(path);
        meander->runtime.path = nullptr;
      }
      break;
    }
    default:
      break;
  }
  _entityMindPinataBasicReleaseGoal(mind, goal);
}
DETIP_NATIVE(sub_82398760, _entityMindPinataAnimalReleaseGoal);

}  // namespace detip::native::entity
