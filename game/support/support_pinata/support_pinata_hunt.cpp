// support_pinata_hunt, native: the hunt controller, the object that runs a hunt for a player.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_hunt_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/obj/obj_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_pending.h"

namespace detip::native::support {

namespace {

constexpr const char* kHuntControllerName = "huntController";  // 0x8213DEF0
constexpr uint32_t kAidSize = 8;

}  // namespace

// supportPinataHuntCreateController(hunter, prey): a hunt controller made in the hunter's scene from a copy of the
// huntController params, which is freed again: the copy's scene, hunter (+208) and prey (+212) written inline, as the
// original does. The controller is a scene control object, returned as the callers' declarations take it (an avatar
// pointer).
avatar::avatarInst_s* supportPinataHuntCreateController(avatar::avatarInst_s* hunter, avatar::avatarInst_s* prey) {
  uint8_t aid[kAidSize];
  game::gameAssetRefGetAid(kHuntControllerName, aid);
  obj::objParams_s* const params = obj::objParamsAssetOpenDuplicate(aid);
  params->scene = hunter->scene;
  auto* const hunt = reinterpret_cast<entity::scenecontrol::entitySceneControlPinataHuntParams_s*>(params);
  hunt->hunter = hunter;
  hunt->prey = prey;
  obj::objInst_s* const controller = obj::objFactoryNewInstX(params);
  gl::glMemFree(params);
  return reinterpret_cast<avatar::avatarInst_s*>(controller);
}
DETIP_NATIVE(sub_8257E3C0, supportPinataHuntCreateController);

}  // namespace detip::native::support
