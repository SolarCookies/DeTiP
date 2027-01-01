// imap_updatepolicy_scratchastar, native: the scratch A* update policy: a map rebuilt from scratch, its sources
// propagated over the A* graph with scratch memory the policy's functions set up and release.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "game/ds/ds_list2.h"
#include "game/ds/ds_pagelist.h"
#include "game/imap/imap.h"
#include "game/imap/imap_pending.h"
#include "game/imap/imap_support.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/obj/obj.h"
#include "core/native.h"
#include "core/native_alloc.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::imap {

namespace {

constexpr float kNoRange = 0.0f;          // 0x8215C724
constexpr float kClipInset = 0.1f;        // 0x8215C720
constexpr float kLowestY = -10000.0f;     // 0x821616F4
constexpr float kHighestY = 10000.0f;     // 0x82161140
constexpr uint32_t kGardenRegionKind = 3;
constexpr uint32_t kImapThreadId = 5;     // the imap thread's game thread slot

// A placed object's flags that make it a source: all three set.
constexpr uint32_t kObjectFlagsWanted = 0x40000 | 0x400000 | 0x200000;

// What meFindClose looks for around the subject (the guest's constant at 0x820DA71C): unowned avatars in the garden.
constexpr scene::scenePinataSearchFlags_s kFindCloseClasses = {scene::kSearchAttributeUnowned, scene::kSearchLocationGarden, 0u};

// Whether pos lies in the data's garden bounds in x and z and within +-10000 in y (a NaN passes).
bool InGardenBounds(const imapData_s* data, const mlVec& pos) {
  if (pos.x < data->gardenMinWp.x) {
    return false;
  }
  if (pos.y < kLowestY) {
    return false;
  }
  if (pos.z < data->gardenMinWp.z) {
    return false;
  }
  return !(pos.x > data->gardenMaxWp.x) && !(pos.y > kHighestY) && !(pos.z > data->gardenMaxWp.z);
}

// Whether a source added this update stands for the same instance and influence as the old source.
bool HasNewerSource(const imapData_s* data, const imapCellItem_Source_s* source) {
  const uint32_t* const begin = reinterpret_cast<const uint32_t*>(data->newSourceIndices.base.get());
  const uint32_t* const end = reinterpret_cast<const uint32_t*>(data->newSourceIndices.top.get());
  if (!(begin < end)) {
    return false;
  }
  const ds::dsList_s* sources = ItemList(data, kItemSource);
  const Ptr<void> instance = source->instanceId;
  const uint8_t flags = source->flags;
  for (const uint32_t* entry = begin; entry < end; ++entry) {
    const imapCellItem_Source_s* other = Block<imapCellItem_Source_s>(sources, *entry);
    if (instance == other->instanceId && ((other->flags ^ flags) & 0xFEu) == 0) {
      return true;
    }
  }
  return false;
}

// Whether the subject stands within the range of a corner of the cell from low to high: the low corner, (low x, low
// y, high z), the high corner and (high x, low y, low z), each against a fresh copy of the subject's position, as the
// original orders them.
bool CornerInRange(avatar::avatarInst_s* subject, const mlVec& low, const mlVec& high, float rangeSqr) {
  const auto distanceTo = [subject](float cx, float cy, float cz) {
    mlVec pos;
    avatar::avatarPosGet(subject, &pos);
    return DistanceSq(pos, {cx, cy, cz});
  };
  if (rangeSqr > distanceTo(low.x, low.y, low.z)) {
    return true;
  }
  if (rangeSqr > distanceTo(low.x, low.y, high.z)) {
    return true;
  }
  if (rangeSqr > distanceTo(high.x, high.y, high.z)) {
    return true;
  }
  return rangeSqr > distanceTo(high.x, low.y, low.z);
}

// The scratch A* policy's function table (0x83EDE2A8) and whether it is filled (the byte at 0x83EDE358).
ClassFuncTable<imapUpdatePolicyFunc_s>& ScratchAStarFuncs() {
  static ClassFuncTable<imapUpdatePolicyFunc_s> table{New<imapUpdatePolicyFunc_s>(), false};
  return table;
}

// The scratch A* policy's own functions in its table slots' types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  return imapUpdatePolicyScratchAStar_meInstConstruct(reinterpret_cast<imapUpdatePolicyScratchAStarInst_s*>(inst), reinterpret_cast<const imapUpdatePolicyScratchAStarParams_s*>(params));
}

void UpdateMapItems(imapUpdatePolicyInst_s* policy, const imapData_s* source, imapData_s* target, app::appScene_s* scene) {
  imapUpdatePolicyScratchAStar_meUpdateMapItems(reinterpret_cast<imapUpdatePolicyScratchAStarInst_s*>(policy), source, target, scene);
}

void UpdateMapInfluences(imapUpdatePolicyInst_s* policy, imapData_s* data) {
  imapUpdatePolicyScratchAStar_meUpdateMapInfluences(reinterpret_cast<const imapUpdatePolicyScratchAStarInst_s*>(policy), data);
}

imapUpdatePolicyInst_s* CopyConstruct(const imapUpdatePolicyInst_s* source) {
  return imapUpdatePolicyScratchAStar_meCopyConstruct(reinterpret_cast<const imapUpdatePolicyScratchAStarInst_s*>(source));
}

}  // namespace

// imapUpdatePolicyScratchAStar_meGetSize(sizeInfo): a scratch A* policy is 136 bytes, its parameters 216.
void imapUpdatePolicyScratchAStar_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(imapUpdatePolicyScratchAStarInst_s);
  sizeInfo->parameters = sizeof(imapUpdatePolicyScratchAStarParams_s);
}
DETIP_NATIVE(sub_824F8130, imapUpdatePolicyScratchAStar_meGetSize);

// imapUpdatePolicyScratchAStarClassFuncGet(): the scratch A* policy's function table, filled on the first call: the
// update policy's, with its own constructor, copy and updates and no destructor of its own.
obj::objFunc_s* imapUpdatePolicyScratchAStarClassFuncGet() {
  ClassFuncTable<imapUpdatePolicyFunc_s>& table = ScratchAStarFuncs();
  if (table.ready) {
    return &table.funcs->__objFunc;
  }
  imapUpdatePolicyFunc_s* const funcs = table.funcs;
  imapUpdatePolicyClassFuncInit(funcs);
  funcs->__objFunc.getSize = imapUpdatePolicyScratchAStar_meGetSize;
  funcs->__objFunc.constructor = Construct;
  funcs->__objFunc.destructor = obj::objNullDestructor;
  funcs->__objFunc.message = obj::objNullMessage;
  funcs->updateMapItems = UpdateMapItems;
  funcs->updateMapInfluences = UpdateMapInfluences;
  funcs->copyConstruct = CopyConstruct;
  table.ready = true;
  return &funcs->__objFunc;
}
DETIP_NATIVE(sub_824F8148, imapUpdatePolicyScratchAStarClassFuncGet);

// imapUpdatePolicyScratchAStarParamsInit(params): an update policy's parameters, named as the scratch A* policy, with
// no propagation functions.
void imapUpdatePolicyScratchAStarParamsInit(imapUpdatePolicyScratchAStarParams_s* params) {
  imapUpdatePolicyParamsInit(&params->__policyParameters);
  params->propagationInitFn = nullptr;
  params->propagationFn = nullptr;
  params->propagationReleaseFn = nullptr;
  obj::objParams_s* const objParams = &params->__policyParameters.__objParameters;
  objParams->size = sizeof(imapUpdatePolicyScratchAStarParams_s);
  SetParamsNames(objParams, kDefUpdatePolicyScratchAStar, kTagUpdatePolicyScratchAStar);
}
DETIP_NATIVE(sub_824F81E8, imapUpdatePolicyScratchAStarParamsInit);

// imapUpdatePolicyScratchAStar_meInstConstruct(inst, params): the three propagation functions of params.
int32_t imapUpdatePolicyScratchAStar_meInstConstruct(imapUpdatePolicyScratchAStarInst_s* inst, const imapUpdatePolicyScratchAStarParams_s* params) {
  inst->propagationInitFn = params->propagationInitFn;
  inst->propagationFn = params->propagationFn;
  inst->propagationReleaseFn = params->propagationReleaseFn;
  return 1;
}
DETIP_NATIVE(sub_824F8280, imapUpdatePolicyScratchAStar_meInstConstruct);

// imapUpdatePolicyScratchAStar_meCopyConstruct(source): a new scratch A* policy (with no propagation functions) with
// source's cutoff, subject and visibility test.
imapUpdatePolicyInst_s* imapUpdatePolicyScratchAStar_meCopyConstruct(const imapUpdatePolicyScratchAStarInst_s* source) {
  imapUpdatePolicyScratchAStarParams_s params;
  imapUpdatePolicyScratchAStarParamsInit(&params);
  imapUpdatePolicyInst_s* const inst = NewInstance<imapUpdatePolicyInst_s>(&params.__policyParameters.__objParameters);
  inst->propagationCutoffValue = source->__policyInst.propagationCutoffValue;
  inst->subject = source->__policyInst.subject;
  inst->visibilityFn = source->__policyInst.visibilityFn;
  return inst;
}
DETIP_NATIVE(sub_824F82A8, imapUpdatePolicyScratchAStar_meCopyConstruct);

// imapUpdatePolicyScratchAStar_meUpdateMapItems(policy, source, target, scene): target takes source's items, then,
// with a subject, the sources it can see now.
void imapUpdatePolicyScratchAStar_meUpdateMapItems(imapUpdatePolicyScratchAStarInst_s* policy, const imapData_s* source, imapData_s* target, app::appScene_s* scene) {
  imapDataCopyItems(source, target);
  if (policy->__policyInst.subject) {
    imapUpdatePolicyScratchAStar_meRefreshVisibleRange(policy, target, policy->__policyInst.subject);
  }
  if (policy->__policyInst.subject) {
    imapUpdatePolicyScratchAStar_meAddCellItemsFromEntitiesWithPartitions(policy, target, policy->__policyInst.subject, scene);
  }
}
DETIP_NATIVE(sub_824F82F8, imapUpdatePolicyScratchAStar_meUpdateMapItems);

// imapUpdatePolicyScratchAStar_meUpdateMapInfluences(policy, data): the influences cleared, then every source of every
// cell propagated, column by column, with the policy's scratch memory. An old source that a source added this update
// replaces (same instance, same influence) is removed instead; its next link is still read after it is destroyed, as
// the original does (its block stays in the item list). Afterwards the new sources lose their isNew flag and the list
// of them is emptied. Stops early (releasing the scratch memory, leaving the new sources flagged) when the policy is
// being let go of or, on the imap thread, when the thread is told to stop.
void imapUpdatePolicyScratchAStar_meUpdateMapInfluences(const imapUpdatePolicyScratchAStarInst_s* policy, imapData_s* data) {
  void* scratch = nullptr;
  imapCoord_s coord;
  const bool onImapThread = ml::mlThreadId() == kImapThreadId;
  policy->propagationInitFn(data, &scratch);
  imapDataClearInfluenceValues(data, kNoRange);
  coord.x = 0;
  const uint32_t width = data->width;
  const uint32_t depth = data->depth;
  for (; coord.x < width; ++coord.x) {
    for (coord.z = 0; coord.z < depth; ++coord.z) {
      if (SharedLoad(policy->__policyInst.processingState) == kPolicyBusy) {
        policy->propagationReleaseFn(&scratch);
        return;
      }
      if (onImapThread) {
        imapThreadCheckPostbox(nullptr);
        if (imapThreadGetStopStatus() != 0) {
          policy->propagationReleaseFn(&scratch);
          return;
        }
      }
      for (imapCellItem_s* item = FirstSource(data, coord.z * data->depth + coord.x); item != nullptr; item = NextItem(data, item)) {
        const imapCellItem_Source_s* source = AsSource(item);
        if ((source->flags & kSourceIsNew) == 0 && HasNewerSource(data, source)) {
          const uint32_t cell = data->depth * coord.z + coord.x;
          meRemoveItemLinks(data, item, cell);
          imapCellItemSourceDestroy(data, item);
          continue;
        }
        policy->propagationFn(data, &scratch, source, &coord, policy->__policyInst.propagationCutoffValue);
      }
    }
  }
  policy->propagationReleaseFn(&scratch);
  const uint32_t* const end = reinterpret_cast<const uint32_t*>(data->newSourceIndices.top.get());
  for (const uint32_t* entry = reinterpret_cast<const uint32_t*>(data->newSourceIndices.base.get()); entry < end; ++entry) {
    imapCellItem_Source_s* const source = Block<imapCellItem_Source_s>(ItemList(data, kItemSource), *entry);
    source->flags = static_cast<uint8_t>(source->flags & ~kSourceIsNew);
  }
  data->newSourceIndices.listSize = 0;
  data->newSourceIndices.top = data->newSourceIndices.base;
}
DETIP_NATIVE(sub_824F8358, imapUpdatePolicyScratchAStar_meUpdateMapInfluences);

// imapUpdatePolicyScratchAStar_meRemoveVisibleSourcesInCell(policy, data, avatar, cellIndex, rangeSqr): every source
// of the cell closer to avatar than the square root of rangeSqr (a NaN distance keeps it) is unlinked and destroyed.
void imapUpdatePolicyScratchAStar_meRemoveVisibleSourcesInCell(const imapUpdatePolicyInst_s* policy, imapData_s* data, avatar::avatarInst_s* avatar, uint32_t cellIndex, float rangeSqr) {
  imapCellItem_s* item = FirstSource(data, cellIndex);
  while (item != nullptr) {
    imapCellItem_s* const next = NextItem(data, item);
    mlVec pos;
    avatar::avatarPosGet(avatar, &pos);
    if (rangeSqr > DistanceSq(pos, item->wp)) {
      meRemoveItemLinks(data, item, cellIndex);
      imapCellItemSourceDestroy(data, item);
    }
    item = next;
  }
}
DETIP_NATIVE(sub_824F88B0, imapUpdatePolicyScratchAStar_meRemoveVisibleSourcesInCell);

// meGenerateInfluenceSourcesFromVisibleAvatar(data, actor, cellFormat, itemAvatar, numInfluences, sceneListMask,
// representedInstance): for each influence of the cell format that takes sources from one of the masked scene lists,
// itemAvatar becomes a source in its cell when actor perceives it and the influence evaluates it.
void meGenerateInfluenceSourcesFromVisibleAvatar(imapData_s* data, avatar::avatarInst_s* actor, const imapCellFormatInst_s* cellFormat, avatar::avatarInst_s* itemAvatar, uint32_t numInfluences, uint32_t sceneListMask, void* representedInstance) {
  float value;
  imapCoord_s coord;
  mlVec pos;
  for (uint32_t index = 0; index < numInfluences; ++index) {
    const imapInfluenceCommon_s* influence = InfluenceAt(cellFormat, index);
    if ((influence->candidateSourceSceneList & sceneListMask) == 0) {
      continue;
    }
    if (influence->perceptionFn(actor, itemAvatar) == 0) {
      continue;
    }
    if (influence->evaluateFn(actor, itemAvatar, &value) == 0) {
      continue;
    }
    avatar::avatarPosGet(itemAvatar, &pos);
    if (imapDataCellGetIMapCoordsFromWp(data, &pos, &coord) == 0) {
      continue;
    }
    const uint32_t cell = data->depth * coord.z + coord.x;
    imapDataCellAddInfluenceSource(data, index, cell, value, &pos, representedInstance);
  }
}
DETIP_NATIVE(sub_824F8DC0, meGenerateInfluenceSourcesFromVisibleAvatar);

// meIsVisible(avatar, pos, rangeSqr): 1 when avatar stands closer to pos than the square root of rangeSqr, else 0 (a
// NaN distance gives 0).
int32_t meIsVisible(avatar::avatarInst_s* avatar, const mlVec* pos, float rangeSqr) {
  mlVec avatarPos;
  avatar::avatarPosGet(avatar, &avatarPos);
  return rangeSqr > DistanceSq(avatarPos, *pos) ? 1 : 0;
}
DETIP_NATIVE(sub_824F8EE0, meIsVisible);

// imapUpdatePolicyScratchAStar_meRefreshVisibleRange(policy, data, subject): the cells of the map within the
// subject's perception range of it (the square around its position, clipped to its garden) that have a corner within
// the range lose their sources in range and are made as fresh as the scene's time, widening the map's freshness range.
//
// Retail quirk: the original takes the square's high corner's cell into the words of its low corner, so with the high
// corner outside the map the last column and row are the bits of the low corner's x and y; the low corner's cell
// outside the map is whatever the original's frame held before, (0, 0) here.
void imapUpdatePolicyScratchAStar_meRefreshVisibleRange(const imapUpdatePolicyScratchAStarInst_s* policy, imapData_s* data, avatar::avatarInst_s* subject) {
  app::appScene_s* const scene = avatar::avatarGetScene(subject);
  const float range = avatar::avatarGetPerceptionRange(subject);
  const float rangeSqr = range * range;
  mlVec low;
  avatar::avatarPosGet(subject, &low);

  // The square of the range around the subject, its corners clipped to the garden and taken to cells.
  const float x = low.x;
  const float z = low.z;
  low.x = x - range;
  low.z = z - range;
  mlVec high{x + range, low.y, z + range};
  const pinatajuice::pinatajuiceInst_s* const juice = JuiceOf(subject);
  garden::gardenMain_s* const garden = juice != nullptr ? juice->garden.get() : nullptr;
  // Retail quirk: a subject without juice clips against regions read from guest address 0; natively it is not clipped.
  if (garden != nullptr) {
    garden::gardenRegionClipOffset(garden, kGardenRegionKind, &low, kClipInset);
    garden::gardenRegionClipOffset(garden, kGardenRegionKind, &high, kClipInset);
  }
  imapCoord_s lowCell = {0, 0};
  imapCoord_s highCell = {std::bit_cast<uint32_t>(low.x), std::bit_cast<uint32_t>(low.y)};
  imapDataCellGetIMapCoordsFromWp(data, &low, &lowCell);
  imapDataCellGetIMapCoordsFromWp(data, &high, &highCell);
  imapCoord_s coord;
  uint32_t row = lowCell.z;
  coord.z = row;
  const uint32_t lastRow = highCell.z;
  if (row > lastRow) {
    return;
  }
  const uint32_t firstColumn = lowCell.x;
  const uint32_t lastColumn = highCell.x;
  do {
    uint32_t column = firstColumn;
    coord.x = column;
    while (!(column > lastColumn)) {
      const uint32_t cell = static_cast<uint32_t>(static_cast<int32_t>(data->depth) * static_cast<int32_t>(row)) + column;
      mlVec cellLow;
      mlVec cellHigh;
      imapDataCellGetMinMaxWp(data, &cellLow, &cellHigh, &coord);
      if (CornerInRange(subject, cellLow, cellHigh, rangeSqr)) {
        imapUpdatePolicyScratchAStar_meRemoveVisibleSourcesInCell(&policy->__policyInst, data, subject, cell, rangeSqr);
        const float now = app::appSceneGetLightSecs(scene);
        ItemIndex(data, cell)->freshness = now;
        data->leastFresh = std::min(data->leastFresh, now);
        data->mostFresh = std::max(data->mostFresh, now);
      }
      ++column;
      coord.x = column;
    }
    ++row;
    coord.z = row;
  } while (!(row > lastRow));
}
DETIP_NATIVE(sub_824F8608, imapUpdatePolicyScratchAStar_meRefreshVisibleRange);

// imapUpdatePolicyScratchAStar_meAddCellItemsFromEntitiesWithPartitions(policy, data, subject, scene): the sources of
// the cell format's influences: every suitable placed object of the active scene inside the garden's bounds that the
// subject sees within its perception range, for the influences that take objects; and every avatar the subject
// perceives within its range (meFindClose into a list) inside the bounds, for the influences that take visible
// avatars. Retail quirk: with no active scene the placed objects are read from guest address 0 + 18944.
void imapUpdatePolicyScratchAStar_meAddCellItemsFromEntitiesWithPartitions(const imapUpdatePolicyScratchAStarInst_s* policy, imapData_s* data, avatar::avatarInst_s* subject, app::appScene_s* scene) {
  const imapCellFormatInst_s* cellFormat = data->cellFormat;
  const float range = avatar::avatarGetPerceptionRange(subject);
  const float rangeSqr = range * range;
  const uint32_t count = cellFormat->influenceList->listSize;
  if (count == 0) {
    return;
  }
  bool fromObjects = false;
  bool fromVisible = false;
  for (uint32_t index = 0; index < count; ++index) {
    const uint32_t lists = InfluenceAt(cellFormat, index)->candidateSourceSceneList;
    if ((lists & kSourcesFromObjects) != 0) {
      fromObjects = true;
    }
    if ((lists & kSourcesFromVisibleAvatars) != 0) {
      fromVisible = true;
    }
  }
  mlVec pos;

  if (fromObjects) {
    ds::dsPageList_s* const objects = app::appSceneGetPlacedObjects(app::appSceneGetActiveScene());
    ds::dsMemoryContainerUnit_s* const unit = &objects->memoryContainer.firstUnit;
    uint8_t* const first = unit->base;
    if (first != nullptr && first < unit->top) {
      ds::dsPageListIter_s iter;
      iter.unit = unit;
      iter.data = first - objects->blockSize;
      for (uint8_t* block = ds::dsPageListGetFirst(objects, &iter); block != nullptr; block = ds::dsPageListGetFirst(objects, &iter)) {
        scene::scenePinataFoodSource_s* const object = reinterpret_cast<scene::scenePinataFoodSource_s*>(block);
        if ((object->flags & kObjectFlagsWanted) != kObjectFlagsWanted || object->claimedBy != nullptr) {
          continue;
        }
        avatar::avatarInst_s* const itemAvatar = object->avatar;
        const pinatajuice::pinatajuiceInst_s* const juice = JuiceOf(itemAvatar);
        if (juice == nullptr || juice->owner != 0) {
          continue;
        }
        avatar::avatarPosGet(itemAvatar, &pos);
        if (!InGardenBounds(data, pos)) {
          continue;
        }
        if (meIsVisible(subject, &pos, rangeSqr) == 0) {
          continue;
        }
        meGenerateInfluenceSourcesFromVisibleAvatar(data, subject, cellFormat, itemAvatar, count, kSourcesFromObjects, object);
      }
    }
  }
  if (!fromVisible) {
    return;
  }

  // The avatars found, a list of their addresses. The search's filter the original builds always comes out as no
  // filter: no matcher, no match data and no candidate test.
  ds::dsList2_s found;
  const float searchRange = avatar::avatarGetPerceptionRange(subject);
  ds::dsList2ConstructX(&found, sizeof(Ptr<avatar::avatarInst_s>), 0, 0);
  scene::meFindClose(scene, subject, nullptr, 0, nullptr, nullptr, &kFindCloseClasses, 0, searchRange, nullptr, 1, nullptr, nullptr, &found);
  const Ptr<avatar::avatarInst_s>* const end = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(found.top.get());
  for (const Ptr<avatar::avatarInst_s>* at = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(found.base.get()); at < end; ++at) {
    avatar::avatarPosGet(*at, &pos);
    if (!InGardenBounds(data, pos)) {
      continue;
    }
    avatar::avatarInst_s* const itemAvatar = *at;
    meGenerateInfluenceSourcesFromVisibleAvatar(data, subject, cellFormat, itemAvatar, count, kSourcesFromVisibleAvatars, itemAvatar);
  }
  // dsList2Destruct inlined (the list is a local, so its fields are left as they were).
  ds::dsList2Destruct(&found);
}
DETIP_NATIVE(sub_824F89D0, imapUpdatePolicyScratchAStar_meAddCellItemsFromEntitiesWithPartitions);

}  // namespace detip::native::imap
