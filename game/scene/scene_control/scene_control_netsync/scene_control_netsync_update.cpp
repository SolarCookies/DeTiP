// scene_control_netsync_update, native: the net sync message that updates a scene controller on the other box. It
// carries nothing but its pack's bits.

#include "game/scene/scene_control.h"

#include <cstddef>

#include "game/scene/scene_control_pending.h"
#include "core/native.h"

namespace detip::native::scene {

// _sceneControlNetSyncUpdateGetParamsSize(params): the size of the generic parameters alone (12 bytes): the game id and
// the version. The destroy message's parameters size too (the linker folded the two).
uint32_t _sceneControlNetSyncUpdateGetParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(offsetof(obj::objNetSyncCreateParams_s, size));
}
DETIP_NATIVE(sub_8225DC20, _sceneControlNetSyncUpdateGetParamsSize);

// _sceneControlNetSyncUpdatePack(obj, buffer, offset): *offset moved past the message.
void _sceneControlNetSyncUpdatePack([[maybe_unused]] obj::objInst_s* obj, [[maybe_unused]] uint8_t* buffer, uint32_t* offset) {
  *offset += net::netPackInstGetSizeInBits(net::netMainGetSceneControlUpdatePack());
}
DETIP_NATIVE(sub_8225DC28, _sceneControlNetSyncUpdatePack);

// _sceneControlNetSyncUpdateUnpack(obj, params, buffer, offset): *offset moved past the message.
void _sceneControlNetSyncUpdateUnpack([[maybe_unused]] obj::objInst_s* obj, [[maybe_unused]] obj::objNetSyncCreateParams_s* params, [[maybe_unused]] const uint8_t* buffer, uint32_t* offset) {
  *offset += net::netPackInstGetSizeInBits(net::netMainGetSceneControlUpdatePack());
}
DETIP_NATIVE(sub_8225DC48, _sceneControlNetSyncUpdateUnpack);

// _sceneControlNetSyncUpdateGetInitialSizeInBits(obj): the message's bits.
uint32_t _sceneControlNetSyncUpdateGetInitialSizeInBits([[maybe_unused]] const obj::objInst_s* obj) {
  return net::netPackInstGetSizeInBits(net::netMainGetSceneControlUpdatePack());
}
DETIP_NATIVE(sub_8225DC68, _sceneControlNetSyncUpdateGetInitialSizeInBits);

}  // namespace detip::native::scene
