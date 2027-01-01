#pragma once

// imap, native: what the influence map files share beyond their types: the lookups every function inlines (a cell's
// item index entry, an item by index, an influence and where its value sits in a cell), the swap the original makes
// of a processing state, the integer conversions and divisions as the original's code does them, and the obj class
// plumbing the original inlines (a class's function table filled on first use, its cleared net sync slots, a
// parameters block named after its class and tag).

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>

#include "game/avatar/avatar_types.h"
#include "game/ds/ds_types.h"
#include "game/garden/garden_types.h"
#include "game/imap/imap.h"
#include "game/imap/imap_pending.h"
#include "game/imap/imap_types.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_types.h"

namespace detip::native::imap {

// The class ids (objDefId_e) and tags (objTag_e) of the imap classes.
inline constexpr int32_t kDefCellFormat = 176;
inline constexpr int32_t kDefCombineCellFormat = 177;
inline constexpr int32_t kDefUpdatePolicy = 178;
inline constexpr int32_t kDefUpdatePolicyScratch = 179;
inline constexpr int32_t kDefUpdatePolicyScratchAStar = 180;
inline constexpr uint32_t kTagCellFormat = 106;                // objTag_Pinata_Imap_CellFormat
inline constexpr uint32_t kTagCombineCellFormat = 107;         // objTag_Pinata_Imap_CombineCellFormat
inline constexpr uint32_t kTagUpdatePolicy = 108;              // objTag_Pinata_Imap_UpdatePolicy
inline constexpr uint32_t kTagUpdatePolicyScratch = 109;       // objTag_Pinata_Imap_UpdatePolicyScratch
inline constexpr uint32_t kTagUpdatePolicyScratchAStar = 110;  // objTag_Pinata_Imap_UpdatePolicyScratchAStar

// The default of every float parameter the imap classes have (0x8215C724).
inline constexpr float kDefaultFloatParameter = 0.0f;

// The format a parameters block's class name is printed with (0x82121C2C).
inline constexpr char kClassIdFormat[] = "objDefId_%s";

// A class's function table and whether it has been filled: the guest's table in its data section and the byte after
// it. The table is an arena object made on first use, as a Ptr in an instance points at it.
template <typename Funcs>
struct ClassFuncTable {
  Funcs* funcs;
  bool ready;
};

// The net sync slots a class without net sync leaves cleared: the first three function sets and the two calls.
inline void ClearNetSync(obj::objFunc_s* funcs) {
  for (uint32_t set = 0; set < 3; ++set) {
    obj::objNetSyncFunctionSet_s& functions = funcs->netsync[set];
    functions.netSyncPackGeneric = nullptr;
    functions.netSyncUnpackGeneric = nullptr;
    functions.netSyncGetGenericSize = nullptr;
    functions.netSyncGetGenericParamsSize = nullptr;
    functions.netSyncGenericExecute = nullptr;
  }
  funcs->netSyncShouldSync = nullptr;
  funcs->netSyncRemove = nullptr;
}

// The class name ("objDefId_" and the class's name) and the tag name a ParamsInit writes into params.
inline void SetParamsNames(obj::objParams_s* params, int32_t defId, uint32_t tag) {
  libcmt::sprintf_s(params->classId, obj::kObjParamsTextSize, kClassIdFormat, obj::objDefGetClassName(defId));
  libcmt::strncpy_s(params->tag, obj::kObjParamsTextSize, obj::objTagGetName(tag), obj::kObjParamsTextSize - 1);
}

// A new instance of the class params names (objFactoryNewInstX), as the class's own instance type, which starts with
// its objInst_s.
template <typename Inst>
Inst* NewInstance(obj::objParams_s* params) {
  return reinterpret_cast<Inst*>(obj::objFactoryNewInstX(params));
}

// An update policy's function table as the class's own (imapUpdatePolicyFunc_s starts with the objFunc_s its instance
// points at).
inline const imapUpdatePolicyFunc_s* PolicyFuncs(const imapUpdatePolicyInst_s* policy) {
  return reinterpret_cast<const imapUpdatePolicyFunc_s*>(policy->__objInst.func.get());
}

// The original's lwarx and stwcx. loop storing value into a word another thread also reads. Returns the old value.
inline uint32_t AtomicSwap(uint32_t& word, uint32_t value) {
  return std::atomic_ref<uint32_t>(word).exchange(value, std::memory_order_acq_rel);
}

// A plain load of a word another thread swaps (the original's lwz). Every such word lives in a mutable struct; only the
// path here is const.
inline uint32_t SharedLoad(const uint32_t& word) {
  return std::atomic_ref<uint32_t>(const_cast<uint32_t&>(word)).load(std::memory_order_relaxed);
}

// An unsigned word turned into a float as the original does it (zero extended, fcfid, frsp).
inline float WordToFloat(uint32_t value) {
  return static_cast<float>(value);
}

// divw with the trap the compiler put after it (twllei on a zero divisor, tw on INT_MIN / -1): either stops the
// program, as the guest's trap does.
inline int32_t DivideWord(int32_t dividend, int32_t divisor) {
  if (divisor == 0 || (dividend == INT32_MIN && divisor == -1)) {
    std::abort();
  }
  return dividend / divisor;
}

// Block `index` of a list of blocks.
template <typename T>
T* Block(const ds::dsList_s* list, uint32_t index) {
  return reinterpret_cast<T*>(list->base.get() + static_cast<std::ptrdiff_t>(list->blockSize) * static_cast<std::ptrdiff_t>(index));
}

template <typename T>
T* Block(const ds::dsList2_s& list, uint32_t index) {
  return reinterpret_cast<T*>(list.base.get() + static_cast<std::ptrdiff_t>(list.blockSize) * static_cast<std::ptrdiff_t>(index));
}

// The index of a block in its list (the original's divw, trapping on a zero block size).
inline int32_t BlockIndex(const ds::dsList_s* list, const void* block) {
  return DivideWord(static_cast<int32_t>(static_cast<const uint8_t*>(block) - list->base.get()), list->blockSize);
}

// A cell's index: its row times the row stride (the map's depth) plus its column.
inline uint32_t CellIndex(const imapData_s* data, const imapCoord_s& coord) {
  return coord.z * data->depth + coord.x;
}

// A cell's item index entry.
inline imapCellItemIndex_s* ItemIndex(const imapData_s* data, uint32_t cell) {
  return Block<imapCellItemIndex_s>(data->itemIndex, cell);
}

// The list of the items of `type` (the original indexes the array with no bounds check).
inline ds::dsList_s* ItemList(const imapData_s* data, uint32_t type) {
  return data->itemData[type]->dataList;
}

// The item at `index` of the item list of `type` (imapDataCellGetNextSource and its kin, inlined).
inline imapCellItem_s* CellItem(const imapData_s* data, uint32_t type, int32_t index) {
  return Block<imapCellItem_s>(ItemList(data, type), static_cast<uint32_t>(index));
}

// The first item of `type` in a cell, or null (imapDataCellGetFirstSource, inlined).
inline imapCellItem_s* FirstItem(const imapData_s* data, uint32_t type, uint32_t cell) {
  const int32_t first = ItemIndex(data, cell)->index[type];
  return first >= 0 ? CellItem(data, type, first) : nullptr;
}

inline imapCellItem_s* FirstSource(const imapData_s* data, uint32_t cell) {
  return FirstItem(data, kItemSource, cell);
}

// The item after item in its cell, or null (imapDataCellGetNextSource, inlined).
inline imapCellItem_s* NextItem(const imapData_s* data, const imapCellItem_s* item) {
  const int32_t next = item->nextItem;
  return next >= 0 ? CellItem(data, item->type, next) : nullptr;
}

inline imapCellItem_Source_s* AsSource(imapCellItem_s* item) {
  return reinterpret_cast<imapCellItem_Source_s*>(item);
}

// The influence of `index` in the cell format.
inline imapInfluenceCommon_s* InfluenceAt(const imapCellFormatInst_s* cellFormat, uint32_t index) {
  return *Block<Ptr<imapInfluenceCommon_s>>(cellFormat->influenceList.get(), index);
}

// The storage type of an influence.
inline const imapInfluenceStorageType_s& StorageOf(const imapInfluenceCommon_s* influence) {
  return kInfluenceStorageTypes[influence->storageType];
}

// Where the influence's value sits in the cell (its offset in a cell past the cell's start), null when the sum the
// original tests is 0 (no influence data and both offsets 0).
inline uint8_t* ValueStorage(const imapData_s* data, uint32_t influenceIndex, uint32_t cellIndex) {
  const uint32_t cellOffset = static_cast<uint32_t>(data->influenceData.blockSize) * cellIndex;
  const uint32_t offset = *Block<uint32_t>(data->cellFormat->influenceOffsets.get(), influenceIndex);
  uint8_t* const base = data->influenceData.base;
  const uint32_t at = offset + cellOffset;
  if (base == nullptr && at == 0) {
    return nullptr;
  }
  return base + at;
}

using pinatajuice::JuiceOf;

// The region workspace of a garden: its scene's (the scene at its +0, the workspace at the scene's +2824).
inline scene::sceneRegionWorkspace_s* GardenRegions(const garden::gardenMain_s* garden) {
  return &garden->scene->region;
}

}  // namespace detip::native::imap
