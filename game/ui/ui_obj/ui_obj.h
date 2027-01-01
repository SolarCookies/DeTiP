#pragma once

// ui_obj, native: the ui object class (stage 1 game/ui/ui_obj/ui_obj_class.cpp): an obj instance with no behaviour of
// its own, its sizes and its function table.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/obj/obj_types.h"

namespace detip::native::ui {

// The class's function table (192 bytes on the guest, 0x83EB2970): the obj slots, then seven slots of its own that
// hold the shared do nothing function (typed as the shared destructor, which is what the guest puts there).
inline constexpr uint32_t kUiObjDefaultSlots = 7;
struct uiObjFunc_s {
  obj::objFunc_s __objFunc;                                 // +0x00
  Fn<obj::objDestructorFunc> defaults[kUiObjDefaultSlots];  // +0xA4
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiObjFunc_s) == 192);
#endif

// The ui object class's def id in the class table (objDef_Me's "uiObj").
inline constexpr int32_t kUiObjDefId = 11;

void uiObj_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* uiObjClassFuncGet();

// The class's getter installed in the class table (objDefSetClassFuncGet); app start up calls it once. Native only.
void uiObjClassFuncGetInstall();

}  // namespace detip::native::ui
