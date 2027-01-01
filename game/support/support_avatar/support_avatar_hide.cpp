// support_avatar_hide, native: an avatar taken off the scene's visible lists.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/scene/scene_control_types.h"
#include "game/scene/scene_obj.h"
#include "game/support/support_avatar/support_avatar.h"
#include "game/support/support_avatar/support_avatar_support.h"

namespace detip::native::support {

using namespace avatar_support;

namespace {

// The message every avatar of the scene is sent when a look at target is first hidden: the target and 1.
constexpr uint32_t kMsgLookAtTargetHidden = 184;

struct MsgTargetHidden_s {
  obj::objMsg_s head;
  Ptr<scene::sceneTimer_s> target;
  uint32_t hidden;
};

// The target's hide count (the word at +0x24 of the scene's target record, which the scene module leaves unnamed).
uint32_t HideCount(const scene::sceneTimer_s* target) {
  uint32_t count;
  std::memcpy(&count, target->unknown_24, sizeof(count));
  return count;
}

void SetHideCount(scene::sceneTimer_s* target, uint32_t count) {
  std::memcpy(target->unknown_24, &count, sizeof(count));
}

}  // namespace

// supportAvatarHideRemoveFromVisibleLists(avatar): the avatar off the draw lists and nobody looking at it any more;
// when it is a look at target (the first of its target list), the first hide tells the whole scene (message 184 with
// the target and 1) and the target's hide count goes up. Returns 1.
int32_t supportAvatarHideRemoveFromVisibleLists(avatar::avatarInst_s* avatar) {
  avatar::avatarDrawRemoveFromLists(avatar, 0);
  auto* target = reinterpret_cast<scene::sceneTimer_s*>(avatar->_target.listSentinel.nextPtr.get());
  if (target != nullptr) {
    if (HideCount(target) == 0) {
      app::appScene_s* scene = target->avatar->scene;
      MsgStorage_s storage;
      MsgTargetHidden_s* msg = NewMsg<MsgTargetHidden_s>(storage, kMsgLookAtTargetHidden);
      msg->target = target;
      msg->hidden = 1;
      scene::sceneObjMsgSendToAllInScene(scene, &msg->head);
    }
    SetHideCount(target, HideCount(target) + 1);
  }
  avatar::avatarLookAtRemoveAll(avatar);
  return 1;
}
DETIP_NATIVE(sub_82289650, supportAvatarHideRemoveFromVisibleLists);

}  // namespace detip::native::support
