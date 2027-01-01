// garden_budget_ida, native: the garden budget's space checks. SpaceCheck1 decides whether a tag of a class fits the
// garden and records the refusal the tag won't fit messages read (or the tag let through); CheckSpace says whether the
// garden is nearly full; SpaceCheck2 whether a class has run out of room; gardenBudgetGetCanBuyFromShop whether the
// shop may sell a tag. Retail 0x824DC380, 0x824DD4B0, 0x824DD508 and 0x824DD5D8, never decompiled in stage 1
// game/garden/garden_budget.cpp, so converted straight from the IDB. The first three are the game's way into the
// budget's rules (game/budget, docs/native_budget.md), which hold their converted code and run it under the garden's
// budget type.

#include "game/garden/garden_budget_ida.h"

#include <cstdint>

#include "core/native.h"
#include "game/budget/budget.h"
#include "game/garden/garden.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_shop.h"

namespace detip::native::garden {

namespace {

// The shop's classes: the hired help, whose contract's tag is checked as class 9, and the paving and the like, whose
// tag less 951 is checked as class 18; tag 1479 of the second is checked as tag 2221 of class 41.
constexpr int32_t kClassHelper = 2;
constexpr int32_t kClassContract = 9;
constexpr int32_t kClassShopItem = 19;
constexpr int32_t kClassShopItemTag = 18;
constexpr int32_t kShopItemTagOffset = 951;
constexpr int32_t kShopItemSpecial = 1479;
constexpr int32_t kShopItemSpecialClass = 41;
constexpr int32_t kTagMainStore = 2221;

}  // namespace

// SpaceCheck1(tag, type): 1 when the tag of the class fits the garden (budget::CheckTag, game/budget/budget_rules.cpp
// has the rules), else 0 with the refusal recorded for the tag won't fit messages.
int32_t SpaceCheck1(int32_t tag, int32_t type) {
  return budget::CheckTag(tag, type, budget::CheckFrom::kSpaceCheck);
}
DETIP_NATIVE(sub_824DC380, SpaceCheck1);

// CheckSpace(): nonzero when the garden is nearly full, the occupancy brought up to date first when it is dirty.
int32_t CheckSpace() {
  return budget::NearlyFull() ? 1 : 0;
}
DETIP_NATIVE(sub_824DD4B0, CheckSpace);

// SpaceCheck2(kind): nonzero when the garden is nearly full or the class's count has reached its share of the class's
// limit.
int32_t SpaceCheck2(uint32_t kind) {
  return budget::ClassNearlyFull(kind) ? 1 : 0;
}
DETIP_NATIVE(sub_824DD508, SpaceCheck2);

// gardenBudgetGetCanBuyFromShop(tag): whether the shop may sell the tag: through gardenBudgetGetIsTagAvailable for its
// class, and for a hired help (class 2) also its contract's tag as class 9, for a class 19 item also its tag less 951
// as class 18 (tag 1479 instead as tag 2221 of class 41). The retail binary inlines the two class space checks; they
// are SpaceCheck1 with those classes, whose own class tests (29, 4, 36) never apply to 9 or 18.
int32_t gardenBudgetGetCanBuyFromShop(int32_t tag) {
  const int32_t type = support::supportPinataTagClassify(tag);
  if (type == kClassHelper) {
    if (gardenBudgetGetIsTagAvailable(tag, kClassHelper) == 0) {
      return 0;
    }
    return SpaceCheck1(support::supportPinataContractGetContractForHelper(tag), kClassContract);
  }
  if (type != kClassShopItem) {
    return gardenBudgetGetIsTagAvailable(tag, type);
  }
  if (gardenBudgetGetIsTagAvailable(tag, kClassShopItem) == 0) {
    return 0;
  }
  if (tag == kShopItemSpecial) {
    return gardenBudgetGetIsTagAvailable(kTagMainStore, kShopItemSpecialClass);
  }
  return SpaceCheck1(tag - kShopItemTagOffset, kClassShopItemTag);
}
DETIP_NATIVE(sub_824DD5D8, gardenBudgetGetCanBuyFromShop);

}  // namespace detip::native::garden
