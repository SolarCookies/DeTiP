// entity_mind_pincam_initialisegoal, native: the start of a pincam goal: the camera move state, and the avatar the goal
// looks at hidden or made the line of sight target.

#include "game/entity/entity_mind/entity_mind_pincam/entity_mind_pincam_initialisegoal.h"

#include "core/native.h"
#include "game/actor/actor_body.h"
#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_body/entity_body_pincam_support.h"
#include "game/entity/entity_pincam_types.h"

namespace detip::native::entity {

namespace {

constexpr uint32_t kStatusProcessing = 1;
constexpr uint32_t kStatusRunning = 2;
constexpr uint32_t kStateIdCameraMove = 4;  // actorBodyStateId_CameraMove

}  // namespace

// _entityMindPincamInitialiseGoal(mind, goal): the actor mind's start of the goal, then (while it is processing) the
// body's camera move state (actorBodyStateSetState, inlined), the head camera's avatar hidden and the bouncer board,
// bounded and totem cameras' avatar (goals 4, 5 and 11) made the line of sight target. Returns the status: processing
// goes on as 2.
uint32_t _entityMindPincamInitialiseGoal(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal) {
  actor::actorBodyInst_s* body = pincam::BodyOf(mind->actor);
  entityBodyPincamInst_s* pincam = EntityPincamBodyOf(body);
  mind->_goal.lastExitStatus = kStatusProcessing;
  const uint32_t status = actor::_actorMindInitialiseGoal(mind, goal);
  if (static_cast<int32_t>(status) != static_cast<int32_t>(kStatusProcessing)) {
    return status;
  }
  if (body->_state.table.entries != nullptr) {
    actor::actorBodyStateTableEntry_s* entry = actor::actorBodyStateTableFindEntry(&body->_state.table, kStateIdCameraMove);
    if (entry != nullptr) {
      actor::meSetStateFromPtr(body, entry, kStateIdCameraMove);
    }
  }
  switch (goal->id) {
    case actor::actorMindGoalId_AvatarCamAttachedToHead: {
      avatar::avatarInst_s* avatar = reinterpret_cast<actor::actorMindGoal_AvatarCamAttachedToHead_s*>(goal)->extra.avatar;
      ++avatar->_draw.hide;
      break;
    }
    case actor::actorMindGoalId_AvatarCamBouncerBoardCam:
      pincam->lineOfSight.target = reinterpret_cast<actor::actorMindGoal_AvatarCamBouncerBoardCam_s*>(goal)->extra.focalAvatar;
      break;
    case actor::actorMindGoalId_AvatarCamBoundedCam:
      pincam->lineOfSight.target = reinterpret_cast<actor::actorMindGoal_AvatarCamBoundedCam_s*>(goal)->extra.focalAvatar;
      break;
    case actor::actorMindGoalId_AvatarCamTotemCam:
      pincam->lineOfSight.target = reinterpret_cast<actor::actorMindGoal_AvatarCamTotemCam_s*>(goal)->extra.focalAvatar;
      break;
    default:
      break;
  }
  return kStatusRunning;
}
DETIP_NATIVE(sub_823A0230, _entityMindPincamInitialiseGoal);

}  // namespace detip::native::entity
