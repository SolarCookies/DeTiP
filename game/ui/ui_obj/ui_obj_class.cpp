// ui_obj_class, native: the ui object class (stage 1 game/ui/ui_obj/ui_obj_class.cpp): its sizes and its function
// table.

#include <cstdint>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/obj/obj.h"
#include "game/obj/obj_types.h"
#include "game/ui/ui_obj/ui_obj.h"

namespace detip::native::ui {

namespace {

// The parameters a ui object is made with: the obj ones and 8 bytes more (192 bytes on the guest, 184 for obj's own).
struct uiObjParams_s {
  obj::objParams_s obj;
  uint32_t unknown_B8;
  uint32_t unknown_BC;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(obj::objInst_s) == 104 && sizeof(uiObjParams_s) == 192);
#endif

// The net sync sets the table clears (the words from +0x10 to +0x48).
constexpr uint32_t kUiObjClearedNetSyncSets = 3;

// The class's function table (0x83EB2970) and whether it is filled (the byte at 0x83EB2A30).
struct uiObjFuncTable_s {
  uiObjFunc_s* funcs;
  bool ready;
};

uiObjFuncTable_s& UiObjFuncs() {
  static uiObjFuncTable_s table{New<uiObjFunc_s>(), false};
  return table;
}

// The shared construct that does nothing but succeed (ReturnOne, 0x8237ACF8).
int32_t Construct([[maybe_unused]] obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  return 1;
}

}  // namespace

// uiObj_meGetSize(sizeInfo): an instance of the obj instance's size and the ui parameters'.
void uiObj_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(obj::objInst_s);
  sizeInfo->parameters = sizeof(uiObjParams_s);
}
DETIP_NATIVE(sub_8228DE48, uiObj_meGetSize);

// uiObjClassFuncGet(): the class's function table, filled the first time: its size and construct functions, the shared
// default for destruct, message and its own slots from +0xA4, and nothing for the first three net sync sets (+0x10 to
// +0x48), the should sync and the remove (+0x9C, +0xA0). The other four net sync sets (+0x4C to +0x98) are left as
// they are, empty.
obj::objFunc_s* uiObjClassFuncGet() {
  uiObjFuncTable_s& table = UiObjFuncs();
  if (table.ready) {
    return &table.funcs->__objFunc;
  }
  uiObjFunc_s* funcs = table.funcs;
  funcs->__objFunc.getSize = uiObj_meGetSize;
  funcs->__objFunc.constructor = Construct;
  funcs->__objFunc.destructor = obj::objNullDestructor;
  funcs->__objFunc.message = obj::objNullMessage;
  for (uint32_t set = 0; set < kUiObjClearedNetSyncSets; ++set) {
    funcs->__objFunc.netsync[set] = obj::objNetSyncFunctionSet_s{};
  }
  funcs->__objFunc.netSyncShouldSync = nullptr;
  funcs->__objFunc.netSyncRemove = nullptr;
  for (Fn<obj::objDestructorFunc>& slot : funcs->defaults) {
    slot = obj::objNullDestructor;
  }
  table.ready = true;
  return &table.funcs->__objFunc;
}
DETIP_NATIVE(sub_8228DE60, uiObjClassFuncGet);

void uiObjClassFuncGetInstall() {
  obj::objDefSetClassFuncGet(kUiObjDefId, uiObjClassFuncGet);
}

}  // namespace detip::native::ui
