// entity_scenecontrol_pinata_play, native: the pinata play scene controller, whose constructor always fails, and the
// profile shop load controller's class table.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_misc_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_play.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"

namespace detip::native::entity::scenecontrol {

namespace {

// The play class's constructor slot: IngameAlertCharacter__Null (0x825CE718), a shared function of the ui that does
// nothing and answers 0, so a play controller is never made. Stands for no function of this module.
int32_t NullConstruct([[maybe_unused]] obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  return 0;
}

// The profile shop load class's constructor and tick slots, over the functions of another file of this module.
int32_t ProfileShopLoadConstruct(obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  return entitySceneControlPinataProfileShopLoad_meInstConstruct(reinterpret_cast<entitySceneControlPinataProfileShopLoadInst_s*>(inst));
}

void ProfileShopLoadTick(scene::sceneControlObjInst_s* inst) {
  entitySceneControlPinataProfileShopLoad_meEnterShop(reinterpret_cast<entitySceneControlPinataProfileShopLoadInst_s*>(inst));
}

}  // namespace

// meGetSize(sizeInfo): an instance and its parameters (160 and 216 bytes on the guest).
void entitySceneControlPinataPlay_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<entitySceneControlPinataPlayInst_s, entitySceneControlPinataPlayParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_823F6880, entitySceneControlPinataPlay_meGetSize);

// entitySceneControlPinataPlayClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own (no destructor, message or tick of its own).
obj::objFunc_s* entitySceneControlPinataPlayClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = entitySceneControlPinataPlay_meGetSize;
    funcs.__objFunc.constructor = NullConstruct;
    funcs.__objFunc.destructor = NullDestruct;
    funcs.__objFunc.message = NullMessage;
    funcs.tick = NullTick;
  });
}
DETIP_NATIVE(sub_823F6898, entitySceneControlPinataPlayClassFuncGet);

// entitySceneControlPinataProfileShopLoad_meGetSize(sizeInfo): an instance and its parameters (168 and 208 bytes on
// the guest).
void entitySceneControlPinataProfileShopLoad_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<entitySceneControlPinataProfileShopLoadInst_s, scene::sceneControlObjParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_823F6920, entitySceneControlPinataProfileShopLoad_meGetSize);

// entitySceneControlPinataProfileShopLoadClassFuncGet(): the profile shop load class table, filled on the first call:
// the scene controller's functions, then the class's own (its constructor and its tick, which enters the shop).
obj::objFunc_s* entitySceneControlPinataProfileShopLoadClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = entitySceneControlPinataProfileShopLoad_meGetSize;
    funcs.__objFunc.constructor = ProfileShopLoadConstruct;
    funcs.__objFunc.destructor = NullDestruct;
    funcs.__objFunc.message = SceneControlMessageSlot;
    funcs.tick = ProfileShopLoadTick;
  });
}
DETIP_NATIVE(sub_823F6938, entitySceneControlPinataProfileShopLoadClassFuncGet);

void entitySceneControlPinataPlayInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataPlay, entitySceneControlPinataPlayClassFuncGet);
  obj::objDefSetClassFuncGet(kDefIdPinataProfileShopLoad, entitySceneControlPinataProfileShopLoadClassFuncGet);
}

}  // namespace detip::native::entity::scenecontrol
