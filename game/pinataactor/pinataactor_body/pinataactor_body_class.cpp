// pinataactor_body_class, native: the pinata body class, an actor body with the pinata's construction, messages,
// animation updates and hit resolution.

#include "game/pinataactor/pinataactor_body/pinataactor_body_support.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::pinataactor {

namespace {

// The pinata body's table (0x83EDFAE0) and whether pinataactorBodyClassFuncInit has filled it (the byte at
// 0x83EDFBA8).
actor::ClassFuncTable<pinataactorBodyFunc_s>& PinataBodyFuncs() {
  static actor::ClassFuncTable<pinataactorBodyFunc_s> table{New<pinataactorBodyFunc_s>(), false};
  return table;
}

// The pinata body's functions in the obj slots' types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return _pinataactorBodyInstConstruct(reinterpret_cast<pinataactorBodyInst_s*>(inst), reinterpret_cast<const pinataactorBodyParams_s*>(params), fromStream);
}

void Destruct(obj::objInst_s* inst) {
  _pinataactorBodyInstDestruct(reinterpret_cast<pinataactorBodyInst_s*>(inst));
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  return _pinataactorBodyMessageHandler(reinterpret_cast<pinataactorBodyInst_s*>(inst), msg);
}

}  // namespace

// The move query slot of the pinata body's table: rex_Null (0x825CE718), which answers 0. Unmarked: the guest shares
// the function with other modules.
uint32_t pinataactorBodyNullGetMovePosRot([[maybe_unused]] actor::actorBodyInst_s* body, [[maybe_unused]] void* a, [[maybe_unused]] void* b, [[maybe_unused]] void* c, [[maybe_unused]] void* d, [[maybe_unused]] void* e) {
  return 0;
}

// pinataactorBody_meGetSize(sizeInfo): the sizes of a pinata body and of its parameters (1480 and 632 bytes on the
// guest).
void pinataactorBody_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(pinataactorBodyInst_s);
  sizeInfo->parameters = sizeof(pinataactorBodyParams_s);
}
DETIP_NATIVE(sub_82500F80, pinataactorBody_meGetSize);

// pinataactorBodyClassFuncGet(): the pinata body's function table, filled on the first call.
obj::objFunc_s* pinataactorBodyClassFuncGet() {
  actor::ClassFuncTable<pinataactorBodyFunc_s>& table = PinataBodyFuncs();
  return actor::ClassFuncGet(table, [&table] { pinataactorBodyClassFuncInit(table.funcs); });
}
DETIP_NATIVE(sub_82500F98, pinataactorBodyClassFuncGet);

// pinataactorBodyClassFuncInit(funcs): the actor body's table with the pinata body's size, construction, messages,
// animation updates, hit resolution and move query.
void pinataactorBodyClassFuncInit(pinataactorBodyFunc_s* funcs) {
  actor::actorBodyClassFuncInit(&funcs->actorBody);
  funcs->actorBody.obj.getSize = pinataactorBody_meGetSize;
  funcs->actorBody.obj.constructor = Construct;
  funcs->actorBody.obj.destructor = Destruct;
  funcs->actorBody.obj.message = Message;
  funcs->actorBody.preAnimUpdate = _pinataactorBodyPreAnimUpdate;
  funcs->actorBody.postAnimUpdate = _pinataactorBodyPostAnimUpdate;
  funcs->actorBody.postAnimBuild = _pinataactorBodyPostAnimBuild;
  funcs->actorBody.resolveHits = _pinataactorBodyResolveHits;
  funcs->getMovePosRot = pinataactorBodyNullGetMovePosRot;
}
DETIP_NATIVE(sub_82500FF8, pinataactorBodyClassFuncInit);

}  // namespace detip::native::pinataactor
