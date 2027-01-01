#pragma once

// entity_scenecontrol_pinata_houseinterior_bedroom, native: the pinata house interior bedroom scene controller's
// structures (the inside of a pinata house, its occupants copies of the house's residents). Field names come from
// entitySceneControlPinataHouseInteriorBedroomInst_Serialise; the occupants' looks are proposed from stage 1.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/cam/cam_types.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::cutscene {

struct cutsceneStackNode_s;

}  // namespace detip::native::cutscene

namespace detip::native::pad {

struct padInfo_s;

}  // namespace detip::native::pad

namespace detip::native::entity::scenecontrol {

// The occupant slots of a room.
inline constexpr uint32_t kBedroomOccupants = 5;

// A texture variant an occupant wears (136 bytes on the guest): what meLoadTextureVariant fills (the variant's data,
// the support module's), the texture override it put on the avatar and the asset data it opened.
struct entityScenePinataTextureVariant_s {
  uint8_t variant[128];
  Ptr<void> textureOverride;  // +128
  Ptr<void> data;             // +132
};

// entitySceneControlPinataHouseInteriorBedroomInst_s: a bedroom (1136 bytes on the guest).
struct entitySceneControlPinataHouseInteriorBedroomInst_s {
  scene::sceneControlObjInst_s base;
  int32_t currentAnimal;                                       // +0xA0 the pinata tag of the room
  cam::camVirt_s virtualCamera;                                // +0xA4
  Ptr<cutscene::cutsceneStackNode_s> roomCutsceneProps;             // +0x11C
  char modelAid[128];                                          // +0x120 the house owner's default model
  Ptr<avatar::avatarInst_s> houseAvatar;                       // +0x1A0
  Ptr<pad::padInfo_s> pad;                                     // +0x1A4
  Ptr<uint32_t> lullabyCue;                                    // +0x1A8 the house's tune, in its stats
  int32_t lullabyStreamRef;                                    // +0x1AC its entry of the stream stack, -1 for none
  Ptr<void> textureOverrides[kBedroomOccupants];               // +0x1B0 the occupants' label textures
  entityScenePinataTextureVariant_s textureVariants[kBedroomOccupants];  // +0x1C4
  uint8_t unknown_46C[4];
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityScenePinataTextureVariant_s) == 136);
static_assert(sizeof(entitySceneControlPinataHouseInteriorBedroomInst_s) == 1136 && offsetof(entitySceneControlPinataHouseInteriorBedroomInst_s, roomCutsceneProps) == 0x11C);
static_assert(offsetof(entitySceneControlPinataHouseInteriorBedroomInst_s, houseAvatar) == 0x1A0 && offsetof(entitySceneControlPinataHouseInteriorBedroomInst_s, textureOverrides) == 432 && offsetof(entitySceneControlPinataHouseInteriorBedroomInst_s, textureVariants) == 452);
#endif

}  // namespace detip::native::entity::scenecontrol
