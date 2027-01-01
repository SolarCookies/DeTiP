// actor_move_inst, native: a move controller: what moves a body after its animation (the anim's move delta, its
// velocity, gravity's limit), and its save.

#include <algorithm>
#include <cmath>

#include "game/actor/actor_body/actor_body_support.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_interp.h"
#include "ml/ml_rotate.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::actor {

namespace {

// The bob of a body moving without an anim delta: four keys over the stream's cycle whose values the speed sets (a
// file static of the original, IDA: unk_82BF74DC; its keys 0.1, 0.35, 0.6 and 0.85, its values 0 until set).
constexpr uint32_t kBobKeys = 4;

ml::mlInterpKey_s* BobTable() {
  static ml::mlInterpKey_s* table = [] {
    ml::mlInterpKey_s* keys = NewArray<ml::mlInterpKey_s>(kBobKeys);
    keys[0] = {0.1f, 0.0f};
    keys[1] = {0.35f, 0.0f};
    keys[2] = {0.6f, 0.0f};
    keys[3] = {0.85f, 0.0f};
    return keys;
  }();
  return table;
}

constexpr float kBobDepth = 0.449999988f;      // 0x82161838
constexpr float kBobCentre = 0.5f;             // 0x820CC70C
constexpr double kTwoPi = 6.2831854820251465;  // 0x821612B0, 2 pi as a float, widened

}  // namespace

// _actorMoveInstConstruct(move, params, fromStream): the controller's body from its parameters, unless it is read from
// a stream. Always succeeds.
int32_t _actorMoveInstConstruct(actorMoveInst_s* move, const actorMoveParams_s* params, int32_t fromStream) {
  if (fromStream == 0) {
    move->body = params->body;
  }
  return 1;
}
DETIP_NATIVE(sub_821BCDC0, _actorMoveInstConstruct);

// _actorMoveInstPreAnim(move, pad): the controller's clock advanced by the frame's time step.
void _actorMoveInstPreAnim(actorMoveInst_s* move, [[maybe_unused]] pad::padInfo_s* pad) {
  const actorBodyInst_s* body = move->body;
  const float step = avatar::avatarInstGetTimerSecs(body->actor);
  move->time += step;
}
DETIP_NATIVE(sub_821BCDE0, _actorMoveInstPreAnim);

// _actorMoveInstPostAnim(move): the body moved by its velocity over the time step (the fall limited to its maximum,
// which is stored back), plus the anim's move delta turned by the actor's rotation.
void _actorMoveInstPostAnim(actorMoveInst_s* move) {
  actorBodyInst_s* body = move->body;
  ml::mlVec* position = &body->position.wanted;
  avatar::avatarInst_s* avatar = body->actor;
  ml::mlVec moved = *position;
  ml::mlVec velocity = *avatar::avatarInstGetVelocity(avatar);
  const float step = avatar::avatarInstGetTimerSecs(avatar);
  const float maxFall = body->_move.terminalVelocity;
  if (velocity.y < maxFall) {
    velocity.y = maxFall;
    avatar::avatarVelocitySet(avatar, &velocity);
  }
  ml::mlVec delta;
  if (avatar::avatarAnimGetMoveDelta(avatar, &delta) != 0) {
    ml::mlRot_s rotation;
    avatar::avatarRotGetPYR(avatar, &rotation);
    ml::mlVecRotateByRotMtx(&delta, &rotation, &delta);
    moved += delta;
  }
  *position = moved + velocity * step;
}
DETIP_NATIVE(sub_821BCE00, _actorMoveInstPostAnim);

// _actorMoveInstPostAnimNew(move): as _actorMoveInstPostAnim, with the anim's move delta turned by the body's yaw (its
// whole turns dropped) and the vertical velocity added; without a delta, the body moved by its velocity scaled by a bob
// over the stream's cycle (deeper the slower it goes against its top speed). The delta is adjusted for the slope.
void _actorMoveInstPostAnimNew(actorMoveInst_s* move) {
  actorBodyInst_s* body = move->body;
  ml::mlVec* position = &body->position.wanted;
  avatar::avatarInst_s* avatar = body->actor;
  const ml::mlVec start = *position;
  ml::mlVec velocity = *avatar::avatarInstGetVelocity(avatar);
  const float maxFall = body->_move.terminalVelocity;
  if (velocity.y < maxFall) {
    velocity.y = maxFall;
    avatar::avatarVelocitySet(avatar, &velocity);
  }
  ml::mlVec moved;
  const float step = avatar::avatarInstGetTimerSecs(avatar);
  ml::mlVec delta;
  if (avatar::avatarAnimGetMoveDelta(avatar, &delta) != 0) {
    const float turns = body->_move.wantedDirection.y * ml::kInverseTwoPi;
    const float wholeTurns = static_cast<float>(ml::fpu::ConvertToInt64(turns));
    const float yaw = static_cast<float>((static_cast<double>(turns) - static_cast<double>(wholeTurns)) * kTwoPi);
    ml::mlVecRotateYaw(&moved, &delta, yaw);
    if (delta.z == 0.0f && delta.x == 0.0f) {
      moved += velocity * step;
    } else {
      moved.y += velocity.y * step;
    }
  } else {
    const avatar::avatarInst_s* actor = body->actor;
    const float topSpeed = body->_move.maxSpeedScalar * body->_move.maxSpeed;
    const float speed = LengthXZ(*avatar::avatarInstGetVelocity(actor));
    const float fraction = speed / topSpeed;
    const float capped = std::min(fraction, 1.0f);
    const float bob = kBobCentre - capped * kBobDepth;
    ml::mlInterpKey_s* table = BobTable();
    const float low = 1.0f - bob;
    table[0].value = low;
    const float high = bob + 1.0f;
    table[1].value = high;
    table[2].value = low;
    table[3].value = high;
    const float cycle = avatar::avatarAnimGetStreamCycle(avatar);
    const float scale = ml::mlInterpTable(cycle, table, kBobKeys, 1);
    moved = ml::mlVec{velocity.x * scale, velocity.y, velocity.z * scale} * step;
  }
  // a weak function pointer in the original, always set
  support::supportActorMoveAdjustDeltaForSlopeSimple(move, body, &moved);
  *position = start + moved;
}
DETIP_NATIVE(sub_821BCEE8, _actorMoveInstPostAnimNew);

// actorMoveInst_Serialise(stream, move): a move controller (112 bytes on the guest): body, time.
int32_t actorMoveInst_Serialise(serialise::serialiseStream_s* stream, actorMoveInst_s* move) {
  using namespace serialise;
  SetSize<actorMoveInst_s>(stream);
  RWPointer(stream, &move->body, "body");
  RWFloat(stream, &move->time, "time");
  return 1;
}
DETIP_NATIVE(sub_821BD0F8, actorMoveInst_Serialise);

}  // namespace detip::native::actor
