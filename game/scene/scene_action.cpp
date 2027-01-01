// scene_action, native: the scene's actions, enabled and disabled by counts, and the actors told when that changes.

#include "game/obj/obj.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_misc_pending.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

// The messages an action's change sends (objMsgId_Actor_ActionBegin and objMsgId_Actor_ActionEnd in the message table;
// stage 1 calls them action disabled and enabled).
constexpr uint32_t kMsgActionBegin = 50;
constexpr uint32_t kMsgActionEnd = 51;

// The actor type of the actor the player controls.
constexpr uint32_t kActorTypePlayer = 2;

constexpr const char* kNameActionDisabled = "actionDisabled";

// msg sent to the scene's actors the action concerns: the player's for action 1, the others for action 0.
void TellActors(app::appScene_s* scene, obj::objMsg_s* msg, int32_t action) {
  ds::dsLinkedListNode_s* node = scene->obj.actorListSentinel.nextPtr;
  while (node != nullptr) {
    avatar::avatarInst_s* const actor = avatar::avatarInstFromSceneListNode(node);
    node = node->nextPtr;
    const int32_t isPlayer = avatar::avatarInstGetActorType(actor) == kActorTypePlayer ? 1 : 0;
    if (isPlayer == action) {
      obj::objInstSendMsg(reinterpret_cast<obj::objInst_s*>(actor), msg);
    }
  }
}

}  // namespace

// sceneActionSetActionEnabled(actionWorkspace, scene, mask, enabled): one disable of every action taken back (enabled)
// or added; an action whose count reaches 0 (or leaves it) tells its actors, with message 50 when enabling and 51 when
// disabling. The retail build tests the actions against 0xFFFF, not mask, so every action changes.
void sceneActionSetActionEnabled(sceneActionWorkspace_s* actionWorkspace, app::appScene_s* scene, [[maybe_unused]] uint32_t mask, int32_t enabled) {
  uint32_t changed[kSceneActions];
  uint32_t bit = 1;
  for (int i = 0; i < kSceneActions; ++i) {
    changed[i] = 0;
    if ((bit & 0xFFFF) != 0) {
      if (enabled != 0) {
        const int32_t count = actionWorkspace->actionDisabled[i] - 1;
        actionWorkspace->actionDisabled[i] = count;
        if (count == 0) {
          changed[i] = 1;
        }
      } else {
        const int32_t count = actionWorkspace->actionDisabled[i] + 1;
        actionWorkspace->actionDisabled[i] = count;
        if (count == 1) {
          changed[i] = 1;
        }
      }
    }
    bit = (bit << 1) | (bit >> 31);
  }
  for (int32_t i = 0; i < kSceneActions; ++i) {
    if (changed[i] == 0) {
      continue;
    }
    obj::objMsg_s msg;
    obj::objMsgInit(&msg, enabled != 0 ? kMsgActionBegin : kMsgActionEnd);
    TellActors(scene, &msg, i);
  }
}
DETIP_NATIVE(sub_82259158, sceneActionSetActionEnabled);

// sceneActionWorkspace_Serialise(stream, toBeSerialised): both counts, as a loop of ints. Always 1.
int32_t sceneActionWorkspace_Serialise(serialise::serialiseStream_s* stream, sceneActionWorkspace_s* toBeSerialised) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(sceneActionWorkspace_s));
  serialise::serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (int i = 0; i < kSceneActions; ++i) {
    serialise::RWInt(stream, &toBeSerialised->actionDisabled[i], kNameActionDisabled);
  }
  serialise::serialiseStreamSetIsSerialisingLoop(stream, 0);
  return 1;
}
DETIP_NATIVE(sub_822592E0, sceneActionWorkspace_Serialise);

}  // namespace detip::native::scene
