// scene_visibility_astar, native: whether one point of the scene can see another across its A* graph: between
// positions, from an avatar, between avatars, from a node, between nodes, and to any node a cylinder stands on. Each
// asks _sceneVisibilityAStarPPCheck (scene_visibility_astar_pp.cpp) for the line between the two.

#include "game/astar/astar_support.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_misc_pending.h"
#include "game/scene/scene_types.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::scene {

namespace {

// The flags the check takes: the debug override's while it is set, else the caller's.
uint32_t Flags(uint32_t flags) {
  const sceneVisibilityAStarDebug_s* debug = sceneVisibilityAStarGetDebug();
  return debug->overridden != 0 ? debug->flags : flags;
}

// How the avatar's pinata affects the graph (its juice's isAffectingAStar), 0 without juice.
uint32_t Affect(const avatar::avatarInst_s* avatar) {
  const pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(avatar);
  return juice != nullptr ? juice->isAffectingAStar : 0;
}

// The object tag of an avatar, the obj part every avatar starts with.
uint32_t ObjTag(const avatar::avatarInst_s* avatar) {
  return reinterpret_cast<const obj::objInst_s*>(avatar)->tag;
}

// The position of node of the scene's graph into out.
void NodePosition(const app::appScene_s* scene, int32_t node, ml::mlVec* out) {
  const astar::aStarNodeData_s* data = astar::Node(scene->aStar.data, node);
  *out = data->position;
}

}  // namespace

// sceneVisibilityAStarGetDebug(): the debug override of the checks' flags, made cleared on first use as the guest's two
// words start cleared.
sceneVisibilityAStarDebug_s* sceneVisibilityAStarGetDebug() {
  static sceneVisibilityAStarDebug_s* const debug = New<sceneVisibilityAStarDebug_s>();
  return debug;
}

// sceneVisibilityAStarCheck(scene, sourcePosition, destinationPosition, flags, surfaceTable): whether the destination
// can be seen from the source.
int32_t sceneVisibilityAStarCheck(app::appScene_s* scene, const ml::mlVec* sourcePosition, const ml::mlVec* destinationPosition, uint32_t flags, const astar::aStarSurfaceTable_s* surfaceTable) {
  return _sceneVisibilityAStarPPCheck(scene, sourcePosition, destinationPosition, Flags(flags), nullptr, nullptr, 0, surfaceTable);
}
DETIP_NATIVE(sub_82270308, sceneVisibilityAStarCheck);

// sceneVisibilityAStarCheckWithExclusions(scene, sourcePosition, destinationPosition, flags, ignoreRegion,
// surfaceTable): the same with the regions blocking, past ignoreRegion. The debug override's flags replace the region
// flag too.
int32_t sceneVisibilityAStarCheckWithExclusions(app::appScene_s* scene, const ml::mlVec* sourcePosition, const ml::mlVec* destinationPosition, uint32_t flags, const sceneRegion_s* ignoreRegion, const astar::aStarSurfaceTable_s* surfaceTable) {
  return _sceneVisibilityAStarPPCheck(scene, sourcePosition, destinationPosition, Flags(flags | kVisibilityCheckRegions), ignoreRegion, nullptr, 0, surfaceTable);
}
DETIP_NATIVE(sub_82270338, sceneVisibilityAStarCheckWithExclusions);

// sceneVisibilityAStarCheckEx(scene, sourcePosition, destinationPosition, flags, lastClear, surfaceTable): the same,
// the position of the last clear node going to lastClear (when given) when the line is blocked.
int32_t sceneVisibilityAStarCheckEx(app::appScene_s* scene, const ml::mlVec* sourcePosition, const ml::mlVec* destinationPosition, uint32_t flags, ml::mlVec* lastClear, const astar::aStarSurfaceTable_s* surfaceTable) {
  return _sceneVisibilityAStarPPCheck(scene, sourcePosition, destinationPosition, Flags(flags), nullptr, lastClear, 0, surfaceTable);
}
DETIP_NATIVE(sub_82270368, sceneVisibilityAStarCheckEx);

// sceneVisibilityAStarCheckFromAvatar(avatarFrom, destinationPosition, flags, ignoreRegion, surfaceTable): whether the
// destination can be seen from the avatar, with the avatar's own pinata taken off the graph meanwhile; regions with the
// avatar's tag as their id count.
int32_t sceneVisibilityAStarCheckFromAvatar(avatar::avatarInst_s* avatarFrom, const ml::mlVec* destinationPosition, uint32_t flags, const sceneRegion_s* ignoreRegion, const astar::aStarSurfaceTable_s* surfaceTable) {
  ml::mlVec source;
  avatar::avatarPosGet(avatarFrom, &source);
  const uint32_t affect = Affect(avatarFrom);
  pinataobj::pinataobjAffectAStar(avatarFrom, 0);
  const uint32_t tag = ObjTag(avatarFrom);
  const int32_t visible = _sceneVisibilityAStarPPCheck(avatar::avatarInstGetScene(avatarFrom), &source, destinationPosition, Flags(flags), ignoreRegion, nullptr, tag, surfaceTable);
  pinataobj::pinataobjAffectAStar(avatarFrom, affect);
  return visible;
}
DETIP_NATIVE(sub_82270398, sceneVisibilityAStarCheckFromAvatar);

// sceneVisibilityAStarCheckFromAvatarToAvatar(avatarFrom, avatarTo, flags, ignoreRegion, surfaceTable): whether the one
// sees the other, both their pinatas off the graph meanwhile. The retail build checks with flags 1 and no region.
int32_t sceneVisibilityAStarCheckFromAvatarToAvatar(avatar::avatarInst_s* avatarFrom, avatar::avatarInst_s* avatarTo, [[maybe_unused]] uint32_t flags, [[maybe_unused]] const sceneRegion_s* ignoreRegion, const astar::aStarSurfaceTable_s* surfaceTable) {
  const uint32_t affectFrom = Affect(avatarFrom);
  const uint32_t affectTo = Affect(avatarTo);
  pinataobj::pinataobjAffectAStar(avatarFrom, 0);
  pinataobj::pinataobjAffectAStar(avatarTo, 0);
  ml::mlVec destination;
  avatar::avatarPosGet(avatarTo, &destination);
  const int32_t visible = sceneVisibilityAStarCheckFromAvatar(avatarFrom, &destination, kVisibilityCheckSolid, nullptr, surfaceTable);
  pinataobj::pinataobjAffectAStar(avatarFrom, affectFrom);
  pinataobj::pinataobjAffectAStar(avatarTo, affectTo);
  return visible;
}
DETIP_NATIVE(sub_82270440, sceneVisibilityAStarCheckFromAvatarToAvatar);

// sceneVisibilityAStarCheckFromNode(scene, sourceNode, destinationPosition, flags, surfaceTable): whether the
// destination can be seen from the node; 0 for no node (-1).
int32_t sceneVisibilityAStarCheckFromNode(app::appScene_s* scene, int32_t sourceNode, const ml::mlVec* destinationPosition, uint32_t flags, const astar::aStarSurfaceTable_s* surfaceTable) {
  if (sourceNode == -1) {
    return 0;
  }
  ml::mlVec source;
  NodePosition(scene, sourceNode, &source);
  return _sceneVisibilityAStarPPCheck(scene, &source, destinationPosition, Flags(flags), nullptr, nullptr, 0, surfaceTable);
}
DETIP_NATIVE(sub_822704F0, sceneVisibilityAStarCheckFromNode);

// sceneVisibilityAStarCheckFromNodeToNode(scene, sourceNode, destinationNode, flags, surfaceTable): whether the one node
// sees the other; 0 when either is none. The retail build checks with flags 1.
int32_t sceneVisibilityAStarCheckFromNodeToNode(app::appScene_s* scene, int32_t sourceNode, int32_t destinationNode, [[maybe_unused]] uint32_t flags, const astar::aStarSurfaceTable_s* surfaceTable) {
  if (sourceNode == -1 || destinationNode == -1) {
    return 0;
  }
  ml::mlVec source;
  ml::mlVec destination;
  NodePosition(scene, sourceNode, &source);
  NodePosition(scene, destinationNode, &destination);
  return _sceneVisibilityAStarPPCheck(scene, &source, &destination, Flags(kVisibilityCheckSolid), nullptr, nullptr, 0, surfaceTable);
}
DETIP_NATIVE(sub_82270588, sceneVisibilityAStarCheckFromNodeToNode);

// sceneVisibilityAStarIsCylinderVisible(scene, cyl, currentPos, flags, surfaceTable): whether currentPos can be seen
// from any node within the cylinder's radius of its base; 1 when it stands on none.
int32_t sceneVisibilityAStarIsCylinderVisible(app::appScene_s* scene, const prim::PrimCylinder_s* cyl, const ml::mlVec* currentPos, uint32_t flags, const astar::aStarSurfaceTable_s* surfaceTable) {
  astar::aStarNodeList_s* list = sceneAStarListGrabNodes(&scene->aStar, &cyl->base, 0.0f, cyl->radius);
  if (list == nullptr) {
    return 1;
  }
  const uint16_t* const top = reinterpret_cast<const uint16_t*>(list->nodeList.top.get());
  bool visible = false;
  for (const uint16_t* unit = reinterpret_cast<const uint16_t*>(list->nodeList.base.get()); unit < top; ++unit) {
    if (sceneVisibilityAStarCheckFromNode(scene, static_cast<int32_t>(*unit >> 1), currentPos, flags, surfaceTable) != 0) {
      visible = true;
      break;
    }
  }
  ds::dsList2Destruct(&list->nodeList);
  gl::glMemFree(list);
  return visible ? 1 : 0;
}
DETIP_NATIVE(sub_82270658, sceneVisibilityAStarIsCylinderVisible);

}  // namespace detip::native::scene
