// support_pinata_booty, native: the booty (coins and prizes) pinatas and smashed things drop: a random point to scatter
// it to, the booty of an avatar's stats, and money broken into coins of each kind.

#include <bit>
#include <cstdint>
#include <cstdlib>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_money/entity_avatar_pinata_money_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce/entity_avatar_pinata_produce_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_sweet/entity_avatar_pinata_sweet_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_crate_pending.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_sweet.h"
#include "game/support/support_pinata_sweet_support.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_rsqrt.h"
#include "ml/ml_types.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

using namespace pinata_sweet;

namespace {

constexpr float kBootyRadius = 10.0f;  // 0x8210A9F4

// The tutorial's booty line, said when an avatar drops its booty during the tutorial.
constexpr uint32_t kEventBooty = 383;
constexpr uint32_t kEventBootyFirst = 119;

// The coins, largest first (their tags).
constexpr int32_t kCoinTags[] = {1002, 1001, 1000, 999};

// What each dropped item is thrown with. Each turns by a random -4 pi to 4 pi about y (pinata_sweet's kSpinRange and
// kSpinOffset), a sweet about x and z too; a sweet is thrown at 100, anything else at 10. The throw's direction is
// random, half a turn either way in yaw and a pitch of -pi / 3 to -pi / 6. With a launch, the velocity is instead random
// in x and z (-250 to 250) and 150 to 450 up.
constexpr float kSweetThrowSpeed = std::bit_cast<float>(0x42C80000u);  // 0x8215C72C, 100
constexpr float kItemThrowSpeed = std::bit_cast<float>(0x41200000u);   // 0x8210A9F4, 10
constexpr float kYawRange = std::bit_cast<float>(0x40C90FDBu);         // 0x82161148, 2 pi
constexpr float kYawOffset = std::bit_cast<float>(0x40490FDBu);        // 0x8216123C, pi
constexpr float kPitchRange = std::bit_cast<float>(0x3F060A92u);       // 0x821613CC, pi / 6
constexpr float kPitchOffset = std::bit_cast<float>(0x3F860A92u);      // 0x82161488, pi / 3
constexpr float kLaunchRange = std::bit_cast<float>(0x43FA0000u);      // 0x82161768, 500
constexpr float kLaunchOffset = std::bit_cast<float>(0x437A0000u);     // 0x82161734, 250
constexpr float kLaunchUpRange = std::bit_cast<float>(0x43960000u);    // 0x821614D4, 300
constexpr float kLaunchUpBase = std::bit_cast<float>(0x43160000u);     // 0x82161730, 150

// A seed's planting launch: its angle, speed and spin and the launch kind.
constexpr float kSeedLaunchAngle = std::bit_cast<float>(0x43340000u);  // 0x82161498, 180
constexpr float kSeedLaunchSpeed = std::bit_cast<float>(0x40800000u);  // 0x8216118C, 4
constexpr float kSeedLaunchSpin = std::bit_cast<float>(0x41800000u);   // 0x8200843C, 16
constexpr uint32_t kSeedLaunchKind = 4;

// The classes meCreateBootyAtPos sets up apart, and what it sets them to.
constexpr int32_t kClassFruit = 17;
constexpr int32_t kClassMoney = 22;
constexpr int32_t kClassProduce = 25;
constexpr int32_t kClassSeed = 28;
constexpr int32_t kClassSweet = 35;
constexpr int32_t kClassVegetable = 36;
constexpr int32_t kFruitRestFallen = 4;
constexpr int32_t kFruitRestingFirst = 350;  // fruit tags 350 to 354 keep their rest state
constexpr int32_t kFruitRestingLast = 354;
constexpr int32_t kTagProduceRolling = 719;
constexpr int32_t kProduceModeDropped = 3;
constexpr uint32_t kGameEventSeedDropped = 14;

// The thread's random seed stepped once: a float in [1, 2), and the draw less one, times range, less offset.
float RandomSpread(float range, float offset) {
  return (RandomOneToTwo() - 1.0f) * range - offset;
}

// A tag's stats unit opened and closed again (its use count lowered, as the original inlines it), and the stats it
// holds (null for no unit).
stats::statsManagerUnit_s* StatsOpen(int32_t tag) {
  return stats::meLoadStats(tag);
}

void StatsClose(stats::statsManagerUnit_s* unit) {
  if (unit != nullptr) {
    --unit->refCount;
  }
}

// The coins of one kind money makes, its rest left in rest. The original traps on a coin worth 0 (its divide by zero
// checks); a coin without stats reads its value from guest address 840 there, and natively is worth 0 and traps.
uint32_t CoinsOf(int32_t tag, uint32_t& rest) {
  stats::statsManagerUnit_s* const unit = StatsOpen(tag);
  const stats::statsCommon_s* const stats = unit != nullptr ? unit->common.get() : nullptr;
  const uint32_t value = stats != nullptr ? stats::statsCommonGetMoneyValue(stats) : 0u;
  StatsClose(unit);
  if (value == 0) {
    std::abort();  // twllei: the division by zero
  }
  const uint32_t money = rest;
  rest = money - (money / value) * value;
  return (money - rest) / value;
}

// The pinata avatar's velocity of a dropped item.
void SetItemVelocity(avatar::avatarInst_s* item, const ml::mlVec& velocity) {
  PinataAvatarOf(item)->velocity = velocity;
}

}  // namespace

// meGetRandomPosInSphereAboveGround(centre, radius, pos): a random point on the sphere around centre, kept at or above
// the ground (height 0). pos may be centre.
void meGetRandomPosInSphereAboveGround(const ml::mlVec* centre, float radius, ml::mlVec* pos) {
  // Drawn z, then y, then x.
  const float z = RandomUnit() * 2.0f - 1.0f;
  const float y = RandomUnit() * 2.0f - 1.0f;
  const float x = RandomUnit() * 2.0f - 1.0f;
  const ml::mlVec direction{x, y, z};
  *pos = *centre + direction * ml::mlFastInvSqrt(LengthSq(direction)) * radius;
  if (pos->y < 0.0f) {
    pos->y = 0.0f;
  }
}
DETIP_NATIVE(sub_82571278, meGetRandomPosInSphereAboveGround);

// supportPinataBootyCreateForAvatar(avatar): the booty of the avatar's stats dropped where it is (and during the
// tutorial, the booty line said for the cursor whose display is shown). Nothing while the guest word at 0x83DC25F0 is
// set. Retail quirk: an avatar without stats reads its booty from guest address 636; natively it has none.
void supportPinataBootyCreateForAvatar(avatar::avatarInst_s* avatar) {
  if (ui::uiTutorialGetReleased() != 0) {
    return;
  }
  const stats::statsCommon_s* stats = nullptr;
  if (pinatajuice::pinatajuiceInst_s* const juice = JuiceOf(avatar); juice != nullptr) {
    stats = JuiceStats(juice);
  }
  const uint32_t booty = stats != nullptr ? stats::statsCommonGetBooty(stats) : 0u;
  if (booty == 0) {
    return;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  if (player::playerInstGetTutorialFlag() != 0) {
    cursor::cursorInst_s* cursor = nullptr;
    if (app::appScene_s* const scene = avatar->scene; scene != nullptr && PinataOf(scene) != nullptr) {
      cursor = PinataOf(scene)->cursorTargets.cursorShown;
    }
    game::gameEventSendCharacterFromTable(kEventBooty, kEventBootyFirst, nullptr, reinterpret_cast<avatar::avatarInst_s*>(cursor), nullptr, 1u);
  }
  supportPinataBootyCreateMoneyAtPos(avatar->scene, &pos, booty, kBootyRadius);
}
DETIP_NATIVE(sub_82572C10, supportPinataBootyCreateForAvatar);

// supportPinataBootyCreateMoneyAtPos(scene, pos, amount, radius): the amount dropped at pos as the fewest coins (at
// least one of the smallest), scattered within radius. Returns what meCreateBootyAtPos does.
uint32_t supportPinataBootyCreateMoneyAtPos(app::appScene_s* scene, const ml::mlVec* pos, uint32_t amount, float radius) {
  uint32_t rest = amount;
  uint32_t coins[4];
  coins[0] = CoinsOf(kCoinTags[0], rest);
  coins[1] = CoinsOf(kCoinTags[1], rest);
  coins[2] = CoinsOf(kCoinTags[2], rest);
  coins[3] = CoinsOf(kCoinTags[3], rest);
  uint32_t total = coins[3] + coins[2] + coins[1] + coins[0];
  if (total == 0) {
    coins[3] = 1;
    total = 1;
  }
  int32_t* const tags = static_cast<int32_t*>(gl::glMemAlloc(total * static_cast<uint32_t>(sizeof(int32_t))));
  uint32_t next = 0;
  for (uint32_t kind = 0; kind < 4; ++kind) {
    for (uint32_t i = 0; i < coins[kind]; ++i) {
      tags[next++] = kCoinTags[kind];
    }
  }
  const uint32_t booty = meCreateBootyAtPos(scene, pos, radius, tags, total, 1u, 0u);
  gl::glMemFree(tags);
  return booty;
}
DETIP_NATIVE(sub_82572D00, supportPinataBootyCreateMoneyAtPos);

// meCreateBootyAtPos(scene, pos, radius, tags, count, perItem, launch): count items dropped at random points of the
// sphere of radius around pos, each of tags[i] (perItem set) or all of tags[0], when the garden budget allows the tag.
// Each is thrown off at a random angle (launched instead when launch is set) and set up by its class: fruit rests,
// seeds plant (and raise the seed dropped event), sweets rest on the floor, vegetables start their animation. Returns 1
// when any item was made, else 0.
uint32_t meCreateBootyAtPos(app::appScene_s* scene, const ml::mlVec* pos, float radius, const int32_t* tags, uint32_t count, uint32_t perItem, uint32_t launch) {
  uint32_t made = 0;
  for (uint32_t i = 0; i < count; ++i) {
    const int32_t tag = perItem != 0 ? tags[i] : tags[0];
    const int32_t tagClass = supportPinataTagClassify(tag);
    if (garden::gardenBudgetGetIsTagAvailable(tag, tagClass) == 0) {
      continue;
    }
    const bool sweet = tagClass == kClassSweet;
    float spinX = 0.0f;
    float spinZ = 0.0f;
    if (sweet) {
      spinZ = RandomSpread(kSpinRange, kSpinOffset);
      spinX = RandomSpread(kSpinRange, kSpinOffset);
    }
    const float spinY = RandomSpread(kSpinRange, kSpinOffset);
    const ml::mlRot_s rotation{spinX, spinY, spinZ};

    ml::mlVec velocity{};
    if (launch == 0) {
      const float speed = sweet ? kSweetThrowSpeed : kItemThrowSpeed;
      const float yawDraw = RandomOneToTwo();
      const float pitchDraw = RandomOneToTwo();
      const float yaw = (yawDraw - 1.0f) * kYawRange - kYawOffset;
      const float pitch = (pitchDraw - 1.0f) * kPitchRange - kPitchOffset;
      ml::mlVecFromPitchYawRad(&velocity, pitch, yaw, speed);
    } else {
      velocity.x = RandomSpread(kLaunchRange, kLaunchOffset);
      velocity.z = RandomSpread(kLaunchRange, kLaunchOffset);
      velocity.y = (RandomOneToTwo() - 1.0f) * kLaunchUpRange + kLaunchUpBase;
    }

    ml::mlVec drop;
    meGetRandomPosInSphereAboveGround(pos, radius, &drop);
    avatar::avatarInst_s* const item = spawn::spawn_supportPinataCreateGeneral(scene, &drop, &rotation, 1.0f, tag, 1.0f, 0u);
    made = 1;
    supportPinataMsg_Send_JournalEntryUnlock(tag);
    if (item == nullptr) {
      continue;  // the original goes on to write through the missing item
    }
    switch (tagClass) {
      case kClassFruit:
        entity::entityAvatarPinataFruit_meRestOnFloor(item, &velocity, 1u, 1u, scene);
        if (tag < kFruitRestingFirst || tag > kFruitRestingLast) {
          *entity::entityAvatarPinataFruitGetRestState(item) = kFruitRestFallen;
        }
        break;
      case kClassMoney:
        if (launch != 0) {
          entity::MoneyOf(item)->vp = velocity;
        }
        break;
      case kClassProduce:
        if (tag == kTagProduceRolling) {
          entity::entityAvatarPinataProduceInst_s* const produce = entity::avatar_support::EntityPartOf<entity::entityAvatarPinataProduceInst_s>(item);
          produce->wantedMode = kProduceModeDropped;
          SetItemVelocity(item, velocity);
          produce->shouldNotifyAnimalsOnRest = 1;
        }
        break;
      case kClassSeed: {
        const entity::entityAvatarPinataSeedLaunch_s plant{kSeedLaunchAngle, kSeedLaunchSpeed, kSeedLaunchSpin, *pos, drop};
        if (launch != 0) {
          entity::entityAvatarPinataSeedSetInitialActionPlant(item, &velocity);
        } else {
          entity::entityAvatarPinataSeedSetInitialActionLaunch(item, &plant, kSeedLaunchKind, &velocity);
        }
        supportPinataGameEvent_s event{};
        event.type = kGameEventSeedDropped;
        event.alert[0] = static_cast<uint32_t>(tag);
        supportPinataMsg_Send_GameEvent(&event);
        supportPinataMsg_Send_JournalEntryUnlock(tag);
        break;
      }
      case kClassSweet: {
        entity::entityAvatarPinataSweetInst_s* const part = entity::avatar_support::EntityPartOf<entity::entityAvatarPinataSweetInst_s>(item);
        SetItemVelocity(item, velocity);
        part->sweet.rotation = rotation;
        supportPinataAvatarSweetSetInitialActionRestOnFloor(item, &part->sweet, &velocity, 1u, 0u);
        break;
      }
      case kClassVegetable: {
        entity::entityAvatarPinataVegetableInst_s* const vegetable = entity::avatar_support::EntityPartOf<entity::entityAvatarPinataVegetableInst_s>(item);
        SetItemVelocity(item, velocity);
        vegetable->wantedMode = entity::kVegetableModeGrowing;
        vegetable->nextWantedMode = entity::kVegetableModeResting;
        if (item->_anim.table != nullptr) {
          const anim::animTableEntry_s* const entry = avatar::avatarAnimTableGetAnimTableEntry(item, vegetable->landAnim, nullptr);
          if (entry != nullptr) {
            avatar::avatarAnimTableSetAnimFromExternTableEntry(item, item->_anim.table, entry);
          }
        }
        if (item->_anim.mixer != nullptr) {
          avatar::animMixerSetStreamCycle(item->_anim.mixer, 0u, 1.0f);
        }
        avatar::avatarAnimPostAttachUpdate(item);
        vegetable->shouldNotifyAnimalsOnRest = 1;
        vegetable->nextWantedMode = entity::kVegetableModeRotten;
        break;
      }
      default:
        SetItemVelocity(item, velocity);
        break;
    }
  }
  return made;
}
DETIP_NATIVE(sub_82572F88, meCreateBootyAtPos);

}  // namespace detip::native::support
