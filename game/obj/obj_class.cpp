// obj_class, native: the obj class, the root every object class derives from.

#include "game/obj/obj.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::obj {

namespace {

// The obj class's function table (0x83EB20C0) and whether objClassFuncInit has filled it (the byte at 0x83EB2164).
struct ClassFuncs {
  objFunc_s* funcs;
  bool ready;
};

ClassFuncs& Funcs() {
  static ClassFuncs funcs{New<objFunc_s>(), false};
  return funcs;
}

}  // namespace

// The entity module's empty function (nullsub_1, 0x8249E9D0), which every class puts in a destructor or message slot it
// leaves empty. It hands r3 back untouched and no caller reads the result. A native slot has its own signature, so
// there is one per slot type, shared by every class so the factory's test for a parent's destructor sees one function
// as the guest does.
void objNullDestructor([[maybe_unused]] objInst_s* inst) {}

uint32_t objNullMessage([[maybe_unused]] objInst_s* inst, [[maybe_unused]] objMsg_s* msg) {
  return 0;
}

// meGetSize(sizeInfo): the sizes of an obj instance and of its parameters (104 and 184 bytes on the guest, which the
// native structs keep in 32 bit pointer mode).
void meGetSize(objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(objInst_s);
  sizeInfo->parameters = sizeof(objParams_s);
}
DETIP_NATIVE(sub_8224ED28, meGetSize);

// objClassFuncGet(): the obj class's function table, filled on the first call.
objFunc_s* objClassFuncGet() {
  ClassFuncs& funcs = Funcs();
  if (!funcs.ready) {
    objClassFuncInit(funcs.funcs);
    funcs.ready = true;
  }
  return funcs.funcs;
}
DETIP_NATIVE(sub_8224ED40, objClassFuncGet);

// objClassFuncInit(funcs): the obj class's size, constructor and destructor, no message handler, and no net sync (only
// the first three function sets and the two net sync calls are cleared).
void objClassFuncInit(objFunc_s* funcs) {
  funcs->getSize = meGetSize;
  funcs->netsync[0].netSyncPackGeneric = nullptr;
  funcs->constructor = _objInstConstruct;
  funcs->destructor = _objInstDestruct;
  funcs->message = objNullMessage;
  for (uint32_t set = 0; set < 3; ++set) {
    objNetSyncFunctionSet_s& functions = funcs->netsync[set];
    functions.netSyncPackGeneric = nullptr;
    functions.netSyncUnpackGeneric = nullptr;
    functions.netSyncGetGenericSize = nullptr;
    functions.netSyncGetGenericParamsSize = nullptr;
    functions.netSyncGenericExecute = nullptr;
  }
  funcs->netSyncShouldSync = nullptr;
  funcs->netSyncRemove = nullptr;
}
DETIP_NATIVE(sub_8224EDA0, objClassFuncInit);

}  // namespace detip::native::obj
