// support_pinata_actor_move, native: the settings a pinata's move controller takes through its set move data message
// (486): optional gravity, the move data scale and the velocity added to the position, and the speed a swimming pinata
// gets.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_body_types.h"
#include "game/avatar/avatar_types.h"
#include "game/obj/obj.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_actor_pending.h"
#include "game/support/support_pinata_actor_support.h"
#include "game/support/support_pinata_actor_types.h"
#include "ml/ml_scalar.h"

namespace detip::native::support {

using namespace pinata_actor;

namespace {

constexpr float kWaterLine = std::bit_cast<float>(0xC03CCCCDu);   // 0x821611F0, -2.95
constexpr float kWaterSpeed = std::bit_cast<float>(0x3F4CCCCDu);  // 0x8204CCD0, 0.8

constexpr uint32_t kMsgSetMoveData = 486;
constexpr uint32_t kKeep = 0xFFFFFFFFu;

// The message sent to the body's move controller, when it has one.
void SendToMove(actor::actorBodyInst_s* body, supportPinataActorMsgSetMoveData_s* msg) {
  actor::actorMoveInst_s* move = body->_move.controller;
  if (move != nullptr) {
    SendMsg(&move->__objectInstance, &msg->msg);
  }
}

}  // namespace

// supportPinataActorMoveSetOptionalGravity(body, enabled): the move controller told to use optional gravity or not.
void supportPinataActorMoveSetOptionalGravity(actor::actorBodyInst_s* body, uint32_t enabled) {
  supportPinataActorMsgSetMoveData_s msg;
  obj::objMsgInit(&msg.msg, kMsgSetMoveData);
  msg.optionalGravity = enabled;
  msg.addVelocityToPosition = kKeep;
  msg.addVelocityA = kKeep;
  msg.addVelocityB = kKeep;
  msg.moveDataScale = -1.0f;
  SendToMove(body, &msg);
}
DETIP_NATIVE(sub_82550F78, supportPinataActorMoveSetOptionalGravity);

// supportPinataActorMoveSetMoveDataScale(body, scale): the move controller's move data scaled by scale.
void supportPinataActorMoveSetMoveDataScale(actor::actorBodyInst_s* body, float scale) {
  supportPinataActorMsgSetMoveData_s msg;
  obj::objMsgInit(&msg.msg, kMsgSetMoveData);
  msg.moveDataScale = scale;
  msg.optionalGravity = kKeep;
  msg.addVelocityToPosition = kKeep;
  msg.addVelocityA = kKeep;
  msg.addVelocityB = kKeep;
  SendToMove(body, &msg);
}
DETIP_NATIVE(sub_82551000, supportPinataActorMoveSetMoveDataScale);

// supportPinataActorMoveSetAddVelocityToPosition(body, x, y, z): the move controller told whether to add its velocity
// to the position (x), with the two values that go with it.
void supportPinataActorMoveSetAddVelocityToPosition(actor::actorBodyInst_s* body, uint32_t x, uint32_t y, uint32_t z) {
  supportPinataActorMsgSetMoveData_s msg;
  obj::objMsgInit(&msg.msg, kMsgSetMoveData);
  msg.addVelocityToPosition = x;
  msg.addVelocityA = y;
  msg.optionalGravity = kKeep;
  msg.addVelocityB = z;
  msg.moveDataScale = -1.0f;
  SendToMove(body, &msg);
}
DETIP_NATIVE(sub_82551078, supportPinataActorMoveSetAddVelocityToPosition);

// supportPinataActorMoveAdjustForWater(body, speed): a swimming pinata's speed (under water, not grounded) adjusted by
// how deep it is: above its depth limit by the swim depth map, clamped to [-30, 0], else pushed up by its sink rate,
// clamped to [0, 30]; then the result times 0.8. Nonzero when it adjusted the speed.
uint32_t supportPinataActorMoveAdjustForWater(actor::actorBodyInst_s* body, float* speed) {
  const uint8_t grounded = Flag(PinataBody(body), kFlagGrounded);
  const float base = *speed;
  avatar::avatarInst_s* avatar = body->actor;
  if (grounded != 0 || body->_hit.water.isUnderWater == 0) {
    return 0;
  }
  const float step = avatar->_timer.secs;
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  const float depthLimit = body->_hit.water.hitDist * avatar->scale.y;
  const float depth = kWaterLine - pos.y;
  float adjusted = 0.0f;
  if (depth < depthLimit) {
    const float toHigh = body->_move.terminalVelocity * 0.5f;
    const float mapped = ml::mlMap(depth, 0.0f, depthLimit, toHigh, 0.0f);
    const float clamped = std::min(std::max(-30.0f, mapped), 0.0f);
    adjusted = base + clamped * step;
  } else {
    const float sink = avatar->_model.scale.z * avatar->_extent.animatedCylinder.radius;
    const float below = depth - depthLimit;
    const float rate = sink * avatar->scale.z;
    const float push = std::fabs(rate) * below * 10.0f;
    const float clamped = std::min(std::max(0.0f, push), 30.0f);
    adjusted = base + clamped * step;
  }
  *speed = adjusted * kWaterSpeed;
  return 1;
}
DETIP_NATIVE(sub_825510F0, supportPinataActorMoveAdjustForWater);

}  // namespace detip::native::support
