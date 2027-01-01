// support_pinata_tag_group_autogroup, native: the tag group items whose tags are worked out rather than listed: what
// an animal eats (its eat requirement's targets) and the plants an animal's food grows on. For the plants, each tree's
// and plant's bif spec is read with a handler table that only collects the tags of its produce items, and every
// collected tag the animal eats makes the plant part of the group.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/bif/bif_types.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/requirements/requirements.h"
#include "game/stats/stats_support.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_pending.h"
#include "game/support/support_pinata_msg_support.h"
#include "game/tags/tags.h"

namespace detip::native::support {

using namespace pinata_msg;

namespace {

// The handler table that only collects produce tags (0x820D34E8): supportPinataTagClassify_meAddClassData for the fruit
// point templates (whose typeDb is the produce's tag), nothing for the others.
constexpr bif::bifSpecItemHandlerFunc kCollectProduceHandlers[bif::dbBifSpecItem_MAX] = {
    nullptr, nullptr, nullptr, nullptr, nullptr, supportPinataTagClassify_meAddClassData, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
};
static_assert(kCollectProduceHandlers[bif::dbBifSpecItem_FruitPointTemplate] == supportPinataTagClassify_meAddClassData);

// The trees (class 6, the base game's tags 1012 to 1041) and the plants (class 5, tags 1060 to 1105), each with its bif
// spec aid (statsAvatarBifTree_s +1072 and statsAvatarBifPlant_s +936). The original walks the two base runs; natively
// each class's tags (tags::ClassTags), the same tags in the same order for the base game.
constexpr int32_t kClassTree = 6;
constexpr int32_t kClassPlant = 5;

// The spec aid of a tree's or a plant's stats.
const uint8_t* TreeSpecAid(const stats::statsCommon_s* stats) {
  return stats::StatsAs<stats::statsAvatarBifTree_s>(stats)->specAid;
}

const uint8_t* PlantSpecAid(const stats::statsCommon_s* stats) {
  return stats::StatsAs<stats::statsAvatarBifPlant_s>(stats)->specAid;
}

// The plants of a class whose stats have a spec, offered to meAddToAutoGroupEatProduce. The spec aid is copied to a
// local first, as the original copies it to its frame.
void AddProduceOfClass(ds::dsList2_s* tags, int32_t tagClass, const uint8_t* (*specAid)(const stats::statsCommon_s*), const requirements::reqAnimal_Structure_s* eats, const supportPinataTagGroupItem_s* item, uint8_t* aid) {
  for (const int32_t tag : ::detip::native::tags::ClassTags(tagClass)) {
    stats::statsManagerUnit_s* const unit = StatsOpen(tag);
    if (unit == nullptr) {
      continue;
    }
    const stats::statsCommon_s* const stats = unit->common;
    if (stats != nullptr) {
      CopyAid(aid, specAid(stats));
      meAddToAutoGroupEatProduce(tags, tag, eats, item->mask, aid);
    }
    StatsClose(unit);
  }
}

}  // namespace

// meAddToAutoGroupEatProduce(tags, tag, eats, flags, specAid): the plant `tag` added to the list when the animal eats
// (eats: its eat requirement) any produce its bif spec grows. The spec's items are counted, then each is handed to the
// handler table in use (the collecting one) by its kind; the collected tags are tested, each one eaten adding the plant
// (the list grown inline), and the collection emptied.
void meAddToAutoGroupEatProduce(ds::dsList2_s* tags, int32_t tag, const requirements::reqAnimal_Structure_s* eats, uint32_t flags, const uint8_t* specAid) {
  if (AidWord(specAid) == 0) {
    return;
  }
  const auto* const spec = static_cast<const bif::dbBifSpecItem_s*>(asset::assetManOpen_821D1CD0(specAid));
  uint32_t count = 0;
  for (const bif::dbBifSpecItem_s* item = spec; item != nullptr && item->common.itemEnum != bif::dbBifSpecItem_Null; item = bif::dbBifSpecItemNext(item)) {
    ++count;
  }
  const bif::dbBifSpecItem_s* item = spec;
  for (uint32_t left = count; left != 0; --left) {
    const bif::bifSpecItemHandlerFunc handler = bif::bifSpecGetItemHandlerTable()[item->common.itemEnum];
    if (handler != nullptr) {
      handler(nullptr, item, nullptr);
    }
    item = bif::dbBifSpecItemNext(item);
  }
  ds::dsList2_s* const collected = supportPinataTagClassifyGetClassDataTags();
  const uint8_t* const end = collected->top;
  const uint32_t step = collected->blockSize;
  for (const uint8_t* entry = collected->base; entry < end; entry += step) {
    int32_t produce = 0;
    std::memcpy(&produce, entry, sizeof(produce));
    if (requirements::requirementGetIsItemATargetOf(eats, produce, 0u) == 0) {
      continue;
    }
    if (tags->top == tags->max) {
      uint8_t* const base = tags->base;
      const uint32_t used = static_cast<uint32_t>(tags->top.get() - base);
      const uint32_t size = static_cast<uint32_t>(tags->allocSize) * static_cast<uint32_t>(tags->blockSize) + used;
      auto* const memory = static_cast<uint8_t*>(base != nullptr ? gl::glMemRealloc(base, size) : gl::glMemAlloc(size));
      tags->base = memory;
      tags->top = memory + used;
      tags->max = memory + size;
    }
    auto* const block = reinterpret_cast<supportPinataTagGroupEntry_s*>(tags->top.get());
    tags->listSize = static_cast<uint16_t>(tags->listSize + 1);
    tags->top += tags->blockSize;
    block->kind = kTagGroupEntryTag;
    block->value = tag;
    block->flags = flags;
  }
  collected->top = collected->base;
  collected->listSize = 0;
  asset::assetManCloseData(spec);
}
DETIP_NATIVE(sub_825A0B48, meAddToAutoGroupEatProduce);

// meEatTagProduce(tags, item): the trees and plants whose produce the item's animal eats, with the item's mask. The
// bif spec handler table is the collecting one while the specs are read, then the normal one again.
void meEatTagProduce(ds::dsList2_s* tags, const supportPinataTagGroupItem_s* item) {
  uint8_t treeAid[kAidSize];
  uint8_t plantAid[kAidSize];
  bif::bifSpecGetItemHandlerTable() = kCollectProduceHandlers;
  requirements::requirementsManagerUnit_s* const unit = requirements::requirementsManagerOpen(item->tagDb);
  const requirements::reqAnimal_Structure_s* const eats = unit != nullptr ? unit->requirements[kReqEat].get() : nullptr;
  AddProduceOfClass(tags, kClassTree, TreeSpecAid, eats, item, treeAid);
  AddProduceOfClass(tags, kClassPlant, PlantSpecAid, eats, item, plantAid);
  bif::bifSpecGetItemHandlerTable() = bif::bifSpecGetNormalItemHandlers();
  if (unit != nullptr) {
    RequirementsClose(unit);
  }
}
DETIP_NATIVE(sub_825A0CF0, meEatTagProduce);

// mePopulateTagEat(tags, item): every tag the item's animal eats, with the item's mask.
void mePopulateTagEat(ds::dsList2_s* tags, const supportPinataTagGroupItem_s* item) {
  requirements::requirementsManagerUnit_s* const unit = requirements::requirementsManagerOpen(item->tagDb);
  if (unit == nullptr) {
    return;
  }
  const requirements::reqAnimal_Structure_s* const eats = unit->requirements[kReqEat];
  for (int32_t tag = ::detip::native::tags::kNullTag; tag < ::detip::native::tags::End(); ++tag) {
    if (tag == ::detip::native::tags::kSentinel || requirements::requirementGetIsItemATargetOf(eats, tag, 0u) == 0) {
      continue;
    }
    auto* const entry = static_cast<supportPinataTagGroupEntry_s*>(ds::dsList2Insert(tags));
    entry->kind = kTagGroupEntryTag;
    entry->value = tag;
    entry->flags = item->mask;
  }
  RequirementsClose(unit);
}
DETIP_NATIVE(sub_825A0EA8, mePopulateTagEat);

}  // namespace detip::native::support
