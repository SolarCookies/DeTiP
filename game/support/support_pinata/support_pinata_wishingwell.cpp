// support_pinata_wishingwell, native: the wishing well's bonus: the items it gives back for what the player threw in,
// chosen from the row of its params whose value range holds the amount.
//
// The well's params (supportPinataWishingWellParams_s) are a raw asset record the native loader fills from the
// installed json; the well's own fields are reached through the accessors of support_pinata_sweet_pending.h.

#include <cassert>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/obj/obj_types.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_crate_pending.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_sweet.h"
#include "game/support/support_pinata_sweet_support.h"

namespace detip::native::support {

using namespace pinata_sweet;

namespace {

using Item = supportPinataWishingWellItem_s;

// The player is asked whether the top row is still locked (message 646, query 9202).
constexpr uint32_t kMsgPlayerQuery = 646;
constexpr uint32_t kQueryTopRowLocked = 9202;

// The unlock checks: the player is asked (653, kind 21), then the ui system (664); a nonzero answer keeps the tag.
constexpr uint32_t kMsgPlayerUnlocked = 653;
constexpr uint32_t kUnlockKind = 21;
constexpr uint32_t kMsgUiUnlocked = 664;

// The bonus: the spread of its money and of its items, the sound it comes out with, and the garden upgrade (719),
// which marks the player stats 9202 and 9203, always comes alone and needs no unlock, as the tags 350 to 354 do not.
constexpr float kMoneySpread = 0.01f;  // 0x820E62A4
constexpr float kItemSpread = 10.0f;   // 0x8210A9F4
constexpr float kRollScale = 100.0f;   // 0x8215C72C
constexpr uint32_t kSfxChannelBonus = 2;
constexpr int32_t kTagGardenUpgrade = 719;
constexpr uint32_t kStatGardenUpgradeA = 9202;
constexpr uint32_t kStatGardenUpgradeB = 9203;
constexpr int32_t kFreeTagFirst = 350;
constexpr int32_t kFreeTagLast = 354;

// A message the ui system answers about a tag (664): the tag and the answer.
struct UiUnlockedMsg_s {
  obj::objMsg_s head;
  int32_t tag;
  uint32_t answer;
};

// A message made as objMsgInit makes it: cleared to the guest's size for the id, which the struct must hold.
template <typename T>
T MakeMsg(uint32_t id) {
  T msg{};
  assert(obj::objMsgGetSize(id) <= sizeof(T));
  obj::objMsgInit(&msg.head, id);
  return msg;
}

// The player the well asks: the tutorial's player in the tutorial or the just for fun mode, else (or when there is
// none) the local player.
player::playerInst_s* WellPlayer() {
  player::playerInst_s* player = nullptr;
  if (player::playerInstGetTutorialFlag() != 0 || player::playerInstGetJustForFunFlag() != 0) {
    player = player::playerInstGetTutorialPlayer();
  }
  if (player == nullptr) {
    player = player::playerInstGetLocalPlayer();
  }
  return player;
}

// Whether the player has unlocked the tag, as the well asks: the well's player (653), else the ui system (664).
bool IsUnlocked(int32_t tag) {
  if (player::playerInst_s* const player = WellPlayer(); player != nullptr) {
    auto msg = MakeMsg<supportPinataMsgAutoStat_s>(kMsgPlayerUnlocked);
    msg.key = tag;
    msg.stat = kUnlockKind;
    msg.value = 0;
    player::playerInstSendMessage(player, &msg);
    if (msg.value != 0) {
      return true;
    }
  }
  auto msg = MakeMsg<UiUnlockedMsg_s>(kMsgUiUnlocked);
  msg.tag = tag;
  msg.answer = 0;
  ui::uiSystemMessageHandler(&msg);
  return msg.answer != 0;
}

// The tag of a block of a tag group's list (supportPinataTagGroupEntry_s.value).
int32_t BlockTag(const uint8_t* block) {
  return reinterpret_cast<const supportPinataTagGroupEntry_s*>(block)->value;
}

// The block at index removed from the list, the blocks after it moved down (dsList2RemoveBlock, inlined).
void RemoveBlock(ds::dsList2_s* list, uint32_t index) {
  const uint32_t size = list->blockSize;
  uint8_t* const block = list->base + size * index;
  uint8_t* const last = list->top - size;
  if (block < last) {
    std::memmove(block, block + size, static_cast<size_t>(last - block));
  }
  list->listSize = static_cast<uint16_t>(list->listSize - 1u);
  list->top -= list->blockSize;
}

// A block added at the top of the list, which grows by its growth count when full (dsList2Insert, inlined). Returns
// the block.
uint8_t* AppendBlock(ds::dsList2_s* list) {
  if (list->top == list->max) {
    uint8_t* const old = list->base;
    const uint32_t used = static_cast<uint32_t>(list->top - old);
    const uint32_t bytes = static_cast<uint32_t>(list->allocSize) * static_cast<uint32_t>(list->blockSize) + used;
    uint8_t* const blocks = static_cast<uint8_t*>(old != nullptr ? gl::glMemRealloc(old, bytes) : gl::glMemAlloc(bytes));
    list->base = blocks;
    list->top = blocks + used;
    list->max = blocks + bytes;
  }
  uint8_t* const block = list->top;
  list->listSize = static_cast<uint16_t>(list->listSize + 1u);
  list->top = block + list->blockSize;
  return block;
}

}  // namespace

// supportPinataWishingWellChooseBonusItems(well, amount): the well's last bonus let go and new items chosen from the
// row holding the amount (the first row when none does). The top row drops to the one below when the player's query
// says it is still locked, and always in the just for fun mode.
void supportPinataWishingWellChooseBonusItems(avatar::avatarInst_s* well, int32_t amount) {
  ds::dsList2_s* const items = entity::entityAvatarPinataWishingWellGetItems(well);
  for (uint8_t* item = items->base; item < items->top; item += sizeof(Item)) {
    asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&reinterpret_cast<Item*>(item)->unit);
  }
  items->listSize = 0;
  items->top = items->base;
  const supportPinataWishingWellParams_s* const params = entity::entityAvatarPinataWishingWellGetParams(well);
  *entity::entityAvatarPinataWishingWellGetMoney(well) = 0;
  const supportPinataWishingWellRow_s* row = nullptr;
  for (const supportPinataWishingWellRow_s& candidate : params->rows) {
    if (!(amount < candidate.lowest) && !(amount > candidate.highest)) {
      row = &candidate;
      break;
    }
  }
  if (row == nullptr) {
    row = &params->rows[0];
  }
  if (row == &params->rows[kWishingWellRows - 1]) {
    int32_t justForFun = player::playerInstGetJustForFunFlag();
    bool lower = false;
    if (player::playerInst_s* const player = WellPlayer(); player != nullptr) {
      auto msg = MakeMsg<supportPinataMsgStat_s>(kMsgPlayerQuery);
      msg.value = 0;
      msg.stat = kQueryTopRowLocked;
      player::playerInstSendMessage(player, &msg);
      lower = msg.value != 0;
      if (!lower) {
        justForFun = player::playerInstGetJustForFunFlag();
      }
    }
    if (lower || justForFun != 0) {
      --row;
    }
  }
  meChooseItemsForRow(well, entity::entityAvatarPinataWishingWellGetParams(well), row);
}
DETIP_NATIVE(sub_825A6220, supportPinataWishingWellChooseBonusItems);

// supportPinataWishingWellOutputBonusItems(well): the bonus thrown out of the well's top (its position raised by its
// cylinder's height times its scale): its money as booty and each chosen item as booty (the garden upgrade also marks
// the player stats 9202 and 9203), with the bonus sound when anything came out.
void supportPinataWishingWellOutputBonusItems(avatar::avatarInst_s* well) {
  ml::mlVec pos;
  avatar::avatarPosGet(well, &pos);
  const avatar::avatarExtentCylinder_s& cylinder = well->_extent.animatedCylinder;
  const float lift = cylinder.above - cylinder.below;
  pos.y += lift * well->scale.y;
  uint32_t created = 0;
  if (const uint32_t money = *entity::entityAvatarPinataWishingWellGetMoney(well); money != 0) {
    created = supportPinataBootyCreateMoneyAtPos(well->scene, &pos, money, kMoneySpread);
  }
  const ds::dsList2_s* const items = entity::entityAvatarPinataWishingWellGetItems(well);
  for (uint8_t* item = items->base; item < items->top; item += sizeof(Item)) {
    const int32_t tag = reinterpret_cast<const Item*>(item)->tag;
    created |= meCreateBootyAtPos(well->scene, &pos, kItemSpread, &tag, 1u, 0u, 0u);
    if (tag == kTagGardenUpgrade) {
      // The callers' second argument (1) is not read: SetClearPlayerStatForPlayer takes the stat alone.
      supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatGardenUpgradeA);
      supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatGardenUpgradeB);
    }
  }
  if (created != 0) {
    avatar::avatarSfxRequestExecDefault(well, kSfxChannelBonus, entity::entityAvatarPinataWishingWellGetParams(well)->bonusCue.c_str(), 0u, 0u, 0u, 1.0f);
  }
}
DETIP_NATIVE(sub_825A6360, supportPinataWishingWellOutputBonusItems);

// meChooseItemsForRow(well, params, row): the well's bonus chosen from the row. One of the params' eight item tables is
// rolled for by the row's weights (out of 100; the first when the roll passes them all) and gives the well its money.
// When the table has items, between the params' least and most of them are picked at random from its tag group (one,
// when the group holds the garden upgrade): first every tag the player has not unlocked is dropped (350 to 354 are
// always kept), then each pick goes on the well's chosen items with its bundles loaded.
void meChooseItemsForRow(avatar::avatarInst_s* well, const supportPinataWishingWellParams_s* params, const supportPinataWishingWellRow_s* row) {
  const uint32_t roll = static_cast<uint32_t>(static_cast<int32_t>(RandomUnit() * kRollScale + 1.0f));
  const supportPinataWishingWellTable_s* table = &params->tables[0];
  uint32_t weight = 0;
  for (uint32_t i = 0; i < kWishingWellTables; ++i) {
    weight += row->weights[i];
    if (!(roll > weight)) {
      table = &params->tables[i];
      break;
    }
  }
  *entity::entityAvatarPinataWishingWellGetMoney(well) = table->money;
  const char* const pattern = table->pattern.c_str();
  if (!(pattern[0] == 'a' && pattern[1] == 'i' && pattern[2] == 'd' && pattern[3] == '_')) {
    return;
  }
  const int32_t least = static_cast<int32_t>(params->leastItems);
  const int32_t range = static_cast<int32_t>(params->mostItems) + 1 - least;
  const float leastFloat = static_cast<float>(least);
  const float unit = RandomUnit();
  const float rangeFloat = static_cast<float>(range);
  uint32_t count = static_cast<uint32_t>(static_cast<int32_t>(leastFloat + rangeFloat * unit));
  if (count == 0) {
    return;
  }
  uint8_t aid[obj::kAidSize];
  asset::statsCommonGetStatsAidFromTag(pattern, aid);
  supportPinataTagGroup_Unit_s* const group = supportPinataTagGroupOpenAssetEx(aid, 1u);
  const ds::dsList2_s* const tags = &group->tagGroup;
  const int32_t blockSize = tags->blockSize;
  const int32_t allocSize = tags->listSize;  // the original sizes the copy by the group's count
  ds::dsList2_s* const list = static_cast<ds::dsList2_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(ds::dsList2_s))));
  if (blockSize > 0) {
    ds::dsList2ConstructX(list, blockSize, allocSize, 0);
  }
  list->allocSize = tags->allocSize;
  ds::dsList2Copy(tags, list, 1);
  --group->referenceCount;
  // Tags not unlocked yet are dropped; the garden upgrade makes it one item.
  for (uint32_t index = 0; index < list->listSize;) {
    const int32_t tag = BlockTag(list->base + static_cast<uint32_t>(list->blockSize) * index);
    bool keep = tag >= kFreeTagFirst && tag <= kFreeTagLast;
    if (tag == kTagGardenUpgrade) {
      count = 1;
      keep = true;
    }
    if (!keep) {
      keep = IsUnlocked(tag);
    }
    if (keep) {
      ++index;
    } else {
      RemoveBlock(list, index);
    }
  }
  if (list->top != list->base && count != 0) {
    ds::dsList2_s* const items = entity::entityAvatarPinataWishingWellGetItems(well);
    for (; count != 0; --count) {
      const float availableFloat = static_cast<float>(static_cast<int32_t>(list->listSize));
      const float pickUnit = RandomUnit();
      const int32_t pick = static_cast<int32_t>(pickUnit * availableFloat);
      const int32_t tag = BlockTag(list->base + pick * static_cast<int32_t>(list->blockSize));
      Item* const item = reinterpret_cast<Item*>(AppendBlock(items));
      item->tag = tag;
      // The load unit cleared and set up (assetDbPackageManagerInitLoadUnit, inlined).
      asset::assetDbPackageManagerInitLoadUnit(&item->unit);
      char tagAid[kWishingWellPatternSize];
      uint8_t itemAid[obj::kAidSize];
      stats::statsCommonGetStatsAidFromTag(tag, tagAid);
      asset::statsCommonGetStatsAidFromTag(tagAid, itemAid);
      asset::assetDbPackageManagerLoadBundlesX(itemAid, &item->unit, 0u, 1);
    }
  }
  // dsList2Destruct, inlined, then the list itself freed.
  if (list->base != nullptr && !ds::IsUnownedBase(list->base) && ds::meKeepSpareList(list) == 0) {
    gl::glMemFree(list->base);
  }
  list->base = nullptr;
  list->top = nullptr;
  list->max = nullptr;
  list->listSize = 0;
  list->blockSize = 0;
  list->allocSize = 0;
  gl::glMemFree(list);
}
DETIP_NATIVE(sub_825A6478, meChooseItemsForRow);

}  // namespace detip::native::support
