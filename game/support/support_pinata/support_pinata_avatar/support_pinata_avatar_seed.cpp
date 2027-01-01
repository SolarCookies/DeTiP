// support_pinata_avatar_seed, native: seeds launched from their parent plants and helpers: where on the garden's
// diggable surface a seed can land (a spread of tries about the launch direction, inside the surface and away from the
// parent), and the seeds made and sent flying.

#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/db/db.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/ml/ml_serialise.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_avatar_pending.h"
#include "game/support/support_pinata_avatar_support.h"
#include "game/support/support_pinata_msg.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_rsqrt.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"

namespace detip::native::support {

using namespace pinata_avatar;

namespace {

// The seed locator of a parent, the tag class of seeds, the game event a helper's seed raises and the message that
// asks a parent the speed it launches with (+4 the speed).
constexpr uint32_t kLocatorSeed = 20;
constexpr int32_t kTagClassSeed = 28;
constexpr uint32_t kGameEventSeedLaunched = 14;
constexpr uint32_t kMsgGetLaunchSpeed = 411;

// A launched seed's state (+3792) and action (+3796), as its entity class keeps them.
constexpr uint32_t kSeedStateOffset = 3792;
constexpr uint32_t kSeedActionOffset = 3796;
constexpr uint32_t kSeedStateFlying = 2;
constexpr uint32_t kSeedActionLaunched = 7;

// The diggable surface's corner vertices.
constexpr int32_t kSurfaceVertexMax = 128;

constexpr float kFullTurn = 360.0f;                                    // 0x82161460
constexpr float kLaunchYaw = 45.0f;                                    // 0x820E74E4
constexpr float kExclusion = 8.0f;                                     // 0x82152408
constexpr float kOffsetScale = 2.5f;                                   // 0x820E75DC
constexpr float kThrowSpread = 100.0f;                                 // 0x8215C72C
constexpr float kThrowOffset = 50.0f;                                  // 0x820E74EC
constexpr float kThrowUp = 60.0f;                                      // 0x821611C0
constexpr float kThrowUpMin = 20.0f;                                   // 0x8215C718
constexpr float kDegrees = std::bit_cast<float>(0x3C8EFA35u);          // 0x821611E0, pi / 180
constexpr float kPitchRange = std::bit_cast<float>(0xBE860A92u);       // 0x821618DC, -pi / 12
constexpr float kDistanceToSpeed = std::bit_cast<float>(0xC37A0000u);  // 0x821618E0, -250
constexpr float kGravity = std::bit_cast<float>(0xBB83126Fu);          // 0x821618E4, -0.004

// The rotation a generated seed is made with (zeroRot, 0x8211A2EC).
constexpr ml::mlRot_s kZeroRot{};

// The stats of a helper's own juice (its pinata actor part's juice, guest +0xAD0, the data at its +0), null without a
// unit. The pinata actor's part follows the actor's (pinataactor_support.h has it, but its pending declarations clash
// with the avatar support headers, so it is not included here).
const stats::statsCommon_s* HelperStats(avatar::avatarInst_s* helper) {
  const uint32_t actorEnd = entity::avatar_support::AvatarPartOffset<actor::actorInst_s>() + static_cast<uint32_t>(sizeof(actor::actorInst_s));
  const uint32_t offset = PartOffset<pinataactor::pinataactorInst_s>(actorEnd);
  const auto* part = reinterpret_cast<const pinataactor::pinataactorInst_s*>(reinterpret_cast<const uint8_t*>(helper) + offset);
  const stats::statsManagerUnit_s* unit = part->juice.statsUnit;
  return unit != nullptr ? unit->common.get() : nullptr;
}

// A seed's spawn point: its parent's seed locator (position and rotation), or the parent's own when it has none. A
// thrown seed takes the locator's position from the parent's matrix and pose, a helper's seed from the avatar's
// locator call.
void SpawnPoint(avatar::avatarInst_s* parent, ml::mlVec* pos, ml::mlRot_s* rot, bool byWorldLocator) {
  const db::dbLocatorUnit_s* locator = avatar::avatarModelLocatorGetFirst(parent, kLocatorSeed);
  if (locator == nullptr) {
    avatar::avatarPosGet(parent, pos);
    avatar::avatarRotGetPYR(parent, rot);
    return;
  }
  if (byWorldLocator) {
    db::dbLocatorGetPosition(locator, &parent->_mtx.basis, ModelPose(parent), pos);
  } else {
    avatar::avatarModelLocatorGetPosition(parent, locator, pos);
  }
  avatar::avatarModelLocatorGetRotation(parent, locator, rot);
}

// The seed of tag made at the spawn point, scaled like its parent when its stats say so (else by its parent's juice
// scale), aged 0. The stats unit is closed (its use count dropped) without a null check, as everywhere in the pinata
// code.
avatar::avatarInst_s* MakeSeed(int32_t tag, avatar::avatarInst_s* parent, const ml::mlVec* pos, const ml::mlRot_s* rot) {
  stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
  const stats::statsCommon_s* stats = unit->common;
  app::appScene_s* scene = parent->scene;
  float scale;
  if (stats::statsCommonGetTakesProducerScale(stats) != 0) {
    scale = parent->scale.z;
  } else {
    // Retail reads the scale through a null juice too (guest address 416); natively that gives 0.
    const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(parent);
    scale = juice != nullptr ? juice->gameScale : 0.0f;
  }
  avatar::avatarInst_s* seed = spawn::spawn_supportPinataCreateGeneralEx(scene, pos, rot, tag, 0u, 0, scale, 0.0f);
  --unit->refCount;
  return seed;
}

// A launched seed's state, action and velocity set, as the original writes them into the seed's own fields.
void SetFlying(avatar::avatarInst_s* seed, const ml::mlVec& velocity) {
  *ClassField<uint32_t>(seed, kSeedStateOffset) = kSeedStateFlying;
  *ClassField<uint32_t>(seed, kSeedActionOffset) = kSeedActionLaunched;
  entity::avatar_support::PinataAvatarOf(seed)->velocity = velocity;
}

// A random offset of 0.5 to 3 either way, never 0 (drawn again until it is not).
float RandomOffset() {
  float offset = 0.0f;
  do {
    const float side = RandomUnit();
    const int32_t sign = side > 0.5f ? 1 : -1;
    const float amount = RandomUnit();
    offset = (amount * kOffsetScale + 0.5f) * static_cast<float>(sign);
  } while (offset == 0.0f);
  return offset;
}

// meGetTargetPos(scene, out, origin, yaw, distance, dir): where a seed launched from origin along dir (turned by yaw
// degrees) at the speed for distance lands: along dir when it is steep enough, else in a random direction; nonzero
// (and the landing height on the surface) when the point is on the garden's diggable surface.
uint32_t meGetTargetPos(app::appScene_s* scene, ml::mlVec* out, const ml::mlVec* origin, float yaw, float distance, ml::mlVec* dir) {
  const float turn = yaw == 0.0f ? 0.0f : yaw * kDegrees;
  const diggablesurface::diggablesurfaceInst_s* surface = DiggableSurfaceOfGarden(scene->game->garden);
  ml::mlVec low;
  ml::mlVec high;
  diggablesurface::diggablesurfaceInstGetWorldPositionFromVertexCoords(surface, 0, 0, &low);
  diggablesurface::diggablesurfaceInstGetWorldPositionFromVertexCoords(surface, kSurfaceVertexMax, kSurfaceVertexMax, &high);
  const float speed = std::sqrt(std::fabs((distance * 2.0f) * kGravity));
  const int32_t steps = ml::fpu::ConvertToInt32TowardZero(std::fabs(speed * kDistanceToSpeed));
  if (LengthXZ(*dir) < Length(*dir) * 0.5f) {
    const float r1 = RandomUnit();
    const float r2 = RandomUnit();
    *dir = {};
    ml::mlVecFromPitchYawRad(dir, r2 * kPitchRange - ml::kQuarterPi, r1 * ml::kTwoPi - ml::kPi, static_cast<float>(steps));
  } else {
    ml::mlVecMeSetLength(dir, static_cast<float>(steps));
  }
  if (!(turn == 0.0f)) {
    ml::mlVecRotateYaw(dir, dir, turn);
  }
  *out = *origin + *dir * speed;
  if (out->x < low.x || !(out->x < high.x) || out->z < low.z || !(out->z < high.z)) {
    return 0;
  }
  out->y = diggablesurface::diggablesurfaceInstGetSurfaceHeightFromWorldPosition(surface, out);
  return 1;
}
DETIP_NATIVE(sub_82568518, meGetTargetPos);

// meCheckEdgeTrgPos(origin, maxYaw, out, edge, dir, parentWp): how far a seed may go at the edge of its launch spread:
// edge less the length of the direction from origin to the parent when the spread's both edges (dir from the parent,
// turned by maxYaw each way) point the same way as it, else edge plus that length.
void meCheckEdgeTrgPos(const ml::mlVec* origin, float maxYaw, float* out, float edge, const ml::mlVec* dir, const ml::mlVec* parentWp) {
  ml::mlVec toParent = *parentWp - *origin;
  toParent *= ml::mlFastInvSqrt(LengthSq(toParent));
  const ml::mlVec back = *origin - *dir;
  const auto faces = [&](float yaw) {
    ml::mlVec turned;
    ml::mlVecRotateYaw(&turned, &back, yaw);
    return Dot(*parentWp + turned, toParent) > 0.0f;
  };
  const float length = Length(toParent);
  *out = faces(maxYaw) && faces(-maxYaw) ? edge - length : length + edge;
}
DETIP_NATIVE(sub_825687E8, meCheckEdgeTrgPos);

}  // namespace

// supportPinataAvatarSeedCanLaunch(scene, origin, yaw, launch, tries, pos, dir): nonzero when a seed launched from
// origin can land on the surface: without a launch yaw (or a single try) straight along dir, else at up to tries / 2
// angles either side of dir (first turning one way, then the other). The angle that worked goes to yaw and the landing
// point to pos, when given. (The original also takes a word between tries and pos that it never reads.)
uint32_t supportPinataAvatarSeedCanLaunch(app::appScene_s* scene, const ml::mlVec* origin, float* yaw, const supportPinataAvatarSeedLaunchData_s* launch, uint32_t tries, ml::mlVec* pos, ml::mlVec* dir) {
  ml::mlVec target = launch->parentWp;
  const float maxYaw = launch->seedMaxLaunchYaw;
  const float parentExclusion = launch->parentExclusionRadius;
  float angle = 0.0f;
  if (maxYaw == 0.0f || static_cast<int32_t>(tries) <= 1) {
    if (meGetTargetPos(scene, &target, origin, 0.0f, parentExclusion, dir) == 0) {
      return 0;
    }
  } else {
    const int32_t half = static_cast<int32_t>(tries) / 2;
    const float step = maxYaw / static_cast<float>(static_cast<int32_t>(tries));
    float distance = 0.0f;
    meCheckEdgeTrgPos(origin, maxYaw, &distance, parentExclusion, &launch->dir, &target);
    bool found = false;
    for (int32_t i = 1; i <= half && !found; ++i) {
      angle = static_cast<float>(i) * step;
      found = meGetTargetPos(scene, &target, origin, angle, distance, dir) != 0;
    }
    for (int32_t i = 1; i <= half && !found; ++i) {
      angle = kFullTurn - static_cast<float>(i) * step;
      found = meGetTargetPos(scene, &target, origin, angle, distance, dir) != 0;
    }
    if (!found) {
      return 0;
    }
    if (yaw != nullptr) {
      *yaw = angle;
    }
  }
  if (pos != nullptr) {
    *pos = target;
  }
  return 1;
}
DETIP_NATIVE(sub_82567B58, supportPinataAvatarSeedCanLaunch);

// supportPinataAvatarSeedCreateFromHelper(tag, helper): a seed of tag made at the helper's seed locator (when the
// budget allows) and launched by the helper's stats, the journal and game event told. Nonzero when it was made.
uint32_t supportPinataAvatarSeedCreateFromHelper(int32_t tag, avatar::avatarInst_s* helper) {
  if (garden::gardenBudgetGetIsTagAvailable(tag, kTagClassSeed) == 0) {
    return 0;
  }
  const stats::statsCommon_s* stats = HelperStats(helper);
  ml::mlVec pos;
  ml::mlRot_s rot;
  SpawnPoint(helper, &pos, &rot, false);
  avatar::avatarInst_s* seed = MakeSeed(tag, helper, &pos, &rot);
  if (seed == nullptr) {
    return 0;
  }
  supportPinataAvatarSeedLaunchData_s launch;
  launch.seedMaxLaunchYaw = stats::statsCommonGetSeedLaunchYaw(stats);
  launch.seedExclusionRadius = stats::statsCommonGetSeedExclusionRadius(stats);
  launch.parentExclusionRadius = 16.0f;
  // The original reuses the rotation's place for the helper's own position.
  ml::mlVec helperPos;
  avatar::avatarPosGet(helper, &helperPos);
  launch.dir = pos;
  launch.parentWp = helperPos;
  ml::mlVec velocity = pos - helperPos;
  entity::entityAvatarPinataSeedSetInitialActionLaunch(seed, &launch, stats::statsCommonGetSeedLaunchKind(stats), &velocity);
  supportPinataMsg_Send_JournalEntryUnlock(tag);
  supportPinataGameEvent_s event{};
  event.type = kGameEventSeedLaunched;
  event.alert[0] = static_cast<uint32_t>(tag);
  supportPinataMsg_Send_GameEvent(&event);
  supportPinataMsg_Send_JournalEntryUnlock(tag);
  return 1;
}
DETIP_NATIVE(sub_82567D88, supportPinataAvatarSeedCreateFromHelper);

// supportPinataAvatarSeedThrowIntoGarden(tag, parent): a seed of tag made at the parent's seed locator and thrown at
// random: 50 either way on x and z (about the spawn point's negation, as the original computes it) and 20 to 80 up.
void supportPinataAvatarSeedThrowIntoGarden(int32_t tag, avatar::avatarInst_s* parent) {
  ml::mlVec pos;
  ml::mlRot_s rot;
  SpawnPoint(parent, &pos, &rot, true);
  avatar::avatarInst_s* seed = MakeSeed(tag, parent, &pos, &rot);
  if (seed == nullptr) {
    return;
  }
  const float r1 = RandomUnit();
  const float r2 = RandomUnit();
  const float r3 = RandomUnit();
  ml::mlVec velocity{r1 * kThrowSpread - pos.x - kThrowOffset, r2 * kThrowUp + kThrowUpMin, r3 * kThrowSpread - pos.z - kThrowOffset};
  SetFlying(seed, velocity);
  supportPinataMsg_Send_JournalEntryUnlock(tag);
}
DETIP_NATIVE(sub_82567F50, supportPinataAvatarSeedThrowIntoGarden);

// supportPinataAvatarSeedGenerateSeeds(parent, tag, origin, dir, count): on the host, count seeds of tag (as the budget
// allows) launched from origin at even angles about dir (a random direction 0.5 to 3 away on x and z when none is
// given), at the speed the parent answers, each where it can land. The direction is turned, scaled and reshaped in
// place from one seed to the next, as the original keeps it.
void supportPinataAvatarSeedGenerateSeeds(avatar::avatarInst_s* avatar, int32_t tag, const ml::mlVec* pos, const ml::mlVec* target, uint32_t count) {
  if (IsClient()) {
    return;
  }
  app::appScene_s* scene = avatar->scene;
  ml::mlVec parentPos;
  avatar::avatarPosGet(avatar, &parentPos);
  const float step = kFullTurn / static_cast<float>(static_cast<int32_t>(count));
  ml::mlVec velocity;
  if (target == nullptr) {
    const float dx = RandomOffset();
    const float dz = RandomOffset();
    velocity = {dx, 0.0f, dz};
  } else {
    velocity = *target - *pos;
  }
  for (int32_t i = 0; i < static_cast<int32_t>(count); ++i) {
    if (garden::gardenBudgetGetIsTagAvailable(tag, kTagClassSeed) == 0) {
      continue;
    }
    supportPinataAvatarSeedLaunchData_s launch;
    launch.seedExclusionRadius = kExclusion;
    launch.parentExclusionRadius = kExclusion;
    launch.parentWp = parentPos;
    if (i != 0) {
      ml::mlVecRotateYaw(&velocity, &velocity, static_cast<float>(i) * step);
    }
    MsgStorage storage;
    MsgFloat_s* msg = NewMsg<MsgFloat_s>(storage, kMsgGetLaunchSpeed);
    msg->value = 0.0f;
    SendMsg(avatar, &msg->head);
    const float speed = msg->value;
    launch.seedMaxLaunchYaw = kLaunchYaw;
    velocity *= speed;
    launch.dir = velocity;
    if (supportPinataAvatarSeedCanLaunch(scene, pos, nullptr, &launch, 3, nullptr, &velocity) == 0) {
      continue;
    }
    avatar::avatarInst_s* seed = spawn::spawn_supportPinataCreateGeneral(scene, pos, &kZeroRot, 1.0f, tag, 1.0f, nullptr);
    // Retail writes a seed that could not be made at address 0; natively there is nothing to set.
    if (seed == nullptr) {
      continue;
    }
    SetFlying(seed, velocity);
  }
}
DETIP_NATIVE(sub_82568178, supportPinataAvatarSeedGenerateSeeds);

// supportPinataAvatarSeedLaunchData_Serialise(stream, launch): the launch data: seedMaxLaunchYaw, seedExclusionRadius,
// parentExclusionRadius, parentWp, dir.
int32_t supportPinataAvatarSeedLaunchData_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarSeedLaunchData_s* launch) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(supportPinataAvatarSeedLaunchData_s));
  serialise::RWFloat(stream, &launch->seedMaxLaunchYaw, "seedMaxLaunchYaw");
  serialise::RWFloat(stream, &launch->seedExclusionRadius, "seedExclusionRadius");
  serialise::RWFloat(stream, &launch->parentExclusionRadius, "parentExclusionRadius");
  serialise::RWStructure(stream, &launch->parentWp, "parentWp", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  serialise::RWStructure(stream, &launch->dir, "dir", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  return 1;
}
DETIP_NATIVE(sub_825689A8, supportPinataAvatarSeedLaunchData_Serialise);

}  // namespace detip::native::support
