// avatar_inst, native: an avatar's life: made from its parameters, its place in the scene's tick tree and lists, its
// removal through the scene's delete list, and its save.

#include <cstddef>
#include <cstring>
#include <unordered_map>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/avatar/avatar_support.h"
#include "game/ds/ds_linkedlist.h"
#include "game/ds/ds_pagelist.h"
#include "game/ds/ds_tree.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_serialise.h"
#include "game/modding/avatars/mod_avatar.h"
#include "game/modding/materials/materials.h"
#include "game/modding/variants/variant_standins.h"
#include "game/obj/obj.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_obj_types.h"
#include "game/serialise/serialise.h"
#include "game/tags/tags_save.h"

namespace detip::native::avatar {

namespace {

constexpr uint32_t kDeleteDelay = 4;          // the ticks a deleted avatar waits before it goes
constexpr int32_t kDefaultTag = 1;            // the pinata tag an avatar starts with
constexpr uint32_t kDefaultTagClass = 46;     // and its tag class
constexpr uint32_t kPartitionListAvatar = 1;  // the partition list bit every avatar takes part in
constexpr uint8_t kBlendAlpha = 255;
constexpr uint32_t kAllViews = 0xFFFFFFFFu;
constexpr uint32_t kDefaultColour = 0xFFFFFFFFu;  // dword_820E8FF8, the default of the draw colour
constexpr uint32_t kEmitterJointFlags = 3;        // follow position and rotation
constexpr int8_t kNotLocal = -1;                  // objIdIsLocal's byte for an object of another box

// The empty asset id (0x8210A230, eight zero bytes).
constexpr uint8_t kNullAid[kAidSize] = {};

// A node appended at the end of a list walked by its next links.
void AppendLast(ds::dsLinkedListNode_s* sentinel, ds::dsLinkedListNode_s* node) {
  ds::dsLinkedListNode_s* last = sentinel;
  while (last->nextPtr != nullptr) {
    last = last->nextPtr;
  }
  last->nextPtr = node;
  node->prevPtr = last;
  node->nextPtr = nullptr;
}

// An avatar's three floats from one value of the parameters, when any differs; the matrix is then invalidated and the
// dirty flag set.
void SetUniform(avatarInst_s* inst, mlVec* vec, float value, uint32_t dirty) {
  if (vec->x == value && vec->y == value && vec->z == value) {
    return;
  }
  const uint32_t flags = inst->objectInstance._netsync.actualDirtyFlags;
  vec->x = value;
  vec->y = value;
  inst->_mtx.isValid = 0;
  vec->z = value;
  inst->objectInstance._netsync.actualDirtyFlags = flags | dirty;
}

template <typename T>
void FreeAndClear(Ptr<T>& field) {
  if (field != nullptr) {
    gl::glMemFree(const_cast<void*>(static_cast<const void*>(field.get())));
    field = nullptr;
  }
}

template <typename T>
void CloseAndClear(Ptr<T>& field) {
  if (field != nullptr) {
    asset::assetManCloseData(field.get());
    field = nullptr;
  }
}

// The scene's anim manager an avatar of the scene registers with (the pinata workspace's 24 bytes at +2492), or null
// without a scene.
avatarAnimManagerWorkspace_s* AnimManagerOf(app::appScene_s* scene) {
  return scene != nullptr ? scene::scenePinataGetAnimManager(app::appSceneGetPinata(scene)) : nullptr;
}

// Native only: the order the live avatars were made in (avatarInstCreationOrder), by avatar; and the next to give.
struct CreationOrders {
  std::unordered_map<const avatarInst_s*, uint64_t> order;
  uint64_t next = 0;
};

CreationOrders& Orders() {
  static CreationOrders* const orders = new CreationOrders();
  return *orders;
}

}  // namespace

// avatarInstCreationOrder(inst), native only: where the original orders two avatars by their guest heap addresses, the
// order they were made in (the later the higher). Host addresses differ from run to run, so a native comparison of them
// would make the game's choices differ between a recording and its replay (docs/native_replay.md, Determinism). An
// avatar not made through _avatarInstConstruct counts as the first.
uint64_t avatarInstCreationOrder(const avatarInst_s* inst) {
  const CreationOrders& orders = Orders();
  const auto found = orders.order.find(inst);
  return found != orders.order.end() ? found->second : 0;
}

// _avatarInstConstruct(inst, params, fromStream): an avatar made from its parameters: its position, rotation and
// scales, its ids, model, extent, animation table and default animation, hits, sounds, deflection, volumes, callout,
// emitter, partition, expressions and vertex path, and its place in the scene's lists. What a stream restores is left
// alone when fromStream is set. Always 1.
int32_t _avatarInstConstruct(avatarInst_s* inst, const avatarParams_s* params, int32_t fromStream) {
  CreationOrders& orders = Orders();
  orders.order[inst] = ++orders.next;
  avatarPosSetLocal(inst, &params->position);
  inst->pivot = {0.0f, 0.0f, 0.0f};
  avatarRotSetPYR(inst, &params->rotation);
  SetUniform(inst, &inst->scale, params->scale, kDirtyScale);
  inst->prevPosition = {0.0f, 0.0f, 0.0f};
  inst->_handle = nullptr;
  if (fromStream != 0) {
    app::appScene_s* scene = params->objParams.scene;
    inst->scene = scene;
    inst->avatarAnimManager = AnimManagerOf(scene);
  }
  inst->_pinata.isMature = 0;
  inst->threadRef = 0;
  inst->fence = 0;
  inst->_pinata.tagClass = kDefaultTagClass;
  inst->_pinata.tag = kDefaultTag;
  inst->haveProcessedRemoveMessage = 0;
  inst->_pinata.age = 1.0f;
  inst->notAddedToTickTree = 0;
  inst->isMonitored = 0;
  const obj::gameIdComplete_s& id = inst->objectInstance._id.complete;
  const int8_t local = static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save));
  if (local != kNotLocal) {
    inst->avatarRemoteListNode.prevPtr = nullptr;
    inst->avatarRemoteListNode.nextPtr = nullptr;
    ds::AppendForward(&app::appSceneGetObj(params->objParams.scene)->avatarRemoteListSentinel, &inst->avatarRemoteListNode);
  }
  if (fromStream == 0) {
    inst->_timer.scalar = 1.0f;
  }
  inst->_mtx.isValid = 0;
  SetUniform(inst, &inst->_model.scale, params->modelScale, kDirtyModelScale);
  if (asset::LoadAid(params->modelAid) != 0) {
    avatarModelSetDbModel(inst, params->modelAid);
  }
  inst->_model.lastTickOfMembraneConstruction = 0;
  inst->_model.shadowVisibilityCountdown = 0;
  support::supportBlendShapeSetBaseLODMapping(inst, &inst->_model.blendShapeMapping);
  inst->_extent.animatedCylinder.cachedObjectSpace.isValid = 0;
  inst->_extent.animatedCylinder.cachedObjectSpace.loadBalanceKey = 0;
  if (fromStream == 0) {
    avatarExtentReset(inst);
  }
  if (asset::LoadAid(params->animTableAid) != 0) {
    avatarAnim_s& anim = inst->_anim;
    if (anim.table != nullptr) {
      if (anim.tableIsAsset != 0) {
        asset::assetManCloseData(anim.table);
      }
      anim.table = nullptr;
    }
    anim.table = static_cast<anim::animTable_s*>(asset::assetManOpen_821D1CD0(params->animTableAid));
    anim.tableIsAsset = 1;
  }
  if (fromStream == 0) {
    if (asset::LoadAid(params->animAid) != 0 && avatarAnimSetAnimDefault(inst, params->animAid, params->animName) == 0) {
      avatarAnimFreeAll(inst);
    }
    inst->_anim.applyMoveData = 1;
    avatarHit_meInitialiseHits(inst);
  }
  inst->_threadStateContainer.state = nullptr;
  avatarSfxConstruct(inst);
  avatarDeflectConstruct(inst, fromStream);
  inst->_shadow.type = params->shadowType;
  if (fromStream == 0) {
    inst->_draw.blend.r = 0;
    inst->_draw.blend.g = 0;
    inst->_draw.blend.b = 0;
    inst->_draw.blend.a = kBlendAlpha;
    inst->_draw.visibilityFlags = kAllViews;
    std::memcpy(&inst->_draw.colour, &kDefaultColour, sizeof(inst->_draw.colour));
  }
  inst->_draw.useOpaqueDithering = 0;
  const avatarAttach_s* attach = inst->_attach;
  if (attach != nullptr && attach->mode != 0) {
    avatarAttachBuildBasisMtx(inst);
  }
  avatarVolumeConstruct(inst);
  inst->_callout.padPort = -1;
  avatarCalloutInstSetCallout(&inst->_callout, params->calloutAid);
  inst->_marker.uniqueId = params->markerUniqueId;
  inst->_marker.childId = params->markerChildId;
  if (asset::LoadAid(params->emitterAid) != 0) {
    const uint16_t joint = params->emitterJoint;
    avatarEmitterUnit_s* unit = avatarEmitter_meInsertUnitJoint(inst, &inst->_emitter, params->emitterAid, kEmitterUnitJoint, kEmitterJointFlags, 1.0f);
    if (unit != nullptr) {
      unit->jointRef = static_cast<int16_t>(joint);
    }
  }
  scene::scenePartitionInstInitialise(&inst->_partition.instance, inst);
  inst->_partition.instance.listMask |= kPartitionListAvatar;
  if (+inst->_skeleton.skeletonAid != +params->skeletonAid) {
    std::memcpy(inst->_skeleton.skeletonAid, params->skeletonAid, kAidSize);
  }
  inst->_skeleton.skeleton = nullptr;
  avatarExpressionConstruct(inst, params);
  if (fromStream != 0) {
    avatarVertexPathConstruct(inst);
  }
  inst->_netsync.still = 1;
  inst->_netsync.type = params->netSyncType;
  if (static_cast<int32_t>(obj::objNetSyncCanSync(inst->objectInstance._netsync.canUpdate)) >= 0) {
    inst->netsyncUpdateListNode.prevPtr = nullptr;
    inst->netsyncUpdateListNode.nextPtr = nullptr;
    ds::AppendForward(&app::appSceneGetObj(params->objParams.scene)->avatarNetSyncUpdateListSentinel, &inst->netsyncUpdateListNode);
  }
  if (fromStream == 0) {
    AppendLast(&app::appSceneGetObj(params->objParams.scene)->insertListSentinel, &inst->avatarListNode);
    avatarMtxBuild(inst);
    inst->animDurationScale = 0.0f;
    std::memset(inst->rootEntityAid, 0, kAidSize);
    inst->loadedBundleUsingAid = 0;
  } else {
    avatarLookAtSceneInsert(inst);
  }
  inst->animManagerList = -1;
  inst->wasRemovedFromVisibleLists = 0;
  return 1;
}
DETIP_NATIVE(sub_821E50C0, _avatarInstConstruct);

// _avatarInstDestruct(inst): everything the avatar holds released: its class's own team data destructor, its buffers,
// list places, tick tree node, assets, volumes, model, animation, vertex path, expressions and any package it opened.
// Natively an avatar without team data has none destroyed: it is one whose construction was given up before its class
// made it, such as a background without a model (the original reads the juice of address 0).
void _avatarInstDestruct(avatarInst_s* inst) {
  const avatarFunc_s* funcs = reinterpret_cast<const avatarFunc_s*>(inst->objectInstance.func.get());
  const avatarTeamDataDestructFunc destructor = funcs->teamDataDestruct;
  if (destructor != nullptr && inst->_teamData != nullptr) {
    destructor(inst);
  }
  FreeAndClear(inst->_attach);
  ds::Unlink(&inst->avatarListNode);
  avatarDrawRemoveFromLists(inst, 0);
  ds::Unlink(&inst->deleteListNode);
  ds::dsTreeNodeRemove(&inst->tickTreeNode);
  CloseAndClear(inst->_callout.head);
  std::memset(inst->_callout.aid, 0, kAidSize);
  avatarVolumeDestruct(inst);
  inst->_hit.hitMask = 0;
  avatarModelSetDbModel(inst, kNullAid);
  FreeAndClear(inst->_model.blendShapeMapping.mapping);
  avatarAnim_s& anim = inst->_anim;
  if (anim.table != nullptr) {
    if (anim.tableIsAsset != 0) {
      asset::assetManCloseData(anim.table);
    }
    anim.table = nullptr;
  }
  avatarAnimFreeAll(inst);
  FreeAndClear(inst->_deflect.ignoreList);
  ds::Unlink(&inst->avatarRemoteListNode);
  ds::Unlink(&inst->netsyncUpdateListNode);
  // The vertex path: its node states, each branch's occupant list, the branches and the perches.
  avatarVertexPath_s& path = inst->_vertexPath;
  FreeAndClear(path.node);
  for (int32_t i = 0; i < path.maxBranchId; ++i) {
    FreeAndClear(path.branch[i].occupiedList);
  }
  FreeAndClear(path.branch);
  FreeAndClear(path.perchList);
  path.maxBranchId = 0;
  path.vertexPath = nullptr;
  // The expressions: ten assets, then their values.
  avatarExpression_s& expression = inst->_expression;
  for (avatarExpressionData_s& data : expression.data) {
    CloseAndClear(data.db);
  }
  FreeAndClear(expression.values);
  expression.numberOfValues = 0;
  if (asset::LoadAid(inst->rootEntityAid) != 0 && inst->loadedBundleUsingAid != 0) {
    asset::assetDbPackageManagerWorkspace_s* packages = asset::assetDbPackageManagerGetWorkspace();
    asset::meClosePackage(packages, inst->rootEntityAid, 0);
    asset::meRemoveOldBundles(packages);
    std::memset(inst->rootEntityAid, 0, kAidSize);
    inst->loadedBundleUsingAid = 0;
  }
  Orders().order.erase(inst);
  modding::variants::StandInEnd(inst);
  modding::materials::MaterialTakeOff(inst);
}
DETIP_NATIVE(sub_821E5588, _avatarInstDestruct);

// _avatarInstAddToDeleteList(inst): the avatar queued for deletion once: appended to the scene's delete list, taken out
// of the draw lists, its hit, partition and deflect surfaces cleared, the render manager's jobs on it purged, and given
// the tick it may go on.
void _avatarInstAddToDeleteList(avatarInst_s* inst) {
  ds::dsLinkedListNode_s& node = inst->deleteListNode;
  if (node.prevPtr != nullptr) {
    return;
  }
  AppendLast(&app::appSceneGetObj(inst->scene)->deleteListSentinel, &node);
  avatarDrawRemoveFromLists(inst, 0);
  inst->_hit.hitMask = 0;
  inst->_partition.instance.listMask = 0;
  inst->_deflect.surfaceMask = 0;
  if (inst->scene != nullptr) {
    rendermanager::rendermanagerSystemPinataPurgeJobsOnAvatarRemoval(inst->scene, inst);
  }
  inst->threadRef = app::appGetTickCount() + kDeleteDelay;
}
DETIP_NATIVE(sub_821E5880, _avatarInstAddToDeleteList);

// avatarInstFromListNode(node): the avatar of its scene list node (name proposed; placed by its neighbours).
avatarInst_s* avatarInstFromListNode(ds::dsLinkedListNode_s* node) {
  return reinterpret_cast<avatarInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(avatarInst_s, avatarListNode));
}
DETIP_NATIVE(sub_821E5930, avatarInstFromListNode);

// avatarInstFromRemoteListNode(node): the avatar of its remote list node (name proposed; placed by its neighbours).
avatarInst_s* avatarInstFromRemoteListNode(ds::dsLinkedListNode_s* node) {
  return reinterpret_cast<avatarInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(avatarInst_s, avatarRemoteListNode));
}
DETIP_NATIVE(sub_821E5938, avatarInstFromRemoteListNode);

// avatarInstChangeTickTreeStatus(inst, add): the avatar put in its scene's tick tree (after the root's first child, or
// as it) or taken out of it.
void avatarInstChangeTickTreeStatus(avatarInst_s* inst, int32_t add) {
  const int32_t notAdded = inst->notAddedToTickTree;
  if (add == 0) {
    if (notAdded == 0) {
      ds::dsTreeNodeRemove(&inst->tickTreeNode);
      inst->notAddedToTickTree = 1;
    }
    return;
  }
  app::appScene_s* scene = inst->scene;
  if (notAdded != 0 && scene != nullptr) {
    ds::dsTreeNode_s* root = &app::appSceneGetObj(scene)->tickTreeSentinel;
    ds::dsTreeNode_s& node = inst->tickTreeNode;
    ds::dsTreeNode_s* first = root->childPtr;
    if (first != nullptr) {
      node.parentPtr = first->parentPtr;
      node.nextSiblingPtr = first->nextSiblingPtr;
      node.prevSiblingPtr = first;
      ds::dsTreeNode_s* next = first->nextSiblingPtr;
      if (next != nullptr) {
        next->prevSiblingPtr = &node;
      }
      first->nextSiblingPtr = &node;
      inst->notAddedToTickTree = 0;
      return;
    }
    root->childPtr = &node;
    node.parentPtr = root;
    node.nextSiblingPtr = nullptr;
    node.prevSiblingPtr = nullptr;
  }
  inst->notAddedToTickTree = 0;
}
DETIP_NATIVE(sub_821E5940, avatarInstChangeTickTreeStatus);

namespace {

using serialise::serialiseStream_s;

// The serialise tree's node types of the avatar's structures.
constexpr uint32_t kNodeGroup = 19;  // a group of fields inside the avatar
constexpr uint32_t kNodeAttach = 7002;
constexpr uint32_t kNodeDeflect = 7004;
constexpr uint32_t kNodeDraw = 7005;
constexpr uint32_t kNodeEmitter = 7007;
constexpr uint32_t kNodeExpression = 7009;
constexpr uint32_t kNodeExtent = 7010;
constexpr uint32_t kNodeFx = 7011;
constexpr uint32_t kNodeHit = 7012;
constexpr uint32_t kNodeLookAt = 7013;
constexpr uint32_t kNodeMarker = 7014;
constexpr uint32_t kNodeModel = 7015;
constexpr uint32_t kNodePartition = 7018;
constexpr uint32_t kNodePathObject = 7019;
constexpr uint32_t kNodeShadow = 7020;
constexpr uint32_t kNodeVertexPath = 7022;
constexpr uint32_t kNodeQuat = 1015;  // mlQuat

bool IsReadStream(const serialiseStream_s* stream) {
  const uint32_t type = stream->streamType;
  return type == serialise::kStreamRead || type == serialise::kStreamReadStub;
}

// A member structure between a begin (registering its address when registerPointer is set) and an end, its own steps
// in between (run only when the begin succeeds). A failed begin or end fails the member: a read clears it.
template <typename T, typename Body>
void SerialiseMember(serialiseStream_s* stream, T* member, const char* name, uint32_t nodeType, uint32_t registerPointer, Body body) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, member, name, nodeType, registerPointer) != 0) {
    body();
    if (serialise::serialiseStreamRW_EndStructureX2(stream) != 0) {
      return;
    }
  }
  serialise::serialiseStreamRW_Failed(stream, member, static_cast<uint32_t>(sizeof(T)));
}

// A member structure whose end is not checked (the sub structure macro): only a failed begin fails it.
template <typename T, typename Body>
void SerialiseSubStructure(serialiseStream_s* stream, T* member, const char* name, uint32_t nodeType, uint32_t registerPointer, Body body) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, member, name, nodeType, registerPointer) != 0) {
    body();
    serialise::serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  serialise::serialiseStreamRW_Failed(stream, member, static_cast<uint32_t>(sizeof(T)));
}

// A member structure of the avatar through its own serialiser, its address registered; the serialiser's result is
// not kept.
template <typename T>
void SerialisePart(serialiseStream_s* stream, T* member, const char* name, uint32_t nodeType, int32_t (*serialiseFn)(serialiseStream_s*, T*)) {
  SerialiseMember(stream, member, name, nodeType, 1, [&] { serialiseFn(stream, member); });
}

// The attach, which the avatar points to: a read makes it (cleared) when the save has one, a write saves it when there
// is one.
void SerialiseAttach(serialiseStream_s* stream, avatarInst_s* inst) {
  if (IsReadStream(stream)) {
    serialise::serialiseTreeNode_s* node = serialise::serialiseStreamReadFindStructureNodeX(stream, kNodeAttach, "_attach", 1);
    if (node == nullptr) {
      return;
    }
    avatarAttach_s* attach = static_cast<avatarAttach_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(avatarAttach_s))));
    serialise::serialiseStreamReadBeginStructureX2(stream, node, attach, "_attach", kNodeAttach);
    inst->_attach = attach;
    avatarAttach_Serialise(stream, attach);
    serialise::serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  avatarAttach_s* attach = inst->_attach;
  if (attach == nullptr) {
    return;
  }
  serialise::serialiseStreamWriteBeginStructureX(stream, attach, "_attach", kNodeAttach, 1);
  avatarAttach_Serialise(stream, attach);
  serialise::serialiseStreamRW_EndStructureX2(stream);
}

// The position, the attach, the timer and the pinata fields (tag, class, age and maturity). The tag and its class go
// through the enum macro, which drops the result.
void SerialisePlacement(serialiseStream_s* stream, avatarInst_s* inst) {
  SerialisePart(stream, &inst->position, "__position", ml::kTypeIdVec, ml::mlVec_Serialise);
  SerialiseAttach(stream, inst);
  avatarTimer_s* timer = &inst->_timer;
  SerialiseSubStructure(stream, timer, "_timer", kNodeGroup, 0, [&] {
    serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(avatarTimer_s));
    serialise::RWFloat(stream, &timer->secs, "secs");
    serialise::RWFloat(stream, &timer->scalar, "scalar");
  });
  avatarPinata_s* pinata = &inst->_pinata;
  SerialiseSubStructure(stream, pinata, "_pinata", kNodeGroup, 0, [&] {
    serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(avatarPinata_s));
    serialise::RWTagLeaveSuccess(stream, &pinata->tag, "tag", tags::TagRole::kIdentity);
    serialise::RWIntLeaveSuccess(stream, &pinata->tagClass, "tagClass");
    serialise::RWFloat(stream, &pinata->age, "age");
    serialise::RWBool(stream, &pinata->isMature, "isMature");
  });
}

// The rotation, orientation, scale, pivot, previous position and velocity, and the tick tree and visibility flags.
void SerialiseTransform(serialiseStream_s* stream, avatarInst_s* inst) {
  SerialisePart(stream, &inst->rotation, "__rotation", ml::kTypeIdRot, ml::mlRot_Serialise);
  SerialisePart(stream, &inst->orientation, "__orientation", kNodeQuat, ml::mlQuat_Serialise);
  SerialisePart(stream, &inst->scale, "__scale", ml::kTypeIdVec, ml::mlVec_Serialise);
  SerialisePart(stream, &inst->pivot, "__pivot", ml::kTypeIdVec, ml::mlVec_Serialise);
  SerialisePart(stream, &inst->prevPosition, "prevPosition", ml::kTypeIdVec, ml::mlVec_Serialise);
  SerialisePart(stream, &inst->velocity, "velocity", ml::kTypeIdVec, ml::mlVec_Serialise);
  serialise::RWBool(stream, &inst->notAddedToTickTree, "notAddedToTickTree");
  serialise::RWBool(stream, &inst->isMonitored, "isMonitored");
  serialise::RWBool(stream, &inst->privateFlag, "privateFlag");
}

// The animation mixer and the parts from the deflection to the shadow. The emitter saves no fields, only its size.
void SerialiseParts(serialiseStream_s* stream, avatarInst_s* inst) {
  anim::animMixer_Serialise(stream, &inst->_anim.mixer);
  SerialisePart(stream, &inst->_deflect, "_deflect", kNodeDeflect, avatarDeflect_Serialise);
  SerialisePart(stream, &inst->_draw, "_draw", kNodeDraw, avatarDraw_Serialise);
  SerialiseMember(stream, &inst->_emitter, "_emitter", kNodeEmitter, 1, [&] { serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(avatarEmitter_s)); });
  SerialisePart(stream, &inst->_extent, "_extent", kNodeExtent, avatarExtent_Serialise);
  SerialisePart(stream, &inst->_fx, "_fx", kNodeFx, avatarFx_Serialise);
  SerialisePart(stream, &inst->_hit, "_hit", kNodeHit, avatarHit_Serialise);
  SerialisePart(stream, &inst->_lookat, "_lookat", kNodeLookAt, avatarLookAt_Serialise);
  SerialisePart(stream, &inst->_marker, "_marker", kNodeMarker, avatarMarker_Serialise);
  SerialisePart(stream, &inst->_model, "_model", kNodeModel, avatarModel_Serialise);
  SerialisePart(stream, &inst->_partition, "_partition", kNodePartition, avatarPartition_Serialise);
  SerialisePart(stream, &inst->_pathObject, "_pathObject", kNodePathObject, avatarPathObject_Serialise);
  SerialisePart(stream, &inst->_shadow, "_shadow", kNodeShadow, avatarShadow_Serialise);
}

// The avatar's handle unit (a read takes a new one from the scene's page list, holding 1 and the avatar), then the
// vertex path and the expressions.
void SerialiseHandleAndPaths(serialiseStream_s* stream, avatarInst_s* inst) {
  if (stream->streamType == serialise::kStreamRead) {
    ds::dsHandleUnit_s* unit = static_cast<ds::dsHandleUnit_s*>(ds::dsPageListInsert(&app::appSceneGetHandles(inst->scene)->handleMemory));
    unit->object = inst;
    unit->refCount = 1;
    inst->_handle = unit;
  }
  serialise::serialiseStreamRW_AddressX(stream, inst->_handle, "avatarHandleUnit");
  SerialisePart(stream, &inst->_vertexPath, "_vertexPath", kNodeVertexPath, avatarVertexPath_Serialise);
  SerialisePart(stream, &inst->_expression, "_expression", kNodeExpression, avatarExpression_Serialise);
}

// The avatars hanging on this one in the tick tree, as a loop of objects. A read takes each child read back out of
// wherever it sits (keeping its own children, which it holds back from dsTreeNodeRemove and hangs on it again) and
// hangs it on this avatar. A failed push skips the loop and its end. Natively what a mod hung on an avatar is left out of
// the write.
void SerialiseChildren(serialiseStream_s* stream, avatarInst_s* inst) {
  ds::dsTreeNode_s* tree = &inst->tickTreeNode;
  if (IsReadStream(stream)) {
    if (serialise::serialiseStreamRW_Push(stream) == 0) {
      return;
    }
    stream->isSerialisingLoop = 1;
    while (serialise::serialiseStreamReadGetNodeType(stream) != 0) {
      obj::objInst_s* child = nullptr;
      serialise::serialiseStreamRW_ObjectX(stream, &child, "childAvatar", nullptr);
      avatarInst_s* avatar = reinterpret_cast<avatarInst_s*>(child);
      if (avatar == nullptr) {
        break;
      }
      ds::dsTreeNode_s* node = &avatar->tickTreeNode;
      ds::dsTreeNode_s* grandchildren = node->childPtr;
      node->childPtr = nullptr;
      ds::dsTreeNodeRemove(node);
      ds::TreeInsertChild(tree, node);
      if (grandchildren != nullptr) {
        ds::TreeInsertChild(node, grandchildren);
      }
    }
    stream->isSerialisingLoop = 0;
  } else {
    ds::dsTreeNode_s* first = inst->tickTreeNode.childPtr;
    if (serialise::serialiseStreamRW_Push(stream) == 0) {
      return;
    }
    for (ds::dsTreeNode_s* node = first; node != nullptr; node = node->nextSiblingPtr) {
      avatarInst_s* const avatar = AvatarOfTickTreeNode(node);
      if (modding::avatars::IsModAvatar(*avatar)) {
        continue;
      }
      stream->isSerialisingLoop = 1;
      obj::objInst_s* child = &avatar->objectInstance;
      serialise::serialiseStreamRW_ObjectX(stream, &child, "childAvatar", nullptr);
      stream->isSerialisingLoop = 0;
    }
  }
  serialise::serialiseStreamRW_EndStructureX2(stream);
}

// The lifetime, the package the avatar opened (a read loads its bundles again and marks it open) and whether it was
// taken out of the visible lists. The load unit the original keeps on its frame is a native allocation for the call.
void SerialiseLifetimeAndPackage(serialiseStream_s* stream, avatarInst_s* inst) {
  avatarLifetime_s* lifetime = &inst->_lifetime;
  SerialiseSubStructure(stream, lifetime, "_lifetime", kNodeGroup, 0, [&] {
    serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(avatarLifetime_s));
    serialise::RWFloat(stream, &lifetime->secs, "secs");
    serialise::RWInt(stream, &lifetime->ticks, "ticks");
  });
  audio::assetId_Serialise(stream, inst->rootEntityAid);
  if (IsReadStream(stream)) {
    if (asset::LoadAid(inst->rootEntityAid) != 0) {
      asset::assetDbPackageManagerLoadUnit_s* unit = New<asset::assetDbPackageManagerLoadUnit_s>();
      asset::assetDbPackageManagerLoadBundlesX(inst->rootEntityAid, unit, 1, 0);
      Delete(unit);
    }
    inst->loadedBundleUsingAid = 1;
  }
  serialise::RWBool(stream, &inst->wasRemovedFromVisibleLists, "wasRemovedFromVisibleLists");
}

}  // namespace

// avatarInst_Serialise(stream, inst): every saved part of an avatar in the original's order: its placement, transform
// and flags, animation mixer and parts, handle unit, vertex path and expressions, the avatars hanging on it, its
// lifetime and package. A read makes the attach and handle unit, rehangs the children and reloads the package's
// bundles. Returns 1.
int32_t avatarInst_Serialise(serialiseStream_s* stream, avatarInst_s* inst) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(avatarInst_s));
  SerialisePlacement(stream, inst);
  SerialiseTransform(stream, inst);
  SerialiseParts(stream, inst);
  SerialiseHandleAndPaths(stream, inst);
  SerialiseChildren(stream, inst);
  SerialiseLifetimeAndPackage(stream, inst);
  return 1;
}
DETIP_NATIVE(sub_821E5A20, avatarInst_Serialise);

}  // namespace detip::native::avatar
