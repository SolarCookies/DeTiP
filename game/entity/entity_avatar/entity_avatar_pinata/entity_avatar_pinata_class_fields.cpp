// entity_avatar_pinata_class_fields, native only: the fields of the pinata avatar classes' own parts other modules read
// and write in place on the guest, the support module by their guest offsets. Natively each class's part has its own layout, so an
// offset is looked up in the part of the avatar's class (its tag class).

#include <algorithm>
#include <cstdint>
#include <set>
#include <utility>

#include "game/avatar/avatar.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_biftree/entity_avatar_pinata_biftree_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_flowerhead/entity_avatar_pinata_flowerhead_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit/entity_avatar_pinata_fruit_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_lifesweet/entity_avatar_pinata_lifesweet_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce/entity_avatar_pinata_produce_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_prop/entity_avatar_pinata_prop_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_sweet/entity_avatar_pinata_sweet_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable_types.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_sweet_types.h"
#include "platform/platform_log.h"

namespace detip::native::entity {

namespace {

// The tag classes whose parts are reached so (supportPinataTagClassify).
constexpr uint32_t kClassBifTree = 6;
constexpr uint32_t kClassProp = 13;
constexpr uint32_t kClassFlowerHead = 16;
constexpr uint32_t kClassFruit = 17;
constexpr uint32_t kClassLifeSweet = 21;
constexpr uint32_t kClassProduce = 25;
constexpr uint32_t kClassSeed = 28;
constexpr uint32_t kClassSweet = 35;
constexpr uint32_t kClassVegetable = 36;

// A sweet's part (supportPinataAvatarSweet_s), which starts at `first` in the guest's part: itself, or its spin.
void* SweetField(support::supportPinataAvatarSweet_s& sweet, uint32_t first, uint32_t offset) {
  constexpr uint32_t kSpin = 60;
  if (offset == first) {
    return &sweet;
  }
  return offset == first + kSpin ? &sweet.rotation : nullptr;
}

void* FruitField(entityAvatarPinataFruitInst_s& fruit, uint32_t offset) {
  switch (offset) {
    case 3776: return &fruit.foodSource;
    case 3796: return &fruit.wantedMode;
    case 3800: return &fruit.nextWantedMode;
    case 3832: return &fruit.maturity;
    case 4724: return &fruit.shouldNotifyAnimalsOnRest;
    default: return nullptr;
  }
}

void* VegetableField(entityAvatarPinataVegetableInst_s& vegetable, uint32_t offset) {
  switch (offset) {
    case 3792: return &vegetable.wantedMode;
    case 3796: return &vegetable.nextWantedMode;
    case 3820: return vegetable.landAnim;
    case 4768: return &vegetable.shouldNotifyAnimalsOnRest;
    default: return nullptr;
  }
}

void* FlowerHeadField(entityAvatarPinataFlowerHeadInst_s& head, uint32_t offset) {
  switch (offset) {
    case 3784: return &head.wantedMode;
    case 3800: return &head.timer;
    case 4692: return &head.shouldNotifyAnimalsOnRest;
    default: return nullptr;
  }
}

void* SeedField(entityAvatarPinataSeedInst_s& seed, uint32_t offset) {
  switch (offset) {
    case 3792: return &seed.wantedMode;
    case 3796: return &seed.nextWantedMode;
    case 5276: return &seed.shouldNotifyAnimalsOnRest;
    default: return nullptr;
  }
}

void* ProduceField(entityAvatarPinataProduceInst_s& produce, uint32_t offset) {
  switch (offset) {
    case 3788: return &produce.wantedMode;
    case 3796: return &produce.shouldNotifyAnimalsOnRest;
    default: return nullptr;
  }
}

void* PropField(entityAvatarPinataPropInst_s& prop, uint32_t offset) {
  switch (offset) {
    case 3780: return &prop.wantedMode;
    case 3828: return &prop.areGlobalEffectsActive;
    default: return nullptr;
  }
}

void* ClassField(avatar::avatarInst_s* avatar, uint32_t offset) {
  constexpr uint32_t kSweetFirst = 3776;
  constexpr uint32_t kLifeSweetFirst = 3784;
  constexpr uint32_t kBifTreeMode = 3820;
  switch (avatar->_pinata.tagClass) {
    case kClassBifTree: return offset == kBifTreeMode ? &BifTreeOf(avatar)->mode : nullptr;
    case kClassProp: return PropField(*PropOf(avatar), offset);
    case kClassFlowerHead: return FlowerHeadField(*FlowerHeadOf(avatar), offset);
    case kClassFruit: return FruitField(*FruitOf(avatar), offset);
    case kClassLifeSweet: return SweetField(LifeSweetOf(avatar)->sweet, kLifeSweetFirst, offset);
    case kClassProduce: return ProduceField(*ProduceOf(avatar), offset);
    case kClassSeed: return SeedField(*SeedOf(avatar), offset);
    case kClassSweet: return SweetField(SweetOf(avatar)->sweet, kSweetFirst, offset);
    case kClassVegetable: return VegetableField(*VegetableOf(avatar), offset);
    default: return nullptr;
  }
}

// Stands in for a field that is not in the lists above: zeroed memory of its own, with room for the largest field, so a
// caller added later reads nothing rather than another field. The log names each one once.
void* MissingField(const avatar::avatarInst_s* avatar, uint32_t offset) {
  static std::set<std::pair<uint32_t, uint32_t>> named;
  const uint32_t tagClass = avatar->_pinata.tagClass;
  if (named.emplace(tagClass, offset).second) {
    platform::LogError("avatar: the part of tag class {} has no field for the original's offset {} (tag {}); it reads as 0 and what is written to it is lost", tagClass, offset, avatar->_pinata.tag);
  }
  alignas(support::supportPinataAvatarSweet_s) static uint8_t none[sizeof(support::supportPinataAvatarSweet_s)];
  std::ranges::fill(none, uint8_t{0});
  return none;
}

}  // namespace

// entityAvatarPinataGetClassField(avatar, offset): the field of the avatar's class at the guest's offset.
void* entityAvatarPinataGetClassField(avatar::avatarInst_s* avatar, uint32_t offset) {
  void* const field = ClassField(avatar, offset);
  return field != nullptr ? field : MissingField(avatar, offset);
}

// The plant's and the tree's fields the cursor's camera and the shop read: whether it is happy for good, its catalysts
// added, its maturity (2 growing, 4 mature, 8 old) and the tree's mode.
uint32_t entityAvatarPinataBifPlantGetIsPermanentlyHappy(const avatar::avatarInst_s* plant) {
  return BifPlantOf(plant)->isPermanentlyHappy;
}

int32_t entityAvatarPinataBifPlantGetNumCatalystsAdded(const avatar::avatarInst_s* plant) {
  return BifPlantOf(plant)->numCatalystsAdded;
}

int32_t entityAvatarPinataBifPlantGetMaturity(const avatar::avatarInst_s* plant) {
  return BifPlantOf(plant)->maturity;
}

uint32_t entityAvatarPinataBifTreeGetIsPermanentlyHappy(const avatar::avatarInst_s* tree) {
  return BifTreeOf(tree)->isPermanentlyHappy;
}

int32_t entityAvatarPinataBifTreeGetNumCatalystsAdded(const avatar::avatarInst_s* tree) {
  return BifTreeOf(tree)->numCatalystsAdded;
}

int32_t entityAvatarPinataBifTreeGetMaturity(const avatar::avatarInst_s* tree) {
  return BifTreeOf(tree)->maturity;
}

int32_t entityAvatarPinataBifTreeGetMode(const avatar::avatarInst_s* tree) {
  return BifTreeOf(tree)->mode;
}

// What the pests and the throwing plants read of a plant in place: its mode (+0xEEC), its watermeter's level (+4000)
// and third level, the dry line (+4032), the plant mask of its stats (+944 of the stats, 0 without), its attack anim
// (+0x113C) and the part manager it keeps before it has a trunk (plant +0xF9C, tree +0xF90).
int32_t entityAvatarPinataBifPlantGetMode(avatar::avatarInst_s* plant) {
  return BifPlantOf(plant)->mode;
}

float entityAvatarPinataBifPlantGetWaterLevel(const avatar::avatarInst_s* plant) {
  return BifPlantOf(plant)->watermeter.level;
}

float entityAvatarPinataBifPlantGetDryLevel(const avatar::avatarInst_s* plant) {
  return BifPlantOf(plant)->watermeter.spec.levels[2];
}

uint32_t entityAvatarPinataBifPlantGetStatsFlags(const avatar::avatarInst_s* plant) {
  const stats::statsManagerUnit_s* unit = avatar::avatarInstGetObjectStatsUnit(plant);
  if (unit == nullptr || unit->common == nullptr) {
    return 0;
  }
  return reinterpret_cast<const stats::statsAvatarBifPlant_s*>(unit->common.get())->plantMask;
}

uint16_t entityAvatarPinataBifPlantGetAttackAnim(const avatar::avatarInst_s* plant) {
  return BifPlantOf(plant)->attackAnim;
}

bif::bifPartInst_s* entityAvatarPinataBifPlantGetCollaboration(const avatar::avatarInst_s* plant) {
  return BifPlantOf(plant)->collaboration;
}

bif::bifPartInst_s* entityAvatarPinataBifTreeGetCollaboration(const avatar::avatarInst_s* tree) {
  return BifTreeOf(tree)->collaboration;
}

// A dug up produce's wanted mode (+3788) and notify on rest flag (+3796), which GoMining sets in place.
int32_t* entityAvatarPinataProduceWantedMode(avatar::avatarInst_s* produce) {
  return &ProduceOf(produce)->wantedMode;
}

uint32_t* entityAvatarPinataProduceNotifyOnRest(avatar::avatarInst_s* produce) {
  return &ProduceOf(produce)->shouldNotifyAnimalsOnRest;
}

}  // namespace detip::native::entity
