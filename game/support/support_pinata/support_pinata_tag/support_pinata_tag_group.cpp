// support_pinata_tag_group, native: the tag groups, assets that list tags (the bait, the reactions, the things an
// animal eats or lives in), read once into a group kept in a tree by asset id. A group holds two sorted lists: the tags
// it names and the tag classes it names, each entry with the flags of the parts of the asset that named it.
//
// The groups' workspace (0x83DC2370) is a native static. The guest's tree keeps each group's address as its node's
// data; a host pointer does not fit in the 31 bits the tree keeps, so natively the data is the group's index in a
// table of the groups made (native only), emptied when the groups are released.
//
// A tag group asset is a run of items, each a type and its data, ended by a TagNull item. Stage 1 stepped through the
// asset's data by each type's size; natively the asset is the loader's record (supportPinataTagGroupAsset_s,
// support_pinata_taggroup_types.h), its items before the TagNull one, each read by its member's name.

#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/ds/ds_binarytree.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_memorycontainer.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/requirements/requirements.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_pending.h"
#include "game/support/support_pinata_msg_support.h"
#include "game/tags/tags.h"
#include "lib/crt/crt.h"
#include "ml/ml_fpu.h"

namespace detip::native::support {

using namespace pinata_msg;

namespace {

using TypeId = supportPinataTagGroupTypeId_e;

// The functions that add the tags an item names (the guest's table at 0x82BA18A4).
using PopulateFunc = void (*)(ds::dsList2_s* tags, const supportPinataTagGroupItem_s* item);
constexpr PopulateFunc kPopulateFunctions[] = {mePopulateEatTag, mePopulateTagEat, meEatTagProduce, meAllUsableClass, mePopulateUseHome};

constexpr int32_t kClassAnimal = 0;

// How the groups that stand for one tag are named ("aid_taggroup_pinata_basic_animal_worm", "..._basic_avatar_fruit_apple").
constexpr std::string_view kOwnGroupPrefix = "basic_";
constexpr uint32_t kAidTextSize = 128;

// The groups' memory: 200 groups to a unit (11200 bytes on the guest), and the tree's first nodes.
constexpr uint32_t kGroupsPerUnit = 200;
constexpr uint32_t kGroupsTreeNodeCount = 256;
constexpr uint32_t kEntryAllocSize = 16;

// The groups' workspace and the table of the groups made, by the index their tree node keeps.
supportPinataTagGroupWorkspace_s& Groups() {
  static supportPinataTagGroupWorkspace_s groups{};
  return groups;
}

std::vector<supportPinataTagGroup_Unit_s*>& GroupTable() {
  static std::vector<supportPinataTagGroup_Unit_s*> table;
  return table;
}

// One new entry on a list: its kind, value and flags.
void AddEntry(ds::dsList2_s* list, uint32_t kind, int32_t value, uint32_t flags) {
  auto* const entry = static_cast<supportPinataTagGroupEntry_s*>(ds::dsList2Insert(list));
  entry->kind = kind;
  entry->value = value;
  entry->flags = flags;
}

// The animals whose requirement of `index` has the item's tag as a target, each added as a tag with the item's mask.
// The eat search reads the item's tag afresh for every animal. The original walks tags 3 to 168; natively the mods'
// species come after them. Natively every animal's requirement assets are offered to the asset workers first, so they
// are built ahead of the walk (requirementsManagerOpenAhead).
void PopulateFromRequirements(ds::dsList2_s* tags, const supportPinataTagGroupItem_s* item, uint32_t index, uint32_t option, bool tagOnce) {
  const int32_t firstTag = item->tagDb;
  for (const int32_t tag : tags::ClassTags(kClassAnimal)) {
    requirements::requirementsManagerOpenAhead(tag);
  }
  for (const int32_t tag : tags::ClassTags(kClassAnimal)) {
    requirements::requirementsManagerUnit_s* const unit = requirements::requirementsManagerOpen(tag);
    if (unit == nullptr) {
      continue;
    }
    const int32_t target = tagOnce ? firstTag : item->tagDb;
    if (requirements::requirementGetIsItemATargetOf(unit->requirements[index], target, option) != 0) {
      AddEntry(tags, kTagGroupEntryTag, tag, item->mask);
    }
    RequirementsClose(unit);
  }
}

// The name of a group's asset past "aid_taggroup_pinata_", empty for one named otherwise.
std::string GroupName(const uint8_t* aid) {
  char name[kAidTextSize];
  if (asset::assetDbFindByHash(name, aid) == 0 || !std::string_view(name).starts_with(tags::kGroupPrefix)) {
    return {};
  }
  return std::string(std::string_view(name).substr(tags::kGroupPrefix.size()));
}

// The mod tags modelled on a tag a group's asset names, added after it with its flags, so what hunts, fears, befriends or
// eats the game's does the same with them, but for one whose mod keeps it out (tags::GroupChoice). The group that stands for
// one tag alone is left as it is: what asks for Whirlms by theirs means Whirlms.
void JoinModTags(const uint8_t* aid, const supportPinataTagGroupAsset_s& asset, ds::dsList2_s* tags, int32_t tag, uint32_t flags) {
  if (tags::End() == tags::kBaseEnd || tag >= tags::kBaseEnd) {
    return;
  }
  for (const int32_t modTag : tags::ClassModTags(supportPinataTagClassify(tag))) {
    if (tags::BehaviourTag(modTag) != tag) {
      continue;
    }
    const std::string name = GroupName(aid);
    if (asset.items.size() == 1 && name.starts_with(kOwnGroupPrefix)) {
      return;
    }
    if (tags::Info(modTag).groups.Joins(name, true)) {
      AddEntry(tags, kTagGroupEntryTag, modTag, flags);
    }
  }
}

// The mod tags whose mods put them in the group of an asset, whatever tags it names. A group made of others has theirs too.
void AddModChoices(const uint8_t* aid, ds::dsList2_s* tags, uint32_t flags) {
  for (int32_t modTag = tags::kFirstModTag; modTag < tags::End(); ++modTag) {
    if (const tags::GroupChoice& choice = tags::Info(modTag).groups; !choice.add.empty() && choice.Joins(GroupName(aid), false)) {
      AddEntry(tags, kTagGroupEntryTag, modTag, flags);
    }
  }
}

// Takes a tag off a list.
void RemoveTag(ds::dsList2_s* tags, int32_t tag) {
  for (uint32_t i = 0; i < tags->listSize;) {
    auto* const entry = reinterpret_cast<supportPinataTagGroupEntry_s*>(tags->base + tags->blockSize * i);
    if (entry->value == tag) {
      ds::dsList2RemoveBlockQuick(tags, entry);
    } else {
      ++i;
    }
  }
}

// Takes off a group the mod tags whose mods keep them out of it, where it found them by asking (every animal that eats this,
// every one there is) or in a group it is made of.
void RemoveModChoices(const uint8_t* aid, ds::dsList2_s* tags) {
  for (int32_t modTag = tags::kFirstModTag; modTag < tags::End(); ++modTag) {
    if (const tags::GroupChoice& choice = tags::Info(modTag).groups; !choice.remove.empty() && choice.Leaves(GroupName(aid))) {
      RemoveTag(tags, modTag);
    }
  }
}

// Duplicate entries of a list merged: the first entry of each value takes the flags of the later ones, which are
// removed (the last entry moved into their place).
void MergeDuplicates(ds::dsList2_s* list) {
  uint32_t count = list->listSize;
  uint32_t i = 0;
  if (count == 0) {
    return;
  }
  do {
    const uint32_t next = i + 1;
    auto* const first = reinterpret_cast<supportPinataTagGroupEntry_s*>(list->base + list->blockSize * i);
    for (uint32_t j = next; j < count; ++j) {
      auto* const other = reinterpret_cast<supportPinataTagGroupEntry_s*>(list->base + list->blockSize * j);
      if (first->value != other->value) {
        continue;
      }
      first->flags |= other->flags;
      ds::dsList2RemoveBlockQuick(list, other);
      --count;
      --j;
    }
    i = next;
  } while (i < count);
}

// A list sorted by its entries' values, when it has any.
void SortList(ds::dsList2_s* list) {
  uint8_t* const first = list->base;
  if (list->top.get() > first) {
    crt::qsort(first, list->listSize, list->blockSize, supportPinataTagGroup_meCompareByWeight);
  }
}

// The match result of an entry against a wanted value and the key's flags: 0 when the values are equal and the flags
// meet (or the key takes every flag), -1 when they are equal otherwise, 1 when the entry's value is greater, 2 when it
// is less.
int32_t MatchEntry(const supportPinataTagGroupEntry_s* entry, int32_t wanted, const supportPinataTagGroupKey_s* key) {
  if (entry->value == wanted) {
    if ((entry->flags & key->flags) != 0 || static_cast<int32_t>(key->flags) == -1) {
      return 0;
    }
    return -1;
  }
  return entry->value > wanted ? 1 : 2;
}

// The binary search of a sorted list, low to its last block.
bool SearchList(const ds::dsList2_s* list, ds::dsListSearchFunc match, supportPinataTagGroupKey_s* key) {
  uint8_t* const top = list->top;
  uint8_t* const first = list->base;
  return ds::dsList2BinarySearch(list, first, top - list->blockSize, match, key) != nullptr;
}

// The group a tree node's data names (its index in the groups made).
supportPinataTagGroup_Unit_s* GroupOfNode(const ds::dsBinaryTree64Node_s* node) {
  return GroupTable()[(node->colourAndData >> 1) & 0x7FFFFFFFu];
}

}  // namespace

// mePopulateEatTag(tags, item): every animal that eats the item's tag.
void mePopulateEatTag(ds::dsList2_s* tags, const supportPinataTagGroupItem_s* item) {
  PopulateFromRequirements(tags, item, kReqEat, 1u, false);
}
DETIP_NATIVE(sub_825A0F30, mePopulateEatTag);

// mePopulateUseHome(tags, item): every animal that lives in the item's tag.
void mePopulateUseHome(ds::dsList2_s* tags, const supportPinataTagGroupItem_s* item) {
  PopulateFromRequirements(tags, item, kReqHome, 0u, true);
}
DETIP_NATIVE(sub_825A0FB0, mePopulateUseHome);

// meAllUsableClass(tags, item): every usable tag of the item's class, with the item's mask, then the class's usable mod
// tags. The list grows inline.
void meAllUsableClass(ds::dsList2_s* tags, const supportPinataTagGroupItem_s* item) {
  const int32_t tagClass = item->classDb;
  const bool none = tagClass == kTagClassNone;
  const int32_t last = none ? kTagNull : supportPinataTagClassLastTag(tagClass);
  int32_t tag = none ? kTagNull : supportPinataTagClassFirstTag(tagClass);
  const uint32_t flags = item->mask;
  for (; tag < last; ++tag) {
    if (supportPinataTagIsUsable(tag) == 0) {
      continue;
    }
    if (tags->top == tags->max) {
      ds::meRealloc(tags, tags->allocSize);
    }
    auto* const entry = reinterpret_cast<supportPinataTagGroupEntry_s*>(tags->top.get());
    tags->listSize = static_cast<uint16_t>(tags->listSize + 1);
    tags->top += tags->blockSize;
    entry->kind = kTagGroupEntryTag;
    entry->value = tag;
    entry->flags = flags;
  }
  for (const int32_t modTag : tags::ClassModTags(tagClass)) {
    if (supportPinataTagIsUsable(modTag) != 0) {
      AddEntry(tags, kTagGroupEntryTag, modTag, flags);
    }
  }
}
DETIP_NATIVE(sub_825A1038, meAllUsableClass);

// meReadAsset(aid, group, tags, classes, flags): the items of a tag group asset added to the group's lists, each with
// the mask of the asset parts that included it. Included group assets are read in turn. The runtime items of a tag or a
// class alone (TagIdRuntime, TagClassRuntime) add nothing, as on the console; no asset holds one. A tag item brings the
// mod tags modelled on its tag along (JoinModTags), and an asset those its mods put in it (AddModChoices). Retail quirk not
// kept: a type past the console's item size table read its size from the frame beyond the table; the loader refuses one.
void meReadAsset(const uint8_t* aid, supportPinataTagGroup_Unit_s* group, ds::dsList2_s* tags, ds::dsList2_s* classes, uint32_t flags) {
  if (asset::assetDbExists(aid) == 0) {
    return;
  }
  const auto* const asset = static_cast<const supportPinataTagGroupAsset_s*>(asset::assetManOpen_821D1CD0(aid));
  // The original reads the asset without testing that it opened; natively one that did not adds nothing.
  if (asset == nullptr) {
    return;
  }
  for (const supportPinataTagGroupItem_s& item : asset->items) {
    switch (item.typeId) {
      case TypeId::supportPinataTagGroup_TagId:
        AddEntry(tags, kTagGroupEntryTag, item.tagDb, item.mask | flags);
        JoinModTags(aid, *asset, tags, item.tagDb, item.mask | flags);
        break;
      case TypeId::supportPinataTagGroup_TagClass:
        AddEntry(classes, kTagGroupEntryClass, item.classDb, item.mask | flags);
        break;
      case TypeId::supportPinataTagGroup_Asset:
        meReadAsset(item.taggroup, group, tags, classes, item.mask | flags);
        break;
      case TypeId::supportPinataTagGroup_RuntimeEatTag:
        kPopulateFunctions[0](tags, &item);
        break;
      case TypeId::supportPinataTagGroup_RuntimeTagEat:
        kPopulateFunctions[1](tags, &item);
        break;
      case TypeId::supportPinataTagGroup_RuntimeEatTagProduce:
        kPopulateFunctions[2](tags, &item);
        break;
      case TypeId::supportPinataTagGroup_RuntimeUseHome:
        kPopulateFunctions[4](tags, &item);
        break;
      case TypeId::supportPinataTagGroup_RuntimeAllUsableClass:
        kPopulateFunctions[3](tags, &item);
        break;
      case TypeId::supportPinataTagGroup_LinkIndex:
        group->linkIndex = static_cast<int32_t>(item.index);
        break;
      default:
        break;
    }
  }
  AddModChoices(aid, tags, flags);
  asset::assetManCloseData(asset);
}
DETIP_NATIVE(sub_825A1100, meReadAsset);

// meAddNodeToList(aid): a new group for an asset id, allocated from the groups' memory (set up on the first call) and
// added to the tree, with one use.
supportPinataTagGroup_Unit_s* meAddNodeToList(const uint8_t* aid) {
  supportPinataTagGroupWorkspace_s& groups = Groups();
  ds::dsMemoryContainer_s* const container = &groups.memory;
  if (groups.initialised == 0) {
    const uint32_t size = kGroupsPerUnit * static_cast<uint32_t>(sizeof(supportPinataTagGroup_Unit_s));
    gl::glMemClear1(container, 0, static_cast<uint32_t>(sizeof(ds::dsMemoryContainer_s)));
    container->firstUnit.node.prevPtr = nullptr;
    container->firstUnit.node.nextPtr = nullptr;
    container->firstUnit.sizeAllocated = size;
    auto* const memory = static_cast<uint8_t*>(gl::glMemAlloc(size));
    container->firstUnit.base = memory;
    container->firstUnit.top = memory;
    container->allocSize = size;
    container->alwaysClear = 0;
    container->lastUnit = &container->firstUnit;
    ds::dsBinaryTree64Construct(&groups.tree, kGroupsTreeNodeCount);
    groups.initialised = 1;
  }
  auto* const group = static_cast<supportPinataTagGroup_Unit_s*>(ds::dsMemoryContainerAlloc(container, static_cast<uint32_t>(sizeof(supportPinataTagGroup_Unit_s)), 1, 1));
  CopyAid(group->aid, aid);
  group->referenceCount = 1;
  group->linkIndex = 0;
  std::vector<supportPinataTagGroup_Unit_s*>& table = GroupTable();
  const uint32_t index = static_cast<uint32_t>(table.size());
  table.push_back(group);
  ds::dsBinaryTree64AddNode(&groups.tree, AidWord(aid), index);
  return group;
}
DETIP_NATIVE(sub_825A1308, meAddNodeToList);

// supportPinataTagGroupOpenAssetEx(aid, removeDuplicates): the tag group of an asset with one more use: found in the
// tree, or read from the asset, its duplicates merged when asked, and both lists sorted. Natively the mod tags whose mods
// keep them out of the group are taken off it before.
supportPinataTagGroup_Unit_s* supportPinataTagGroupOpenAssetEx(const uint8_t* aid, uint32_t removeDuplicates) {
  supportPinataTagGroupWorkspace_s& groups = Groups();
  if (groups.initialised != 0) {
    ds::dsBinaryTree64Node_s* node = groups.tree.rootNode;
    const uint64_t key = AidWord(aid);
    if (node != nullptr) {
      ds::dsBinaryTree64Node_s* last = node;
      while (node != nullptr) {
        last = node;
        const uint64_t nodeKey = node->comparisonValue;
        if (key < nodeKey) {
          node = node->lower;
        } else if (key == nodeKey) {
          break;
        } else {
          node = node->higher;
        }
      }
      if (last->comparisonValue == key) {
        supportPinataTagGroup_Unit_s* const group = GroupOfNode(last);
        ++group->referenceCount;
        return group;
      }
    }
  }
  supportPinataTagGroup_Unit_s* const group = meAddNodeToList(aid);
  ds::dsList2_s* const tags = &group->tagGroup;
  ds::dsList2ConstructX(tags, static_cast<int32_t>(sizeof(supportPinataTagGroupEntry_s)), kEntryAllocSize, 0);
  ds::dsList2_s* const classes = &group->tagClassGroup;
  ds::dsList2ConstructX(classes, static_cast<int32_t>(sizeof(supportPinataTagGroupEntry_s)), kEntryAllocSize, 0);
  meReadAsset(aid, group, tags, classes, 0u);
  RemoveModChoices(aid, tags);
  if (removeDuplicates != 0) {
    MergeDuplicates(tags);
    MergeDuplicates(classes);
  }
  SortList(tags);
  SortList(classes);
  return group;
}
DETIP_NATIVE(sub_825A1428, supportPinataTagGroupOpenAssetEx);

// supportPinataTagGroup_meOpenForTag(tag): the reaction tag group of a tag's stats. Retail quirk: a tag without a stats
// unit lowers the word at guest address 8; natively closing nothing does nothing.
supportPinataTagGroup_Unit_s* supportPinataTagGroup_meOpenForTag(int32_t tag) {
  uint8_t aid[kAidSize];
  stats::statsManagerUnit_s* const unit = StatsOpen(tag);
  stats::statsCommonGetReactionAssetId(StatsData(unit), aid);
  StatsClose(unit);
  return supportPinataTagGroupOpenAssetEx(aid, 1u);
}
DETIP_NATIVE(sub_825A1670, supportPinataTagGroup_meOpenForTag);

// meFindTagMatch(entry, key): the binary search's test of a tag entry against a key {tag, unused, flags}.
int32_t meFindTagMatch(void* entry, void* key) {
  const auto* const wanted = static_cast<const supportPinataTagGroupKey_s*>(key);
  return MatchEntry(static_cast<const supportPinataTagGroupEntry_s*>(entry), wanted->tag, wanted);
}
DETIP_NATIVE(sub_825A16D0, meFindTagMatch);

// meFindTagClassMatch(entry, key): as meFindTagMatch, for a class entry against a key {unused, class, flags}.
int32_t meFindTagClassMatch(void* entry, void* key) {
  const auto* const wanted = static_cast<const supportPinataTagGroupKey_s*>(key);
  return MatchEntry(static_cast<const supportPinataTagGroupEntry_s*>(entry), wanted->tagClass, wanted);
}
DETIP_NATIVE(sub_825A1728, meFindTagClassMatch);

// supportPinataTagGroupIsTagInGroup(tag, tags, flags): the tag is in the group's tag list with one of the flags (-1
// for any).
int32_t supportPinataTagGroupIsTagInGroup(int32_t tag, const ds::dsList2_s* tags, uint32_t flags) {
  supportPinataTagGroupKey_s key{};
  key.flags = flags;
  key.tag = tag;
  if (!(tags->top.get() > tags->base.get())) {
    return 0;
  }
  return SearchList(tags, meFindTagMatch, &key) ? 1 : 0;
}
DETIP_NATIVE(sub_825A1780, supportPinataTagGroupIsTagInGroup);

// supportPinataTagGroupIsTagInTagClassGroup(tag, classes): the tag's class is in the group's class list.
int32_t supportPinataTagGroupIsTagInTagClassGroup(int32_t tag, const ds::dsList2_s* classes) {
  supportPinataTagGroupKey_s key{};
  const uint8_t* const top = classes->top;
  const uint8_t* const first = classes->base;
  if (top == first) {
    return 0;
  }
  key.flags = 0xFFFFFFFFu;
  key.tagClass = supportPinataTagClassify(tag);
  bool found = false;
  if (top > first) {
    found = SearchList(classes, meFindTagClassMatch, &key);
  }
  return found ? 1 : 0;
}
DETIP_NATIVE(sub_825A17E8, supportPinataTagGroupIsTagInTagClassGroup);

// supportPinataTagGroupRelease(): every group's lists let go, walking the groups' memory unit by unit as the original
// does, then the groups' memory and the tree (each memory container emptied and its first unit freed, as the original
// inlines dsMemoryContainerDestruct).
void supportPinataTagGroupRelease() {
  supportPinataTagGroupWorkspace_s& groups = Groups();
  if (groups.initialised == 0) {
    return;
  }
  const ds::dsMemoryContainerUnit_s* chunk = &groups.memory.firstUnit;
  uint8_t* group = chunk->base;
  if (group == chunk->top.get()) {
    group = nullptr;
  }
  constexpr uintptr_t kAlign = 4;
  while (group != nullptr) {
    auto* const unit = reinterpret_cast<supportPinataTagGroup_Unit_s*>(group);
    ds::dsList2Destruct(&unit->tagGroup);
    ds::dsList2Destruct(&unit->tagClassGroup);
    uint8_t* const end = group + sizeof(supportPinataTagGroup_Unit_s);
    group = end + ((kAlign - reinterpret_cast<uintptr_t>(end) % kAlign) % kAlign);
    if (group >= chunk->top.get()) {
      chunk = ds::UnitOfNode(chunk->node.nextPtr);
      group = chunk != nullptr ? chunk->base.get() : nullptr;
    }
  }
  ds::dsMemoryContainerDestruct(&groups.memory);
  ds::dsMemoryContainerDestruct(&groups.tree.nodeMemory.memoryContainer);
  ds::dsList2Destruct(&groups.tree.nodeStack);
  groups.initialised = 0;
  GroupTable().clear();
}
DETIP_NATIVE(sub_825A1880, supportPinataTagGroupRelease);

// supportPinataTagGroupGetRandomTag(group): a tag of the group's list, chosen at random.
int32_t supportPinataTagGroupGetRandomTag(const supportPinataTagGroup_Unit_s* group) {
  const ds::dsList2_s& tags = group->tagGroup;
  const int32_t count = static_cast<int32_t>(tags.listSize);
  const uint32_t seed = NextRandomSeed();
  const float choice = RandomUnit(seed) * static_cast<float>(count);
  const int32_t index = static_cast<int32_t>(choice);
  return reinterpret_cast<const supportPinataTagGroupEntry_s*>(tags.base + static_cast<uint32_t>(index) * tags.blockSize)->value;
}
DETIP_NATIVE(sub_825A19A8, supportPinataTagGroupGetRandomTag);

// supportPinataTagGroup_meCompareByWeight(a, b): qsort's order of two entries by their value.
int32_t supportPinataTagGroup_meCompareByWeight(const void* a, const void* b) {
  const int32_t first = static_cast<const supportPinataTagGroupEntry_s*>(a)->value;
  const int32_t second = static_cast<const supportPinataTagGroupEntry_s*>(b)->value;
  if (first < second) {
    return -1;
  }
  return first > second ? 1 : 0;
}
DETIP_NATIVE(sub_825A1A68, supportPinataTagGroup_meCompareByWeight);

// The tag classes a scene search tests against tag groups (name guessed; scenePinataSearchFlagsTestAvatarAgainst asks):
// 5 to 7, 13, 17, 18, 25, 27, 35, 36 and 42.
int32_t supportPinataTagGroup_meIsSearchedClass(uint32_t tagClass) {
  switch (tagClass) {
    case 5:
    case 6:
    case 7:
    case 13:
    case 17:
    case 18:
    case 25:
    case 27:
    case 35:
    case 36:
    case 42:
      return 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_825A1A90, supportPinataTagGroup_meIsSearchedClass);

}  // namespace detip::native::support
