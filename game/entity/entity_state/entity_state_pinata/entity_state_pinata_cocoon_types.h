#pragma once

// entity state pinata cocoon, native (stage 2): the cocoon state (class 104), an anim to stand state in which the
// pinata grows a cocoon accessory, scaled along a spline, until it breaks out or is broken out. Offsets from
// entityStatePinataCocoonInst_Serialise (82418ED8) and the cocoon functions; 360 bytes on the guest, its parameters the
// anim to stand state's 336 (meGetSize, 82417DA0).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_types.h"
#include "game/pinataactor/pinataactor_body_types.h"

namespace detip::native::entity {

// entityStatePinataCocoonMode_e.
inline constexpr int32_t kCocoonModeStart = 0;
inline constexpr int32_t kCocoonModeBuild = 1;
inline constexpr int32_t kCocoonModeWait = 2;
inline constexpr int32_t kCocoonModeGrow = 3;
inline constexpr int32_t kCocoonModeGrown = 4;
inline constexpr int32_t kCocoonModeBreakable = 5;
inline constexpr int32_t kCocoonModeBreak = 6;

// The cocoon's scale spline asset ("cocoongrowspline"): three catmull rom channels of 25 keys (100 bytes each), x, y and
// z. A raw record of the asset: the native loader fills it from the installed json.
inline constexpr uint32_t kCocoonSplineKeys = 25;

struct entityStatePinataCocoonScaleSpline_s {
  float x[kCocoonSplineKeys];
  float y[kCocoonSplineKeys];
  float z[kCocoonSplineKeys];
};

// entityStatePinataCocoonInst_s: the cocoon state (360 bytes on the guest).
struct entityStatePinataCocoonInst_s {
  entityStatePinataAnim2StandInst_s anim2Stand;               // +0x000 (232 bytes)
  int32_t mode;                                               // +0x0E8 entityStatePinataCocoonMode_e
  float growTime;                                             // +0x0EC
  float breakTime;                                            // +0x0F0
  float untilGrowTimer;                                       // +0x0F4
  float scaleTimer;                                           // +0x0F8
  uint32_t useBreakTimeOnly;                                  // +0x0FC
  int32_t replacementTag;                                     // +0x100 supportPinataTag_e the pinata turns into
  uint32_t lastSpadeActionValue;                              // +0x104 the select ability's state before the cocoon
  Ptr<entityStatePinataCocoonScaleSpline_s> scaleSpline;      // +0x108 the open spline asset
  uint32_t exitTransition;                                    // +0x10C
  support::supportAvatarTrail_s trailBuild;                   // +0x110 the trail of the cocoon being built
  support::supportAvatarTrail_s trailPerm;                    // +0x134 the trail of the finished cocoon
  uint32_t alertHandle;                                       // +0x158 a xui handle, -1 for none
  float untilCanBreakTimer;                                   // +0x15C
  float untilBreakTimer;                                      // +0x160
  uint32_t hasSentFirstCocoonAlert;                           // +0x164
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStatePinataCocoonInst_s) == 360 && offsetof(entityStatePinataCocoonInst_s, scaleSpline) == 0x108 && offsetof(entityStatePinataCocoonInst_s, trailPerm) == 0x134);
static_assert(offsetof(entityStatePinataCocoonInst_s, alertHandle) == 0x158 && offsetof(entityStatePinataCocoonInst_s, hasSentFirstCocoonAlert) == 0x164);
#endif

static_assert(sizeof(entityStatePinataCocoonScaleSpline_s) == 300);

}  // namespace detip::native::entity
