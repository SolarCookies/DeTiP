// ui_game_shop_tinker, native: the tinker's shop service (stage 1 game/ui/ui_game/ui_game_shop/ui_game_shop_tinker.cpp,
// docs/re/tinker.md): what an avatar becomes when tinkered and the price of it.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit/entity_avatar_pinata_fruit_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_game/ui_game_shop.h"
#include "game/ui/ui_game/ui_game_shop_pending.h"

namespace detip::native::ui {

namespace {

constexpr int32_t kNoTag = 1;

// The tag classes the tinker works on, and the state each must be in: a plant past stage 2, a fruit or vegetable
// ripe (4), a flower head or produce always.
constexpr uint32_t kClassBifPlant = 5;
constexpr uint32_t kClassFlowerHead = 16;
constexpr uint32_t kClassFruit = 17;
constexpr uint32_t kClassProduce = 25;
constexpr uint32_t kClassVegetable = 36;
constexpr int32_t kPlantGrown = 2;
constexpr int32_t kStateReady = 4;

constexpr uint32_t kPercentDivisor = 100;

// The linked tag of the avatar's tag by its own stats (no juice or stats unit gives none).
int32_t LinkedTagOfAvatar(const avatar::avatarInst_s* avatar) {
  const stats::statsCommon_s* stats = nullptr;
  const pinatajuice::pinatajuiceInst_s* const juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(avatar->_teamData.get());
  if (juice != nullptr) {
    const stats::statsManagerUnit_s* const unit = juice->statsUnit;
    if (unit != nullptr) {
      stats = unit->common;
    }
  }
  return support::supportPinataTag_meGetLinkedTag(avatar->_pinata.tag, stats);
}

}  // namespace

// uiGameShopTinkerGetCost(service, avatar): the tinker's price for an avatar: the service's percentage (bronze, silver
// or gold) of the value of the tag it becomes, at least 1; 0 when it becomes nothing. The stats close is inlined (the
// unit's use count down by one).
//
// Retail quirk: a tag without stats reads its value from guest address 632 and lowers the word at guest address 8;
// natively its value is 0 then (a price of 1).
uint32_t uiGameShopTinkerGetCost(int32_t service, avatar::avatarInst_s* avatar) {
  const int32_t tag = support::supportPinataTag_meGetLinkedTagOfTag(avatar->_pinata.tag);
  if (tag == kNoTag) {
    return 0;
  }
  const uint32_t percentage = static_cast<uint32_t>(uiGameShopTinkerGetParams()->tickets[static_cast<uint32_t>(service)].percentage);
  stats::statsManagerUnit_s* const unit = stats::meLoadStats(tag);
  // The tag's value: its stats' price.
  const stats::statsCommon_s* const stats = unit != nullptr ? unit->common.get() : nullptr;
  const uint32_t value = stats != nullptr ? static_cast<uint32_t>(stats->pricing.price) : 0u;
  const int32_t cost = static_cast<int32_t>((value * percentage) / kPercentDivisor);
  if (unit != nullptr) {
    --unit->refCount;
  }
  return cost < 1 ? 1u : static_cast<uint32_t>(cost);
}
DETIP_NATIVE(sub_825B0FA8, uiGameShopTinkerGetCost);

// uiGameShopTinkerGetTinkeredTag(avatar) (name proposed): the tag the tinker turns an avatar into: the linked tag of
// its tag for the classes he works on, in the state each needs; 1 (no tag) otherwise.
int32_t uiGameShopTinkerGetTinkeredTag(avatar::avatarInst_s* avatar) {
  switch (avatar->_pinata.tagClass) {
    case kClassBifPlant:
      if (entity::entityAvatarPinataBifPlantGetMaturity(avatar) > kPlantGrown) {
        return LinkedTagOfAvatar(avatar);
      }
      return kNoTag;
    case kClassFlowerHead:
    case kClassProduce:
      return LinkedTagOfAvatar(avatar);
    case kClassFruit:
      return entity::FruitOf(avatar)->maturity == kStateReady ? LinkedTagOfAvatar(avatar) : kNoTag;
    case kClassVegetable:
      return entity::VegetableOf(avatar)->maturity == kStateReady ? LinkedTagOfAvatar(avatar) : kNoTag;
    default:
      return kNoTag;
  }
}
DETIP_NATIVE(sub_825B1050, uiGameShopTinkerGetTinkeredTag);

}  // namespace detip::native::ui
