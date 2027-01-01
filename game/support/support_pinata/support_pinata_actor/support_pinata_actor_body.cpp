// support_pinata_actor_body, native: the pinata body's water test.

#include <cstdint>

#include "core/native.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_actor_pending.h"
#include "game/support/support_pinata_actor_support.h"

namespace detip::native::support {

using namespace pinata_actor;

namespace {

constexpr float kEnterWaterDepth = 2.0f;  // 0x820E6F80
constexpr float kLeaveWaterDepth = 0.5f;  // 0x820CC70C

// The body's hit results: the floor's (the first) and the water test's (the last).
constexpr uint32_t kHitFloor = 0;
constexpr uint32_t kHitWater = 2;

// The byte of the body's flag bits whose bit 1 says the floor below is solid ground.
constexpr uint32_t kFloorSolidByte = 5;
constexpr uint8_t kFloorSolidBit = 0x02;

}  // namespace

// supportPinataActorBodyTestForInWater(avatar, body): whether the pinata stands in water, kept in the body's water test
// (isUnderWater). The water must reach above the pinata's feet by a part of its height (twice its height to stay in,
// half of it to get in), and a floor below the water surface must not be solid ground.
void supportPinataActorBodyTestForInWater(avatar::avatarInst_s* avatar, actor::actorBodyInst_s* body) {
  const float height = body->actor->scale.y * body->height;
  const uint32_t wasInWater = body->_hit.water.isUnderWater;
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  uint32_t inWater = 0;
  const hit::HitResult_s& water = body->_hit.hitResults[kHitWater].result;
  const hit::HitResult_s& floor = body->_hit.hitResults[kHitFloor].result;
  if (water.isValid != 0 && floor.isValid != 0) {
    const float waterHeight = water.point.y;
    const float level = wasInWater != 0 ? height * kEnterWaterDepth + waterHeight : waterHeight - height * kLeaveWaterDepth;
    if (pos.y < level) {
      const float floorHeight = floor.point.y;
      if (!(floorHeight > waterHeight) || (body->_flag.bitArray.base[kFloorSolidByte] & kFloorSolidBit) == 0) {
        inWater = 1;
      }
    }
  }
  body->_hit.water.isUnderWater = inWater;
}
DETIP_NATIVE(sub_8254E620, supportPinataActorBodyTestForInWater);

}  // namespace detip::native::support
