// avatar_vertexpath, native: an avatar's vertex path: its node states, runtime branches and perches, made from the
// model's vertex path asset, and their serialisers.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/avatar/avatar_vertexpath_support.h"
#include "game/ds/ds_list.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/serialise/serialise.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::avatar {

namespace {

// Per supportPinataTagClass_e its target group, 3 for perch targets (0x820D36F0). The table has 45 entries; a class of
// 45 reads the word after it, which is kept here as the original reads it.
constexpr int32_t kTagGroups[46] = {
    1, 1, 1, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 0x12041406,
};
constexpr int32_t kTagGroupPerchTarget = 3;
constexpr int32_t kTagNone = 46;

// The locator ids of the four perch kinds.
constexpr uint32_t kPerchLocatorA = 274;
constexpr uint32_t kPerchLocatorB = 275;
constexpr uint32_t kPerchLocatorC = 276;
constexpr uint32_t kPerchLocatorD = 277;

// The ground surfaces a node is dropped onto.
constexpr uint32_t kHitMaskGround = 8;

constexpr float kDropHeight = 100.0f;     // 0x8215C72C: how far above a node the ground test starts
constexpr float kPerchNodeRange = 25.0f;  // 0x8212D030: the squared distance within which a perch takes a node

constexpr const char* kNameIsDisabled = "isDisabled";  // 0x82115D44
constexpr const char* kNameOccupiedBy = "occupiedBy";  // 0x82115DB0
constexpr const char* kNameBranch = "branch";          // 0x82115DBC
constexpr const char* kNamePerch = "perch";            // 0x82115DC4
constexpr uint32_t kBranchNodeType = 7023;
constexpr uint32_t kPerchNodeType = 7024;

// Branch types that take one occupant whatever their data says.
bool SingleOccupant(int32_t type) {
  return type == 1 || type == 2 || type == 12 || type == 4 || type == 13;
}

avatarVertexPathPerch_s* PerchAt(ds::dsList_s* list, uint32_t index) {
  return reinterpret_cast<avatarVertexPathPerch_s*>(list->base + static_cast<uint32_t>(list->blockSize) * index);
}

}  // namespace

// avatarVertexPathSetPerchDisabled(avatar, perch, disabled): the perch (none below 0) disabled or enabled, and the
// avatar's target group updated when its tag class is a perch target.
void avatarVertexPathSetPerchDisabled(avatarInst_s* avatar, int32_t perch, uint32_t disabled) {
  if (perch >= 0) {
    PerchAt(avatar->_vertexPath.perchList, static_cast<uint32_t>(perch))->isDisabled = static_cast<int32_t>(disabled);
  }
  const int32_t tag = static_cast<int32_t>(avatar->_pinata.tagClass);
  if (tag == kTagNone) {
    return;
  }
  if (kTagGroups[tag] != kTagGroupPerchTarget) {
    return;
  }
  support::supportPinataTargetUpdateGroup(scene::scenePinataGetTargetGroups(app::appSceneGetPinata(avatar->scene)), avatarInstGetPinataTargetHandle(avatar), 1);
}
DETIP_NATIVE(sub_821EDDC8, avatarVertexPathSetPerchDisabled);

// avatarVertexPathPerch_Serialise(stream, perch): whether it is disabled, and who occupies it.
int32_t avatarVertexPathPerch_Serialise(serialiseStream_s* stream, avatarVertexPathPerch_s* perch) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(avatarVertexPathPerch_s)));
  serialise::RWBool(stream, &perch->isDisabled, kNameIsDisabled);
  serialise::RWPointer(stream, &perch->occupiedBy, kNameOccupiedBy);
  return 1;
}
DETIP_NATIVE(sub_821EE448, avatarVertexPathPerch_Serialise);

// avatarVertexPath_Serialise(stream, path): every branch (a failed one cleared on a read, failing the stream) and every
// perch, each as a structure of its own, in a serialising loop.
int32_t avatarVertexPath_Serialise(serialiseStream_s* stream, avatarVertexPath_s* path) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(avatarVertexPath_s)));
  if (path->branch != nullptr) {
    serialise::serialiseStreamSetIsSerialisingLoop(stream, 1);
    for (int32_t i = 0; i < path->maxBranchId; ++i) {
      avatarVertexPathBranch_s* branch = &path->branch[i];
      if (serialise::serialiseStreamRW_BeginStructureX(stream, branch, kNameBranch, kBranchNodeType, 1) != 0) {
        avatarVertexPathBranch_Serialise(stream, branch);
        if (serialise::serialiseStreamRW_EndStructureX2(stream) != 0) {
          continue;
        }
      }
      serialise::serialiseStreamRW_Failed(stream, branch, static_cast<uint32_t>(sizeof(avatarVertexPathBranch_s)));
    }
    serialise::serialiseStreamSetIsSerialisingLoop(stream, 0);
  }
  if (path->perchList != nullptr) {
    serialise::serialiseStreamSetIsSerialisingLoop(stream, 1);
    ds::dsList_s* list = path->perchList;
    for (uint32_t i = 0; i < list->listSize; ++i) {
      avatarVertexPathPerch_s* perch = PerchAt(list, i);
      if (serialise::serialiseStreamRW_BeginStructureX(stream, perch, kNamePerch, kPerchNodeType, 1) != 0) {
        avatarVertexPathPerch_Serialise(stream, perch);
        serialise::serialiseStreamRW_EndStructureX2(stream);
      }
      list = path->perchList;
    }
    serialise::serialiseStreamSetIsSerialisingLoop(stream, 0);
  }
  return 1;
}
DETIP_NATIVE(sub_821EE508, avatarVertexPath_Serialise);

// avatarVertexPathProcessSceneExchangeAvatar(avatar, old, replacement): old taken off every branch of the avatar's path
// (replacement put on in its place, going the same way, when given) and off every perch it occupies.
void avatarVertexPathProcessSceneExchangeAvatar(avatarInst_s* avatar, avatarInst_s* old, avatarInst_s* replacement) {
  avatarVertexPath_s* path = &avatar->_vertexPath;
  if (path->branch == nullptr) {
    return;
  }
  for (int32_t i = 0; i < path->maxBranchId; ++i) {
    avatarVertexPathBranch_s* branch = &path->branch[i];
    if (branch->occupiedList == nullptr) {
      continue;
    }
    const int32_t direction = branch->currentDirection;
    if (avatarVertexPathBranchUnOccupy(branch, old) != 0 && replacement != nullptr) {
      avatarVertexPathBranchOccupy(branch, replacement, direction);
    }
  }
  ds::dsList_s* perches = path->perchList;
  if (perches == nullptr) {
    return;
  }
  uint8_t* end = perches->top;
  for (uint8_t* block = perches->base; block < end; block += sizeof(avatarVertexPathPerch_s)) {
    avatarVertexPathPerch_s* perch = reinterpret_cast<avatarVertexPathPerch_s*>(block);
    if (perch->occupiedBy == old) {
      perch->occupiedBy = replacement;
    }
  }
}
DETIP_NATIVE(sub_821EDCF0, avatarVertexPathProcessSceneExchangeAvatar);

// avatarVertexPath_meAddVertexPathBranch(path, index): runtime branch index made from the record's path of that index:
// its maya id, type, size and perch points copied, enabled, any direction; single occupant types take one occupant, the
// rest as many as the path has exit points.
void avatarVertexPath_meAddVertexPathBranch(avatarVertexPath_s* path, uint32_t index) {
  const db::dbVertexPathInfo_s& data = path->vertexPath->vertexPathList[index];
  avatarVertexPathBranch_s* branch = &path->branch[index];
  branch->mayaPathId = data.mayaPathId;
  branch->type = static_cast<int32_t>(data.pathType);
  branch->pathSize = data.pathSize;
  branch->maxFreeCount = 0;
  branch->freeCount = 0;
  branch->occupiedList = nullptr;
  branch->id = data.numPerchPoints;
  branch->isDisabled = 0;
  branch->allowNewOccupants = 1;
  branch->currentDirection = kVertexPathDirectionAny;
  if (SingleOccupant(static_cast<int32_t>(data.pathType))) {
    branch->maxFreeCount = 1;
    branch->freeCount = 1;
    branch->occupiedList = ds::dsListAllocX(static_cast<int32_t>(sizeof(Ptr<avatarInst_s>)), 1);
    return;
  }
  avatarVertexPathBranchIncreaseMaxOccupancy(branch, data.numExitPoints);
}
DETIP_NATIVE(sub_821EE048, avatarVertexPath_meAddVertexPathBranch);

// avatarVertexPathGetNodePosPtr(avatar, node): the node's state, rebuilt once a tick from the asset by the avatar's
// basis: its direction normalised and, in a scene, its position dropped onto the ground from 100 above. On a client,
// and for this box's avatars elsewhere, a bad index gives null.
avatarVertexPathNode_s* avatarVertexPathGetNodePosPtr(avatarInst_s* avatar, int32_t node) {
  app::appScene_s* scene = avatar->scene;
  // The original reads the tick even without a scene (from address 3128); natively that is 0.
  const uint32_t tick = scene != nullptr ? app::appSceneGetTick(scene) : 0u;
  bool check = true;
  if (live::liveSessionInstIsClient(0) == 0) {
    const obj::gameIdComplete_s& id = avatar->objectInstance._id.complete;
    const int32_t local = static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save));
    check = local != -1;
  }
  avatarVertexPath_s* path = &avatar->_vertexPath;
  if (check && (node < 0 || node >= path->vertexPath->vertexNodeListSize)) {
    return nullptr;
  }
  avatarVertexPathNode_s* state = &path->node[node];
  if (static_cast<int32_t>(avatar->_mtx.lastTickBuilt) <= state->tick) {
    return state;
  }
  const ml::mlMtx44& basis = avatar->_mtx.basis;
  const db::dbVertexPathNode_s& data = path->vertexPath->vertexNodeList[node];
  ml::mlVec pos = TransformPoint(data.pos, basis);
  state->direction = TransformVector(data.normal, basis);
  ml::mlVecMeNormalize(&state->direction);
  state->position = pos;
  if (scene != nullptr) {
    pos.y += kDropHeight;
    scene::sceneObjHitWorkspace_s* hits = scene::sceneObjHitLock(app::appSceneGetObjHits(scene));
    scene::sceneObjHitTestMovingPoint(hits, &pos, &state->position, kHitMaskGround, 0);
    scene::sceneObjHitUnlock(hits);
  }
  state->tick = static_cast<int32_t>(tick);
  return state;
}
DETIP_NATIVE(sub_821EDE28, avatarVertexPathGetNodePosPtr);

// avatarVertexPath_meAddPerches(avatar, path, locatorId, kind, value, findNode): a perch per locator unit of the id,
// each taking the value and, when asked, the exit point node of the record nearest it within 5 units (its index, and
// the node's size in place of the given value). Returns the perches added. Retail quirk: a node's size found for one
// perch stays the value of the next ones that find none.
uint32_t avatarVertexPath_meAddPerches(avatarInst_s* avatar, avatarVertexPath_s* path, uint32_t locatorId, uint32_t kind, uint32_t value, int32_t findNode) {
  Ptr<const db::dbLocatorUnit_s> iterator = nullptr;
  const db::dbVertexPath_s* data = path->vertexPath;
  uint32_t added = 0;
  while (true) {
    const db::dbLocator_s* locators = avatar->_model.locators;
    if (locators == nullptr || db::dbLocatorGetNextUnitWithId(locators, &iterator, static_cast<uint16_t>(locatorId)) == 0) {
      break;
    }
    ds::dsList_s* list = path->perchList;
    int32_t nearest = -1;
    if (list->top == list->max) {
      // The list grown in place as the original inlines it: by its growth step of blocks.
      const uint32_t used = static_cast<uint32_t>(list->top.get() - list->base.get());
      const uint32_t size = static_cast<uint32_t>(list->allocSize) * static_cast<uint32_t>(list->blockSize) + used;
      list = static_cast<ds::dsList_s*>(gl::glMemRealloc(list, size + static_cast<uint32_t>(ds::kListHeaderSize)));
      uint8_t* blocks = reinterpret_cast<uint8_t*>(list) + ds::kListHeaderSize;
      list->base = blocks;
      list->top = blocks + used;
      list->max = blocks + size;
      path->perchList = list;
    }
    avatarVertexPathPerch_s* perch = reinterpret_cast<avatarVertexPathPerch_s*>(list->top.get());
    float best = kPerchNodeRange;
    ++added;
    ++list->listSize;
    list->top = list->top.get() + list->blockSize;
    perch->kind = kind;
    const db::dbLocatorUnit_s* unit = iterator;
    perch->locator = unit;
    const ml::mlVec at = db::dbLocatorUnitGetBindPosition(unit);
    if (data != nullptr && findNode != 0) {
      const int32_t count = data->exitPointNodeIdxListSize;
      const int32_t* indices = data->exitPointNodeIdxList;
      const db::dbVertexPathNode_s* nodes = data->vertexNodeList;
      for (int32_t i = 0; i < count; ++i) {
        const int32_t index = indices[i];
        const db::dbVertexPathNode_s& node = nodes[index];
        const float distance = DistanceSq(at, node.pos);
        if (!(distance >= best)) {
          value = node.size;
          nearest = index;
          best = distance;
        }
      }
    }
    perch->node = nearest;
    perch->value = value;
    perch->isDisabled = 0;
    perch->occupiedBy = nullptr;
  }
  return added;
}
DETIP_NATIVE(sub_821EE148, avatarVertexPath_meAddPerches);

// avatarVertexPathConstruct(avatar): the path made from the model's vertex path: a node state per node (its tick at
// -1), the runtime branches, and the perches of the four perch locator kinds.
void avatarVertexPathConstruct(avatarInst_s* avatar) {
  avatarVertexPath_s* path = &avatar->_vertexPath;
  model::modelInst_s* model = avatar->_model.draw;
  if (model == nullptr) {
    return;
  }
  const db::dbVertexPath_s* data = gl::glModelGetDbVertexPath(model);
  path->vertexPath = data;
  uint32_t perches = avatarModelLocatorGetNumUnitsWithId(avatar, kPerchLocatorD);
  perches += avatarModelLocatorGetNumUnitsWithId(avatar, kPerchLocatorC);
  perches += avatarModelLocatorGetNumUnitsWithId(avatar, kPerchLocatorB);
  perches += avatarModelLocatorGetNumUnitsWithId(avatar, kPerchLocatorA);
  int32_t branches = 0;
  if (data != nullptr) {
    const int32_t nodes = data->vertexNodeListSize;
    path->node = static_cast<avatarVertexPathNode_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(nodes) * static_cast<uint32_t>(sizeof(avatarVertexPathNode_s))));
    for (int32_t i = 0; i < nodes; ++i) {
      path->node[i].tick = -1;
    }
    branches = path->vertexPath->vertexPathListSize;
  }
  path->maxBranchId = branches;
  if (branches > 0) {
    path->branch = static_cast<avatarVertexPathBranch_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(branches) * static_cast<uint32_t>(sizeof(avatarVertexPathBranch_s))));
  }
  if (path->vertexPath != nullptr) {
    for (int32_t i = 0; i < branches; ++i) {
      avatarVertexPath_meAddVertexPathBranch(path, static_cast<uint32_t>(i));
    }
  }
  if (perches == 0) {
    return;
  }
  path->perchList = ds::dsListAllocX(static_cast<int32_t>(sizeof(avatarVertexPathPerch_s)), static_cast<int32_t>(perches));
  // The original passes a seventh argument (1) the function never reads.
  avatarVertexPath_meAddPerches(avatar, path, kPerchLocatorA, 0, 0, 1);
  avatarVertexPath_meAddPerches(avatar, path, kPerchLocatorB, 0, 1, 1);
  avatarVertexPath_meAddPerches(avatar, path, kPerchLocatorC, 0, 2, 1);
  avatarVertexPath_meAddPerches(avatar, path, kPerchLocatorD, 1, 2, 0);
}
DETIP_NATIVE(sub_821EDB38, avatarVertexPathConstruct);

// The fields other modules read inline on the guest (no function of their own there).

const db::dbVertexPath_s* avatarInstGetVertexPathData(const avatarInst_s* avatar) {
  return avatar->_vertexPath.vertexPath;
}

avatarVertexPathBranch_s* avatarInstGetVertexPathBranch(avatarInst_s* avatar, uint32_t index) {
  return &avatar->_vertexPath.branch[index];
}

ds::dsList_s* avatarInstGetPerchList(const avatarInst_s* avatar) {
  return avatar->_vertexPath.perchList;
}

int32_t avatarVertexPathBranchGetType(const avatarVertexPathBranch_s* branch) {
  return branch->type;
}

int32_t avatarVertexPathBranchGetIsDisabled(const avatarVertexPathBranch_s* branch) {
  return branch->isDisabled;
}

int32_t avatarVertexPathBranchGetMaxFreeCount(const avatarVertexPathBranch_s* branch) {
  return branch->maxFreeCount;
}

int32_t avatarVertexPathBranchGetFreeCount(const avatarVertexPathBranch_s* branch) {
  return branch->freeCount;
}

ds::dsList_s* avatarVertexPathBranchGetOccupiedList(const avatarVertexPathBranch_s* branch) {
  return branch->occupiedList;
}

int32_t avatarVertexPathBranchGetCurrentDirection(const avatarVertexPathBranch_s* branch) {
  return branch->currentDirection;
}

const db::dbLocatorUnit_s* avatarVertexPathPerchGetLocator(const avatarVertexPathPerch_s* perch) {
  return perch->locator;
}

int32_t avatarVertexPathPerchGetNode(const avatarVertexPathPerch_s* perch) {
  return perch->node;
}

uint32_t avatarVertexPathPerchGetKind(const avatarVertexPathPerch_s* perch) {
  return perch->kind;
}

uint32_t avatarVertexPathPerchGetValue(const avatarVertexPathPerch_s* perch) {
  return perch->value;
}

int32_t avatarVertexPathPerchGetIsDisabled(const avatarVertexPathPerch_s* perch) {
  return perch->isDisabled;
}

avatarInst_s* avatarVertexPathPerchGetOccupiedBy(const avatarVertexPathPerch_s* perch) {
  return perch->occupiedBy;
}

const ml::mlVec* avatarVertexPathNodeGetPosition(const avatarVertexPathNode_s* node) {
  return &node->position;
}

}  // namespace detip::native::avatar
