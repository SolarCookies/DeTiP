// support_pinata_avatar_squash, native: the squash effect of an avatar something heavy lands on: its height scaled
// down along the into, loop and out of core splines, the fx and callouts of each phase, and the original scale put back
// after.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/ml/ml_serialise.h"
#include "game/serialise/serialise.h"
#include "game/support/support_avatar/support_avatar.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_avatar_pending.h"
#include "game/support/support_pinata_avatar_support.h"
#include "ml/ml_spline.h"

namespace detip::native::support {

using namespace pinata_avatar;

namespace {

// The callouts the loop and out of core phases run unless the squash's owner sets others.
constexpr int32_t kLoopCalloutDefault = 140;
constexpr int32_t kOutCalloutDefault = 139;

// Below this height the squash plays no fx.
constexpr float kFxMinHeight = std::bit_cast<float>(0xC03CCCCDu);  // 0x821611F0, -2.95

// The current phase's duration as its timer.
void StartTimer(supportPinataAvatarSquashScaleEffect_s* squash) {
  squash->timer = squash->core->duration;
}

}  // namespace

// supportPinataAvatarSquashInitSquashEffect(avatar, squash, asset): the squash effect loaded from its asset (the
// record a native loader fills from the installed asset), the default callouts set and the avatar's scale kept as the
// original, then started.
void supportPinataAvatarSquashInitSquashEffect(avatar::avatarInst_s* avatar, supportPinataAvatarSquashScaleEffect_s* squash, const char* asset) {
  const auto* data = static_cast<const supportPinataAvatarSquashAsset_s*>(asset::assetManOpen(asset));
  squash->asset = *data;
  squash->loopCallout = kLoopCalloutDefault;
  squash->outCallout = kOutCalloutDefault;
  squash->originalScaleVec = avatar->scale;
  supportPinataAvatarSquash_meSetMode(avatar, squash, kSquashModeStart);
  asset::assetManCloseData(data);
}
DETIP_NATIVE(sub_82568BB0, supportPinataAvatarSquashInitSquashEffect);

// supportPinataAvatarSquashUpdateSquashEffect(avatar, squash): one tick of the squash: each phase applied until it
// ends, then the next. A squash whose squashing avatar went in the first three modes goes straight out of core.
// Nonzero once it is done.
uint32_t supportPinataAvatarSquashUpdateSquashEffect(avatar::avatarInst_s* avatar, supportPinataAvatarSquashScaleEffect_s* squash) {
  const int32_t mode = squash->mode;
  if ((mode == kSquashModeStart || mode == kSquashModeIntoCore || mode == kSquashModeLoopCore) && squash->squashingAvatar == nullptr) {
    supportPinataAvatarSquash_meSetMode(avatar, squash, kSquashModeOutOfCore);
    return 0;
  }
  supportPinataAvatarSquash_meSquashEffectGet(mode, squash);
  int32_t next = 0;
  switch (squash->mode) {
    case kSquashModeStart:
      next = kSquashModeIntoCore;
      break;
    case kSquashModeIntoCore:
    case kSquashModeLoopCore:
    case kSquashModeOutOfCore: {
      const int32_t current = squash->mode;
      supportPinataAvatarSquash_meSquashEffectApply(avatar, squash);
      if (supportPinataAvatarSquash_meSquashEffectIsAtEnd(avatar, squash) == 0) {
        return 0;
      }
      next = current + 1;
      break;
    }
    case kSquashModeDone:
      return 1;
    default:
      return 0;
  }
  supportPinataAvatarSquash_meSetMode(avatar, squash, next);
  return 0;
}
DETIP_NATIVE(sub_82568C50, supportPinataAvatarSquashUpdateSquashEffect);

// supportPinataAvatarSquashUndoSquash(squash, avatar): the avatar's original scale put back (and its position fixed on
// a diggable surface for it), the squash done.
void supportPinataAvatarSquashUndoSquash(supportPinataAvatarSquashScaleEffect_s* squash, avatar::avatarInst_s* avatar) {
  avatar::avatarScaleSetVec(avatar, &squash->originalScaleVec);
  supportPinataAvatarPosRePosOnDiggSurfByScaledVolume(avatar, squash->originalScaleVec.y);
  supportPinataAvatarSquash_meSetMode(avatar, squash, kSquashModeDone);
}
DETIP_NATIVE(sub_82568D88, supportPinataAvatarSquashUndoSquash);

// supportPinataAvatarSquash_meSetMode(avatar, squash, mode): the squash moved to a mode: starting clears its state,
// into core times the phase and plays the squash fx on the ground at the avatar's feet (unless it is below -2.95), loop
// and out of core time theirs and run their callouts, done lets the squashing avatar go.
void supportPinataAvatarSquash_meSetMode(avatar::avatarInst_s* avatar, supportPinataAvatarSquashScaleEffect_s* squash, int32_t mode) {
  squash->mode = mode;
  switch (mode) {
    case kSquashModeStart:
      squash->patchupTask = nullptr;
      squash->squashingAvatar = nullptr;
      break;
    case kSquashModeIntoCore: {
      supportPinataAvatarSquash_meSquashEffectGet(mode, squash);
      StartTimer(squash);
      ml::mlVec pos;
      avatar::avatarPosGet(avatar, &pos);
      if (!(pos.y > kFxMinHeight)) {
        break;
      }
      // The garden is the word at +0x97C of the avatar: its pinata avatar part's juice's garden.
      pos.y = supportPinataDiggableSurfaceGetSurfaceHeightAtAvatarWp(avatar, entity::avatar_support::PinataAvatarOf(avatar)->juice.garden);
      uint8_t aid[asset::kAidSize];
      asset::statsCommonGetStatsAidFromTag(squash->asset.fxName, aid);
      supportFxNextGenQuickPos(avatar->scene, aid, &pos);
      break;
    }
    case kSquashModeLoopCore:
    case kSquashModeOutOfCore: {
      supportPinataAvatarSquash_meSquashEffectGet(mode, squash);
      StartTimer(squash);
      const int32_t callout = mode == kSquashModeLoopCore ? squash->loopCallout : squash->outCallout;
      if (callout != 0) {
        avatar::avatarCalloutExec(&avatar->_callout, callout, nullptr, nullptr, avatar, avatar);
      }
      break;
    }
    case kSquashModeDone:
      squash->squashingAvatar = nullptr;
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_82568DE0, supportPinataAvatarSquash_meSetMode);

// supportPinataAvatarSquash_meSquashEffectApply(avatar, squash): the phase timer counted down and the avatar's height
// scaled by the phase's spline at the time passed (0 to 1, 1 for a phase without duration) times its core scale.
void supportPinataAvatarSquash_meSquashEffectApply(avatar::avatarInst_s* avatar, supportPinataAvatarSquashScaleEffect_s* squash) {
  if (HasBits(squash->timer)) {
    CountDown(&squash->timer, avatar->_timer.secs);
  }
  const supportPinataAvatarSquashCore_s* core = squash->core;
  const float duration = core->duration;
  float t = 1.0f;
  if (!(duration == 0.0f)) {
    const float passed = (squash->timer - duration) / -duration;
    t = passed > 1.0f ? 1.0f : std::max(0.0f, passed);
  }
  const float spline = ml::mlSplineCatmullRom(static_cast<uint32_t>(squash->numScaleYControlPoints), t, squash->scaleYControlPoints, 0);
  const float scaleY = spline * core->scale;
  squash->squashedScaleVec = squash->originalScaleVec;
  squash->squashedScaleVec.y = squash->originalScaleVec.y * scaleY;
  avatar::avatarScaleSetVec(avatar, &squash->squashedScaleVec);
  supportPinataAvatarPosRePosOnDiggSurfByScaledVolume(avatar, scaleY);
}
DETIP_NATIVE(sub_82568F40, supportPinataAvatarSquash_meSquashEffectApply);

// supportPinataAvatarSquash_meSquashEffectGet(mode, squash): the spline and core of a phase made current; 0 for a mode
// without one.
uint32_t supportPinataAvatarSquash_meSquashEffectGet(int32_t mode, supportPinataAvatarSquashScaleEffect_s* squash) {
  supportPinataAvatarSquashAsset_s& asset = squash->asset;
  const float* points = nullptr;
  int32_t count = 0;
  const supportPinataAvatarSquashCore_s* core = nullptr;
  switch (mode) {
    case kSquashModeIntoCore:
      points = asset.intoCorePoints;
      count = static_cast<int32_t>(kSquashIntoCorePoints);
      core = &asset.intoCore;
      break;
    case kSquashModeLoopCore:
      points = asset.loopCorePoints;
      count = static_cast<int32_t>(kSquashLoopCorePoints);
      core = &asset.loopCore;
      break;
    case kSquashModeOutOfCore:
      points = asset.outOfCorePoints;
      count = static_cast<int32_t>(kSquashOutOfCorePoints);
      core = &asset.outOfCore;
      break;
    default:
      return 0;
  }
  squash->scaleYControlPoints = points;
  squash->numScaleYControlPoints = count;
  squash->core = core;
  return 1;
}
DETIP_NATIVE(sub_82569018, supportPinataAvatarSquash_meSquashEffectGet);

// supportPinataAvatarSquash_meSquashEffectIsAtEnd(avatar, squash): nonzero when the phase's time is up; the loop phase
// also lasts while the squashing avatar still touches or overshadows the avatar, its timer starting again.
uint32_t supportPinataAvatarSquash_meSquashEffectIsAtEnd(avatar::avatarInst_s* avatar, supportPinataAvatarSquashScaleEffect_s* squash) {
  const float timer = squash->timer;
  if (squash->mode != kSquashModeLoopCore) {
    return !(timer > 0.0f) ? 1u : 0u;
  }
  if (timer > 0.0f) {
    return 0;
  }
  avatar::avatarInst_s* squashing = squash->squashingAvatar;
  if (supportAvatarVolumeAreSolidIntersectingOtherAvatar(avatar, squashing) == 0) {
    if (supportAvatarVolumeAreSolidOvershadowingOtherAvatar(avatar, squashing, 1.0f) == 0) {
      return 1;
    }
  }
  StartTimer(squash);
  return 0;
}
DETIP_NATIVE(sub_82569098, supportPinataAvatarSquash_meSquashEffectIsAtEnd);

// supportPinataAvatarSquashScaleEffect_Serialise(stream, squash): the squash effect: the three phases' control points
// (each saved under "name", as the original does) and cores by address, squashingAvatar, scaleYControlPoints,
// numScaleYControlPoints, core, mode (its result not kept), timer, originalScaleVec, squashedScaleVec.
int32_t supportPinataAvatarSquashScaleEffect_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarSquashScaleEffect_s* squash) {
  supportPinataAvatarSquashAsset_s& asset = squash->asset;
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(supportPinataAvatarSquashScaleEffect_s));
  serialise::serialiseStreamRW_AddressX(stream, asset.intoCorePoints, "name");
  serialise::serialiseStreamRW_AddressX(stream, asset.loopCorePoints, "name");
  serialise::serialiseStreamRW_AddressX(stream, asset.outOfCorePoints, "name");
  serialise::serialiseStreamRW_AddressX(stream, &asset.intoCore, "intoCore");
  serialise::serialiseStreamRW_AddressX(stream, &asset.loopCore, "loopCore");
  serialise::serialiseStreamRW_AddressX(stream, &asset.outOfCore, "outOfCore");
  serialise::RWPointer(stream, &squash->squashingAvatar, "squashingAvatar");
  serialise::RWPointer(stream, &squash->scaleYControlPoints, "scaleYControlPoints");
  serialise::RWInt(stream, &squash->numScaleYControlPoints, "numScaleYControlPoints");
  serialise::RWPointer(stream, &squash->core, "core");
  serialise::RWIntLeaveSuccess(stream, &squash->mode, "mode");
  serialise::RWFloat(stream, &squash->timer, "timer");
  serialise::RWStructure(stream, &squash->originalScaleVec, "originalScaleVec", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  serialise::RWStructure(stream, &squash->squashedScaleVec, "squashedScaleVec", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  return 1;
}
DETIP_NATIVE(sub_82569150, supportPinataAvatarSquashScaleEffect_Serialise);

}  // namespace detip::native::support
