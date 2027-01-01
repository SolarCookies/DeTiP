// imap_cellformat, native: the cell format class: which influences a map cell holds and where each sits in the cell.

#include <cstdint>
#include <cstring>

#include "game/ds/ds_list.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/imap/imap.h"
#include "game/imap/imap_pending.h"
#include "game/imap/imap_support.h"
#include "game/obj/obj.h"
#include "game/serialise/serialise.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::imap {

namespace {

// A list emptied in place (its blocks kept allocated).
void EmptyList(ds::dsList_s* list) {
  list->listSize = 0;
  list->top = list->base;
}

// The cell format's function table (0x83EB24F8) and whether imapCellFormatClassFuncInit has filled it (the byte at
// 0x83EB25A0).
ClassFuncTable<imapCellFormatFunc_s>& CellFormatFuncs() {
  static ClassFuncTable<imapCellFormatFunc_s> table{New<imapCellFormatFunc_s>(), false};
  return table;
}

// The cell format's constructor and destructor in the obj slots' types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  return imapCellFormat_meInstConstruct(reinterpret_cast<imapCellFormatInst_s*>(inst), reinterpret_cast<const imapCellFormatParams_s*>(params));
}

void Destruct(obj::objInst_s* inst) {
  imapCellFormat_meInstDestruct(reinterpret_cast<imapCellFormatInst_s*>(inst));
}

}  // namespace

// imapCellFormatClassFuncGet(): the cell format's function table, filled on the first call.
obj::objFunc_s* imapCellFormatClassFuncGet() {
  ClassFuncTable<imapCellFormatFunc_s>& table = CellFormatFuncs();
  if (!table.ready) {
    imapCellFormatClassFuncInit(table.funcs);
    table.ready = true;
  }
  return &table.funcs->__objFunc;
}
DETIP_NATIVE(sub_824F1418, imapCellFormatClassFuncGet);

// imapCellFormatClassFuncInit(funcs): the cell format's size (the combine cell format's meGetSize, which the linker
// folded with its own), constructor, destructor and copy, no message handler and no net sync.
void imapCellFormatClassFuncInit(imapCellFormatFunc_s* funcs) {
  funcs->__objFunc.getSize = imapCombineCellFormat_meGetSize;
  funcs->__objFunc.constructor = Construct;
  funcs->__objFunc.destructor = Destruct;
  ClearNetSync(&funcs->__objFunc);
  funcs->__objFunc.message = obj::objNullMessage;
  funcs->copyConstruct = imapCellFormatInstCopyConstruct;
}
DETIP_NATIVE(sub_824F1478, imapCellFormatClassFuncInit);

// imapCellFormat_meInstConstruct(inst, params): empty influence lists and the side length of params; the diagonal
// radius squared is twice the half side squared.
int32_t imapCellFormat_meInstConstruct(imapCellFormatInst_s* inst, const imapCellFormatParams_s* params) {
  inst->influenceList = ds::dsListAllocX(sizeof(Ptr<imapInfluenceCommon_s>), 0);
  inst->totalSize = 0;
  inst->sideLength = params->sideLength;
  inst->useFloodFillDepths = params->useFloodFillDepths;
  inst->influenceOffsets = ds::dsListAllocX(sizeof(uint32_t), 0);
  const float halfSide = inst->sideLength * 0.5f;
  const float halfSideSqr = halfSide * halfSide;
  inst->diagonalRadiusSqr = halfSideSqr * 2.0f;
  return 1;
}
DETIP_NATIVE(sub_824F1500, imapCellFormat_meInstConstruct);

// imapCellFormat_meInstDestruct(inst): the influences freed with their lists.
void imapCellFormat_meInstDestruct(imapCellFormatInst_s* inst) {
  if (inst->influenceList) {
    imapCellFormat_meClearInfluenceList(inst);
    gl::glMemFree(inst->influenceList);
    inst->influenceList = nullptr;
  }
  if (inst->influenceOffsets) {
    gl::glMemFree(inst->influenceOffsets);
    inst->influenceOffsets = nullptr;
  }
}
DETIP_NATIVE(sub_824F1598, imapCellFormat_meInstDestruct);

// imapCellFormatInstCopy(inst, source): inst takes source's side length and a new copy of each of its influences, laid
// out one after the other. The diagonal radius is left as it was.
void imapCellFormatInstCopy(imapCellFormatInst_s* inst, const imapCellFormatInst_s* source) {
  const ds::dsList_s* influenceList = inst->influenceList;
  inst->sideLength = source->sideLength;
  inst->useFloodFillDepths = source->useFloodFillDepths;
  if (influenceList->listSize != 0) {
    imapCellFormat_meClearInfluenceList(inst);
    EmptyList(inst->influenceOffsets);
    inst->totalSize = 0;
  }
  inst->totalSize = 0;
  const uint32_t count = source->influenceList->listSize;
  for (uint32_t index = 0; index < count; ++index) {
    const imapInfluenceCommon_s* from = InfluenceAt(source, index);
    imapInfluenceCommon_s* const influence = imapInfluenceCreate(from->type, from->falloffFn, from->perceptionFn, from->evaluateFn, from->candidateSourceSceneList, from->falloffConstant);
    *static_cast<Ptr<imapInfluenceCommon_s>*>(ds::dsListInsert(&inst->influenceList)) = influence;
    const uint32_t offset = inst->totalSize;
    std::memcpy(ds::dsListInsert(&inst->influenceOffsets), &offset, sizeof(offset));
    inst->totalSize += influence->size;
  }
}
DETIP_NATIVE(sub_824F1608, imapCellFormatInstCopy);

// imapCellFormatInstCopyConstruct(source): a new cell format with a copy of source's influences.
imapCellFormatInst_s* imapCellFormatInstCopyConstruct(const imapCellFormatInst_s* source) {
  imapCellFormatParams_s params;
  imapCellFormatParamsInit(&params);
  imapCellFormatInst_s* const inst = NewInstance<imapCellFormatInst_s>(&params.__objParameters);
  imapCellFormatInstCopy(inst, source);
  return inst;
}
DETIP_NATIVE(sub_824F17B8, imapCellFormatInstCopyConstruct);

// imapCellFormatInstAddInfluence(inst, influence): influence appended to the cell, after the influences it has.
void imapCellFormatInstAddInfluence(imapCellFormatInst_s* inst, const imapInfluenceCommon_s* influence) {
  *static_cast<Ptr<const imapInfluenceCommon_s>*>(ds::dsListInsert(&inst->influenceList)) = influence;
  const uint32_t offset = inst->totalSize;
  std::memcpy(ds::dsListInsert(&inst->influenceOffsets), &offset, sizeof(offset));
  inst->totalSize += influence->size;
}
DETIP_NATIVE(sub_824F1808, imapCellFormatInstAddInfluence);

// imapCellFormat_meClearInfluenceList(inst): every influence freed and the list emptied. The offsets stay.
void imapCellFormat_meClearInfluenceList(imapCellFormatInst_s* inst) {
  const uint32_t count = inst->influenceList->listSize;
  for (uint32_t index = 0; index < count; ++index) {
    gl::glMemFree(InfluenceAt(inst, index));
  }
  EmptyList(inst->influenceList);
}
DETIP_NATIVE(sub_824F1870, imapCellFormat_meClearInfluenceList);

// imapCellFormatInst_Serialise(stream, inst): the side length, diagonal radius, total size and flood fill flag. The
// influences are not saved.
int32_t imapCellFormatInst_Serialise(serialise::serialiseStream_s* stream, imapCellFormatInst_s* inst) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(imapCellFormatInst_s));
  RWFloat(stream, &inst->sideLength, "sideLength");
  RWFloat(stream, &inst->diagonalRadiusSqr, "diagonalRadiusSqr");
  RWInt(stream, &inst->totalSize, "totalSize");
  RWBool(stream, &inst->useFloodFillDepths, "useFloodFillDepths");
  return 1;
}
DETIP_NATIVE(sub_824F18D8, imapCellFormatInst_Serialise);

}  // namespace detip::native::imap
