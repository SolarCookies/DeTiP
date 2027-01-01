// scene_script2_avatar, native: the level script's avatar and background opcodes. A script sends a message to an avatar
// found by its marker, sends message 1 to every object of a tag, and sets a model switch on the scene's backgrounds.

#include "game/obj/obj.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_misc_pending.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_sfx_pending.h"
#include "game/scene/scene_types.h"
#include "game/script/script_types.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

constexpr uint32_t kMsgTagged = 1;         // sent to the objects of a tag
constexpr uint32_t kMsgMarkerAvatar = 25;  // sent to the avatar of a marker (objMsgId_Avatar_Explode)

// The opcode results of the script runner: 2 handled, 3 not one of this module's.
constexpr uint32_t kHandled = 2;
constexpr uint32_t kNotMine = 3;

// The background switches set before the scene had its backgrounds (the guest's 0x82C4EAE4).
sceneScript2PendingSwitches_s g_pendingSwitches;

}  // namespace

// sceneScript2AvatarExecute(script, scene): the script's current opcode run when it is an avatar one. 0x71 sends
// message 25 to the avatar of a marker, when there is one; 0x5D sends message 1 to every object of a tag.
uint32_t sceneScript2AvatarExecute(script::scriptListEntry_s* script, app::appScene_s* scene) {
  const script::scriptOp_s* const op = script->op;
  switch (op->opcode) {
    case script::kScriptOpAvatarActivate: {
      obj::objMsg_s msg;
      obj::objMsgInit(&msg, kMsgTagged);
      const int32_t tag = static_cast<int32_t>(obj::objTagGetFromName(op->avatarActivate.tag));
      sceneObjMsgSendToAllWithTag(scene, &msg, tag);
      return kHandled;
    }
    case script::kScriptOpAvatarExplode: {
      const uint32_t markerId = static_cast<uint32_t>(op->avatarExplode.uniqueId) & 0xFFFFu;
      avatar::avatarInst_s* avatar = sceneSearchFindAvatarFromMarkerId(scene, markerId);
      if (avatar != nullptr) {
        obj::objMsg_s msg;
        obj::objMsgInit(&msg, kMsgMarkerAvatar);
        obj::objInstSendMsg(reinterpret_cast<obj::objInst_s*>(avatar), &msg);
      }
      return kHandled;
    }
    default:
      return kNotMine;
  }
}
DETIP_NATIVE(sub_8226B190, sceneScript2AvatarExecute);

// sceneScript2BackgroundExecute(script, scene, live): opcode 0x98 sets a model switch (two bits) on every background of
// the scene that has a model, avatarModelSetSwitchState inlined; before the scene runs (live 0) the switch is kept in
// the pending switches instead. Retail quirk: the pending switches have no bound check.
uint32_t sceneScript2BackgroundExecute(script::scriptListEntry_s* script, app::appScene_s* scene, int32_t live) {
  if (script->op->opcode != script::kScriptOpBackgroundSetSwitch) {
    return kNotMine;
  }
  const script::scriptOpBackgroundSetSwitch_s* const op = &script->op->backgroundSetSwitch;
  if (live == 0) {
    sceneScript2PendingSwitches_s* pending = sceneScript2GetPendingSwitches();
    pending->switches[pending->count].index = static_cast<uint32_t>(op->switchId);
    pending->switches[pending->count].state = static_cast<uint32_t>(op->switchValue);
    ++pending->count;
    return kHandled;
  }
  for (ds::dsLinkedListNode_s* node = scene->obj.backgroundListSentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    const uint32_t state = static_cast<uint32_t>(op->switchValue) & 0xFFu;
    const uint32_t index = static_cast<uint32_t>(op->switchId) & 0xFFu;
    model::modelInst_s* model = avatar::avatarInstGetModel(avatar::avatarInstFromSceneListNode(node));
    if (model == nullptr) {
      continue;
    }
    const uint32_t bit = index * 2;
    const uint32_t shift = bit & 7u;
    uint8_t& switches = gl::glModelGetSwitches(model)[bit >> 3];
    switches = static_cast<uint8_t>((switches & ~(3u << shift)) | (state << shift));
  }
  return kHandled;
}
DETIP_NATIVE(sub_8226B250, sceneScript2BackgroundExecute);

// The background switches kept while the scene is set up (native only, unmarked).
sceneScript2PendingSwitches_s* sceneScript2GetPendingSwitches() {
  return &g_pendingSwitches;
}

}  // namespace detip::native::scene
