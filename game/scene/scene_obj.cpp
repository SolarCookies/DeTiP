// scene_obj, native: the scene's avatars: inserting those made during the tick, beginning and ticking the dynamic
// ones, the tick tree of attached avatars, the delete list and the workspace's serialiser.

#include "game/scene/scene_obj.h"

#include "game/ds/ds_linkedlist.h"
#include "game/ds/ds_serialise.h"
#include "game/fx/fx_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/modding/avatars/game_objects.h"
#include "game/obj/obj.h"
#include "game/scene/scene_obj_pending.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

constexpr float kNoSpawnPeriod = -1.0f;  // 0x820F5ABC: an emitter let go of its avatar stops spawning

// A sync request's kinds (liveSessionObjSyncRequestSync).
constexpr uint32_t kSyncCreate = 0;
constexpr uint32_t kSyncDelete = 2;

// appSceneWorkspace_s: its scene units, and the type of a live one.
constexpr uint32_t kAppSceneUnits = 5;
constexpr int32_t kAppSceneUnitLive = 1;

// The node type of a dsLinkedListNode_s in a save.
constexpr uint32_t kTypeIdLinkedListNode = 1003;

// The avatar's step for this tick: its own time scale times its scene's step, none while the scene's time stands still.
void SetTimeStep(avatar::avatarInst_s* avatar) {
  const app::appScene_s* own = avatar::avatarInstGetScene(avatar);
  float step;
  if (own->timer.pauseTimer > 0.0f) {
    step = 0.0f;
  } else {
    step = own->timer.scale * app::appGetDeltaTick();
  }
  avatar::avatarInstSetTimerSecs(avatar, avatar::avatarInstGetTimerScalar(avatar) * step);
}

// Everyone told an avatar goes: the scene's avatars, every scene's controllers and the scene's effects, the UI (its
// handles to the avatar), the first live app scene's garden (its selection), the garden's task patch ups when this is
// the garden, and the player.
void AnnounceRemoval(app::appScene_s* scene, avatar::avatarInst_s* avatar, sceneObjMsgAvatarRemoved_s* removed, player::playerInst_s* player) {
  removed->avatar = avatar;
  sceneObjMsgSendToAllAvatars(scene, &removed->head);
  app::appSceneSendMsgToAllSceneControllersInAllScenes(&removed->head);
  sceneEffectsBroadcastMessage(&scene->effect, &removed->head);
  ui::uiDestroyScenesOfAvatar(avatar);
  for (uint32_t unit = 0; unit < kAppSceneUnits; ++unit) {
    if (app::appSceneWorkspaceGetUnitType(unit) != kAppSceneUnitLive) {
      continue;
    }
    const app::appScene_s* appScene = app::appSceneWorkspaceGetUnitScene(unit);
    if (appScene != nullptr) {
      garden::gardenMain_s* garden = appScene->game->garden;
      if (garden != nullptr) {
        Ptr<avatar::avatarInst_s>* selected = garden::gardenMainGetSelectedAvatar(garden);
        if (*selected == avatar) {
          *selected = nullptr;
        }
      }
    }
    break;
  }
  if (scene == garden::gardenMainGetGardenScene()) {
    game::meGameIdPatchupRemoveTaskThorough(avatar);
  }
  if (player != nullptr) {
    player::playerInstSendMessage(player, removed);
  }
}

// Whatever emitter of the scene's six emitter lists follows the avatar lets go of it and stops spawning.
void ForgetEmitters(app::appScene_s* scene, avatar::avatarInst_s* avatar, float none) {
  for (uint32_t list = 0; list < fx::kEmitterLists; ++list) {
    const fx::fxNextGenEmitterGroup_s* group = scene->fxNextGen.lists[list];
    for (int32_t i = 0; i < group->count; ++i) {
      fx::fxNextGenEmitter_s* emitter = group->slots[i];
      if (emitter == nullptr || emitter->avatar != avatar) {
        continue;
      }
      emitter->spawnPeriod = none;
      emitter->avatar = nullptr;
    }
  }
}

}  // namespace

// The callback the delete list calls after each deletion. Nothing in retail sets it.
sceneObjDeleteCallback& sceneObjGetDeleteCallback() {
  static sceneObjDeleteCallback callback = nullptr;
  return callback;
}

// sceneObjInsertAvatars(objWorkspace, scene): each avatar made during the tick told its scene, moved from the insert
// list into the scene's avatars (after the node the avatar list's first links lead back to) and onto the end of the
// dynamic avatars, and asked to be synced.
void sceneObjInsertAvatars(sceneObjWorkspace_s* objWorkspace, app::appScene_s* scene) {
  if (objWorkspace->insertListSentinel.nextPtr == nullptr) {
    return;
  }
  sceneObjMsgSceneInsert_s msg{};
  obj::objMsgInit(&msg.head, kObjMsgAvatarSceneInsert);
  msg.scene = scene;
  ds::dsLinkedListNode_s* node = objWorkspace->insertListSentinel.nextPtr;
  while (node != nullptr) {
    avatar::avatarInst_s* avatar = avatar::avatarInstFromAvatarListNode(node);
    obj::objInstSendMsg(avatar::avatarInstAsObj(avatar), &msg.head);
    ds::Unlink(node);
    ds::dsLinkedListNode_s* after = &objWorkspace->avatarListSentinel;
    while (after->prevPtr != nullptr) {
      after = after->prevPtr;
    }
    ds::dsLinkedListNode_s* next = after->nextPtr;
    after->nextPtr = node;
    node->prevPtr = after;
    node->nextPtr = next;
    if (next != nullptr) {
      next->prevPtr = node;
    }
    ds::dsLinkedListNode_s* dynamic = avatar::avatarInstGetDynamicListNode(avatar);
    ds::dsLinkedListNode_s* tail = &objWorkspace->dynamicListSentinel;
    while (tail->nextPtr != nullptr) {
      tail = tail->nextPtr;
    }
    tail->nextPtr = dynamic;
    dynamic->prevPtr = tail;
    dynamic->nextPtr = nullptr;
    modding::avatars::ObjectEntered(avatar);  // native only
    live::liveSessionObjSyncRequestSync(avatar::avatarInstAsObj(avatar), kSyncCreate);
    node = objWorkspace->insertListSentinel.nextPtr;
  }
}
DETIP_NATIVE(sub_82266C30, sceneObjInsertAvatars);

// sceneObjSendBeginMessageToDynamicAvatars(objWorkspace): each dynamic avatar told the scene begins.
void sceneObjSendBeginMessageToDynamicAvatars(sceneObjWorkspace_s* objWorkspace) {
  if (objWorkspace->dynamicListSentinel.nextPtr == nullptr) {
    return;
  }
  obj::objMsg_s msg{};
  obj::objMsgInit(&msg, kObjMsgSceneBegin);
  for (ds::dsLinkedListNode_s* node = objWorkspace->dynamicListSentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    obj::objInstSendMsg(avatar::avatarInstAsObj(avatar::avatarInstFromDynamicListNode(node)), &msg);
  }
}
DETIP_NATIVE(sub_82266D58, sceneObjSendBeginMessageToDynamicAvatars);

// sceneObjTickDynamicAvatars(objWorkspace): each dynamic avatar dropped from the dynamic list and, unless it is being
// removed, ticked at its scene's time step with its matrices built.
void sceneObjTickDynamicAvatars(sceneObjWorkspace_s* objWorkspace) {
  ds::dsLinkedListNode_s* node = objWorkspace->dynamicListSentinel.nextPtr;
  while (node != nullptr) {
    avatar::avatarInst_s* avatar = avatar::avatarInstFromDynamicListNode(node);
    ds::Unlink(node);
    if (avatar::avatarInstGetIsRemoved(avatar) == 0) {
      SetTimeStep(avatar);
      avatar::avatarInstCallTickX(avatar);
      avatar::avatarMtxBuild(avatar);
    }
    node = objWorkspace->dynamicListSentinel.nextPtr;
  }
}
DETIP_NATIVE(sub_82266DC8, sceneObjTickDynamicAvatars);

// sceneObj_meGetOffset8(workspace): the remote avatar list (name proposed; nothing in the code calls it directly).
ds::dsLinkedListNode_s* sceneObj_meGetOffset8(sceneObjWorkspace_s* workspace) {
  return &workspace->avatarRemoteListSentinel;
}
DETIP_NATIVE(sub_82267180, sceneObj_meGetOffset8);

// sceneObj_meGetOffset48(workspace): the insert list (name proposed; scene_search asks for it).
ds::dsLinkedListNode_s* sceneObj_meGetOffset48(sceneObjWorkspace_s* workspace) {
  return &workspace->insertListSentinel;
}
DETIP_NATIVE(sub_82267188, sceneObj_meGetOffset48);

// sceneObjTickTreeInsertAvatarAsChild(objWorkspace, avatar, parent): the avatar hung under parent in the tick tree (at
// the top without one): its parent's first child when it has none, else linked in right after the first child.
void sceneObjTickTreeInsertAvatarAsChild(sceneObjWorkspace_s* objWorkspace, avatar::avatarInst_s* avatar, avatar::avatarInst_s* parent) {
  ds::dsTreeNode_s* node = avatar::avatarInstGetTickTreeNode(avatar);
  ds::dsTreeNode_s* first;
  ds::dsTreeNode_s* head;
  if (parent == nullptr) {
    first = objWorkspace->tickTreeSentinel.childPtr;
    head = &objWorkspace->tickTreeSentinel;
  } else {
    head = avatar::avatarInstGetTickTreeNode(parent);
    first = head->childPtr;
  }
  if (first == nullptr) {
    head->childPtr = node;
    node->prevSiblingPtr = nullptr;
    node->nextSiblingPtr = nullptr;
    node->parentPtr = head;
    return;
  }
  node->parentPtr = first->parentPtr;
  ds::dsTreeNode_s* next = first->nextSiblingPtr;
  node->prevSiblingPtr = first;
  node->nextSiblingPtr = next;
  ds::dsTreeNode_s* after = first->nextSiblingPtr;
  if (after != nullptr) {
    after->prevSiblingPtr = node;
  }
  first->nextSiblingPtr = node;
}
DETIP_NATIVE(sub_82267190, sceneObjTickTreeInsertAvatarAsChild);

// sceneObjPurgeDeleteList(objWorkspace, scene, force): every avatar on the delete list: the first time, everyone is
// told it goes (message 160); the scene's emitters let go of it; then, once its delete tick has come (or with force),
// it is told it is deleted (message 161), a private avatar's sounds are released and its scene cleared, its net sync
// asked to delete it, and it leaves the list and is destroyed and freed, the instance count drops and the delete
// callback hears of it. 0 for an empty list, else 1.
uint32_t sceneObjPurgeDeleteList(sceneObjWorkspace_s* objWorkspace, app::appScene_s* scene, uint32_t force) {
  ds::dsLinkedListNode_s* node = objWorkspace->deleteListSentinel.nextPtr;
  if (node == nullptr) {
    return 0;
  }
  sceneObjMsgAvatarRemoved_s removed{};
  sceneObjMsgAvatarRemoved_s deleted{};
  obj::objMsgInit(&removed.head, kObjMsgSceneAvatarRemoved);
  removed.scene = scene;
  obj::objMsgInit(&deleted.head, kObjMsgSceneAvatarDeleted);
  deleted.scene = scene;
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  do {
    avatar::avatarInst_s* avatar = avatar::avatarInstFromDeleteListNode(node);
    ds::dsLinkedListNode_s* next = node->nextPtr;
    if (avatar::avatarInstGetHaveProcessedRemoveMessage(avatar) == 0) {
      AnnounceRemoval(scene, avatar, &removed, player);
    }
    ForgetEmitters(scene, avatar, kNoSpawnPeriod);
    if (force != 0 || !(avatar::avatarInstGetThreadRef(avatar) > app::appGetTickCount())) {
      obj::objInst_s* inst = avatar::avatarInstAsObj(avatar);
      deleted.avatar = avatar;
      obj::objInstSendMsg(inst, &deleted.head);
      if (avatar::avatarInstGetPrivateFlag(avatar) != 0) {
        if (avatar::avatarInstGetScene(avatar) != nullptr) {
          avatar::avatarSfxReleaseAll(avatar);
        }
        avatar::avatarInstSetScene(avatar, nullptr);
      }
      live::liveSessionObjSyncRequestSync(inst, kSyncDelete);
      ds::Unlink(node);
      obj::objFactory_meCallDestructor(inst, inst->defId, nullptr);
      gl::glMemFree(avatar);
      const sceneObjDeleteCallback callback = sceneObjGetDeleteCallback();
      obj::objFactoryInstanceCount() -= 1;
      if (callback != nullptr) {
        callback(scene, avatar);
      }
    }
    node = next;
  } while (node != nullptr);
  return 1;
}
DETIP_NATIVE(sub_82266EA0, sceneObjPurgeDeleteList);

// sceneObjWorkspace_Serialise(stream, toBeSerialised): its delete and dynamic list sentinels, each a registered list
// node structure. Always 1.
int32_t sceneObjWorkspace_Serialise(serialise::serialiseStream_s* stream, sceneObjWorkspace_s* toBeSerialised) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(sceneObjWorkspace_s));
  RWStructure(stream, &toBeSerialised->deleteListSentinel, "deleteListSentinel", kTypeIdLinkedListNode, 1, ds::dsLinkedListNode_Serialise);
  RWStructure(stream, &toBeSerialised->dynamicListSentinel, "dynamicListSentinel", kTypeIdLinkedListNode, 1, ds::dsLinkedListNode_Serialise);
  return 1;
}
DETIP_NATIVE(sub_82267200, sceneObjWorkspace_Serialise);

}  // namespace detip::native::scene
