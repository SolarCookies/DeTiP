// scene_script2_actors, native: the level script's actor opcodes. A script enables or disables the scene's actions,
// removes the avatars of a tag from the scene, and sets a model switch on the avatars of a tag.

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

constexpr uint32_t kAllActions = 0xFFFF;

// The opcode results of the script runner: 2 handled, 3 not one of this module's.
constexpr uint32_t kHandled = 2;
constexpr uint32_t kNotMine = 3;

// The object tag of an avatar (objInst_s.tag; every avatarInst_s starts with its objInst_s).
int32_t ObjTagOf(const avatar::avatarInst_s* avatar) {
  return static_cast<int32_t>(reinterpret_cast<const obj::objInst_s*>(avatar)->tag);
}

}  // namespace

// sceneScript2ActorsExecute(script, scene): the script's current opcode run when it is an actor one. 0x12 enables or
// disables every scene action; 0x90 removes each avatar of the tag not already going from its parent and the scene;
// 0x9F sets a model switch on each avatar of the tag.
uint32_t sceneScript2ActorsExecute(script::scriptListEntry_s* script, app::appScene_s* scene) {
  const script::scriptOp_s* const op = script->op;
  switch (op->opcode) {
    case script::kScriptOpActorsFreeze: {
      const int32_t enabled = op->actorsFreeze.actors != 0 ? 1 : 0;
      sceneActionSetActionEnabled(&scene->action, scene, kAllActions, enabled);
      return kHandled;
    }
    case script::kScriptOpActorsRemoveFromScene: {
      const int32_t tag = static_cast<int32_t>(obj::objTagGetFromName(op->actorsRemoveFromScene.character));
      for (ds::dsLinkedListNode_s* node = scene->obj.actorListSentinel.nextPtr; node != nullptr; node = node->nextPtr) {
        avatar::avatarInst_s* avatar = avatar::avatarInstFromSceneListNode(node);
        if (ObjTagOf(avatar) == tag && avatar::avatarInstGetIsRemoved(avatar) == 0) {
          meRecursiveRemove(avatar::avatarInstGetTickTreeNode(avatar)->childPtr, avatar);
          meRemoveInst(avatar);
        }
      }
      return kHandled;
    }
    case script::kScriptOpActorsSetSwitch: {
      const script::scriptOpActorsSetSwitch_s* const tagOp = &op->actorsSetSwitch;
      const int32_t tag = static_cast<int32_t>(obj::objTagGetFromName(tagOp->character));
      for (ds::dsLinkedListNode_s* node = scene->obj.actorListSentinel.nextPtr; node != nullptr; node = node->nextPtr) {
        avatar::avatarInst_s* avatar = avatar::avatarInstFromSceneListNode(node);
        if (ObjTagOf(avatar) == tag) {
          avatar::avatarModelSetSwitchState(avatar, static_cast<uint32_t>(tagOp->switchId) & 0xFFu, static_cast<uint32_t>(tagOp->switchValue) & 0xFFu);
        }
      }
      return kHandled;
    }
    default:
      return kNotMine;
  }
}
DETIP_NATIVE(sub_8226B068, sceneScript2ActorsExecute);

}  // namespace detip::native::scene
