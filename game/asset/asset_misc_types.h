#pragma once

// asset_misc, native: the generic record a misc asset is loaded as when its kind has no record of its own
// (docs/native_install.md 10.4, Misc as native records). The installer writes every misc asset as
// content/misc/<name>.json, each field with its name, type and value (install/converters/misc.cpp); the misc
// loader (assets/loaders/misc.cpp) reads every file into this record first, then fills the kind's own record
// from it by field name. The assets no reader of game reads yet (the ones the converter types by their data
// alone) are given to the game as this record, so a reader written for them later finds its fields by name.
//
// A field keeps what the json says of it: its name ("links[0].label", "threeD", "+0x1C" for what no layout names), its
// type and count, and its values in host order.

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace detip::native::asset {

// A field's type, as the json writes it before its count: u8 i8 u16 i16 u32 i32 f32 rgba aid char bytes.
enum class assetMiscType_e : uint8_t {
  kU8,
  kI8,
  kU16,
  kI16,
  kU32,
  kI32,
  kF32,
  kRgba,   // four bytes, red first
  kAid,    // an asset id
  kChar,   // text of a fixed size on the console
  kBytes,  // bytes kept as they are
};

inline constexpr uint32_t kAssetMiscAidBytes = 8;

// One field of a misc asset.
struct assetMiscField_s {
  std::string name;
  assetMiscType_e type = assetMiscType_e::kU32;
  bool array = false;   // written with a count ("f32[4]"), even a count of 1
  uint32_t count = 1;   // values; for char and bytes the bytes the field took on the console
  std::vector<uint32_t> words;  // the numbers' bits (a signed number sign extended to 32 bits, a float's bits), the
                                // colours as 0xRRGGBBAA
  std::vector<uint8_t> aids;    // kAid: kAssetMiscAidBytes a value, the top byte first (as native modules keep an aid)
  std::vector<std::string> aidNames;  // kAid: the asset each names, or 16 hex digits for an aid no asset has
  std::string text;             // kChar: the text; kBytes: the bytes
};

// A misc asset's fields in order, with its kind as the installer named it and its size on the console.
struct assetMiscRecord_s {
  std::string kind;
  uint32_t size = 0;
  std::vector<assetMiscField_s> fields;

  // The field of that name, or null.
  const assetMiscField_s* Find(std::string_view name) const {
    for (const assetMiscField_s& field : fields) {
      if (field.name == name) {
        return &field;
      }
    }
    return nullptr;
  }
};

// assetMiscFloats_s: a misc asset that is a run of floats (a curve's keys, a table of values), the data assetManOpen
// gives for the kinds whose json is one f32 array: the garden's global effects (effects) and the day curve (keys).
struct assetMiscFloats_s {
  std::vector<float> values;
};

// assetMiscWords_s: a misc asset that is a run of 32 bit words, the data assetManOpen gives for the kinds whose json is
// one u32 array read as a table of words: the meet responses (responses).
struct assetMiscWords_s {
  std::vector<uint32_t> values;
};

// assetMiscTexts_s: a misc asset that is a run of texts of one size, the data assetManOpen gives for the kinds whose json
// is a group of one text field: the achievements' requirement list (names[i].name).
struct assetMiscTexts_s {
  std::vector<std::string> values;
};

}  // namespace detip::native::asset
