// avatar_message, native: the avatar class's message handler, the base every pinata, plant and object handler passes
// its messages on to: moving into and out of the scene, the animation, look at, hit and visibility messages, and the
// clean up when another avatar or a path goes away.
//
// The original returns nothing, but its callers pass on what it leaves in r3 (the last callee's result, or the avatar
// where no call changes it). Natively a case returns the answer it has: the mixer's for a started stream, the other
// avatar's handler's for a deflection passed on; every other case returns 0.

#include <cmath>
#include <cstring>

#include "core/native.h"
#include "game/astar/astar_types.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/avatar/avatar_support.h"
#include "game/ds/ds_handle.h"
#include "game/ds/ds_linkedlist.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_pagelist.h"
#include "game/ds/ds_tree.h"
#include "game/obj/obj.h"
#include "game/obj/obj_message.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_obj_types.h"
#include "game/skeleton/skeleton.h"

namespace detip::native::avatar {

namespace {

// The messages (objMsg_e) the avatar answers.
constexpr uint32_t kMsgGetScene = 6;                   // the scene written to +4
constexpr uint32_t kMsgAnimEvent = 11;                 // to avatarAnimEventHandler
constexpr uint32_t kMsgAnimEventKill = 12;             // a killed sound event releases its sound unit
constexpr uint32_t kMsgStartStream = 16;               // an animation started on a four stream mixer
constexpr uint32_t kMsgSetPosition = 17;
constexpr uint32_t kMsgSetRotation = 18;
constexpr uint32_t kMsgDeflected = 19;                 // passed on as message 21 to the avatar it names
constexpr uint32_t kMsgResetVolumes = 37;              // look ats and volumes built again
constexpr uint32_t kMsgHideFromPhysical = 39;          // the hit and surface masks saved and cleared
constexpr uint32_t kMsgReturnToPhysical = 40;          // the masks set from the message
constexpr uint32_t kMsgReturnToPhysicalDefault = 41;   // the saved masks put back
constexpr uint32_t kMsgGetCylinder = 42;               // the animated cylinder written out
constexpr uint32_t kMsgSceneInsert = 44;
constexpr uint32_t kMsgHide = 46;                      // off the visible lists
constexpr uint32_t kMsgShow = 47;                      // back on the draw lists and the look ats
constexpr uint32_t kMsgExchangeAvatar = 159;           // the vertex paths moved from one avatar to another
constexpr uint32_t kMsgAvatarRemoved = 160;            // an avatar leaves the scene
constexpr uint32_t kMsgSceneRemove = 161;              // lights, skeleton and lists let go
constexpr uint32_t kMsgAStarNodeRemoved = 162;
constexpr uint32_t kMsgGetBundleAid = 163;             // the package aid asked of the avatar itself and kept
constexpr uint32_t kMsgDelete = 167;                   // effects, sounds, look ats and timers let go, the avatar deleted
constexpr uint32_t kMsgLookAtRemove = 172;
constexpr uint32_t kMsgSceneReinsert = 173;            // back into the scene it is in; passed on to the children
constexpr uint32_t kMsgPathObjectRemoved = 175;
constexpr uint32_t kMsgRebuildAnim = 176;              // the animation and matrix built again at once
constexpr uint32_t kMsgSfxUpdatePosition = 179;

// The messages it sends.
constexpr uint32_t kMsgHitBy = 21;      // the deflected message as the hit avatar receives it
constexpr uint32_t kMsgModelSet = 37;   // to itself once inserted
constexpr uint32_t kMsgBundleAid = 48;  // to itself, the aid comes back at +8

constexpr uint16_t kEventSound = 28;              // an animation sound event, its channel the event's data
constexpr int32_t kCalloutPermanentEffect = 67;   // the callout run when the avatar enters a scene
constexpr uint32_t kNetSyncPropertyInScene = 0x20;  // cleared from the net sync properties on a reinsert
constexpr uint32_t kDefaultStreams = 4;
constexpr uint8_t kLoadBalanceKeyLast = 127;      // the garden's key counter wraps from here to 1

template <typename T>
T* MsgAs(obj::objMsg_s* msg) {
  return reinterpret_cast<T*>(msg);
}

// The garden's load balance key handed out once: the avatar's key (its extent cache's) takes the counter, which steps
// on and wraps from 127 to 1. The counter is found through the scene even when the avatar has its key.
void TakeLoadBalanceKey(avatarInst_s* inst) {
  app::appScene_s* scene = inst->scene;
  uint8_t& key = inst->_extent.animatedCylinder.cachedObjectSpace.loadBalanceKey;
  uint8_t* counter = scene::scenePinataGetLoadBalanceKey(app::appSceneGetPinata(scene));
  if (key != 0) {
    return;
  }
  key = *counter;
  const uint32_t next = (static_cast<uint32_t>(*counter) + 1u) & 0xFF;
  *counter = static_cast<uint8_t>(next);
  if (next > kLoadBalanceKeyLast) {
    *counter = 1;
  }
}

// The model's point lights into the scene, when it has a model and a scene.
void InsertPointLights(avatarInst_s* inst) {
  model::modelInst_s* model = inst->_model.draw;
  if (model == nullptr) {
    return;
  }
  app::appScene_s* scene = inst->scene;
  if (scene != nullptr) {
    gl::glModelInsertPointLightsIntoScene(model, scene);
  }
}

// The attach put into the scene when the avatar waits for a parent.
void InsertAttach(avatarInst_s* inst) {
  const avatarAttach_s* attach = inst->_attach;
  if (attach != nullptr && attach->wantedParent != nullptr) {
    avatarAttachSceneInsert(inst);
  }
}

// Every block of a dsList2_s whose first pointer is `value` removed; the list closes up behind each removal. The
// original steps by the guest block size (4 for the ignore list, 12 for the avoid list); natively the list's own.
void RemoveBlocksWithValue(ds::dsList2_s* list, const void* value) {
  const uint32_t stride = list->blockSize;
  uint8_t* top = list->top;
  for (uint8_t* block = list->base; block < top;) {
    if (reinterpret_cast<const Ptr<void>*>(block)->get() == value) {
      ds::dsList2RemoveBlockQuick(list, block);
      top -= stride;
    } else {
      block += stride;
    }
  }
}

// kMsgAnimEventKill: a killed sound event releases the sound unit it plays on, if that one still plays.
void KillSoundEvent(avatarInst_s* inst, const avatarAnimEventMsg_s* msg) {
  const anim::animEvent_Common_Structure_s* event = msg->event;
  if (event->eventId != kEventSound) {
    return;
  }
  const avatarAnimEventSound_s* sound = anim::animEventAs<avatarAnimEventSound_s>(event);
  scene::sceneSfx_s* sfx = app::appSceneGetSfx(inst->scene);
  scene::sceneSfxUnit_s* unit = &inst->_sfx.channelData[sound->extra.channel].sfxUnit;
  if (scene::sceneSfxUnitIsActive(sfx, unit) == 0) {
    return;
  }
  scene::sceneSfxUnitRelease(sfx, &inst->_sfx.channelData[sound->extra.channel].sfxUnit);
}

// kMsgStartStream: an animation started on the avatar's mixer (made with four streams if it has none), with the
// parameters' own animation when they name one, else with the message's aid.
uint32_t StartStream(avatarInst_s* inst, avatarMsgStartStream_s* msg) {
  anim::animMixer_s* mixer = avatarAnimAllocMixer(inst, kDefaultStreams);
  const anim::animBase* anim = msg->params.anim;
  const uint32_t stream = msg->stream;
  if (anim != nullptr) {
    return anim::animMixerStartStream(mixer, stream, &msg->params, nullptr, anim);
  }
  return anim::animMixerStartStream(mixer, stream, &msg->params, msg->aid, nullptr);
}

// kMsgDeflected: the hit passed on to the avatar it names, as message 21 from this one with the same details (two
// vectors, the id and the answer word).
uint32_t PassOnDeflected(avatarInst_s* inst, const avatarMsgDeflected_s* msg) {
  avatarMsgBuffer_u out;
  obj::objMsgInit(&out.msg, kMsgHitBy);
  avatarInst_s* target = msg->other;
  out.deflected.other = inst;
  out.deflected.id = msg->id;
  out.deflected.answer = msg->answer;
  out.deflected.push = msg->push;
  out.deflected.normal = msg->normal;
  return obj::SendMsg(&target->objectInstance, &out.msg);
}

// kMsgResetVolumes: the look ats inserted again when in a scene, and the volumes made again when it has them.
void ResetVolumes(avatarInst_s* inst) {
  if (inst->scene != nullptr) {
    avatarLookAtRemoveAll(inst);
    avatarLookAtSceneInsert(inst);
  }
  if (inst->_volume.volumeData != nullptr) {
    avatarVolumeDestruct(inst);
    avatarVolumeConstruct(inst);
  }
}

// kMsgHideFromPhysical: both masks saved and cleared. Retail quirk: the hit mask is then saved again (now 0) and
// cleared of bit 2, so its backup ends up 0 and only the surface mask can be put back.
void HideFromPhysical(avatarInst_s* inst) {
  inst->_hit.backupHitMask = inst->_hit.hitMask;
  inst->_deflect.backupSurfaceMask = inst->_deflect.surfaceMask;
  inst->_hit.hitMask = 0;
  inst->_deflect.surfaceMask = 0;
  const uint32_t hitMask = inst->_hit.hitMask;
  inst->_hit.backupHitMask = hitMask;
  inst->_hit.hitMask = hitMask & ~2u;
}

// kMsgReturnToPhysical: the masks set from the message. Retail quirk: the hit mask is then overwritten with 2.
void ReturnToPhysical(avatarInst_s* inst, const avatarMsgMasks_s* msg) {
  inst->_hit.hitMask = msg->hitMask;
  inst->_deflect.surfaceMask = msg->surfaceMask;
  inst->_hit.hitMask = 2;
}

// kMsgGetCylinder: the animated cylinder as a PrimCylinder_s (type 4, size 32, valid): its base, then the height
// ((above - below) times the y scale) and the radius (times the z scale), both made positive.
void GetCylinder(avatarInst_s* inst, avatarMsgGetCylinder_s* msg) {
  const avatarExtentCylinder_s& extent = inst->_extent.animatedCylinder;
  prim::PrimCylinder_s* out = msg->cylinder;
  const float scaleY = inst->scale.y;
  const float radius = extent.radius * inst->scale.z;
  out->head.type = prim::kPrimTypeCylinder;
  out->head.size = static_cast<uint8_t>(sizeof(prim::PrimCylinder_s));
  out->head.valid = 1;
  const float span = extent.above - extent.below;
  const float height = span * scaleY;
  out->base = extent.base;
  out->axis = {0.0f, std::fabs(height), 0.0f};
  out->radius = std::fabs(radius);
  msg->answered = 1;
}

// kMsgSceneInsert: the avatar joins the scene: its scene and anim manager set, look ats inserted, a handle made, its
// matrix built, a place in the tick tree taken under the root (unless attached or kept out), drawn, lit, its
// membranes, partition, attach, permanent effect, vertex paths, model and skeleton inserted, and its load balance key
// taken.
void SceneInsert(avatarInst_s* inst, const avatarMsgScene_s* msg) {
  inst->scene = msg->scene;
  app::appScene_s* scene = msg->scene;
  inst->avatarAnimManager = scene != nullptr ? scene::scenePinataGetAnimManager(app::appSceneGetPinata(scene)) : nullptr;
  avatarLookAtSceneInsert(inst);
  ds::dsHandleUnit_s* handle = static_cast<ds::dsHandleUnit_s*>(ds::dsPageListInsert(&app::appSceneGetHandles(inst->scene)->handleMemory));
  handle->object = inst;
  handle->refCount = 1;
  inst->_handle = handle;
  avatarMtxBuild(inst);
  if (inst->tickTreeNode.parentPtr == nullptr && inst->notAddedToTickTree == 0) {
    ds::TreeInsertChild(&app::appSceneGetObj(msg->scene)->tickTreeSentinel, &inst->tickTreeNode);
  }
  if (inst->_model.draw != nullptr) {
    avatarDrawAddToLists(inst, msg->scene);
  }
  InsertPointLights(inst);
  avatarModelMembraneSceneInsert(inst);
  avatarPartitionUpdateOccupancy(inst, 0);
  InsertAttach(inst);
  avatarCalloutExec(&inst->_callout, kCalloutPermanentEffect, nullptr, nullptr, inst, inst);
  avatarVertexPathConstruct(inst);
  avatarMsgBuffer_u modelSet;
  obj::objMsgInit(&modelSet.msg, kMsgModelSet);
  obj::SendMsg(&inst->objectInstance, &modelSet.msg);
  avatarSkeletonSceneInsert(inst);
  TakeLoadBalanceKey(inst);
}

// kMsgGetBundleAid: the avatar asked for its package aid, which is kept as its root entity aid (the original's inlined
// 8 byte copy); the juice is then told it is known.
void GetBundleAid(avatarInst_s* inst) {
  avatarMsgBuffer_u query;
  obj::objMsgInit(&query.msg, kMsgBundleAid);
  obj::SendMsg(&inst->objectInstance, &query.msg);
  std::memcpy(inst->rootEntityAid, query.bundleAid.aid, kAidSize);
  void* juice = inst->_teamData;
  if (juice != nullptr) {
    *avatarTeamDataGetBundleKnown(juice) = 0;
  }
}

// kMsgSceneReinsert: back into its scene: lit, membranes, attach, permanent effect and skeleton inserted, load balance
// key taken, animation updated for the attach, net sync property 0x20 cleared, appended to the scene's avatar list,
// partition updated, the mixer's event handlers set, hidden again if it was, and the message passed on to every child.
void SceneReinsert(avatarInst_s* inst, obj::objMsg_s* msg) {
  InsertPointLights(inst);
  avatarModelMembraneSceneInsert(inst);
  InsertAttach(inst);
  avatarCalloutExec(&inst->_callout, kCalloutPermanentEffect, nullptr, nullptr, inst, inst);
  avatarSkeletonSceneInsert(inst);
  TakeLoadBalanceKey(inst);
  avatarAnimPostAttachUpdate(inst);
  app::appScene_s* scene = inst->scene;
  inst->objectInstance._netsync.properties &= ~kNetSyncPropertyInScene;
  ds::AppendForward(&app::appSceneGetObj(scene)->avatarListSentinel, &inst->avatarListNode);
  avatarPartitionUpdateOccupancy(inst, 0);
  anim::animMixer_s* mixer = inst->_anim.mixer;
  if (mixer != nullptr) {
    mixer->eventUserData = inst;
    mixer->eventCallback = meHandleAnimationEvent;
    mixer->flushCallback = meHandleAnimationEventKillAnim;
  }
  if (inst->wasRemovedFromVisibleLists != 0) {
    support::supportAvatarHideRemoveFromVisibleLists(inst);
  }
  ds::dsTreeNode_s* firstChild = inst->tickTreeNode.childPtr;
  if (firstChild == nullptr) {
    return;
  }
  for (avatarInst_s* child = AvatarOfTickTreeNode(firstChild); child != nullptr;) {
    obj::SendMsg(&child->objectInstance, msg);
    ds::dsTreeNode_s* next = child->tickTreeNode.nextSiblingPtr;
    if (next == nullptr) {
      break;
    }
    child = AvatarOfTickTreeNode(next);
  }
}

// kMsgShow: back on the draw lists and the look ats, unhidden, a counter of the first timer dropped (the word at +0x24
// of the timer, which the scene module leaves unnamed).
void Show(avatarInst_s* inst) {
  avatarDrawAddToLists(inst, inst->scene);
  ds::dsLinkedListNode_s* first = inst->_target.listSentinel.nextPtr;
  if (first != nullptr) {
    scene::sceneTimer_s* timer = reinterpret_cast<scene::sceneTimer_s*>(first);
    uint32_t count;
    std::memcpy(&count, timer->unknown_24, sizeof(count));
    --count;
    std::memcpy(timer->unknown_24, &count, sizeof(count));
  }
  avatarLookAtSceneInsert(inst);
  inst->wasRemovedFromVisibleLists = 0;
}

// kMsgAvatarRemoved, for the avatar itself: off the avatars that ignored it, out of the partition cubes, its sounds,
// handle and path object let go.
void LeaveScene(avatarInst_s* inst, avatarInst_s* removed) {
  ds::dsList_s* ignoreList = inst->_deflect.ignoreList;
  if (ignoreList != nullptr) {
    uint8_t* top = ignoreList->top;
    for (uint8_t* entry = ignoreList->base; entry < top; entry += ignoreList->blockSize) {
      avatarInst_s* other = *reinterpret_cast<Ptr<avatarInst_s>*>(entry);
      if (other != nullptr) {
        meRemoveIgnoreAvatar(other, inst);
      }
    }
    uint8_t* first = ignoreList->base;
    ignoreList->listSize = 0;
    ignoreList->top = first;
  }
  scene::scenePartitionInst_s* sources = &inst->_partition.instance;
  scene::_scenePartitionCubeRemoveOccupancy(app::appSceneGetPartitionCubeWorkspace(inst->scene), sources, &sources->occupiedMin, &sources->occupiedMax);
  avatarSfxReleaseAll(removed);
  ds::dsHandleUnit_s* handle = inst->_handle;
  ds::dsHandleDelete(app::appSceneGetHandles(inst->scene), &handle);
  inst->_handle = handle;
  scene::scenePathObject_s* path = inst->_pathObject.pathObject;
  if (path != nullptr) {
    scene::scenePathObjectFree(path);
    inst->_pathObject.pathObject = nullptr;
  }
}

// kMsgAvatarRemoved: another avatar leaves the scene. Its vertex paths are dropped; the avatar detaches when it was its
// parent, and leaves the scene, detaches and marks the message processed when it is itself; either way the path
// object forgets it.
void AvatarRemoved(avatarInst_s* inst, const avatarMsgAvatars_s* msg) {
  avatarInst_s* removed = msg->avatar;
  avatarInst_s* parent = AttachParent(inst);
  avatarVertexPathProcessSceneExchangeAvatar(inst, removed, nullptr);
  if (removed == parent) {
    avatarAttachDetachFromParent(inst);
  } else if (removed == inst) {
    LeaveScene(inst, removed);
    avatarAttachDetachFromParent(inst);
    inst->haveProcessedRemoveMessage = 1;
  }
  scene::scenePathObject_s* path = inst->_pathObject.pathObject;
  if (path == nullptr) {
    return;
  }
  RemoveBlocksWithValue(&path->extraCostIgnoreList, removed);
}

// The skeleton instance let go: when its count (not -1, which keeps it) drops to 0 it is destructed and put back on
// the scene's pool (the page list free the original inlines). The avatar forgets it and its joint map either way.
void ReleaseSkeleton(avatarInst_s* inst) {
  skeleton::skeletonInst_s* skeleton = inst->_skeleton.skeleton;
  if (skeleton == nullptr) {
    return;
  }
  ds::dsPageList_s* pool = app::appSceneGetSkeletonManager(inst->scene);
  const int32_t refs = skeleton->refCount;
  if (refs != -1) {
    const int32_t left = refs - 1;
    skeleton->refCount = left;
    if (left <= 0) {
      skeleton::skeletonInstDestruct(skeleton);
      ds::dsLinkedQueueSentinel_s& free = pool->freeListSentinel;
      ds::dsLinkedQueueNode_s* link = ds::PageListFreeNode(skeleton);
      ++pool->numFreeBlocks;
      const uint32_t notInUse = 0;
      std::memcpy(skeleton, &notInUse, sizeof(notInUse));
      if (free.last == nullptr) {
        free.last = link;
      }
      link->next = free.first;
      free.first = link;
    }
  }
  inst->_skeleton.skeleton = nullptr;
  inst->_skeleton.build.activeJointMap = nullptr;
}

// kMsgSceneRemove: the model's point lights taken out of the scene, the skeleton let go, the skeleton build's lists
// destructed, and the scene forgotten unless the avatar is private.
void SceneRemove(avatarInst_s* inst) {
  model::modelInst_s* model = inst->_model.draw;
  if (model != nullptr && inst->scene != nullptr && *gl::glModelGetLightsInScene(model) != 0) {
    scene::sceneLightWorkspace_s* lights = app::appSceneGetLight(inst->scene);
    const int32_t* ids = gl::glModelGetLightIds(model);
    for (int32_t i = 0; i < gl::glModelGetLightCount(model); ++i) {
      scene::sceneLightRemovePointLight(lights, ids[i]);
    }
    *gl::glModelGetLightsInScene(model) = 0;
  }
  ReleaseSkeleton(inst);
  skeleton::skeletonBuild_s& build = inst->_skeleton.build;
  ds::dsList2Destruct(&build.jointRuntimeList);
  ds::dsList2Destruct(&build.keepRotation);
  ds::dsList2Destruct(&build.freezeJoint);
  build.skeleton = nullptr;
  if (inst->privateFlag == 0) {
    inst->scene = nullptr;
  }
}

// kMsgAStarNodeRemoved: every A* list entry of the path object for the removed node (the entry's half word less its low
// bit) hands its list to the path's unregister callback (with its scene and representation) and is released. The
// list's bounds are read once, as the original does, though a release may change them.
void AStarNodeRemoved(avatarInst_s* inst, const avatarMsgNode_s* msg) {
  scene::scenePathObject_s* path = inst->_pathObject.pathObject;
  if (path == nullptr) {
    return;
  }
  astar::aStarNodeList_s* list = path->nodeList;
  const uint8_t* end = list->nodeList.top;
  for (const uint8_t* entry = list->nodeList.base; entry < end; entry += sizeof(uint16_t)) {
    uint16_t value;
    std::memcpy(&value, entry, sizeof(value));
    const uint32_t node = static_cast<uint32_t>(value) >> 1;
    if (node != msg->node) {
      continue;
    }
    scene::scenePathObjectCallback callback = path->nodeListPreRelease;
    if (callback != nullptr && path->nodeList != nullptr) {
      callback(path->pathObjectWorkspace->scene, path->nodeList, path->representation);
    }
    scene::sceneAStarListRelease(&path->nodeList, static_cast<int32_t>(path->representation));
  }
}

// kMsgDelete: effects, sounds and look ats let go, the avatar put on the delete list and its timers freed.
void Delete(avatarInst_s* inst) {
  avatarEmitterReleaseAll(inst);
  avatarSfxReleaseAll(inst);
  _avatarInstAddToDeleteList(inst);
  avatarLookAtRemoveAll(inst);
  ds::dsLinkedListNode_s* node = inst->_target.listSentinel.nextPtr;
  while (node != nullptr) {
    ds::dsLinkedListNode_s* next = node->nextPtr;
    scene::sceneTimerFree(reinterpret_cast<scene::sceneTimer_s*>(node));
    node = next;
  }
}

// kMsgRebuildAnim: the animation stepped by nothing, built, the matrix built and the proximity sphere scaled.
void RebuildAnim(avatarInst_s* inst) {
  meUpdateAnim(inst, 0.0f);
  avatarAnimBuildAnimation(inst);
  avatarMtxBuild(inst);
  avatarExtentUpdateProximitySphereScale(inst);
}

}  // namespace

// _avatarMessageHandler(inst, msg): the avatar class's answer to a message (see the top of the file for what it
// returns).
uint32_t _avatarMessageHandler(avatarInst_s* inst, obj::objMsg_s* msg) {
  switch (msg->id) {
    case kMsgGetScene:
      MsgAs<avatarMsgScene_s>(msg)->scene = inst->scene;
      return 0;
    case kMsgAnimEvent:
      avatarAnimEventHandler(inst, MsgAs<avatarAnimEventMsg_s>(msg));
      return 0;
    case kMsgAnimEventKill:
      KillSoundEvent(inst, MsgAs<avatarAnimEventMsg_s>(msg));
      return 0;
    case kMsgStartStream:
      return StartStream(inst, MsgAs<avatarMsgStartStream_s>(msg));
    case kMsgSetPosition:
      avatarPosSet(inst, &MsgAs<avatarMsgPosition_s>(msg)->position);
      return 0;
    case kMsgSetRotation:
      avatarRotSetPYR(inst, &MsgAs<avatarMsgRotation_s>(msg)->rotation);
      return 0;
    case kMsgDeflected:
      return PassOnDeflected(inst, MsgAs<avatarMsgDeflected_s>(msg));
    case kMsgResetVolumes:
      ResetVolumes(inst);
      return 0;
    case kMsgHideFromPhysical:
      HideFromPhysical(inst);
      return 0;
    case kMsgReturnToPhysical:
      ReturnToPhysical(inst, MsgAs<avatarMsgMasks_s>(msg));
      return 0;
    case kMsgReturnToPhysicalDefault:
      inst->_hit.hitMask = inst->_hit.backupHitMask;
      inst->_deflect.surfaceMask = inst->_deflect.backupSurfaceMask;
      return 0;
    case kMsgGetCylinder:
      GetCylinder(inst, MsgAs<avatarMsgGetCylinder_s>(msg));
      return 0;
    case kMsgSceneInsert:
      SceneInsert(inst, MsgAs<avatarMsgScene_s>(msg));
      return 0;
    case kMsgHide:
      support::supportAvatarHideRemoveFromVisibleLists(inst);
      inst->wasRemovedFromVisibleLists = 1;
      return 0;
    case kMsgShow:
      Show(inst);
      return 0;
    case kMsgExchangeAvatar: {
      const avatarMsgAvatars_s* exchange = MsgAs<avatarMsgAvatars_s>(msg);
      avatarVertexPathProcessSceneExchangeAvatar(inst, exchange->avatar, exchange->other);
      return 0;
    }
    case kMsgAvatarRemoved:
      AvatarRemoved(inst, MsgAs<avatarMsgAvatars_s>(msg));
      return 0;
    case kMsgSceneRemove:
      SceneRemove(inst);
      return 0;
    case kMsgAStarNodeRemoved:
      AStarNodeRemoved(inst, MsgAs<avatarMsgNode_s>(msg));
      return 0;
    case kMsgGetBundleAid:
      GetBundleAid(inst);
      return 0;
    case kMsgDelete:
      Delete(inst);
      return 0;
    case kMsgLookAtRemove: {
      const void* lookAt = MsgAs<avatarMsgPointer_s>(msg)->pointer;
      for (avatarSkeletonLookAt_s& slot : inst->_skeleton.head) {
        if (slot.lookAt.get() == lookAt) {
          slot.lookAt = nullptr;
        }
      }
      return 0;
    }
    case kMsgSceneReinsert:
      SceneReinsert(inst, msg);
      return 0;
    case kMsgPathObjectRemoved: {
      scene::scenePathObject_s* path = inst->_pathObject.pathObject;
      if (path != nullptr) {
        RemoveBlocksWithValue(&path->avoidList, MsgAs<avatarMsgPointer_s>(msg)->pointer);
      }
      return 0;
    }
    case kMsgRebuildAnim:
      RebuildAnim(inst);
      return 0;
    case kMsgSfxUpdatePosition:
      avatarSfxUpdatePosition(inst, static_cast<scene::sceneSfxUnit_s*>(MsgAs<avatarMsgPointer_s>(msg)->pointer.get()));
      return 0;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_821E6DE0, _avatarMessageHandler);

}  // namespace detip::native::avatar
