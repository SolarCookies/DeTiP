// scenegraph_visibility, native: which of an instance's draw nodes are drawn: a cull tree walked against the view
// frustum, its visible nodes picking their LOD nodes and enabling them (and their parents) when the instance's switches
// allow; the same walk for the shadow casters a light's frustum and the view can both see; and the switch that picks
// the geometry an accessory box fits.
//
// The original walks keep their stack of siblings in their own frame (or, in the leaf function, below the stack
// pointer); natively it is a local array as deep as any of those frames had room for.

#include <bit>
#include <algorithm>
#include <cmath>

#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/scenegraph/scenegraph.h"
#include "game/scenegraph/scenegraph_pending.h"
#include "lib/intersect/intersect.h"
#include "ml/ml_vec_ops.h"
#include "render/render_quality.h"
#include "core/native.h"

namespace detip::native::scenegraph {

namespace {

constexpr float kFarLodDistance = 7900.0f;                                   // 0x82161884
constexpr float kThird = std::bit_cast<float>(0x3EAAAAABu);                  // 0x821612D0, 1/3
constexpr float kSteepestLightY = std::bit_cast<float>(0xBD4CCCCDu);         // 0x82161888, -0.05
constexpr float kMinSweepSquared = std::bit_cast<float>(0x3C23D70Au);        // 0x820E62A4, 0.01

// The sweep's steps toward the ground: the box where it is, then three thirds of the way.
constexpr int kSweepTests = 4;

// The deepest stack of siblings a cull tree walk keeps (the original's frames have room for 36 to 88).
constexpr int kCullStackSize = 88;

// A cull tree walk's stack of siblings, its first slot holding the root, which ends the walk when popped.
struct CullStack {
  ndVisGroup_s* slots[kCullStackSize];
  ndVisGroup_s** top;

  explicit CullStack(ndVisGroup_s* root) : top(slots) { *top++ = root; }

  // The next node of a depth first walk: the first child (its next sibling pushed), else the next sibling, else the
  // sibling popped off the stack.
  ndVisGroup_s* Next(const ndVisGroup_s* node) {
    ndVisGroup_s* child = node->child;
    ndVisGroup_s* sibling = node->sibling;
    if (child != nullptr) {
      if (sibling != nullptr) {
        *top++ = sibling;
      }
      return child;
    }
    if (sibling != nullptr) {
      return sibling;
    }
    return *--top;
  }
};

ndVisGroupAABB_s* AsAABB(ndVisGroup_s* node) {
  return reinterpret_cast<ndVisGroupAABB_s*>(node);
}

// A cull node's i-th LOD node: the draw node its target id names.
ndGroup_s* LodNode(const ndVisGroup_s* cullNode, const Ptr<ndGroup_s>* nodes, int32_t i) {
  return nodes[cullNode->targetNodeIdList[i]];
}

// The geometry node a draw node is, when it is a geometry or fur geometry node with switch conditions.
const ndGeometry_s* SwitchedGeometry(const ndGroup_s* node) {
  if (node->type != kNodeGeometry && node->type != kNodeFurGeometry) {
    return nullptr;
  }
  const ndGeometry_s* geometry = reinterpret_cast<const ndGeometry_s*>(node);
  return geometry->numSwitchConditions != 0 ? geometry : nullptr;
}

// Whether every switch condition of a geometry node holds: switch s is two bits of the switch bytes, at bit 2s.
bool SwitchesAllow(const ndGeometry_s* node, const uint8_t* switches) {
  const int32_t count = node->numSwitchConditions;
  for (int32_t j = 0; j < count; ++j) {
    const int32_t bit = static_cast<int32_t>(node->switchIds[j]) * 2;
    const int32_t wanted = node->switchValues[j];
    const int32_t byte = bit / 8;  // srawi and addze: toward zero
    const uint32_t shift = static_cast<uint32_t>(bit - byte * 8) & 0xFF;
    const uint32_t value = switches[byte];
    const uint32_t shifted = (shift & 0x20) != 0 ? 0u : value >> (shift & 0x3F);
    if (static_cast<int32_t>(shifted & 0x3) != wanted) {
      return false;
    }
  }
  return true;
}

// A node enabled, and its parents up to the first one already enabled.
void EnableWithParents(scenegraphInst_s* inst, ndGroup_s* node) {
  int32_t* visArray = inst->visArray;
  do {
    visArray[node->id] = 1;
    node = node->parent;
  } while (node != nullptr && visArray[node->id] == 0);
}

// The box a shadow test moves, the direction its last step pushes it along, and the frustum test's culling plane.
struct ShadowSweep {
  uint8_t inside;
  mlVec boxMax;
  mlVec boxMin;
  mlVec direction;
};

bool BoxInFrustum(const mlFrustum_s* frustum, const mlVec* boxMin, const mlVec* boxMax, uint8_t* inside) {
  return intersect::intrStaticFrustumAABBInexact(frustum, boxMin, boxMax, inside) != 0;
}

void MoveBox(ShadowSweep& sweep, mlVec& boxMin, mlVec& boxMax, const float (&step)[3]) {
  boxMin = {boxMin.x + step[0], boxMin.y + step[1], boxMin.z + step[2]};
  boxMax = {boxMax.x + step[0], boxMax.y + step[1], boxMax.z + step[2]};
  sweep.boxMin = boxMin;
  sweep.boxMax = boxMax;
}

// Whether the shadow a bounded cull node casts along lightDir reaches viewFrustum. The distance from the box's middle
// height down to the ground along the light (the light kept at least 0.05 downward) is split in thirds, and the box is
// tested where it is and moved a third at a time, four tests in all. When the light is not straight down, a fifth test
// moves the box on by its own diagonal along the light's horizontal direction.
bool ShadowReachesFrustum(ShadowSweep& sweep, const ndVisGroupAABB_s* node, const mlVec* lightDir, const mlFrustum_s* viewFrustum) {
  const float middle = (node->boundsMax.y + node->boundsMin.y) * 0.5f;
  const float height = std::max(0.0f, middle);
  const float lightY = lightDir->y;
  const float fall = std::min(kSteepestLightY, lightY);
  mlVec boxMin = node->boundsMin;
  mlVec boxMax = node->boundsMax;
  const float third = height / -fall * kThird;
  const float stepX = lightDir->x * third;
  const float stepZ = lightDir->z * third;
  sweep.direction.x = stepX;
  sweep.direction.z = stepZ;
  sweep.boxMin = boxMin;
  sweep.boxMax = boxMax;

  const float stepY = lightY * third;
  const float step[3] = {stepX, stepY, stepZ};
  for (int test = 0; test < kSweepTests; ++test) {
    if (BoxInFrustum(viewFrustum, &sweep.boxMin, &sweep.boxMax, &sweep.inside)) {
      return true;
    }
    MoveBox(sweep, boxMin, boxMax, step);
  }

  sweep.direction.y = 0.0f;
  if (!(stepX * stepX + stepZ * stepZ > kMinSweepSquared)) {
    return false;
  }
  const float diagonal = Distance(node->boundsMax, node->boundsMin);
  ml::mlVecMeNormalize(&sweep.direction);
  const float push[3] = {sweep.direction.x * diagonal, diagonal * sweep.direction.y, diagonal * sweep.direction.z};
  MoveBox(sweep, boxMin, boxMax, push);
  return BoxInFrustum(viewFrustum, &sweep.boxMin, &sweep.boxMax, &sweep.inside);
}

}  // namespace

// scenegraphInstSelectNodeLOD(node, inst, distance): the level of detail a geometry node with levels draws with, from how
// far its centre is from the eye in the model's own scale, at least `distance` (or the instance's override): the first
// level whose distance it has not reached, and the last past them all. With indices at that level, the tessellation
// too: the ramp's near factor up to its near distance, its far factor past its far distance, in between in between.
void scenegraphInstSelectNodeLOD(ndGroup_s* node, scenegraphInst_s* inst, float distance) {
  if (node->type != kNodeGeometry && node->type != kNodeFurGeometry) {
    return;
  }
  const ndGeometry_s* const geometry = reinterpret_cast<const ndGeometry_s*>(node);
  if (geometry->indices != nullptr) {
    return;
  }
  float at = inst->lodDistanceOverride;
  if (inst->useLodDistanceOverride == 0) {
    const scenegraphDrawStaticWorkspace_s* const ws = scenegraphDrawGetWorkspace();
    const float basisScale = scenegraphDrawGetBasisMtxScale();
    const mlVec& c = geometry->centre;
    const mlVec centre = TransformPoint(c, ws->basis);
    at = std::max(Distance(ws->cameraPosition, centre) / (basisScale == 0.0f ? 1.0f : basisScale), distance);
  }
  // The LOD Distance option (render_quality.h): each level holds out to that many times its distance; 0 keeps the most
  // detailed level, as a node at the eye picks. Only the drawing reads the level the node picks.
  if (const float lod = render::quality::LodDistance(); lod <= 0.0f) {
    at = 0.0f;
  } else if (lod != 1.0f) {
    at /= lod;
  }
  int32_t level = 0;
  while (level < static_cast<int32_t>(kGeometryLodDistances) && at >= geometry->lodDistances[level]) {
    ++level;
  }
  scenegraphInstLODUnit_s& unit = inst->lodUnitArray[node->id];
  unit.lodLevel = level;
  if (geometry->lods[level].numIndices == 0) {
    return;
  }
  const float nearDistance = geometry->tessellationRamp[0];
  const float farDistance = geometry->tessellationRamp[1];
  const float farFactor = geometry->tessellationRamp[2];
  const float nearFactor = geometry->tessellationRamp[3];
  if (at < nearDistance) {
    unit.tessellationLevel = nearFactor;
  } else if (at > farDistance) {
    unit.tessellationLevel = farFactor;
  } else {
    unit.tessellationLevel = (1.0f - (at - nearDistance) / (farDistance - nearDistance)) * (nearFactor - farFactor) + farFactor;
  }
}
DETIP_NATIVE(sub_8227AD70, scenegraphInstSelectNodeLOD);

// scenegraphInstEnableVisibleNodes(cullNode, inst, switches): each of the cull node's LOD nodes picks its level (at
// distance 1) and the node it leaves in its slot is enabled with its parents, unless it is a geometry node whose switch
// conditions fail.
void scenegraphInstEnableVisibleNodes(ndVisGroup_s* cullNode, scenegraphInst_s* inst, const uint8_t* switches) {
  const Ptr<ndGroup_s>* nodes = inst->nodeArray;
  for (int32_t i = 0; i < static_cast<int32_t>(cullNode->targetNodeIdListSize); ++i) {
    scenegraphInstSelectNodeLOD(LodNode(cullNode, nodes, i), inst, 1.0f);
    ndGroup_s* node = LodNode(cullNode, nodes, i);
    const ndGeometry_s* geometry = SwitchedGeometry(node);
    if (geometry != nullptr && !SwitchesAllow(geometry, switches)) {
      continue;
    }
    EnableWithParents(inst, node);
  }
}
DETIP_NATIVE(sub_8227AF90, scenegraphInstEnableVisibleNodes);

// scenegraphInstCullTreeEnable(root, inst, switches, frustum): the cull tree walked depth first: always visible nodes,
// and bounded ones the frustum may see (all of them without a frustum), enable their visible nodes; a bounded node
// outside picks its LOD nodes' levels at the far distance. The walk ends back at the root.
void scenegraphInstCullTreeEnable(ndVisGroup_s* root, scenegraphInst_s* inst, const uint8_t* switches, const mlFrustum_s* frustum) {
  CullStack stack(root);
  ndVisGroup_s* node = root;
  do {
    if (node->type == kVisAlways) {
      scenegraphInstEnableVisibleNodes(node, inst, switches);
    } else if (node->type == kVisAABB) {
      uint8_t inside = 0;
      const ndVisGroupAABB_s* bounded = AsAABB(node);
      if (frustum == nullptr || BoxInFrustum(frustum, &bounded->boundsMin, &bounded->boundsMax, &inside)) {
        scenegraphInstEnableVisibleNodes(node, inst, switches);
      } else {
        const Ptr<ndGroup_s>* nodes = inst->nodeArray;
        for (int32_t i = 0; i < static_cast<int32_t>(node->targetNodeIdListSize); ++i) {
          scenegraphInstSelectNodeLOD(LodNode(node, nodes, i), inst, kFarLodDistance);
        }
      }
    }
    node = stack.Next(node);
  } while (node->type != kVisRoot);
}
DETIP_NATIVE(sub_8227B108, scenegraphInstCullTreeEnable);

// scenegraphInstEnableShadowCasterNodes(root, inst, switches, lightFrustum, lightDir, viewFrustum): the cull tree walked
// as scenegraphInstCullTreeEnable walks it, enabling the nodes that cast a shadow the view can see: always visible
// nodes, every bounded node without a light frustum, and bounded nodes inside the light frustum whose shadow, swept
// along the light toward the ground, reaches the view frustum.
void scenegraphInstEnableShadowCasterNodes(ndVisGroup_s* root, scenegraphInst_s* inst, const uint8_t* switches, const mlFrustum_s* lightFrustum, const mlVec* lightDir, const mlFrustum_s* viewFrustum) {
  ShadowSweep sweep;
  CullStack stack(root);
  ndVisGroup_s* node = root;
  do {
    bool enable = node->type == kVisAlways;
    if (node->type == kVisAABB) {
      const ndVisGroupAABB_s* bounded = AsAABB(node);
      sweep.inside = 0;
      if (lightFrustum == nullptr) {
        enable = true;
      } else if (BoxInFrustum(lightFrustum, &bounded->boundsMin, &bounded->boundsMax, &sweep.inside)) {
        enable = ShadowReachesFrustum(sweep, bounded, lightDir, viewFrustum);
      }
    }
    if (enable) {
      scenegraphInstEnableVisibleNodes(node, inst, switches);
    }
    node = stack.Next(node);
  } while (node->type != kVisRoot);
}
DETIP_NATIVE(sub_8227B238, scenegraphInstEnableShadowCasterNodes);

// scenegraphVisibilityFindSwitchForNodeWithAABB(sg, inst, aabbMin, aabbMax): the switch that picks the geometry an
// accessory box fits. The scene graph's cull tree is walked depth first; the first bounded node whose corners are
// within 1 in all of both distances (its min to aabbMin plus its max to aabbMax) and that has a geometry node with
// switch conditions among its LOD nodes gives that node's first switch. -1 when none.
int32_t scenegraphVisibilityFindSwitchForNodeWithAABB(const dbScenegraph_s* sg, const scenegraphInst_s* inst, const mlVec* aabbMin, const mlVec* aabbMax) {
  ndVisGroup_s* node = sg->visRoot;
  CullStack stack(node);
  do {
    if (node->type == kVisAABB) {
      const ndVisGroupAABB_s* bounded = AsAABB(node);
      const float minDistance = Distance(*aabbMin, bounded->boundsMin);
      const float maxDistance = Distance(*aabbMax, bounded->boundsMax);
      if (minDistance + maxDistance < 1.0f) {
        const int32_t count = node->targetNodeIdListSize;
        const Ptr<ndGroup_s>* nodes = inst->nodeArray;
        for (int32_t i = 0; i < count; ++i) {
          const ndGeometry_s* geometry = SwitchedGeometry(LodNode(node, nodes, i));
          if (geometry != nullptr) {
            return geometry->switchIds[0];
          }
        }
      }
    }
    node = stack.Next(node);
  } while (node->type != kVisRoot);
  return -1;
}
DETIP_NATIVE(sub_8227B530, scenegraphVisibilityFindSwitchForNodeWithAABB);

}  // namespace detip::native::scenegraph
