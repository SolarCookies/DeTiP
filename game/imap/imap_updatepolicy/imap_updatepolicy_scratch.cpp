// imap_updatepolicy_scratch, native: the scratch update policy: a map rebuilt from scratch, every source propagated by
// a function of the policy's own.

#include <algorithm>
#include <cstdint>

#include "game/astar/astar.h"
#include "game/ds/ds_dynamiclist.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_pagelist.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/imap/imap.h"
#include "game/imap/imap_pending.h"
#include "game/imap/imap_support.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/obj/obj.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::imap {

namespace {

constexpr float kNoRange = 0.0f;  // 0x8215C724: the range the visibility tests get

constexpr uint32_t kGardenRegionId = 3;  // the garden region a cell's centre or a source must be in
constexpr uint32_t kImapThreadId = 5;    // the imap thread's game thread slot

// A placed object's flags that make it a source: all three set.
constexpr uint32_t kObjectFlagsWanted = 0x40000 | 0x400000 | 0x200000;

// What meFindClose looks for around the subject (the guest's constant at 0x820E3BF4): unowned avatars in the garden.
constexpr scene::scenePinataSearchFlags_s kFindCloseClasses = {scene::kSearchAttributeUnowned, scene::kSearchLocationGarden, 0u};

// Whether the subject's map takes its passability from the scene's own map (the policy asks for it and the scene's
// map holds it).
bool UsesSceneImap(const imapUpdatePolicyScratchInst_s* policy, const app::appScene_s* scene) {
  return policy->useSceneIMapForPassability != 0 && scene::scenePinataIMapHasPassability(app::appSceneGetPinataIMap(scene)) != 0;
}

// The centre of a cell along one axis: its index times the side length plus half of it, from the map's minimum.
float CellCentre(float minimum, uint32_t index, float side) {
  return minimum + static_cast<float>(index) * side + side * 0.5f;
}

// An inhibitor of strength 1 - passability at the cell's centre, put first in the cell's inhibitor list
// (imapDataCellItemCreate and imapCellItemIndexAddItem inlined).
void AddInhibitor(imapData_s* data, uint32_t cell, const mlVec& centre, float passability, uint32_t sides) {
  imapCellItem_Inhibitor_s* const inhibitor = static_cast<imapCellItem_Inhibitor_s*>(ds::dsDynamicListInsert(data->itemData[kItemInhibitor]));
  inhibitor->__item.type = kItemInhibitor;
  inhibitor->__item.wp = centre;
  inhibitor->sides = sides;
  inhibitor->__item.prevItem = -1;
  inhibitor->__item.nextItem = -1;
  inhibitor->strength = 1.0f - passability;
  imapCellItemIndexAddItem(data, ItemIndex(data, cell), &inhibitor->__item);
}

// Whether the subject can see any corner of the cell at coord (its bounds from imapDataCellGetMinMaxWp): the low
// corner, (low x, low y, high z), the high corner and (high x, low y, low z), as the original orders them.
bool SeesACorner(const imapUpdatePolicyScratchInst_s* policy, const imapData_s* data, avatar::avatarInst_s* subject, const imapCoord_s* coord, float range) {
  mlVec bounds[2];
  imapDataCellGetMinMaxWp(data, &bounds[0], &bounds[1], coord);
  const mlVec& low = bounds[0];
  const mlVec& high = bounds[1];
  const mlVec lowHighZ = {low.x, low.y, high.z};
  const mlVec highLowZ = {high.x, low.y, low.z};
  for (const mlVec* corner : {&low, &lowHighZ, &high, &highLowZ}) {
    if (policy->__policyInst.visibilityFn(subject, corner, range) != 0) {
      return true;
    }
  }
  return false;
}

// Every inhibitor of the cell unlinked and destroyed.
void RemoveInhibitors(imapData_s* data, uint32_t cell) {
  imapCellItem_s* item = FirstItem(data, kItemInhibitor, cell);
  while (item != nullptr) {
    imapCellItem_s* const next = NextItem(data, item);
    meRemoveItemLinks(data, item, cell);
    imapCellItemSourceDestroy(data, item);
    item = next;
  }
}

// The sources from the active scene's placed objects (a dsPageList_s walked from its first unit): each object with the
// source flags and no eater (the food sources, scenePinataFoodSource_s), whose avatar's juice has no owner, is offered to
// every influence that takes objects. Retail quirk: with no active scene the list is read from guest address 0 + 18944.
void AddSourcesFromObjects(const imapUpdatePolicyScratchInst_s* policy, imapData_s* data, avatar::avatarInst_s* subject, const imapCellFormatInst_s* cellFormat, uint32_t count) {
  ds::dsPageList_s* const objects = app::appSceneGetPlacedObjects(app::appSceneGetActiveScene());
  ds::dsMemoryContainerUnit_s* const unit = &objects->memoryContainer.firstUnit;
  uint8_t* const first = unit->base;
  if (first == nullptr || !(first < unit->top)) {
    return;
  }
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
    for (uint32_t index = 0; index < count; ++index) {
      if ((InfluenceAt(cellFormat, index)->candidateSourceSceneList & kSourcesFromObjects) != 0) {
        meGenerateSourceFromListItem(&policy->__policyInst, data, subject, cellFormat, itemAvatar, index, object);
      }
    }
  }
}

// The scratch policy's function table (0x83EDE360) and whether it is filled (the byte at 0x83EDE410).
ClassFuncTable<imapUpdatePolicyFunc_s>& ScratchFuncs() {
  static ClassFuncTable<imapUpdatePolicyFunc_s> table{New<imapUpdatePolicyFunc_s>(), false};
  return table;
}

// The scratch policy's own functions in its table slots' types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  return imapUpdatePolicyScratch_meInstConstruct(reinterpret_cast<imapUpdatePolicyScratchInst_s*>(inst), reinterpret_cast<const imapUpdatePolicyScratchParams_s*>(params));
}

void UpdateMapItems(imapUpdatePolicyInst_s* policy, const imapData_s* source, imapData_s* target, app::appScene_s* scene) {
  imapUpdatePolicyScratch_meUpdateMapItems(reinterpret_cast<imapUpdatePolicyScratchInst_s*>(policy), source, target, scene);
}

void UpdateMapInfluences(imapUpdatePolicyInst_s* policy, imapData_s* data) {
  imapUpdatePolicyScratch_meUpdateMapInfluences(reinterpret_cast<const imapUpdatePolicyScratchInst_s*>(policy), data);
}

imapUpdatePolicyInst_s* CopyConstruct(const imapUpdatePolicyInst_s* source) {
  return imapUpdatePolicyScratch_meCopyConstruct(reinterpret_cast<const imapUpdatePolicyScratchInst_s*>(source));
}

}  // namespace

// imapUpdatePolicyScratch_meGetSize(sizeInfo): a scratch policy is 128 bytes, its parameters 208.
void imapUpdatePolicyScratch_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(imapUpdatePolicyScratchInst_s);
  sizeInfo->parameters = sizeof(imapUpdatePolicyScratchParams_s);
}
DETIP_NATIVE(sub_824F6FE8, imapUpdatePolicyScratch_meGetSize);

// imapUpdatePolicyScratchClassFuncGet(): the scratch policy's function table, filled on the first call: the update
// policy's, with its own constructor, copy and updates and no destructor of its own.
obj::objFunc_s* imapUpdatePolicyScratchClassFuncGet() {
  ClassFuncTable<imapUpdatePolicyFunc_s>& table = ScratchFuncs();
  if (table.ready) {
    return &table.funcs->__objFunc;
  }
  imapUpdatePolicyFunc_s* const funcs = table.funcs;
  imapUpdatePolicyClassFuncInit(funcs);
  funcs->__objFunc.getSize = imapUpdatePolicyScratch_meGetSize;
  funcs->__objFunc.constructor = Construct;
  funcs->__objFunc.destructor = obj::objNullDestructor;
  funcs->__objFunc.message = obj::objNullMessage;
  funcs->updateMapItems = UpdateMapItems;
  funcs->updateMapInfluences = UpdateMapInfluences;
  funcs->copyConstruct = CopyConstruct;
  table.ready = true;
  return &funcs->__objFunc;
}
DETIP_NATIVE(sub_824F7000, imapUpdatePolicyScratchClassFuncGet);

// imapUpdatePolicyScratch_meInstConstruct(inst, params): the propagation function and passability flag of params.
int32_t imapUpdatePolicyScratch_meInstConstruct(imapUpdatePolicyScratchInst_s* inst, const imapUpdatePolicyScratchParams_s* params) {
  inst->propagationFn = params->propagationFn;
  inst->useSceneIMapForPassability = params->useSceneIMapForPassability;
  return 1;
}
DETIP_NATIVE(sub_824F70A0, imapUpdatePolicyScratch_meInstConstruct);

// imapUpdatePolicyScratch_meCopyConstruct(source): a new scratch policy (its parameters built in place: an update
// policy's, with no propagation function, named as the scratch policy) with source's cutoff, subject and visibility
// test.
imapUpdatePolicyInst_s* imapUpdatePolicyScratch_meCopyConstruct(const imapUpdatePolicyScratchInst_s* source) {
  imapUpdatePolicyScratchParams_s params;
  imapUpdatePolicyParamsInit(&params.__policyParameters);
  params.propagationFn = nullptr;
  params.useSceneIMapForPassability = 0;
  obj::objParams_s* const objParams = &params.__policyParameters.__objParameters;
  objParams->size = sizeof(imapUpdatePolicyScratchParams_s);
  SetParamsNames(objParams, kDefUpdatePolicyScratch, kTagUpdatePolicyScratch);
  imapUpdatePolicyInst_s* const inst = NewInstance<imapUpdatePolicyInst_s>(objParams);
  inst->propagationCutoffValue = source->__policyInst.propagationCutoffValue;
  inst->subject = source->__policyInst.subject;
  inst->visibilityFn = source->__policyInst.visibilityFn;
  return inst;
}
DETIP_NATIVE(sub_824F70C0, imapUpdatePolicyScratch_meCopyConstruct);

// imapUpdatePolicyScratch_meUpdateMapItems(policy, source, target, scene): target takes source's items, then, with a
// subject, the sources it can see now.
void imapUpdatePolicyScratch_meUpdateMapItems(imapUpdatePolicyScratchInst_s* policy, const imapData_s* source, imapData_s* target, app::appScene_s* scene) {
  imapDataCopyItems(source, target);
  if (policy->__policyInst.subject) {
    imapUpdatePolicyScratch_meRefreshVisibleRange(policy, target, policy->__policyInst.subject);
  }
  if (policy->__policyInst.subject) {
    imapUpdatePolicyScratch_meAddCellItemsFromEntitiesWithPartitions(policy, target, policy->__policyInst.subject, scene);
  }
}
DETIP_NATIVE(sub_824F7178, imapUpdatePolicyScratch_meUpdateMapItems);

// imapUpdatePolicyScratch_meUpdateMapInfluences(policy, data): the influences cleared, then every source of every cell
// propagated, column by column. Stops when the policy is being let go of; on the imap thread it also reads its post
// between cells and stops when the thread is told to.
void imapUpdatePolicyScratch_meUpdateMapInfluences(const imapUpdatePolicyScratchInst_s* policy, imapData_s* data) {
  imapCoord_s coord;
  const bool onImapThread = ml::mlThreadId() == kImapThreadId;
  imapDataClearInfluenceValues(data, kNoRange);
  coord.x = 0;
  const uint32_t width = data->width;
  const uint32_t depth = data->depth;
  for (; coord.x < width; ++coord.x) {
    for (coord.z = 0; coord.z < depth; ++coord.z) {
      if (SharedLoad(policy->__policyInst.processingState) == kPolicyBusy) {
        return;
      }
      if (onImapThread) {
        imapThreadCheckPostbox(nullptr);
        if (imapThreadGetStopStatus() != 0) {
          return;
        }
      }
      const uint32_t cell = coord.z * data->depth + coord.x;
      for (imapCellItem_s* item = FirstSource(data, cell); item != nullptr; item = NextItem(data, item)) {
        policy->propagationFn(data, AsSource(item), &coord, policy->__policyInst.propagationCutoffValue);
      }
    }
  }
}
DETIP_NATIVE(sub_824F71D8, imapUpdatePolicyScratch_meUpdateMapInfluences);

// imapUpdatePolicyScratch_meRemoveVisibleSourcesInCell(policy, data, avatar, cellIndex): every source of the cell
// whose position avatar can see is unlinked and destroyed.
void imapUpdatePolicyScratch_meRemoveVisibleSourcesInCell(const imapUpdatePolicyInst_s* policy, imapData_s* data, avatar::avatarInst_s* avatar, uint32_t cellIndex) {
  imapCellItem_s* item = FirstSource(data, cellIndex);
  if (item == nullptr) {
    return;
  }
  do {
    imapCellItem_s* const next = NextItem(data, item);
    const mlVec pos = item->wp;
    if (policy->visibilityFn(avatar, &pos, kNoRange) != 0) {
      meRemoveItemLinks(data, item, cellIndex);
      imapCellItemSourceDestroy(data, item);
    }
    item = next;
  } while (item != nullptr);
}
DETIP_NATIVE(sub_824F7798, imapUpdatePolicyScratch_meRemoveVisibleSourcesInCell);

// meGenerateSourcesFromVisibleAvatar(data, actor, cellFormat, itemAvatar, numInfluences): for each influence of the
// cell format that takes sources from the avatars the actor sees, itemAvatar becomes a source in its cell when actor
// perceives it and the influence evaluates it.
void meGenerateSourcesFromVisibleAvatar(imapData_s* data, avatar::avatarInst_s* actor, const imapCellFormatInst_s* cellFormat, avatar::avatarInst_s* itemAvatar, uint32_t numInfluences) {
  float value;
  imapCoord_s coord;
  mlVec pos;
  for (uint32_t index = 0; index < numInfluences; ++index) {
    const imapInfluenceCommon_s* influence = InfluenceAt(cellFormat, index);
    if ((influence->candidateSourceSceneList & kSourcesFromVisibleAvatars) == 0) {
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
    imapDataCellAddInfluenceSource(data, index, cell, value, &pos, itemAvatar);
  }
}
DETIP_NATIVE(sub_824F7ED8, meGenerateSourcesFromVisibleAvatar);

// meGenerateSourceFromListItem(policy, data, subject, cellFormat, itemAvatar, influenceIndex, representedInstance):
// itemAvatar becomes a source of the influence in its cell when it stands in the garden region of the garden the
// subject's juice names and the subject sees, perceives and evaluates it. Retail quirk: a subject without juice reads
// its garden's regions from guest address 0; natively it gives no source.
void meGenerateSourceFromListItem(const imapUpdatePolicyInst_s* policy, imapData_s* data, avatar::avatarInst_s* subject, const imapCellFormatInst_s* cellFormat, avatar::avatarInst_s* itemAvatar, uint32_t influenceIndex, void* representedInstance) {
  float value;
  imapCoord_s coord;
  mlVec itemPos;
  mlVec sourcePos;
  const imapInfluenceCommon_s* influence = InfluenceAt(cellFormat, influenceIndex);
  const imapInfluencePerceptionFunc perceptionFn = influence->perceptionFn;
  const imapInfluenceEvaluateFunc evaluateFn = influence->evaluateFn;
  avatar::avatarPosGet(itemAvatar, &itemPos);
  const pinatajuice::pinatajuiceInst_s* const juice = JuiceOf(subject);
  const garden::gardenMain_s* garden = juice != nullptr ? juice->garden.get() : nullptr;
  if (garden == nullptr || garden::gardenRegionContainsPosition(GardenRegions(garden), &itemPos, kGardenRegionId) == 0) {
    return;
  }
  if (policy->visibilityFn(subject, &itemPos, kNoRange) == 0) {
    return;
  }
  if (perceptionFn(subject, itemAvatar) == 0) {
    return;
  }
  if (evaluateFn(subject, itemAvatar, &value) == 0) {
    return;
  }
  avatar::avatarPosGet(itemAvatar, &sourcePos);
  if (imapDataCellGetIMapCoordsFromWp(data, &sourcePos, &coord) == 0) {
    return;
  }
  const uint32_t cell = data->depth * coord.z + coord.x;
  imapDataCellAddInfluenceSource(data, influenceIndex, cell, value, &sourcePos, representedInstance);
}
DETIP_NATIVE(sub_824F7FF0, meGenerateSourceFromListItem);

// imapUpdatePolicyScratch_meRefreshVisibleRange(policy, data, subject): every cell of the map whose centre is in the
// subject's garden and in its sight (within the cell format's diagonal) and which the subject can see a corner of
// loses its visible sources and its inhibitors, is made as fresh as the scene's time (widening the map's freshness
// range) and gets its inhibitors again from the cell's passability. Without the scene's passability map the subject's
// avatar is lifted off the A* graph meanwhile and an A* search of the scene's graph made for it.
//
// The inhibitors are given the cell's coordinate, and the loop goes on from it as they leave it.
void imapUpdatePolicyScratch_meRefreshVisibleRange(const imapUpdatePolicyScratchInst_s* policy, imapData_s* data, avatar::avatarInst_s* subject) {
  imapCoord_s coord;
  app::appScene_s* const scene = avatar::avatarGetScene(subject);
  astar::aStarInst_s* aStarInst = nullptr;
  if (!UsesSceneImap(policy, scene)) {
    pinataobj::pinataobjAffectAStar(subject, 0);
    astar::aStarData_s* const aStar = app::appSceneGetAStarData(scene);
    const int32_t nodes = aStar != nullptr ? aStar->numberOfNodes : 0;
    astar::aStarNodeInst_s* const nodeInstances = app::appSceneGetAStarNodeInstances(scene);
    astar::aStarInst_s* const inst = static_cast<astar::aStarInst_s*>(gl::glMemAllocCleared(sizeof(astar::aStarInst_s)));
    if (inst != nullptr) {
      astar::aStarInstInitialiseForData(inst, nodeInstances, aStar, nodes);
      aStarInst = inst;
    }
  }

  const uint32_t width = data->width;
  const uint32_t depth = data->depth;
  uint32_t x = 0;
  coord.x = x;
  while (x < width) {
    uint32_t z = 0;
    coord.z = z;
    while (z < depth) {
      const uint32_t cell = static_cast<uint32_t>(static_cast<int32_t>(data->depth) * static_cast<int32_t>(z)) + x;
      const float side = data->cellFormat->sideLength;
      const float zf = static_cast<float>(z);
      const float xf = static_cast<float>(x);
      mlVec centre{xf * side + side * 0.5f + data->minWp.x, data->minWp.y, data->minWp.z + zf * side + side * 0.5f};
      garden::gardenMain_s* const garden = pinataobj::pinataobjGetGarden(subject);
      const bool inGarden = garden::gardenRegionContainsPosition(GardenRegions(garden), &centre, kGardenRegionId) != 0;
      bool visible = false;
      if (inGarden) {
        const imapCellFormatInst_s* format = data->cellFormat;
        const float formatSide = format->sideLength;
        mlVec sight;
        sight.x = data->minWp.x + xf * formatSide + formatSide * 0.5f;
        sight.y = data->minWp.y;
        sight.z = data->minWp.z + zf * formatSide + formatSide * 0.5f;
        const float reach = -format->diagonalRadiusSqr;
        visible = policy->__policyInst.visibilityFn(subject, &sight, reach) != 0 && SeesACorner(policy, data, subject, &coord, kNoRange);
      }
      if (visible) {
        imapUpdatePolicyScratch_meRemoveVisibleSourcesInCell(&policy->__policyInst, data, subject, cell);
        RemoveInhibitors(data, cell);
        const float now = app::appSceneGetLightSecs(scene);
        ItemIndex(data, cell)->freshness = now;
        data->leastFresh = std::min(data->leastFresh, now);
        data->mostFresh = std::max(data->mostFresh, now);
        meGenerateInhibitorsFromCellPassability(policy, scene, data, &coord, aStarInst);
        z = coord.z;
        x = coord.x;
      }
      ++z;
      coord.z = z;
    }
    ++x;
    coord.x = x;
  }

  if (!UsesSceneImap(policy, scene)) {
    // Retail quirk: when the A* search could not be made the original reads and frees through guest address 0; here
    // that is a null dereference.
    if (aStarInst->path) {
      gl::glMemFree(aStarInst->path);
      aStarInst->path = nullptr;
    }
    if (aStarInst->surfaces.transitionMask) {
      gl::glMemFree(aStarInst->surfaces.transitionMask);
      aStarInst->surfaces.transitionMask = nullptr;
    }
    gl::glMemFree(aStarInst);
    pinataobj::pinataobjAffectAStar(subject, 1);
  }
}
DETIP_NATIVE(sub_824F7350, imapUpdatePolicyScratch_meRefreshVisibleRange);

// meGenerateInhibitorsFromCellPassability(policy, scene, data, coord, aStarInst): the cell's passability on each of
// its four sides, twice over (from the scene's map, or from the A* graph through aStarInst), and an inhibitor at the
// cell's centre for every side less than fully passable (the side's bit 1, 2, 4 or 8, plus 16 for the second value).
void meGenerateInhibitorsFromCellPassability(const imapUpdatePolicyScratchInst_s* policy, app::appScene_s* scene, imapData_s* data, const imapCoord_s* coord, astar::aStarInst_s* aStarInst) {
  float entry[4];
  float crossing[4];
  if (UsesSceneImap(policy, scene)) {
    scene::scenePinataIMap_s* const sceneImap = app::appSceneGetPinataIMap(scene);
    const uint32_t cell = static_cast<uint32_t>(static_cast<int32_t>(data->depth) * static_cast<int32_t>(coord->z)) + coord->x;
    scene::scenePinataIMapGetCellPassability(sceneImap, cell, entry, crossing);
  } else {
    imapDataCellPassabilityCalculate(data, coord, entry, crossing, aStarInst, scene);
  }
  for (uint32_t sideIndex = 0; sideIndex < 4; ++sideIndex) {
    const uint32_t side = 1u << sideIndex;
    const uint32_t x = coord->x;
    const uint32_t z = coord->z;
    const float length = data->cellFormat->sideLength;
    const mlVec centre = {CellCentre(data->minWp.x, x, length), data->minWp.y, CellCentre(data->minWp.z, z, length)};
    const float a = entry[sideIndex];
    if (a < 1.0f) {
      const uint32_t cell = static_cast<uint32_t>(static_cast<int32_t>(data->depth) * static_cast<int32_t>(z)) + x;
      AddInhibitor(data, cell, centre, a, side);
    }
    const float b = crossing[sideIndex];
    if (b < 1.0f) {
      const uint32_t cell = static_cast<uint32_t>(static_cast<int32_t>(data->depth) * static_cast<int32_t>(coord->z)) + coord->x;
      AddInhibitor(data, cell, centre, b, side | kInhibitorSecondPass);
    }
  }
}
DETIP_NATIVE(sub_824F78B0, meGenerateInhibitorsFromCellPassability);

// imapUpdatePolicyScratch_meAddCellItemsFromEntitiesWithPartitions(policy, data, subject, scene): the sources of the
// cell format's influences: from every suitable placed object of the active scene for the influences that take
// objects, and from every avatar the subject perceives within its perception range (meFindClose into a list) for the
// influences that take visible avatars.
void imapUpdatePolicyScratch_meAddCellItemsFromEntitiesWithPartitions(const imapUpdatePolicyScratchInst_s* policy, imapData_s* data, avatar::avatarInst_s* subject, app::appScene_s* scene) {
  const imapCellFormatInst_s* cellFormat = data->cellFormat;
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

  if (fromObjects) {
    AddSourcesFromObjects(policy, data, subject, cellFormat, count);
  }
  if (!fromVisible) {
    return;
  }

  // The avatars found, a list of their addresses. The search's filter the original builds always comes out as no
  // filter: no matcher, no match data and no candidate test.
  ds::dsList2_s found;
  const float range = avatar::avatarGetPerceptionRange(subject);
  ds::dsList2ConstructX(&found, sizeof(Ptr<avatar::avatarInst_s>), 0, 0);
  scene::meFindClose(scene, subject, nullptr, 0, nullptr, nullptr, &kFindCloseClasses, 0, range, nullptr, 1, nullptr, nullptr, &found);
  const Ptr<avatar::avatarInst_s>* const end = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(found.top.get());
  for (const Ptr<avatar::avatarInst_s>* at = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(found.base.get()); at < end; ++at) {
    meGenerateSourcesFromVisibleAvatar(data, subject, cellFormat, *at, count);
  }
  // dsList2Destruct inlined (the list is a local, so its fields are left as they were).
  ds::dsList2Destruct(&found);
}
DETIP_NATIVE(sub_824F7BA8, imapUpdatePolicyScratch_meAddCellItemsFromEntitiesWithPartitions);

}  // namespace detip::native::imap
