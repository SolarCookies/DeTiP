#pragma once

// support pinata tag group, native (stage 2): the tag group assets (aid_taggroup_<name>, 1,030 of them), lists of tags
// the game asks whether a tag is in: an animal's food, its home, what it reacts to, a garden feature's plants, a shop's
// stock, the bait a bag holds (docs/native_install.md 10.4, Taggroup).
//
// The asset is installed as content/taggroup/<name>.json by the installer's taggroup converter
// (install/converters/taggroup.cpp) and given to the game by the taggroup loader (assets/loaders/
// taggroup.cpp) as the record supportPinataTagGroupAsset_s: its items in order, each its typeId and the member its
// type has. meReadAsset (support_pinata_tag_group.cpp) reads them into a group's sorted tag and class lists.
//
// Names from the beta PDB: the item types are its unnamed enum supportPinataTagGroup_TagId to _TagClassRuntime (the
// enum's own name is proposed), and each item its supportPinataTagGroup_<type>_Structure_s: common.typeId, then the
// tag (tagDb, a supportPinataTagDb_s name in the beta, the supportPinataTag_e number in retail), the class (classDb,
// likewise a number), the included group (taggroup, a 128 byte assetId_s in the beta, an 8 byte aid in retail), the
// runtime items' tag and tagClass, the link item's index, and every item's mask (supportPinataTagGroupReactions_e
// flags, which the group's entries take).

#include <cstdint>
#include <string_view>
#include <vector>

namespace detip::native::support {

// The item types (typeId). TagNull ends the asset's items.
enum class supportPinataTagGroupTypeId_e : int32_t {
  supportPinataTagGroup_TagId = 0,
  supportPinataTagGroup_Asset = 1,
  supportPinataTagGroup_TagNull = 2,
  supportPinataTagGroup_RuntimeEatTag = 3,
  supportPinataTagGroup_RuntimeTagEat = 4,
  supportPinataTagGroup_RuntimeEatTagProduce = 5,
  supportPinataTagGroup_TagIdRuntime = 6,
  supportPinataTagGroup_RuntimeAllUsableClass = 7,
  supportPinataTagGroup_RuntimeUseHome = 8,
  supportPinataTagGroup_LinkIndex = 9,
  supportPinataTagGroup_TagClass = 10,
  supportPinataTagGroup_TagClassRuntime = 11,
};

// The types' names in the installed json (the enum's names without "supportPinataTagGroup_"), by typeId.
inline constexpr std::string_view kTagGroupTypeNames[] = {"TagId", "Asset", "TagNull", "RuntimeEatTag", "RuntimeTagEat", "RuntimeEatTagProduce", "TagIdRuntime", "RuntimeAllUsableClass", "RuntimeUseHome", "LinkIndex", "TagClass", "TagClassRuntime"};
inline constexpr uint32_t kTagGroupTypeCount = sizeof(kTagGroupTypeNames) / sizeof(kTagGroupTypeNames[0]);

// supportPinataTagGroupItem_s: one item of a tag group asset: its type and the one member its structure has besides
// the mask, by the PDB's name for that type:
//
//   TagId, RuntimeEatTag, RuntimeTagEat, RuntimeEatTagProduce, RuntimeUseHome   tagDb (a tag)
//   TagClass, RuntimeAllUsableClass                                              classDb (a tag class)
//   TagIdRuntime                                                                 tag
//   TagClassRuntime                                                              tagClass
//   LinkIndex                                                                    index (no mask)
//   Asset                                                                        taggroup (an included group's aid)
struct supportPinataTagGroupItem_s {
  supportPinataTagGroupTypeId_e typeId;
  union {
    int32_t tagDb;
    int32_t classDb;
    int32_t tag;
    int32_t tagClass;
    uint32_t index;
  };
  uint32_t mask;
  uint8_t taggroup[8];  // an Asset item's group, the eight bytes every native module keeps an aid in
};

// supportPinataTagGroupAsset_s: a tag group asset as the loader gives it: its items in order, up to (not with) the
// TagNull item that ended them.
struct supportPinataTagGroupAsset_s {
  std::vector<supportPinataTagGroupItem_s> items;
};

}  // namespace detip::native::support
