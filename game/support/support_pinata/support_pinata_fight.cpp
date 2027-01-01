// support_pinata_fight, native: pinata fights: the projectiles fighters throw (made here or for the other box), their
// aim, the fight abilities and how they grow with wins, how far fighters stand apart and how often an object must be
// hit to break.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_strategy_types.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/db/db.h"
#include "game/ds/ds_list.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_projectile/entity_avatar_pinata_projectile_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinataactor/pinataactor.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/prim/prim_types.h"
#include "game/support/support_pinata_avatar_support.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_garden_support.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"
#include "math/math_pow.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

using namespace pinata_garden;
namespace fpu = ml::fpu;

namespace {

// The tag class of a fight object (a plant that throws), which takes its projectile and locator from itself.
constexpr uint32_t kClassFightObject = 5;
constexpr uint32_t kProjectileLocatorId = 1;
constexpr float kObjectProjectileRange = 130.0f;                            // 0x82161864
constexpr float kObjectProjectileGravity = -130.0f;                         // 0x82161CCC
constexpr float kObjectProjectileTime = std::bit_cast<float>(0x3F19999Au);  // 0x820CC430, 0.6

// The projectile message to the other boxes (205) and the bits of a game id in it.
constexpr uint32_t kMsgFireProjectile = 205;
constexpr uint32_t kChannelProjectile = 0;

// The aim: a random spread around the target (x in -1..1, y in 0..1, z in -0.6..0.6 of its radius).
constexpr float kSpreadX = 2.0f;                                   // 0x820E6F80
constexpr float kSpreadZ = std::bit_cast<float>(0x3F99999Au);      // 0x821611E8, 1.2
constexpr float kSpreadZBack = std::bit_cast<float>(0x3F19999Au);  // 0x820CC430, 0.6
constexpr float kDefaultTargetRadius = 10.0f;                      // 0x8210A9F4
constexpr double kHalf = 0.5;                                      // 0x82161338

// The fight helper's fixed chances against its two foes.
constexpr float kChanceOverHelper = std::bit_cast<float>(0x3F666666u);   // 0x82048198, 0.9
constexpr float kChanceUnderHelper = std::bit_cast<float>(0x3DCCCCCDu);  // 0x8215C720, 0.1
constexpr int32_t kTagFightHelper = 156;
constexpr int32_t kTagFightHelperFoeA = 13;
constexpr int32_t kTagFightHelperFoeB = 62;

// The win chance table: chances by ability difference from -10, the last for 30 and more.
constexpr int32_t kChanceOffset = 10;
constexpr int32_t kChanceLast = 40;
constexpr int32_t kChanceHigh = 31;

// The tags that never gain fight skill, the champion player stat and the fight skill event.
constexpr int32_t kTagNoSkillA = 29;
constexpr int32_t kTagNoSkillB = 32;
constexpr uint32_t kStatClearFightChamp = 9209;
constexpr uint32_t kEventFightSkill = 383;
constexpr uint32_t kTopLevel = 3;
constexpr uint32_t kNoAccessory = 1;
constexpr uint32_t kTextArgName = 24;  // the characters of the pinata's own name the alert takes

// The pinata body flag (+1120) that lets a hungry or normal pinata learn from fights.
constexpr uint32_t kBodyFlagLearns = 80;

// The messages: the base fight ability (475, its answer a byte at +4), the animated cylinder question (354, the stand
// apart radius from the model when it answers nonzero) and the projectile's default target (480, a point at +4).
constexpr uint32_t kMsgFightAbility = 475;
constexpr uint32_t kMsgStandApart = 354;
constexpr uint32_t kMsgGetAimPoint = 480;

struct FightAbilityMsg_s {
  obj::objMsg_s head;
  uint8_t ability;
  uint8_t unknown_05[3];
};

struct StandApartMsg_s {
  obj::objMsg_s head;
  uint32_t useModel;
};

struct AimPointMsg_s {
  obj::objMsg_s head;
  ml::mlVec point;
};

// The break attempts: the pest hunt that breaks a pest's target at once, the table's name and its 16 abilities a level.
constexpr uint32_t kClassAnimal = 0;
constexpr uint32_t kClassPestTarget = 25;
constexpr uint32_t kStrategyPestHunt = 1153;
constexpr char kBreakAttemptsRef[] = "obj_strength_table";  // 0x8213DE40
constexpr uint32_t kMaxBreakPower = kFightBreakPowers;

// The volumes of a model the target spheres come from: spheres (type 0) of surface mask 5.
constexpr uint32_t kTargetMask = 5;

// The fight anims (0x820D5E30): a primary and a fallback anim table label per supportPinataFightState_e.
struct FightAnim_s {
  const char* primary;
  const char* fallback;
};

constexpr FightAnim_s kFightAnims[] = {
    {"Null", "Null"},
    {"fightattack", "fightattack"},
    {"fightdodge", "fightblock"},
    {"fightdodgeinto", "fightblockinto"},
    {"fightdodgeoutof", "fightblockoutof"},
    {"fighthitlarge", "fighthitlarge"},
    {"fighthitmedium", "fighthitmedium"},
    {"fighthitsmall", "fighthitsmall"},
    {"fightstand", "fighthover"},
    {"fightstandinto", "fighthoverinto"},
    {"fightchargeup", "fightchargeup"},
    {"dizzy", "dizzy?"},
    {"fightstand", "fighthover"},
    {"fightstand", "fighthover"},
    {"fightstand", "fighthover"},
    {"fightstand", "stand"},
    {"fightstand", "fightstand"},
    {"fighthitlarge", "fighthitlarge"},
    {"scared", "scared"},
    {"transition", "transition"},
};

// The fight table the scene keeps open ("fightglobal", the pinata workspace's fightGlobal).
const supportPinataFightGlobal_s* FightGlobal(const app::appScene_s* scene) {
  return static_cast<const supportPinataFightGlobal_s*>(scene->game->fightGlobal.get());
}

// The aim radius of an avatar's model (|model scale * depth * scale z|), the depth its extent's cylinder radius.
float ModelRadius(const avatar::avatarInst_s* avatar) {
  return std::fabs(avatar->_model.scale.z * avatar->_extent.animatedCylinder.radius * avatar->scale.z);
}

// The ability's share of a skill band: floor(wins / winsForBand * bandSize), done in double as the original does.
int32_t SkillBandShare(double wins, int32_t winsForBand, int32_t bandSize) {
  const float share = static_cast<float>((wins / static_cast<double>(winsForBand)) * static_cast<double>(bandSize));
  int32_t whole = fpu::ConvertToInt32TowardZero(share);
  if (static_cast<float>(whole) > share) {
    --whole;
  }
  return whole;
}

// A fight object's own locator id for its projectile (the plant's attackAnim, +4412).
uint32_t FightObjectLocatorId(avatar::avatarInst_s* object) {
  return entity::entityAvatarPinataBifPlantGetAttackAnim(object);
}

// The projectile tag of a fighter's stats. The original reads address 1352 for a fighter without stats; natively that
// is no tag.
int32_t ProjectileTag(const stats::statsCommon_s* stats) {
  return stats != nullptr ? stats::statsCommonGetProjectileTag(stats) : 0;
}

}  // namespace

// supportPinataFightCreateProjectile(fighter, kind, target): a projectile of the fighter's (or fight object's) kind
// thrown from its projectile locator at its opponent (an object throws at target), and sent to the other box when
// hosting. The kind becomes the projectile's projectileDoesDamage, the range its gravity field.
avatar::avatarInst_s* supportPinataFightCreateProjectile(avatar::avatarInst_s* fighter, uint32_t kind, avatar::avatarInst_s* target) {
  if (fighter->scene == nullptr) {
    return nullptr;
  }
  const stats::statsCommon_s* stats = nullptr;
  uint32_t locatorId = kProjectileLocatorId;
  int32_t tag = 0;
  if (fighter->_pinata.tagClass != kClassFightObject) {
    stats = JuiceStats(JuiceOf(fighter));
    tag = ProjectileTag(stats);
  } else {
    const stats::statsCommon_s* const objectStats = JuiceStats(JuiceOf(fighter));
    locatorId = FightObjectLocatorId(fighter);
    tag = objectStats != nullptr ? stats::statsCommonGetObjectProjectileTag(objectStats) : 0;
  }
  const db::dbLocatorUnit_s* const locator = supportPinataFightGetProjectileLocator(fighter, locatorId);
  if (supportPinataTagIsUsable(tag) == 0) {
    return nullptr;
  }
  if (locator == nullptr) {
    return nullptr;
  }
  ml::mlVec pos;
  ml::mlRot_s rot;
  avatar::avatarModelLocatorGetPosition(fighter, locator, &pos);
  avatar::avatarModelLocatorGetRotation(fighter, locator, &rot);
  avatar::avatarInst_s* const projectile = spawn::spawn_supportPinataCreateGeneralEx(fighter->scene, &pos, &rot, tag, fighter, 0, 1.0f, 0.0f);
  if (projectile == nullptr) {
    return nullptr;
  }
  avatar::avatarInst_s* aimAt = target;
  float range = 0.0f;
  float time = 0.0f;
  float gravity = 0.0f;
  if (fighter->_pinata.tagClass != kClassFightObject) {
    aimAt = supportPinataMsg_Send_GetOpponent(fighter);
    range = stats::statsCommonGetProjectileGravity(stats);
    time = stats::statsCommonGetProjectileTime(stats);
    gravity = -range;
  } else {
    range = kObjectProjectileRange;
    time = kObjectProjectileTime;
    gravity = kObjectProjectileGravity;
  }
  ml::mlVec velocity;
  supportPinataFightGetVelocity(fighter, &pos, aimAt, gravity, time, &velocity);
  avatar::avatarVelocitySet(projectile, &velocity);
  entity::entityAvatarPinataProjectileInst_s* const part = entity::ProjectileOf(projectile);
  part->gravity = range;
  part->projectileDoesDamage = kind;
  if (IsHosting()) {
    supportPinataFightFireNetProjectile(projectile, fighter, aimAt);
  }
  return projectile;
}
DETIP_NATIVE(sub_82577638, supportPinataFightCreateProjectile);

// supportPinataFightCreateProjectileRemote(fighter, msg, offset): the projectile another box threw, from its message: a
// projectile made as here when the message says so, else one at the sent (or the locator's) position aimed at the sent
// target.
avatar::avatarInst_s* supportPinataFightCreateProjectileRemote(avatar::avatarInst_s* fighter, live::liveMsg_s* msg, uint32_t offset) {
  if (fighter->scene == nullptr) {
    return nullptr;
  }
  uint32_t flag = 0;
  obj::gameIdComplete_s gameId{};
  uint8_t* const buffer = UnpackLiveMsg(msg, offset);
  uint32_t bit = net::netPackPinataCompressBoolFrom(buffer, &flag, kGameIdBits) + kGameIdBits;
  avatar::avatarInst_s* target = nullptr;
  if (flag != 0) {
    net::netPackCommonAvatarFrom(buffer, &gameId, bit, 1);
    bit += kGameIdBits;
    target = game::gameIdFindOwner(&gameId, 1, 1);
  }
  ml::mlVec pos{0.0f, 0.0f, 0.0f};
  ml::mlRot_s rot{};
  bit += net::netPackPinataCompressBoolFrom(buffer, &flag, bit);
  const int32_t fromLocator = static_cast<int32_t>(flag);
  if (fromLocator == 0) {
    bit += ml::mlNetPosCompressFrom(buffer, &pos, bit, fighter->scene, 0);
  }
  net::netPackPinataCompressBoolFrom(buffer, &flag, bit);
  ReleaseDataBuffer(buffer);
  if (flag != 0) {
    return supportPinataFightCreateProjectile(fighter, 0, target);
  }
  if (fromLocator != 0) {
    const db::dbLocatorUnit_s* const locator = supportPinataFightGetProjectileLocator(fighter, kProjectileLocatorId);
    if (locator != nullptr) {
      avatar::avatarModelLocatorGetPosition(fighter, locator, &pos);
      avatar::avatarModelLocatorGetRotation(fighter, locator, &rot);
    }
  }
  const stats::statsCommon_s* const stats = JuiceStats(JuiceOf(fighter));
  avatar::avatarInst_s* const projectile = spawn::spawn_supportPinataCreateGeneralEx(fighter->scene, &pos, &rot, ProjectileTag(stats), fighter, 0, 1.0f, 0.0f);
  const float gravity = -stats::statsCommonGetProjectileGravity(stats);
  const float time = stats::statsCommonGetProjectileTime(stats);
  ml::mlVec velocity;
  supportPinataFightGetVelocity(fighter, &pos, target, gravity, time, &velocity);
  if (projectile != nullptr) {
    avatar::avatarVelocitySet(projectile, &velocity);
    entity::ProjectileOf(projectile)->projectileDoesDamage = 0;
  }
  return projectile;
}
DETIP_NATIVE(sub_825777F8, supportPinataFightCreateProjectileRemote);

// supportPinataFightFireNetProjectile(projectile, owner, target): the projectile message (205) sent to every connected
// member of the session: the owner, the target if any, a cleared flag, the projectile's position and a set flag.
void supportPinataFightFireNetProjectile(avatar::avatarInst_s* projectile, avatar::avatarInst_s* owner, avatar::avatarInst_s* target) {
  uint8_t* const buffer = GetDataBuffer(1u);
  live::netPackInst_s* const boolPack = net::netPackGetPinataBoolPack();
  net::netPackCommonAvatarTo(buffer, GameIdOf(owner), 0, 1);
  const uint32_t hasTarget = target != nullptr ? 1u : 0u;
  uint32_t value = hasTarget;
  net::netPackInstCompressTo(boolPack, buffer, &value, 0, kGameIdBits);
  uint32_t bits = net::netPackInstGetFirstEntryBits(boolPack) + kGameIdBits;
  if (hasTarget != 0) {
    net::netPackCommonAvatarTo(buffer, GameIdOf(target), bits, 1);
    bits += kGameIdBits;
  }
  value = 0;
  net::netPackInstCompressTo(boolPack, buffer, &value, 0, bits);
  bits += net::netPackInstGetFirstEntryBits(boolPack);
  ml::mlVec pos;
  avatar::avatarPosGet(projectile, &pos);
  bits += ml::mlNetPosCompressTo(buffer, &pos, bits, owner->scene, 0);
  value = 1;
  net::netPackInstCompressTo(boolPack, buffer, &value, 0, bits);
  const uint32_t total = net::netPackInstGetFirstEntryBits(boolPack) + bits;
  SendToSessionMembers(kMsgFireProjectile, buffer, total, kChannelProjectile);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82577A40, supportPinataFightFireNetProjectile);

// supportPinataFightGetVelocity(thrower, from, target, gravity, time, velocity): the velocity that takes a projectile
// from `from` to a random point of the target's sphere (or the thrower's aim point) in `time` under gravity.
void supportPinataFightGetVelocity(avatar::avatarInst_s* thrower, const ml::mlVec* from, avatar::avatarInst_s* target, float gravity, float time, ml::mlVec* velocity) {
  const float spreadX = RandomUnit() * kSpreadX - 1.0f;
  const float spreadY = RandomUnit();
  const float spreadZ = RandomUnit() * kSpreadZ - kSpreadZBack;
  float radius = 0.0f;
  ml::mlVec centre{};
  if (target != nullptr) {
    meGetTargetSphere(target, &centre, &radius);
  } else {
    AimPointMsg_s msg = MakeMsg<AimPointMsg_s>(kMsgGetAimPoint);
    SendMsg(thrower, &msg.head);
    centre = msg.point;
    radius = kDefaultTargetRadius;
  }
  const ml::mlVec aim = centre + ml::mlVec{spreadX, spreadY, spreadZ} * radius;
  ml::mlVec way = aim - *from;
  way.y -= static_cast<float>(gravity * kHalf * time * time);
  *velocity = way * (1.0f / time);
}
DETIP_NATIVE(sub_82577C68, supportPinataFightGetVelocity);

// supportPinataFightAbilityPercentage(attacker, defender): the attacker's chance to win, by the difference of the two
// fight abilities (the fight helper against its two foes is fixed at 0.9 and 0.1). The original indexes the chance
// table past its 41 entries for a difference below -30; natively that reads on through the same record.
float supportPinataFightAbilityPercentage(avatar::avatarInst_s* attacker, avatar::avatarInst_s* defender) {
  const int32_t attackerTag = attacker->_pinata.tag;
  if (attackerTag == kTagFightHelper) {
    const int32_t defenderTag = defender->_pinata.tag;
    if (defenderTag == kTagFightHelperFoeA || defenderTag == kTagFightHelperFoeB) {
      return kChanceOverHelper;
    }
  }
  if (defender->_pinata.tag == kTagFightHelper && (attackerTag == kTagFightHelperFoeA || attackerTag == kTagFightHelperFoeB)) {
    return kChanceUnderHelper;
  }
  const int32_t attack = supportPinataFightGetFightAbility(attacker->scene, attacker);
  const int32_t defence = supportPinataFightGetFightAbility(attacker->scene, defender);
  const int32_t difference = attack - defence;
  const supportPinataFightGlobal_s* const fight = FightGlobal(attacker->scene);
  if (fight == nullptr) {
    return 0.0f;
  }
  const float* const chances = reinterpret_cast<const float*>(fight);
  if (difference < 0) {
    return chances[kChanceOffset - difference];
  }
  if (difference < kChanceHigh) {
    return 1.0f - chances[difference + kChanceOffset];
  }
  return chances[kChanceLast];
}
DETIP_NATIVE(sub_82577E50, supportPinataFightAbilityPercentage);

// meSendFightSkillAlert(avatar, alert): the fight skill game event (383) raised and sent on, with the pinata's name (or
// its kind's name) as its text.
void meSendFightSkillAlert(avatar::avatarInst_s* avatar, uint32_t alert) {
  ui::uiLocTextArgList_s* const args = ui::uiLocTextArgListInit();
  const char16_t* const name = JuiceOf(avatar)->userDefinedName;
  if (name != nullptr) {
    ui::uiLocTextArgListAddTextArg(args, name, kTextArgName);
  } else {
    ui::uiLocTextArgListAddTagNameArg(args, avatar->_pinata.tag);
  }
  game::gameEventSendCharacterFromTableEx(kEventFightSkill, alert, 0xFFFFFFFFu, avatar, 0, 0, 0, 0, args, 0, 0, 0, 1, 0xFFFFFFFFu, 0, 0xFFFFFFFFu);
  game_event::gameEventNetSyncSendCharacterEvent(0xFFFFFFFFu, kEventFightSkill, alert, avatar, 0, 0);
  ui::uiLocTextArgListRelease(args);
}
DETIP_NATIVE(sub_82577F68, meSendFightSkillAlert);

// meAmmendFightSkill(avatar, won, fight): a settled pinata's fight wins counted up (or down on a loss); enough wins move
// it up a skill level, with its alert and the level's accessory in place of the last one.
void meAmmendFightSkill(avatar::avatarInst_s* avatar, uint32_t won, const supportPinataFightGlobal_s* fight) {
  if (avatar->_pinata.tagClass != 0) {
    return;
  }
  const int32_t tag = avatar->_pinata.tag;
  if (tag == kTagNoSkillA || tag == kTagNoSkillB || supportPinataTagIsPest(tag) != 0) {
    return;
  }
  const uint32_t state = avatar->_pinata.tagClass;
  if (state == 0 || state == 2) {
    actor::actorBodyInst_s* const body = BodyOf(avatar);
    if (body != nullptr && BodyFlag(body, kBodyFlagLearns) == 0) {
      return;
    }
  }
  entity::entityBodyPinataAnimalInst_s* const body = AnimalBodyOf(BodyOf(avatar));
  const uint32_t level = static_cast<uint32_t>(body->fightLevel);
  const int32_t wins = body->fightsWonThisLevelCount;
  int32_t count = 0;
  if (won != 0) {
    count = wins + 1;
  } else {
    count = std::max(0, wins - 1);
  }
  // The level reached, its alert, the accessory it takes off and the one it gives.
  const auto levelUp = [&](uint32_t newLevel, uint32_t alert, uint32_t oldAccessory, uint32_t newAccessory, bool removeOld) {
    body->fightLevel = static_cast<int32_t>(newLevel);
    count = 0;
    meSendFightSkillAlert(avatar, alert);
    if (newLevel == kTopLevel) {
      supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatClearFightChamp);
    }
    if (removeOld && pinataactor::pinataactorAccessoryHasAccessory(avatar, static_cast<int32_t>(oldAccessory)) != 0) {
      pinataactor::pinataactorAccessoryRemove(avatar, static_cast<int32_t>(oldAccessory));
    }
    if (newAccessory != kNoAccessory) {
      pinataactor::pinataactorAccessoryAddEx(avatar, static_cast<int32_t>(newAccessory), 0.0f, 1.0f, 0, 0, 0);
    }
  };
  switch (level) {
    case 0:
      if (count >= fight->levels[0].wins) {
        levelUp(1, 19, 0, fight->levels[0].accessory, false);
      }
      break;
    case 1:
      if (count >= fight->levels[1].wins) {
        levelUp(2, 21, fight->levels[0].accessory, fight->levels[1].accessory, true);
      }
      break;
    case 2:
      if (count >= fight->levels[2].wins) {
        levelUp(3, 20, fight->levels[1].accessory, fight->levels[2].accessory, true);
      }
      break;
    case 3:
      count = 0;
      break;
    default:
      break;
  }
  if (wins != count) {
    body->fightsWonThisLevelCount = count;
  }
}
DETIP_NATIVE(sub_82578040, meAmmendFightSkill);

// supportPinataFightGetFightAbility(scene, avatar): the avatar's fight ability: its base (what it answers to message
// 475) plus, for a normal pinata, the share of its skill level's band its wins have earned.
int32_t supportPinataFightGetFightAbility(app::appScene_s* scene, avatar::avatarInst_s* avatar) {
  FightAbilityMsg_s msg = MakeMsg<FightAbilityMsg_s>(kMsgFightAbility);
  msg.ability = 0;
  SendMsg(avatar, &msg.head);
  const int32_t base = msg.ability;
  if (avatar->_pinata.tagClass != 0) {
    return base;
  }
  const entity::entityBodyPinataAnimalInst_s* const body = AnimalBodyOf(BodyOf(avatar));
  const supportPinataFightGlobal_s* const fight = FightGlobal(scene);
  const double wins = static_cast<double>(body->fightsWonThisLevelCount);
  switch (static_cast<uint32_t>(body->fightLevel)) {
    case 0:
      return SkillBandShare(wins, fight->levels[0].wins, fight->levels[0].ability) + base;
    case 1: {
      const int32_t start = fight->levels[0].ability + base;
      return SkillBandShare(wins, fight->levels[1].wins, fight->levels[1].ability - fight->levels[0].ability) + start;
    }
    case 2: {
      const int32_t start = fight->levels[1].ability + base;
      return SkillBandShare(wins, fight->levels[2].wins, fight->levels[2].ability - fight->levels[1].ability) + start;
    }
    case 3:
      return fight->levels[2].ability + base;
    default:
      return base;
  }
}
DETIP_NATIVE(sub_82578288, supportPinataFightGetFightAbility);

// supportPinataFightGetStandApartDistance(avatar): how far fighters stand from the avatar: the fight table's scale
// times its radius (its model's, or its bounding sphere's when it answers 0 to message 354) plus the table's base.
float supportPinataFightGetStandApartDistance(avatar::avatarInst_s* avatar) {
  float sphereRadius = 0.0f;
  const supportPinataFightGlobal_s* const fight = FightGlobal(avatar->scene);
  StandApartMsg_s msg = MakeMsg<StandApartMsg_s>(kMsgStandApart);
  msg.useModel = 1;
  SendMsg(avatar, &msg.head);
  float radius = 0.0f;
  if (msg.useModel != 0) {
    radius = ModelRadius(avatar);
  } else {
    ml::mlVec centre;
    avatar::avatarExtentGetBoundingSphereTransformed(avatar, &centre, &sphereRadius);
    radius = sphereRadius;
  }
  return fight->standApartBase + fight->standApartScale * radius;
}
DETIP_NATIVE(sub_825784A0, supportPinataFightGetStandApartDistance);

// supportPinataFightGetBreakAtemptsForObject(attempts, attacker, object): whether the attacker can break the object,
// and in how many hits (written to attempts): one for a pest hunting a pest object or for a cocoon that can go, else
// the break table's entry for the object's level and the attacker's ability (capped at 16). The original reads the
// level from address 672 for an object without stats; natively that is level 0. The break table ("obj_strength_table")
// is a supportPinataFightObjectStrengthTable_s, its levels' hits read as the original read its words: one run of 16 a
// level at level * 16 + power - 1 (so power 0 reads the level before's last hits); an index outside the table read
// whatever lay around the asset on the console, natively no hits.
uint32_t supportPinataFightGetBreakAtemptsForObject(uint32_t* attempts, avatar::avatarInst_s* attacker, avatar::avatarInst_s* object) {
  const int32_t tag = attacker->_pinata.tag;
  bool once = false;
  if (supportPinataTagClassify(tag) == static_cast<int32_t>(kClassAnimal)) {
    if (tags::IsSour(tag) && object->_pinata.tagClass == kClassPestTarget && ActorOf(attacker)->strategy->strategyId == kStrategyPestHunt) {
      once = true;
    }
  }
  if (!once) {
    const stats::statsCommon_s* stats = nullptr;
    if (pinatajuice::pinatajuiceInst_s* const juice = JuiceOf(object); juice != nullptr) {
      stats = JuiceStats(juice);
    }
    if (object->_pinata.tagClass == 0 && supportPinataMsg_Send_HasCocoonAndCanBeDestroyed(object) != 0) {
      once = true;
    } else {
      uint8_t ability = 0;
      pinataactor::pinataactorStatsGetFightAbility(attacker, &ability);
      const uint32_t level = (stats != nullptr ? stats::statsCommonGetBreakSize(stats) : 0u) & 0xFFu;
      uint32_t power = ability;
      power = std::min(power, kMaxBreakPower);
      uint8_t aid[obj::kAidSize];
      game::gameAssetRefGetAid(kBreakAttemptsRef, aid);
      const auto* const table = static_cast<const supportPinataFightObjectStrengthTable_s*>(asset::assetManOpen_821D1CD0(aid));
      const int64_t at = static_cast<int64_t>(((level << 4) & 0xFF0u) + (power & 0xFFu)) - 1;
      int32_t hits = 0;
      if (table != nullptr && at >= 0 && static_cast<uint64_t>(at) < table->levels.size() * kFightBreakPowers) {
        hits = table->levels[static_cast<size_t>(at) / kFightBreakPowers].hits[static_cast<size_t>(at) % kFightBreakPowers];
      }
      uint32_t result = 0;
      if (hits > 0) {
        if (attempts != nullptr) {
          *attempts = static_cast<uint32_t>(hits);
        }
        result = 1;
      }
      asset::assetManCloseData(table);
      return result;
    }
  }
  if (attempts != nullptr) {
    *attempts = 1;
  }
  return 1;
}
DETIP_NATIVE(sub_82578560, supportPinataFightGetBreakAtemptsForObject);

// supportPinataFightGetProjectileLocator(avatar, id): the avatar's first locator with the id, null when it has none.
// (The original counts down a locator index that it always starts at 0, so the first one found is the answer.)
const db::dbLocatorUnit_s* supportPinataFightGetProjectileLocator(avatar::avatarInst_s* avatar, uint32_t id) {
  Ptr<const db::dbLocatorUnit_s> unit = nullptr;
  const db::dbLocator_s* const locators = avatar->_model.locators;
  if (locators == nullptr || db::dbLocatorGetNextUnitWithId(locators, &unit, id) == 0) {
    return nullptr;
  }
  return unit;
}
DETIP_NATIVE(sub_825786B8, supportPinataFightGetProjectileLocator);

// supportPinataFightSetAnim(avatar, anim): the fight anim's primary (or else its fallback) entry of the avatar's anim
// table played; 0 when the avatar has neither. The original reads its anim table past its 20 entries for a larger anim;
// natively such an anim has neither.
uint32_t supportPinataFightSetAnim(avatar::avatarInst_s* avatar, uint32_t anim) {
  if (anim >= std::size(kFightAnims)) {
    return 0;
  }
  const anim::animTableEntry_s* entry = nullptr;
  if (avatar->_anim.table != nullptr) {
    entry = avatar::avatarAnimTableGetAnimTableEntry(avatar, kFightAnims[anim].primary, nullptr);
  }
  if (entry == nullptr) {
    if (avatar->_anim.table == nullptr) {
      return 0;
    }
    entry = avatar::avatarAnimTableGetAnimTableEntry(avatar, kFightAnims[anim].fallback, nullptr);
    if (entry == nullptr) {
      return 0;
    }
  }
  avatar::avatarAnimTableSetAnimFromExternTableEntry(avatar, avatar->_anim.table, entry);
  return 1;
}
DETIP_NATIVE(sub_82578730, supportPinataFightSetAnim);

// meGetTargetSphere(avatar, centre, radius): a random one of the avatar's hit spheres (its volumes of mask 5, in world
// space), or its position with radius 1 when it has none. The original walks volume records from address 8 for an
// avatar without a model; natively it has none.
void meGetTargetSphere(avatar::avatarInst_s* avatar, ml::mlVec* centre, float* radius) {
  const uint32_t count = avatar::avatarVolumeGetNumberOfVolumesWithMask(avatar, kTargetMask);
  Ptr<ds::dsList_s> list = ds::dsListAllocX(static_cast<int32_t>(sizeof(prim::PrimUnion_u)), static_cast<int32_t>(count));
  const db::dbModel_s* const model = avatar->_model.model;
  model::modelInst_s* const drawModel = avatar->_model.draw;
  const anim::animPose_s* const pose = drawModel != nullptr ? gl::glModelGetPose(drawModel) : nullptr;
  const avatar::avatarVolumeUnit_s* volume = model != nullptr ? pinata_avatar::FirstVolumeUnit(model) : nullptr;
  for (; volume != nullptr; volume = pinata_avatar::NextVolumeUnit(volume)) {
    if ((volume->surfaceMask & kTargetMask) != 0 && volume->type < 1) {
      auto* const sphere = static_cast<prim::PrimSphere_s*>(ds::dsListInsert(&list));
      db::dbVolumeSphereTransformToPrimSphere(reinterpret_cast<const db::dbModelVolume_s*>(volume), &avatar->_mtx.basis, pose, sphere);
    }
  }
  ds::dsList_s* const spheres = list;
  if (spheres->top == spheres->base) {
    avatar::avatarPosGet(avatar, centre);
    *radius = 1.0f;
    gl::glMemFree(spheres);
    return;
  }
  const float unit = RandomUnit();
  const float countF = static_cast<float>(static_cast<int32_t>(spheres->listSize));
  const int32_t index = fpu::ConvertToInt32TowardZero(unit * countF);
  const auto* const sphere = reinterpret_cast<const prim::PrimSphere_s*>(spheres->base.get() + static_cast<uint32_t>(index) * spheres->blockSize);
  *centre = sphere->centre;
  *radius = sphere->radius;
  gl::glMemFree(spheres);
}
DETIP_NATIVE(sub_825787C0, meGetTargetSphere);

}  // namespace detip::native::support
