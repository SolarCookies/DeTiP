// pinataactor_body_preanim, native: the pinata body before the animation updates: the actor body's own update, its
// turn counter, its time control and its residency.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include "game/pinataactor/pinataactor_body/pinataactor_body_support.h"
#include "math/math_trig.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_mtx_b2.h"
#include "core/native.h"

namespace detip::native::pinataactor {

namespace {

constexpr uint32_t kFlagIdle = 1;  // the body flag a visitor sets every update

constexpr float kSecondsToDays = std::bit_cast<float>(0x37422E45u);    // 0x82161198, 1 / 86400
constexpr float kMinMoveFraction = std::bit_cast<float>(0x3E4CCCCDu);  // 0x820C92DC, 0.2
constexpr float kYawEpsilon = std::bit_cast<float>(0x3727C5ACu);       // 0x821613DC, 1e-5

}  // namespace

// _pinataactorBodyPreAnimUpdate(body, pad): the actor body's update and rotation blend, the turn counter against the
// actor's last inverse matrix, the time control ticked by the garden's time of day, the idle flag of a visitor, and
// its residency.
void _pinataactorBodyPreAnimUpdate(actor::actorBodyInst_s* body, pad::padInfo_s* pad) {
  pinataactorBodyInst_s* pinataBody = AsPinataBody(body);
  const ml::mlMtx44* mtxInv = avatar::avatarInstGetInvMtx(body->actor);
  actor::_actorBodyPreAnimUpdate(body, pad);
  actor::actorBodyRotationBlend(body);
  pinataactorBody_meUpdateTurnCounter(pinataBody, mtxInv);
  const pinata::pinataClockState_s* clock = garden::gardenMainGetClockState(PinataActorOf(body->actor.get())->juice.garden);
  support::supportPinataTimeCtrlTick(&pinataBody->timeCtrl, pinata::pinataClockStateGetSecondsOfDay(clock) * kSecondsToDays);
  if (pinataBody->flags[kFlagResident] == 0) {
    pinataactorBodyFlag(pinataBody, kFlagIdle) = 1;
  }
  pinataactorBodyUpdateResidency(pinataBody);
}
DETIP_NATIVE(sub_825033D8, _pinataactorBodyPreAnimUpdate);

// pinataactorBody_meUpdateTurnCounter(body, oldMtxInv): the yaw the actor turned since the last frame (the atan2 of its
// rotation against its old inverse matrix). A turn of a fifth of the body's turn speed or more in the same direction
// as before adds to the yaw and the timer (capped at 1), and the counter becomes the full turns made; otherwise the
// timer runs down and at 0 clears the yaw and the counter.
void pinataactorBody_meUpdateTurnCounter(pinataactorBodyInst_s* body, const ml::mlMtx44* oldMtxInv) {
  avatar::avatarInst_s* actor = ActorOfBody(body);
  const float dt = avatar::avatarInstGetTimerSecs(actor);
  ml::mlRot_s pyr;
  ml::mlMtx44 rotation;
  ml::mlMtx44 turned;
  avatar::avatarRotGetPYR(actor, &pyr);
  ml::mlMtxRotationPYR(&rotation, &pyr);
  d3dx::D3DXMatrixMultiply(&turned, oldMtxInv, &rotation);
  float x = turned.m[2][2];
  float y = turned.m[2][0];
  float yaw = 0.0f;
  bool hasTurn = true;
  if (y == 0.0f && x == 0.0f) {
    y = turned.m[1][0];
    x = turned.m[1][2];
    hasTurn = !(y == 0.0f && x == 0.0f);
  }
  if (hasTurn) {
    yaw = math::mathATan2(y, x);
  }
  // The turn speed of the blend set in use: the yaw axis's values of that set (the guest reads the blend values at
  // +852, 12 bytes each, at the set index plus 2, and their max).
  const actor::actorBodyRotationBlend_s& blend = body->actorBody._rotation.blend;
  const actor::actorBodyRotationBlendValues_s* values = &blend.values[0][0];
  const float minTurn = (values[blend.index + 2].max * dt) * kMinMoveFraction;
  bool counts = false;
  if (!(std::fabs(yaw) < minTurn)) {
    const float accumulated = body->turnYawAccumulator;
    if (!(accumulated < -kYawEpsilon) && !(accumulated > kYawEpsilon)) {
      counts = true;
    } else {
      const float yawSign = yaw >= 0.0f ? 1.0f : -1.0f;
      const float accumulatedSign = accumulated >= 0.0f ? 1.0f : -1.0f;
      counts = yawSign == accumulatedSign;
    }
  }
  if (counts) {
    const float timer = avatar::avatarInstGetTimerSecs(actor) + body->turnResetTimer;
    body->turnResetTimer = timer;
    const float total = yaw + body->turnYawAccumulator;
    const float turns = total * ml::kInverseTwoPi;
    body->turnYawAccumulator = total;
    body->turnResetTimer = std::min(timer, 1.0f);
    body->turnCounter = ml::fpu::ConvertToInt32TowardZero(static_cast<double>(std::fabs(turns)));
    return;
  }
  // The original tests the timer's word, so only a positive zero counts as run down.
  if (std::bit_cast<uint32_t>(body->turnResetTimer) == 0) {
    return;
  }
  const float left = body->turnResetTimer - avatar::avatarInstGetTimerSecs(actor);
  const float timer = std::max(left, 0.0f);
  body->turnResetTimer = timer;
  if (timer == 0.0f) {
    body->turnYawAccumulator = 0.0f;
    body->turnCounter = 0;
  }
}
DETIP_NATIVE(sub_82503478, pinataactorBody_meUpdateTurnCounter);

}  // namespace detip::native::pinataactor
