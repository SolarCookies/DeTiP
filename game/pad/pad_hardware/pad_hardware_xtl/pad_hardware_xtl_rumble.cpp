// pad_hardware_xtl_rumble, native: rumble effects playing in the world, each a pair of motor curves with an oscillation
// and a distance falloff, summed per port into the motor speeds platform::input sets.

#include <algorithm>
#include <cmath>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list.h"
#include "game/gl/gl.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pad/pad.h"
#include "game/scene/scene_access.h"
#include "math/math_trig.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_scalar.h"
#include "ml/ml_spline.h"
#include "ml/ml_vec_ops.h"
#include "platform/platform_input.h"

#pragma clang fp contract(off)

namespace detip::native::pad {

namespace {

constexpr float kMotorSpeedMax = 65535.0f;                              // 0x82161284
constexpr uint32_t kSplineKeys = 10;

// The inlined clamp to 0..1 by fsel (a NaN gives 0).
float ClampZeroOne(float value) {
  return std::min(std::max(0.0f, value), 1.0f);
}

// A motor's curve keys at t: the timeline, or the in and out fade.
float SplineAt(float t, const float* keys) {
  return ml::mlSplineCatmullRom(kSplineKeys, t, keys, 0);
}

}  // namespace

padHardwareRumbleWorkspace_s* padHardwareRumbleGetWorkspace() {
  static padHardwareRumbleWorkspace_s* const rumble = static_cast<padHardwareRumbleWorkspace_s*>(AllocateCleared(sizeof(padHardwareRumbleWorkspace_s)));
  return rumble;
}

// padHardwareRumbleReset() (name proposed): stops every effect and starts a new unit list. Without a list it only stops
// the motors and starts none.
void padHardwareRumbleReset() {
  padHardwareRumbleWorkspace_s& rumble = *padHardwareRumbleGetWorkspace();
  if (rumble.units == nullptr) {
    mePadHardwareRumbleEnd(1);
    return;
  }
  mePadHardwareRumbleEnd(1);
  if (rumble.units == nullptr) {
    rumble.units = ds::dsListAllocX(sizeof(meRumbleUnit_s), 8);
  }
}
DETIP_NATIVE(sub_822529F0, padHardwareRumbleReset);

// padHardwareRumbleTickAssets(): plays the effects one frame on, by the active scene's time (none while it is paused,
// or the rumble is). A finished effect closes its asset and leaves the list; the others add their power to their port,
// or to every port.
void padHardwareRumbleTickAssets() {
  app::appScene_s* const scene = app::appSceneGetActiveScene();
  padHardwareRumbleWorkspace_s& rumble = *padHardwareRumbleGetWorkspace();
  if (rumble.pause != 0 || rumble.units == nullptr || scene == nullptr) {
    return;
  }
  float secs = 0.0f;
  if (!(app::appSceneGetPauseSecs(scene) > 0.0f)) {
    secs = app::appSceneGetTickSecs(scene) * gl::glTickerGetWorkspace()->secs;
  }
  ds::dsList_s* const list = rumble.units;
  uint8_t* unitAddress = list->base;
  uint8_t* top = list->top;
  for (; unitAddress < top; unitAddress += sizeof(meRumbleUnit_s)) {
    meRumbleUnit_s* unit = reinterpret_cast<meRumbleUnit_s*>(unitAddress);
    if (unit->settings == nullptr) {
      continue;
    }
    unit->timePassed += secs;
    if (meRumbleTick(unit, secs) != 0) {
      asset::assetManCloseData(unit->settings);
      ds::dsListRemoveBlock(rumble.units, unit);
      unitAddress -= sizeof(meRumbleUnit_s);
      top -= sizeof(meRumbleUnit_s);
      continue;
    }
    const uint32_t pad = unit->padToApplyRumbleTo;
    if (pad >= kHardwarePads) {
      for (uint32_t port = 0; port < kHardwarePads; ++port) {
        meApplyRumbleToSpecificController(unit, static_cast<uint8_t>(port));
      }
    } else {
      meApplyRumbleToSpecificController(unit, static_cast<uint8_t>(pad));
    }
  }
}
DETIP_NATIVE(sub_82252A68, padHardwareRumbleTickAssets);

// padHardwareRumbleTickPad(port): a connected port's motors get the power its effects added up this frame (none while
// the rumble is paused), which is cleared for the next one, and the motor speeds are sent.
void padHardwareRumbleTickPad(uint32_t port) {
  padHardwareRumbleWorkspace_s& rumble = *padHardwareRumbleGetWorkspace();
  if ((padGetFlag(port) & padHardwareGetWorkspace()->status) == 0) {
    return;
  }
  meController_s& controller = rumble.controllers[port];
  if (controller.active != 0) {
    if (rumble.pause != 0) {
      controller.powerBass = 0.0f;
      controller.powerTreble = 0.0f;
    } else {
      controller.powerBass = controller.power[0];
      controller.powerTreble = controller.power[1];
    }
  }
  const float bass = controller.powerBass * kMotorSpeedMax;
  const float treble = controller.powerTreble * kMotorSpeedMax;
  controller.power[1] = 0.0f;
  controller.power[0] = 0.0f;
  controller.feedback.wLeftMotorSpeed = static_cast<uint16_t>(ml::fpu::ConvertToInt64TowardZero(bass));
  controller.feedback.wRightMotorSpeed = static_cast<uint16_t>(ml::fpu::ConvertToInt64TowardZero(treble));
  platform::input::SetPadRumble(port, controller.feedback.wLeftMotorSpeed, controller.feedback.wRightMotorSpeed);
}
DETIP_NATIVE(sub_82252BA0, padHardwareRumbleTickPad);

// padHardwareRumbleExecAsset(rumbleAid, wp, scale, pad, hasLocalSource, scene): starts the effect rumbleAid at wp on pad
// (4 and over for every port), scaled by scale clamped to 0..1. Nothing starts for a local effect without a local
// source, for a scene other than the one on screen, or with 16 effects playing; the asset is closed again in the last
// case only.
void padHardwareRumbleExecAsset(const uint8_t* rumbleAid, const ml::mlVec* wp, float scale, int32_t pad, uint32_t hasLocalSource, app::appScene_s* scene) {
  const dbPadRumble_s* const settings = static_cast<const dbPadRumble_s*>(asset::assetManOpen_821D1CD0(rumbleAid));
  if (settings == nullptr) {
    return;
  }
  if (settings->localEffect != 0 && hasLocalSource == 0) {
    return;
  }
  if (scene != app::appSceneGetDrawnScene()) {
    return;
  }
  padHardwareRumbleWorkspace_s& rumble = *padHardwareRumbleGetWorkspace();
  if (rumble.units == nullptr || rumble.units->listSize >= kRumbleUnitsMax) {
    asset::assetManCloseData(settings);
    return;
  }
  meRumbleUnit_s* unit = static_cast<meRumbleUnit_s*>(ds::dsListInsert(&rumble.units));
  if (unit == nullptr) {
    asset::assetManCloseData(settings);
    return;
  }
  unit->padToApplyRumbleTo = static_cast<uint32_t>(pad);
  unit->wp = *wp;
  unit->settings = settings;
  unit->scale = ClampZeroOne(scale);
  for (int m = 0; m < kRumbleMotors; ++m) {
    meMotor_s& motor = unit->motors[m];
    const dbPadRumble_Motor_s& curve = unit->settings->motors[m];
    const float min = curve.osc.min;
    motor.oscBase = (curve.osc.max - min) * 0.5f + min;
    motor.oscMod = (curve.osc.max - curve.osc.min) * 0.5f;
    motor.waveDistance = 0.0f;
    motor.oscAngle = curve.osc.phase;
    const dbPadRumble_s* now = unit->settings;
    const float power = SplineAt(0.0f / now->time, now->motors[m].timeLine);
    motor.power = ClampZeroOne(power);
    unit->timePassed = 0.0f;
  }
}
DETIP_NATIVE(sub_82252CD8, padHardwareRumbleExecAsset);

// meRumbleTick(unit, secs): the motors' timeline power at the effect's time, their oscillation and wave moved on by
// secs. 1 when both motors are past the effect's length.
int32_t meRumbleTick(meRumbleUnit_s* unit, float secs) {
  int finished = 0;
  for (int m = 0; m < kRumbleMotors; ++m) {
    const dbPadRumble_s* settings = unit->settings;
    const float time = unit->timePassed;
    const float length = settings->time;
    if (!(time < length)) {
      finished += 1;
      continue;
    }
    const float power = SplineAt(time / length, settings->motors[m].timeLine);
    meMotor_s& motor = unit->motors[m];
    motor.power = ClampZeroOne(power);
    const dbPadRumble_Motor_s& curve = settings->motors[m];
    const float rate = curve.osc.rate * ml::kDegreesToRadians;
    const float distance = motor.waveDistance;
    motor.oscAngle += rate * secs;
    motor.waveDistance = distance + curve.prim.speed * secs;
  }
  return finished == 2 ? 1 : 0;
}
DETIP_NATIVE(sub_82252EB0, meRumbleTick);

// meCalcDistanceLevel(unit, motor, settings, controller): unit's scale, faded by the controller's distance from the
// effect: 0 outside the band between waveDistance plus prim.innerRadius and plus prim.outerRadius, the in and out fade across it.
// Without a band the full scale.
float meCalcDistanceLevel(const meRumbleUnit_s* unit, const meMotor_s* motor, const dbPadRumble_Motor_s* settings, const meController_s* controller) {
  const float inner = settings->prim.innerRadius;
  if (inner == 0.0f && settings->prim.outerRadius == 0.0f) {
    return unit->scale * 1.0f;
  }
  const float outer = settings->prim.outerRadius;
  const float wave = motor->waveDistance;
  const float far = wave + outer;
  const float squared = DistanceSq(unit->wp, controller->wp);
  const float distance = std::sqrt(squared);
  if (distance > far || distance < wave + inner) {
    return unit->scale * 0.0f;
  }
  const float mapped = ml::mlMap(distance - wave, inner, outer, 1.0f, 0.0f);
  const float fade = SplineAt(mapped, settings->inOutFade);
  return unit->scale * ClampZeroOne(fade);
}
DETIP_NATIVE(sub_82252FA0, meCalcDistanceLevel);

// meApplyRumbleToSpecificController(unit, port): each motor's power, oscillated and faded by distance, raises the port's
// motor power for this frame if it is louder.
void meApplyRumbleToSpecificController(meRumbleUnit_s* unit, uint8_t port) {
  meController_s& controller = padHardwareRumbleGetWorkspace()->controllers[port];
  for (int m = 0; m < kRumbleMotors; ++m) {
    meMotor_s& motor = unit->motors[m];
    const float sine = math::mathSin(motor.oscAngle);
    const float oscillation = motor.oscBase + sine * motor.oscMod;
    const float level = meCalcDistanceLevel(unit, &motor, &unit->settings->motors[m], &controller);
    const float power = level * (motor.power * oscillation);
    controller.power[m] = std::max(controller.power[m], power);
  }
}
DETIP_NATIVE(sub_822530A8, meApplyRumbleToSpecificController);

// mePadHardwareRumbleEnd(freeList) (name proposed): closes every playing effect's asset, frees the unit list when asked,
// and stops every port's motors.
void mePadHardwareRumbleEnd(uint32_t freeList) {
  padHardwareRumbleWorkspace_s& rumble = *padHardwareRumbleGetWorkspace();
  if (rumble.units != nullptr) {
    ds::dsList_s* const list = rumble.units;
    uint8_t* const top = list->top;
    for (uint8_t* address = list->base; address < top; address += sizeof(meRumbleUnit_s)) {
      meRumbleUnit_s* unit = reinterpret_cast<meRumbleUnit_s*>(address);
      if (unit->settings != nullptr) {
        asset::assetManCloseData(unit->settings);
        unit->settings = nullptr;
      }
    }
    if (freeList != 0) {
      gl::glMemFree(rumble.units);
      rumble.units = nullptr;
    }
  }
  for (meController_s& controller : rumble.controllers) {
    controller.powerBass = 0.0f;
    controller.powerTreble = 0.0f;
  }
}
DETIP_NATIVE(sub_82253158, mePadHardwareRumbleEnd);

}  // namespace detip::native::pad
