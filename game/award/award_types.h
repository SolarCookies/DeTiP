#pragma once

// award, native (stage 2): the structures of the award module (stage 1 game/award/award_types.h) on host data: award
// ids, the award categories, the awards a player waits for and the module's two workspaces.
//
// Same names, fields and order as the guest structures (beta PDB names), little endian, with every guest address a
// Ptr, so in 32 bit pointer mode the sizes and offsets are the guest's (checked below). The categories asset is asset
// data, converted to host order at install like every other asset.

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "game/ds/ds_types.h"
#include "core/native_ptr.h"

namespace detip::native::requirements {

struct reqAnimal_Structure_s;  // a requirement's data (game/requirements)

}  // namespace detip::native::requirements

namespace detip::native::asset {

struct assetIdArray_s;  // an asset id array (game/asset/asset_types.h)

}  // namespace detip::native::asset

namespace detip::native::award {

// The bytes of a category name and of an award's own name.
inline constexpr uint32_t kCategoryIdSize = 44;
inline constexpr uint32_t kAwardNameSize = 68;

// awardCategoryId_s: a category's name, "<category>_<subcategory>".
struct awardCategoryId_s {
  char string[kCategoryIdSize];
};

// awardId_s: an award (awardId_Serialise gives it 120 bytes). Retail keeps the requirement's stats aid where the beta
// had a hash.
struct awardId_s {
  awardCategoryId_s catId;
  char string[kAwardNameSize];  // the award's own name
  uint8_t aid[8];               // assetId_s of the award's stats
};

// awardInst_s: an award a player waits to be given (awardInstAlloc allocates 136 bytes).
struct awardInst_s {
  ds::dsLinkedListNode_s node;
  awardId_s id;
  Ptr<const requirements::reqAnimal_Structure_s> req;  // the requirement asset's data, open while the award waits
  uint8_t unknown_84[4];
};

// awardManager_s: the awards a player waits for.
struct awardManager_s {
  ds::dsLinkedListNode_s awardListSentinel;  // awardInst_s list, after the sentinel
  Ptr<awardInst_s> currentNodePtr;           // the award awardManagerTick tests next
};

// awardCategory_Insert_Structure_s: one entry of the award categories asset (the json's categories[i], 64 bytes on the
// console): its rosette texture's and its pip's aids, its two names (16 and 24 bytes: a subcategory such as
// "masterbreeder_gold2" runs past 16), the award kind it gives points of (+56) and its rosette word (+60, set when the
// award has a rosette and gives no points).
struct awardCategory_Insert_Structure_s {
  uint8_t texture[8];
  uint8_t pip[8];
  std::string category;
  std::string subcategory;
  uint32_t kind;
  uint32_t rosette;
};

// awardCategoryTable_s: the award categories asset (aid_misc_pinata_awards_categories, awardCategories), the data
// assetManOpen gives for it (docs/native_install.md 10.4, Misc as native records).
struct awardCategoryTable_s {
  std::vector<awardCategory_Insert_Structure_s> categories;
};

// awardCategoryWorkspace_s (0x83A58728).
struct awardCategoryWorkspace_s {
  Ptr<awardCategory_Insert_Structure_s> categories;  // numCategories of them, the asset's data
  int32_t numCategories;
};

// awardIdGeneratorWorkspace_s (0x83A58730, right after the category workspace).
struct awardIdGeneratorWorkspace_s {
  awardCategoryId_s catId;                    // the category being walked
  Ptr<asset::assetIdArray_s> assetsInCategory;  // its requirement aids
  int32_t index;                              // the last aid handed out, -1 before the first
};

// The prefix of every award requirement aid and its length, and the format of a category name.
inline constexpr char kReqsAidPrefix[] = "aid_reqspinata_pinata_awards_";  // 0x8212AEC8
inline constexpr uint32_t kReqsAidPrefixLength = 29;
inline constexpr char kCategoryNameFormat[] = "%s_%s";  // 0x8212AEC0

static_assert(sizeof(awardCategoryId_s) == 0x2C && sizeof(awardId_s) == 0x78 && offsetof(awardId_s, aid) == 0x70);
static_assert(sizeof(kReqsAidPrefix) == kReqsAidPrefixLength + 1);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(awardInst_s) == 0x88 && offsetof(awardInst_s, req) == 0x80 && sizeof(awardManager_s) == 0xC);
static_assert(sizeof(awardCategoryWorkspace_s) == 0x8 && sizeof(awardIdGeneratorWorkspace_s) == 0x34);
#endif

}  // namespace detip::native::award
