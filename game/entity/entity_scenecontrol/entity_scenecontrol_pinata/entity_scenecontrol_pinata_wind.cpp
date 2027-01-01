// entity_scenecontrol_pinata_wind, native: the pinata wind scene controller, a scene controller holding the wind's
// vector.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_wind.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/ml/ml_serialise.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity::scenecontrol {

namespace {

// The class's getSize: bifPartPerchPath_meGetSize (0x822BB1B8) on the guest, a bif getter whose sizes (176 and 208
// bytes) happen to be the wind's. Natively the wind reports its own structs' sizes, so this stands for no function.
void WindGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<entitySceneControlPinataWindInst_s, scene::sceneControlObjParams_s>(sizeInfo);
}

// meInstConstruct(inst, params, isSerialising): a new wind starts still. Always 1.
int32_t meInstConstruct(entitySceneControlPinataWindInst_s* inst, [[maybe_unused]] const scene::sceneControlObjParams_s* params, int32_t isSerialising) {
  if (isSerialising != 0) {
    return 1;
  }
  inst->windVector = {};
  return 1;
}
DETIP_NATIVE(sub_824156F0, meInstConstruct);

}  // namespace

// entitySceneControlPinataWindClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataWindClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = WindGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = NullDestruct;
    funcs.__objFunc.message = SceneControlMessageSlot;
    funcs.tick = kSceneControlTick;
    funcs.draw = NullDraw;
  });
}
DETIP_NATIVE(sub_82415658, entitySceneControlPinataWindClassFuncGet);

// entitySceneControlPinataWindInst_Serialise(stream, inst): the inst (176 bytes on the guest): windVector.
int32_t entitySceneControlPinataWindInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataWindInst_s* inst) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataWindInst_s));
  serialise::RWStructure(stream, &inst->windVector, "windVector", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  return 1;
}
DETIP_NATIVE(sub_82415760, entitySceneControlPinataWindInst_Serialise);

// The wind's getter handed to the class table and its serialiser to the serialise tree's node types (native only).
void entitySceneControlPinataWindInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataWind, entitySceneControlPinataWindClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataWind), serialise::SerialiseFuncOf<entitySceneControlPinataWindInst_s, entitySceneControlPinataWindInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol
