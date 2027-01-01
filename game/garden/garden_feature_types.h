#pragma once

// garden feature, native (stage 2): the garden feature assets (aid_gardenfeature_<name>, 37 of them) and what a garden
// makes of one. A garden feature is a set piece placed at a marker or a random spot of a feature class: surfaces raked
// into the ground (sand, water, snow, flower beds), single tags (plants, props, animals) and random tags of a tag group,
// each at its offset from the marker (docs/native_install.md 10.4, Gardenfeature).
//
// The asset is installed as content/gardenfeature/<name>.json by the installer's gardenfeature converter
// (install/converters/gardenfeature.cpp) and given to the game by the gardenfeature loader
// (assets/loaders/gardenfeature.cpp) as the record gardenFeatureAsset_s: its features in order, each a
// gardenFeature_s, the beta PDB's structure of its opCodeEnum. gardenFeatureInstAlloc copies each into an allocation of
// its own as the console did, and the garden feature scene controller places them.
//
// The beta PDB names every structure and member here. Retail keeps the beta's layout but for two members: a tag is the
// supportPinataTag_e number (the beta's supportPinataTagDb_s was its 256 byte name), and the surface's area is the
// retail cursorArea_s (20 byte points with a yaw and a spade, and the cursor's fields after the count). The tag group's
// tagGroupAid is still the 128 byte asset name.
//
// In 32 bit pointer mode the sizes and offsets are the guest's (checked at the end); natively a structure's sizeOf is
// its own size, which nothing steps by.

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

#include "core/native_ptr.h"
#include "game/cursor/cursor_area_types.h"
#include "game/ds/ds_types.h"
#include "ml/ml_types.h"

namespace detip::native::garden {

// gardenFeatureType_e: what a feature is, its structure's opCodeEnum. A Null feature ends the asset's features.
enum class gardenFeatureType_e : int32_t {
  gardenFeature_Null = 0,
  gardenFeature_Surface = 1,
  gardenFeature_Tag = 2,
  gardenFeature_TagGroup = 3,
};

// The types' names in the installed json (the enum's names without "gardenFeature_").
inline constexpr std::string_view kGardenFeatureTypeNames[] = {"Null", "Surface", "Tag", "TagGroup"};

// The bytes of the tag group's asset name.
inline constexpr uint32_t kGardenFeatureAidTextSize = 128;

// gardenFeature_Common_Structure_s: the part every feature shares after its size.
struct gardenFeature_Common_Structure_s {
  gardenFeatureType_e opCodeEnum;
};

// gardenFeature_Null_Structure_s: the head of every feature (8 bytes), and the feature that ends the asset.
struct gardenFeature_Null_Structure_s {
  uint32_t sizeOf;  // the feature's bytes
  gardenFeature_Common_Structure_s common;
};

// gardenFeature_Surface_Structure_s: a surface (1032 bytes): the area's polygon rasterized into the garden's cells with
// the cursor action of its surface tag (664 to 675: grass, sand, water, snow and the rest) at the marker. rasterStep
// is passed on to the rasterizer, which does not read it.
struct gardenFeature_Surface_Structure_s {
  uint32_t sizeOf;
  gardenFeature_Common_Structure_s common;
  int32_t tag;       // supportPinataTag_e
  float rasterStep;
  cursor::cursorArea_s area;
};

// gardenFeature_Tag_Structure_s: a tag placed at pos and pyr from the marker (36 bytes).
struct gardenFeature_Tag_Structure_s {
  uint32_t sizeOf;
  gardenFeature_Common_Structure_s common;
  int32_t tag;  // supportPinataTag_e
  ml::mlVec pos;
  ml::mlRot_s pyr;
};

// gardenFeature_TagGroup_Structure_s: a random tag of a tag group asset placed at pos and pyr from the marker (164
// bytes); with onlyAddTagsNotAlreadyPresent the pick steps on past tags the player has not unlocked.
struct gardenFeature_TagGroup_Structure_s {
  uint32_t sizeOf;
  gardenFeature_Common_Structure_s common;
  char tagGroupAid[kGardenFeatureAidTextSize];  // assetId_s: an aid_taggroup_ name
  ml::mlVec pos;
  ml::mlRot_s pyr;
  int32_t onlyAddTagsNotAlreadyPresent;
};

// gardenFeature_s: one feature of the asset, the structure of its opCodeEnum (each starts with the Null structure's
// sizeOf and common).
union gardenFeature_s {
  gardenFeature_Null_Structure_s head;
  gardenFeature_Surface_Structure_s surface;
  gardenFeature_Tag_Structure_s tag;
  gardenFeature_TagGroup_Structure_s tagGroup;
};

// gardenFeatureAsset_s: a garden feature asset as the loader gives it: its features in order, up to (not with) the Null
// feature that ended them.
struct gardenFeatureAsset_s {
  std::vector<gardenFeature_s> features;
};

// gardenFeatureListEntry_s: one block of gardenFeatureInst_s.featureList: a feature's copy, and an allocation
// gardenFeatureInstFree frees with it when set.
struct gardenFeatureListEntry_s {
  Ptr<gardenFeature_s> feature;
  Ptr<void> userData;
};

// gardenFeatureInst_s: the features of a garden feature asset, each copied into its own allocation
// (gardenFeatureInstAlloc), and the one being placed.
struct gardenFeatureInst_s {
  ds::dsList2_s featureList;     // +0x00 gardenFeatureListEntry_s
  uint32_t currentFeatureIndex;  // +0x14
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(gardenFeature_Null_Structure_s) == 8 && sizeof(gardenFeature_Tag_Structure_s) == 36 && sizeof(gardenFeature_TagGroup_Structure_s) == 164);
static_assert(sizeof(gardenFeature_Surface_Structure_s) == 1032 && offsetof(gardenFeature_Surface_Structure_s, area) == 16);
static_assert(sizeof(gardenFeatureInst_s) == 0x18 && sizeof(gardenFeatureListEntry_s) == 8);
#endif

}  // namespace detip::native::garden
