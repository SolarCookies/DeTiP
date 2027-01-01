// stats_avatar_accessory, native: an accessory's model and bonuses.

#include "game/modding/accessories/species_accessories.h"
#include "game/stats/stats.h"
#include "game/stats/stats_pending.h"
#include "game/stats/stats_support.h"
#include "game/support/support_pinata_msg.h"
#include "core/native.h"

namespace detip::native::stats {

namespace {

constexpr const char* kDefaultModelFormat = "aid_accessorymodel_pinata_default_%s";          // 0x8213CD74
constexpr const char* kAnimalModelFormat = "aid_accessorymodel_pinata_avatar_animal_%s_%s";  // 0x8213CD9C

// The base tag statsAvatarAccessoryGetModelAid gives the default model.
constexpr int32_t kDefaultModelBaseTag = 1;

// statsAvatarAccessory_Bonus_e: the bonuses there are.
constexpr uint32_t kBonusCount = 9;

// A bonus's value, negated for a penalty.
int32_t SignedBonus(const statsAccessory_BonusEffectOffset_s& bonus) {
  return bonus.effect == kBonusTypePenalty ? static_cast<int32_t>(0u - static_cast<uint32_t>(bonus.value)) : bonus.value;
}

}  // namespace

// statsAvatarAccessoryGetModelAid(stats, tag, aid) (the link places it in stats_actor_movement, the IDA name says
// accessory): the accessory's model aid text for the animal of tag (its default model for base tag 1); when the model
// does not exist the text is emptied and the answer is 0.
int32_t statsAvatarAccessoryGetModelAid(const statsAvatarAccessory_s* stats, int32_t tag, char* aid) {
  const int32_t number = support::supportPinataAnimalGetBaseTag(tag);
  if (number == kDefaultModelBaseTag) {
    asset::assetIdPrintf(aid, kDefaultModelFormat, stats->common.name);
  } else {
    const char* name = support::supportPinataTagGetResourceName(modding::accessories::WornBySpecies(number));
    asset::assetIdPrintf(aid, kAnimalModelFormat, name, stats->common.name);
  }
  uint8_t model[kAidSize];
  asset::statsCommonGetStatsAidFromTag(aid, model);
  if (asset::assetDbExists(model) != 0) {
    return 1;
  }
  aid[0] = '\0';
  return 0;
}
DETIP_NATIVE(sub_8254B5B0, statsAvatarAccessoryGetModelAid);

// stage 1 not verified yet
// statsAvatarAccessoryGetBonus(stats, bonus): the accessory's value for a statsAvatarAccessory_Bonus_e (negative for a
// penalty), 0 past the last. Immortality and healthcare are plain values.
int32_t statsAvatarAccessoryGetBonus(const statsAvatarAccessory_s* stats, uint32_t bonus) {
  if (bonus >= kBonusCount) {
    return 0;
  }
  const statsAccessory_BonusEffect_s& bonuses = stats->bonuses;
  switch (bonus) {
    case 0:
      return SignedBonus(bonuses.fightValue);
    case 1:
      return SignedBonus(bonuses.baseValue);
    case 2:
      return SignedBonus(bonuses.trainingLevel);
    case 3:
      return SignedBonus(bonuses.happyMeter);
    case 4:
      return SignedBonus(bonuses.aggressionValue);
    case 5:
      return SignedBonus(bonuses.lifespan);
    case 6:
      return bonuses.immortality.value;
    case 7:
      return SignedBonus(bonuses.mateRequirement);
    default:
      return bonuses.healthcare.value;
  }
}
DETIP_NATIVE(sub_8254B690, statsAvatarAccessoryGetBonus);

}  // namespace detip::native::stats
