// scene_control, native: a scene's controllers: inserting the ones made since the last tick, the dynamic ones, the
// delete list, finding one by its object definition, and sending messages to them.

#include "game/scene/scene_control.h"

#include <cstddef>

#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/scene/scene_control_pending.h"
#include "game/scene/scene_types.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

// The controller a node of one of its lists belongs to.
sceneControlObjInst_s* OfListNode(ds::dsLinkedListNode_s* node) {
  return reinterpret_cast<sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(sceneControlObjInst_s, listNode));
}

sceneControlObjInst_s* OfDynamicListNode(ds::dsLinkedListNode_s* node) {
  return reinterpret_cast<sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(sceneControlObjInst_s, dynamicListNode));
}

sceneControlObjInst_s* OfDeleteListNode(ds::dsLinkedListNode_s* node) {
  return reinterpret_cast<sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(sceneControlObjInst_s, deleteListNode));
}

// A save is loading: the serialise manager's stage is 2 or on.
bool Loading() {
  return serialise::serialiseManagerGetStage() >= 2;
}

// msg sent to the controller through its class's message handler.
uint32_t SendTo(sceneControlObjInst_s* controller, obj::objMsg_s* msg) {
  return obj::objInstSendMsg(&controller->objInstance, msg);
}

}  // namespace

// sceneControlSendMsgToAllControllersOfTypeInScene(scene, defId, msg): msg sent to each of the scene's controllers of
// the object definition defId. Nothing without a scene.
void sceneControlSendMsgToAllControllersOfTypeInScene(app::appScene_s* scene, uint32_t defId, obj::objMsg_s* msg) {
  if (scene == nullptr) {
    return;
  }
  for (ds::dsLinkedListNode_s* node = scene->control.sentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    sceneControlObjInst_s* const controller = OfListNode(node);
    if (controller->objInstance.defId == defId) {
      SendTo(controller, msg);
    }
  }
}
DETIP_NATIVE(sub_8225E578, sceneControlSendMsgToAllControllersOfTypeInScene);

// sceneControlPurgeDeleteList(controlWorkspace, scene): each controller on the delete list announced as removed (to the
// net session, the scene's avatars, its controllers and the ui), destructed and freed. 0 when the list is empty.
int32_t sceneControlPurgeDeleteList(sceneControlWorkspace_s* controlWorkspace, app::appScene_s* scene) {
  sceneMsgController_s msg;
  obj::objMsgInit(&msg.header, kMsgSceneControllerRemoved);
  ds::dsLinkedListNode_s* node = controlWorkspace->deleteListSentinel.nextPtr;
  if (node == nullptr) {
    return 0;
  }
  do {
    sceneControlObjInst_s* const controller = OfDeleteListNode(node);
    node = node->nextPtr;
    msg.controller = controller;
    live::liveSessionObjSyncRequestSync(&controller->objInstance, 2);
    sceneObjMsgSendToAllAvatars(scene, &msg.header);
    ds::dsLinkedListNode_s* other = controlWorkspace->sentinel.nextPtr;
    while (other != nullptr) {
      sceneControlObjInst_s* const target = OfListNode(other);
      other = other->nextPtr;
      SendTo(target, &msg.header);
    }
    ui::uiSystemMessageHandler(&msg);
    obj::objFactory_meCallDestructor(&controller->objInstance, controller->objInstance.defId, nullptr);
    gl::glMemFree(controller);
    obj::objFactoryInstanceCount() = obj::objFactoryInstanceCount() - 1;
  } while (node != nullptr);
  return 1;
}
DETIP_NATIVE(sub_8225E5D8, sceneControlPurgeDeleteList);

// sceneControlInsertControllers(controlWorkspace, scene): each controller made since the last insert moves to the front
// of the scene's controllers and the end of its dynamic controllers, is told its scene, and asks the net session to
// sync it.
void sceneControlInsertControllers(sceneControlWorkspace_s* controlWorkspace, app::appScene_s* scene) {
  if (controlWorkspace->insertListSentinel.nextPtr == nullptr) {
    return;
  }
  sceneMsgScene_s msg;
  obj::objMsgInit(&msg.header, kMsgSceneControlSceneInsert);
  msg.scene = scene;
  ds::dsLinkedListNode_s* node = controlWorkspace->insertListSentinel.nextPtr;
  while (node != nullptr) {
    sceneControlObjInst_s* const controller = OfListNode(node);
    SceneListUnlink(node);
    AppendForward(&controlWorkspace->sentinel, node);
    SceneListAppend(&controlWorkspace->dynamicListSentinel, &controller->dynamicListNode);
    SendTo(controller, &msg.header);
    live::liveSessionObjSyncRequestSync(&controller->objInstance, 0);
    node = controlWorkspace->insertListSentinel.nextPtr;
  }
}
DETIP_NATIVE(sub_8225E6B0, sceneControlInsertControllers);

// sceneControlSendBeginMessageToDynamicControllers(controlWorkspace, scene): each dynamic controller told the scene
// begins (the garden kept ticking before each), unless a save is loading.
void sceneControlSendBeginMessageToDynamicControllers(sceneControlWorkspace_s* controlWorkspace, app::appScene_s* scene) {
  if (Loading() || controlWorkspace->dynamicListSentinel.nextPtr == nullptr) {
    return;
  }
  obj::objMsg_s msg;
  obj::objMsgInit(&msg, kMsgSceneBegin);
  for (ds::dsLinkedListNode_s* node = controlWorkspace->dynamicListSentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    app::appSceneKeepGardenTicking(scene);
    SendTo(OfDynamicListNode(node), &msg);
  }
}
DETIP_NATIVE(sub_8225E7D8, sceneControlSendBeginMessageToDynamicControllers);

// sceneControlClearDynamicControllers(controlWorkspace): the dynamic controllers list emptied, unless a save is loading.
void sceneControlClearDynamicControllers(sceneControlWorkspace_s* controlWorkspace) {
  if (Loading()) {
    return;
  }
  for (ds::dsLinkedListNode_s* node = controlWorkspace->dynamicListSentinel.nextPtr; node != nullptr; node = controlWorkspace->dynamicListSentinel.nextPtr) {
    SceneListUnlink(node);
  }
}
DETIP_NATIVE(sub_8225E860, sceneControlClearDynamicControllers);

// sceneControlRemoveInst(control): a controller in no scene deleted at once; one in a scene, not already on its way,
// told the scene ends for it and, unless that queued it, put on the scene's delete list.
void sceneControlRemoveInst(sceneControlObjInst_s* control) {
  ds::dsLinkedListNode_s* const node = &control->deleteListNode;
  if (control->scene == nullptr) {
    obj::objFactoryDeleteInst(&control->objInstance);
    return;
  }
  if (node->prevPtr != nullptr) {
    return;
  }
  obj::objMsg_s msg;
  obj::objMsgInit(&msg, kMsgSceneEnd);
  SendTo(control, &msg);
  if (node->prevPtr != nullptr) {
    return;
  }
  app::appScene_s* const scene = control->scene;
  SceneListAppend(&scene->control.deleteListSentinel, node);
}
DETIP_NATIVE(sub_8225E8C8, sceneControlRemoveInst);

// sceneControlFindControllerFromObjDefId(controlWorkspace, objDefId): the first controller of the object definition,
// inserted or still to insert, null for none.
sceneControl_s* sceneControlFindControllerFromObjDefId(sceneControlList_s* controlWorkspace, uint32_t objDefId) {
  for (ds::dsLinkedListNode_s* node = controlWorkspace->sentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    if (OfListNode(node)->objInstance.defId == objDefId) {
      return OfListNode(node);
    }
  }
  for (ds::dsLinkedListNode_s* node = controlWorkspace->insertListSentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    if (OfListNode(node)->objInstance.defId == objDefId) {
      return OfListNode(node);
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_8225E990, sceneControlFindControllerFromObjDefId);

// sceneControlInsertController(paramsAid, scene, completeId, isLoading): a new controller in scene from the parameters
// paramsAid names, made with completeId (created locally when its box key is -1), null when the id already has an
// owner, the parameters do not open or, while loading, the controller is not kept through saves. Without an id only
// the id parameters' first word is set (the original leaves the rest of its stack block as it was; here it is zero).
sceneControlObjInst_s* sceneControlInsertController(const uint8_t* paramsAid, app::appScene_s* scene, const obj::gameIdComplete_s* completeId, int32_t isLoading) {
  if (completeId != nullptr && game::gameIdFindOwner(completeId, 1, 1) != nullptr) {
    return nullptr;
  }
  obj::objParams_s* const params = obj::objParamsAssetOpenDuplicate(paramsAid);
  if (params == nullptr) {
    return nullptr;
  }
  sceneControlObjParams_s* const controlParams = reinterpret_cast<sceneControlObjParams_s*>(params);
  if (isLoading != 0 && controlParams->disableScreenSaver == 0) {
    gl::glMemFree(params);
    return nullptr;
  }
  obj::gameIdParams_s id{};
  if (completeId != nullptr && completeId->id != 0) {
    id.useParams = 1;
    id.createdLocally = static_cast<int8_t>(completeId->key) == -1 ? 1 : 0;
    id.id = *completeId;
  } else {
    id.useParams = 0;
  }
  params->idParams = id;
  params->scene = scene;
  obj::objInst_s* const inst = obj::objFactoryNewInstX(params);
  gl::glMemFree(params);
  return reinterpret_cast<sceneControlObjInst_s*>(inst);
}
DETIP_NATIVE(sub_8225EA18, sceneControlInsertController);

// The listeners of a scene, which the build strategy tells that the builder can not reach his block (message 607): the
// scene's controllers (its control list, each one's node at its listNode), and the controller a node belongs to as the
// object the message goes to. Native only: the original reads the list inline.
ds::dsLinkedListNode_s* sceneGetFirstListenerNode(app::appScene_s* scene) {
  return scene->control.sentinel.nextPtr;
}

obj::objInst_s* sceneListenerFromNode(ds::dsLinkedListNode_s* node) {
  auto* const controller = reinterpret_cast<sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(sceneControlObjInst_s, listNode));
  return &controller->objInstance;
}

}  // namespace detip::native::scene

namespace detip::native::app {

// The scene's controller lists (+0xEC).
scene::sceneControlList_s* appSceneGetControllers(const appScene_s* scene) {
  return const_cast<scene::sceneControlList_s*>(&scene->control);
}

}  // namespace detip::native::app
