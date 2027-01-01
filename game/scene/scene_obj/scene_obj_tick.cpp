// scene_obj_tick, native: ticking the scene's avatars, each with the avatars attached to it.

#include "game/obj/obj.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_obj_pending.h"
#include "game/scene/scene_types.h"
#include "core/native.h"
#include "core/profile.h"

namespace detip::native::scene {

namespace {

constexpr float kKillHeight = -1000.0f;  // 0x8210AA08: an avatar that falls below it leaves the scene

// The object tag of an avatar that never falls out of the scene.
constexpr uint32_t kTagNeverFalls = 2;

}  // namespace

// meTickTree(node, scene): each attached avatar from tick tree node on ticked, then the avatars attached to it.
void meTickTree(ds::dsTreeNode_s* node, app::appScene_s* scene) {
  while (node != nullptr) {
    ds::dsTreeNode_s* next = node->nextSiblingPtr;
    meTickOneAvatar(avatar::avatarInstFromTickTreeNode(node), scene);
    ds::dsTreeNode_s* children = node->childPtr;
    if (children != nullptr) {
      meTickTree(children, scene);
    }
    node = next;
  }
}
DETIP_NATIVE(sub_82266AF8, meTickTree);

// meTickOneAvatar(avatar, scene): unless it is being removed, the avatar ticks at its own scene's time step (scene is
// not read), builds its matrices and proximity sphere, updates its partition occupancy (unless it is static), and leaves
// the scene once it has fallen below -1000 (unless its object tag is 2).
void meTickOneAvatar(avatar::avatarInst_s* avatar, [[maybe_unused]] app::appScene_s* scene) {
  if (avatar::avatarInstGetIsRemoved(avatar) != 0) {
    return;
  }
  DETIP_ZONE("meTickOneAvatar");
  DETIP_ZONE_TEXT(obj::objDefGetClassName(static_cast<int32_t>(avatar::avatarInstAsObj(avatar)->defId)));
  const app::appScene_s* own = avatar::avatarInstGetScene(avatar);
  float step = 0.0f;
  if (!(own->timer.pauseTimer > 0.0f)) {
    step = own->timer.scale * app::appGetDeltaTick();
  }
  avatar::avatarInstSetTimerSecs(avatar, avatar::avatarInstGetTimerScalar(avatar) * step);
  avatar::avatarInstCallTickX(avatar);
  avatar::avatarMtxBuild(avatar);
  avatar::avatarExtentUpdateProximitySphereScale(avatar);
  if (avatar::avatarInstGetPartitionStaticObject(avatar) == 0) {
    avatar::avatarPartitionUpdateOccupancy(avatar, 0);
  }
  if (avatar::avatarInstAsObj(avatar)->tag == kTagNeverFalls) {
    return;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  if (pos.y < kKillHeight) {
    sceneAvatarRemoveInstX(avatar);
  }
}
DETIP_NATIVE(sub_82266B50, meTickOneAvatar);

}  // namespace detip::native::scene
