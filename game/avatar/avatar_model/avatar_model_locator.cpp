// avatar_model_locator, native: an avatar's model locators: found by id, counted, and where they are in the world. The
// source file also builds an avatar's membranes (the soft verlet skins of its model) from the model's scene graph.
//
// The locators and the scene graph's membranes are model asset data; they are read through the db and scenegraph
// accessors and record structs of avatar_pending.h, which a native loader fills from the installed model.

#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/avatar/avatar_support.h"
#include "game/db/db.h"
#include "game/ds/ds_list.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_mtx/ml_mtx_basis.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::avatar {

namespace {

using scenegraph::dbScenegraphMembraneJoint_s;
using scenegraph::dbScenegraphMembraneUnit_s;

constexpr float kGravity = -20.0f;           // 0x82161780
constexpr float kDefaultStiffness = 0.0001f;  // 0x82161404 (0x38D1B717)

// The model's pose, null without a model.
const anim::animPose_s* Pose(const avatarInst_s* inst) {
  model::modelInst_s* model = inst->_model.draw;
  return model != nullptr ? gl::glModelGetPose(model) : nullptr;
}

// The scene graph's membrane records.
const dbScenegraphMembraneUnit_s* MembraneDefs(const scenegraph::dbScenegraph_s* scenegraph) {
  return scenegraph->membraneUnitList.get();
}

// Whether a joint goes in the fixed joint list: fixed, or every joint of a type other than 0 and 4.
bool IsFixedJoint(const dbScenegraphMembraneJoint_s& joint, const dbScenegraphMembraneUnit_s& def) {
  if (joint.fixed != 0) {
    return true;
  }
  return def.type != 0 && def.type != kMembraneTypeReaching;
}

// A pointer rounded up to the alignment of T.
template <typename T>
uint8_t* AlignFor(uint8_t* cursor) {
  const uintptr_t mask = alignof(T) - 1;
  return reinterpret_cast<uint8_t*>((reinterpret_cast<uintptr_t>(cursor) + mask) & ~mask);
}

// One membrane unit from scenegraph membrane `index`: its box, one allocation split into its buffers, its spring
// system, its joints (with gravity for types 0, 2 and 4), its fixed joint list and the constraints of nonzero length.
// The allocation is sized natively: the guest's fixed joint bytes (meGetStreamDataSize, 32 a fixed joint and 8 an
// influence) are kept in fixedJointListSize for the save, and the list itself is laid out with the native sizes, after
// the normals and aligned for its pointers.
void ConstructUnit(avatarModelMembraneUnit_s* unit, const scenegraph::dbScenegraph_s* scenegraph, int32_t index, float gravity, float defaultStiffness) {
  const auto def = [&]() -> const dbScenegraphMembraneUnit_s& { return MembraneDefs(scenegraph)[index]; };
  uint32_t weightTotal = 0;
  {
    const dbScenegraphMembraneUnit_s& d = def();
    int32_t fixedCount = 0;
    const int32_t joints = static_cast<int32_t>(d.jointCount);
    for (int32_t j = 0; j < joints; ++j) {
      if (IsFixedJoint(d.joints[j], d)) {
        ++fixedCount;
        weightTotal += static_cast<uint32_t>(d.joints[j].weightCount);
      }
    }
    unit->fixedJointCount = fixedCount;
  }
  db::dbScenegraphGetMembraneBoundingBox(scenegraph, static_cast<uint32_t>(index), 0, &unit->aabbMin, &unit->aabbMax);
  const uint32_t guestFixedBytes = db::meGetStreamDataSize(scenegraph, index);
  {
    const dbScenegraphMembraneUnit_s& d = def();
    const uint32_t joints = d.jointCount;
    const uint32_t triangles = d.triangleCount + joints;
    const size_t fixedBytes = guestFixedBytes != 0 ? static_cast<size_t>(unit->fixedJointCount) * sizeof(avatarModelMembraneFixedJoint_s) + weightTotal * sizeof(avatarModelMembraneInfluence_s) + alignof(avatarModelMembraneFixedJoint_s) : 0;
    const size_t size = fixedBytes + joints * sizeof(ml::mlInfSprJoint_s) + d.constraintCount * sizeof(ml::mlInfSprConstraint_s) + triangles * sizeof(mlVec);
    unit->blockAllocation = static_cast<uint8_t*>(gl::glMemAlloc(static_cast<uint32_t>(size)));
  }
  uint8_t* cursor = unit->blockAllocation;
  unit->fixedJointListSize = db::meGetStreamDataSize(scenegraph, index);
  if (def().jointCount != 0) {
    unit->jointBuffer = reinterpret_cast<ml::mlInfSprJoint_s*>(cursor);
    cursor += def().jointCount * sizeof(ml::mlInfSprJoint_s);
  } else {
    unit->jointBuffer = nullptr;
  }
  if (def().constraintCount != 0) {
    unit->constraintBuffer = reinterpret_cast<ml::mlInfSprConstraint_s*>(cursor);
    cursor += def().constraintCount * sizeof(ml::mlInfSprConstraint_s);
  } else {
    unit->constraintBuffer = nullptr;
  }
  if (def().triangleCount != 0) {
    unit->triangleNormalList = reinterpret_cast<mlVec*>(cursor);
    cursor += def().triangleCount * sizeof(mlVec);
  } else {
    unit->triangleNormalList = nullptr;
  }
  if (def().jointCount != 0) {
    unit->vertexNormalList = reinterpret_cast<mlVec*>(cursor);
    cursor += def().jointCount * sizeof(mlVec);
  } else {
    unit->vertexNormalList = nullptr;
  }
  unit->fixedJointList = db::meGetStreamDataSize(scenegraph, index) != 0 ? reinterpret_cast<avatarModelMembraneFixedJoint_s*>(AlignFor<avatarModelMembraneFixedJoint_s>(cursor)) : nullptr;
  // mlVerletSystemInit, inlined, then the system pointed at the buffers.
  ml::mlInfSprSystem_s& system = unit->system;
  system.numJoints = 0;
  system.drag = defaultStiffness;
  system.maxConstraints = 0;
  system.scale = 1.0f;
  system.isUsingSqrtApprox = 0;
  system.isLockedConstraints = 0;
  system.numUnfixedConstraints = 0;
  system.numConstraints = 0;
  system.numJoints = def().jointCount;
  system.joint = unit->jointBuffer;
  system.constraint = unit->constraintBuffer;
  system.maxConstraints = def().constraintCount;
  system.numConstraints = 0;
  avatarModelMembraneFixedJoint_s* fixedEntry = unit->fixedJointList;
  system.drag = def().stiffness;
  system.isUsingSqrtApprox = 0;
  const int32_t type = def().type;
  unit->type = type;
  unit->isEnabled = type != kMembraneTypeReaching ? 1 : 0;
  // The fixed joints' influences follow their entries.
  avatarModelMembraneInfluence_s* weights = reinterpret_cast<avatarModelMembraneInfluence_s*>(fixedEntry);
  {
    const dbScenegraphMembraneUnit_s& d = def();
    const int32_t joints = static_cast<int32_t>(d.jointCount);
    for (int32_t j = 0; j < joints; ++j) {
      if (IsFixedJoint(d.joints[j], d)) {
        weights = reinterpret_cast<avatarModelMembraneInfluence_s*>(reinterpret_cast<uint8_t*>(weights) + sizeof(avatarModelMembraneFixedJoint_s));
      }
    }
  }
  for (int32_t j = 0; j < static_cast<int32_t>(def().jointCount); ++j) {
    const dbScenegraphMembraneJoint_s& joint = def().joints[j];
    ml::mlInfSprJoint_s& verlet = system.joint[j];
    unit->appliedForce = {};
    verlet.curJointPos = joint.position;
    const uint32_t fixed = joint.fixed;
    verlet.isFixed = static_cast<uint8_t>(fixed);
    verlet.invMass = 1.0f;
    const int32_t unitType = unit->type;
    const bool falls = unitType == kMembraneTypeHanging || unitType == 0 || unitType == kMembraneTypeReaching;
    verlet.accel = {0.0f, falls ? gravity : 0.0f, 0.0f};
    verlet.lastAccel = {0.0f, falls ? gravity : 0.0f, 0.0f};
    const int32_t currentType = unit->type;
    if (fixed == 0 && (currentType == 0 || currentType == kMembraneTypeReaching)) {
      continue;
    }
    avatarModelMembraneFixedJoint_s* entry = fixedEntry;
    ++fixedEntry;
    entry->influences = weights;
    entry->index = static_cast<uint32_t>(j);
    weights += joint.weightCount;
    entry->influenceCount = joint.weightCount;
    entry->maxDistance = joint.maxDistance;
    entry->stiffness = joint.stiffness;
    entry->pos = joint.position;
    for (int32_t k = 0; k < joint.weightCount; ++k) {
      avatarModelMembraneInfluence_s& to = entry->influences[k];
      to.joint = joint.weights[k].joint;
      to.weight = joint.weights[k].weight;
    }
  }
  // Every joint starts at rest: its last position its position.
  for (uint32_t i = 0; i < system.numJoints; ++i) {
    ml::mlInfSprJoint_s& verlet = system.joint[i];
    verlet.lastJointPos = verlet.curJointPos;
  }
  // The constraints of nonzero length, while the system is not sorted yet.
  for (int32_t c = 0; c < static_cast<int32_t>(def().constraintCount); ++c) {
    const uint8_t sorted = system.isLockedConstraints;
    const ml::mlInfSprJoint_s* verlets = system.joint;
    const uint16_t a = def().constraints[c * 2 + 0];
    const uint16_t b = def().constraints[c * 2 + 1];
    const ml::mlInfSprJoint_s& va = verlets[a];
    const ml::mlInfSprJoint_s& vb = verlets[b];
    const float length = Distance(va.curJointPos, vb.curJointPos);
    if (sorted != 0 || !(length * length > 0.0f)) {
      continue;
    }
    ml::mlInfSprConstraint_s& constraint = system.constraint[system.numConstraints];
    constraint.index1 = a;
    constraint.index2 = b;
    constraint.length = length;
    ++system.numConstraints;
  }
  ml::mlInfSprSortConstraints(&system);
}

}  // namespace

// avatarModelLocatorGetFirst(inst, id): the model's first locator unit with id, or null.
const db::dbLocatorUnit_s* avatarModelLocatorGetFirst(avatarInst_s* inst, uint32_t id) {
  const db::dbLocator_s* locators = inst->_model.locators;
  if (locators == nullptr) {
    return nullptr;
  }
  const uint32_t count = db::dbLocatorGetNumUnits(locators);
  for (uint32_t i = 0; i < count; ++i) {
    const db::dbLocatorUnit_s* unit = db::dbLocatorGetUnit(locators, i);
    if (db::dbLocatorUnitGetId(unit) == (id & 0xFFFFu)) {
      return unit;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_821E7BC0, avatarModelLocatorGetFirst);

// avatarModelLocatorGetNumUnitsWithId(inst, id): how many of the model's locator units have id.
uint32_t avatarModelLocatorGetNumUnitsWithId(avatarInst_s* inst, uint32_t id) {
  const db::dbLocator_s* locators = inst->_model.locators;
  uint32_t count = 0;
  if (locators == nullptr) {
    return 0;
  }
  const uint32_t units = db::dbLocatorGetNumUnits(locators);
  for (uint32_t i = 0; i < units; ++i) {
    if (db::dbLocatorUnitGetId(db::dbLocatorGetUnit(locators, i)) == (id & 0xFFFFu)) {
      ++count;
    }
  }
  return count;
}
DETIP_NATIVE(sub_821E7C18, avatarModelLocatorGetNumUnitsWithId);

// avatarModelLocatorGetNthUnitWithId(inst, id, n): the model's locator unit with id after skipping n of them, or null.
const db::dbLocatorUnit_s* avatarModelLocatorGetNthUnitWithId(avatarInst_s* inst, uint32_t id, uint32_t n) {
  Ptr<const db::dbLocatorUnit_s> unit = nullptr;
  for (;;) {
    const db::dbLocator_s* locators = inst->_model.locators;
    if (locators == nullptr || db::dbLocatorGetNextUnitWithId(locators, &unit, static_cast<uint16_t>(id)) == 0) {
      return nullptr;
    }
    if (n == 0) {
      return unit;
    }
    --n;
  }
}
DETIP_NATIVE(sub_821E7C88, avatarModelLocatorGetNthUnitWithId);

// avatarModelLocatorGetPosition(inst, locator, pos): the locator's position in the world, posed.
void avatarModelLocatorGetPosition(avatarInst_s* inst, const db::dbLocatorUnit_s* locator, mlVec* pos) {
  const anim::animPose_s* pose = Pose(inst);
  db::dbLocatorGetPosition(locator, &inst->_mtx.basis, pose, pos);
}
DETIP_NATIVE(sub_821E7D10, avatarModelLocatorGetPosition);

// avatarModelLocatorGetRotation(inst, locator, rot): the locator's rotation in the world, from its posed matrix.
void avatarModelLocatorGetRotation(avatarInst_s* inst, const db::dbLocatorUnit_s* locator, mlRot_s* rot) {
  mlMtx44 mtx;
  const anim::animPose_s* pose = Pose(inst);
  db::dbLocatorGetMtx(locator, &inst->_mtx.basis, pose, &mtx);
  ml::mlMtxBasisGetRot(&mtx, rot);
}
DETIP_NATIVE(sub_821E7D60, avatarModelLocatorGetRotation);

// avatarModelMembraneConstruct(model, membranes, scale): the model's membranes from its scene graph, one unit each, the
// applied force cleared, then the mask of the unit types present. Without a scene graph or membranes the list is null.
void avatarModelMembraneConstruct(const db::dbModel_s* model, avatarModelMembrane_s* membranes, const mlVec* scale) {
  if (model == nullptr) {
    return;
  }
  const scenegraph::dbScenegraph_s* scenegraph = db::dbModelGetScenegraph(model);
  if (scenegraph == nullptr || scenegraph->membraneUnitListSize == 0) {
    membranes->unitList = nullptr;
    return;
  }
  // Retail quirk: the scale matrix is built and never used.
  mlMtx44 scaling;
  d3dx::D3DXMatrixScaling(&scaling, scale->x, scale->y, scale->z);
  membranes->unitList = ds::dsListAllocX(static_cast<int32_t>(sizeof(avatarModelMembraneUnit_s)), scenegraph->membraneUnitListSize);
  membranes->appliedForce = {};
  for (int32_t index = 0; index < scenegraph->membraneUnitListSize; ++index) {
    avatarModelMembraneUnit_s* unit = static_cast<avatarModelMembraneUnit_s*>(ds::dsListInsert(&membranes->unitList));
    ConstructUnit(unit, scenegraph, index, kGravity, kDefaultStiffness);
  }
  // The cached type mask: a bit for each unit type present.
  const ds::dsList_s* list = membranes->unitList;
  membranes->cachedMembraneTypeMask = 0;
  for (int32_t type = 0; type < kMembraneTypeCount; ++type) {
    if (list == nullptr) {
      continue;
    }
    const uint8_t* top = list->top;
    for (const uint8_t* block = list->base; block < top; block += list->blockSize) {
      if (reinterpret_cast<const avatarModelMembraneUnit_s*>(block)->type == type) {
        membranes->cachedMembraneTypeMask |= 1u << type;
        break;
      }
    }
  }
}
DETIP_NATIVE(sub_821E7DC8, avatarModelMembraneConstruct);

}  // namespace detip::native::avatar
