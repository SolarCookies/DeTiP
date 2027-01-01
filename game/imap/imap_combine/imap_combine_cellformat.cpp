// imap_combine_cellformat, native: the combine cell format, a cell format of one plain influence for the combined maps.

#include <cstdint>

#include "game/imap/imap.h"
#include "game/imap/imap_support.h"
#include "game/obj/obj.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::imap {

namespace {

// The combine cell format's function table (0x83EB2C48) and whether it is filled (the byte at 0x83EB2CF0).
ClassFuncTable<imapCellFormatFunc_s>& CombineCellFormatFuncs() {
  static ClassFuncTable<imapCellFormatFunc_s> table{New<imapCellFormatFunc_s>(), false};
  return table;
}

// The combine cell format's constructor in the obj slot's type.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  return imapCombineCellFormat_meInstConstruct(reinterpret_cast<imapCellFormatInst_s*>(inst), reinterpret_cast<const imapCellFormatParams_s*>(params));
}

}  // namespace

// imapCombineCellFormat_meGetSize(sizeInfo): a cell format instance is 128 bytes, its parameters 192. The cell
// format's own table points here too (the linker folded the two).
void imapCombineCellFormat_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(imapCellFormatInst_s);
  sizeInfo->parameters = sizeof(imapCellFormatParams_s);
}
DETIP_NATIVE(sub_824F1D80, imapCombineCellFormat_meGetSize);

// imapCombineCellFormatClassFuncGet(): the combine cell format's function table, filled on the first call: the cell
// format's, with its own constructor and copy and no destructor of its own.
obj::objFunc_s* imapCombineCellFormatClassFuncGet() {
  ClassFuncTable<imapCellFormatFunc_s>& table = CombineCellFormatFuncs();
  if (table.ready) {
    return &table.funcs->__objFunc;
  }
  imapCellFormatFunc_s* const funcs = table.funcs;
  imapCellFormatClassFuncInit(funcs);
  funcs->__objFunc.getSize = imapCombineCellFormat_meGetSize;
  funcs->__objFunc.constructor = Construct;
  funcs->__objFunc.destructor = obj::objNullDestructor;
  funcs->__objFunc.message = obj::objNullMessage;
  funcs->copyConstruct = imapCombineCellFormat_meCopyConstruct;
  table.ready = true;
  return &funcs->__objFunc;
}
DETIP_NATIVE(sub_824F1D98, imapCombineCellFormatClassFuncGet);

// imapCombineCellFormatParamsInit(params): a cell format's parameters, named as the combine cell format.
void imapCombineCellFormatParamsInit(imapCellFormatParams_s* params) {
  imapCellFormatParamsInit(params);
  params->__objParameters.size = sizeof(imapCellFormatParams_s);
  SetParamsNames(&params->__objParameters, kDefCombineCellFormat, kTagCombineCellFormat);
}
DETIP_NATIVE(sub_824F1E20, imapCombineCellFormatParamsInit);

// imapCombineCellFormat_meInstConstruct(inst, params): the one influence, of type 0 with no functions.
int32_t imapCombineCellFormat_meInstConstruct(imapCellFormatInst_s* inst, const imapCellFormatParams_s* params) {
  const imapInfluenceCommon_s* influence = imapInfluenceCreate(0, nullptr, nullptr, nullptr, 0, kDefaultFloatParameter);
  imapCellFormatInstAddInfluence(inst, influence);
  return 1;
}
DETIP_NATIVE(sub_824F1EA8, imapCombineCellFormat_meInstConstruct);

// imapCombineCellFormat_meCopyConstruct(source): a new combine cell format with a copy of source's influences.
imapCellFormatInst_s* imapCombineCellFormat_meCopyConstruct(const imapCellFormatInst_s* source) {
  imapCellFormatParams_s params;
  imapCombineCellFormatParamsInit(&params);
  imapCellFormatInst_s* const inst = NewInstance<imapCellFormatInst_s>(&params.__objParameters);
  imapCellFormatInstCopy(inst, source);
  return inst;
}
DETIP_NATIVE(sub_824F1F00, imapCombineCellFormat_meCopyConstruct);

}  // namespace detip::native::imap
