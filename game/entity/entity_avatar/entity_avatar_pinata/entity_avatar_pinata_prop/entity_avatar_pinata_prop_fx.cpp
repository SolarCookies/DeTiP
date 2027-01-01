// entity_avatar_pinata_prop_fx, native: a garden prop's particle fx, locator emitters and sounds, and its vibration
// along its splines.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_prop/entity_avatar_pinata_prop_support.h"
#include "game/fx/fx.h"
#include "game/scene/scene_sfx.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_avatar.h"
#include "ml/ml_spline.h"

namespace detip::native::entity {

using namespace prop;

namespace {

constexpr uint32_t kFxLocator = 19;        // the locator the prop's emitters run from
constexpr int32_t kFxRetryFrames = 50;
constexpr int32_t kCalloutOn = 9;
constexpr int32_t kCalloutOff = 141;
constexpr uint32_t kSfxChannel = 4;        // the channel whose sound must be quiet first
constexpr uint32_t kRunTimeWpPyr = avatar::kRunTimeHasWp | avatar::kRunTimeHasPYR;
constexpr uint32_t kRunTimeWpPyrScale = kRunTimeWpPyr | avatar::kRunTimeHasScale;

// The prop's size as its effects are scaled: its model's scale times its own (both their z).
float EffectScale(const avatarInst_s* prop) {
  return prop->_model.scale.z * prop->scale.z;
}

// An emitter placed at a locator's position and turned by its rotation.
void PlaceAtLocator(fx::fxNextGenEmitter_s* emitter, const ml::mlVec& pos, const ml::mlRot_s& rot) {
  emitter->basePos = pos;
  emitter->rot = rot;
}

// Whether an asset id is empty (both its words 0).
bool IsEmptyAid(const uint8_t* aid) {
  uint32_t words[2];
  std::memcpy(words, aid, sizeof(words));
  return (words[0] | words[1]) == 0;
}

}  // namespace

// entityAvatarPinataProp_meStartParticleFx(prop): the emitter fx of the prop's mode (from its stats) started at its
// position, scaled by its size. The original reads the stats from guest address 0 on when there are none.
void entityAvatarPinataProp_meStartParticleFx(avatarInst_s* prop) {
  uint8_t aid[avatar::kAidSize];
  ml::mlVec pos;
  if (stats::statsAvatarPropGetEmitterAid(PropStats(prop), PropOf(prop)->mode, aid) == 0) {
    return;
  }
  avatar::avatarPosGet(prop, &pos);
  avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
  runTime->flags = kRunTimeWpPyr;
  runTime->pyr = {};
  runTime->wp = pos;
  runTime->scale = EffectScale(prop);
  runTime->flags = kRunTimeWpPyrScale;
  PropOf(prop)->fx.prop = fx::fxNextGenSceneExecAsset(&prop->scene->fxNextGen, aid, runTime);
}
DETIP_NATIVE(sub_82356D68, entityAvatarPinataProp_meStartParticleFx);

// entityAvatarPinataProp_meTickParticleFx(prop): the prop's fx moved to its position, and its locator emitters to its
// fx locator (both the same, when it has one).
void entityAvatarPinataProp_meTickParticleFx(avatarInst_s* prop) {
  entityAvatarPinataPropInst_s* part = PropOf(prop);
  ml::mlVec pos;
  ml::mlRot_s rot;
  if (part->fx.prop != kNoFx) {
    fx::fxNextGenEmitter_s* emitter = Emitter(prop, part->fx.prop);
    avatar::avatarPosGet(prop, &pos);
    emitter->basePos = pos;
  }
  if (part->fx.locator == kNoFx) {
    return;
  }
  Ptr<const db::dbLocatorUnit_s> found = nullptr;
  fx::fxNextGenEmitter_s* emitter = Emitter(prop, part->fx.locator);
  if (fx::fxNextGenAvatarGetLocator(prop, &pos, &rot, kFxLocator, &found) == 0) {
    return;
  }
  PlaceAtLocator(emitter, pos, rot);
  if (part->fx.locator2 == kNoFx) {
    return;
  }
  PlaceAtLocator(Emitter(prop, part->fx.locator2), pos, rot);
}
DETIP_NATIVE(sub_82356E38, entityAvatarPinataProp_meTickParticleFx);

// entityAvatarPinataProp_meStartSfx(prop): the turn on (mode 1) or turn off (mode 4) callout, unless the sound of its
// channel 4 is still playing.
void entityAvatarPinataProp_meStartSfx(avatarInst_s* prop) {
  if (scene::sceneSfxUnitIsActive(&prop->scene->sfx, &prop->_sfx.channelData[kSfxChannel].sfxUnit) != 0) {
    return;
  }
  int32_t callout;
  const int32_t mode = PropOf(prop)->mode;
  if (mode == kPropModeRising) {
    callout = kCalloutOn;
  } else if (mode == kPropModeDisappearing) {
    callout = kCalloutOff;
  } else {
    return;
  }
  CalloutExec(prop, callout);
}
DETIP_NATIVE(sub_82356F58, entityAvatarPinataProp_meStartSfx);

// entityAvatarPinataProp_meStartLocatorEmitter(prop): the stats' two locator emitters started at the prop's fx locator
// (19), scaled by its size, unless they run already; one that fails to start sets the retry wait to 50 frames. The
// original reads the stats from guest address 0 on when there are none.
void entityAvatarPinataProp_meStartLocatorEmitter(avatarInst_s* prop) {
  entityAvatarPinataPropInst_s* part = PropOf(prop);
  const StatsProp* stats = PropStats(prop);
  uint8_t aid[avatar::kAidSize];
  std::memcpy(aid, stats->locatorEmitterAid, sizeof(aid));
  if (IsEmptyAid(aid)) {
    return;
  }
  Ptr<const db::dbLocatorUnit_s> found = nullptr;
  ml::mlVec pos;
  ml::mlRot_s rot;
  if (fx::fxNextGenAvatarGetLocator(prop, &pos, &rot, kFxLocator, &found) == 0) {
    return;
  }
  fx::fxNextGenSceneWorkspace_s* fxScene = &prop->scene->fxNextGen;
  avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
  runTime->flags = kRunTimeWpPyr;
  runTime->wp = pos;
  runTime->pyr = rot;
  runTime->scale = EffectScale(prop);
  runTime->flags = kRunTimeWpPyrScale;
  if (part->fx.locator == kNoFx) {
    const int32_t handle = fx::fxNextGenSceneExecAsset(fxScene, aid, runTime);
    part->fx.locator = handle;
    if (handle == kNoFx) {
      part->fxRetryWait = kFxRetryFrames;
    }
  }
  if (part->fx.locator2 != kNoFx) {
    return;
  }
  std::memcpy(aid, stats->sparkEmitterAid, sizeof(aid));
  if (!IsEmptyAid(aid)) {
    part->fx.locator2 = fx::fxNextGenSceneExecAsset(fxScene, aid, runTime);
  }
  if (part->fx.locator2 == kNoFx) {
    part->fxRetryWait = kFxRetryFrames;
  }
}
DETIP_NATIVE(sub_8235A330, entityAvatarPinataProp_meStartLocatorEmitter);

// entityAvatarPinataProp_meStopLocatorEmitter(prop): both locator emitters left to die out and forgotten.
void entityAvatarPinataProp_meStopLocatorEmitter(avatarInst_s* prop) {
  entityAvatarPinataPropInst_s* part = PropOf(prop);
  for (int32_t* handle : {&part->fx.locator, &part->fx.locator2}) {
    if (*handle == kNoFx) {
      continue;
    }
    EndEmitter(prop, handle);
  }
}
DETIP_NATIVE(sub_8235A508, entityAvatarPinataProp_meStopLocatorEmitter);

// entityAvatarPinataProp_meVibrate(prop): the prop shaken about its rest position along its shake spline: the time
// through it picks an offset, scaled by the spline's size less one, put on x and z with the directions the prop keeps.
void entityAvatarPinataProp_meVibrate(avatarInst_s* prop) {
  entityAvatarPinataPropInst_s* part = PropOf(prop);
  const entityAvatarPinataPropPerimeterStone_s& stone = part->perimeterStone;
  const float* spline = stone.vibration;
  const int32_t dirX = stone.vibrateX;
  const int32_t dirZ = stone.vibrateZ;
  const float size = spline[kSplineScaleIndex];
  const float t = SplineTime(spline, part->timer);
  const float sample = ml::mlSplineCatmullRom(kSplineKeys, t, spline, 0);
  const float offset = sample * size - 1.0f;
  const float offsetX = dirX == 1 ? offset : -offset;
  const float offsetZ = dirZ == 1 ? offset : -offset;
  ml::mlVec pos{stone.initialWp.x + offsetX, stone.initialWp.y, stone.initialWp.z + offsetZ};
  avatar::avatarPosSet(prop, &pos);
}
DETIP_NATIVE(sub_82359DA8, entityAvatarPinataProp_meVibrate);

// entityAvatarPinataProp_meVibrateAndMove(prop): the prop moved along its move spline (the time through it picks an
// offset scaled by the spline's size less one): rising (mode 2, and fading out in mode 3) it goes from its rest
// position by its move and rise; shaking (mode 5) it moves about its rest position on x and z. In any other mode the
// original sets the position from its uninitialised local; natively the prop stays where it is.
void entityAvatarPinataProp_meVibrateAndMove(avatarInst_s* prop) {
  entityAvatarPinataPropInst_s* part = PropOf(prop);
  const entityAvatarPinataPropPerimeterStone_s& stone = part->perimeterStone;
  const float* spline = stone.moveSpline;
  const float length = spline[kSplineLengthIndex];
  const float size = spline[kSplineScaleIndex];
  const float t = SplineTime(spline, part->timer);
  const float sample = ml::mlSplineCatmullRom(kSplineKeys, t, spline, 0);
  const float offset = sample * size - 1.0f;
  const int32_t mode = part->mode;
  ml::mlVec pos;
  if (mode == 2 || mode == 3) {
    if (mode == 3) {
      support::supportPinataAvatarFadeOut(prop, part->timer, length);
    }
    const float rise = stone.initialWp.y + stone.moveRise;
    pos = {stone.initialWp.x + stone.dir.x * t, rise + offset, stone.initialWp.z + stone.dir.z * t};
  } else if (mode == 5) {
    const float offsetX = stone.vibrateX == 1 ? offset : -offset;
    const float offsetZ = stone.vibrateZ == 1 ? offset : -offset;
    pos = {stone.initialWp.x + offsetX, stone.initialWp.y + stone.moveRise * t, stone.initialWp.z + offsetZ};
  } else {
    avatar::avatarPosGet(prop, &pos);
  }
  avatar::avatarPosSet(prop, &pos);
}
DETIP_NATIVE(sub_82359C50, entityAvatarPinataProp_meVibrateAndMove);

}  // namespace detip::native::entity
