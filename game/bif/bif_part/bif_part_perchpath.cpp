// bif_part_perchpath, native: the perch path part: the path a pinata perches along, between two of the plant's
// locators.

#include <cstdint>

#include "game/bif/bif.h"
#include "game/bif/bif_support.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::bif {

namespace {

// The perch path's function table (0x83EB27D8) and whether it is filled (the byte at 0x83EB289C).
ClassFuncTable<bifPartFunc_s>& PerchPathFuncTable() {
  static ClassFuncTable<bifPartFunc_s> table{New<bifPartFunc_s>(), false};
  return table;
}

// The perch path's constructor in the obj slot's type.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return bifPartPerchPath_meInstConstruct(AsPart<bifPartPerchPathInst_s>(inst), reinterpret_cast<const bifPartPerchPathParams_s*>(params), fromStream);
}

// The part's table with the perch path's slots over it: its size and constructor, and no destructor, message handler
// or tick (nullsub_1 in all three).
void PerchPathClassFuncInit() {
  bifPartFunc_s* funcs = PerchPathFuncTable().funcs;
  bifPartClassFuncInit(funcs);
  funcs->__objFunc.getSize = bifPartPerchPath_meGetSize;
  funcs->__objFunc.constructor = Construct;
  funcs->__objFunc.destructor = obj::objNullDestructor;
  funcs->__objFunc.message = obj::objNullMessage;
  funcs->tick = bifPartNullTick;
}

}  // namespace

// bifPartPerchPath_meGetSize(size): the perch path's instance and parameter sizes (176 and 208 bytes on the guest).
void bifPartPerchPath_meGetSize(obj::objSizeInfo_s* size) {
  size->instance = sizeof(bifPartPerchPathInst_s);
  size->parameters = sizeof(bifPartPerchPathParams_s);
}
DETIP_NATIVE(sub_822BB1B8, bifPartPerchPath_meGetSize);

// bifPartPerchPathClassFuncGet(): the perch path's function table, the part's with its own slots over it, filled on
// the first call (its init inlined).
obj::objFunc_s* bifPartPerchPathClassFuncGet() {
  return ClassFuncGet(PerchPathFuncTable(), PerchPathClassFuncInit);
}
DETIP_NATIVE(sub_822BB1D0, bifPartPerchPathClassFuncGet);

// bifPartPerchPath_meInstConstruct(part, params, fromStream): the path's kind and ends from the params (an end of -1
// is unset), read or not. Returns 1.
int32_t bifPartPerchPath_meInstConstruct(bifPartPerchPathInst_s* part, const bifPartPerchPathParams_s* params, [[maybe_unused]] int32_t fromStream) {
  const int32_t start = params->start;
  part->start = start;
  const int32_t end = params->end;
  part->end = end;
  part->kind = params->kind;
  part->noStart = start == -1 ? 1u : 0u;
  part->noEnd = end == -1 ? 1u : 0u;
  return 1;
}
DETIP_NATIVE(sub_822BB258, bifPartPerchPath_meInstConstruct);

}  // namespace detip::native::bif
