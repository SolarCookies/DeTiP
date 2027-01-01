// scene_obj_deflect, native: scene objects pushing each other apart (the deflect cylinders). An avatar moving as a
// stack of cylinders asks the scene partition for every avatar near them; each one's deflect volumes (poles and boxes)
// push the cylinders out, and the pushes, the avatars touched and their points of contact are gathered in the deflect
// workspace.

#include <algorithm>
#include <cmath>
#include <cfloat>

#include "game/ml/ml_serialise.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_obj_pending.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "ml/ml_vec_b3.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::scene {

namespace {

using ml::mlVec;
using prim::PrimCylinder_s;

constexpr float kTouching = 0.00001f;      // 0x821613DC: centres closer than this count as touching
constexpr float kTouchGap = 0.01f;         // 0x820E62A4
constexpr float kFaceMargin = 0.1f;        // 0x8215C720: how far past a box face a cylinder is pushed
constexpr float kLargest = FLT_MAX;        // 0x82161304
constexpr float kCornerRadius = 0.001f;    // 0x8204A4A0: the sphere tested against the box at either end of the move
constexpr mlVec kOrigin = {0.0f, 0.0f, 0.0f};  // 0x820EB760: the box's centre in its own space

// The partition lists a push searches (scenePartition_ListType_Avatar).
constexpr uint32_t kListTypeAvatar = 1;

// What sceneObjDeflectCylinderPush hands the partition callback (a local of the push).
struct DeflectContext_s {
  sceneObjDeflectWorkspace_s* workspace;
  avatar::avatarInst_s* avatar;  // the avatar deflecting, or null
  mlVec* basePosition;
  PrimCylinder_s* cylinders;
  const mlVec* initialBase;  // per cylinder: where its base was before the move
  int32_t numberOfCylinders;
  mlVec* deflection;         // the sum of the pushes
  PrimCylinder_s cull;       // the cylinder around them all
  const mlVec* avatarOffset;  // the base position less the avatar's, or null (_avatarDeflectTest does not read it)
  uint32_t restart;          // set by a box push: the caller tests again
};

// The point moved to the box's `side` (0 +x, 1 -x, 2 +z, 3 -z): onto that face, pushed out by the radius and a margin
// (mlIntersectClampPointToPlane inlined).
mlVec ClampToSide(const mlVec* axes, const mlVec& extents, uint32_t side, float radius, const mlVec& point) {
  const bool alongX = side < 2;
  const mlVec& axis = alongX ? axes[0] : axes[2];
  const mlVec normal = (side & 1) == 0 ? axis : -axis;
  const float distance = (alongX ? extents.x : extents.z) + radius + kFaceMargin;
  return point - normal * (Dot(normal, point) - distance);
}

}  // namespace

// sceneObjDeflectCalculateCullCylinder(basePosition, cylinders, numberOfCylinders, cullCylinder): an upright cylinder
// standing on the base position around all the cylinders: from the lowest base to the highest top, as wide as the
// farthest edge across.
void sceneObjDeflectCalculateCullCylinder(const mlVec* basePosition, const PrimCylinder_s* cylinders, int32_t numberOfCylinders, PrimCylinder_s* cullCylinder) {
  float bottom = basePosition->y;
  float top = bottom;
  float radius = 0.0f;
  if (numberOfCylinders > 0) {
    for (int32_t i = 0; i < numberOfCylinders; ++i) {
      const PrimCylinder_s& cylinder = cylinders[i];
      radius = std::max(radius, DistanceXZ(cylinder.base, *basePosition) + cylinder.radius);
      bottom = std::min(bottom, cylinder.base.y);
      const float cylinderTop = cylinder.axis.y + cylinder.base.y;
      top = std::max(cylinderTop, top);
    }
  }
  cullCylinder->head.type = prim::kPrimTypeCylinder;
  cullCylinder->head.size = static_cast<uint8_t>(sizeof(PrimCylinder_s));
  cullCylinder->head.valid = 1;
  cullCylinder->base = {basePosition->x, bottom, basePosition->z};
  cullCylinder->axis = {0.0f, top - bottom, 0.0f};
  cullCylinder->radius = radius;
}
DETIP_NATIVE(sub_82263CA0, sceneObjDeflectCalculateCullCylinder);

// sceneObjDeflectCylinderPush(workspace, avatarDeflecting, basePosition, cylinders, cylinderInitialBase,
// numberOfCylinders, deflectionDelta, restartDeflectionTest): the cylinders pushed out of every avatar the partition
// finds around their cull cylinder (meScenePartitionDeflectCallback), the sum of the pushes in *deflectionDelta. The
// partition is locked with a free iteration slot (scenePartitionLockThread inlined: slot 0, without taking it, when all
// three are taken), and the slot is given back after (scenePartitionUnlockThread). 1 when any avatar was touched.
int32_t sceneObjDeflectCylinderPush(sceneObjDeflectWorkspace_s* workspace, avatar::avatarInst_s* avatarDeflecting, mlVec* basePosition, PrimCylinder_s* cylinders, const mlVec* cylinderInitialBase, int32_t numberOfCylinders, mlVec* deflectionDelta, int32_t* restartDeflectionTest) {
  DeflectContext_s context{};
  context.initialBase = cylinderInitialBase;
  context.workspace = workspace;
  context.basePosition = basePosition;
  context.numberOfCylinders = numberOfCylinders;
  context.cylinders = cylinders;
  context.avatar = avatarDeflecting;
  context.deflection = deflectionDelta;
  workspace->numContactAvatars = 0;
  context.restart = 0;
  sceneObjDeflectCalculateCullCylinder(basePosition, cylinders, numberOfCylinders, &context.cull);

  mlVec offset;
  if (avatarDeflecting != nullptr) {
    mlVec avatarPos;
    avatar::avatarPosGet(avatarDeflecting, &avatarPos);
    offset = *basePosition - avatarPos;
    context.avatarOffset = &offset;
  } else {
    context.avatarOffset = nullptr;
  }

  // The box the cull cylinder fills.
  const PrimCylinder_s& cull = context.cull;
  const float radius = cull.radius;
  *deflectionDelta = {};
  mlVec low{cull.base.x - radius, cull.base.y, cull.base.z - radius};
  mlVec high{cull.base.x + radius, cull.base.y + cull.axis.y, cull.base.z + radius};

  scenePartitionCubeWorkspace_s* partition = &workspace->scene->partition;
  int32_t* locked = partition->_common.isLocked;
  uint32_t slot = 0;
  for (uint32_t i = 0; i < 3; ++i) {
    if (locked[i] == 0) {
      slot = i;
      locked[i] = 1;
      break;
    }
  }
  ml::mlIntVec_s cubeMin;
  ml::mlIntVec_s cubeMax;
  scenePartition_meCalculateCubeMinMax(partition, &low, &high, 0.0f, &cubeMin, &cubeMax);
  scenePartition_meCommonIterator(partition, &cubeMin, &cubeMax, kListTypeAvatar, meScenePartitionDeflectCallback, slot, &context);
  locked[slot] = 0;

  *restartDeflectionTest = static_cast<int32_t>(context.restart);
  return workspace->numContactAvatars > 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82263D80, sceneObjDeflectCylinderPush);

// sceneObjDeflectCylindersApart(a, b) (name proposed): 1 when the two cylinders do not overlap: one wholly above the
// other, or their centres across at least the sum of their radii apart; centres on top of each other count as 0.01
// inside that sum (so they overlap).
int32_t sceneObjDeflectCylindersApart(const PrimCylinder_s* a, const PrimCylinder_s* b) {
  const float aBottom = a->base.y;
  const float bBottom = b->base.y;
  if (bBottom > a->axis.y + aBottom) {
    return 1;
  }
  if (b->axis.y + bBottom < aBottom) {
    return 1;
  }
  const float reach = a->radius + b->radius;
  float distance = DistanceXZ(a->base, b->base);
  if (distance < kTouching) {
    distance = reach - kTouchGap;
  }
  return distance < reach ? 0 : 1;
}
DETIP_NATIVE(sub_82263F38, sceneObjDeflectCylindersApart);

// sceneObjDeflectPoleCullTest(workspace, pole, testCylinder, localDeflectionDelta, delta): the cylinder, moved by the
// pushes so far, against an upright pole (its radius also its half height): when they overlap, *delta is the flat push
// that moves the cylinder to touch the pole from where it stands (straight along +x when the centres coincide). 1 when
// it pushes. workspace is not read.
int32_t sceneObjDeflectPoleCullTest([[maybe_unused]] sceneObjDeflectWorkspace_s* workspace, const avatar::avatarVolumePole_s* pole, const PrimCylinder_s* testCylinder, const mlVec* localDeflectionDelta, mlVec* delta) {
  const mlVec* centre = avatar::avatarVolumePoleGetCentre(pole);
  const mlVec base = testCylinder->base + *localDeflectionDelta;
  const float half = avatar::avatarVolumePoleGetRadius(pole);
  if (base.y > centre->y + half) {
    return 0;
  }
  if (testCylinder->axis.y + base.y < centre->y - half) {
    return 0;
  }
  const float reach = testCylinder->radius + half;
  mlVec push{base.x - centre->x, 0.0f, base.z - centre->z};
  float distance = LengthXZ(push);
  if (distance < kTouching) {
    push.x = 1.0f;
    distance = reach - kTouchGap;
  }
  if (!(distance < reach)) {
    return 0;
  }
  ml::mlVecMeSetLength(&push, reach);
  *delta = {centre->x + push.x - base.x, 0.0f, centre->z + push.z - base.z};
  return 1;
}
DETIP_NATIVE(sub_82263FD0, sceneObjDeflectPoleCullTest);

// sceneObjDeflectPoleBoxTest(workspace, box, testCylinder, cylinderInitialBase, localDeflectionDelta, delta): the
// cylinder, moved by the pushes so far, against an avatar's deflect box. When it overlaps the box in height and its
// flat move from the initial base crosses the box's faces (or either end of the move, grown by the radius toward the
// other, is inside it), *delta is the flat push onto the face it crossed (or the face nearest the moved base) and the
// workspace's next point of contact is set; 1 then.
int32_t sceneObjDeflectPoleBoxTest(sceneObjDeflectWorkspace_s* workspace, const avatar::avatarVolumeBox_s* box, const PrimCylinder_s* testCylinder, const mlVec* cylinderInitialBase, const mlVec* localDeflectionDelta, mlVec* delta) {
  const mlVec* centre = avatar::avatarVolumeBoxGetCentre(box);
  const mlVec* extents = avatar::avatarVolumeBoxGetExtents(box);
  const mlVec* axes = avatar::avatarVolumeBoxGetAxes(box);
  const float radius = testCylinder->radius;
  const mlVec base = testCylinder->base + *localDeflectionDelta;
  if (base.y > centre->y + extents->y) {
    return 0;
  }
  if (testCylinder->axis.y + base.y < centre->y - extents->y) {
    return 0;
  }

  // The move, flat and from the box's centre: from the initial base (start) to the moved base (moved).
  mlVec moved{base.x - centre->x, 0.0f, base.z - centre->z};
  mlVec start{cylinderInitialBase->x - centre->x, 0.0f, cylinderInitialBase->z - centre->z};
  float fraction = 0.0f;  // how far along the move it meets the box
  uint32_t side = 0;       // which face it meets: 0 +x, 1 -x, 2 +z, 3 -z
  const int32_t crossed = ml::mlIntersectMovingCircleWithBox(&start, &moved, radius, &axes[0], &axes[2], extents->x, extents->z, &fraction, &side);

  mlVec contact{};
  if (crossed == 0) {
    // The move stays outside the faces: it pushes only when either end, grown by the radius toward the other, is in
    // the box; then onto whichever face is nearest the moved base.
    mlVec direction = moved - start;
    ml::mlVecMeSetLength(&direction, radius);
    const mlVec startEnd = start + direction;
    const mlVec movedEnd = moved + direction;
    const float* boxAxes = reinterpret_cast<const float*>(axes);  // the three axes, nine floats in a row
    if (ml::intrStaticSphereOBB(&startEnd, kCornerRadius, &kOrigin, extents, boxAxes) == 0) {
      if (ml::intrStaticSphereOBB(&movedEnd, kCornerRadius, &kOrigin, extents, boxAxes) == 0) {
        return 0;
      }
    }
    float nearest = kLargest;
    for (uint32_t face = 0; face < 4; ++face) {
      const mlVec clamped = ClampToSide(axes, *extents, face, radius, moved);
      const float distance = DistanceSq(moved, clamped);
      if (distance < nearest) {
        nearest = distance;
        contact = clamped;
      }
    }
    fraction = 1.0f;
  } else {
    // The move crosses a face: onto that face.
    if (side > 3) {
      return 0;
    }
    contact = ClampToSide(axes, *extents, side, radius, moved);
  }

  *delta = {centre->x + contact.x - base.x, 0.0f, centre->z + contact.z - base.z};

  // meSetPointOfContact, inlined: the initial base less the radius toward the box, moved along the move as far as it
  // went before meeting the box.
  mlVec backOff;
  ml::mlVecSetLength(&backOff, &start, radius);
  workspace->pointsOfContact[workspace->numContactAvatars] = *cylinderInitialBase - backOff + (moved - start) * fraction;
  return 1;
}
DETIP_NATIVE(sub_822640F8, sceneObjDeflectPoleBoxTest);

// sceneObjDeflectWorkspace_Serialise(stream, toBeSerialised): the count, the avatars touched (as pointers) and all
// eight points of contact, each a registered vector structure. Always 1.
int32_t sceneObjDeflectWorkspace_Serialise(serialise::serialiseStream_s* stream, sceneObjDeflectWorkspace_s* toBeSerialised) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(sceneObjDeflectWorkspace_s));
  RWInt(stream, &toBeSerialised->numContactAvatars, "numContactAvatars");
  serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (int32_t i = 0; i < toBeSerialised->numContactAvatars; ++i) {
    RWPointer(stream, &toBeSerialised->contactAvatars[i], "contactAvatars");
  }
  serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (int i = 0; i < kSceneObjDeflectContacts; ++i) {
    RWStructure(stream, &toBeSerialised->pointsOfContact[i], "pointsOfContact", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  }
  serialiseStreamSetIsSerialisingLoop(stream, 0);
  return 1;
}
DETIP_NATIVE(sub_82264720, sceneObjDeflectWorkspace_Serialise);

// _sceneObjDeflectOffsetPoints(cylinders, numberOfCylinders, cullCylinder, offset): every cylinder's base and the cull
// cylinder's moved by the offset.
void _sceneObjDeflectOffsetPoints(PrimCylinder_s* cylinders, int32_t numberOfCylinders, PrimCylinder_s* cullCylinder, const mlVec* offset) {
  for (int32_t i = 0; i < numberOfCylinders; ++i) {
    mlVec& base = cylinders[i].base;
    base += *offset;
  }
  mlVec& cullBase = cullCylinder->base;
  cullBase += *offset;
}
DETIP_NATIVE(sub_82264890, _sceneObjDeflectOffsetPoints);

// meScenePartitionDeflectCallback(inst, context): the avatar of a partition entry tested against the cylinders
// (_avatarDeflectTest). When it pushes, it joins the workspace's contact avatars, and the cylinders, the cull cylinder
// and the summed deflection all move by its push. Ends the iteration (0) once a box push asked for a restart. Retail quirk:
// a ninth contact writes past the workspace's eight, into the hit tests' workspaces after it; natively the iteration ends
// when they are full.
int32_t meScenePartitionDeflectCallback(scenePartitionInst_s* inst, void* context) {
  DeflectContext_s* deflect = static_cast<DeflectContext_s*>(context);
  avatar::avatarInst_s* avatar = static_cast<avatar::avatarInst_s*>(inst->object.get());
  mlVec push;
  sceneObjDeflectWorkspace_s* workspace = deflect->workspace;
  PrimCylinder_s* cylinders = deflect->cylinders;
  const int32_t count = deflect->numberOfCylinders;
  deflect->restart = 0;
  if (workspace->numContactAvatars >= kSceneObjDeflectContacts) {
    return 0;
  }
  // The original also hands over the avatar offset (its fourth argument), which the test does not read.
  if (avatar::_avatarDeflectTest(avatar, deflect->avatar, workspace, 0u, deflect->initialBase, &deflect->cull, cylinders, count, &push, &deflect->restart) != 0) {
    sceneObjDeflectWorkspace_s* touched = deflect->workspace;
    touched->contactAvatars[touched->numContactAvatars] = avatar;
    ++touched->numContactAvatars;
    _sceneObjDeflectOffsetPoints(deflect->cylinders, deflect->numberOfCylinders, &deflect->cull, &push);
    mlVec* deflection = deflect->deflection;
    *deflection += push;
  }
  return deflect->restart == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82264A08, meScenePartitionDeflectCallback);

}  // namespace detip::native::scene
