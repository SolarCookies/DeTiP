// entity_strategy_pincam_tick, native: the pincam strategy's tick and camera placement, and (by the source file map,
// though they belong to the pinata strategy selector) the selector's can do tests and the save of its state.

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_mind.h"
#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_registry.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_runner.h"
#include "game/entity/entity_strategy/entity_strategy_pending_eat.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/serialise/serialise.h"
#include "ml/ml_constants.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_rsqrt.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

// The flag of a strategy's required flags that lets it be done in a sub garden; the body's flag byte set while the
// flags are checked (+1176, the same index of the body's flags).
constexpr uint32_t kFlagSubGarden = 136;

// The flags the flag test ignores (0x83DBE880, a word per flag, nonzero for a flag not checked). The first pinata body
// built sets them (entityStrategyPinataAnimalIgnoreFlag): the flags every new body starts with, which the strategies'
// parameter assets carry in the low bits of every flag word.
uint32_t gFlagsIgnored[kStrategyFlagCount] = {};

// The pincam strategy that holds a shot: the pincam is kept while it runs.
constexpr int32_t kStrategyIdPincamHold = 1022;

// The pincam strategies, from 1014: the camera goal each adds.
constexpr uint32_t kStrategyIdPincamFirst = 1014;
constexpr uint32_t kGoalNan = 0x7FC00000u;    // a quiet NaN: the bounded cam's original camera position, unset
constexpr float kBouncerFollow = 0.05f;       // 0x820CC434
constexpr float kHeadOffset = 0.2f;           // 0x820C92DC

// The camera's field of view in degrees (g_camMainWorkspace +552, 0x82C34F70) and half a degree in radians.
constexpr float kHalfDegreeInRadians = 0.0087266462f;  // 0x82161298: pi / 360

// The shots: 2 frames the two avatars side on, 3 to 7 turn the camera by a fixed yaw from the subject's facing.
constexpr int32_t kShotTwoShot = 2;
constexpr int32_t kShotLeftSixth = 3;
constexpr int32_t kShotRightSixth = 4;
constexpr int32_t kShotFront = 5;
constexpr int32_t kShotLeft = 6;
constexpr int32_t kShotRight = 7;

constexpr float kSixthPi = 0.5235988f;           // 0x821613CC
constexpr float kMinusSixthPi = -0.5235988f;     // 0x8216148C

// The frame avatar and static position cams keep their settings in goal data the actor module has not laid out yet
// (the guest's goal +20 on): laid out here as the pincam fills them.
struct PincamFrameAvatarExtra_s {
  uint32_t enabled;                  // +20
  uint32_t flag;                     // +24 the pincam's camera flag
  Ptr<avatar::avatarInst_s> target;  // +28
  ml::mlVec point;                   // +32
};

struct PincamStaticPositionExtra_s {
  uint32_t enabled;  // +20
  uint32_t flag;     // +24 the pincam's camera flag
  float values[6];   // +28
};

static_assert(sizeof(PincamFrameAvatarExtra_s) <= sizeof(actor::actorMindGoal_AvatarCamFrameAvatar_s::extra));
static_assert(sizeof(PincamStaticPositionExtra_s) <= sizeof(actor::actorMindGoal_AvatarCamStaticPosition_s::extra));

entityStrategyPincamInst_s* AsPincam(actor::actorStrategyInst_s* strategy) {
  return reinterpret_cast<entityStrategyPincamInst_s*>(strategy);
}

// The camera placed back from lookAt along rot (meCalculateCameraPosition); returns its distance. The original also
// passes -1 in f3, which the callee never reads.
float CalculateCameraPosition(const ml::mlVec* lookAt, float distance, float scale, const ml::mlRot_s* rot, ml::mlVec* out) {
  return entityStrategyPincam_meCalculateCameraPosition(lookAt, distance, scale, rot, out);
}

// Shot 2: both avatars' cylinders measured, the look at placed between them (from the first, at the mean of the
// distance and the two radii) at their mean height, the camera side on to the target. Returns the distance.
float FrameTwoShot(avatar::avatarInst_s* target, avatar::avatarInst_s* other, ml::mlVec* lookAt, ml::mlRot_s* rot) {
  avatar::avatarInst_s* pair[2] = {target, other};
  float radii[2];
  float heights[2];
  ml::mlVec bases[2];
  for (uint32_t i = 0; i < 2; ++i) {
    avatar::avatarInst_s* avatar = pair[i];
    avatar::avatarExtentUpdateAnimatedCylinderFromVolumeMask(avatar, 0xFFFFFFFFu);
    const avatar::avatarExtentCylinder_s& cylinder = avatar->_extent.animatedCylinder;
    const float span = cylinder.above - cylinder.below;
    const float radius = avatar->scale.z * cylinder.radius;
    bases[i] = cylinder.base;
    const float height = span * avatar->scale.y;
    radii[i] = std::fabs(radius);
    heights[i] = std::fabs(height);
  }
  const float firstX = bases[0].x;
  const float firstZ = bases[0].z;
  const float dx = bases[1].x - firstX;
  const float dy = bases[1].y - bases[0].y;
  const float dz = bases[1].z - firstZ;
  const float radiusA = radii[0];
  const float radiusB = radii[1];
  const float lengthSquared = (dx * dx + dy * dy) + dz * dz;
  const float distance = ((std::sqrt(lengthSquared) + radiusA) + radiusB) * 0.5f;
  const float inverse = ml::mlFastInvSqrt(lengthSquared);
  const float along = distance - radiusA;
  lookAt->x = inverse * dx * along + firstX;
  lookAt->y = (heights[1] + heights[0]) * 0.5f;
  lookAt->z = dz * inverse * along + firstZ;
  avatar::avatarRotGetPYR(target, rot);
  rot->y -= ml::kHalfPi;
  return distance;
}

// An avatar's volume unit as the db module types the same record (db::dbModelVolume_s).
const db::dbModelVolume_s* AsDbVolume(const avatar::avatarVolumeUnit_s* unit) {
  return reinterpret_cast<const db::dbModelVolume_s*>(unit);
}

// The subject's look at from its volumes: with two matching units (all volumes, then the second kind) the blend of
// their sphere centres and the mean of their radii, with one its centre and radius. Returns the distance, or distance
// unchanged with neither.
float LookAtSubject(avatar::avatarInst_s* subject, float blend, float distance, ml::mlVec* lookAt, ml::mlVec* direction) {
  avatar::avatarRotGetDirectionVector(subject, direction);
  const avatar::avatarVolumeUnit_s* first = avatar::avatarVolumeGetFirstVolumeUnitMatching(subject, 0xFFFFFFFFu, 0, 0, 1);
  // The original sets only r5 and r6 here: r4 and r7 are what the first call left, its -1 and 1.
  const avatar::avatarVolumeUnit_s* second = avatar::avatarVolumeGetFirstVolumeUnitMatching(subject, 0xFFFFFFFFu, 0, 1, 1);
  model::modelInst_s* model = subject->_model.draw;
  const anim::animPose_s* pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
  const ml::mlMtx44* basis = &subject->_mtx.basis;
  if (first != nullptr && second != nullptr) {
    ml::mlVec centreA;
    ml::mlVec centreB;
    const float radiusA = db::meSphereTransform(AsDbVolume(first), basis, pose, &centreA);
    const float radiusB = db::meSphereTransform(AsDbVolume(second), basis, pose, &centreB);
    const float keep = 1.0f - blend;
    *lookAt = centreB * keep + centreA * blend;
    return (radiusB + radiusA) * 0.5f;
  }
  const avatar::avatarVolumeUnit_s* unit = first != nullptr ? first : second;
  if (unit == nullptr) {
    return distance;
  }
  return db::meSphereTransform(AsDbVolume(unit), basis, pose, lookAt);
}

}  // namespace

// entityStrategyPinataAnimalIgnoreFlag(flag): the flag test leaves the flag out from now on. Native only: the first
// pinata body built writes the table's words inline (_pinataactorBodyInstConstruct).
void entityStrategyPinataAnimalIgnoreFlag(uint32_t flag) {
  gFlagsIgnored[flag] = 1;
}

// meCheckFlags(actor, required, forbidden): 1 when the body has every required flag and none of the forbidden ones
// (flags in the ignored table do not count); 0 at once in a sub garden for an entry that is not allowed there. The body
// is marked while it is checked.
int32_t meCheckFlags(avatar::avatarInst_s* actor, const uint8_t* required, const uint8_t* forbidden) {
  pinataactor::pinataactorBodyInst_s* body = pinataactor::PinataBodyOf(ActorBody(actor));
  if (support::supportSceneIsThisASubGardenScene(actor->scene) != 0 && required[kFlagSubGarden] == 0) {
    return 0;
  }
  body->flags[kFlagSubGarden] = 1;
  int32_t met = 1;
  for (uint32_t j = 0; j < kStrategyFlagCount; ++j) {
    if (required[j] != 0 && body->flags[j] == 0 && gFlagsIgnored[j] == 0) {
      met = 0;
      break;
    }
  }
  if (met != 0) {
    for (uint32_t j = 0; j < kStrategyFlagCount; ++j) {
      if (forbidden[j] != 0 && body->flags[j] != 0 && gFlagsIgnored[j] == 0) {
        met = 0;
        break;
      }
    }
  }
  body->flags[kFlagSubGarden] = 0;
  return met;
}
DETIP_NATIVE(sub_824C0958, meCheckFlags);

// meCallCanDoFunc(strategy, actor, entry): 0 when the actor's flags rule the strategy out, else its CanDo slot's
// answer (1 for a strategy without one; a custom strategy's runner is asked by its id).
float meCallCanDoFunc(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, entityStrategyPinataSelectorEntry_s* entry) {
  if (meCheckFlags(actor, entry->required, entry->forbidden) == 0) {
    return 0.0f;
  }
  if (custom::IsCustom(entry->id)) {
    return custom::CanDo(strategy, entry->id);
  }
  entityStrategyPinataAnimalScoreFunc canDo = entry->canDo;
  if (canDo != nullptr) {
    return canDo(strategy);
  }
  return 1.0f;
}
DETIP_NATIVE(sub_824C0A78, meCallCanDoFunc);

// meCanDo(strategy, strategyId, selector, outEntry): the strategy's entry in the selector (null for none) in outEntry;
// 1 when the actor's tag class may do it and its can do answer is not 0, else 0.
int32_t meCanDo(entityStrategyPinataAnimalInst_s* strategy, int32_t strategyId, entityStrategyPinataSelector_s* selector, entityStrategyPinataSelectorEntry_s** outEntry) {
  const uint32_t count = selector->count;
  avatar::avatarInst_s* actor = Actor(strategy);
  entityStrategyPinataSelectorEntry_s* table = selector->table;
  entityStrategyPinataSelectorEntry_s* entry = nullptr;
  for (uint32_t i = 0; i < count; ++i) {
    if (table[i].id == strategyId) {
      entry = &table[i];
      break;
    }
  }
  *outEntry = entry;
  if (entry == nullptr) {
    return 0;
  }
  const uint32_t type = actor->_pinata.tagClass;
  int32_t allowed = 0;
  if (type == 0) {
    allowed = entry->allowedForType0;
  } else if (type == 2) {
    allowed = entry->allowedForType2;
  } else {
    return 0;
  }
  if (allowed == 0) {
    return 0;
  }
  const float canDo = meCallCanDoFunc(strategy, actor, entry);
  return canDo == 0.0f ? 0 : 1;
}
DETIP_NATIVE(sub_824C0AF8, meCanDo);

// entityStrategyPinataSelectorInst_Serialise(stream, selector): staticTableActiveEntryIndex and priorityNextStrategy
// (36 bytes on the guest; the second through the enum macro, which drops its result).
int32_t entityStrategyPinataSelectorInst_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataSelector_s* selector) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entityStrategyPinataSelector_s));
  serialise::RWInt(stream, &selector->staticTableActiveEntryIndex, "staticTableActiveEntryIndex");
  serialise::RWIntLeaveSuccess(stream, &selector->priorityNextStrategy, "priorityNextStrategy");
  return 1;
}
DETIP_NATIVE(sub_824C0BA8, entityStrategyPinataSelectorInst_Serialise);

// entityStrategyPinataSelectorEntryInst_Serialise(stream, entry): a selector's runtime entry (8 bytes):
// repeatFailedTimer.
int32_t entityStrategyPinataSelectorEntryInst_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataSelectorEntryInst_s* entry) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entityStrategyPinataSelectorEntryInst_s));
  serialise::RWFloat(stream, &entry->repeatFailedTimer, "repeatFailedTimer");
  return 1;
}
DETIP_NATIVE(sub_824C0C90, entityStrategyPinataSelectorEntryInst_Serialise);

// _entityStrategyPincamTick(strategy): a pincam nothing holds or keeps (and not holding a shot) removes itself;
// otherwise the actor strategy ticks and the tick is noted.
void _entityStrategyPincamTick(actor::actorStrategyInst_s* strategy) {
  entityStrategyPincamInst_s* pincam = AsPincam(strategy);
  avatar::avatarInst_s* actor = strategy->actor;
  if (static_cast<int32_t>(strategy->strategyId) != kStrategyIdPincamHold && ActorMind(actor)->focalActor == nullptr && pincam->focalAvatar1 == nullptr) {
    scene::sceneAvatarRemoveInstX(actor);
    return;
  }
  actor::_actorStrategyTick(strategy);
  pincam->firstTick = 0;
}
DETIP_NATIVE(sub_824C0D28, _entityStrategyPincamTick);

// _entityStrategyPincamInstInitialiseStrategy(strategy, strategyId, previousId): the camera goal of the pincam strategy
// (1014 to 1024) added to the pincam's mind and filled from the strategy's settings: the bouncer board cam, the bounded
// cam, a camera shot (placed by meGetCameraShotCameraPosition), the couch social cam, the focal actor cam, the frame
// avatar cam, the head cam, the static position cam, the totem cam or the fight cam. 1019 adds nothing.
void _entityStrategyPincamInstInitialiseStrategy(actor::actorStrategyInst_s* strategy, uint32_t strategyId, [[maybe_unused]] uint32_t previousId) {
  entityStrategyPincamInst_s* pincam = AsPincam(strategy);
  avatar::avatarInst_s* actor = strategy->actor;
  actor::actorMindInst_s* mind = ActorMind(actor);
  switch (strategyId - kStrategyIdPincamFirst) {
    case 0: {
      // The goal's direction, speed and progress words take float values here.
      auto* goal = GoalAs<actor::actorMindGoal_AvatarCamBouncerBoardCam_s>(AddGoal(mind, actor::actorMindGoalId_AvatarCamBouncerBoardCam));
      goal->extra.focalAvatar = pincam->focalAvatar1;
      goal->extra.direction = std::bit_cast<int32_t>(1.0f);
      goal->extra.speed = std::bit_cast<int32_t>(kBouncerFollow);
      goal->extra.progress = std::bit_cast<int32_t>(0.0f);
      return;
    }
    case 1: {
      auto* goal = GoalAs<actor::actorMindGoal_AvatarCamBoundedCam_s>(AddGoal(mind, actor::actorMindGoalId_AvatarCamBoundedCam));
      goal->extra.focalAvatar = pincam->focalAvatar1;
      goal->extra.origCamPos = {std::bit_cast<float>(kGoalNan), std::bit_cast<float>(kGoalNan), std::bit_cast<float>(kGoalNan)};
      goal->extra.topLeftBound = pincam->topLeftBound;
      goal->extra.bottomRightBound = pincam->bottomRightBound;
      return;
    }
    case 2: {
      auto* goal = GoalAs<actor::actorMindGoal_CameraShot_s>(actor::actorMindGoalAddToHead(mind, actor::actorMindGoalId_CameraShot));
      goal->extra.timePeriod = pincam->timePeriod;
      const float scale = pincam->distanceScale;
      const float blend = pincam->headBodyBlend;
      entityStrategyPincam_meGetCameraShotCameraPosition(actor, pincam->focalAvatar1, pincam->focalAvatar2, pincam->cameraShot, pincam->focalPosition, scale, blend, goal);
      return;
    }
    case 3: {
      auto* goal = GoalAs<actor::actorMindGoal_AvatarCamCouchSocial_s>(AddGoal(mind, actor::actorMindGoalId_AvatarCamCouchSocial));
      // The goal's +64 and +68 (bytes 28 to 35 of the data the actor module has not named) are cleared.
      std::memset(&goal->extra.unknown_10[28], 0, 4);
      goal->extra.firstTime = 1;
      std::memset(&goal->extra.unknown_10[32], 0, 4);
      // The couch cam's two cursors take the two avatars.
      goal->extra.cursorLocal = reinterpret_cast<cursor::cursorInst_s*>(pincam->focalAvatar1.get());
      goal->extra.cursorCouch = reinterpret_cast<cursor::cursorInst_s*>(pincam->focalAvatar2.get());
      const float distance = pincam->blendTimer;
      goal->extra.timer = distance;
      goal->extra.blend.time = distance;
      goal->extra.blend.fromLookAt = {};
      goal->extra.blend.fromPos = {};
      return;
    }
    case 4: {
      auto* goal = GoalAs<actor::actorMindGoal_AvatarCamAttachedToFocalActor_s>(AddGoal(mind, actor::actorMindGoalId_AvatarCamAttachedToFocalActor));
      goal->extra.firstTime = 1;
      goal->extra.focalAvatar = pincam->focalAvatar1;
      goal->extra.applyDamping = pincam->cameraFlag;
      const float distance = pincam->blendTimer;
      goal->extra.timer = distance;
      goal->extra.blend.time = distance;
      goal->extra.blend.fromLookAt = {};
      goal->extra.blend.fromPos = {};
      return;
    }
    case 6: {
      auto* goal = GoalAs<actor::actorMindGoal_AvatarCamFrameAvatar_s>(AddGoal(mind, actor::actorMindGoalId_AvatarCamFrameAvatar));
      auto* extra = reinterpret_cast<PincamFrameAvatarExtra_s*>(&goal->extra);
      extra->enabled = 1;
      extra->target = pincam->focalAvatar1;
      extra->flag = pincam->cameraFlag;
      extra->point = pincam->framePoint;
      return;
    }
    case 7: {
      auto* goal = GoalAs<actor::actorMindGoal_AvatarCamAttachedToHead_s>(actor::actorMindGoalAddToHead(mind, actor::actorMindGoalId_AvatarCamAttachedToHead));
      avatar::avatarInst_s* avatar = pincam->focalAvatar1;
      goal->extra.cameraInPosition = 0;
      goal->runtime.blend = kHeadOffset;
      goal->extra.avatar = avatar;
      return;
    }
    case 8: {
      auto* goal = GoalAs<actor::actorMindGoal_AvatarCamStaticPosition_s>(AddGoal(mind, actor::actorMindGoalId_AvatarCamStaticPosition));
      auto* extra = reinterpret_cast<PincamStaticPositionExtra_s*>(&goal->extra);
      extra->enabled = 1;
      extra->flag = pincam->cameraFlag;
      for (uint32_t i = 0; i < 6; ++i) {
        extra->values[i] = pincam->staticPosition[i];
      }
      return;
    }
    case 9: {
      auto* goal = GoalAs<actor::actorMindGoal_AvatarCamTotemCam_s>(AddGoal(mind, actor::actorMindGoalId_AvatarCamTotemCam));
      avatar::avatarInst_s* avatar = pincam->focalAvatar1;
      goal->extra.firstTime = 1;
      goal->extra.focusedOnHead = 0;
      goal->extra.focalAvatar = avatar;
      goal->extra.adjustHeight = pincam->adjustHeight;
      return;
    }
    case 10: {
      auto* goal = GoalAs<actor::actorMindGoal_AvatarCamFight_s>(AddGoal(mind, actor::actorMindGoalId_AvatarCamFight));
      goal->extra.avatar1 = pincam->focalAvatar1;
      goal->extra.firstTime = 1;
      goal->extra.timer = 0.0f;
      goal->extra.avatar2 = pincam->focalAvatar2;
      goal->extra.topLeftBound = pincam->topLeftBound;
      goal->extra.bottomRightBound = pincam->bottomRightBound;
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_824C0DA8, _entityStrategyPincamInstInitialiseStrategy);

// entityStrategyPincam_meCalculateCameraPosition(target, distance, scale, rot, out): the camera placed back from target
// along rot (pitch, yaw) by the distance that frames it in the field of view (distance over tan(fov / 2)) times scale;
// returns that length.
float entityStrategyPincam_meCalculateCameraPosition(const ml::mlVec* target, float distance, float scale, const ml::mlRot_s* rot, ml::mlVec* out) {
  const float halfFov = cam::camMainGetWorkspace()->fovY * kHalfDegreeInRadians;
  const float tangent = maths::mathTan(halfFov);
  const float framed = distance / tangent;
  ml::mlVec offset{0.0f, 0.0f, 0.0f};
  const float length = framed * scale;
  ml::mlVecFromPitchYawRad(&offset, rot->p, rot->y, length);
  *out = *target + offset;
  return length;
}
DETIP_NATIVE(sub_824C1668, entityStrategyPincam_meCalculateCameraPosition);

// entityStrategyPincam_meGetCameraShotCameraPosition(actor, target, other, shot, subjectKind, scale, blend, goal): the
// camera shot goal filled: the look at (between the two avatars for shot 2, else from the subject's volumes: the target
// for kind 0, the other for kind 1), the camera placed from it along the subject's facing turned by the shot's yaw,
// then with an actor a second look at halfway between the actor and the first, from the mean of both rotations.
void entityStrategyPincam_meGetCameraShotCameraPosition(avatar::avatarInst_s* actor, avatar::avatarInst_s* target, avatar::avatarInst_s* other, int32_t shot, int32_t subjectKind, float scale, float blend, actor::actorMindGoal_CameraShot_s* goal) {
  ml::mlVec lookAt{0.0f, 0.0f, 0.0f};
  ml::mlRot_s rot{0.0f, 0.0f, 0.0f};
  ml::mlVec camera{0.0f, 0.0f, 0.0f};
  // The subject's direction vector; for other shots the turn is read from it before it is written (zero here).
  ml::mlVec vectors{};
  float distance = 0.0f;
  avatar::avatarInst_s* subject = nullptr;
  if (subjectKind == 0) {
    subject = target;
  } else if (subjectKind == 1) {
    subject = other;
  }

  bool lookAtSubject = true;
  float pitchTurn = 0.0f;
  float yawTurn = 0.0f;
  float rollTurn = 0.0f;
  switch (shot) {
    case kShotTwoShot:
      subject = target;
      yawTurn = -ml::kHalfPi;
      distance = FrameTwoShot(target, other, &lookAt, &rot);
      lookAtSubject = false;
      break;
    case kShotLeftSixth:
      yawTurn = kMinusSixthPi;
      break;
    case kShotRightSixth:
      yawTurn = kSixthPi;
      break;
    case kShotFront:
      break;
    case kShotLeft:
      yawTurn = -ml::kHalfPi;
      break;
    case kShotRight:
      yawTurn = ml::kHalfPi;
      break;
    default:
      // Retail quirk: any other shot turns by whatever the frame held where the direction vector goes, never written
      // before this read.
      rollTurn = vectors.z;
      yawTurn = vectors.y;
      pitchTurn = vectors.x;
      break;
  }

  if (subject != nullptr && lookAtSubject) {
    distance = LookAtSubject(subject, blend, distance, &lookAt, &vectors);
    avatar::avatarRotGetPYR(subject, &rot);
    rot = {pitchTurn + rot.p, yawTurn + rot.y, rollTurn + rot.r};
  }

  const float length = CalculateCameraPosition(&lookAt, distance, scale, &rot, &camera);
  if (actor == nullptr) {
    return;
  }
  ml::mlVec actorPos;
  avatar::avatarPosGet(actor, &actorPos);
  ml::mlRot_s actorRot;
  avatar::avatarRotGetPYR(actor, &actorRot);
  ml::mlVec offset{0.0f, 0.0f, 0.0f};
  const float actorYaw = actorRot.y;
  const float actorPitch = actorRot.p;
  ml::mlVecFromPitchYawRad(&offset, actorPitch, actorYaw, length);
  float shotYaw = rot.y;
  const float shotPitch = rot.p;
  const float actorRoll = actorRot.r;
  const float shotRoll = rot.r;
  ml::mlRot_s mean{(shotPitch + actorPitch) * 0.5f, (shotYaw + actorYaw) * 0.5f, (actorRoll + shotRoll) * 0.5f};
  ml::mlVec secondLookAt;
  secondLookAt = (actorPos - offset + lookAt) * 0.5f;
  CalculateCameraPosition(&secondLookAt, distance, scale, &mean, &secondLookAt);

  // The shot's yaw taken the short way round from the actor's: past half a turn, mirrored about the mean.
  const float turn = shotYaw - actorYaw;
  const float meanYaw = mean.y;
  if (turn > ml::kPi || turn < -ml::kPi) {
    shotYaw = (meanYaw - actorYaw) + meanYaw;
  }
  goal->extra.startingPosition = actorPos;
  goal->extra.midPoint = secondLookAt;
  goal->extra.requiredPosition = camera;
  goal->extra.startingRotation.p = actorPitch;
  goal->extra.startingRotation.y = actorYaw;
  goal->extra.startingRotation.r = actorRoll;
  goal->extra.midRotation.p = mean.p;
  goal->extra.midRotation.y = meanYaw;
  goal->extra.midRotation.r = mean.r;
  goal->extra.requiredRotation = {shotPitch, shotYaw, shotRoll};
  goal->extra.spliceT = 0.0f;
  goal->runtime.time = 0.0f;
}
DETIP_NATIVE(sub_824C10C0, entityStrategyPincam_meGetCameraShotCameraPosition);

}  // namespace detip::native::entity
