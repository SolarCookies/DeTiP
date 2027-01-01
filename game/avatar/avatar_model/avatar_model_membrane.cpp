// avatar_model_membrane, native: an avatar's membranes (the soft verlet skins of its model): freeing them, moving them
// into the scene with the avatar, ticking them from the graphics thread and saving them.
//
// The original's meBuildNormals is vector code (stage 1 reproduces its lanes). The guest's VSCR[NJ] flush of denormals
// to zero is not modelled.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/big_endian.h"
#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/avatar/avatar_support.h"
#include "game/cam/cam.h"
#include "game/db/db.h"
#include "game/ds/ds_serialise.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_mtx.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/ml/ml_serialise.h"
#include "game/serialise/serialise.h"
#include "lib/intersect/intersect.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_verlet.h"

namespace detip::native::avatar {

namespace {

namespace fpu = ml::fpu;

using scenegraph::dbScenegraphMembraneJoint_s;
using scenegraph::dbScenegraphMembraneUnit_s;
using serialise::kStreamRead;
using serialise::kStreamWrite;

constexpr uint32_t kNodeTypeVec = 1014;
constexpr uint32_t kNodeTypeVerletSystem = 1019;

// The bytes of a fixed joint and of an influence in the guest's layout of the fixed joint list (its save block).
constexpr uint32_t kGuestFixedJointSize = 32;
constexpr uint32_t kGuestInfluenceSize = 8;

// One joint in five takes a random push each tick.
constexpr uint32_t kWobbleStride = 5;

constexpr float kFall = std::bit_cast<float>(0xC1A00000u);         // 0x82161780, -20
constexpr float kMaxStep = std::bit_cast<float>(0x3D088889u);      // 0x821612F4, 1/30
constexpr float kAccelKeep = std::bit_cast<float>(0x3F666666u);    // 0x82048198, 0.9
constexpr float kAccelRandom = std::bit_cast<float>(0x3DCCCCCDu);  // 0x8215C720, 0.1
constexpr float kRandomSpan = std::bit_cast<float>(0x44F3C000u);   // 0x82161798, 1950
constexpr float kRandomLow = std::bit_cast<float>(0x446D8000u);    // 0x8216179C, 950
constexpr float kNormalX = std::bit_cast<float>(0x43FF8000u);      // 0x821614A8, 511
constexpr float kNormalYZ = std::bit_cast<float>(0xC3FF8000u);     // 0x821614AC, -511

// The units of a membrane list.
avatarModelMembraneUnit_s* FirstUnit(ds::dsList_s* list) {
  return reinterpret_cast<avatarModelMembraneUnit_s*>(list->base.get());
}

avatarModelMembraneUnit_s* TopUnit(ds::dsList_s* list) {
  return reinterpret_cast<avatarModelMembraneUnit_s*>(list->top.get());
}

// What every unit of one tick shares.
struct MembraneTick {
  model::modelInst_s* drawModel;
  const anim::animPose_s* pose;
  const mlMtx44* basisMtx;
  const mlMtx44* inverseBasisMtx;
  const mlVec* modelScale;
  const db::dbModel_s* model;  // the draw model's model asset
  uint32_t isAvatarViewer;
  uint32_t wobbleFirst;  // the first joint of this tick's random pushes: ticks since boot % 5
  float elapsedTime;
  float scale;           // the length of the basis' x axis, 0 for none
  float inverseScale;    // one over the length of the inverse basis' x axis
  float fallSign;        // the avatar viewer's falls go by the scale, upside down; everyone else's by 1
  mlMtx44* blendMtx;
  mlVec* boxMin;
  mlVec* boxMax;
};

// Joint `index` of a unit's spring system.
ml::mlInfSprJoint_s* JointAt(avatarModelMembraneUnit_s* unit, uint32_t index) {
  return &unit->system.joint[index];
}

// A pose's joint matrices, after its header.
const mlMtx44* PoseJointMtx(const anim::animPose_s* pose, uint32_t joint) {
  return reinterpret_cast<const mlMtx44*>(pose + 1) + joint;
}

// The pose joints' matrices blended by weight into the tick's matrix, then taken through the basis.
void BlendJointMatrices(const MembraneTick& tick, const avatarModelMembraneFixedJoint_s& fixed) {
  float* blend = &tick.blendMtx->m[0][0];
  for (uint32_t i = 0; i < 16; ++i) {
    blend[i] = 0.0f;
  }
  for (int32_t j = 0; j < fixed.influenceCount; ++j) {
    const avatarModelMembraneInfluence_s& influence = fixed.influences[j];
    const float* mtx = &PoseJointMtx(tick.pose, influence.joint)->m[0][0];
    const float weight = influence.weight;
    for (uint32_t i = 0; i < 16; ++i) {
      blend[i] += mtx[i] * weight;
    }
  }
  d3dx::D3DXMatrixMultiply(tick.blendMtx, tick.blendMtx, tick.basisMtx);
}

// Where a skinned fixed joint wants its joint: its rest position through the blended matrix (with the model scale as
// its basis for a scaled only unit).
mlVec SkinnedTarget(const MembraneTick& tick, const avatarModelMembraneFixedJoint_s& fixed, bool scaledOnly) {
  BlendJointMatrices(tick, fixed);
  mlMtx44& m = *tick.blendMtx;
  if (scaledOnly) {
    m.m[0][0] = tick.modelScale->x;
    m.m[1][0] = 0.0f;
    m.m[1][1] = tick.modelScale->y;
    m.m[2][0] = 0.0f;
    m.m[2][2] = tick.modelScale->z;
    m.m[0][1] = 0.0f;
    m.m[2][1] = 0.0f;
    m.m[0][2] = 0.0f;
    m.m[1][2] = 0.0f;
  }
  return TransformPoint(fixed.pos, m);
}

// A free joint pulled toward its fixed joint's target: the stiffness scaled pull added to its force, and when it has
// strayed past the maximum distance it is put back on the sphere of that radius around the target, now and last.
void PullJoint(const MembraneTick& tick, avatarModelMembraneUnit_s* unit, const avatarModelMembraneFixedJoint_s& fixed, ml::mlInfSprJoint_s* joint, const mlVec& target) {
  const mlVec delta = target - joint->curJointPos;
  const float stiffness = fixed.stiffness;
  const float forceScale = joint->invMass;
  joint->accel += delta * stiffness * forceScale;
  const float maxDistance = fixed.maxDistance * tick.modelScale->x;
  const float distance = Length(delta);
  if (!(distance > maxDistance)) {
    return;
  }
  const float pull = (-1.0f / distance) * maxDistance;
  const mlVec clamped = delta * pull + target;
  joint->curJointPos = clamped;
  JointAt(unit, fixed.index)->lastJointPos = clamped;
}

// Every fixed joint of a unit drives its joint: a skinned one through its pose joints, an unskinned one of a reaching
// unit to the unit's force point, any other through the basis. A held joint is placed, a free one pulled.
void DriveFixedJoints(const MembraneTick& tick, avatarModelMembraneUnit_s* unit, bool scaledOnly) {
  for (int32_t i = 0; i < unit->fixedJointCount; ++i) {
    const avatarModelMembraneFixedJoint_s& fixed = unit->fixedJointList[i];
    mlVec target;
    if (fixed.influenceCount != 0) {
      target = SkinnedTarget(tick, fixed, scaledOnly);
    } else if (unit->type == kMembraneTypeReaching) {
      target = unit->appliedForce;
    } else {
      target = TransformPoint(fixed.pos, *tick.basisMtx);
    }
    ml::mlInfSprJoint_s* joint = JointAt(unit, fixed.index);
    if (joint->isFixed != 0) {
      joint->curJointPos = target;
    } else {
      PullJoint(tick, unit, fixed, joint, target);
    }
  }
}

// A normal packed 10:10:10 for the vertex buffer: x by 511 in the low bits, y and z by -511 above it, combined as the
// original does (x less the shifted y and z).
uint32_t PackNormal(const mlVec& normal) {
  const uint32_t x = static_cast<uint32_t>(fpu::ConvertToInt32TowardZero(normal.x * kNormalX));
  const uint32_t y = static_cast<uint32_t>(fpu::ConvertToInt32TowardZero(normal.y * kNormalYZ));
  const uint32_t z = static_cast<uint32_t>(fpu::ConvertToInt32TowardZero(normal.z * kNormalYZ));
  return x - (((z << 10) + y) << 10);
}

// The console vertex the membranes write: the position's three floats at dword 0 and the packed normal at dword 3.
constexpr uint32_t kPositionDword = 0;
constexpr uint32_t kNormalDword = 3;
constexpr uint8_t kFormat2_10_10_10 = 7;

// A packed field as the install decodes it to the CPU vertex's raw floats (install/xenos/vertex_decode.cpp Unpack).
float UnpackField(uint32_t value, uint32_t bits, bool isSigned, bool isInteger) {
  if (isSigned) {
    const int32_t shift = 32 - static_cast<int32_t>(bits);
    const int32_t v = static_cast<int32_t>(value << shift) >> shift;
    return isInteger ? static_cast<float>(v) : std::fmax(static_cast<float>(v) / static_cast<float>((1u << (bits - 1)) - 1), -1.0f);
  }
  return isInteger ? static_cast<float>(value) : static_cast<float>(value) / static_cast<float>((1u << bits) - 1);
}

// The scene graph instance's dynamic vertices of a membrane joint (scenegraphInstUpdateDynamicVertex inlined): each
// vertex buffer vertex the joint stands for gets its position and normal. The console wrote the position's floats and
// the packed normal word into its own vertex; natively the CPU vertex holds the install's decoded elements as floats
// (ndVertexBuffer_s), so the position goes into the element that sat at dword 0 and the packed normal, decoded as the
// install decodes it, into the one that sat at dword 3.
void WriteJointVertices(model::modelInst_s* drawModel, const scenegraph::dbScenegraph_s* scenegraph, uint32_t index, int32_t joint, const mlVec& position, const mlVec& normal) {
  scenegraph::scenegraphInst_s* sgInst = gl::glModelGetScenegraphInst(drawModel);
  const dbScenegraphMembraneJoint_s& record = scenegraph->membraneUnitList.get()[index].joints[joint];
  if (record.vertexCount <= 0 || sgInst->dynamicVertexBuffer[0] == nullptr) {
    return;
  }
  const uint32_t packed = PackNormal(normal);
  for (int32_t n = 0; n < record.vertexCount; ++n) {
    const scenegraph::dbScenegraphMembraneVertex_s& entry = record.vertices[n];
    const auto* buffer = reinterpret_cast<const scenegraph::ndVertexBuffer_s*>(sgInst->nodeArray[entry.node].get());
    if (entry.offset >= static_cast<uint32_t>(buffer->numVerticesPerStream)) {
      continue;
    }
    uint8_t* base = sgInst->dynamicVertexBuffer[0] + sgInst->dynamicVertexBufferNodeOffsetArray[entry.node];
    float* vertex = reinterpret_cast<float*>(base + static_cast<size_t>(buffer->vertexStride) * entry.offset);
    for (uint32_t e = 0; e < buffer->numElements; ++e) {
      const scenegraph::ndVertexElement_s& element = buffer->elements[e];
      float* out = vertex + element.offsetFloats;
      if (element.offsetDwords == kPositionDword && element.numComponents >= 3) {
        out[0] = position.x;
        out[1] = position.y;
        out[2] = position.z;
      } else if (element.offsetDwords == kNormalDword && element.format == kFormat2_10_10_10) {
        const bool isSigned = element.isSigned != 0;
        const bool isInteger = element.isInteger != 0;
        for (uint32_t c = 0; c < 3 && c < element.numComponents; ++c) {
          out[c] = UnpackField((packed >> (c * 10)) & 0x3FF, 10, isSigned, isInteger);
        }
        if (element.numComponents == 4) {
          out[3] = UnpackField(packed >> 30, 2, isSigned, isInteger);
        }
      }
    }
  }
}

// Every joint of a unit written to the scene graph's dynamic vertices (its position and normal back into model space
// through the inverse basis), and its acceleration set to the fall: -20 for the falling types, none for the rest.
void WriteDynamicVertices(const MembraneTick& tick, avatarModelMembraneUnit_s* unit, uint32_t index, const scenegraph::dbScenegraph_s* scenegraph) {
  const int32_t type = unit->type;
  const int32_t falls = (type == kMembraneTypeHanging || type == 0 || type == kMembraneTypeReaching) ? 1 : 0;
  const float fall = (static_cast<float>(falls) * tick.fallSign) * kFall;
  const int32_t count = static_cast<int32_t>(unit->system.numJoints);
  const mlMtx44* inverse = tick.inverseBasisMtx;
  for (int32_t i = 0; i < count; ++i) {
    ml::mlInfSprJoint_s* joint = JointAt(unit, static_cast<uint32_t>(i));
    const mlVec position = TransformPoint(joint->curJointPos, *inverse);
    const mlVec normal = TransformVector(unit->vertexNormalList[i], *inverse) * tick.inverseScale;
    WriteJointVertices(tick.drawModel, scenegraph, index, i, position, normal);
    joint->accel = {0.0f, fall, 0.0f};
  }
}

// mlRndInstFloatRange inlined: the thread's seed stepped, its mantissa made a float from 0 to 1, then scaled by `span`
// and lowered by `low`.
float RandomRange(float span, float low) {
  const float unit = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr()) - 1.0f;
  return unit * span - low;
}

// One joint in five, a different five each tick, given a random push (mostly sideways, x and z from -950 to 1000, y
// from -1 to 1) blended a tenth into its last one and added to its force.
void WobbleJoints(const MembraneTick& tick, avatarModelMembraneUnit_s* unit) {
  for (int32_t i = static_cast<int32_t>(tick.wobbleFirst); i < static_cast<int32_t>(unit->system.numJoints); i += static_cast<int32_t>(kWobbleStride)) {
    if (JointAt(unit, static_cast<uint32_t>(i))->isFixed != 0) {
      continue;
    }
    const float rx = RandomRange(kRandomSpan, kRandomLow);
    const float ry = RandomRange(2.0f, 1.0f);
    const float rz = RandomRange(kRandomSpan, kRandomLow);
    ml::mlInfSprJoint_s* joint = JointAt(unit, static_cast<uint32_t>(i));
    const mlVec last = joint->lastAccel;
    const mlVec accel = {last.x * kAccelKeep + rx * kAccelRandom, last.y * kAccelKeep + ry * kAccelRandom, last.z * kAccelKeep + rz * kAccelRandom};
    const float forceScale = joint->invMass;
    joint->accel += accel * forceScale;
    JointAt(unit, static_cast<uint32_t>(i))->lastAccel = accel;
  }
}

// One enabled membrane unit: culled by its world box against the main camera's frustum unless in the avatar viewer,
// then its fixed joints driven, its springs stepped and constrained, its normals built, its vertices written and its
// free joints pushed about.
void TickUnit(const MembraneTick& tick, avatarModelMembraneUnit_s* unit, uint32_t index) {
  meGetWorldspaceMembraneAABB(unit, tick.basisMtx, tick.boxMin, tick.boxMax);
  cam::camMainWorkspace_s* camera = cam::camMainGetWorkspace();
  if (tick.isAvatarViewer == 0 && intersect::intrStaticFrustumAABBInexact(&camera->clipFrustum, tick.boxMin, tick.boxMax, &camera->virtCam->planeIdx) == 0) {
    return;
  }
  const bool scaledOnly = unit->type == kMembraneTypeScaledOnly;
  unit->system.scale = tick.scale;
  DriveFixedJoints(tick, unit, scaledOnly);
  const float step = std::min(kMaxStep, tick.elapsedTime);
  ml::mlVerletIntegrate(&unit->system, step);
  for (int pass = 0; pass < 4; ++pass) {
    ml::mlInfSprVerlet(&unit->system);
  }
  meBuildNormals(unit, index, tick.model);
  if (tick.model == nullptr) {
    return;
  }
  const scenegraph::dbScenegraph_s* scenegraph = db::dbModelGetScenegraph(tick.model);
  if (scenegraph != nullptr && scenegraph->membraneUnitListSize != 0) {
    WriteDynamicVertices(tick, unit, index, scenegraph);
  }
  WobbleJoints(tick, unit);
}

void PackFixedJointList(const avatarModelMembraneUnit_s* unit, uint8_t* bytes, uint32_t size) {
  std::memset(bytes, 0, size);
  if (unit->fixedJointList == nullptr) {
    return;
  }
  uint32_t influenceAt = static_cast<uint32_t>(unit->fixedJointCount) * kGuestFixedJointSize;
  for (int32_t i = 0; i < unit->fixedJointCount; ++i) {
    const avatarModelMembraneFixedJoint_s& fixed = unit->fixedJointList[i];
    uint8_t* entry = bytes + static_cast<uint32_t>(i) * kGuestFixedJointSize;
    if (static_cast<uint32_t>(i + 1) * kGuestFixedJointSize > size) {
      return;
    }
    StoreBig32(entry + 0, fixed.index);
    StoreBig32(entry + 4, std::bit_cast<uint32_t>(fixed.pos.x));
    StoreBig32(entry + 8, std::bit_cast<uint32_t>(fixed.pos.y));
    StoreBig32(entry + 12, std::bit_cast<uint32_t>(fixed.pos.z));
    StoreBig32(entry + 16, std::bit_cast<uint32_t>(fixed.stiffness));
    StoreBig32(entry + 20, std::bit_cast<uint32_t>(fixed.maxDistance));
    StoreBig32(entry + 24, static_cast<uint32_t>(fixed.influenceCount));
    for (int32_t k = 0; k < fixed.influenceCount && influenceAt + kGuestInfluenceSize <= size; ++k, influenceAt += kGuestInfluenceSize) {
      bytes[influenceAt + 0] = static_cast<uint8_t>(fixed.influences[k].joint >> 8);
      bytes[influenceAt + 1] = static_cast<uint8_t>(fixed.influences[k].joint);
      StoreBig32(bytes + influenceAt + 4, std::bit_cast<uint32_t>(fixed.influences[k].weight));
    }
  }
}

void UnpackFixedJointList(avatarModelMembraneUnit_s* unit, const uint8_t* bytes, uint32_t size) {
  if (unit->fixedJointList == nullptr) {
    return;
  }
  avatarModelMembraneInfluence_s* influences = reinterpret_cast<avatarModelMembraneInfluence_s*>(unit->fixedJointList + unit->fixedJointCount);
  uint32_t influenceAt = static_cast<uint32_t>(unit->fixedJointCount) * kGuestFixedJointSize;
  for (int32_t i = 0; i < unit->fixedJointCount; ++i) {
    avatarModelMembraneFixedJoint_s& fixed = unit->fixedJointList[i];
    const uint8_t* entry = bytes + static_cast<uint32_t>(i) * kGuestFixedJointSize;
    if (static_cast<uint32_t>(i + 1) * kGuestFixedJointSize > size) {
      return;
    }
    fixed.index = LoadBig32(entry + 0);
    fixed.pos.x = std::bit_cast<float>(LoadBig32(entry + 4));
    fixed.pos.y = std::bit_cast<float>(LoadBig32(entry + 8));
    fixed.pos.z = std::bit_cast<float>(LoadBig32(entry + 12));
    fixed.stiffness = std::bit_cast<float>(LoadBig32(entry + 16));
    fixed.maxDistance = std::bit_cast<float>(LoadBig32(entry + 20));
    fixed.influenceCount = static_cast<int32_t>(LoadBig32(entry + 24));
    fixed.influences = influences;
    for (int32_t k = 0; k < fixed.influenceCount && influenceAt + kGuestInfluenceSize <= size; ++k, influenceAt += kGuestInfluenceSize) {
      influences->joint = static_cast<uint16_t>((bytes[influenceAt + 0] << 8) | bytes[influenceAt + 1]);
      influences->weight = std::bit_cast<float>(LoadBig32(bytes + influenceAt + 4));
      ++influences;
    }
  }
}

// The fixed joint list's save block, its bytes in the guest's layout.
void SerialiseFixedJointList(serialiseStream_s* stream, avatarModelMembraneUnit_s* unit) {
  const uint32_t size = unit->fixedJointListSize;
  uint8_t* bytes = static_cast<uint8_t*>(gl::glMemAllocCleared(size != 0 ? size : 1));
  if (stream->streamType == kStreamWrite) {
    PackFixedJointList(unit, bytes, size);
  }
  const int32_t result = serialise::RWBlock(stream, bytes, size, "fixedJointList");
  if (stream->streamType == kStreamRead && result != 0) {
    UnpackFixedJointList(unit, bytes, size);
  }
  gl::glMemFree(bytes);
}

// The membrane mesh of a unit: its record in the model's scene graph.
const dbScenegraphMembraneUnit_s& MeshOf(const db::dbModel_s* model, uint32_t index) {
  const scenegraph::dbScenegraph_s* scenegraph = db::dbModelGetScenegraph(model);
  return scenegraph->membraneUnitList.get()[index];
}

// v at length 1, zero where it is zero.
mlVec Normalise(const mlVec& v) {
  const float lengthSquared = LengthSq(v);
  return lengthSquared == 0.0f ? mlVec{} : v / std::sqrt(lengthSquared);
}

}  // namespace

// meGetWorldspaceMembraneAABB(unit, mtx, outMin, outMax): the box of a membrane unit's object space box corners through
// the matrix, grown to take in the unit's force point when it is an enabled reaching unit.
void meGetWorldspaceMembraneAABB(const avatarModelMembraneUnit_s* unit, const mlMtx44* mtx, mlVec* outMin, mlVec* outMax) {
  const mlVec a = TransformPoint(unit->aabbMin, *mtx);
  const mlVec b = TransformPoint(unit->aabbMax, *mtx);
  *outMin = Min(a, b);
  *outMax = Max(a, b);
  if (unit->type == kMembraneTypeReaching && unit->isEnabled != 0) {
    *outMin = Min(*outMin, unit->appliedForce);
    *outMax = Max(*outMax, unit->appliedForce);
  }
}
DETIP_NATIVE(sub_821E9438, meGetWorldspaceMembraneAABB);

// avatarModelMembraneUnit_Serialise(stream, unit): a membrane unit: its type and enabled flag, its spring system and
// box as structures, its buffers as pointers and its fixed joint list as a block. Returns 1.
int32_t avatarModelMembraneUnit_Serialise(serialiseStream_s* stream, avatarModelMembraneUnit_s* unit) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(avatarModelMembraneUnit_s));
  serialise::RWInt(stream, &unit->type, "type");
  serialise::RWBool(stream, &unit->isEnabled, "isEnabled");
  serialise::RWStructure(stream, &unit->system, "system", kNodeTypeVerletSystem, 1, ml::mlInfSprSystem_Serialise);
  serialise::RWStructure(stream, &unit->aabbMin, "aabbMin", kNodeTypeVec, 1, ml::mlVec_Serialise);
  serialise::RWStructure(stream, &unit->aabbMax, "aabbMax", kNodeTypeVec, 1, ml::mlVec_Serialise);
  serialise::RWPointer(stream, &unit->jointBuffer, "jointBuffer");
  serialise::RWPointer(stream, &unit->constraintBuffer, "constraintBuffer");
  serialise::RWPointer(stream, &unit->triangleNormalList, "triangleNormalList");
  serialise::RWPointer(stream, &unit->vertexNormalList, "vertexNormalList");
  SerialiseFixedJointList(stream, unit);
  serialise::RWPointer(stream, &unit->blockAllocation, "_blockAllocationPtr");
  return 1;
}
DETIP_NATIVE(sub_821E95C8, avatarModelMembraneUnit_Serialise);

// avatarModelMembraneDestruct(membranes): every membrane's buffer freed, then the list.
void avatarModelMembraneDestruct(avatarModelMembrane_s* membranes) {
  ds::dsList_s* list = membranes->unitList;
  if (list == nullptr) {
    return;
  }
  avatarModelMembraneUnit_s* top = TopUnit(list);
  for (avatarModelMembraneUnit_s* unit = FirstUnit(list); unit < top; ++unit) {
    if (unit->blockAllocation != nullptr) {
      gl::glMemFree(unit->blockAllocation);
      unit->blockAllocation = nullptr;
    }
  }
  gl::glMemFree(membranes->unitList);
  membranes->unitList = nullptr;
}
DETIP_NATIVE(sub_821E8538, avatarModelMembraneDestruct);

// avatarModelMembraneSceneInsert(avatar): the avatar's world matrix (its own times every parent's it is attached to)
// applied to each of its membranes' joints.
void avatarModelMembraneSceneInsert(avatarInst_s* avatar) {
  mlMtx44 world;
  ml::mlMtxIdentity(&world);
  avatarInst_s* node = avatar;
  do {
    d3dx::D3DXMatrixMultiply(&world, &world, &node->_mtx.basis);
    if (node->_attach == nullptr) {
      break;
    }
    node = AttachParent(node);
  } while (node != nullptr);
  ds::dsList_s* list = avatar->_model.membraneList.unitList;
  if (list == nullptr) {
    return;
  }
  avatarModelMembraneUnit_s* top = TopUnit(list);
  for (avatarModelMembraneUnit_s* unit = FirstUnit(list); unit < top; ++unit) {
    ml::mlVerletTransform(&unit->system, &world);
  }
}
DETIP_NATIVE(sub_821E85A8, avatarModelMembraneSceneInsert);

// avatarModelMembraneTickFromGraphicsThread(avatar, model, membranes, light, view): unless the view pauses membranes,
// the membranes ticked with the light's gravity, the inverse of its basis, its time step and the model's pose of the
// view's pose buffer (its override when set).
void avatarModelMembraneTickFromGraphicsThread(avatarInst_s* avatar, model::modelInst_s* model, avatarModelMembrane_s* membranes, const scene::sceneObjDrawLight_s* light, const scene::sceneObjDrawView_s* view) {
  if (scene::sceneObjDrawViewGetMembranesPaused(view) != 0) {
    return;
  }
  const mlMtx44* mtx = scene::sceneObjDrawLightGetBasis(light);
  const mlVec gravity = *scene::sceneObjDrawLightGetGravity(light);
  mlMtx44 inverse;
  d3dx::D3DXMatrixInverse(&inverse, nullptr, mtx);
  const uint32_t buffer = scene::sceneObjDrawViewGetPoseBuffer(view);
  const float time = scene::sceneObjDrawLightGetTime(light);
  model::modelInst_s* drawModel = avatar->_model.draw;
  const anim::animPose_s* components = gl::glModelGetPoseOverride(drawModel, buffer);
  if (components == nullptr) {
    components = gl::glModelGetPoseStandard(drawModel, buffer);
  }
  avatarModelMembraneTickWithComponents(model, components, membranes, mtx, &inverse, &gravity, time, 0);
}
DETIP_NATIVE(sub_821E8738, avatarModelMembraneTickFromGraphicsThread);

// avatarModelMembraneSetUnitForces(membranes, force): every membrane unit given the force (the original unrolls the
// loop four units at a time).
void avatarModelMembraneSetUnitForces(avatarModelMembrane_s* membranes, const mlVec* force) {
  if (membranes == nullptr) {
    return;
  }
  ds::dsList_s* list = membranes->unitList;
  if (list == nullptr) {
    return;
  }
  avatarModelMembraneUnit_s* first = FirstUnit(list);
  avatarModelMembraneUnit_s* top = TopUnit(list);
  if (first >= top) {
    return;
  }
  for (avatarModelMembraneUnit_s* unit = first; unit < top; ++unit) {
    unit->appliedForce = *force;
  }
}
DETIP_NATIVE(sub_821E8658, avatarModelMembraneSetUnitForces);

// avatarModelMembrane_Serialise(stream, membranes): every unit, the applied force (cleared on a failed read, failing
// the stream) and the cached type mask.
int32_t avatarModelMembrane_Serialise(serialiseStream_s* stream, avatarModelMembrane_s* membranes) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(avatarModelMembrane_s));
  for (uint8_t* unit = ds::dsListSerialiseInitX(stream, &membranes->unitList, static_cast<int32_t>(sizeof(avatarModelMembraneUnit_s)), "unitList", 0); unit != nullptr; unit = ds::dsListSerialiseLoopX(stream, membranes->unitList, unit)) {
    avatarModelMembraneUnit_Serialise(stream, reinterpret_cast<avatarModelMembraneUnit_s*>(unit));
  }
  serialise::RWStructure(stream, &membranes->appliedForce, "appliedForce", kNodeTypeVec, 1, ml::mlVec_Serialise);
  serialise::RWInt(stream, &membranes->cachedMembraneTypeMask, "cachedMembraneTypeMask");
  return 1;
}
DETIP_NATIVE(sub_821E9898, avatarModelMembrane_Serialise);

// avatarModelMembraneTickWithComponents(drawModel, pose, membranes, basisMtx, inverseBasisMtx, modelScale, elapsedTime,
// isAvatarViewer): every enabled membrane unit of the list stepped one tick against the model's pose. isAvatarViewer
// is the original's ninth argument, on the stack.
void avatarModelMembraneTickWithComponents(model::modelInst_s* drawModel, const anim::animPose_s* pose, avatarModelMembrane_s* membranes, const mlMtx44* basisMtx, const mlMtx44* inverseBasisMtx, const mlVec* modelScale, float elapsedTime, uint32_t isAvatarViewer) {
  mlMtx44 blendMtx;
  mlVec boxMin;
  mlVec boxMax;
  MembraneTick tick{};
  tick.drawModel = drawModel;
  tick.pose = pose;
  tick.basisMtx = basisMtx;
  tick.inverseBasisMtx = inverseBasisMtx;
  tick.modelScale = modelScale;
  tick.model = gl::glModelGetDbModel(drawModel);
  tick.isAvatarViewer = isAvatarViewer;
  tick.elapsedTime = elapsedTime;
  tick.blendMtx = &blendMtx;
  tick.boxMin = &boxMin;
  tick.boxMax = &boxMax;
  const float scaleSquared = LengthSq(Row(*basisMtx, 0));
  tick.scale = scaleSquared == 0.0f ? 0.0f : std::sqrt(scaleSquared);
  const float inverseSquared = LengthSq(Row(*inverseBasisMtx, 0));
  float inverseLength = 1.0f;
  if (inverseSquared != 0.0f) {
    inverseLength = std::sqrt(inverseSquared);
    if (inverseLength == 0.0f) {
      inverseLength = 1.0f;
    }
  }
  tick.inverseScale = 1.0f / inverseLength;
  tick.fallSign = isAvatarViewer != 0 ? -tick.scale : 1.0f;
  ds::dsList_s* list = membranes->unitList;
  tick.wobbleFirst = app::appGetTickCount() % kWobbleStride;
  if (list == nullptr || list->listSize == 0) {
    return;
  }
  avatarModelMembraneUnit_s* top = TopUnit(list);
  uint32_t index = 0;
  for (avatarModelMembraneUnit_s* unit = FirstUnit(list); unit < top; ++unit, ++index) {
    if (unit->isEnabled != 0) {
      TickUnit(tick, unit, index);
    }
  }
}
DETIP_NATIVE(sub_821E87F0, avatarModelMembraneTickWithComponents);

// meBuildNormals(unit, index, model): a quarter of a membrane unit's normals rebuilt (the quarter the game's tick
// picks): each triangle's from its three corners, then each vertex's as the normalised sum of its triangles' normals.
// The model's membrane mesh gives the triangles (three u16 joints each) and the vertices (their triangle lists).
void meBuildNormals(avatarModelMembraneUnit_s* unit, uint32_t index, const db::dbModel_s* model) {
  const uint32_t first = app::appGetTickCount() & 3;
  if (static_cast<int32_t>(first) < static_cast<int32_t>(MeshOf(model, index).triangleCount)) {
    for (uint32_t triangle = first; static_cast<int32_t>(triangle) < static_cast<int32_t>(MeshOf(model, index).triangleCount); triangle += 4) {
      const ml::mlInfSprJoint_s* points = unit->system.joint;
      const uint16_t* corners = MeshOf(model, index).triangles + triangle * 3;
      const mlVec p0 = points[corners[0]].curJointPos;
      const mlVec p1 = points[corners[1]].curJointPos;
      const mlVec p2 = points[corners[2]].curJointPos;
      unit->triangleNormalList[triangle] = Normalise(Cross(p1 - p0, p2 - p0));
    }
  }
  if (static_cast<int32_t>(first) < static_cast<int32_t>(MeshOf(model, index).jointCount)) {
    for (uint32_t vertex = first; static_cast<int32_t>(vertex) < static_cast<int32_t>(MeshOf(model, index).jointCount); vertex += 4) {
      const dbScenegraphMembraneJoint_s& record = MeshOf(model, index).joints[vertex];
      mlVec sum = {0.0f, 0.0f, 0.0f};
      int32_t count = record.triangleCount;
      const mlVec* triangleNormals = unit->triangleNormalList;
      const uint16_t* triangles = record.triangles;
      for (; count > 0; --count) {
        const uint32_t triangle = *triangles;
        ++triangles;
        sum += triangleNormals[triangle];
      }
      unit->vertexNormalList[vertex] = Normalise(sum);
    }
  }
}
DETIP_NATIVE(sub_821E91D0, meBuildNormals);

}  // namespace detip::native::avatar
