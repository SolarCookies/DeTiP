#pragma once

// asset_list, native: the record an aidlist asset is loaded as (docs/native_install.md 10.4, Aidlist). The installer
// writes each list as content/aidlist/<name>.csv, a row per item; the aidlist loader
// (assets/loaders/aidlist.cpp) fills this record from it, and the game reads the items through
// assetListGetNextAid (asset_list.cpp) and the searches built beside it (PipIndex in the character alert, PickFromList
// in game_event_send.cpp, supportPinataPhoto_meGetPipsAsset).
//
// On the console a list was a run of 8 byte aids ended by a zero aid, and its readers walked it to that end. Natively a
// list knows how many items it has; the end is not an item.

#include <cstdint>
#include <string>
#include <vector>

namespace detip::native::asset {

// An item of a list: the listed asset.
struct assetListItem_s {
  uint8_t aid[8];    // its aid, the eight bytes every native module keeps an aid in (LoadAid reads it); never zero
  std::string name;  // its name as the install lists it ("aid_pip_pinata_..."), or 16 hex digits for an aid no asset of
                     // the install has
};

// assetList_s: an open aidlist asset, the data assetManOpen gives for it.
struct assetList_s {
  std::vector<assetListItem_s> items;  // in the list's order
};

}  // namespace detip::native::asset
