// scene_control_netsync_destroy, native: the net sync message that destroys a scene controller on the other box. It
// carries nothing but its pack's bits.

#include "game/scene/scene_control.h"

#include "game/obj/obj.h"
#include "game/scene/scene_control_pending.h"
#include "core/native.h"

namespace detip::native::scene {

// _sceneControlNetSyncDestroyPack(obj, buffer, offset): *offset moved past the message.
void _sceneControlNetSyncDestroyPack([[maybe_unused]] obj::objInst_s* obj, [[maybe_unused]] uint8_t* buffer, uint32_t* offset) {
  *offset += net::netPackInstGetSizeInBits(net::netMainGetSceneControlDestroyPack());
}
DETIP_NATIVE(sub_8225DB88, _sceneControlNetSyncDestroyPack);

// _sceneControlNetSyncDestroyUnpack(obj, params, buffer, offset): *offset moved past the message.
void _sceneControlNetSyncDestroyUnpack([[maybe_unused]] obj::objInst_s* obj, [[maybe_unused]] obj::objNetSyncCreateParams_s* params, [[maybe_unused]] const uint8_t* buffer, uint32_t* offset) {
  *offset += net::netPackInstGetSizeInBits(net::netMainGetSceneControlDestroyPack());
}
DETIP_NATIVE(sub_8225DBA8, _sceneControlNetSyncDestroyUnpack);

// _sceneControlNetSyncDestroyExecute(obj, params): the controller taken out of its scene, or deleted without one.
// Returns obj.
obj::objInst_s* _sceneControlNetSyncDestroyExecute(obj::objInst_s* obj, [[maybe_unused]] obj::objNetSyncCreateParams_s* params) {
  sceneControlObjInst_s* const controller = reinterpret_cast<sceneControlObjInst_s*>(obj);
  if (controller->scene != nullptr) {
    sceneControlRemoveInst(controller);
  } else {
    obj::objFactoryDeleteInst(obj);
  }
  return obj;
}
DETIP_NATIVE(sub_8225DBC8, _sceneControlNetSyncDestroyExecute);

// _sceneControlNetSyncDestroyGetInitialSizeInBits(obj): the message's bits.
uint32_t _sceneControlNetSyncDestroyGetInitialSizeInBits([[maybe_unused]] const obj::objInst_s* obj) {
  return net::netPackInstGetSizeInBits(net::netMainGetSceneControlDestroyPack());
}
DETIP_NATIVE(sub_8225DC10, _sceneControlNetSyncDestroyGetInitialSizeInBits);

}  // namespace detip::native::scene
