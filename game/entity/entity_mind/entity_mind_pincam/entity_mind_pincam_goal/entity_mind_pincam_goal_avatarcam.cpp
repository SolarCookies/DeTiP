// entity_mind_pincam_goal_avatarcam, native: the pincam mind's camera goals (the focal actor, head, bounded, totem,
// fight, follow, static, sweep, couch and shot cameras) and the tending of the camera's values towards their wanted
// ones.

#include "game/entity/entity_mind/entity_mind_pincam/entity_mind_pincam_goal/entity_mind_pincam_goal_avatarcam.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_body.h"
#include "game/app/app_frame_rate.h"
#include "game/avatar/avatar.h"
#include "game/cam/cam.h"
#include "game/cursor/cursor_types.h"
#include "game/db/db.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types.h"
#include "game/entity/entity_body/entity_body_pincam_support.h"
#include "game/entity/entity_mind/entity_mind_pincam_pending.h"
#include "game/light/light.h"
#include "game/light/light_types.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_region.h"
#include "game/scene/scene_types.h"
#include "math/math_trig.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_rotate.h"
#include "ml/ml_rsqrt.h"
#include "ml/ml_spline.h"
#include "ml/ml_vec_b1.h"
#include "ml/ml_vec_b3.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"

namespace detip::native::entity {

namespace {

namespace fpu = ml::fpu;
using ml::mlVec;

// The goal statuses the camera goals answer.
constexpr uint32_t kGoalProcessing = 1;
constexpr uint32_t kGoalFailed = 5;

// Angles: turns and degrees (mlAngleSub, mlAngleMod2PI and mlAngleMod360, inlined).
constexpr double kTwoPi = std::bit_cast<double>(UINT64_C(0x401921FB60000000));          // 0x821612B0
constexpr double kAlmostHalf = std::bit_cast<double>(UINT64_C(0x3FDFFFFFF543388F));     // 0x821611A0: 0.49999999
constexpr double kInverse360 = std::bit_cast<double>(UINT64_C(0x3F66C16C16C16C17));     // 0x821612A8
constexpr double kFullCircleDegrees = 360.0;                                             // 0x821612A0
constexpr float kFullCircle = 360.0f;                                                    // 0x82161460
constexpr float kHalfCircle = 180.0f;                                                    // 0x82161498
constexpr float kDegreesPerRadian = std::bit_cast<float>(0x42652EE0u);                   // 0x821614C4
constexpr float kQuarterTurnDegrees = 90.0f;                                             // 0x82133594

// The shot's ease (a quadratic in, a straight middle and a quadratic out over a quarter of the time each end).
constexpr float kEaseQuarter = 0.25f;                                // 0x8212F904
constexpr float kEaseThreeQuarters = 0.75f;                          // 0x8212BF74
constexpr float kEaseCurve = std::bit_cast<float>(0x40AAAAABu);      // 16 / 3 (0x820B3C00)
constexpr float kEaseSlope = std::bit_cast<float>(0x3FAAAAABu);      // 4 / 3 (0x821612E8)
constexpr float kEaseSixth = std::bit_cast<float>(0x3E2AAAABu);      // 1 / 6 (0x821611DC)
constexpr float kEaseTwoThirds = std::bit_cast<float>(0x3F2AAAABu);  // 2 / 3 (0x82161714)

constexpr float kCameraHitRadius = 6.0f;  // 0x821319B0
constexpr uint32_t kCameraHitMask = 0xFFFFFFFFu;

constexpr float kTargetHeightShare = std::bit_cast<float>(0x3F19999Au);  // 0.6 (0x820CC430): where on the target to look
constexpr float kLevelPitch = 0.0f;                                      // 0x8215C724

// The ground probe: from 50 above the camera down to the height 0, through the triangles of surface 0x80000.
constexpr float kProbeAbove = 50.0f;  // 0x820E74EC
constexpr float kProbeBottom = 0.0f;  // 0x8215C724
constexpr uint32_t kTriHitMask = 0x80000;

// The joint refs of a pinata's head (avatarAnimJointGetPositionFromRef): the two eyes, the head and the neck.
constexpr uint32_t kJointEyeLeft = 7;
constexpr uint32_t kJointEyeRight = 6;
constexpr uint32_t kJointHead = 4;
constexpr uint32_t kJointNeck = 3;
constexpr mlVec kForwardZ{0.0f, 0.0f, 1.0f};                         // 0x820EB790: the default direction

// The head camera.
constexpr float kHeadCamArriveDistance = 5.0f;                             // 0x820E6E90
constexpr float kHeadCamArrivedBlend = std::bit_cast<float>(0x3E4CCCCDu);  // 0.2 (0x820C92DC)
constexpr float kHeadCamBlendStep = std::bit_cast<float>(0x3D4CCCCDu);     // 0.05 (0x820CC434)

// The fight camera.
constexpr float kFightCamShare = 1.0f / 32.0f;  // of the gap to its wanted shot, closed each console frame

// The widest screen a shot of two avatars is framed for.
constexpr float kWidestFraming = 16.0f / 9.0f;

// The fixed and follow cameras.
constexpr float kFixedLookDistance = 50.0f;                         // 0x820E74EC
constexpr float kSettledBelow = std::bit_cast<float>(0xBC23D70Au);  // -0.01 (0x82161184)
constexpr float kSettledAbove = std::bit_cast<float>(0x3C23D70Au);  // 0.01 (0x820E62A4)

// The focal actor camera.
constexpr float kLowestCameraHeight = 10.0f;   // 0x8210A9F4
constexpr float kNoFieldOfView = -1.0f;        // 0x820F5ABC
constexpr float kNoBlend = -1.0f;              // 0x820F5ABC
constexpr float kLensTendRate = 10.0f;         // 0x8210A9F4: degrees per second of DeltaTick
constexpr float kRegionCameraHeight = 500.0f;  // 0x82161768
constexpr uint32_t kAvatarCamSampleCount = 64;
constexpr uint32_t kTagClassRegion = 3;        // a target of this tag class is looked down on from above
constexpr uint32_t kRegionKind = 3;
constexpr uint32_t kAspectViewport = 3;        // camVirt_Aspect_e: the display's own

// The default focal length of each camVirt_Aspect_e but the viewport's (g_camVirtAspectLenses +8, 0x82BF17B4: constant
// data, as game/cam keeps it).
constexpr float kAspectFocalLengths[3] = {std::bit_cast<float>(0x416EE3E8u), std::bit_cast<float>(0x41B86FF5u), std::bit_cast<float>(0x41B86FF5u)};

// The totem camera.
constexpr uint32_t kTotemSampleCount = 8;
constexpr float kTotemLookShare = std::bit_cast<float>(0x3F19999Au);     // 0.6 (0x820CC430)
constexpr float kTotemLeastDistance = 50.0f;                             // 0x820E74EC
constexpr float kTotemHighAngle = std::bit_cast<float>(0x3F490FDBu);     // pi / 4 (0x821613E4)
constexpr float kTotemArrivedBelow = std::bit_cast<float>(0xBDCCCCCDu);  // -0.1 (0x821614C8)
constexpr float kTotemArrivedAbove = std::bit_cast<float>(0x3DCCCCCDu);  // 0.1 (0x8215C720)
constexpr uint32_t kMsgTotemCamArrived = 662;

// The bounded camera.
constexpr uint32_t kBoundedSampleCount = 32;
constexpr float kBoundedStandOff = 1.5f;   // 0x820F5AA8: radii back from the totem
constexpr float kBoundedHighest = 100.0f;  // 0x8215C72C

// The sweep camera.
constexpr float kSweepRise = 30.0f;                                   // 0x820E74F4
constexpr float kSweepTwo = 2.0f;                                     // 0x820E6F80
constexpr float kSweepThree = 3.0f;                                   // 0x8212B3DC
constexpr float kSweepWaitSpeed = std::bit_cast<float>(0xBD4CCCCDu);  // -0.05 (0x82161888)
constexpr uint32_t kMsgSweepCam = 663;

// The couch camera.
constexpr float kFitWidthShare = std::bit_cast<float>(0x3F666666u);     // 0.9 (0x82048198)
constexpr float kFocusSpread = std::bit_cast<float>(0x40000000u);       // 2 (0x820E6F80): the focuses are this many radii apart
constexpr float kFocusMovedBelow = std::bit_cast<float>(0xBDCCCCCDu);   // -0.1 (0x821614C8)
constexpr float kFocusMovedAbove = std::bit_cast<float>(0x3DCCCCCDu);   // 0.1 (0x8215C720)
constexpr float kCouchRadiusShare = std::bit_cast<float>(0x3E800000u);  // 0.25 (0x8212F904) of the cursor's reach
constexpr float kCouchLookAbove = std::bit_cast<float>(0x40A00000u);    // 5 (0x820E6E90): the look at above the focuses
constexpr float kCouchWidthMargin = std::bit_cast<float>(0x3F4CCCCDu);  // 0.8 (0x8204CCD0)
constexpr float kCouchSoloStretch = std::bit_cast<float>(0x3FC00000u);  // 1.5 (0x820F5AA8): the one player range and tend rate
constexpr float kCouchTendRate = std::bit_cast<float>(0x40400000u);     // 3 (0x8212B3DC)
constexpr float kCouchLeastDistance = std::bit_cast<float>(0x42200000u);  // 40 (0x820E6E9C)
constexpr float kCouchNoBlend = std::bit_cast<float>(0xBF800000u);      // -1 (0x820F5ABC)
constexpr int32_t kCouchTwoPlayers = 2;
constexpr const char* kCouchCameraName = "Barry the WonderCam";        // 0x8212F5B8

// The camera table (0x82BD4764) and the couch camera's tunables (0x82BF7BF8), with the retail values.
entityPincamCameraTuning_s g_cameraTuning{30.0f, -45.0f, -5.0f, -45.0f, 10.0f, 5.0f, {5.0f, 10.0f, 15.0f, 20.0f}};
entityPincamCouchTuning_s g_couchTuning{std::bit_cast<float>(0x3F59999Au), -10.0f, -25.0f};

// The couch camera kept between goals (the guest's at 0x83DBDBB8): valid, the position, the look at, pitch, yaw and
// distance.
struct CouchSaved {
  int32_t valid;
  mlVec pos;
  mlVec look;
  float pitch;
  float yaw;
  float distance;
};

CouchSaved g_couchSaved{};

// The pincam body of a mind's actor (the actor's +0x970).
entityBodyPincamInst_s* PincamBody(const entityMindPincamInst_s* mind) {
  return EntityPincamBodyOf(pincam::BodyOf(mind->mind.actor));
}

entityBodyPincamInst_s* PincamBody(avatar::avatarInst_s* actor) {
  return EntityPincamBodyOf(pincam::BodyOf(actor));
}

// The shadows' focus point (the dual shadow buffer's, 0x82C3C08C).
void SetShadowFocus(const mlVec& focus) {
  light::lightShadowGetShadowBufferDual()->focusPoint = focus;
}

// The pincam body's look at and the flag that it has one.
void SetBodyLookAt(entityBodyPincamInst_s* pincam, const mlVec& look) {
  actor::actorBodyLookAt_s& lookAt = pincam->pinataBody.actorBody._lookAt;
  lookAt.isValid = 1;
  lookAt.position = look;
}

// The pincam body's wanted position.
void SetBodyPosition(entityBodyPincamInst_s* pincam, const mlVec& wanted) {
  pincam->pinataBody.actorBody.position.wanted = wanted;
}

// The mind's look at (its banjo cam's old look at).
void SetMindLookAt(entityMindPincamInst_s* mind, const mlVec& look) {
  mind->banjoCam.oldLookAtPos = look;
}

// The height of an avatar's animated cylinder, scaled.
float CylinderHeight(const avatar::avatarInst_s* avatar) {
  const avatar::avatarExtentCylinder_s& cylinder = avatar->_extent.animatedCylinder;
  return (cylinder.above - cylinder.below) * avatar->scale.y;
}

// Every sample of a ring of `count` vectors set to `value`.
void FillSamples(mlVec* samples, uint32_t count, const mlVec& value) {
  std::fill_n(samples, count, value);
}

// Whether every axis of `value` is within 0.01 of `wanted` (a NaN difference passes, as in the original).
bool Settled(const mlVec& value, const mlVec& wanted) {
  const float differences[3] = {value.x - wanted.x, value.y - wanted.y, value.z - wanted.z};
  for (const float difference : differences) {
    if (difference < kSettledBelow || difference > kSettledAbove) {
      return false;
    }
  }
  return true;
}

// A value kept within [low, max(high, low)], the camera limits' clamp (fsel both ways; a NaN takes low).
float ClampLimit(float value, float low, float high) {
  return std::min(std::max(low, value), std::max(high, low));
}

// Whether a difference is within 0.1 either way.
bool TotemSettled(float difference) {
  return !(difference < kTotemArrivedBelow) && !(difference > kTotemArrivedAbove);
}

// The point `share` of the way from one to another, as the original blends: both weighed and added.
mlVec Mix(const mlVec& from, const mlVec& to, float share) {
  const float keep = 1.0f - share;
  return to * share + from * keep;
}

// An angle in degrees taken into [0, 360) (mlAngleMod360, inlined).
float AngleMod360(float angle) {
  const double turns = static_cast<double>(angle) * kInverse360;
  const float whole = static_cast<float>(fpu::ConvertToInt64(turns - kAlmostHalf));
  return static_cast<float>((turns - static_cast<double>(whole)) * kFullCircleDegrees);
}

// The default focal length of the main camera's aspect (the viewport's own when its camera follows the display).
float MainCameraLens() {
  const cam::camMainWorkspace_s* main = cam::camMainGetWorkspace();
  uint32_t aspect = main->virtCam->aspectType;
  if (static_cast<int32_t>(aspect) == static_cast<int32_t>(kAspectViewport)) {
    aspect = main->viewportAspect;
  }
  return kAspectFocalLengths[aspect];
}

// The bouncer board goal's rate, speed and progress, which the actor module types as integers and the sweep camera
// keeps as floats.
float LoadFloat(const int32_t& word) {
  return std::bit_cast<float>(word);
}

void StoreFloat(int32_t& word, float value) {
  word = std::bit_cast<int32_t>(value);
}

// Frame rate fix: a blend the original applies once per frame as a share of the gap between the camera and the head
// (and between their directions), so above 30 fps the camera closed in faster. The share is taken over the frame's
// console frames instead; a blend outside (0, 1) (the original lets it grow past 1) is kept as it is.
float HeadCamShare(float blend) {
  if (!frame_rate::Enabled() || !(blend > 0.0f && blend < 1.0f)) {
    return blend;
  }
  return frame_rate::ShareOver(blend, frame_rate::FrameSeconds());
}

// Where the fight camera is after this frame on its way from one point to the wanted one.
// Frame rate fix: the original refills both rings of 32 samples from where the camera is on every frame, adds the wanted
// sample and takes the average, which closes 1 / 32 of the gap each frame. The share is taken over the frame's console
// frames here. A ring cannot do it: the refill drops the part of a slot a shorter frame has filled.
mlVec FightCamStep(const mlVec& from, const mlVec& wanted) {
  return from + (wanted - from) * frame_rate::ShareOver(kFightCamShare, frame_rate::FrameSeconds());
}

// The aspect ratio a shot of two avatars is framed for: the screen's, but never wider than the console's 16:9.
// Native: the original takes half the view's width as the aspect times half the vertical field of view. That holds for a
// television, but nears a right angle on an ultrawide screen, where the camera would stand right at the avatars. A wider
// screen keeps the 16:9 shot and shows more to the sides.
float FramingAspect() {
  return std::min(cam::camMainGetAspectRatio(), kWidestFraming);
}

// The fixed and follow cameras' blend in: the rings refilled from where the camera is on a reset, the wanted position
// and look at filtered through them until both are within 0.01. Returns the position and look at the camera takes.
template <typename Goal>
void BlendIn(entityMindPincamInst_s* mind, entityBodyPincamInst_s* body, Goal* settings, const mlVec& wantedPos, const mlVec& wantedLook, mlVec& finalPos, mlVec& finalLook) {
  finalPos = wantedPos;
  finalLook = wantedLook;
  if (settings->blending == 0) {
    body->blending = 0;
    return;
  }
  mlVec pos;
  mlVec look;
  if (settings->reset != 0) {
    avatar::avatarPosGet(mind->mind.actor, &pos);
    FillSamples(settings->lookSamples, kPincamShortRing, body->pinataBody.actorBody._lookAt.position);
    settings->lookNext = 0;
    FillSamples(settings->posSamples, kPincamShortRing, pos);
    settings->posNext = 0;
    settings->reset = 0;
  }
  entityMindPincam_meAddSampleAndFilter(&pos, &wantedPos, settings->posSamples, kPincamShortRing, &settings->posNext);
  entityMindPincam_meAddSampleAndFilter(&look, &wantedLook, settings->lookSamples, kPincamShortRing, &settings->lookNext);
  if (Settled(pos, wantedPos) && Settled(look, wantedLook)) {
    settings->blending = 0;
  }
  body->blending = 1;
  finalPos = pos;
  finalLook = look;
}

}  // namespace

// The camera table and the couch camera's tunables.
entityPincamCameraTuning_s* entityPincamGetCameraTuning() {
  return &g_cameraTuning;
}

entityPincamCouchTuning_s* entityPincamGetCouchTuning() {
  return &g_couchTuning;
}

// entityMindPincam_meCalculatePincamGoalValue(cam, value, wanted, delta): the value moved towards the wanted one by
// delta of the difference, the step clipped to [0, tendRate] (mlFloatClipRangeSafe, inlined; a negative rate counts as
// 0).
float entityMindPincam_meCalculatePincamGoalValue(const entityBodyPincamInst_s* cam, float value, float wanted, float delta) {
  if (value == wanted) {
    return value;
  }
  const float step = std::fabs(wanted - value) * delta;
  const float clipped = std::min(std::max(0.0f, step), std::max(cam->tendRate, 0.0f));
  return value < wanted ? value + clipped : value - clipped;
}
DETIP_NATIVE(sub_8239C2D8, entityMindPincam_meCalculatePincamGoalValue);

// entityMindPincam_meCalculatePincamGoalYaw(cam, yaw, delta): the yaw (taken into [0, 360), then within half a circle
// of the wanted yaw) moved towards the wanted yaw, then clipped to the camera's yaw limits unless they are the full
// circle.
float entityMindPincam_meCalculatePincamGoalYaw(const entityBodyPincamInst_s* cam, float yaw, float delta) {
  const float wanted = cam->wantedYaw;
  float angle = AngleMod360(yaw);
  if (wanted <= angle) {
    if (!(angle - wanted <= kHalfCircle)) {
      angle -= kFullCircle;
    }
  } else if (!(wanted - angle <= kHalfCircle)) {
    angle += kFullCircle;
  }
  const float value = entityMindPincam_meCalculatePincamGoalValue(cam, angle, wanted, delta);
  if (cam->minYaw == 0.0f && cam->maxYaw == kFullCircle) {
    return value;
  }
  return ClampLimit(value, cam->minYaw, cam->maxYaw);
}
DETIP_NATIVE(sub_8239C350, entityMindPincam_meCalculatePincamGoalYaw);

// entityMindPincam_meAddSampleAndFilter(out, sample, samples, count, next): the sample stored in the ring of count
// vectors at the next slot (which moves on round the ring), and out set to the ring's average, summed in order. A count
// of 0 traps in the original (twllei) before anything is stored; here the slot stays 0 (divwu by 0 gives 0) and the
// average divides by 0.
// Frame rate fix: the original keeps one sample a frame, so above 30 fps the ring spanned less time and the cameras
// settled sooner. A slot stands for one console frame here: a shorter frame blends its sample into the slot by its part of
// what is left of it, which gives the slot's old sample up evenly, and the slot holds the newest sample when it is full.
void entityMindPincam_meAddSampleAndFilter(mlVec* out, const mlVec* sample, mlVec* samples, uint32_t count, int32_t* next) {
  auto [filled, slots] = frame_rate::SampleStep();
  for (; filled + slots >= 1.0f; filled = 0.0f) {
    slots = (filled + slots) - 1.0f;
    samples[*next] = *sample;
    const uint32_t following = static_cast<uint32_t>(*next) + 1;
    const uint32_t quotient = count != 0 ? following / count : 0u;
    *next = static_cast<int32_t>(following - quotient * count);
  }
  if (slots > 0.0f) {
    mlVec& slot = samples[*next];
    const float share = slots / (1.0f - filled);
    slot += (*sample - slot) * share;
  }
  mlVec sum{};
  for (uint32_t i = 0; i < count; ++i) {
    sum += samples[i];
  }
  *out = sum * (1.0f / static_cast<float>(count));
}
DETIP_NATIVE(sub_8239D8E0, entityMindPincam_meAddSampleAndFilter);

// entityMindPincamGoalCameraShot(mind, goal): until the shot is done, its progress eased over its time (in, straight,
// out), and the camera placed on the shot's bezier path with its rotation blended from the start to the end, the body's
// wanted rotation cleared and the shadows focused on it. Returns 1, processing.
uint32_t entityMindPincamGoalCameraShot(entityMindPincamInst_s* mind, actor::actorMindGoal_CameraShot_s* goal) {
  actor::actorMindGoal_CameraShot_Extra_s& shot = goal->extra;
  avatar::avatarInst_s* actor = mind->mind.actor;
  if (!(shot.spliceT < 1.0f)) {
    return kGoalProcessing;
  }
  goal->runtime.time += actor->_timer.secs;
  const float t = goal->runtime.time / shot.timePeriod;
  if (t < kEaseQuarter) {
    shot.spliceT = ((t * kEaseCurve) * t) * 0.5f;
  } else if (t < kEaseThreeQuarters) {
    shot.spliceT = (t - kEaseQuarter) * kEaseSlope + kEaseSixth;
  } else if (t < 1.0f) {
    const float left = kEaseQuarter - ((t - 0.5f) - kEaseQuarter);
    const float curve = (left * kEaseCurve) * left;
    shot.spliceT = (kEaseSixth - curve * 0.5f + kEaseSixth) + kEaseTwoThirds;
  } else {
    shot.spliceT = 1.0f;
  }
  const float progress = std::min(shot.spliceT, 1.0f);
  shot.spliceT = progress;
  mlVec position;
  ml::mlVecQuadraticBezier(&position, progress, &shot.startingPosition, &shot.midPoint, &shot.requiredPosition);
  ml::mlRot_s rotation;
  rotation.p = entityMindPincam_meBlendAngle(shot.startingRotation.p, shot.requiredRotation.p, progress);
  rotation.r = entityMindPincam_meBlendAngle(shot.startingRotation.r, shot.requiredRotation.r, progress);
  rotation.y = entityMindPincam_meBlendAngle(shot.startingRotation.y, shot.requiredRotation.y, progress);
  actor::actorPosSet(actor, &position);
  avatar::avatarRotSetPYR(actor, &rotation);
  actor::actorBodyInst_s* body = pincam::BodyOf(actor);
  if (body != nullptr) {
    actor::actorBodyRotationClearWantedRotation(body);
  }
  SetShadowFocus(position);
  return kGoalProcessing;
}
DETIP_NATIVE(sub_8239E298, entityMindPincamGoalCameraShot);

// entityMindPincamGoalAvatarCamSetWantedYaw(actor, yaw): the focal actor camera's wanted yaw, taken into [0, 360) when
// it is outside [0, 360] (mlAngleMod360, inlined).
void entityMindPincamGoalAvatarCamSetWantedYaw(avatar::avatarInst_s* actor, float yaw) {
  entityBodyPincamInst_s* cam = PincamBody(actor);
  if (!(yaw < 0.0f) && !(yaw > kFullCircle)) {
    cam->wantedYaw = yaw;
    return;
  }
  cam->wantedYaw = AngleMod360(yaw);
}
DETIP_NATIVE(sub_8239FE50, entityMindPincamGoalAvatarCamSetWantedYaw);

// entityMindPincam_meCheckCameraHits(mind, target): the target avatar taken out of the draw lists for as long as it is
// within 6 units of the camera (its contacts in a static sphere test), then put back. Returns the contacts.
uint32_t entityMindPincam_meCheckCameraHits(entityMindPincamInst_s* mind, avatar::avatarInst_s* target) {
  avatar::avatarInst_s* actor = mind->mind.actor;
  mlVec position;
  avatar::avatarPosGet(actor, &position);
  scene::sceneObjHitWorkspace_s* hit = scene::sceneObjHitLock(&actor->scene->objhit);
  const int32_t contacts = scene::sceneObjHitTestStaticSphereVol(hit, &position, kCameraHitRadius, kCameraHitMask);
  for (uint8_t contact = 0; contact < contacts; ++contact) {
    if (hit->contacts[contact].avatar.get() == target) {
      avatar::avatarDrawRemoveFromLists(target, 0);
    }
  }
  avatar::avatarDrawAddToLists(target, target->scene);
  scene::sceneObjHitUnlock(hit);
  return static_cast<uint32_t>(contacts);
}
DETIP_NATIVE(sub_823A0160, entityMindPincam_meCheckCameraHits);

// entityMindPincam_meBlendAngle(current, destination, scaler): the angle moved from current towards destination by
// scaler of the way (the short way round, mlAngleSub, inlined), taken into [0, 2 pi) (mlAngleMod2PI, inlined); the
// destination itself once the step would pass it.
float entityMindPincam_meBlendAngle(float current, float destination, float scaler) {
  const float turns = (destination - current) * ml::kInverseTwoPi;
  const float wholeTurns = static_cast<float>(fpu::ConvertToInt64(turns));
  const float difference = static_cast<float>((static_cast<double>(turns) - static_cast<double>(wholeTurns)) * kTwoPi);
  const float step = difference * scaler;
  if (std::fabs(difference) < step) {
    return destination;
  }
  const float blended = (step + current) * ml::kInverseTwoPi;
  const float whole = static_cast<float>(fpu::ConvertToInt64(static_cast<double>(blended) - kAlmostHalf));
  return static_cast<float>((static_cast<double>(blended) - static_cast<double>(whole)) * kTwoPi);
}
DETIP_NATIVE(sub_823AB230, entityMindPincam_meBlendAngle);

// entityMindPincam_meGetOverShoulderPos(avatar, target, pos, lookAt): an over the shoulder shot of avatar towards
// target. The camera looks at 0.6 of the target's cylinder height over its base; it sits behind the avatar, turned off
// the line to the target by the camera table's yaw offset, the avatar's radius plus the table's distance away, and the
// avatar's height plus the table's height over the avatar's base.
void entityMindPincam_meGetOverShoulderPos(const avatar::avatarInst_s* avatar, const avatar::avatarInst_s* target, mlVec* pos, mlVec* lookAt) {
  const entityPincamCameraTuning_s* tuning = entityPincamGetCameraTuning();
  const avatar::avatarExtentCylinder_s& cylinder = avatar->_extent.animatedCylinder;

  *lookAt = target->_extent.animatedCylinder.base;
  lookAt->y += std::fabs(CylinderHeight(target)) * kTargetHeightShare;

  float yaw = 0.0f;
  ml::mlVecGetYawTo(lookAt, &cylinder.base, &yaw);
  yaw += tuning->overShoulderYawOffset * ml::kDegreesToRadians;
  const float distance = std::fabs(cylinder.radius * avatar->scale.z) + tuning->overShoulderDistance;

  *pos = cylinder.base;
  ml::mlVecFromPitchYawRad(pos, kLevelPitch, yaw, distance);
  pos->y += std::fabs(CylinderHeight(avatar)) + tuning->overShoulderHeight;
}
DETIP_NATIVE(sub_8239DF70, entityMindPincam_meGetOverShoulderPos);

// entityMindPincam_meGetPitchAboveGround(avatar, camera, from, pitch): a probe down from 50 above the camera to the
// height 0 through the scene background's ground triangles. When the ground it hits is above the camera, the pitch
// from `from` to that point (in degrees) is returned, so the camera can be lifted out of the ground; else `pitch`.
// Retail reads the model through address 0 + 0x258 for a scene without a background, and probes through address 0
// for a background without ground triangles; here there is no probe then.
float entityMindPincam_meGetPitchAboveGround(avatar::avatarInst_s* avatar, const mlVec* camera, const mlVec* from, float pitch) {
  avatar::avatarInst_s* background = app::appSceneGetFirstBackground(avatar->scene);
  if (background == nullptr) {
    return pitch;
  }
  mlVec start{camera->x, camera->y + kProbeAbove, camera->z};
  mlVec end{camera->x, kProbeBottom, camera->z};
  const db::dbTriHit_s* triangles = avatar::avatarHitGetTriHits(background);
  if (triangles == nullptr) {
    return pitch;  // the guest probes through address 0 then
  }
  hit::HitResult_s hit;
  if (db::dbTriHitTestMovingPoint(triangles, &background->_mtx.basis, &background->_mtx.invBasis, nullptr, nullptr, &start, &end, kTriHitMask, 0, 0, &hit) == 0) {
    return pitch;
  }
  const mlVec ground = hit.point;
  if (!(camera->y < ground.y)) {
    return pitch;
  }
  float groundPitch = 0.0f;
  float groundYaw = 0.0f;
  ml::mlVecGetPitchYawTo(from, &ground, &groundPitch, &groundYaw);
  return groundPitch * kDegreesPerRadian;
}
DETIP_NATIVE(sub_8239EE38, entityMindPincam_meGetPitchAboveGround);

// entityMindPincam_meGetHeadPositionAndDirection(pos, dir, avatar): where a pinata's eyes are and the way they look,
// from its head joints. With both eyes and the head joint: their midpoint, looking level away from the head joint
// (normalized, else straight ahead). With no eyes: the head joint, looking along its rotation. With both eyes and the
// neck: the midpoint, looking level away from the neck. Returns 1, or 0 with both vectors cleared.
uint32_t entityMindPincam_meGetHeadPositionAndDirection(mlVec* pos, mlVec* dir, avatar::avatarInst_s* avatar) {
  mlVec eyeLeft;
  mlVec eyeRight;
  mlVec head;
  mlVec neck;
  const int32_t hasEyeLeft = avatar::avatarAnimJointGetPositionFromRef(avatar, kJointEyeLeft, &eyeLeft, 0);
  const int32_t hasEyeRight = avatar::avatarAnimJointGetPositionFromRef(avatar, kJointEyeRight, &eyeRight, 0);
  const int32_t hasHead = avatar::avatarAnimJointGetPositionFromRef(avatar, kJointHead, &head, 0);
  const int32_t hasNeck = avatar::avatarAnimJointGetPositionFromRef(avatar, kJointNeck, &neck, 0);
  const bool hasEyes = hasEyeLeft != 0 && hasEyeRight != 0;
  if (hasEyes && hasHead != 0) {
    *pos = (eyeLeft + eyeRight) * 0.5f;
    *dir = {head.x - pos->x, 0.0f, head.z - pos->z};
    ml::mlVecNormalizeOr(dir, dir, &kForwardZ);
    return 1;
  }
  if (!hasEyes && hasHead != 0) {
    // The head's rotation, kept where the neck's position was.
    ml::mlRot_s rotation;
    avatar::avatarAnimJointGetRotationFromRef(avatar, kJointHead, &rotation);
    *dir = kForwardZ;
    ml::mlVecRotateByRot(dir, &rotation, dir);
    *pos = head;
    return 1;
  }
  if (hasEyes && hasNeck != 0) {
    *pos = (eyeLeft + eyeRight) * 0.5f;
    *dir = neck - *pos;
    dir->y = 0.0f;
    *dir *= ml::mlFastInvSqrt(LengthSq(*dir));
    return 1;
  }
  *pos = {};
  *dir = {};
  return 0;
}
DETIP_NATIVE(sub_8239FEC0, entityMindPincam_meGetHeadPositionAndDirection);

// entityMindPincamGoalAvatarHeadCam(mind, goal): the camera moves into the target avatar's eyes and looks where they
// look. Until it is within 5 units of the eyes it closes the blend's share of the gap each frame, the blend growing by
// 0.05 a frame; there it sticks to the eyes and turns 0.2 of the way to their direction each frame. The shadows focus
// on the camera, and the target is hidden while the camera is inside it. Returns 5 (failed) without a target or eyes.
uint32_t entityMindPincamGoalAvatarHeadCam(entityMindPincamInst_s* mind, actor::actorMindGoal_AvatarCamAttachedToHead_s* goal) {
  avatar::avatarInst_s* target = goal->extra.avatar;
  avatar::avatarInst_s* actor = mind->mind.actor;
  mlVec eyes;
  mlVec look;
  if (target == nullptr || entityMindPincam_meGetHeadPositionAndDirection(&eyes, &look, target) == 0) {
    return kGoalFailed;
  }
  mlVec position;
  mlVec forward;
  avatar::avatarPosGet(actor, &position);
  avatar::avatarRotGetDirectionVector(actor, &forward);
  if (Distance(eyes, position) < kHeadCamArriveDistance) {
    goal->runtime.blend = kHeadCamArrivedBlend;
    goal->extra.cameraInPosition = 1;
  }
  if (goal->extra.cameraInPosition != 0) {
    position = eyes;
  } else {
    const float blend = goal->runtime.blend;
    // Frame rate fix: the original adds 0.05 to the blend each frame; it is added per console frame instead.
    const float step = frame_rate::Enabled() ? kHeadCamBlendStep * frame_rate::ConsoleFrames(frame_rate::FrameSeconds()) : kHeadCamBlendStep;
    goal->runtime.blend = blend + step;
    position = Mix(position, eyes, HeadCamShare(blend));
  }
  forward = Mix(forward, look, HeadCamShare(goal->runtime.blend));
  ml::mlRot_s rotation{0.0f, 0.0f, 0.0f};
  ml::mlVecGetPitchYaw(&forward, &rotation.p, &rotation.y);
  SetShadowFocus(position);
  actor::actorPosSet(actor, &position);
  avatar::avatarRotSetPYR(actor, &rotation);
  actor::actorBodyInst_s* body = pincam::BodyOf(actor);
  if (body != nullptr) {
    actor::actorBodyRotationClearWantedRotation(body);
  }
  entityMindPincam_meCheckCameraHits(mind, target);
  return kGoalProcessing;
}
DETIP_NATIVE(sub_8239E0B0, entityMindPincamGoalAvatarHeadCam);

// entityMindPincam_meGetSideOnPos(first, second, pitch, pos, lookAt): a side on shot of two avatars. The camera looks
// at the midpoint of their 0.6 heights, from far enough to frame both cylinders (their gap plus radii, halved, over
// the tangent of half the view's width), at `pitch` degrees, from whichever side of the pair is nearer the world's
// origin. Retail quirk: the view's half width is worked out from the aspect ratio less 0.5.
void entityMindPincam_meGetSideOnPos(avatar::avatarInst_s* first, avatar::avatarInst_s* second, float pitch, mlVec* pos, mlVec* lookAt) {
  mlVec firstLook = first->_extent.animatedCylinder.base;
  mlVec secondLook = second->_extent.animatedCylinder.base;
  firstLook.y += std::fabs(CylinderHeight(first)) * kTargetHeightShare;
  secondLook.y += std::fabs(CylinderHeight(second)) * kTargetHeightShare;
  *lookAt = (firstLook + secondLook) * 0.5f;

  const float aspect = FramingAspect();
  const float halfView = (((aspect - 0.5f) * cam::camMainGetWorkspace()->fovY) * ml::kDegreesToRadians) * 0.5f;
  float firstRadius = 0.0f;
  float secondRadius = 0.0f;
  mlVec firstCentre;
  mlVec secondCentre;
  avatar::avatarExtentGetAnimatedCylinderRadiusAndPosition(first, &firstRadius, &firstCentre);
  avatar::avatarExtentGetAnimatedCylinderRadiusAndPosition(second, &secondRadius, &secondCentre);
  const float span = (ml::DistanceXZ(firstCentre, secondCentre) + firstRadius + secondRadius) * 0.5f;
  const float distance = span / maths::mathTan(halfView);
  avatar::avatarPosGet(first, &firstCentre);
  avatar::avatarPosGet(second, &secondCentre);
  float yawTo = 0.0f;
  ml::mlVecGetYawTo(&secondCentre, &firstCentre, &yawTo);
  const float pitchRadians = pitch * ml::kDegreesToRadians;
  const float side = yawTo + ml::kHalfPi;
  mlVec sideA = *lookAt;
  ml::mlVecFromPitchYawRad(&sideA, pitchRadians, side, distance);
  mlVec sideB = *lookAt;
  ml::mlVecFromPitchYawRad(&sideB, pitchRadians, side + ml::kPi, distance);
  *pos = Length(sideA) < Length(sideB) ? sideA : sideB;
}
DETIP_NATIVE(sub_8239DCF8, entityMindPincam_meGetSideOnPos);

// entityMindPincamGoalFightCam(mind, goal): the two fighters filmed in turn, each shot a few seconds of the camera
// table's timeline: side on from low, over the first's shoulder, side on from high, over the second's shoulder, then
// round again. The camera and its look at ease from where they are to the shot's (FightCamStep), half way in about 0.7
// seconds, so a shot change is a slow slide and not a cut. Returns 1. Retail quirk: the ease comes from refilling the
// goal's sample rings every frame, as the original tests the reset word's address, never 0, and not its value. Only the
// save still holds the rings, and nothing reads them.
uint32_t entityMindPincamGoalFightCam(entityMindPincamInst_s* mind, actor::actorMindGoal_AvatarCamFight_s* goal) {
  actor::actorMindGoal_AvatarCamFight_Extra_s& fight = goal->extra;
  avatar::avatarInst_s* actor = mind->mind.actor;
  entityBodyPincamInst_s* body = PincamBody(actor);
  if (fight.avatar1 == nullptr || fight.avatar2 == nullptr) {
    return kGoalProcessing;
  }
  const mlVec currentLookAt = body->pinataBody.actorBody._lookAt.position;
  mlVec currentPos;
  avatar::avatarPosGet(actor, &currentPos);
  fight.firstTime = 0;
  const entityPincamCameraTuning_s* tuning = entityPincamGetCameraTuning();
  const float timer = fight.timer;
  avatar::avatarInst_s* first = fight.avatar1;
  avatar::avatarInst_s* second = fight.avatar2;
  mlVec pos = currentPos;
  mlVec lookAt = currentLookAt;
  if (timer < tuning->fightShotEnds[0]) {
    entityMindPincam_meGetSideOnPos(first, second, tuning->sideOnPitchEarly, &pos, &lookAt);
  } else if (timer < tuning->fightShotEnds[1]) {
    entityMindPincam_meGetOverShoulderPos(first, second, &pos, &lookAt);
  } else if (timer < tuning->fightShotEnds[2]) {
    entityMindPincam_meGetSideOnPos(first, second, tuning->sideOnPitchLate, &pos, &lookAt);
  } else if (timer < tuning->fightShotEnds[3]) {
    entityMindPincam_meGetOverShoulderPos(second, first, &pos, &lookAt);
  }
  fight.timer += actor->_timer.secs;
  if (fight.timer >= tuning->fightShotEnds[3]) {
    fight.timer = 0.0f;
  }
  SetBodyPosition(body, FightCamStep(currentPos, pos));
  lookAt = FightCamStep(currentLookAt, lookAt);
  SetMindLookAt(mind, lookAt);
  SetBodyLookAt(body, lookAt);
  SetShadowFocus(lookAt);
  return kGoalProcessing;
}
DETIP_NATIVE(sub_8239DA48, entityMindPincamGoalFightCam);

// entityMindPincamGoalFixedCam(mind, goal): the camera at the goal's place looking along its pitch and yaw (at a point
// 50 units away). While it blends in, the camera's position and look at go through 8 sample rings (refilled from
// where the camera is on a reset) until both are within 0.01 of the wanted ones. Returns 1.
uint32_t entityMindPincamGoalFixedCam(entityMindPincamInst_s* mind, actor::actorMindGoal_AvatarCamStaticPosition_s* goal) {
  auto* settings = reinterpret_cast<entityMindPincamFixedCam_s*>(&goal->extra);
  entityBodyPincamInst_s* body = PincamBody(mind);
  const mlVec wantedPos = settings->position;
  mlVec wantedLook = settings->position;
  ml::mlVecFromPitchYawRad(&wantedLook, -settings->pitch, settings->yaw + ml::kPi, kFixedLookDistance);
  mlVec finalPos;
  mlVec finalLook;
  BlendIn(mind, body, settings, wantedPos, wantedLook, finalPos, finalLook);
  SetBodyPosition(body, finalPos);
  SetBodyLookAt(body, finalLook);
  return kGoalProcessing;
}
DETIP_NATIVE(sub_8239F8C8, entityMindPincamGoalFixedCam);

// entityMindPincamGoalFollowCam(mind, goal): the camera follows an avatar: it looks at a point over the avatar and sits
// the goal's distance away along the avatar's yaw, at its own height. Blending in works as the fixed camera's.
// Returns 1.
uint32_t entityMindPincamGoalFollowCam(entityMindPincamInst_s* mind, actor::actorMindGoal_AvatarCamFrameAvatar_s* goal) {
  auto* settings = reinterpret_cast<entityMindPincamFollowCam_s*>(&goal->extra);
  entityBodyPincamInst_s* body = PincamBody(mind);
  mlVec avatarPos;
  ml::mlRot_s avatarRot;
  avatar::avatarPosGet(settings->avatar, &avatarPos);
  avatar::avatarRotGetPYR(settings->avatar, &avatarRot);
  const mlVec wantedLook{avatarPos.x, avatarPos.y + settings->lookHeight, avatarPos.z};
  mlVec wantedPos = avatarPos;
  ml::mlVecMeAddYawDist(&wantedPos, avatarRot.y, settings->distance);
  wantedPos.y += settings->cameraHeight;
  mlVec finalPos;
  mlVec finalLook;
  BlendIn(mind, body, settings, wantedPos, wantedLook, finalPos, finalLook);
  SetBodyPosition(body, finalPos);
  SetBodyLookAt(body, finalLook);
  return kGoalProcessing;
}
DETIP_NATIVE(sub_8239FB88, entityMindPincamGoalFollowCam);

// entityMindPincam_meCalculateCameraPosition(useLimits, step, scale, keepPitch, actor, lookAt, pos, out, pitchStore):
// the camera's distance, pitch and yaw around lookAt. With useLimits they are the pincam's wanted ones within its
// limits; otherwise the look at follows the target's move, and each is tended from where the camera is (the pitch also
// kept above the ground, handing the ground pitch to the player's cursor camera when it differs). The look at is raised
// by the height range's share of the distance, and the camera put back from it along the pitch and yaw (kept at least
// 10 high when the pitch is kept). out gets the camera's position, *pitchStore (when given) the pitch.
void entityMindPincam_meCalculateCameraPosition(uint32_t useLimits, float step, float scale, uint32_t keepPitch, avatar::avatarInst_s* actor, mlVec* lookAt, mlVec* pos, mlVec* out, float* pitchStore) {
  entityBodyPincamInst_s* pincam = PincamBody(actor);
  float distance = 0.0f;
  float pitch = 0.0f;
  float yaw = 0.0f;
  if (useLimits != 0) {
    distance = ClampLimit(pincam->wantedDistance, pincam->minDistance, pincam->maxDistance);
    pitch = ClampLimit(pincam->wantedPitch, pincam->minPitch, pincam->maxPitch);
    yaw = ClampLimit(pincam->wantedYaw, pincam->minYaw, pincam->maxYaw);
  } else {
    const float delta = step * scale;
    *lookAt += *pos - *out;
    const float tended = entityMindPincam_meCalculatePincamGoalValue(pincam, Distance(*lookAt, *pos), pincam->wantedDistance, delta);
    distance = ClampLimit(tended, pincam->minDistance, pincam->maxDistance);
    float pitchOut = 0.0f;
    float yawOut = 0.0f;
    ml::mlVecGetPitchYawTo(pos, lookAt, &pitchOut, &yawOut);
    const float currentPitch = keepPitch != 0 ? *pitchStore : pitchOut * kDegreesPerRadian;
    const float currentYaw = yawOut * kDegreesPerRadian;
    const float tendedPitch = entityMindPincam_meCalculatePincamGoalValue(pincam, currentPitch, pincam->wantedPitch, delta);
    const float limited = ClampLimit(tendedPitch, pincam->minPitch, pincam->maxPitch);
    pitch = entityMindPincam_meGetPitchAboveGround(actor, lookAt, pos, limited);
    if (pitch != limited) {
      // Retail reads the player from guest address 20 without a scene, and its cursor check from 1280; a native actor
      // always has its scene.
      cursor::cursorInst_s* player = actor->scene->game->cursorTargets.cursorShown;
      if (cursor::cursorInstGetRemote(player) != 0) {
        player = cursor::cursorInstGetPartnerCursor(player);
      }
      cursor::cursorCamera_s* camera = cursor::cursorInstGetCamera(player);
      const float pitchLocal = cursor::cursorCameraGetPitch(camera);
      const float heightLocal = cursor::cursorCameraGetHeight(camera);
      const float yawLocal = cursor::cursorCameraGetYaw(camera);
      pitch = entityMindPincam_meCalculatePincamGoalValue(pincam, cursor::cursorCameraGetDistance(camera), pitch, delta);
      const float distanceLocal = pitch;
      cursor::cursorCameraSetTargetInfo(camera, &pitchLocal, &distanceLocal, &heightLocal, &yawLocal, 0);
    }
    yaw = entityMindPincam_meCalculatePincamGoalYaw(pincam, currentYaw, delta);
  }
  // The look at raised by the height range's share of the distance range, kept within [0, range] either way round.
  const float maxDistance = pincam->maxDistance;
  const float minDistance = pincam->minDistance;
  float raise = pincam->heightRange;
  if (maxDistance != minDistance) {
    const float share = ((distance - minDistance) / (maxDistance - minDistance)) * raise;
    raise = raise > 0.0f ? std::min(std::max(share, 0.0f), raise) : std::max(std::min(share, 0.0f), raise);
  }
  pos->y += raise;
  *lookAt = *pos;
  if (keepPitch != 0) {
    const float yawRadians = yaw * ml::kDegreesToRadians;
    ml::mlVecFromPitchYawRad(lookAt, std::min(pitch, pincam->lowestPitch) * ml::kDegreesToRadians, yawRadians, distance);
    if (pitch > pincam->lowestPitch || lookAt->y < kLowestCameraHeight) {
      lookAt->y = std::max(lookAt->y, kLowestCameraHeight);
      *pos = *lookAt;
      ml::mlVecFromPitchYawRad(pos, pitch * ml::kDegreesToRadians, yawRadians, -distance);
    }
  } else {
    ml::mlVecFromPitchYawRad(lookAt, pitch * ml::kDegreesToRadians, yaw * ml::kDegreesToRadians, distance);
  }
  *out = *pos;
  if (pitchStore != nullptr) {
    *pitchStore = pitch;
  }
}
DETIP_NATIVE(sub_8239C8A8, entityMindPincam_meCalculateCameraPosition);

// entityMindPincamGoalAvatarCam(mind, goal): the camera on its focal actor. On a reset the blend back starts from where
// the camera is. The camera's place comes from meCalculateCameraPosition (within the limits while resetting or
// blending); while it blends in, the position and look at go through 64 sample rings until within the pincam's
// tolerance. A target of tag class 3 is looked down on from 500 above its region. The field of view tends to the
// aspect's lens at 10 degrees per second, and a blend back mixes the start look and position out over its time. The
// camera snaps to the result. Returns 1.
uint32_t entityMindPincamGoalAvatarCam(entityMindPincamInst_s* mind, actor::actorMindGoal_AvatarCamAttachedToFocalActor_s* goal) {
  actor::actorMindGoal_AvatarCamAttachedToFocalActor_Extra_s& cam = goal->extra;
  avatar::avatarInst_s* actor = mind->mind.actor;
  entityBodyPincamInst_s* pincam = PincamBody(actor);
  if (cam.firstTime != 0) {
    cam.blend.fromLookAt = mind->banjoCam.oldLookAtPos;
    avatar::avatarPosGet(actor, &cam.blend.fromPos);
  }
  bool blending = false;
  mlVec targetPos;
  mlVec cameraPos;
  if (cam.focalAvatar->_pinata.tagClass == kTagClassRegion) {
    app::appScene_s* scene = garden::gardenMainGetScene(pincam::PinataActorOf(actor)->juice.garden);
    scene::sceneRegionGetFirstOfKind3Position(&scene->region, kRegionKind, &targetPos);
    cameraPos = {targetPos.x, targetPos.y + kRegionCameraHeight, targetPos.z};
  } else {
    avatar::avatarPosGet(actor, &cameraPos);
    avatar::avatarPosGet(cam.focalAvatar, &targetPos);
    blending = cam.applyDamping != 0;
    const uint32_t useLimits = (cam.firstTime != 0 || blending) ? 1u : 0u;
    entityMindPincam_meCalculateCameraPosition(useLimits, actor->_timer.secs, pincam->tendScale, pincam->keepPitch, actor, &cameraPos, &targetPos, &cam.lastLookAt, &cam.lastPitchD);
    if (blending) {
      if (cam.firstTime != 0) {
        FillSamples(cam.lookAtFilterTaps, kAvatarCamSampleCount, pincam->pinataBody.actorBody._lookAt.position);
        cam.lastLookAtTap = 0;
        mlVec actorPos;
        avatar::avatarPosGet(actor, &actorPos);
        FillSamples(cam.wantedPosFilterTaps, kAvatarCamSampleCount, actorPos);
        cam.lastWantedPosTap = 0;
      }
      const mlVec wantedPos = cameraPos;
      entityMindPincam_meAddSampleAndFilter(&cameraPos, &cameraPos, cam.wantedPosFilterTaps, kAvatarCamSampleCount, &cam.lastWantedPosTap);
      entityMindPincam_meAddSampleAndFilter(&targetPos, &targetPos, cam.lookAtFilterTaps, kAvatarCamSampleCount, &cam.lastLookAtTap);
      const mlVec gap = cameraPos - wantedPos;
      const auto within = [tolerance = pincam->settleTolerance](float difference) { return !(difference < -tolerance) && !(difference > tolerance); };
      if (within(gap.x) && within(gap.y) && within(gap.z)) {
        cam.applyDamping = 0;
      }
    }
  }
  pincam->blending = blending ? 1 : 0;
  // The field of view tends to the lens of the camera's aspect, by at most 10 degrees a second.
  const float fov = pincam->virtualCamera.focalLength;
  if (fov != kNoFieldOfView) {
    const float lens = MainCameraLens();
    const float gap = lens - fov;
    const float most = app::appGetDeltaTick() * kLensTendRate;
    const float tended = std::fabs(gap) >= most ? fov + std::copysign(most, gap) : lens;
    pincam->virtualCamera.focalLength = tended == lens ? kNoFieldOfView : tended;
  }
  // The blend back from the reset's start.
  if (cam.timer > 0.0f) {
    cam.timer -= actor->_timer.secs;
    if (cam.timer > 0.0f) {
      const float start = cam.timer / cam.blend.time;
      cameraPos = Mix(cameraPos, cam.blend.fromPos, start);
      targetPos = Mix(targetPos, cam.blend.fromLookAt, start);
    } else {
      cam.timer = kNoBlend;
    }
  }
  SetMindLookAt(mind, targetPos);
  pincam->snapToWanted = 1;
  SetBodyPosition(pincam, cameraPos);
  SetBodyLookAt(pincam, targetPos);
  SetShadowFocus(targetPos);
  cam.firstTime = 0;
  return kGoalProcessing;
}
DETIP_NATIVE(sub_8239C430, entityMindPincamGoalAvatarCam);

// entityMindPincamGoalTotemCam(mind, goal): the camera on a totem: it looks at a point 0.6 of the way up the totem's
// height over its base (through an 8 sample ring) and stands back far enough for the field of view to take in the
// distance (at least 50), raised by the distance at 45 degrees for a high shot. Once its filtered position is within
// 0.1 of the wanted one the ui is told (message 662, once). Returns 1.
uint32_t entityMindPincamGoalTotemCam(entityMindPincamInst_s* mind, actor::actorMindGoal_AvatarCamTotemCam_s* goal) {
  actor::actorMindGoal_AvatarCamTotemCam_Extra_s& totemCam = goal->extra;
  avatar::avatarInst_s* actor = mind->mind.actor;
  entityBodyPincamInst_s* body = PincamBody(actor);
  if (totemCam.focalAvatar == nullptr) {
    return kGoalProcessing;
  }
  mlVec camera;
  if (totemCam.firstTime != 0) {
    FillSamples(totemCam.lookAtFilterTaps, kTotemSampleCount, body->pinataBody.actorBody._lookAt.position);
    totemCam.lastLookAtTap = 0;
    avatar::avatarPosGet(actor, &camera);
    FillSamples(totemCam.wantedPosFilterTaps, kTotemSampleCount, camera);
    totemCam.lastWantedPosTap = 0;
  }
  const avatar::avatarInst_s* totem = totemCam.focalAvatar;
  mlVec wantedLook = totem->_extent.animatedCylinder.base;
  wantedLook.y += std::fabs(CylinderHeight(totem)) * kTotemLookShare;
  mlVec look;
  entityMindPincam_meAddSampleAndFilter(&look, &wantedLook, totemCam.lookAtFilterTaps, kTotemSampleCount, &totemCam.lastLookAtTap);
  SetMindLookAt(mind, look);
  SetBodyLookAt(body, look);
  SetShadowFocus(look);
  const float distance = DistanceXZ(look, wantedLook);
  const float halfView = (cam::camMainGetWorkspace()->fovY * ml::kDegreesToRadians) * 0.5f;
  mlVec wantedPos = wantedLook;
  wantedPos.z -= std::max(kTotemLeastDistance, distance) / maths::mathTan(halfView);
  if (totemCam.adjustHeight != 0) {
    wantedPos.y += math::mathSin(kTotemHighAngle) * distance;
  }
  entityMindPincam_meAddSampleAndFilter(&camera, &wantedPos, totemCam.wantedPosFilterTaps, kTotemSampleCount, &totemCam.lastWantedPosTap);
  const mlVec gap = camera - wantedPos;
  if (totemCam.focusedOnHead == 0 && TotemSettled(gap.x) && TotemSettled(gap.y) && TotemSettled(gap.z)) {
    actor::actorMsgAvatars_s msg{};
    obj::objMsgInit(&msg.msg, kMsgTotemCamArrived);
    msg.avatar = totemCam.focalAvatar;
    ui::uiSystemMessageHandler(&msg);
    totemCam.focusedOnHead = 1;
  }
  SetBodyPosition(body, camera);
  totemCam.firstTime = 0;
  return kGoalProcessing;
}
DETIP_NATIVE(sub_8239CC88, entityMindPincamGoalTotemCam);

// entityMindPincamGoalBoundedCam(mind, goal): the camera on a totem from within bounds: it looks 0.6 of the way up the
// totem (through a 32 sample ring) and stands back along its current bearing far enough to frame the totem's cylinder
// (its radius or half its height, 1.5 times, over the tangent of half the view), raised at 45 degrees (at most 100)
// and kept within the goal's x and z bounds, through a second ring. Placed where the actor is on its first call (while
// its kept position is not finite).
uint32_t entityMindPincamGoalBoundedCam(entityMindPincamInst_s* mind, actor::actorMindGoal_AvatarCamBoundedCam_s* goal) {
  actor::actorMindGoal_AvatarCamBoundedCam_Extra_s& bounded = goal->extra;
  avatar::avatarInst_s* actor = mind->mind.actor;
  entityBodyPincamInst_s* pincam = PincamBody(actor);
  if (bounded.focalAvatar == nullptr) {
    return kGoalProcessing;
  }
  mlVec& camera = bounded.origCamPos;
  if (!ml::mlVecIsFinite(&camera)) {
    FillSamples(bounded.lookAtFilterTaps, kBoundedSampleCount, pincam->pinataBody.actorBody._lookAt.position);
    bounded.lastLookAtTap = 0;
    avatar::avatarPosGet(actor, &camera);
    FillSamples(bounded.wantedPosFilterTaps, kBoundedSampleCount, camera);
    bounded.lastWantedPosTap = 0;
    camera.y = 0.0f;
  }
  avatar::avatarInst_s* totem = bounded.focalAvatar;
  mlVec vector = totem->_extent.animatedCylinder.base;
  vector.y += std::fabs(CylinderHeight(totem)) * kTotemLookShare;
  mlVec look;
  entityMindPincam_meAddSampleAndFilter(&look, &vector, bounded.lookAtFilterTaps, kBoundedSampleCount, &bounded.lastLookAtTap);
  SetMindLookAt(mind, look);
  SetBodyLookAt(pincam, look);
  SetShadowFocus(look);
  const float halfView = (cam::camMainGetWorkspace()->fovY * ml::kDegreesToRadians) * 0.5f;
  float radius = 0.0f;
  avatar::avatarExtentGetAnimatedCylinderRadiusAndPosition(totem, &radius, &vector);
  const float flat = DistanceXZ(look, vector);
  const float size = std::max(CylinderHeight(totem) * 0.5f, radius);
  const float reach = (flat + size * kBoundedStandOff) / maths::mathTan(halfView);
  vector = {camera.x - look.x, camera.y, camera.z - look.z};
  ml::mlVecSetLength(&vector, &vector, reach);
  // The bounds are flat: their y is the world's z.
  vector.x = std::min(std::max(bounded.topLeftBound.x, vector.x + look.x), bounded.bottomRightBound.x);
  vector.y = std::min(math::mathSin(kTotemHighAngle) * reach, kBoundedHighest);
  vector.z = std::min(std::max(bounded.topLeftBound.y, vector.z + look.z), bounded.bottomRightBound.y);
  entityMindPincam_meAddSampleAndFilter(&vector, &vector, bounded.wantedPosFilterTaps, kBoundedSampleCount, &bounded.lastWantedPosTap);
  SetBodyPosition(pincam, vector);
  return kGoalProcessing;
}
DETIP_NATIVE(sub_8239D4C0, entityMindPincamGoalBoundedCam);

namespace {

// A quadratic bezier of three points at weights w0, w1 and w2, added as the original does: (p0 w0 + p1 w1) + p2 w2.
mlVec Bezier(const mlVec* curve, float w0, float w1, float w2) {
  return (curve[0] * w0 + curve[1] * w1) + curve[2] * w2;
}

// The ui told of the sweep (message 663 with `started` and an answer word at +8); returns the answer.
uint32_t TellSweep(uint32_t started) {
  struct SweepMsg {
    obj::objMsg_s msg;
    uint32_t started;
    uint32_t answer;
  } msg{};
  obj::objMsgInit(&msg.msg, kMsgSweepCam);
  msg.started = started;
  msg.answer = 0;
  ui::uiSystemMessageHandler(&msg);
  return msg.answer;
}

}  // namespace

// entityMindPincamGoalSweepCam(mind, goal) (name proposed; the bouncer board camera): the camera sweeps from where it
// is to look at the target from 30 above and 30 behind, along two quadratic beziers (look at and position) whose
// middles are the midpoints, the position's swung out round the target when the straight line passes it. The progress
// moves by rate times speed and is eased (3t^2 - 2t^3); the ui is told (message 663) when the sweep ends either way,
// and asked before it starts (no answer sets the speed to -0.05). Returns 1.
uint32_t entityMindPincamGoalSweepCam(entityMindPincamInst_s* mind, actor::actorMindGoal_AvatarCamBouncerBoardCam_s* goal) {
  actor::actorMindGoal_AvatarCamBouncerBoardCam_Extra_s& sweep = goal->extra;
  mlVec target;
  avatar::avatarPosGet(sweep.focalAvatar, &target);
  avatar::avatarInst_s* actor = mind->mind.actor;
  entityBodyPincamInst_s* pincam = PincamBody(actor);
  mlVec* look = sweep.lookAtPositions;
  mlVec* pos = sweep.wantedPositions;
  if (LoadFloat(sweep.progress) == 0.0f) {
    look[0] = pincam->pinataBody.actorBody._lookAt.position;
    avatar::avatarPosGet(actor, &pos[0]);
    look[2] = target + mlVec{0.0f, kSweepRise, 0.0f};
    pos[2] = target + mlVec{0.0f, kSweepRise, kSweepRise};
    ml::mlVecMidpoint(&look[1], &look[0], &look[2]);
    ml::mlVecMidpoint(&pos[1], &pos[0], &pos[2]);
    // When the straight path passes the target, the position's middle swings out round it by half the path.
    const mlVec along = pos[2] - pos[0];
    if (along.z != 0.0f || along.x != 0.0f) {
      const mlVec toTarget = target - pos[0];
      const float lengthSquared = LengthSqXZ(along);
      const float share = (toTarget.x * along.x + toTarget.z * along.z) / lengthSquared;
      if (!(share < 0.0f) && !(share > 1.0f)) {
        const float closestX = pos[0].x + along.x * share;
        const float closestZ = pos[0].z + along.z * share;
        const float awayX = closestX - target.x;
        const float awayZ = closestZ - target.z;
        const float inverse = ml::mlFastInvSqrt(awayX * awayX + awayZ * awayZ);
        const float half = std::sqrt(lengthSquared) * 0.5f;
        pos[1].x = closestX + inverse * awayX * half;
        pos[1].z = closestZ + inverse * awayZ * half;
      }
    }
  }
  const float speed = LoadFloat(sweep.speed);
  if (speed == 0.0f) {
    if (TellSweep(1) == 0) {
      StoreFloat(sweep.speed, kSweepWaitSpeed);
    }
    return kGoalProcessing;
  }
  const float progress = LoadFloat(sweep.direction) * speed + LoadFloat(sweep.progress);
  StoreFloat(sweep.progress, progress);
  if (progress > 1.0f) {
    StoreFloat(sweep.speed, 0.0f);
    StoreFloat(sweep.progress, 1.0f);
    TellSweep(1);
  }
  if (LoadFloat(sweep.progress) < 0.0f) {
    StoreFloat(sweep.speed, 0.0f);
    StoreFloat(sweep.progress, 0.0f);
    TellSweep(0);
  }
  const float t = LoadFloat(sweep.progress);
  const float eased = ((kSweepThree - t * kSweepTwo) * t) * t;
  const float rest = 1.0f - eased;
  const float w0 = rest * rest;
  const float w1 = (rest * eased) * kSweepTwo;
  const float w2 = eased * eased;
  const mlVec lookAt = Bezier(look, w0, w1, w2);
  SetBodyLookAt(pincam, lookAt);
  SetShadowFocus(lookAt);
  SetBodyPosition(pincam, Bezier(pos, w0, w1, w2));
  return kGoalProcessing;
}
DETIP_NATIVE(sub_8239CFE0, entityMindPincamGoalSweepCam);

namespace {

// The marker radius the fit allows round the pair: the larger of the two players' cursors' reach when the marker's
// holder has two players, else the active token's.
float CouchMarkerRadius(cursor::cursorInst_s* camera) {
  cursor::cursorMarker_s* marker = cursor::cursorInstGetMarker(camera);
  const avatar::avatarInst_s* token = cursor::cursorMarkerGetActiveToken(marker);
  const int32_t* holder = cursor::cursorMarkerGetHolderPlayers(marker);
  if (holder != nullptr && holder[1] == kCouchTwoPlayers) {
    const float first = cursor::cursorInstGetReach(cursor::cursorMarkerGetFirstCursor(marker));
    const float second = cursor::cursorInstGetReach(cursor::cursorMarkerGetSecondCursor(marker));
    return std::max(second, first);
  }
  return CursorAvatarOf(token)->size.current;
}

// The main camera's output viewport's width or height, brought up to date first.
float OutputWidth() {
  cam::meUpdateOutputViewport();
  return static_cast<float>(cam::camMainGetWorkspace()->outputViewport.w);
}

float OutputHeight() {
  cam::meUpdateOutputViewport();
  return static_cast<float>(cam::camMainGetWorkspace()->outputViewport.h);
}

// A point mapped to its pixel on screen.
void MapToPixel(const mlVec& point, ml::mlVec2* pixel, int32_t* onScreen) {
  uint32_t visible = 0;
  support::supportCamMapPosToPixel(&point, &pixel->x, &visible, 0);
  *onScreen = static_cast<int32_t>(visible);
}

}  // namespace

// entityMindPincam_meGetCouchSocialScreenFit(camera, otherCamera, first, second, offScreen, scale): how far the couch
// camera must pull back to keep two players in frame. The pair's offset, and a side vector across it, are sized to the
// marker radius; the points beside the first cursor and along the pair are mapped to pixels (the first one on screen
// picks the left edge), the same from the other cursor with the side reversed (picking the right edge); with none on
// screen offScreen is set. The width and height they need against 90 percent and the couch table's share of the safe
// area, times scale, give the fit: the larger of the two. (The guest's three unused register arguments are left out.)
float entityMindPincam_meGetCouchSocialScreenFit(cursor::cursorInst_s* camera, cursor::cursorInst_s* otherCamera, const mlVec* first, const mlVec* second, int32_t* offScreen, float scale) {
  *offScreen = 0;
  // The pair's offset, and the side vector across it (its cross product with the up axis).
  mlVec along = *first - *second;
  mlVec side{-along.z, 0.0f, along.x};

  // From the first cursor: beside the pair either way, then along it.
  ml::mlVec2 pixelA{};
  ml::mlVec2 pixelB{};
  ml::mlVec2 pixelC{};
  int32_t onScreenA = 0;
  int32_t onScreenB = 0;
  int32_t onScreenC = 0;
  const float radius = CouchMarkerRadius(camera);
  ml::mlVecMeSetLength(&along, radius);
  ml::mlVecMeSetLength(&side, radius);
  const mlVec& at = *cursor::cursorInstGetPosition(camera);
  MapToPixel(at + side, &pixelA, &onScreenA);
  side = -side;
  MapToPixel(at + side, &pixelC, &onScreenC);
  MapToPixel(at + along, &pixelB, &onScreenB);
  float left;
  if (onScreenB != 0) {
    left = pixelB.x;
  } else if (onScreenA != 0) {
    left = pixelA.x;
  } else if (onScreenC != 0) {
    left = pixelC.x;
  } else {
    *offScreen = 1;
    left = pixelB.x;
  }

  // From the other cursor, the side vector reversed: beside the pair either way, then back along it.
  ml::mlVec2 otherPixelA{};
  ml::mlVec2 otherPixelB{};
  ml::mlVec2 otherPixelC{};
  const float otherRadius = CouchMarkerRadius(otherCamera);
  ml::mlVecMeSetLength(&along, otherRadius);
  ml::mlVecMeSetLength(&side, otherRadius);
  const mlVec& otherAt = *cursor::cursorInstGetPosition(otherCamera);
  MapToPixel(otherAt + side, &otherPixelC, &onScreenC);
  MapToPixel(otherAt - side, &otherPixelA, &onScreenA);
  MapToPixel(otherAt - along, &otherPixelB, &onScreenB);
  float right;
  if (onScreenB != 0) {
    right = otherPixelB.x;
  } else if (onScreenA != 0) {
    right = otherPixelA.x;
  } else if (onScreenC != 0) {
    right = otherPixelC.x;
  } else {
    *offScreen = 1;
    right = otherPixelB.x;
  }

  // The width needed: the larger margin of the two edges against 90 percent of the safe width.
  float spanX = right;
  if (left < OutputWidth() - right) {
    spanX = OutputWidth() - left;
  }
  const float fitX = (spanX / (ui::uiSafeAreaGetWidth() * kFitWidthShare)) * scale;

  // The height needed: the larger margin of the top and the bottom against the couch table's share of the safe height.
  const float top = std::min(otherPixelA.y, pixelA.y);
  float spanY = std::max(otherPixelC.y, pixelC.y);
  if (top < OutputHeight() - spanY) {
    spanY = OutputHeight() - top;
  }
  const float safeHeight = ui::uiSafeAreaGetHeight() - ui::uiSafeAreaGetBar();
  const float fitY = (spanY / (safeHeight * entityPincamGetCouchTuning()->fitHeight)) * scale;
  return std::max(fitY, fitX);
}
DETIP_NATIVE(sub_8239E458, entityMindPincam_meGetCouchSocialScreenFit);

namespace {

// A cursor's rank: 1 more without a partner, 2 more with its rank flag.
int32_t CursorRank(const cursor::cursorInst_s* cursor) {
  int32_t rank = cursor::cursorInstGetRemote(cursor) == 0 ? 1 : 0;
  if (cursor::cursorInstGetRankFlag(cursor) != 0) {
    rank += 2;
  }
  return rank;
}

// The direction from one point to another, sized to length.
mlVec SizeDirection(const mlVec& from, const mlVec& to, float length) {
  mlVec direction = to - from;
  ml::mlVecMeSetLength(&direction, length);
  return direction;
}

// Whether a focus left its start by more than 0.1 in x or z.
bool FocusMoved(const mlVec& start, const mlVec& focus) {
  const float dx = start.x - focus.x;
  if (dx < kFocusMovedBelow || dx > kFocusMovedAbove) {
    return true;
  }
  const float dz = start.z - focus.z;
  return dz < kFocusMovedBelow || dz > kFocusMovedAbove;
}

// The cursor's XUI scene closed, if it shows one.
void CloseCursorScene(cursor::cursorInst_s* cursor) {
  int32_t* scene = cursor::cursorInstGetXuiScene(cursor);
  if (*scene == -1) {
    return;
  }
  // The original also leaves the cursor in r5; the close reads only the system and the handle (the cursor keeps it
  // signed, -1 for none).
  ui::uiXuiSystemSceneClose(ui::uiSystemInstGetXuiSystem(), reinterpret_cast<uint32_t*>(scene));
  *scene = -1;
}

}  // namespace

// entityMindPincam_meGetCouchSocialFocusPositions(goal, first, second, focusA, focusB, radius, snap): where the couch
// camera focuses on the two players' cursors. With snap the focuses start on the cursors and, closer than two radii,
// are pushed apart to that (straight across when they meet, by the goal's blend start). Otherwise each cursor in rank
// order pulls its focus: onto itself when the cursor's marker token reaches at least the radius (the other focus then
// put two radii away), else just far enough to keep the cursor within the radius (and the other focus moved likewise);
// both focuses then sit at height 0. A cursor whose focus moved more than 0.1 in x or z closes its XUI scene. Returns
// whether a focus was set.
uint32_t entityMindPincam_meGetCouchSocialFocusPositions(actor::actorMindGoal_AvatarCamCouchSocial_s* goal, cursor::cursorInst_s* first, cursor::cursorInst_s* second, mlVec* focusA, mlVec* focusB, float radius, uint32_t snap) {
  const mlVec startA = *focusA;
  const mlVec startB = *focusB;
  uint32_t found = 0;

  if (snap != 0) {
    *focusA = *cursor::cursorInstGetPosition(first);
    *focusB = *cursor::cursorInstGetPosition(second);
    mlVec direction = *focusA - *focusB;
    direction.y = 0.0f;
    const float half = Length(direction) * 0.5f;
    if (half < radius) {
      if (half == 0.0f) {
        // Straight across the way the blend starts.
        const mlVec blendWay = goal->extra.blend.fromPos - goal->extra.blend.fromLookAt;
        direction = {-blendWay.z, 0.0f, blendWay.x};
      }
      ml::mlVecMeSetLength(&direction, radius - half);
      *focusA += direction;
      *focusB -= direction;
    }
    found = 1;
  } else {
    const bool firstLeads = CursorRank(first) < CursorRank(second);
    cursor::cursorInst_s* const cursors[2] = {firstLeads ? first : second, firstLeads ? second : first};
    mlVec* const focuses[2] = {firstLeads ? focusA : focusB, firstLeads ? focusB : focusA};
    for (uint32_t i = 0; i < 2; ++i) {
      const avatar::avatarInst_s* token = cursor::cursorMarkerGetActiveToken(cursor::cursorInstGetMarker(cursors[i]));
      const float reach = CursorAvatarOf(token)->size.current;
      mlVec* here = focuses[i];
      mlVec* there = focuses[(i + 1) % 2];
      const mlVec& at = *cursor::cursorInstGetPosition(cursors[i]);
      if (!(radius > reach)) {
        // The focus onto its cursor, the other two radii away.
        *here = at;
        *there = *here + SizeDirection(*here, *there, radius * kFocusSpread);
        found = 1;
        continue;
      }
      // The focus pulled toward its cursor until the cursor's token is within the radius, the other following.
      const float distance = DistanceXZ(*here, at) + reach;
      if (!(distance > radius)) {
        continue;
      }
      *here += SizeDirection(*here, at, distance - radius);
      *there = *here + SizeDirection(*here, *there, radius * kFocusSpread);
      found = 1;
    }
    focusA->y = 0.0f;
    focusB->y = 0.0f;
    if (found == 0) {
      return 0;
    }
  }

  if (FocusMoved(startA, *focusA)) {
    CloseCursorScene(first);
  }
  if (FocusMoved(startB, *focusB)) {
    CloseCursorScene(second);
  }
  return found;
}
DETIP_NATIVE(sub_8239E928, entityMindPincam_meGetCouchSocialFocusPositions);

namespace {

// A cursor's stick input on one camera axis this tick: the axis scaled by the clock scale of the controller's cursor's
// scene times the tick (0 while the scene's time stands still) and by the axis sensitivity, and for a local player by
// the axis sign.
float CursorCameraInput(const cursor::cursorInst_s* cursor, const float* (*axisOf)(const cursor::cursorController_s*), float tick) {
  const cursor::cursorController_s* controller = cursor::cursorInstGetController(cursor);
  const obj::objInst_s* player = cursor::cursorControllerGetPlayer(controller);
  const scene::sceneTimerWorkspace_s& clock = controller->cursor->base.scene->timer;
  const float* axis = axisOf(controller);
  const float speed = clock.pauseTimer > 0.0f ? 0.0f : clock.scale * tick;
  float input = (axis[0] * speed) * axis[2];
  const int8_t local = static_cast<int8_t>(obj::objIdIsLocal(player->_id.complete.key, player->_id.complete.save));
  if (local != -1) {
    input *= axis[3];
  }
  return input;
}

// The two cursors' input on an axis: the first cursor's unless it is 0.
float CouchCameraInput(const actor::actorMindGoal_AvatarCamCouchSocial_s* goal, const float* (*axisOf)(const cursor::cursorController_s*)) {
  const float tick = app::appGetDeltaTick();
  const float first = CursorCameraInput(goal->extra.cursorLocal, axisOf, tick);
  const float second = CursorCameraInput(goal->extra.cursorCouch, axisOf, tick);
  return first != 0.0f ? first : second;
}

// The pincam's wanted pitch kept between its lowest and the couch camera's highest.
float ClampCouchPitch(const entityBodyPincamInst_s* pincam) {
  return std::min(std::max(pincam->minPitch, pincam->wantedPitch), entityPincamGetCouchTuning()->highestPitch);
}

}  // namespace

// entityMindPincamGoalCouchSocial(mind, goal): the couch camera of two players on one screen. The camera manager is
// switched to the pincam's camera, the focus positions found (snapped on a reset) and the look at set 5 above their
// middle. A reset whose blend has ended puts back the couch camera kept from last time and aims the cursor's camera
// the same way. Otherwise, unless still blending in, the distance that fits both players on screen (each player's
// stick moving it in and out and up and down between resets) and the pitch above the ground are tended to, and the
// camera placed by pitch, yaw and distance from the look at. While blending, the camera and look at move from the
// blend start. The result goes to the pincam body, the mind, the kept couch camera and the shadows' focus. Returns 1.
uint32_t entityMindPincamGoalCouchSocial(entityMindPincamInst_s* mind, actor::actorMindGoal_AvatarCamCouchSocial_s* goal) {
  actor::actorMindGoal_AvatarCamCouchSocial_Extra_s& couch = goal->extra;
  auto* focus = CouchFocusOf(goal);
  avatar::avatarInst_s* avatar = mind->mind.actor;
  entityBodyPincamInst_s* pincam = PincamBody(avatar);
  const entityPincamCouchTuning_s* tuning = entityPincamGetCouchTuning();
  if (cam::camManGetWorkspace()->viewedCamera[0].get() != &pincam->virtualCamera) {
    cam::camManSetCameraViewX(0, kCouchCameraName);
  }
  const float dt = avatar->_timer.secs;
  mlVec pos;
  avatar::avatarPosGet(avatar, &pos);

  // The focus positions, snapped on a reset (which also starts the blend from the current camera).
  cursor::cursorInst_s* cursor = couch.cursorLocal;
  if (couch.firstTime != 0) {
    if (couch.timer != kCouchNoBlend) {
      couch.blend.fromLookAt = mind->banjoCam.oldLookAtPos;
      couch.blend.fromPos = pos;
    }
    focus->radius = cursor::cursorInstGetFocusReach(cursor) * kCouchRadiusShare;
  }
  mlVec* focusA = &focus->focusA;
  mlVec* focusB = &focus->focusB;
  const uint32_t found = entityMindPincam_meGetCouchSocialFocusPositions(goal, cursor, couch.cursorCouch, focusA, focusB, focus->radius, couch.firstTime != 0 ? 1u : 0u);

  // The look at: 5 above the focuses' middle; a new focus moves the camera with it.
  mlVec look = (*focusA + *focusB) * 0.5f;
  const float middleY = look.y;
  look.y += kCouchLookAbove;
  if (found != 0) {
    pos += look - mind->banjoCam.oldLookAtPos;
  }

  // The camera's distance, pitch and yaw as it stands.
  const mlVec toCamera = pos - look;
  const float distance = Length(toCamera);
  float pitchOut = 0.0f;
  ml::mlVecGetPitch(&toCamera, &pitchOut);
  float pitch = pitchOut * kDegreesPerRadian;
  float yawOut = 0.0f;
  ml::mlVecGetYawTo(focusB, focusA, &yawOut);
  const bool reset = couch.firstTime != 0;
  float yaw = yawOut * kDegreesPerRadian + kQuarterTurnDegrees;
  const bool twoPlayers = cursor::cursorControllerGetPlayerCount(cursor::cursorInstGetController(cursor)) == kCouchTwoPlayers;
  int32_t offScreen = 0;

  if (reset && couch.timer == kCouchNoBlend) {
    // The couch camera kept from last time, the cursor's camera (its partner's when it has one) aimed the same way.
    look = g_couchSaved.look;
    pos = g_couchSaved.pos;
    pitch = twoPlayers ? g_couchSaved.pitch : tuning->soloPitch;
    yaw = g_couchSaved.yaw;
    g_couchSaved.valid = 0;
    cursor::cursorInst_s* aimed = cursor;
    if (cursor::cursorInstGetRemote(aimed) != 0) {
      aimed = cursor::cursorInstGetPartnerCursor(aimed);
    }
    // The original hands the look at's height as the pitch, the pitch as the distance and the kept distance as the
    // height, in that order.
    cursor::cursorCameraSetTargetInfo(cursor::cursorInstGetCamera(aimed), &look.y, &pitch, &g_couchSaved.distance, &yaw, 0);
    cam::camVirt_s& camera = pincam->virtualCamera;
    camera.pos = pos;
    camera.rot = {-pitch, yaw + ml::kPi, 0.0f};
    cam::camMainWorkspace_s* main = cam::camMainGetWorkspace();
    main->viewIsDirty = 1;
    main->projIsDirty = 1;
    cam::camMainUpdate(render::renderGetDevice());
  } else {
    if (reset || couch.timer == kCouchNoBlend) {
      // The distance that fits both players on screen, and the wanted distance and pitch tended to.
      float fit;
      float most;
      float wantedDistance;
      float tilt;
      if (twoPlayers) {
        fit = entityMindPincam_meGetCouchSocialScreenFit(cursor, couch.cursorCouch, focusA, focusB, &offScreen, distance);
        const float aspect = FramingAspect();
        const float halfAngle = ((aspect * cam::camMainGetWorkspace()->fovY) * ml::kDegreesToRadians) * 0.5f;
        const float span = (DistanceXZ(*focusA, *focusB) + focus->radius) + focus->radius;
        most = (span / maths::mathTan(halfAngle)) * kCouchWidthMargin;
        if (offScreen != 0 && couch.firstTime != 0 && g_couchSaved.valid != 0) {
          fit = g_couchSaved.distance;
          g_couchSaved.valid = 0;
        }
        most = std::max(most, fit);
        entityBodyPincamInst_s* limits = PincamBody(avatar);
        limits->minDistance = fit;
        limits->maxDistance = most;
        if (couch.firstTime != 0) {
          pincam->wantedDistance = fit;
          wantedDistance = fit;
          tilt = entityMindPincam_meGetPitchAboveGround(avatar, &pos, &look, ClampCouchPitch(pincam));
          pincam->wantedPitch = tilt;
        } else {
          // Each player's stick moves the wanted distance (kept within the fit) and the wanted pitch.
          const float zoom = CouchCameraInput(goal, cursor::cursorControllerGetZoomAxis);
          const float clamped = std::min(std::max(fit, pincam->wantedDistance + zoom), most);
          pincam->wantedDistance = clamped;
          pincam->wantedPitch += CouchCameraInput(goal, cursor::cursorControllerGetTiltAxis);
          pincam->wantedPitch = ClampCouchPitch(pincam);
          const float tendRate = dt * kCouchTendRate;
          wantedDistance = entityMindPincam_meCalculatePincamGoalValue(pincam, distance, clamped, tendRate);
          if (offScreen != 0) {
            wantedDistance = std::max(wantedDistance, clamped);
          }
          const float aboveGround = entityMindPincam_meGetPitchAboveGround(avatar, &pos, &look, pincam->wantedPitch);
          tilt = entityMindPincam_meCalculatePincamGoalValue(pincam, pitch, aboveGround, tendRate);
        }
      } else {
        fit = entityMindPincam_meGetCouchSocialScreenFit(cursor, couch.cursorCouch, focusA, focusB, &offScreen, distance);
        float wanted = fit;
        if (offScreen != 0 && couch.firstTime != 0 && g_couchSaved.valid != 0) {
          wanted = g_couchSaved.distance;
          fit = wanted;
          g_couchSaved.valid = 0;
        }
        most = wanted * kCouchSoloStretch;
        if (fit > most) {
          most = fit;
          wanted = fit;
        }
        entityBodyPincamInst_s* limits = PincamBody(avatar);
        limits->minDistance = fit;
        limits->maxDistance = most;
        pincam->wantedDistance = wanted;
        if (couch.firstTime != 0) {
          wantedDistance = wanted;
          tilt = entityMindPincam_meGetPitchAboveGround(avatar, &pos, &look, tuning->soloPitch);
          pincam->wantedPitch = tilt;
        } else {
          const float tendRate = dt * kCouchSoloStretch;
          wantedDistance = entityMindPincam_meCalculatePincamGoalValue(pincam, distance, wanted, tendRate);
          if (offScreen != 0) {
            wantedDistance = std::max(wantedDistance, wanted);
          }
          const float aboveGround = entityMindPincam_meGetPitchAboveGround(avatar, &pos, &look, tuning->soloPitch);
          tilt = entityMindPincam_meCalculatePincamGoalValue(pincam, pitch, aboveGround, tendRate);
        }
      }
      focus->distance = std::max(std::min(std::max(fit, wantedDistance), most), kCouchLeastDistance);
      pitch = tilt;
    }
    // The camera placed from the look at by pitch, yaw and distance.
    pos = look;
    ml::mlVecFromPitchYawRad(&pos, pitch * ml::kDegreesToRadians, yaw * ml::kDegreesToRadians, focus->distance);
  }

  // Blending in: the camera and look at moved from the blend start by the time left.
  if (couch.timer > 0.0f) {
    couch.timer -= dt;
    if (couch.timer > 0.0f) {
      const float t = couch.timer / couch.blend.time;
      pos = Mix(pos, couch.blend.fromPos, t);
      look = Mix(look, couch.blend.fromLookAt, t);
    } else {
      couch.timer = kCouchNoBlend;
    }
  }

  // The result: the mind's look at, the pincam body's camera, the kept couch camera and the shadows' focus.
  SetMindLookAt(mind, look);
  SetBodyPosition(pincam, pos);
  SetBodyLookAt(pincam, look);
  g_couchSaved = {1, pos, look, pitch, yaw, focus->distance};
  SetShadowFocus({look.x, middleY, look.z});
  couch.firstTime = 0;
  pincam->snapToWanted = 1;
  return kGoalProcessing;
}
DETIP_NATIVE(sub_8239EFC0, entityMindPincamGoalCouchSocial);

static_assert(offsetof(actor::actorMindGoal_AvatarCamStaticPosition_s, extra) + sizeof(entityMindPincamFixedCam_s) <= sizeof(actor::actorMindGoal_AvatarCamStaticPosition_s));
static_assert(offsetof(actor::actorMindGoal_AvatarCamFrameAvatar_s, extra) + sizeof(entityMindPincamFollowCam_s) <= sizeof(actor::actorMindGoal_AvatarCamFrameAvatar_s));
static_assert(sizeof(actor::actorMindGoal_AvatarCamCouchSocial_Extra_s::unknown_10) == sizeof(entityMindPincamCouchFocus_s));

}  // namespace detip::native::entity
