// entity_avatar_pinata_projectile, native: what pinatas and props throw: its class, its flight and hits, its explosion
// (an fx and the exploding parts of its model) and the emitter settings of its trail.

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/db/db.h"
#include "game/db/db_types.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/ds/ds_list.h"
#include "game/entity/entity_avatar/entity_avatar_fx/entity_avatar_fx_explodeparts.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_projectile/entity_avatar_pinata_projectile.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_projectile/entity_avatar_pinata_projectile_pending.h"
#include "game/fx/fx.h"
#include "game/hit/hit_types.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/ml/ml_serialise.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"
#include "game/scenegraph/scenegraph_types.h"
#include "game/serialise/serialise.h"
#include "game/support/support_avatar/support_avatar.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_msg.h"
#include "math/math_pow.h"
#include "ml/ml_constants.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_rotate.h"
#include "ml/ml_rsqrt.h"
#include "ml/ml_vec_b3.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using avatar::avatarInst_s;
using ml::mlVec;
namespace {

// The emitter's spray range is a quarter turn either side of the direction it sends along.
constexpr float kDirScale = std::bit_cast<float>(0xBA83126Fu);            // 0x820CA514: -0.001
constexpr float kEndLife = -1.0f;                                         // 0x820F5ABC
constexpr float kPartsSpeed = std::bit_cast<float>(0x3F333333u);          // 0x8204E438: 0.7
constexpr float kPartsGravity = std::bit_cast<float>(0x3E4CCCCDu);        // 0x820C92DC: 0.2
constexpr float kPartsSpin = std::bit_cast<float>(0x3E99999Au);           // 0x8210AA10: 0.3
constexpr float kBounceDamping = std::bit_cast<float>(0x3ECCCCCDu);       // 0x820C9F6C: 0.4
constexpr float kBounceSpread = std::bit_cast<float>(0xBFA66666u);        // 0x82161A24: -1.3
constexpr float kBounceMost = 2.0f;                                       // 0x820E6F80
constexpr float kRestSpeed = std::bit_cast<float>(0x3F8CCCCDu);           // 0x8212E10C: 1.1
constexpr float kCrowdedFade = 0.25f;                                     // 0x8212F904
constexpr float kRicochetSpread = std::bit_cast<float>(0x3F199999u);      // 0x82161D2C: 0.6
constexpr float kRicochetLeast = std::bit_cast<float>(0x3F4CCCCDu);       // 0x8204CCD0: 0.8
constexpr float kTurnSpread = std::bit_cast<float>(0x3F4CCCCDu);          // 0x8204CCD0: 0.8
constexpr float kTurnHalf = std::bit_cast<float>(0x3ECCCCCDu);            // 0x820C9F6C: 0.4
constexpr float kLostDistance = 100000.0f;                                // native only: farther than anything of a garden's reaches
constexpr mlVec kAxisZ = {0.0f, 0.0f, 1.0f};                              // mlVecConstAxisZ, 0x820EB790

constexpr uint32_t kFxFlagKeepAlive = 8;  // fxNextGenEmitter_s.flags: the emitter is left to die out
constexpr uint32_t kEmitterTrail = 5;     // the trail emitter's velocity mode
constexpr uint32_t kCalloutLaunched = 51;
constexpr uint32_t kCalloutHit = 52;
constexpr uint32_t kSfxChannelLaunch = 4;
constexpr uint32_t kSfxChannelHit = 2;
constexpr uint32_t kSfxUnitReleased = 4;  // the channel whose unit a hit releases
constexpr uint32_t kTagClassSameSide = 26;
constexpr uint32_t kSpaceKindProjectile = 26;
constexpr uint32_t kVolumeMask = 4;
constexpr uint32_t kFloorHitMask = 8;
constexpr int32_t kNoTrail = -1;
constexpr int32_t kPartsCalloutId = 21;
constexpr int32_t kModelSwitchAny = -1;

constexpr uint32_t kMsgLauncherGone = 160;
constexpr uint32_t kMsgLaunched = 163;
constexpr uint32_t kMsgEndTrail = 167;
constexpr uint32_t kMsgIncoming = 466;
constexpr uint32_t kMsgProjectileHit = 468;

constexpr uint32_t kNodeRot = 1011;
constexpr uint32_t kNodeVec = 1014;

// The class's function table (0x83EE21D0 on the guest, its ready byte at 0x83EE2294): the pinata avatar's.
struct ProjectileTag {};

// The emitter of a slot handle in the avatar's scene: the list in bits 8 to 15, the slot in bits 0 to 7.
fx::fxNextGenEmitter_s* TrailEmitter(const avatarInst_s* projectile, int32_t handle) {
  const uint32_t list = static_cast<uint32_t>(handle >> 8) & 0xFFu;
  const uint32_t slot = static_cast<uint32_t>(handle) & 0xFFu;
  return projectile->scene->fxNextGen.lists[list]->slots[slot];
}

// avatarCalloutExec(inst + callout, id, 0, 0, inst, inst): the avatar runs one of its callouts on itself.
void CalloutExec(avatarInst_s* avatar, int32_t id) {
  avatar::avatarCalloutExec(&avatar->_callout, id, nullptr, nullptr, avatar, avatar);
}

// The calling thread's random seed stepped once, and its draw in [1, 2).
float RandomDraw() {
  uint32_t* seed = ml::mlRndGetGlobalPtr();
  const uint32_t next = *seed * 1664525u + 1013904223u;
  *seed = next;
  return std::bit_cast<float>((next & 0x7FFFFFu) | 0x3F800000u);
}

// The emitter at pos, sending along the reverse of dir: its pitch and yaw ranges are a quarter turn either side.
void SetEmitter(fx::fxNextGenEmitter_s* emitter, const mlVec* pos, const mlVec* dir, uint32_t mode) {
  emitter->basePos = *pos;
  const mlVec scaled = *dir * kDirScale;
  float pitch;
  float yaw;
  ml::mlVecGetPitchYaw(&scaled, &pitch, &yaw);
  emitter->velocityMode = mode;
  emitter->sprayStart.r = 0.0f;
  emitter->sprayEnd.r = 0.0f;
  emitter->sprayStart.p = pitch - ml::kHalfPi;
  emitter->sprayEnd.p = pitch + ml::kHalfPi;
  emitter->sprayStart.y = yaw - ml::kHalfPi;
  emitter->sprayEnd.y = yaw + ml::kHalfPi;
}

// The projectile's trail emitter left to die out and forgotten.
void EndTrail(avatarInst_s* projectile, int32_t handle) {
  fx::fxNextGenEmitter_s* emitter = TrailEmitter(projectile, handle);
  const uint32_t flags = emitter->flags;
  emitter->spawnPeriod = kEndLife;
  emitter->flags = flags | kFxFlagKeepAlive;
  ProjectileOf(projectile)->trail = kNoTrail;
}

// Message 163, launched: its trail fx started at its position along its velocity (scaled by its stats), its spin from
// its stats in radians, its launched callout run, and its launch sound played. The original reads the stats from guest
// address 0 on when there are none.
void Launch(avatarInst_s* projectile) {
  entityAvatarPinataProjectileInst_s* part = ProjectileOf(projectile);
  mlVec pos;
  avatar::avatarPosGet(projectile, &pos);
  mlVec dir = projectile->velocity;
  const stats::statsAvatarProjectile_s* stats = ProjectileStats(projectile);
  avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
  runTime->flags = 0;
  runTime->scale = stats->tailEffectScale;
  runTime->flags = avatar::kRunTimeHasScale;
  uint8_t aid[avatar::kAidSize];
  std::memcpy(aid, stats->particleEmitter, sizeof(aid));
  part->rotationSpeed.p = stats->projectileRotationSpeed.p * ml::kDegreesToRadians;
  part->rotationSpeed.y = stats->projectileRotationSpeed.y * ml::kDegreesToRadians;
  part->rotationSpeed.r = stats->projectileRotationSpeed.r * ml::kDegreesToRadians;
  fx::fxNextGenSceneWorkspace_s* fxScene = &projectile->scene->fxNextGen;
  const int32_t handle = fx::fxNextGenSceneExecAsset(fxScene, aid, runTime);
  part->trail = handle;
  if (handle != kNoTrail) {
    fx::fxNextGenEmitter_s* emitter = TrailEmitter(projectile, handle);
    emitter->flags &= ~kFxFlagKeepAlive;
    entityAvatarPinataProjectile_meSetEmitterParams(emitter, &pos, &dir, kEmitterTrail);
  }
  CalloutExec(projectile, kCalloutLaunched);
  const uint32_t token = ProjectileStats(projectile)->projectileMovementSfx;
  if (token == 0) {
    return;
  }
  avatar::avatarPosGet(projectile, &pos);
  avatar::avatarSfxRequestExec(projectile, kSfxChannelLaunch, &token, &pos, 0u, 0u, 1.0f);
}

// The construct slot: the guest's constructor takes the instance alone.
int32_t ConstructSlot(obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  return static_cast<int32_t>(entityAvatarPinataProjectile_meInstConstruct(avatar_support::AsAvatar(inst)));
}

void Tick(avatarInst_s* projectile) {
  entityAvatarPinataProjectile_meInstTick(projectile);
}

}  // namespace

// entityAvatarPinataProjectile_meGetSize(sizeInfo): a projectile's instance and parameter sizes (3856 and 616 bytes on
// the guest). Native only: the guest's table holds the fence's meGetSize (82338FB8), which reports the same sizes
// there; natively the fence's struct is not the projectile's, so the projectile sizes itself.
void entityAvatarPinataProjectile_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataProjectileInst_s>();
  sizeInfo->parameters = avatar_support::PinataAvatarParamsSize();
}

// entityAvatarPinataProjectileClassFuncGet(): the projectile's function table, the pinata avatar's with the
// projectile's own functions over it, filled on the first call (the init is inlined).
obj::objFunc_s* entityAvatarPinataProjectileClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataProjectileInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] {
    pinataavatar::pinataavatarFunc_s* funcs = table.funcs;
    pinataavatar::pinataavatarClassFuncInit(funcs);
    obj::objFunc_s& objFuncs = funcs->avatar.objFunctions;
    objFuncs.getSize = entityAvatarPinataProjectile_meGetSize;
    objFuncs.constructor = ConstructSlot;
    objFuncs.destructor = obj::objNullDestructor;  // nullsub_1 on the guest
    objFuncs.message = avatar_support::MessageSlot<entityAvatarPinataProjectile_meInstMessage>;
    funcs->avatar.tickX = Tick;
    funcs->avatar.draw = pinataavatar::pinataavatarInstDraw;  // j_pinataavatarInstDraw on the guest
  });
}
DETIP_NATIVE(sub_82354670, entityAvatarPinataProjectileClassFuncGet);

// entityAvatarPinataProjectile_meInstConstruct(projectile): its target not alerted, no damage, not at rest and no
// natural movement after a hit, armed for avatars at once (1; the tick arms one left at 0 once clear of its thrower), and
// neither deflecting nor hit by anything. Returns 1. Native only: it starts without a trail. The original leaves the
// handle at 0, and since the trail is not saved, a projectile loaded in flight then moved the first effect of the scene.
uint32_t entityAvatarPinataProjectile_meInstConstruct(avatarInst_s* projectile) {
  entityAvatarPinataProjectileInst_s* part = ProjectileOf(projectile);
  part->targetAlerted = 0;
  part->projectileDoesDamage = 0;
  part->onFloorAtRest = 0;
  part->afterHitNatrualMovement = 0;
  part->armed = kProjectileArmedLive;
  part->trail = kNoTrail;
  projectile->_deflect.surfaceMask = 0;
  projectile->_hit.hitMask = 0;
  return 1;
}
DETIP_NATIVE(sub_82354708, entityAvatarPinataProjectile_meInstConstruct);

// entityAvatarPinataProjectile_meSetEmitterParams(emitter, pos, dir, mode): an emitter at pos sending against dir, in
// `mode`.
void entityAvatarPinataProjectile_meSetEmitterParams(fx::fxNextGenEmitter_s* emitter, const mlVec* pos, const mlVec* dir, uint32_t mode) {
  SetEmitter(emitter, pos, dir, mode);
}
DETIP_NATIVE(sub_82355910, entityAvatarPinataProjectile_meSetEmitterParams);

// entityAvatarPinataProjectile_meExplodeProjectileFx(projectile): its trail (when it has one) left at its position to
// die out, then the projectile taken out of its scene unless it is already going.
void entityAvatarPinataProjectile_meExplodeProjectileFx(avatarInst_s* projectile) {
  entityAvatarPinataProjectileInst_s* part = ProjectileOf(projectile);
  const int32_t handle = part->trail;
  if (handle != kNoTrail) {
    fx::fxNextGenEmitter_s* emitter = TrailEmitter(projectile, handle);
    mlVec pos;
    avatar::avatarPosGet(projectile, &pos);
    mlVec still{};
    entityAvatarPinataProjectile_meSetEmitterParams(emitter, &pos, &still, 0u);
    emitter->flags |= kFxFlagKeepAlive;
    emitter->spawnPeriod = kEndLife;
    part->trail = kNoTrail;
  }
  if (projectile->deleteListNode.prevPtr == nullptr) {
    scene::meRecursiveRemove(projectile->tickTreeNode.childPtr, projectile);
    scene::meRemoveInst(projectile);
  }
}
DETIP_NATIVE(sub_82355A08, entityAvatarPinataProjectile_meExplodeProjectileFx);

// entityAvatarPinataProjectile_meExplodeProjectileAvatar(projectile): the parts of its model blown apart (when its
// model's scene graph has extended joints) and its trail left behind.
void entityAvatarPinataProjectile_meExplodeProjectileAvatar(avatarInst_s* projectile) {
  mlVec pos;
  avatar::avatarPosGet(projectile, &pos);
  const db::dbModel_s* model = projectile->_model.model;
  if (model != nullptr) {
    const scenegraph::dbScenegraph_s* graph = model->runtime->scenegraph;
    if (graph != nullptr && graph->numExtendedJoints != 0) {
      entityAvatarFxExplodePartsParams_s params;
      entityAvatarFxExplodePartsParamsInit(&params, projectile);
      params.speed = kPartsSpeed;
      params.count = 0;
      params.calloutId = kPartsCalloutId;
      params.spread = 1.0f;
      params.gravity = kPartsGravity;
      params.spin = kPartsSpin;
      params.avatar.modelScale = projectile->_model.scale.z;
      obj::objFactoryNewInstX(&params.avatar.objParams);
    }
  }
  entityAvatarPinataProjectile_meExplodeProjectileFx(projectile);
}
DETIP_NATIVE(sub_82355AE0, entityAvatarPinataProjectile_meExplodeProjectileAvatar);

// entityStatePinataFight_meSetEmitterParams(emitter, pos, dir): the same emitter settings in mode 5, for the fight
// state's fx (the PDB places it with the projectile).
void entityStatePinataFight_meSetEmitterParams(fx::fxNextGenEmitter_s* emitter, const mlVec* pos, const mlVec* dir) {
  SetEmitter(emitter, pos, dir, kEmitterTrail);
}
DETIP_NATIVE(sub_8241D260, entityStatePinataFight_meSetEmitterParams);

// entityAvatarPinataProjectile_meInstMessage(projectile, msg): its launcher gone (160) removes it, its launch (163)
// starts its trail, spin and sound, and the trail's end (167) lets the trail fx die out. Then the pinata avatar's
// handler, whose answer it returns.
uint32_t entityAvatarPinataProjectile_meInstMessage(avatarInst_s* projectile, obj::objMsg_s* msg) {
  switch (msg->id) {
    case kMsgLauncherGone: {
      const auto* gone = reinterpret_cast<const entityAvatarPinataProjectileMsgLauncher_s*>(msg);
      if (avatar_support::PinataAvatarOf(projectile)->juice.creator.get() == gone->launcher.get()) {
        scene::sceneAvatarRemoveInstX(projectile);
      }
      break;
    }
    case kMsgLaunched:
      Launch(projectile);
      break;
    case kMsgEndTrail: {
      entityAvatarPinataProjectileInst_s* part = ProjectileOf(projectile);
      const int32_t handle = part->trail;
      if (handle != kNoTrail) {
        fx::fxNextGenEmitter_s* emitter = TrailEmitter(projectile, handle);
        emitter->spawnPeriod = kEndLife;
        emitter->flags |= kFxFlagKeepAlive;
        part->trail = kNoTrail;
      }
      break;
    }
    default:
      break;
  }
  return pinataavatar::_pinataavatarMessageHandler(projectile, msg);
}
DETIP_NATIVE(sub_82354CA0, entityAvatarPinataProjectile_meInstMessage);

// entityAvatarPinataProjectileInst_Serialise(stream, projectile): rotationSpeed, rotationGravityIndependent,
// lastFloorContact, targetAlerted, projectileDoesDamage, afterHitNatrualMovement, onFloorAtRest, armed, timeTillFade,
// doingFadeOut, gravity and projectileHasHit.
int32_t entityAvatarPinataProjectileInst_Serialise(serialise::serialiseStream_s* stream, avatarInst_s* projectile) {
  using namespace serialise;
  entityAvatarPinataProjectileInst_s* part = ProjectileOf(projectile);
  serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<entityAvatarPinataProjectileInst_s>());
  RWStructure(stream, &part->rotationSpeed, "rotationSpeed", kNodeRot, 1u, ml::mlRot_Serialise);
  RWStructure(stream, &part->rotationGravityIndependent, "rotationGravityIndependent", kNodeRot, 1u, ml::mlRot_Serialise);
  RWStructure(stream, &part->lastFloorContact, "lastFloorContact", kNodeVec, 1u, ml::mlVec_Serialise);
  RWBool(stream, &part->targetAlerted, "targetAlerted");
  RWBool(stream, &part->projectileDoesDamage, "projectileDoesDamage");
  RWBool(stream, &part->afterHitNatrualMovement, "afterHitNatrualMovement");
  RWBool(stream, &part->onFloorAtRest, "onFloorAtRest");
  RWIntLeaveSuccess(stream, &part->armed, "armed");
  RWFloat(stream, &part->timeTillFade, "timeTillFade");
  RWBool(stream, &part->doingFadeOut, "doingFadeOut");
  RWFloat(stream, &part->gravity, "gravity");
  RWBool(stream, &part->projectileHasHit, "projectileHasHit");
  return 1;
}
DETIP_NATIVE(sub_82355BC0, entityAvatarPinataProjectileInst_Serialise);

// entityAvatarPinataProjectile_meCheckFloorHits(hits, projectile, velocity): each of its volumes swept along the
// velocity against the floor. On the first hit the velocity bounces off it, scaled by a random 0.7 to 2 per axis and
// kept at its speed; below a speed of 1.1 it comes to rest instead: at its sphere's place on the floor, without spin,
// fading after its stats' time (a quarter of it when the garden has no room for kind 26). Returns 1 on a hit.
uint32_t entityAvatarPinataProjectile_meCheckFloorHits(scene::sceneObjHitWorkspace_s* hits, avatarInst_s* projectile, mlVec* velocity) {
  entityAvatarPinataProjectileInst_s* part = ProjectileOf(projectile);
  const stats::statsAvatarProjectile_s* stats = ProjectileStats(projectile);
  mlVec sphere;
  const avatar::avatarVolumeUnit_s* volume = avatar::avatarVolumeGetFirstVolumeUnitMatching(projectile, kVolumeMask, 0u, static_cast<uint32_t>(kModelSwitchAny), 1u);
  for (;;) {
    if (volume == nullptr) {
      return 0;
    }
    const anim::animPose_s* pose = avatar::avatarModelGetPose(projectile);
    const float radius = db::meSphereTransform(reinterpret_cast<const db::dbModelVolume_s*>(volume), &projectile->_mtx.basis, pose, &sphere);
    mlVec swept = *velocity + sphere;
    // The sweep takes the radius meSphereTransform returned.
    if (scene::sceneObjHitTestMovingSphere(hits, &sphere, &swept, radius, kFloorHitMask, 0u) != 0) {
      break;
    }
    // The original passes a sixth argument (1), which the native avatarVolumeFindUnit does not take.
    volume = reinterpret_cast<const avatar::avatarVolumeUnit_s*>(db::avatarVolumeFindUnit(projectile, volume, kVolumeMask, 0u, static_cast<uint32_t>(kModelSwitchAny)));
  }
  const hit::HitResult_s* hit = reinterpret_cast<const hit::HitResult_s*>(hits->contacts[0].hitResultList->base.get());
  mlVec normal = hit->normal;
  support::supportHitBounce(&normal, velocity, kBounceDamping);
  const float speed = Length(*velocity);
  mlVec bounced;
  bounced.x = ((RandomDraw() - 1.0f) * kBounceSpread + kBounceMost) * velocity->x;
  bounced.y = ((RandomDraw() - 1.0f) * kBounceSpread + kBounceMost) * velocity->y;
  bounced.z = ((RandomDraw() - 1.0f) * kBounceSpread + kBounceMost) * velocity->z;
  if (!(speed < kRestSpeed)) {
    *velocity = bounced * ml::mlFastInvSqrt(LengthSq(bounced)) * speed;
    return 1;
  }
  mlVec pos;
  avatar::avatarPosGet(projectile, &pos);
  *velocity = {};
  part->onFloorAtRest = 1u;
  part->rotationSpeed = {};
  const mlVec rest = hit->point - (sphere - pos);
  avatar::avatarPosSet(projectile, &rest);
  part->timeTillFade = stats->fadeOutTime;
  if (garden::SpaceCheck2(kSpaceKindProjectile) != 0) {
    part->timeTillFade *= kCrowdedFade;
  }
  return 1;
}
DETIP_NATIVE(sub_823555A8, entityAvatarPinataProjectile_meCheckFloorHits);

namespace {

// What a sweep's hits share: the summed normal of the hits and the last hit's point (the original's frame slots).
struct SweepHits {
  mlVec normal;
  mlVec point;
};

// A hit of the moving projectile on `avatar` (its first hit result `hit`): its normal added to the sum, its point kept,
// and the hit reported: to the thrower when the thrower is local (it can take it, message 468), else (or when the
// thrower did not take it) as a projectile hit with the damage it does. The projectile no longer damages and is spent.
void ReportHit(avatarInst_s* projectile, avatarInst_s* avatar, const hit::HitResult_s* hit, avatarInst_s* thrower, SweepHits* sweep) {
  entityAvatarPinataProjectileInst_s* part = ProjectileOf(projectile);
  sweep->normal += hit->normal;
  sweep->point = hit->point;
  bool report = true;
  if (thrower != nullptr) {
    report = false;
    if (avatar::IsLocal(thrower)) {
      entityAvatarPinataProjectileMsgHit_s msg{};
      obj::objMsgInit(&msg.head, kMsgProjectileHit);
      msg.projectile = projectile;
      msg.point = &sweep->point;
      msg.avatar = avatar;
      msg.handled = 0u;
      msg.normal = &sweep->normal;
      avatar::SendMsg(thrower, &msg.head);
      report = msg.handled == 0;
    }
  }
  if (report) {
    support::supportPinataMsg_Send_ProjectileHit(avatar, projectile, part->projectileDoesDamage, &sweep->point, &sweep->normal, 0u);
  }
  part->projectileDoesDamage = 0u;
  part->armed = kProjectileArmedSpent;
}

// After the hits of a sweep, a summed normal that is not zero bounces the projectile: its direction plus the normal,
// at twice unit speed, then scaled by a random 0.8 to 1.4 and turned by a random rotation of up to 0.4 a side about
// each axis. Its trail ends and it moves naturally from then on.
void Ricochet(avatarInst_s* projectile, mlVec* velocity, const mlVec* normal) {
  entityAvatarPinataProjectileInst_s* part = ProjectileOf(projectile);
  if (normal->x == 0.0f && normal->y == 0.0f && normal->z == 0.0f) {
    return;
  }
  mlVec direction = projectile->velocity;
  ml::mlVecNormalizeOr(&direction, &direction, &kAxisZ);
  direction += *normal;
  *velocity = direction * ml::mlFastInvSqrt(LengthSq(direction)) * 2.0f;
  const int32_t trail = part->trail;
  part->afterHitNatrualMovement = 1u;
  if (trail != kNoTrail) {
    EndTrail(projectile, trail);
  }
  const float scale = (RandomDraw() - 1.0f) * kRicochetSpread + kRicochetLeast;
  *velocity *= scale;
  const float drawZ = RandomDraw();
  const float drawY = RandomDraw();
  ml::mlRot_s turn;
  turn.r = (drawZ - 1.0f) * kTurnSpread - kTurnHalf;
  turn.y = (drawY - 1.0f) * kTurnSpread - kTurnHalf;
  const float drawX = RandomDraw();
  turn.p = (drawX - 1.0f) * kTurnSpread - kTurnHalf;
  ml::mlVecRotateByRot(velocity, &turn, velocity);
}

}  // namespace

// entityAvatarPinataProjectile_meDoHits(projectile, velocity): the projectile's bounding sphere swept along the
// velocity. Armed (1), the avatars it hits that are neither its thrower nor of its own side (tag class 26), and are the
// thrower's opponent when it has a thrower, are hit (ReportHit); after a hit its hit sound and callout play and, by its
// stats, it explodes into an fx or into its parts, or else ricochets off them. Spent (2) and at rest, it fades out once
// anything touches it. Unless armed (and not exploded), its floor hits are checked. Then it moves by the velocity.
void entityAvatarPinataProjectile_meDoHits(avatarInst_s* projectile, mlVec* velocity) {
  entityAvatarPinataProjectileInst_s* part = ProjectileOf(projectile);
  mlVec pos;
  avatar::avatarPosGet(projectile, &pos);
  pos += *velocity;
  mlVec centre;
  float radius;
  avatar::avatarExtentGetBoundingSphereTransformed(projectile, &centre, &radius);
  mlVec swept = *velocity + centre;
  scene::sceneObjHitWorkspace_s* hits = scene::sceneObjHitLock(&projectile->scene->objhit);
  const int32_t armed = part->armed;
  bool exploded = false;
  if (armed == kProjectileArmedLive) {
    if (scene::sceneObjHitTestMovingSphereVol(hits, &centre, &swept, radius, 0xFFFFFFFFu) != 0) {
      const stats::statsAvatarProjectile_s* stats = ProjectileStats(projectile);
      const int32_t count = hits->numContacts;
      SweepHits sweep;
      sweep.normal = {};
      if (count > 0) {
        bool hitAny = false;
        for (int32_t i = 0; i < count; ++i) {
          const scene::sceneObjHitContact_s& contact = hits->contacts[i];
          avatarInst_s* avatar = contact.avatar;
          const hit::HitResult_s* hit = reinterpret_cast<const hit::HitResult_s*>(contact.hitResultList->base.get());
          avatarInst_s* thrower = pinatajuice::JuiceOf(projectile)->creator;
          ml::mlRot_s angles{};
          ml::mlVecGetPitchYaw(&hit->normal, &angles.p, &angles.y);  // worked out and not used, as in the original
          if (avatar == thrower || avatar->_pinata.tagClass == kTagClassSameSide) {
            continue;
          }
          if (thrower != nullptr && avatar != support::supportPinataMsg_Send_GetOpponent(thrower)) {
            continue;
          }
          hitAny = true;
          ReportHit(projectile, avatar, hit, thrower, &sweep);
        }
        if (hitAny) {
          const uint32_t token = ProjectileStats(projectile)->projectileHitSfx;
          if (token != 0) {
            mlVec at;
            avatar::avatarPosGet(projectile, &at);
            avatar::avatarSfxRequestExec(projectile, kSfxChannelHit, &token, &at, 0u, 0u, 1.0f);
          }
          scene::sceneSfxUnitRelease(&projectile->scene->sfx, &projectile->_sfx.channelData[kSfxUnitReleased].sfxUnit);
          CalloutExec(projectile, kCalloutHit);
          const int32_t explode = stats->explodeProjectileId;
          if (explode == kProjectileExplodeFx) {
            entityAvatarPinataProjectile_meExplodeProjectileFx(projectile);
            exploded = true;
          } else if (explode == kProjectileExplodeAvatar) {
            entityAvatarPinataProjectile_meExplodeProjectileAvatar(projectile);
            exploded = true;
          }
        }
        if (!exploded) {
          Ricochet(projectile, velocity, &sweep.normal);
        }
      }
    }
  } else if (armed == kProjectileArmedSpent && part->onFloorAtRest != 0 && part->doingFadeOut == 0) {
    auto* ignore = static_cast<Ptr<avatarInst_s>*>(ds::dsListInsert(&hits->ignoreList));
    const float reach = radius;
    *ignore = projectile;
    if (scene::sceneObjHitTestStaticSphereVol(hits, &centre, reach, 0xFFFFFFFFu) != 0) {
      support::supportAvatarFxInsertCheapFadeOut(projectile, 0.5f, 1u);
      part->doingFadeOut = 1u;
    }
  }
  if (!exploded && part->armed != kProjectileArmedLive) {
    entityAvatarPinataProjectile_meCheckFloorHits(hits, projectile, velocity);
  }
  scene::sceneObjHitUnlock(hits);
  avatar::avatarPosGet(projectile, &pos);
  pos += *velocity;
  avatar::avatarPosSet(projectile, &pos);
}
DETIP_NATIVE(sub_82354F38, entityAvatarPinataProjectile_meDoHits);

namespace {

// Whether a place is so far away on one axis that a projectile there never lands. True for a place that is no number.
bool IsLost(const mlVec& pos) {
  return !(std::fabs(pos.x) < kLostDistance && std::fabs(pos.y) < kLostDistance && std::fabs(pos.z) < kLostDistance);
}

// The tick in flight: the step's velocity made per second again (none for a zero step) and set, the spin added to its
// rotation and the rotation set along the velocity's pitch and yaw. Below the garden's ground it is removed (its trail
// left to die out); above it, its trail follows it until the projectile has hit something. A trail whose emitter can
// be freed ends. One that is lost is removed as well (native only): until December 2026 this program could aim a throw
// at a place that was no target's, and saves keep what still flies.
void TickFlying(avatarInst_s* projectile, mlVec* step, float time, float stepX, float stepZ) {
  entityAvatarPinataProjectileInst_s* part = ProjectileOf(projectile);
  if (time == 0.0f) {
    *step = {};
  } else {
    const float perSecond = 1.0f / time;
    *step = {perSecond * stepX, perSecond * step->y, perSecond * stepZ};
  }
  avatar::avatarVelocitySet(projectile, step);
  ml::mlRot_s angles{};
  ml::mlVecGetPitchYaw(step, &angles.p, &angles.y);
  part->rotationGravityIndependent.p += part->rotationSpeed.p * time;
  part->rotationGravityIndependent.y += part->rotationSpeed.y * time;
  part->rotationGravityIndependent.r += part->rotationSpeed.r * time;
  angles.p += part->rotationGravityIndependent.p;
  angles.y += part->rotationGravityIndependent.y;
  angles.r += part->rotationGravityIndependent.r;
  avatar::avatarRotSetPYR(projectile, &angles);
  mlVec pos;
  avatar::avatarPosGet(projectile, &pos);
  // The original reads the juice's garden with no juice check (guest address 0 on without one).
  const diggablesurface::diggablesurfaceInst_s* surface = garden::gardenMainGetLinkedDiggableSurface(pinatajuice::JuiceOf(projectile)->garden);
  const float ground = diggablesurface::diggablesurfaceInstGetSurfaceHeightFromWorldPosition(surface, &pos);
  const int32_t trail = part->trail;
  if (pos.y < ground || IsLost(pos)) {
    if (trail != kNoTrail) {
      EndTrail(projectile, trail);
    }
    scene::sceneAvatarRemoveInstX(projectile);
  } else if (trail != kNoTrail && part->afterHitNatrualMovement == 0) {
    fx::fxNextGenEmitter_s* emitter = TrailEmitter(projectile, trail);
    avatar::avatarPosGet(projectile, &pos);
    *step = projectile->velocity;
    entityAvatarPinataProjectile_meSetEmitterParams(emitter, &pos, step, kEmitterTrail);
  }
  const int32_t left = part->trail;
  if (left != kNoTrail && fx::meEmitterCanBeFreed(TrailEmitter(projectile, left)) != 0) {
    EndTrail(projectile, left);
  }
}

// The tick at rest: the step set as its velocity, the fade time counted down (the trail ending), and the fade out
// started (half a second, flags 1) once it runs out.
void TickAtRest(avatarInst_s* projectile, const mlVec* step) {
  entityAvatarPinataProjectileInst_s* part = ProjectileOf(projectile);
  avatar::avatarVelocitySet(projectile, step);
  const int32_t trail = part->trail;
  part->timeTillFade -= projectile->_timer.secs;
  if (trail != kNoTrail) {
    EndTrail(projectile, trail);
  }
  if (part->timeTillFade < 0.0f && part->doingFadeOut == 0) {
    support::supportAvatarFxInsertCheapFadeOut(projectile, 0.5f, 1u);
    part->doingFadeOut = 1u;
  }
}

}  // namespace

// entityAvatarPinataProjectile_meInstTick(projectile): the step's velocity (its velocity times the step, gravity taken
// off its upward speed while it flies). It arms once it is clear of its thrower (their spheres apart), its hits are
// done, and the thrower's opponent is alerted (message 466) once the projectile would reach it within a second. In
// flight: its velocity set back per second, its spin turned on, and it is removed below the ground (its trail left to
// die out), else its trail follows it until the trail can be freed. At rest: it counts down to fading out, its trail
// ending at once. Then it ticks as a pinata avatar.
void entityAvatarPinataProjectile_meInstTick(avatarInst_s* projectile) {
  entityAvatarPinataProjectileInst_s* part = ProjectileOf(projectile);
  const pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(projectile);
  const uint32_t atRest = part->onFloorAtRest;
  const float time = projectile->_timer.secs;
  avatarInst_s* thrower = juice->creator;
  mlVec step = projectile->velocity;
  if (atRest == 0) {
    step.y -= part->gravity * time;
    step *= time;
  }
  if (part->armed == kProjectileArmedNot && thrower != nullptr) {
    float ownRadius = 0.0f;
    const db::dbModel_s* model = projectile->_model.model;
    if (model != nullptr && model->runtime->unit5 != nullptr) {
      const db::dbExtent_s* bounds = model->runtime->unit5;
      ownRadius = std::fabs((projectile->_model.scale.z * bounds->boundingSphereRadius) * projectile->scale.z);
    }
    const float targetRadius = (thrower->_model.scale.z * thrower->_extent.animatedCylinder.boundingSphereRadius) * thrower->scale.z;
    mlVec own;
    mlVec theirs;
    avatar::avatarPosGet(projectile, &own);
    avatar::avatarPosGet(thrower, &theirs);
    const float reach = targetRadius * targetRadius + ownRadius * ownRadius;
    if (DistanceSq(own, theirs) > reach) {
      part->armed = kProjectileArmedLive;
    }
  }
  entityAvatarPinataProjectile_meDoHits(projectile, &step);
  const float stepX = step.x;
  const float stepZ = step.z;
  if (part->targetAlerted == 0 && part->afterHitNatrualMovement == 0 && thrower != nullptr) {
    avatarInst_s* opponent = support::supportPinataMsg_Send_GetOpponent(thrower);
    if (opponent != nullptr) {
      mlVec own;
      mlVec theirs;
      avatar::avatarPosGet(projectile, &own);
      avatar::avatarPosGet(opponent, &theirs);
      const float speed = std::sqrt(stepX * stepX + stepZ * stepZ);
      if (!(time / speed * DistanceXZ(theirs, own) > 1.0f)) {
        entityAvatarPinataProjectileMsgIncoming_s msg{};
        obj::objMsgInit(&msg.head, kMsgIncoming);
        msg.projectile = projectile;
        avatar::SendMsg(opponent, &msg.head);
        part->targetAlerted = 1u;
      }
    }
  }
  if (part->onFloorAtRest == 0) {
    TickFlying(projectile, &step, time, stepX, stepZ);
  } else {
    TickAtRest(projectile, &step);
  }
  pinataavatar::pinataavatarInstTick(projectile);
}
DETIP_NATIVE(sub_82354738, entityAvatarPinataProjectile_meInstTick);

// The projectile class getter put on the native object factory (native only: the guest's class table has it from the
// start). Runs once before the first projectile is made.
// Whether a charged throw gave the projectile an electricity effect (+0xF0C), set by the thrower's fight state.
uint32_t* entityAvatarPinataProjectileGetHasEffect(avatar::avatarInst_s* projectile) {
  return &ProjectileOf(projectile)->hasElectricityEffect;
}

void entityAvatarPinataProjectileInstall() {
  obj::objDefSetClassFuncGet(39, entityAvatarPinataProjectileClassFuncGet);
}

}  // namespace detip::native::entity
