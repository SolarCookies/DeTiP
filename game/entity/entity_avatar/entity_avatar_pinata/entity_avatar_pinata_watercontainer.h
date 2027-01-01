#pragma once

// entity_avatar_pinata_watercontainer, native: the water shown inside a container (the watering can, and the water the
// shop keepers hold), drawn through the stencil (entity_avatar_pinata_watercontainer.cpp).

#include <cstdint>

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::scene {
struct sceneObjDrawParams_s;
}  // namespace detip::native::scene

namespace detip::native::entity {

// entityAvatarPinataWaterContainerDraw(avatar, params, result, shopKeeper) (0x8237B4E8): the container drawn with its
// water, in the shop keepers' way when shopKeeper is set and the watering can's when not. Nonzero when it drew, the
// draws' answer in *result; 0 when the avatar is no water container in this pass, for its usual draw.
int32_t entityAvatarPinataWaterContainerDraw(avatar::avatarInst_s* avatar, const scene::sceneObjDrawParams_s* params, int32_t* result, uint32_t shopKeeper);

// The watering can's liquid shown in its opaque draw while this lives (native only). The can's liquid is in its model's
// opaque pass, behind the water switch's state 1. The original's container left the switch at that state in the model
// (its last draw's), so the next frame's opaque pass drew the liquid. Natively the container's switches stay in the
// thread's overlay, so the opaque draw opens one of its own. Nothing for other passes and avatars without water.
class WaterContainerLiquid {
 public:
  WaterContainerLiquid(const avatar::avatarInst_s* avatar, const scene::sceneObjDrawParams_s* params);
  ~WaterContainerLiquid();
  WaterContainerLiquid(const WaterContainerLiquid&) = delete;
  WaterContainerLiquid& operator=(const WaterContainerLiquid&) = delete;

 private:
  bool shown_ = false;
};

}  // namespace detip::native::entity
