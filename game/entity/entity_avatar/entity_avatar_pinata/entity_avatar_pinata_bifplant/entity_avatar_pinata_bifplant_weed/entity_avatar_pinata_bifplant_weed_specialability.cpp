// entity_avatar_pinata_bifplant_weed_specialability, native: what weeds do beside growing: the venus flytrap finds and
// attacks pinatas, and poisonous weeds poison the plants around them.

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_actor_fields.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_support.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats.h"
#include "math/math_trig.h"
#include "ml/ml_mtx_b2.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_scalar.h"
#include "ml/ml_vec_b3.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace bifplant;

namespace {

constexpr uint32_t kCalloutAttack = 44;
constexpr uint32_t kMsgAttacked = 490;
constexpr uint32_t kMsgWhereAmI = 491;
constexpr uint32_t kMsgPoisoned = 431;
constexpr int32_t kActorClass = 5;      // objDefId_e: an actor
constexpr uint32_t kPartitionAvatars = 2;  // the partition lists the search walks
constexpr float kHeightScale = 2.5f;    // 0x820E75DC

// The message a bitten target is sent (490): where it was, who bit it, that it was a bite, and the damage.
struct AttackedMsg {
  obj::objMsg_s head;
  ml::mlVec pos;      // +0x04
  Ptr<avatar::avatarInst_s> attacker;  // +0x10
  uint32_t bite;      // +0x14
  float damage;       // +0x18
};

// The message a poisoned plant is sent (431): the weed.
struct PoisonedMsg {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> poisoner;
};

// The message a pinata of a burning weed's attack is sent (491): where it is.
struct WhereAmIMsg {
  obj::objMsg_s head;
  ml::mlVec pos;
};

// The callout run on the weed (its callout, the effects' op code runtime, the weed as both avatars).
void CalloutExec(avatar::avatarInst_s* inst, uint32_t id, avatar::dbOpCodeRunTime_s* runTime) {
  avatar::avatarCalloutExec(&inst->_callout, static_cast<int32_t>(id), nullptr, runTime, inst, inst);
}

}  // namespace

// entityAvatarPinataBifPlantWeedSetTarget(inst): the weed turns on its target: shuffling (unless it already does),
// its stream restarted and held, and the target made its opponent.
void entityAvatarPinataBifPlantWeedSetTarget(avatar::avatarInst_s* inst) {
  avatar::avatarInst_s* target = BifPlantOf(inst)->attackTarget;
  if (target == nullptr) {
    return;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(target, &pos);
  const char* playing = avatar::avatarAnimGetStreamAnimationName(inst, 0u);
  if (std::strstr(playing, ReactAnimName(kAnimShuffle)) == nullptr) {
    PlayAnim(inst, ReactAnimName(kAnimShuffle));
  }
  if (inst->_anim.mixer.get() != nullptr) {
    avatar::animMixerSetStreamCycle(inst->_anim.mixer, 0u, 0.0f);
  }
  avatar::avatarAnimSetStreamPlayMode(inst, 0u, 0u);
  support::supportPinataMsg_Send_SetOpponent(inst, BifPlantOf(inst)->attackTarget);
}
DETIP_NATIVE(sub_82311E70, entityAvatarPinataBifPlantWeedSetTarget);

// meIsCandidateSuitableForPoisoning(context, candidate): a plant whose stats do not refuse poison (the weed flag clear).
// meFindClose's extra test: the context is the search's extra value, which the weed leaves null.
int32_t meIsCandidateSuitableForPoisoning([[maybe_unused]] void* context, avatar::avatarInst_s* candidate) {
  return ((~Stats(candidate)->plantMask) >> 3) & 1u;
}
DETIP_NATIVE(sub_82312140, meIsCandidateSuitableForPoisoning);

// entityAvatarPinataBifPlantWeed_meConsiderTarget(entry, weed) (name proposed): the partition iterator's callback: a
// pinata of kind 0 the weed may attack becomes its target. Returns nonzero once it has one (the search stops).
int32_t entityAvatarPinataBifPlantWeed_meConsiderTarget(scene::scenePartitionInst_s* entry, void* weed) {
  auto* candidate = static_cast<avatar::avatarInst_s*>(entry->object.get());
  auto* plant = static_cast<avatar::avatarInst_s*>(weed);
  entityAvatarPinataBifPlantInst_s* part = BifPlantOf(plant);
  const uint32_t kind = candidate->_pinata.tagClass;
  const int32_t placeKind = part->specialAbility;
  if (kind == 0 && entityAvatarPinataBifPlantWeed_meCanTarget(placeKind, candidate) != 0) {
    part->attackTarget = candidate;
  }
  return part->attackTarget.get() != nullptr ? 1 : 0;
}
DETIP_NATIVE(sub_82312178, entityAvatarPinataBifPlantWeed_meConsiderTarget);

// entityAvatarPinataBifPlantWeedSearchForAttackTarget(weed, radius): the scene partition searched for a target in a
// cube of radius around the weed, in one of the partition's three iterator slots (the first free, else the first).
void entityAvatarPinataBifPlantWeedSearchForAttackTarget(avatar::avatarInst_s* weed, float radius) {
  ml::mlVec pos;
  ml::mlIntVec_s min;
  ml::mlIntVec_s max;
  scene::scenePartitionCubeWorkspace_s* partition = &weed->scene->partition;
  uint32_t slot = 0;
  for (uint32_t i = 0; i < 3; ++i) {
    if (partition->_common.isLocked[i] == 0) {
      partition->_common.isLocked[i] = 1;
      slot = i;
      break;
    }
  }
  avatar::avatarPosGet(weed, &pos);
  scene::scenePartition_meCalculateCubeMinMax(partition, &pos, &pos, radius, &max, &min);
  scene::scenePartition_meCommonIterator(partition, &max, &min, kPartitionAvatars, entityAvatarPinataBifPlantWeed_meConsiderTarget, slot, weed);
  partition->_common.isLocked[slot] = 0;
}
DETIP_NATIVE(sub_823121E0, entityAvatarPinataBifPlantWeedSearchForAttackTarget);

// entityAvatarPinataBifPlantWeed_meGetActorByte(inst, index) (name proposed): an actor's pinata body flag byte `index`,
// 0 for an instance that is not an actor.
uint32_t entityAvatarPinataBifPlantWeed_meGetActorByte(avatar::avatarInst_s* inst, uint32_t index) {
  if (obj::objInstIsDerivedFrom(avatar_support::AsObj(inst), kActorClass) == 0) {
    return 0;
  }
  return entityActorGetBodyFlag(inst, index);
}
DETIP_NATIVE(sub_823122A8, entityAvatarPinataBifPlantWeed_meGetActorByte);

// entityAvatarPinataBifPlantWeed_meBite(inst, restart, damage) (name proposed): the weed bites its target: the attack
// anim, and on the host the target is told (message 490: where it was, who bit it, damage) and the bite sent; the
// target is let go either way.
void entityAvatarPinataBifPlantWeed_meBite(avatar::avatarInst_s* inst, uint32_t restart, float damage) {
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(inst);
  if (plant->attackTarget.get() == nullptr) {
    return;
  }
  entityAvatarPinataBifPlantWeedAttackTarget(inst, plant->attackTarget, restart);
  if (!IsClient()) {
    avatar::avatarInst_s* target = plant->attackTarget;
    AttackedMsg msg{};
    obj::objMsgInit(&msg.head, kMsgAttacked);
    avatar::avatarPosGet(target, &msg.pos);
    msg.damage = damage;
    msg.attacker = inst;
    msg.bite = 1;
    SendMsg(target, &msg.head);
    if (plant->attackTarget.get() != nullptr) {
      entityAvatarPinataBifPlantNetSyncSendVenusFlytrapAttack(inst, plant->attackTarget, 32u);
    }
  }
  plant->attackTarget = nullptr;
}
DETIP_NATIVE(sub_82312300, entityAvatarPinataBifPlantWeed_meBite);

// entityAvatarPinataBifPlantWeed_meStartAttack(inst, restart) (name proposed): the attack on the target begins: set
// up, the target its opponent, the attack's bundles loaded, the attack anim and callout.
void entityAvatarPinataBifPlantWeed_meStartAttack(avatar::avatarInst_s* inst, uint32_t restart) {
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(inst);
  if (plant->attackTarget.get() == nullptr) {
    return;
  }
  entityAvatarPinataBifPlantWeed_meChooseAttackDirection(inst);
  support::supportPinataMsg_Send_SetOpponent(inst, plant->attackTarget);
  entityAvatarPinataBifPlantWeed_meLoadAttackBundles(inst);
  entityAvatarPinataBifPlantWeedAttackTarget(inst, plant->attackTarget, restart);
  CalloutExec(inst, kCalloutAttack, nullptr);
}
DETIP_NATIVE(sub_823123C8, entityAvatarPinataBifPlantWeed_meStartAttack);

// entityAvatarPinataBifPlantWeedAttackTarget(inst, target, restart): the attack anim on the weed's own target: held at
// its end while it plays (unless restart), else started; then the attack callout.
void entityAvatarPinataBifPlantWeedAttackTarget(avatar::avatarInst_s* inst, avatar::avatarInst_s* target, uint32_t restart) {
  if (target != BifPlantOf(inst)->attackTarget.get()) {
    return;
  }
  const char* playing = avatar::avatarAnimGetStreamAnimationName(inst, 0u);
  if (std::strstr(playing, ReactAnimName(kAnimAttack)) != nullptr && restart == 0) {
    if (avatar::avatarAnimIsStreamAtEnd(inst, 0u) == 0) {
      return;
    }
    if (inst->_anim.mixer.get() != nullptr) {
      avatar::animMixerSetStreamCycle(inst->_anim.mixer, 0u, 0.0f);
    }
  } else {
    PlayAnim(inst, ReactAnimName(kAnimAttack));
  }
  CalloutExec(inst, kCalloutAttack, nullptr);
}
DETIP_NATIVE(sub_82312450, entityAvatarPinataBifPlantWeedAttackTarget);

// entityAvatarPinataBifPlantWeed_meLoadAttackBundles(inst) (name proposed): the asset bundles of the weed's attack
// tag loaded, unless they are.
void entityAvatarPinataBifPlantWeed_meLoadAttackBundles(avatar::avatarInst_s* inst) {
  asset::assetDbPackageManagerLoadUnit_s* unit = &BifPlantOf(inst)->loadUnits[0].unit;
  if (asset::assetDbPackageManagerIsUnitLoaded(unit) != 0) {
    return;
  }
  char statsAid[stats::kAidTextSize];
  uint8_t aid[avatar::kAidSize];
  stats::statsCommonGetStatsAidFromTag(Stats(inst)->weed.venusflytrap.tagDb, statsAid);
  asset::statsCommonGetStatsAidFromTag(statsAid, aid);
  asset::assetDbPackageManagerLoadBundlesX(aid, unit, 0u, 0);
}
DETIP_NATIVE(sub_82312528, entityAvatarPinataBifPlantWeed_meLoadAttackBundles);

// entityAvatarPinataBifPlantWeed_meCalloutAtHeight(inst, scale, height, id) (name proposed): callout id run on the weed
// at its position raised by scale * height * 2.5, scaled by scale * height.
void entityAvatarPinataBifPlantWeed_meCalloutAtHeight(avatar::avatarInst_s* inst, float scale, float height, uint32_t id) {
  const float size = scale * height;
  avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
  runTime->flags = 0;
  ml::mlVec pos;
  avatar::avatarPosGet(inst, &pos);
  const uint32_t flags = runTime->flags | avatar::kRunTimeHasWp | avatar::kRunTimeHasScale;
  runTime->wp.x = pos.x;
  runTime->scale = size;
  runTime->wp.z = pos.z;
  runTime->flags = flags;
  runTime->wp.y = pos.y + size * kHeightScale;
  CalloutExec(inst, id, runTime);
}
DETIP_NATIVE(sub_823125A8, entityAvatarPinataBifPlantWeed_meCalloutAtHeight);

// entityAvatarPinataBifPlantWeed_meRollCalloutChance(plant) (name proposed: the water flower and the venus flytrap ask
// it before a callout): for a plant seen in view 0, a random roll under its chance by the distance to the camera: 1
// within 150, falling to 0.2 at 250 and beyond.
uint32_t entityAvatarPinataBifPlantWeed_meRollCalloutChance(avatar::avatarInst_s* plant) {
  constexpr float kNear = 150.0f;     // 0x82161730
  constexpr float kFar = 250.0f;      // 0x82161734
  constexpr float kFarChance = 0.2f;  // 0x820C92DC
  if ((plant->_draw.visibilityFlags & 1u) == 0) {
    return 0;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(plant, &pos);
  const cam::camVirt_s* camera = cam::camMainGetWorkspace()->virtCam;
  static const ml::mlVec kZeroVec{};  // mlVecConstOrigin (0x820EB760)
  const ml::mlVec* eye = camera != nullptr ? &camera->pos : &kZeroVec;
  const ml::mlVec delta = pos - *eye;
  const float random = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr());
  const float distance = Length(delta);
  const float roll = random - 1.0f;
  const float chance = ml::mlMap(distance, kNear, kFar, 1.0f, kFarChance);
  return roll > chance ? 0u : 1u;
}
DETIP_NATIVE(sub_823127E8, entityAvatarPinataBifPlantWeed_meRollCalloutChance);

// entityAvatarPinataBifPlantWeed_meAffectAvatar(plant, stats, avatar) (name proposed: the plant's message handler
// calls it): a weed's special ability on an actor: with ability 16 the pinata gets sick (health 0.25) when its fight
// ability less the stats' low is under the chance table's range, or within it by the table's chance (up to the stats'
// high); with ability 64 a bluebottle (tag 11) is burnt and evolves next, any other is told where it is (message 491).
void entityAvatarPinataBifPlantWeed_meAffectAvatar(avatar::avatarInst_s* plant, const StatsPlant* stats, avatar::avatarInst_s* avatar) {
  constexpr float kSickHealth = 0.25f;  // 0x8212F904
  constexpr int32_t kTagBurner = 11;
  if (obj::objInstIsDerivedFrom(avatar_support::AsObj(avatar), kActorClass) == 0) {
    return;
  }
  const int32_t mode = BifPlantOf(plant)->specialAbility;
  if (mode == 64) {
    if (avatar->_pinata.tag == kTagBurner) {
      entityActorQueueBurntEvolve(avatar);
      return;
    }
    WhereAmIMsg msg{};
    obj::objMsgInit(&msg.head, kMsgWhereAmI);
    avatar::avatarPosGet(avatar, &msg.pos);
    SendMsg(avatar, &msg.head);
    return;
  }
  if (mode != 16) {
    return;
  }
  uint8_t ability = 0;
  pinataactor::pinataactorStatsGetFightAbility(avatar, &ability);
  const int32_t over = static_cast<int32_t>(ability) - stats->weed.venusflytrap.fightAbility;
  if (!(over < stats->weed.venusflytrap.outCome[0].fightValueComparison)) {
    if (over > stats->weed.venusflytrap.outCome[20].fightValueComparison) {
      return;
    }
    if (stats::statsAvatarBifTreeRollChance(stats->weed.venusflytrap.outCome, 0, 21, over, 10) == 0) {
      return;
    }
  }
  support::supportPinataMsg_Send_SetHealth(avatar, kSickHealth, 1u, 0u);
}
DETIP_NATIVE(sub_82311F48, entityAvatarPinataBifPlantWeed_meAffectAvatar);

// entityAvatarPinataBifPlantWeed_meIsFacingTarget(plant) (name proposed): whether the plant's target lies within 22.5
// degrees of where it faces on the ground plane.
uint32_t entityAvatarPinataBifPlantWeed_meIsFacingTarget(avatar::avatarInst_s* plant) {
  constexpr float kAhead = 5.0f;                                       // 0x820E6E90
  constexpr float kHalfCone = std::bit_cast<float>(0x3EC90FDBu);       // 0x82161504: pi / 8
  constexpr float kMinusHalfCone = std::bit_cast<float>(0xBEC90FDBu);  // 0x82161508
  ml::mlRot_s facingRot;
  ml::mlRot_s aheadRot;
  ml::mlVec toTarget;
  ml::mlVec target;
  avatar::avatarRotGetPYR(plant, &facingRot);
  avatar::avatarRotGetPYR(plant, &aheadRot);
  avatar::avatarPosGet(plant, &toTarget);
  avatar::avatarPosGet(BifPlantOf(plant)->attackTarget, &target);
  const float yaw = aheadRot.y;
  const float pitch = facingRot.p;
  ml::mlVec ahead{0.0f, 0.0f, 0.0f};
  ml::mlVecFromPitchYawRad(&ahead, pitch, yaw, kAhead);
  const float x = toTarget.x;
  const float z = toTarget.z;
  const float aheadX = x + ahead.x;
  const float aheadZ = z + ahead.z;
  toTarget = {target.x - x, 0.0f, target.z - z};
  ml::mlVec facing{aheadX - x, 0.0f, aheadZ - z};
  ml::mlVecMeNormalize(&facing);
  ml::mlVecMeNormalize(&toTarget);
  const float dot = Dot(toTarget, facing);
  const float angle = math::mlTrigACos(dot);
  if (angle < kMinusHalfCone) {
    return 0;
  }
  return angle < kHalfCone ? 1u : 0u;
}
DETIP_NATIVE(sub_82312B40, entityAvatarPinataBifPlantWeed_meIsFacingTarget);

// entityAvatarPinataBifPlantWeedInformPlantsOfPoison(weed, radius): every plant within radius whose stats take poison
// (meFindClose over the pinata class 5, meIsCandidateSuitableForPoisoning as the filter) hears from the weed
// (message 431, the weed at +4). The match's class is the constant 5, so the original's tag class branch never runs.
void entityAvatarPinataBifPlantWeedInformPlantsOfPoison(avatar::avatarInst_s* weed, float radius) {
  constexpr uint32_t kTagClassNone = 46;
  constexpr uint32_t kPlantClass = 5;
  struct Match {
    uint32_t tagClass;
    uint32_t one;
  };
  app::appScene_s* scene = weed->scene;
  if (scene == nullptr) {
    return;
  }
  const scene::scenePinataSearchFlags_s classes{0u, 4u, 0u};
  Match match{kPlantClass, 1u};
  ds::dsList2_s found{};
  ds::dsList2ConstructX(&found, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), 0, 0);
  const uint32_t tagClass = match.tagClass;
  scene::scenePinataSearchMatchFunc matcher = nullptr;
  const void* matchData = nullptr;
  uint32_t sameKind = 0;
  if (tagClass != kTagClassNone) {
    matchData = &match;
    matcher = scene::meMatchPinataClass;
    sameKind = support::supportPinataTagClassObjType(tagClass) == 1 ? 1u : 0u;
  }
  scene::meFindClose(scene, weed, nullptr, sameKind, matcher, matchData, &classes, 0u, radius, nullptr, 1u, meIsCandidateSuitableForPoisoning, nullptr, &found);
  uint8_t* first = found.base;
  uint8_t* end = found.top;
  if (first != end) {
    for (uint8_t* entry = first; entry < end; entry += sizeof(Ptr<avatar::avatarInst_s>)) {
      avatar::avatarInst_s* plant = *reinterpret_cast<Ptr<avatar::avatarInst_s>*>(entry);
      PoisonedMsg msg{};
      obj::objMsgInit(&msg.head, kMsgPoisoned);
      msg.poisoner = weed;
      SendMsg(plant, &msg.head);
    }
  }
  ds::dsList2Destruct(&found);
}
DETIP_NATIVE(sub_82312650, entityAvatarPinataBifPlantWeedInformPlantsOfPoison);

// entityAvatarPinataBifPlantWeed_meTurnToTarget(weed, range) (name proposed): the venus flytrap and its target (a
// pinata of kind 0 its kind may attack): within range, facing it, it starts the attack (bundles loaded, the attack
// anim); not facing it, it turns its yaw a quarter of its step toward the side the target is on. A target out of
// range, of another kind or not attackable sets the idle anim.
void entityAvatarPinataBifPlantWeed_meTurnToTarget(avatar::avatarInst_s* weed, float range) {
  constexpr float kTurnRate = 0.25f;  // 0x8212F904
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(weed);
  avatar::avatarInst_s* target = plant->attackTarget;
  const int32_t placeKind = plant->specialAbility;
  if (target->_pinata.tagClass != 0 || entityAvatarPinataBifPlantWeed_meCanTarget(placeKind, target) == 0) {
    entityAvatarPinataBifTree_meSetAnimPlayOnce(weed);
    return;
  }
  ml::mlVec own;
  ml::mlVec targetPos;
  avatar::avatarPosGet(weed, &own);
  avatar::avatarPosGet(plant->attackTarget, &targetPos);
  if (Distance(own, targetPos) > range) {
    entityAvatarPinataBifTree_meSetAnimPlayOnce(weed);
    return;
  }
  if (entityAvatarPinataBifPlantWeed_meIsFacingTarget(weed) != 0) {
    entityAvatarPinataBifPlantWeed_meLoadAttackBundles(weed);
    entityAvatarPinataBifPlantWeedAttackTarget(weed, plant->attackTarget, 0u);
    return;
  }
  ml::mlRot_s rot;
  ml::mlMtx44 mtx;
  avatar::avatarRotGetPYR(weed, &rot);
  ml::mlMtxRotationPYR(&mtx, &rot);
  ml::mlVec toTarget = targetPos - own;
  // toTarget less its part along the weed's own up axis: the side it lies on, normalised (or toTarget when it has no
  // length).
  const ml::mlVec up = Row(mtx, 1);
  ml::mlVec side = toTarget - up * Dot(toTarget, up);
  ml::mlVecNormalizeOr(&side, &side, &toTarget);
  const float onRight = Dot(side, Row(mtx, 0));
  float turn = weed->_timer.secs * kTurnRate;
  if (!(onRight > 0.0f)) {
    turn = -turn;
  }
  rot.y += turn;
  avatar::avatarRotSetPYR(weed, &rot);
  avatar::avatarMtxBuild(weed);
}
DETIP_NATIVE(sub_82312908, entityAvatarPinataBifPlantWeed_meTurnToTarget);

}  // namespace detip::native::entity
