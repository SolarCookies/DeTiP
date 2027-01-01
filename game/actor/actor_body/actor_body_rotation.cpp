// actor_body_rotation, native: a body's rotation: the actor's pitch, yaw and roll blended toward the wanted rotation,
// the blend values of each axis (a stack of sets), and the save of its rotation state.

#include "game/actor/actor_body/actor_body_support.h"
#include "game/anim/anim.h"
#include "game/ml/ml_angle.h"
#include "lib/anim/anim.h"
#include "core/native.h"

namespace detip::native::actor {

namespace {

constexpr float kDefaultBlendA = 0.558505356f;  // 0x821612FC
constexpr float kDefaultBlendB = 13.9626341f;   // 0x821612F8
constexpr float kDefaultBlendC = 10.0f;         // 0x8210A9F4

// The axes the anim's move data rotates itself (the move data's mask): bit 0 pitch, 1 yaw, 2 roll.
constexpr uint32_t kRelativePitch = 1;
constexpr uint32_t kRelativeYaw = 2;
constexpr uint32_t kRelativeRoll = 4;

// The structure type id of one axis's blend values.
constexpr uint32_t kNodeBlendValues = 4013;

// The blend values of axis (0 pitch, 1 yaw, 2 roll) in the set `set` sets after the current one: the values are one
// run of sets, axis after axis, and the current set index counts into it from each axis's first set. The original
// reads the index again for every value, and does not bound it: an index past the last set reaches the fields after
// the values, as the guest's does.
actorBodyRotationBlendValues_s* BlendValues(actorBodyInst_s* body, uint32_t axis, uint32_t set) {
  actorBodyRotationBlend_s* blend = &body->_rotation.blend;
  return &blend->values[0][0] + (blend->index + set + kBodyRotationBlendSets * axis);
}

// The current set of every axis given a, b and c.
void SetBlend(actorBodyInst_s* body, float a, float b, float c) {
  for (uint32_t axis = 0; axis < kBodyRotationAxes; ++axis) {
    BlendValues(body, axis, 0)->min = a;
    BlendValues(body, axis, 0)->max = b;
    BlendValues(body, axis, 0)->scaling = c;
  }
}

}  // namespace

// actorBodyRotationBlend(body): while the blend is active, the actor's pitch, yaw and roll blended toward the wanted
// rotation over the time step by each axis's current blend values (an axis the anim rotates itself keeps its own
// angle); the wanted rotation then cleared to the result.
void actorBodyRotationBlend(actorBodyInst_s* body) {
  avatar::avatarInst_s* avatar = body->actor;
  if (body->_rotation.blend.active == 0) {
    return;
  }
  ml::mlRot_s pyr;
  avatar::avatarRotGetPYR(avatar, &pyr);
  const anim::animMixer_s* mixer = avatar::avatarInstGetAnimMixer(avatar);
  float wantedPitch = body->_rotation.wantedRot.p;
  const float roll = pyr.r;
  const float yaw = pyr.y;
  float wantedYaw = body->_rotation.wantedRot.y;
  const float pitch = pyr.p;
  float wantedRoll = body->_rotation.wantedRot.r;
  if (mixer != nullptr) {
    const anim::animCtrl_s* ctrl = mixer->streamUnits[0].anCtrl;
    uint32_t relative = 0;
    if (ctrl != nullptr) {
      skeleton::skeletonMoveData* buffer = nullptr;
      anim::animGetMoveDataRelativeBuffer(&ctrl->state.header, &buffer);
      relative = buffer->mask;
    }
    if ((relative & 7) != 0) {
      if ((relative & kRelativePitch) != 0) {
        wantedPitch = pitch;
      }
      if ((relative & kRelativeYaw) != 0) {
        wantedYaw = yaw;
      }
      if ((relative & kRelativeRoll) != 0) {
        wantedRoll = roll;
      }
    }
  }
  const float step = avatar::avatarInstGetTimerSecs(avatar);
  const actorBodyRotationBlendValues_s* pitchSet = BlendValues(body, 0, 0);
  const actorBodyRotationBlendValues_s* yawSet = BlendValues(body, 1, 0);
  const actorBodyRotationBlendValues_s* rollSet = BlendValues(body, 2, 0);
  pyr.p = ml::mlAngleBlend(pitch, wantedPitch, pitchSet->min, pitchSet->max, pitchSet->scaling, step);
  pyr.y = ml::mlAngleBlend(yaw, wantedYaw, yawSet->min, yawSet->max, yawSet->scaling, step);
  pyr.r = ml::mlAngleBlend(roll, wantedRoll, rollSet->min, rollSet->max, rollSet->scaling, step);
  avatar::avatarRotSetPYR(avatar, &pyr);
  actorBodyInst_s* actorBody = BodyOf(avatar);
  if (actorBody != nullptr) {
    actorBodyRotationClearWantedRotation(actorBody);
  }
}
DETIP_NATIVE(sub_821A4628, actorBodyRotationBlend);

// actorBodyRotationClearWantedRotation(body): the wanted rotation (of the actor's body) set to the actor's rotation.
void actorBodyRotationClearWantedRotation(actorBodyInst_s* body) {
  avatar::avatarInst_s* avatar = body->actor;
  ml::mlRot_s pyr;
  avatar::avatarRotGetPYR(avatar, &pyr);
  actorBodyInst_s* actorBody = BodyOf(avatar);
  if (actorBody == nullptr) {
    return;
  }
  actorBody->_rotation.wantedRot = pyr;
}
DETIP_NATIVE(sub_821A47B8, actorBodyRotationClearWantedRotation);

// actorBodyRotationSetBlendDefaults(body): the current blend values of every axis the defaults.
void actorBodyRotationSetBlendDefaults(actorBodyInst_s* body) {
  SetBlend(body, kDefaultBlendA, kDefaultBlendB, kDefaultBlendC);
}
DETIP_NATIVE(sub_821A4810, actorBodyRotationSetBlendDefaults);

// actorBodyRotationSetBlendValues(body, first, b, c): the current blend values of every axis 0, b and c (the first
// value is not used).
void actorBodyRotationSetBlendValues(actorBodyInst_s* body, [[maybe_unused]] float first, float b, float c) {
  SetBlend(body, 0.0f, b, c);
}
DETIP_NATIVE(sub_821A4908, actorBodyRotationSetBlendValues);

// actorBodyRotationPushBlendValues(body, keep): a new set of blend values made current, a copy of the last one when
// keep is set, the defaults otherwise.
void actorBodyRotationPushBlendValues(actorBodyInst_s* body, uint32_t keep) {
  ++body->_rotation.blend.index;
  if (keep == 0) {
    actorBodyRotationSetBlendDefaults(body);
    return;
  }
  for (uint32_t axis = 0; axis < kBodyRotationAxes; ++axis) {
    const actorBodyRotationBlendValues_s* from = BlendValues(body, axis, static_cast<uint32_t>(-1));
    BlendValues(body, axis, 0)->min = from->min;
    from = BlendValues(body, axis, static_cast<uint32_t>(-1));
    BlendValues(body, axis, 0)->max = from->max;
    from = BlendValues(body, axis, static_cast<uint32_t>(-1));
    BlendValues(body, axis, 0)->scaling = from->scaling;
  }
}
DETIP_NATIVE(sub_821A49F0, actorBodyRotationPushBlendValues);

// actorBodyRotationSetWantedYaw(body, yaw): the wanted yaw, the wanted pitch and roll kept (or the actor's own without a
// body).
void actorBodyRotationSetWantedYaw(actorBodyInst_s* body, float yaw) {
  avatar::avatarInst_s* avatar = body->actor;
  float pitch;
  float roll;
  const actorBodyInst_s* actorBody = BodyOf(avatar);
  if (actorBody != nullptr) {
    pitch = actorBody->_rotation.wantedRot.p;
    roll = actorBody->_rotation.wantedRot.r;
  } else {
    ml::mlRot_s pyr;
    avatar::avatarRotGetPYR(avatar, &pyr);
    roll = pyr.r;
    pitch = pyr.p;
  }
  actorBodyInst_s* target = BodyOf(avatar);
  if (target != nullptr) {
    target->_rotation.wantedRot = {pitch, yaw, roll};
  }
}
DETIP_NATIVE(sub_821A4B28, actorBodyRotationSetWantedYaw);

// actorBodyRotationSetZeroWantedRotButKeepYaw(body): the wanted rotation only its yaw (the actor's own without a body).
void actorBodyRotationSetZeroWantedRotButKeepYaw(actorBodyInst_s* body) {
  avatar::avatarInst_s* avatar = body->actor;
  float yaw;
  const actorBodyInst_s* actorBody = BodyOf(avatar);
  if (actorBody != nullptr) {
    yaw = actorBody->_rotation.wantedRot.y;
  } else {
    ml::mlRot_s pyr;
    avatar::avatarRotGetPYR(avatar, &pyr);
    yaw = pyr.y;
  }
  actorBodyInst_s* target = BodyOf(avatar);
  if (target != nullptr) {
    target->_rotation.wantedRot = {0.0f, yaw, 0.0f};
  }
}
DETIP_NATIVE(sub_821A4BA0, actorBodyRotationSetZeroWantedRotButKeepYaw);

// actorBodyRotationBlendValues_Serialise(stream, values): one axis's blend values (12 bytes): limits (min, max),
// scaling.
int32_t actorBodyRotationBlendValues_Serialise(serialise::serialiseStream_s* stream, actorBodyRotationBlendValues_s* values) {
  using namespace serialise;
  SetSize<actorBodyRotationBlendValues_s>(stream);
  SerialiseSubStructure(stream, values, 8, "limits", [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, 8);
    RWFloat(stream, &values->min, "min");
    RWFloat(stream, &values->max, "max");
  });
  RWFloat(stream, &values->scaling, "scaling");
  return 1;
}
DETIP_NATIVE(sub_821A4C10, actorBodyRotationBlendValues_Serialise);

// actorBodyRotation_Serialise(stream, rotation): a body's rotation state (92 bytes): its blend (the blend values of the
// three axes, two sets each; the index; whether it is active) and the wanted rotation.
int32_t actorBodyRotation_Serialise(serialise::serialiseStream_s* stream, actorBodyRotation_s* rotation) {
  using namespace serialise;
  SetSize<actorBodyRotation_s>(stream);
  actorBodyRotationBlend_s* blend = &rotation->blend;
  SerialiseSubStructure(stream, blend, static_cast<uint32_t>(sizeof(actorBodyRotationBlend_s)), "blend", [&] {
    SetSize<actorBodyRotationBlend_s>(stream);
    for (uint32_t axis = 0; axis < kBodyRotationAxes; ++axis) {
      for (uint32_t set = 0; set < kBodyRotationBlendSets; ++set) {
        SerialiseMember(stream, &blend->values[axis][set], "values", kNodeBlendValues, 1, actorBodyRotationBlendValues_Serialise);
      }
    }
    RWInt(stream, &blend->index, "index");
    RWBool(stream, &blend->active, "active");
  });
  SerialiseMember(stream, &rotation->wantedRot, "wantedRot", ml::kTypeIdRot, 1, ml::mlRot_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821A4DD8, actorBodyRotation_Serialise);

}  // namespace detip::native::actor
