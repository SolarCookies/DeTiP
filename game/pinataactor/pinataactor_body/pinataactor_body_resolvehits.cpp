// pinataactor_body_resolvehits, native: how the pinata body stays out of the scenery: its hit settings, the cylinders
// it is pushed out of, the push out of its sphere, and the floor tests that keep it on the ground.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include "game/db/db.h"
#include "game/debug/debug.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/ds/ds_list.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/hit/hit.h"
#include "game/ml/ml_angle.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_body/pinataactor_body_support.h"
#include "game/prim/prim.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_rotate.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"
#include "core/native.h"

namespace detip::native::pinataactor {

using ml::mlVec;
using ml::fpu::Select;

namespace {

// The debug hook slot of the resolve hits hook (debugHook +200), and how it is called: nonzero pushes the body out of
// what it stands in first.
constexpr uint32_t kDebugHookResolveHits = 50;
using ResolveHitsHook = int32_t (*)(pinataactorBodyInst_s* body);

constexpr float kThirtyDegrees = std::bit_cast<float>(0x3F060A92u);  // 0x821613CC, pi / 6
constexpr float kRayHeight = 500.0f;                                 // 0x82161768
constexpr float kFloorReach = 200.0f;                                // 0x8212D02C
constexpr float kQuarterTurn = std::bit_cast<float>(0x3FC90FDBu);    // 0x82161234, pi / 2
constexpr float kThird = std::bit_cast<float>(0x3EAAAAABu);          // 0x821612D0, 1 / 3
constexpr float kStepHeight = 2.0f;                                  // 0x820E6F80: the step height every resolve starts from

// The flag bits the hit resolver keeps in the actor body's flag bytes (its _flag.bitArray's base).
constexpr uint32_t kBitsByteOnFloor = 5;
constexpr uint8_t kBitOnFloor = 0x02;
constexpr uint32_t kBitsBytePushed = 2;
constexpr uint8_t kBitPushed = 0x20;  // pushed out of the scenery
constexpr uint32_t kBitsByteFrozen = 1;
constexpr uint8_t kBitFrozen = 0x40;  // no push out
constexpr uint32_t kBitsByteCorner = 1;
constexpr uint8_t kBitCorner = 0x20;

// The deflection modes that push nothing.
constexpr uint8_t kDeflectNone = 0;
constexpr uint8_t kDeflectFullA = 2;
constexpr uint8_t kDeflectFullB = 3;

constexpr uint32_t kPushTries = 5;
constexpr uint32_t kHitTypeStatic = 4;
constexpr uint32_t kHitTypeVertical = 8;

// The volume records the pinata body is pushed out of: a sphere (type 0) or a cylinder (type 1) whose surfaces have bit
// 4, and the record with id 1 goes first. A record below type 1 is a sphere.
constexpr uint8_t kVolumeTypeCylinder = 1;
constexpr uint32_t kVolumeSurfacePushOut = 4;
constexpr uint16_t kVolumeIdFirst = 1;

// A cylinder's head as the deflection reads it: shape 4, 32 bytes, valid.
constexpr uint8_t kCylinderSize = 32;

// The background whose diggable ground the vertical test uses (a scene control of class 23).
constexpr int32_t kDefIdDiggableBackground = 23;

void WriteCylinderHead(prim::PrimCylinder_s* cylinder) {
  cylinder->head.type = prim::kPrimTypeCylinder;
  cylinder->head.size = kCylinderSize;
  cylinder->head.valid = 1;
}

bool IsPushOutCylinder(const db::dbModelVolume_s* record) {
  return (record->surfaceMask & kVolumeSurfacePushOut) != 0 && record->type < 2;
}

// The next record of a model's volume list: the byte step at +1, 0 at the last.
const db::dbModelVolume_s* NextRecord(const db::dbModelVolume_s* record) {
  const uint8_t step = record->size;
  return step == 0 ? nullptr : reinterpret_cast<const db::dbModelVolume_s*>(reinterpret_cast<const uint8_t*>(record) + step);
}

// The actor body's flag bits of the pinata body.
uint8_t* Bits(pinataactorBodyInst_s* body) {
  return FlagBits(AsActorBody(body));
}

void SetBit(pinataactorBodyInst_s* body, uint32_t byte, uint8_t bit, bool on) {
  uint8_t* bits = Bits(body);
  bits[byte] = on ? static_cast<uint8_t>(bits[byte] | bit) : static_cast<uint8_t>(bits[byte] & ~bit);
}

// The surfaces the body's hits ignore: the actor body's mask with the pinata body's own.
uint32_t IgnoreMask(pinataactorBodyInst_s* body) {
  return actor::actorBodyHitGetIgnoreSurfaceMask(AsActorBody(body)) | body->hit.ignoreMask;
}

// The actor added to a locked hit workspace's ignore list.
void IgnoreActor(scene::sceneObjHitWorkspace_s* hit, avatar::avatarInst_s* actor) {
  void* block = ds::dsListInsert(scene::sceneObjHitWorkspaceGetIgnoreList(hit));
  *static_cast<Ptr<avatar::avatarInst_s>*>(block) = actor;
}

// A floor hit result filled as the floor tests leave it: the point and normal given, everything else cleared, valid.
void FillFloorRecord(hit::HitResult_s* record, const mlVec& point, const mlVec& normal) {
  record->point = point;
  record->normal = normal;
  record->surfaceFlags = 0;
  record->surfaceType = 0;
  record->triggerId = 0;
  record->surfaceMask = 0;
  record->label = 0;
  record->ref = nullptr;
  record->primitive.head.valid = 0;
  record->isValid = 1;
}

}  // namespace

// pinataactorBodyResolveHitsConstruct(body, params): the cylinders set up, a body with no sphere radius counts a hit
// resolver disable, the hit settings cleared and the floor triangle taken from the stats of the juice the actor points
// at (from +1432), or the defaults (sizes 5, 5, 0, 3, 3 and two angles of 30 degrees).
void pinataactorBodyResolveHitsConstruct(pinataactorBodyInst_s* body, const pinataactorBodyParams_s* params) {
  pinataactorBody_meInitialiseCylinders(body);
  if (params->sphereRadius == 0.0f) {
    ++body->actorBody._hit.hitResolverDisabled;
  }
  avatar::avatarInst_s* actor = ActorOfBody(body);
  body->hit.ignoreMask = 0;
  body->hit.disableAdjustRotation = 0;
  const stats::statsCommon_s* stats = JuiceStats(actor);
  pinataactorBodyHitTriangle_s& triangle = body->hit.triangle;
  if (stats != nullptr) {
    const stats::statsActorCommonHitTriangle_s* edit = stats::statsCommonGetHitResolverEdit(stats);
    triangle.backSphereRadius = edit->backSphereRadius;
    triangle.frontSphereRadius = edit->frontSphereRadius;
    triangle.length = edit->length;
    triangle.width = edit->width;
    triangle.forwardsOffset = edit->forwardsOffset;
    triangle.pitchMaxRange = edit->pitchMaxRange * ml::kDegreesToRadians;
    triangle.rollMaxRange = edit->rollMaxRange * ml::kDegreesToRadians;
    return;
  }
  triangle.forwardsOffset = 0.0f;
  triangle.backSphereRadius = 3.0f;
  triangle.frontSphereRadius = 3.0f;
  triangle.length = 5.0f;
  triangle.width = 5.0f;
  triangle.pitchMaxRange = kThirtyDegrees;
  triangle.rollMaxRange = kThirtyDegrees;
}
DETIP_NATIVE(sub_82503630, pinataactorBodyResolveHitsConstruct);

// pinataactorBodyResolveHitsSceneInsertionPushOut(body): a body just put in the scene pushed out of the static
// scenery: its sphere (the body's offset through the actor's matrix, from where the body wants the actor) tested, and
// when it hits, the actor moved by the push out, put back on the floor and (unless it keeps its rotation) turned to it.
// The flag bits record whether it was pushed.
void pinataactorBodyResolveHitsSceneInsertionPushOut(pinataactorBodyInst_s* body) {
  avatar::avatarInst_s* actor = ActorOfBody(body);
  const float sphereRadius = body->hit.sphere.radius;
  const float lift = body->hit.stepHeight + sphereRadius;
  const float radius = avatar::avatarInstGetScale(actor)->z * sphereRadius;
  const mlVec centre = body->actorBody.position.wanted;
  mlVec raised = body->hit.sphere.offset;
  raised.y += lift + 5.0f;
  const mlVec sphere = centre + TransformVector(raised, *avatar::avatarInstGetMtx(actor));
  if (!(radius > 0.0f)) {
    return;
  }
  app::appScene_s* scene = avatar::avatarInstGetScene(actor);
  if (scene == nullptr) {
    return;
  }
  scene::sceneObjHitWorkspace_s* hit = scene::sceneObjHitLock(app::appSceneGetObjHits(scene));
  if (scene::sceneObjHitTestStaticSphere(hit, &sphere, radius, kHitTypeStatic, IgnoreMask(body)) > 0) {
    ds::dsList_s* lists = scene::sceneObjHitAllocMergedHitResultLists(hit);
    mlVec out;
    hit::hitResultListPushOutStaticSphere(lists, &sphere, radius, &out);
    gl::glMemFree(lists);
    mlVec position = out - sphere + centre;
    ml::mlRot_s rot{};
    actor::actorPosSet(actor, &position);
    pinataactorBody_meAdjustForFloorNew(body, actor, &position, &position, radius, hit, &rot, 0);
    if (body->hit.disableAdjustRotation == 0) {
      avatar::avatarRotSetPYR(actor, &rot);
      actor::actorBodyInst_s* actorBody = ActorBodyOf(actor);
      if (actorBody != nullptr) {
        actor::actorBodyRotationClearWantedRotation(actorBody);
      }
    }
    SetBit(body, kBitsBytePushed, kBitPushed, true);
  } else {
    SetBit(body, kBitsBytePushed, kBitPushed, false);
  }
  scene::sceneObjHitUnlock(hit);
}
DETIP_NATIVE(sub_82503748, pinataactorBodyResolveHitsSceneInsertionPushOut);

// pinataactorBody_meInitialiseCylinders(body): the model's push out cylinders listed (the one with id 1 first) and a
// cleared push cylinder made for each. The old list is freed but its pointer kept until replaced.
void pinataactorBody_meInitialiseCylinders(pinataactorBodyInst_s* body) {
  const db::dbModel_s* model = avatar::avatarInstGetDbModel(ActorOfBody(body));
  const db::dbModelVolumeList_s* records = model != nullptr ? model->runtime->unit4.get() : nullptr;
  if (body->hit.cylinders != nullptr) {
    gl::glMemFree(body->hit.cylinders);
  }
  if (records == nullptr) {
    return;
  }
  const db::dbModelVolume_s* first = db::dbModelVolumeListGetFirst(records);
  const db::dbModelVolume_s* special = nullptr;
  uint32_t count = 0;
  for (const db::dbModelVolume_s* record = first; record != nullptr; record = NextRecord(record)) {
    if (IsPushOutCylinder(record)) {
      ++count;
      if (record->switchId == kVolumeIdFirst) {
        special = record;
      }
    }
  }
  Ptr<const db::dbModelVolume_s>* list = static_cast<Ptr<const db::dbModelVolume_s>*>(gl::glMemAlloc(count * static_cast<uint32_t>(sizeof(Ptr<const db::dbModelVolume_s>))));
  body->hit.cylinders = list;
  uint32_t index = 0;
  if (special != nullptr) {
    list[0] = special;
    index = 1;
  }
  for (const db::dbModelVolume_s* record = first; record != nullptr; record = NextRecord(record)) {
    if ((record->surfaceMask & kVolumeSurfacePushOut) != 0 && record != special && record->type < 2) {
      body->hit.cylinders[index] = record;
      ++index;
    }
  }
  body->hit.cylinderCount = static_cast<int32_t>(count);
  if (count != 0) {
    body->hit.cylinderPushes = static_cast<prim::PrimCylinder_s*>(gl::glMemAllocCleared(count * static_cast<uint32_t>(sizeof(prim::PrimCylinder_s))));
    body->hit.cylinderLast = nullptr;
  }
}
DETIP_NATIVE(sub_82504468, pinataactorBody_meInitialiseCylinders);

// pinataactorBody_meDestroyCylinders(body): the push cylinders, the cylinder list and the last centres freed.
void pinataactorBody_meDestroyCylinders(pinataactorBodyInst_s* body) {
  pinataactorBodyHit_s& hit = body->hit;
  if (hit.cylinderPushes != nullptr) {
    gl::glMemFree(hit.cylinderPushes);
    hit.cylinderPushes = nullptr;
  }
  if (hit.cylinders != nullptr) {
    gl::glMemFree(hit.cylinders);
    hit.cylinders = nullptr;
  }
  if (hit.cylinderLast != nullptr) {
    gl::glMemFree(hit.cylinderLast);
    hit.cylinderLast = nullptr;
  }
}
DETIP_NATIVE(sub_825045B8, pinataactorBody_meDestroyCylinders);

namespace {

// The push out of a body without model cylinders: one upright cylinder around the position (as long as the actor
// body's height by the actor's y scale, as wide as its radius by the z scale), pushed out of the scene's deflection.
// The position moves by the push and the body keeps the push. Returns 1.
uint32_t PushOutOfBodyCylinder(avatar::avatarInst_s* actor, pinataactorBodyInst_s* body, mlVec* pos, uint32_t* outHits) {
  avatar::avatarInst_s* owner = ActorOfBody(body);
  const mlVec last = *pos;
  const ml::mlVec* scale = avatar::avatarInstGetScale(owner);
  const float radius = body->actorBody.radius * scale->z;
  const float length = body->actorBody.height * scale->y;
  prim::PrimCylinder_s cylinder;
  WriteCylinderHead(&cylinder);
  cylinder.base = last;
  cylinder.axis = {0.0f, length, 0.0f};
  cylinder.radius = radius;
  mlVec push;
  int32_t restart = 0;
  const int32_t hits = scene::sceneObjDeflectCylinderPush(app::appSceneGetObjDeflect(avatar::avatarInstGetScene(actor)), actor, pos, &cylinder, &last, 1, &push, &restart);
  *outHits = static_cast<uint32_t>(hits);
  const mlVec offset = *pos + push;
  *pos = offset;
  // The push kept is measured from the position before the call (which may have moved it itself).
  body->actorBody._hit.deflection.delta = offset - last;
  return 1;
}

// The body's model cylinders placed by the model's pose in the actor's matrix (through its attach's basis when it has
// one), each enabled one's push cylinder filled (a sphere record becomes a cylinder of twice its radius, its base its
// radius lower); the reach only grows. A cylinder's base goes to the last centres too when they are new. The count of
// cylinders filled. A record the model's switches disable is skipped without moving on to the next push cylinder, as
// the original does.
int32_t PlaceModelCylinders(avatar::avatarInst_s* actor, pinataactorBodyInst_s* body, mlVec* pos, bool pushesNew) {
  ml::mlMtx44 matrix;
  if (avatar::avatarInstGetAttach(actor) != nullptr) {
    ml::mlMtx44 basis;
    avatar::avatarMtx_meConstructBasisMatrices(actor, &basis, nullptr, pos);
    avatar::avatarAttachBuildBasisMtx(actor);
    d3dx::D3DXMatrixMultiply(&matrix, &basis, avatar::avatarAttachGetBasis(avatar::avatarInstGetAttach(actor)));
  } else {
    avatar::avatarMtx_meConstructBasisMatrices(actor, &matrix, nullptr, pos);
  }
  model::modelInst_s* model = avatar::avatarInstGetModel(actor);
  const anim::animPose_s* pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
  int32_t placed = 0;
  pinataactorBodyHit_s& hit = body->hit;
  prim::PrimCylinder_s* push = hit.cylinderPushes;
  for (int32_t index = 0; index < hit.cylinderCount; ++index) {
    const db::dbModelVolume_s* record = hit.cylinders[index];
    const model::modelInst_s* posed = avatar::avatarInstGetModel(actor);
    const uint32_t enabled = posed != nullptr ? model::modelInstGetVolumeTypeMask(posed, static_cast<int16_t>(record->switchId)) : 0xFFFFFFFFu;
    if ((record->surfaceMask & enabled & kVolumeSurfacePushOut) == 0) {
      continue;
    }
    const uint8_t type = record->type;
    const float oldReach = push->radius;
    if (type < kVolumeTypeCylinder) {
      mlVec centre;
      const float radius = db::meSphereTransform(record, &matrix, pose, &centre);
      WriteCylinderHead(push);
      push->base = {centre.x, centre.y - radius, centre.z};
      push->axis = {0.0f, radius * 2.0f, 0.0f};
      push->radius = radius;
    } else if (type == kVolumeTypeCylinder) {
      db::dbVolumeCylinderTransformToVerticalPrimCylinder(record, &matrix, pose, push);
    } else {
      ++push;
      continue;
    }
    push->radius = std::max(oldReach, push->radius);
    if (hit.cylinderLast == nullptr) {
      hit.cylinderLast = static_cast<mlVec*>(gl::glMemAllocCleared(static_cast<uint32_t>(hit.cylinderCount) * static_cast<uint32_t>(sizeof(mlVec))));
      pushesNew = true;
    }
    if (pushesNew) {
      hit.cylinderLast[index] = push->base;
    }
    ++placed;
    ++push;
  }
  return placed;
}

}  // namespace

// pinataactorBody_meCylinderPushOut(actor, body, pos, outHits): the actor's cylinders pushed out of the scene's
// deflection (its other avatars). Bodies in deflect modes 0, 2 and 3 get no push; a frozen flag bit changes nothing. A
// body without model cylinders uses one of its own size; otherwise its placed cylinders are pushed up to five times
// while the deflection asks for another try, the position moves by the sum and the body keeps it (0 when frozen
// meanwhile). The cylinders' bases are kept as the last centres. Returns 0 when five tries did not resolve it, else 1.
uint32_t pinataactorBody_meCylinderPushOut(avatar::avatarInst_s* actor, pinataactorBodyInst_s* body, mlVec* pos, uint32_t* outHits) {
  const bool pushesNew = body->hit.sphere.validWp == 0;
  *outHits = 0;
  ml::mlVec& delta = body->actorBody._hit.deflection.delta;
  const uint8_t mode = body->actorBody._hit.deflection.mode;
  if (mode == kDeflectNone || mode == kDeflectFullA || mode == kDeflectFullB) {
    delta = {0.0f, 0.0f, 0.0f};
    return 1;
  }
  if ((Bits(body)[kBitsByteFrozen] & kBitFrozen) != 0) {
    return 1;
  }
  if (body->hit.cylinderPushes == nullptr) {
    return PushOutOfBodyCylinder(actor, body, pos, outHits);
  }
  const int32_t placed = PlaceModelCylinders(actor, body, pos, pushesNew);
  uint32_t resolved = 1;
  bool pushed = false;
  if (placed > 0) {
    int32_t more = 1;
    mlVec push;
    mlVec sum{};
    uint32_t hits = 0;
    uint32_t tries = 0;
    scene::sceneObjDeflectWorkspace_s* deflect = app::appSceneGetObjDeflect(avatar::avatarInstGetScene(actor));
    while (tries < kPushTries) {
      const int32_t result = scene::sceneObjDeflectCylinderPush(deflect, actor, pos, body->hit.cylinderPushes, body->hit.cylinderLast, placed, &push, &more);
      ++tries;
      sum += push;
      hits |= static_cast<uint32_t>(result);
      if (more == 0) {
        break;
      }
    }
    if (tries == kPushTries && more != 0) {
      resolved = 0;
    } else if ((Bits(body)[kBitsByteFrozen] & kBitFrozen) != 0) {
      *outHits = 0;
    } else {
      *outHits = hits;
      *pos += sum;
      delta = sum;
      pushed = true;
    }
  }
  if (!pushed) {
    delta = {};
  }
  for (int32_t index = 0; index < body->hit.cylinderCount; ++index) {
    body->hit.cylinderLast[index] = body->hit.cylinderPushes[index].base;
  }
  return resolved;
}
DETIP_NATIVE(sub_825047A8, pinataactorBody_meCylinderPushOut);

// pinataactorBody_mePushOutSphere(body, actor): the actor's sphere (its position raised by the body's lift) pushed out
// of the static scenery and the actor moved by it. The actor is added to the workspace's ignore list first. Nonzero
// when there was a hit.
uint32_t pinataactorBody_mePushOutSphere(pinataactorBodyInst_s* body, avatar::avatarInst_s* actor) {
  mlVec position;
  avatar::avatarPosGet(actor, &position);
  const float radius = body->hit.sphere.radius * avatar::avatarInstGetScale(actor)->z;
  app::appScene_s* scene = avatar::avatarInstGetScene(actor);
  const float lift = body->hit.stepHeight + radius;
  mlVec sphere = position;
  sphere.y += lift + 5.0f;
  scene::sceneObjHitWorkspace_s* hit = scene::sceneObjHitLock(app::appSceneGetObjHits(scene));
  IgnoreActor(hit, actor);
  const int32_t hits = scene::sceneObjHitTestStaticSphere(hit, &sphere, radius, kHitTypeStatic, IgnoreMask(body));
  if (hits != 0) {
    ds::dsList_s* lists = scene::sceneObjHitAllocMergedHitResultLists(hit);
    mlVec out;
    hit::hitResultListPushOutStaticSphere(lists, &sphere, radius, &out);
    position += out - sphere;
    avatar::avatarPosSet(actor, &position);
    gl::glMemFree(lists);
  }
  scene::sceneObjHitUnlock(hit);
  return hits > 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82504638, pinataactorBody_mePushOutSphere);

// pinataactorBody_meAdjustForFloor(body, actor, current, wanted, radius, yOffset, hit): the wanted position tested
// against the floor (load balanced, with no last good height). On a floor the position never sinks below it, the
// actor's body's floor record (its first hit result) is filled and the floor bit set; off it the bit is cleared. The
// floor probes' heights are marked invalid. Returns the floor test's result.
uint32_t pinataactorBody_meAdjustForFloor(pinataactorBodyInst_s* body, avatar::avatarInst_s* actor, [[maybe_unused]] const mlVec* current, mlVec* wanted, float radius, float yOffset, scene::sceneObjHitWorkspace_s* hit) {
  actor::actorBodyInst_s* actorBody = ActorBodyOf(actor);
  app::appScene_s* scene = avatar::avatarInstGetScene(actor);
  const uint32_t mask = actor::actorBodyHitGetIgnoreSurfaceMask(AsActorBody(body));
  const uint32_t airborne = body->flags[kFlagAirborne];
  const uint32_t ignore = mask | body->hit.ignoreMask;
  body->lastGoodHitResolverHeightIsValid[0] = 0;
  body->lastGoodHitResolverHeightIsValid[1] = 0;
  body->lastGoodHitResolverHeightIsValid[2] = 0;
  float height = 0.0f;
  uint32_t valid = 0;
  mlVec probe = *wanted;
  const uint32_t result = pinataactorBody_meLoadBalancedFloorTest(body, &probe, radius, yOffset, scene, hit, ignore, airborne, &height, &valid, 0);
  uint8_t* bits = FlagBits(actorBody);
  if (result == 0) {
    bits[kBitsByteOnFloor] = static_cast<uint8_t>(bits[kBitsByteOnFloor] & ~kBitOnFloor);
    return result;
  }
  if (wanted->y < probe.y) {
    wanted->y = probe.y;
    bits[kBitsByteOnFloor] = static_cast<uint8_t>(bits[kBitsByteOnFloor] | kBitOnFloor);
  }
  FillFloorRecord(&actorBody->_hit.hitResults[0].result, probe, {0.0f, 1.0f, 0.0f});
  return result;
}
DETIP_NATIVE(sub_82505050, pinataactorBody_meAdjustForFloor);

// pinataactorBody_meAdjustForFloorNew(body, actor, current, wanted, radius, hit, rot, forceUpdate): the floor under the
// hit resolver's triangle (its width, length, forwards offset, front and back sphere radii and pitch and roll ranges).
// The back probe sits half the length behind the forwards offset along the yaw, the front right and left probes half
// the length ahead of it and half the width to either side; each is tested load balanced. The rotation's pitch and
// roll follow the plane through the three, clamped to the ranges, its yaw left 0. When a probe hit, the wanted
// position never sinks below the triangle's centre, the body's floor record is filled and the floor bit set; with no
// hit the bit is cleared. Returns whether any probe hit.
uint32_t pinataactorBody_meAdjustForFloorNew(pinataactorBodyInst_s* body, avatar::avatarInst_s* actor, const mlVec* current, mlVec* wanted, float radius, scene::sceneObjHitWorkspace_s* hit, ml::mlRot_s* rot, uint32_t forceUpdate) {
  const pinataactorBodyHitTriangle_s& triangle = body->hit.triangle;
  app::appScene_s* scene = avatar::avatarInstGetScene(actor);
  const uint32_t mask = actor::actorBodyHitGetIgnoreSurfaceMask(AsActorBody(body));
  const float yOffset = (body->hit.stepHeight + radius) + 5.0f;
  const uint32_t ignore = mask | body->hit.ignoreMask;
  const uint32_t airborne = body->flags[kFlagAirborne];
  ml::mlRot_s pyr;
  avatar::avatarRotGetPYR(actor, &pyr);

  // The forward and side directions of the actor's yaw.
  mlVec forward{0.0f, 0.0f, 0.0f};
  ml::mlVecMeAddYawDist(&forward, pyr.y, 1.0f);
  mlVec side{0.0f, 0.0f, 0.0f};
  ml::mlVecMeAddYawDist(&side, pyr.y + kQuarterTurn, 1.0f);

  // The probes start from the higher of the current and wanted heights: the back one, then the front right and front
  // left ones either side of the point ahead.
  const mlVec base{wanted->x, std::max(current->y, wanted->y), wanted->z};
  const mlVec ahead = base + forward * (triangle.forwardsOffset + triangle.length * 0.5f);
  const mlVec aside = side * (triangle.width * 0.5f);
  mlVec back = base + forward * (triangle.forwardsOffset - triangle.length * 0.5f);
  mlVec right = ahead + aside;
  mlVec left = ahead - aside;
  uint32_t found = pinataactorBody_meLoadBalancedFloorTest(body, &back, triangle.backSphereRadius, yOffset, scene, hit, ignore, airborne, &body->lastGoodHitResolverHeight[0], &body->lastGoodHitResolverHeightIsValid[0], forceUpdate);
  found |= pinataactorBody_meLoadBalancedFloorTest(body, &right, triangle.frontSphereRadius, yOffset, scene, hit, ignore, airborne, &body->lastGoodHitResolverHeight[1], &body->lastGoodHitResolverHeightIsValid[1], forceUpdate);
  found |= pinataactorBody_meLoadBalancedFloorTest(body, &left, triangle.frontSphereRadius, yOffset, scene, hit, ignore, airborne, &body->lastGoodHitResolverHeight[2], &body->lastGoodHitResolverHeightIsValid[2], forceUpdate);

  // The plane's normal: the cross product of the two edges from the back probe.
  mlVec normal = Cross(back - left, back - right);
  ml::mlVecMeNormalize(&normal);
  float tiltPitch = 0.0f;
  float tiltRoll = 0.0f;
  ml::mlVecGetPitchRollToYaw(&normal, pyr.y, &tiltPitch, &tiltRoll);
  rot->p = ml::mlAngleClipRange(tiltPitch, -triangle.pitchMaxRange, triangle.pitchMaxRange);
  rot->y = 0.0f;
  rot->r = ml::mlAngleClipRange(tiltRoll, -triangle.rollMaxRange, triangle.rollMaxRange);

  if (found == 0) {
    SetBit(body, kBitsByteOnFloor, kBitOnFloor, false);
    return found;
  }
  const mlVec floor = (back + right + left) * kThird;
  if (floor.y > wanted->y) {
    SetBit(body, kBitsByteOnFloor, kBitOnFloor, true);
    wanted->y = floor.y;
  }
  FillFloorRecord(&body->actorBody._hit.hitResults[0].result, floor, normal);
  return found;
}
DETIP_NATIVE(sub_82504C90, pinataactorBody_meAdjustForFloorNew);

namespace {

constexpr float kNormalMatch = std::bit_cast<float>(0x3C23D70Au);     // 0x820E62A4, 0.01
constexpr float kNormalMatchLow = std::bit_cast<float>(0xBC23D70Au);  // 0x82161184, -0.01
constexpr float kSlideScale = std::bit_cast<float>(0xBF8147AEu);      // 0x821619E8, -1.01: a wall hit slides the move along it
constexpr float kFlatNormal = std::bit_cast<float>(0x3456BF95u);      // 0x82161288, 2e-7
constexpr double kTwoPi = std::bit_cast<double>(UINT64_C(0x401921FB60000000));        // 0x821612B0: the float 2pi, widened
constexpr float kTiltRate = 4.0f;                                                      // 0x8216118C

constexpr uint32_t kResolveIterations = 3;
constexpr uint32_t kResolveIterationsCorner = 5;  // when the third hit is the same primitive as the first

constexpr int32_t kTagNetFloorForced = 388;  // a client's pinata of this tag always updates its floor probes
constexpr uint32_t kMsgHitResolve = 116;     // to the body's state: +4 and +8 nonzero when it handled the hit

// The resolver's hit results, one per pass (unk_83EB1F08, 88 bytes each on the guest). Kept for the next resolve as
// the guest's are.
hit::HitResult_s* ResolverHitResults() {
  static hit::HitResult_s results[kResolveIterationsCorner];
  return results;
}

// Message 116, to the body's state: the hit it may handle itself, answering in handledA and handledB.
struct HitResolveMsg_s {
  obj::objMsg_s msg;
  int32_t handledA;
  int32_t handledB;
  Ptr<mlVec> wanted;
  Ptr<const mlVec> current;
  Ptr<mlVec> last;
  Ptr<mlVec> target;
  Ptr<hit::HitResult_s> result;
};

// The actor's sphere offset through its matrix (the body's offset, raised by the step height and radius).
mlVec ComputeSphereOffset(pinataactorBodyInst_s* body, float yOffset) {
  mlVec offset = body->hit.sphere.offset;
  offset.y += yOffset;
  return TransformVector(offset, *avatar::avatarInstGetMtx(ActorOfBody(body)));
}

// An angle difference over a whole turn, as the original wraps it: the nearest whole number of turns taken off.
float WrapToHalfTurn(float angle) {
  const float turns = angle * ml::kInverseTwoPi;
  const float whole = static_cast<float>(ml::fpu::ConvertToInt64(static_cast<double>(turns)));
  return static_cast<float>((static_cast<double>(turns) - static_cast<double>(whole)) * kTwoPi);
}

// An angle moved toward another, by at most 4 times its gap per second of the step.
float EaseAngle(float angle, float target, float step) {
  const float gap = WrapToHalfTurn(target - angle);
  const float size = std::fabs(gap);
  const float move = std::min(std::min(size * kTiltRate, 1.0f) * step, size);
  return ml::angle::Mod2PI(angle + (gap >= 0.0f ? move : -move));
}

// The floor rotation eased toward the one the floor test gave and set on the actor (and copied to the wanted rotation of
// the actor's body's actor's body).
void EaseFloorRotation(pinataactorBodyInst_s* body, avatar::avatarInst_s* actor, ml::mlRot_s* rot, const ml::mlRot_s* pyr) {
  ml::mlRot_s& floorRot = body->hit.floorRot;
  const float step = avatar::avatarInstGetTimerSecs(actor);
  floorRot = {EaseAngle(floorRot.p, rot->p, step), 0.0f, EaseAngle(floorRot.r, rot->r, step)};
  *rot = {floorRot.p, pyr->y, floorRot.r};
  avatar::avatarRotSetPYR(actor, rot);
  actor::actorBodyInst_s* actorBody = ActorBodyOf(actor);
  if (actorBody == nullptr) {
    return;
  }
  avatar::avatarInst_s* owner = actorBody->actor;
  avatar::avatarRotGetPYR(owner, rot);
  actor::actorBodyInst_s* ownerBody = ActorBodyOf(owner);
  if (ownerBody == nullptr) {
    return;
  }
  ownerBody->_rotation.wantedRot = *rot;
}

// Whether the hits after the first all have its normal within 0.01 on every axis.
bool HitNormalsMatch(uint32_t count) {
  const hit::HitResult_s* results = ResolverHitResults();
  for (uint32_t index = 1; index < count; ++index) {
    const mlVec& normal = results[index].normal;
    for (const float difference : {results[0].normal.x - normal.x, results[0].normal.y - normal.y, results[0].normal.z - normal.z}) {
      if (difference < kNormalMatchLow || difference > kNormalMatch) {
        return false;
      }
    }
  }
  return true;
}

}  // namespace

// _pinataactorBodyResolveHits(body): the actor moved to where its body wants it without going through the scenery: up
// to three times (five when the third hit is the first one's primitive again) the floor is found under the wanted
// position, the first time the actor's cylinders are pushed out of the other avatars, and the sphere swept from its
// last centre to the new one; a wall (a normal under 0.5 upright) the body's state does not handle makes the move
// slide along it. A move that keeps hitting walls with normals that disagree, and turns back against the wanted
// direction, is dropped and the actor stays where it was. Then the surface under it, the actor body's move and (on
// the ground) the eased floor rotation. Returns whether the move was applied.
uint32_t _pinataactorBodyResolveHits(actor::actorBodyInst_s* actorBodyOfThis) {
  pinataactorBodyInst_s* body = AsPinataBody(actorBodyOfThis);
  hit::HitResult_s* results = ResolverHitResults();
  const uint8_t surface = body->actorBody._surface.type;
  const uint8_t useOldFloor = body->flags[kFlagUseOldFloor];
  // The debug hooks' resolve hits slot (debugHook +200; retail sets none), called with the body and read as an answer.
  const auto hook = reinterpret_cast<ResolveHitsHook>(reinterpret_cast<void*>(debug::debugHookGetHooks()[kDebugHookResolveHits].get()));
  avatar::avatarInst_s* actor = ActorOfBody(body);
  body->hit.stepHeight = kStepHeight;
  const uint8_t savedSurface = surface;
  const uint32_t wasOnFloor = (Bits(body)[kBitsByteOnFloor] >> 1) & 1u;
  if (hook != nullptr && hook(body) != 0) {
    pinataactorBody_mePushOutSphere(body, actor);
  }

  mlVec current;
  avatar::avatarPosGet(actor, &current);
  mlVec wanted = body->actorBody.position.wanted;
  const float scale = avatar::avatarInstGetScale(actor)->z;
  ml::mlRot_s pyr;
  ml::mlRot_s rot;
  avatar::avatarRotGetPYR(actor, &pyr);
  avatar::avatarRotGetPYR(actor, &rot);
  const float sphereRadius = body->hit.sphere.radius;
  const float yOffset = body->hit.stepHeight + sphereRadius;
  const float radius = sphereRadius * scale;
  const mlVec offset = ComputeSphereOffset(body, yOffset);
  mlVec last = body->hit.sphere.validWp != 0 ? body->hit.sphere.currentWp : current + offset;
  body->actorBody._surface.type = 0;
  SetBit(body, kBitsByteCorner, kBitCorner, false);
  app::appScene_s* scene = avatar::avatarInstGetScene(actor);
  scene::sceneObjHitWorkspace_s* hit = scene::sceneObjHitLock(app::appSceneGetObjHits(scene));
  IgnoreActor(hit, actor);

  mlVec target;
  bool pushed = false;
  uint32_t applied = 0;
  bool firstPass = true;
  bool keepFloor = false;
  uint32_t iterations = kResolveIterations;
  uint32_t index = 0;
  for (;;) {
    hit::HitResult_s* result = &results[index];
    target = wanted + offset;
    uint32_t found = 0;
    if (useOldFloor == 0) {
      const uint32_t forced = (live::liveSessionInstIsClient(0) != 0 && avatar::avatarInstGetTag(actor) == kTagNetFloorForced) ? 1u : 0u;
      found = pinataactorBody_meAdjustForFloorNew(body, actor, &current, &wanted, radius, hit, &rot, forced);
    } else {
      found = pinataactorBody_meAdjustForFloor(body, actor, &current, &wanted, radius, yOffset, hit);
    }
    if (firstPass) {
      const float beforeY = wanted.y;
      uint32_t cylinderHits = 0;
      if (pinataactorBody_meCylinderPushOut(actor, body, &wanted, &cylinderHits) == 0) {
        pushed = true;
        applied = 0;
        break;
      }
      if (cylinderHits != 0 && wanted.y != beforeY) {
        found = pinataactorBody_meAdjustForFloor(body, actor, &current, &wanted, radius, yOffset, hit);
      }
      firstPass = false;
    }

    // The sphere swept from its last centre to the new one. The original builds the masks in 64 bit registers (a
    // wrapping rlwinm fills their upper words); the test reads their low words, which these are.
    target = wanted + offset;
    const uint32_t mask = IgnoreMask(body);
    mlVec sweepTo = target;
    const uint32_t kinds = ~mask & 0xFFFCu;
    const uint32_t type = kinds & 0x8004u;
    const uint32_t ignore = mask | ~type | 8u;
    const int32_t hits = scene::sceneObjHitTestMovingSphere(hit, &last, &sweepTo, radius, type, ignore);
    if (hits == 0) {
      applied = 1;
      result->isValid = 0;
      break;
    }
    const hit::HitResult_s* first = reinterpret_cast<const hit::HitResult_s*>(scene::sceneObjHitWorkspaceGetHitResults(hit)->base.get());
    const float upright = first->normal.y;
    if (!(std::fabs(upright) < 0.5f)) {
      applied = 1;
      result->isValid = 0;
      break;
    }

    // A wall: kept as this pass's hit and offered to the body's state.
    pushed = true;
    if (result != first) {
      *result = *first;
    }
    target = sweepTo;
    if (index == 0) {
      keepFloor = wasOnFloor != 0 && found != 0;
    }
    HitResolveMsg_s message;
    obj::objMsgInit(&message.msg, kMsgHitResolve);
    message.result = result;
    message.handledA = 0;
    message.handledB = 0;
    message.wanted = &wanted;
    message.current = &current;
    message.last = &last;
    message.target = &target;
    actor::actorStateInst_s* listener = body->actorBody._state.controller;
    bool handled = false;
    if (listener != nullptr) {
      actor::SendMsg(actor::AsObj(listener), &message.msg);
      handled = message.handledA != 0 && message.handledB != 0;
    }
    bool slideAlong = !handled;
    if (index == 2 && prim::primUnionIsEquiv(&results[0].primitive, &results[2].primitive)) {
      // The third hit is the first one's primitive again: a corner. Its normal becomes the sum with the second's.
      mlVec& normal = result->normal;
      const mlVec& second = results[1].normal;
      normal += second;
      ml::mlVecMeNormalize(&normal);
      iterations = kResolveIterationsCorner;
      slideAlong = true;
      SetBit(body, kBitsByteCorner, kBitCorner, true);
    }
    hit::HitResult_s* lastHit = &body->actorBody._hit.hitResults[1].result;
    if (lastHit != result) {
      *lastHit = *result;
    }
    if (slideAlong) {
      mlVec& normal = result->normal;
      if (keepFloor && std::fabs(normal.y) > kFlatNormal) {
        normal.y = 0.0f;
        ml::mlVecMeNormalize(&normal);
      }
      const mlVec to = wanted + offset;
      const float along = Dot(normal, to - last) * kSlideScale;
      if (along > 0.0f) {
        target = to + normal * along;
      }
      applied = 1;
    }
    ++index;
    wanted = target - offset;
    if (!(index < iterations)) {
      break;
    }
  }
  scene::sceneObjHitUnlock(hit);

  // Whether the move stands: always without walls; with walls, unless their normals disagree and the move turned back
  // against the direction the body wanted.
  if (pushed && applied != 0 && index > 1 && !HitNormalsMatch(index)) {
    const mlVec& bodyWanted = body->actorBody.position.wanted;
    mlVec wantedDirection = bodyWanted - current;
    mlVec slide = target - offset - current;
    wantedDirection.y = 0.0f;
    slide.y = 0.0f;
    ml::mlVecMeNormalize(&wantedDirection);
    ml::mlVecMeNormalize(&slide);
    if (Dot(slide, wantedDirection) < 0.0f) {
      applied = 0;
    }
  }

  mlVec settled = current;
  mlVec position;
  if (applied == 0) {
    SetBit(body, kBitsByteOnFloor, kBitOnFloor, wasOnFloor != 0);
    SetBit(body, kBitsBytePushed, kBitPushed, pushed);
    SetBit(body, kBitsByteCorner, kBitCorner, false);
    body->actorBody._surface.type = savedSurface;
  } else {
    SetBit(body, kBitsBytePushed, kBitPushed, pushed);
    settled = target - offset;
    position = settled;
    avatar::avatarPosSet(actor, &position);
    actor::actorBodyInst_s* actorBody = ActorBodyOf(actor);
    if (actorBody != nullptr) {
      avatar::avatarInst_s* owner = actorBody->actor;
      avatar::avatarPosGet(owner, &position);
      actor::actorBodyInst_s* ownerBody = ActorBodyOf(owner);
      if (ownerBody != nullptr) {
        ownerBody->position.wanted = position;
      }
    }
    avatar::avatarMtxBuild(actor);
    body->hit.sphere.currentWp = target;
    body->hit.sphere.validWp = 1;
  }

  if ((Bits(body)[kBitsByteOnFloor] & kBitOnFloor) != 0) {
    avatar::avatarPosGet(actor, &position);
    body->actorBody._surface.type = static_cast<uint8_t>(scene::sceneAStarGetSurfaceTypeAtPosition(app::appSceneGetAStar(scene), &position));
  }

  // The actor body's move this resolve, and whether the last one was none.
  actor::actorBodyInst_s* actorBody = ActorBodyOf(actor);
  ml::mlVec& deltaLast = actorBody->_move.deltaLast;
  const bool stood = deltaLast.x == 0.0f && deltaLast.y == 0.0f && deltaLast.z == 0.0f;
  actorBody->_move.previousDeltaLastWasZero = stood ? 1 : 0;
  deltaLast = settled - current;

  if (body->hit.disableAdjustRotation != 0 || body->flags[kFlagAirborne] != 0 || body->flags[kFlagUseOldFloor] != 0) {
    return applied;
  }
  EaseFloorRotation(body, actor, &rot, &pyr);
  return applied;
}
DETIP_NATIVE(sub_82503970, _pinataactorBodyResolveHits);

// meAcceleratedVerticalHitTest(body, scene, hit, from, to, radius, ignoreMask, forceUpdate): a vertical sphere test,
// through the garden's diggable ground when there is one (its result 2 gives the height straight away, 1 or 3 and up a
// miss, 0 falls back unless the scene's tick and the body's scene id differ in their low four bits and no update is
// forced, which gives 2), else the scene's moving sphere test. A mask with bit 8 always misses.
uint32_t meAcceleratedVerticalHitTest(pinataactorBodyInst_s* body, app::appScene_s* scene, scene::sceneObjHitWorkspace_s* hit, mlVec* from, mlVec* to, float radius, uint32_t ignoreMask, uint32_t forceUpdate) {
  scene::scenePinata_s* pinata = app::appSceneGetPinata(scene);
  const avatar::avatarInst_s* background = app::appSceneGetFirstBackground(garden::gardenMainGetScene(scene::scenePinataGetGardenMain(pinata)));
  diggablesurface::diggablesurfaceInst_s* surface = nullptr;
  if (background != nullptr && static_cast<int32_t>(actor::AsObj(background)->defId) == kDefIdDiggableBackground) {
    surface = avatar::avatarInstGetDiggableSurface(background);
  }
  if ((ignoreMask & kHitTypeVertical) != 0) {
    return 0;
  }
  if (surface != nullptr) {
    const mlVec top{from->x, from->y + kRayHeight, from->z};
    float height = 0.0f;
    const uint32_t result = diggablesurface::diggablesurfaceHitsTestVerticalSphereForAnimalHitsResolver(surface, &top, to, radius, body->flags[kFlagUseOldFloor], &height);
    if (result != 0) {
      if (result == 1 || result >= 3) {
        return 0;
      }
      to->y = height;
      return 1;
    }
    const uint32_t key = app::appSceneGetPinataSceneTick(scene) ^ body->sceneId;
    if ((key & 0xF) != 0 && forceUpdate == 0) {
      return 2;
    }
  }
  return static_cast<uint32_t>(scene::sceneObjHitTestMovingSphere(hit, from, to, radius, kHitTypeVertical, ignoreMask));
}
DETIP_NATIVE(sub_82505188, meAcceleratedVerticalHitTest);

// pinataactorBody_meLoadBalancedFloorTest(body, centre, radius, yOffset, scene, hit, ignoreMask, airborne,
// lastGoodHeight, lastGoodHeightIsValid, forceUpdate): the floor under the sphere found by a vertical test from just
// above it to 200 below. A hit gives the last good height; then the centre's height becomes it when airborne, else the
// mean of it and the centre's height. Without a hit and no last good height nothing changes. Returns the test's result.
uint32_t pinataactorBody_meLoadBalancedFloorTest(pinataactorBodyInst_s* body, mlVec* centre, float radius, float yOffset, app::appScene_s* scene, scene::sceneObjHitWorkspace_s* hit, uint32_t ignoreMask, uint32_t airborne, float* lastGoodHeight, uint32_t* lastGoodHeightIsValid, uint32_t forceUpdate) {
  const float top = radius + yOffset;
  const float reach = radius + kFloorReach;
  mlVec to{centre->x, centre->y - reach, centre->z};
  const float sideways = top * 0.0f;
  mlVec from{sideways + centre->x, top + centre->y, sideways + centre->z};
  const uint32_t force = (forceUpdate != 0 || *lastGoodHeightIsValid == 0) ? 1u : 0u;
  const uint32_t result = meAcceleratedVerticalHitTest(body, scene, hit, &from, &to, radius, ignoreMask, force);
  if (result == 1) {
    *lastGoodHeight = to.y - radius;
    if (*lastGoodHeightIsValid == 0) {
      *lastGoodHeightIsValid = 1;
      centre->y = *lastGoodHeight;
    }
  } else if (*lastGoodHeightIsValid == 0) {
    return result;
  }
  if (airborne != 0) {
    centre->y = *lastGoodHeight;
    return result;
  }
  centre->y = (*lastGoodHeight + centre->y) * 0.5f;
  return result;
}
DETIP_NATIVE(sub_825052D8, pinataactorBody_meLoadBalancedFloorTest);

}  // namespace detip::native::pinataactor
