#pragma once

// loc, native (stage 2): the structures of the localised text code (stage 1 game/loc/loc_main.cpp and
// loc_string.cpp) on host data: the language globals, and the record a loctext asset is loaded as.
//
// The language globals keep the guest's layout in 32 bit pointer mode (checked below). The loctext record does not:
// it is the texts of one asset as the install gives them (docs/native_install.md 10.4, Texts as native records).

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/native_ptr.h"

namespace detip::native::loc {

// locMainWorkspace: the language globals (the guest's at 0x82BF18D8, both texts "not set" until a language is set),
// and the word after them (0x82BF19DC) set once the language's texts bundle is in the demand assets.
struct locMainWorkspace {
  char languagePrefix[128];    // "englishus" and the like
  char loctextPath[128];       // "loctext\" and the prefix and a backslash
  uint32_t language;           // locMainLanguage
  int32_t demandAssetsLoaded;  // +0x104 set by assetDbPackageManagerInit; appMainInit then adds no demand assets
};

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's size.
static_assert(sizeof(locMainWorkspace) == 0x108);
#endif

// ---- The loctext record ----
//
// The installer writes a language's texts as content/texts/<language>.csv, a row a line with the columns asset, id,
// key and text (install/converters/text.cpp); the loctext loader (assets/loaders/loctext.cpp) fills a
// locText_s for each asset of it, and the game reads that record through meGetStringFromTagInOpenAsset (loc_main.cpp),
// locTextGetText (marker_avatar.cpp), locTextGetTagId and locStringGetString (loc_string.cpp).
//
// On the console an asset was an LBSL blob (a table of 6 byte entries sorted by id over UTF-16 strings, searched by
// offset) and a collision table of {key, hash, id}. A key's id is its hash (locTextKeyHash), unless two keys of the
// asset hash the same; the keys whose id is not their hash are the collision table, which a lookup by key searches
// first.

// locTextKeyHash(key): the 16 bit hash a key's id is by default: h * 33 + c over its characters, each a signed byte
// (the guest sign extends it: lbz, extsb, then the low half word), kept to 16 bits.
inline uint16_t locTextKeyHash(std::string_view key) {
  uint16_t hash = 0;
  for (const char c : key) {
    hash = static_cast<uint16_t>(hash * 33u + static_cast<uint16_t>(static_cast<int16_t>(static_cast<signed char>(c))));
  }
  return hash;
}

// locTextLine_s: a line of a loctext asset: the csv's columns id, key and text.
struct locTextLine_s {
  uint16_t id = 0;      // its string id: four hex digits in the csv
  std::string key;      // the key the game asks for it by ("<structure>__<tag>", meMangleTagName)
  std::u16string text;  // its text, UTF-8 in the csv
};

// locTextTag_s: a key of the collision table: a key whose id is not its hash.
struct locTextTag_s {
  std::string name;   // the key
  uint16_t hash = 0;  // locTextKeyHash of it, which a lookup compares before the key
  uint16_t id = 0;    // its string id
};

// locText_s: an open loctext asset, the data assetManOpen gives for it.
struct locText_s {
  std::vector<locTextLine_s> lines;  // sorted by id, each id once (locStringGetString searches them)
  std::vector<locTextTag_s> tags;    // the collision table, in id order
};

}  // namespace detip::native::loc
