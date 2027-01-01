// entity_mind_pincam_achievegoal, native: the pincam mind's goals, each run by its camera goal.

#include "game/entity/entity_mind/entity_mind_pincam/entity_mind_pincam_achievegoal.h"

#include "core/native.h"
#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/entity/entity_mind/entity_mind_pincam/entity_mind_pincam_goal/entity_mind_pincam_goal_avatarcam.h"
#include "game/entity/entity_pincam_types.h"

namespace detip::native::entity {

namespace {

// The goal as the camera goal structure of its id.
template <typename Goal>
Goal* As(actor::actorMindGoal_s* goal) {
  return reinterpret_cast<Goal*>(goal);
}

}  // namespace

// _entityMindPincamAchieveGoal(mind, goal): the camera goal of the goal's id (the focal actor, head, bouncer board
// sweep, bounded, couch social, fight, frame avatar follow, static position, totem and shot cameras), the actor mind's
// for any other.
uint32_t _entityMindPincamAchieveGoal(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal) {
  entityMindPincamInst_s* pincam = EntityPincamMindOf(mind);
  switch (goal->id) {
    case actor::actorMindGoalId_AvatarCamAttachedToFocalActor:
      return entityMindPincamGoalAvatarCam(pincam, As<actor::actorMindGoal_AvatarCamAttachedToFocalActor_s>(goal));
    case actor::actorMindGoalId_AvatarCamAttachedToHead:
      return entityMindPincamGoalAvatarHeadCam(pincam, As<actor::actorMindGoal_AvatarCamAttachedToHead_s>(goal));
    case actor::actorMindGoalId_AvatarCamBouncerBoardCam:
      return entityMindPincamGoalSweepCam(pincam, As<actor::actorMindGoal_AvatarCamBouncerBoardCam_s>(goal));
    case actor::actorMindGoalId_AvatarCamBoundedCam:
      return entityMindPincamGoalBoundedCam(pincam, As<actor::actorMindGoal_AvatarCamBoundedCam_s>(goal));
    case actor::actorMindGoalId_AvatarCamCouchSocial:
      return entityMindPincamGoalCouchSocial(pincam, As<actor::actorMindGoal_AvatarCamCouchSocial_s>(goal));
    case actor::actorMindGoalId_AvatarCamFight:
      return entityMindPincamGoalFightCam(pincam, As<actor::actorMindGoal_AvatarCamFight_s>(goal));
    case actor::actorMindGoalId_AvatarCamFrameAvatar:
      return entityMindPincamGoalFollowCam(pincam, As<actor::actorMindGoal_AvatarCamFrameAvatar_s>(goal));
    case actor::actorMindGoalId_AvatarCamStaticPosition:
      return entityMindPincamGoalFixedCam(pincam, As<actor::actorMindGoal_AvatarCamStaticPosition_s>(goal));
    case actor::actorMindGoalId_AvatarCamTotemCam:
      return entityMindPincamGoalTotemCam(pincam, As<actor::actorMindGoal_AvatarCamTotemCam_s>(goal));
    case actor::actorMindGoalId_CameraShot:
      return entityMindPincamGoalCameraShot(pincam, As<actor::actorMindGoal_CameraShot_s>(goal));
    default:
      return actor::_actorMindAchieveGoal(mind, goal);
  }
}
DETIP_NATIVE(sub_8239C250, _entityMindPincamAchieveGoal);

}  // namespace detip::native::entity
