// scene_control_obj_class, native: the scene controller class: its function table, filled once, and its installs on
// the class table and the serialise tree's node types.

#include "game/scene/scene_control.h"

#include "game/obj/obj.h"
#include "game/serialise/serialise.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::scene {

namespace {

// The controller class's function table (0x83EDBE50) and whether sceneControlObjClassFuncInit has filled it (the byte
// at 0x83EDBF10).
struct ClassFuncs {
  sceneControlObjFunc_s* funcs;
  bool ready;
};

ClassFuncs& Funcs() {
  static ClassFuncs funcs{New<sceneControlObjFunc_s>(), false};
  return funcs;
}

// A class's node type in a save is its id plus 10000 (objFactory's ClassNodeType).
constexpr uint16_t kClassNodeType = static_cast<uint16_t>(10000 + obj::kDefIdSceneControlObj);

// The class's getSize: the sizes of a controller and of its parameters (160 and 208 bytes on the guest). The guest
// slot holds the entity scene control's meGetSize (sub_823E7A28), which the linker folded with this one.
void GetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = static_cast<uint32_t>(sizeof(sceneControlObjInst_s));
  sizeInfo->parameters = static_cast<uint32_t>(sizeof(sceneControlObjParams_s));
}

// The controller's functions in the obj slots' types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return _sceneControlObjInstConstruct(reinterpret_cast<sceneControlObjInst_s*>(inst), reinterpret_cast<const sceneControlObjParams_s*>(params), fromStream);
}

void Destruct(obj::objInst_s* inst) {
  _sceneControlObjInstDestruct(reinterpret_cast<sceneControlObjInst_s*>(inst));
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  _sceneControlObjMessageHandler(reinterpret_cast<sceneControlObjInst_s*>(inst), msg);
  return 0;
}

// The empty function (nullsub_1) in the controller's own slots it leaves empty, one per slot type.
void NullTick([[maybe_unused]] sceneControlObjInst_s* inst) {}

void NullDraw([[maybe_unused]] sceneControlObjInst_s* inst, [[maybe_unused]] uint32_t drawParams) {}

// rex_Null (0x825CE718), the update message's execute: makes nothing.
obj::objInst_s* NullExecute([[maybe_unused]] obj::objInst_s* inst, [[maybe_unused]] obj::objNetSyncCreateParams_s* params) {
  return nullptr;
}

}  // namespace

// j_sceneControlRemoveInst(obj): sceneControlRemoveInst, the class's netSyncRemove.
void j_sceneControlRemoveInst(obj::objInst_s* obj) {
  sceneControlRemoveInst(reinterpret_cast<sceneControlObjInst_s*>(obj));
}
DETIP_NATIVE(sub_8225DC78, j_sceneControlRemoveInst);

// sceneControlObjClassFuncGet(): the controller class's function table, filled on the first call.
obj::objFunc_s* sceneControlObjClassFuncGet() {
  ClassFuncs& funcs = Funcs();
  if (!funcs.ready) {
    sceneControlObjClassFuncInit(funcs.funcs);
    funcs.ready = true;
  }
  return &funcs.funcs->__objFunc;
}
DETIP_NATIVE(sub_8225DC80, sceneControlObjClassFuncGet);

// sceneControlObjClassFuncInit(controlFunc): the controller class's functions: its size, instance and message
// functions, its tick and its scene pass draw (the other controller slots empty), the net sync messages that create,
// update and destroy it on the other box (no should sync test), and its removal for the net sync.
void sceneControlObjClassFuncInit(sceneControlObjFunc_s* controlFunc) {
  obj::objFunc_s& objFunc = controlFunc->__objFunc;
  objFunc.getSize = GetSize;
  objFunc.constructor = Construct;
  objFunc.destructor = Destruct;
  objFunc.message = Message;
  controlFunc->tick = _sceneControlObjInstTick;
  controlFunc->postSceneObjTick = NullTick;
  controlFunc->draw = NullDraw;
  controlFunc->drawScene = _sceneControlObjInstDrawScene;
  controlFunc->unknown_B4 = NullTick;
  controlFunc->unknown_B8 = NullTick;
  controlFunc->unknown_BC = NullTick;
  obj::objNetSyncFunctionSet_s& create = objFunc.netsync[obj::kSetCreate];
  create.netSyncPackGeneric = _sceneControlNetSyncCreatePack;
  create.netSyncUnpackGeneric = _sceneControlNetSyncCreateUnpack;
  create.netSyncGetGenericSize = _sceneControlNetSyncCreateGetInitialSizeInBits;
  create.netSyncGetGenericParamsSize = _sceneControlNetSyncCreateGetParamsSize;
  create.netSyncGenericExecute = _sceneControlNetSyncCreateExecute;
  obj::objNetSyncFunctionSet_s& update = objFunc.netsync[obj::kSetUpdate];
  update.netSyncPackGeneric = _sceneControlNetSyncUpdatePack;
  update.netSyncUnpackGeneric = _sceneControlNetSyncUpdateUnpack;
  update.netSyncGetGenericSize = _sceneControlNetSyncUpdateGetInitialSizeInBits;
  objFunc.netSyncShouldSync = nullptr;
  update.netSyncGetGenericParamsSize = _sceneControlNetSyncUpdateGetParamsSize;
  update.netSyncGenericExecute = NullExecute;
  obj::objNetSyncFunctionSet_s& destroy = objFunc.netsync[obj::kSetDestroy];
  destroy.netSyncPackGeneric = _sceneControlNetSyncDestroyPack;
  destroy.netSyncUnpackGeneric = _sceneControlNetSyncDestroyUnpack;
  destroy.netSyncGetGenericSize = _sceneControlNetSyncDestroyGetInitialSizeInBits;
  destroy.netSyncGetGenericParamsSize = _sceneControlNetSyncUpdateGetParamsSize;
  destroy.netSyncGenericExecute = _sceneControlNetSyncDestroyExecute;
  objFunc.netSyncRemove = j_sceneControlRemoveInst;
}
DETIP_NATIVE(sub_8225DCE0, sceneControlObjClassFuncInit);

// The controller class's getter handed to the class table, where the guest's constant table has it from the start.
void sceneControlObjClassFuncGetInstall() {
  obj::objDefSetClassFuncGet(obj::kDefIdSceneControlObj, sceneControlObjClassFuncGet);
}

// The controller's serialiser handed to the serialise tree for its class's node type, so a save's controller part
// reads and writes through it.
void sceneControlSerialiseInstall() {
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(kClassNodeType, serialise::SerialiseFuncOf<sceneControlObjInst_s, sceneControlObjInst_Serialise>);
}

}  // namespace detip::native::scene
