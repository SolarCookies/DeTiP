// support_avatar_trail, native: the emitters an avatar's trail callouts make, kept and released; and, placed here by the
// retail link order, the turning circle of a walking or running pinata, which its path object steers by.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/anim/anim_types.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_callout/avatar_callout_support.h"
#include "game/support/support_avatar/support_avatar.h"
#include "game/support/support_avatar/support_avatar_support.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

using namespace avatar_support;

// supportAvatarTrailRelease(actor, trail): every emitter ref of the trail released, and the count cleared. The count is
// read again after each release, as the original does.
void supportAvatarTrailRelease(avatar::avatarInst_s* actor, supportAvatarTrail_s* trail) {
  supportAvatarTrailLayout_s* layout = AsAvatarTrailLayout(trail);
  for (int32_t i = 0; i < layout->count; ++i) {
    avatar::avatarEmitterReleaseFromRef(actor, layout->refs[i]);
  }
  layout->count = 0;
}
DETIP_NATIVE(sub_8228A1F8, supportAvatarTrailRelease);

namespace {

// Pinatas (pinata tag 44) play their walk or run anim on stream 0 of their mixer.
constexpr int32_t kTagPinata = 44;
constexpr float kTurnScale = 1.1f;    // 0x8212E10C
constexpr float kRadiusScale = 1.2f;  // 0x821611E8

}  // namespace

// supportAvatarGetMoveTurnRadius(avatar, radius): while a pinata walks or runs (its stream 0 plays an anim whose label
// holds "walk" or "run"), radius set to 1.2 times the distance its anim moves it, when that is beyond its turning reach
// (its body's turning radius times 1.1 plus 2, times the body's actor's scale, at least 2).
void supportAvatarGetMoveTurnRadius(avatar::avatarInst_s* avatar, float* radius) {
  if (avatar->_pinata.tag != kTagPinata) {
    return;
  }
  const anim::animMixer_s* mixer = avatar->_anim.mixer;
  if (mixer == nullptr) {
    return;
  }
  const anim::animMixerStreamUnit_s& stream = mixer->streamUnits[0];
  const char* name = stream.anCtrl != nullptr ? stream.dataPtr->label : nullptr;
  if (name == nullptr) {
    return;
  }
  const entity::entityBodyPinataInst_s* body = PinataBodyOf(avatar);
  if (std::strstr(name, "walk") == nullptr && std::strstr(name, "run") == nullptr) {
    return;
  }
  ml::mlVec delta;
  if (avatar::avatarAnimGetTotalMoveDeltaForStream(avatar, 0, &delta) == 0) {
    return;
  }
  const float reachScale = body->_turningCircle.currentRadius * kTurnScale + 2.0f;
  const float reach = reachScale * body->pinataBody.actorBody.actor->scale.z;
  const float moved = Length(delta);
  const float least = std::max(2.0f, reach);
  if (!(least < moved)) {
    return;
  }
  *radius = moved * kRadiusScale;
}
DETIP_NATIVE(sub_8228A0F0, supportAvatarGetMoveTurnRadius);

namespace {

// The most emitters a trail keeps.
constexpr int32_t kMaxEmitters = static_cast<int32_t>(kAvatarTrailEmitters);

// An emitter (or sound handle) the callout made added to the trail.
void KeepEmitter(supportAvatarTrailLayout_s* trail, uint32_t emitter) {
  trail->refs[trail->count] = emitter;
  ++trail->count;
}

}  // namespace

// meCreateEmittersCalloutCallback(record, runTime, inst, other): a trail callout run while the trail (which rides in
// the callout's other avatar argument) has room, fewer than 8: a sound and effect, or an emitter on a joint, at a
// locator or from volumes (as avatarCalloutExecOnce makes them), each one made kept in the trail; any other type runs
// the avatar's default callout with the trail as its other avatar.
void meCreateEmittersCalloutCallback(const db::dbCallout_CommonAndSize_s* record, avatar::dbOpCodeRunTime_s* runTime, avatar::avatarInst_s* inst, avatar::avatarInst_s* other) {
  auto* trail = reinterpret_cast<supportAvatarTrailLayout_s*>(other);
  if (trail->count >= kMaxEmitters) {
    return;
  }
  const db::dbCallout_s* callout = db::dbCalloutRecord(record);
  uint32_t made = 0;
  switch (record->calloutDb) {
    case db::kCalloutSfxParticle: {
      uint32_t handle = 0;
      avatar::meExecSfx(record, runTime, inst, &handle);
      made = handle;
      break;
    }
    case db::kCalloutAttachedEmitter: {
      const db::dbCalloutExtra_AttachedEmitter_s& emitter = callout->extra.attachedEmitter;
      const int32_t joint = emitter.attachToJoint != 0 ? static_cast<int16_t>(emitter.jointRef) : -1;
      made = avatar::avatarEmitterInsertFromAidLocator(inst, emitter.emitterAid, joint, emitter.flags, runTime, emitter.scale);
      break;
    }
    case db::kCalloutAttachedEmitterLocator: {
      const db::dbCalloutExtra_AttachedEmitterLocator_s& emitter = callout->extra.attachedEmitterLocator;
      made = avatar::avatarCalloutExecAttachedEmitter(inst, emitter.emitterAid, static_cast<uint32_t>(emitter.locatorId) & 0xFFFFu, emitter.flags, runTime);
      break;
    }
    case db::kCalloutAttachedEmitterVolumes: {
      const db::dbCalloutExtra_AttachedEmitterVolumes_s& emitter = callout->extra.attachedEmitterVolumes;
      const uint32_t volumes = emitter.useAllVolumes != 0 ? 0xFFFFFFFFu : emitter.volMask;
      made = avatar::avatarEmitterInsertFromAidVolumes(inst, emitter.emitterAid, volumes, emitter.flags, runTime);
      break;
    }
    default:
      avatar::avatarCalloutExecOnce(record, runTime, inst, other);
      return;
  }
  if (made != 0) {
    KeepEmitter(trail, made);
  }
}
DETIP_NATIVE(sub_8228A250, meCreateEmittersCalloutCallback);

}  // namespace detip::native::support
