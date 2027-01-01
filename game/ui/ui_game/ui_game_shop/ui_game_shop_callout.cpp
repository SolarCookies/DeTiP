// ui_game_shop_callout, native: what a shop callout (the doctor or another keeper called out to an animal) costs
// (stage 1 game/ui/ui_game/ui_game_shop/ui_game_shop_callout.cpp).

#include <algorithm>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/scene/scene_region.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_game/ui_game_shop.h"
#include "ml/ml_fpu.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kClassAnimal = 0;  // the only class a callout costs anything for
constexpr uint32_t kClassHelper = 2;  // a helper (a resident), halved as an animal is

// Message 599: the avatar's level, answered at +4.
constexpr uint32_t kMsgGetLevel = 599;
struct MsgGetLevel {
  obj::objMsg_s head;
  int32_t level;
};

// With one of tag 694 in the garden (scene 1), callouts cost half. The count's search filter is the original frame's
// {0, 4, 0}: one standing in the garden. (Kept as the guest's big endian bytes until 2026-12-19, a little endian build
// read the location 0x4000000, which no region is.)
constexpr int32_t kSceneGarden = 1;
constexpr int32_t kTagHalfPrice = 694;
constexpr scene::scenePinataSearchFlags_s kHalfPriceFilter = {0, scene::kSearchLocationGarden, 0};

constexpr double kPercent = 0.01;  // 0x821618C8 (0x3F847AE147AE147B)

}  // namespace

// uiGameShopCalloutGetCost(avatar): the cost of a callout to an animal: its value times the percentage of its level
// (halved for an animal or helper whose body's want resident flag is clear, and again with tag 694 in the
// garden), at least 1. Avatars other than animals cost 0.
uint32_t uiGameShopCalloutGetCost(avatar::avatarInst_s* avatar) {
  if (static_cast<int32_t>(avatar->_pinata.tagClass) != static_cast<int32_t>(kClassAnimal)) {
    return 0;
  }
  MsgGetLevel msg{};
  obj::objMsgInit(&msg.head, kMsgGetLevel);
  obj::objInstSendMsg(&avatar->objectInstance, &msg.head);
  int32_t level = msg.level;
  level = std::min(kShopMaxLevel, level);
  const uint32_t percentage = static_cast<uint32_t>(uiGameShopCalloutGetParams()->percentByLevel[level]);
  uint32_t cost = static_cast<uint32_t>(support::supportPinataMsg_Send_CalculateValue(avatar, 0u, 1u)) * percentage;
  const uint32_t kind = avatar->_pinata.tagClass;
  if (kind == kClassAnimal || kind == kClassHelper) {
    actor::actorBodyInst_s* const body = actor::ActorOf(avatar)->body;
    if (body != nullptr && pinataactor::PinataBodyOf(body)->flags[pinataactor::kBodyFlagWantResident] == 0) {
      cost >>= 1;
    }
  }
  int32_t price = static_cast<int32_t>(ml::fpu::ConvertToInt64TowardZero(static_cast<double>(cost) * kPercent));
  if (scene::scenePinataCountGetNumWithTag(kSceneGarden, kTagHalfPrice, &kHalfPriceFilter, 0u, 0u, 1u) != 0) {
    const float whole = static_cast<float>(static_cast<uint32_t>(price));
    price = static_cast<int32_t>(ml::fpu::ConvertToInt64TowardZero(whole * 0.5f));
  }
  return price < 1 ? 1u : static_cast<uint32_t>(price);
}
DETIP_NATIVE(sub_825B0C40, uiGameShopCalloutGetCost);

}  // namespace detip::native::ui
