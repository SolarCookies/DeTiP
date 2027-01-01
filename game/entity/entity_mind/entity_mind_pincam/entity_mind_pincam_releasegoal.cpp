// entity_mind_pincam_releasegoal, native: the end of a pincam goal: the head camera's avatar shown again and the line of
// sight target cleared.

#include "game/entity/entity_mind/entity_mind_pincam/entity_mind_pincam_releasegoal.h"

#include "core/native.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_body/entity_body_pincam_support.h"
#include "game/entity/entity_pincam_types.h"

namespace detip::native::entity {

// _entityMindPincamReleaseGoal(mind, goal): the head camera's avatar shown again (avatarDrawHide, inlined: its hide
// count lowered while above 0), the bouncer board, bounded and totem cameras' (goals 4, 5 and 11) line of sight target
// cleared (the actor mind's release does nothing here).
void _entityMindPincamReleaseGoal(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal) {
  entityBodyPincamInst_s* pincam = EntityPincamBodyOf(pincam::BodyOf(mind->actor));
  switch (goal->id) {
    case actor::actorMindGoalId_AvatarCamAttachedToHead: {
      avatar::avatarInst_s* avatar = reinterpret_cast<actor::actorMindGoal_AvatarCamAttachedToHead_s*>(goal)->extra.avatar;
      if (avatar == nullptr) {
        return;
      }
      const int32_t count = avatar->_draw.hide;
      if (count > 0) {
        avatar->_draw.hide = count - 1;
      }
      return;
    }
    case actor::actorMindGoalId_AvatarCamBouncerBoardCam:
    case actor::actorMindGoalId_AvatarCamBoundedCam:
    case actor::actorMindGoalId_AvatarCamTotemCam:
      pincam->lineOfSight.target = nullptr;
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_823A0320, _entityMindPincamReleaseGoal);

}  // namespace detip::native::entity
