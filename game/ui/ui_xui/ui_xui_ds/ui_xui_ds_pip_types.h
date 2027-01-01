#pragma once

// ui_xui_ds_pip, native: a pip asset (aid_pip_<name>) and the pip data the ui loads for one (stage 1
// ui_xui_ds/ui_xui_ds_pip.cpp). A pip is what a pinata character says in the pip scene (Pip, scene 114,
// ui_xui_ingame_pip.cpp): a queue of items shown one after another. The pip scene, the character alert and the mail
// alert read it.
//
// The record is filled by the pip loader (assets/loaders/pip.cpp) from the installed json, content/pip/<name>.json
// (the installer's pip converter, install/converters/pip.cpp; docs/native_install.md 10.4, Pip). Each member
// comes from the json field of its name. On the console the asset was a run of items, each a type and its size, the
// next item 8 byte aligned after it, ended by an item of type 0; natively it is a list of items, ended by an end item.

#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/native_ptr.h"
#include "game/asset/asset_types.h"

namespace detip::native::ui {

// The item types (the json's "type": End, Movie, Text, Choice, Cutscene, Money).
inline constexpr int32_t kPipItemEnd = 0;
inline constexpr int32_t kPipItemMovie = 1;
inline constexpr int32_t kPipItemText = 2;
inline constexpr int32_t kPipItemChoice = 3;
inline constexpr int32_t kPipItemCutscene = 4;
inline constexpr int32_t kPipItemMoney = 5;

inline constexpr uint32_t kPipAidSize = 128;  // a loc text's or a movie's name, with its zero
inline constexpr uint32_t kPipCueSize = 128;  // a speech cue's name, with its zero
inline constexpr uint32_t kPipChoiceButtons = 3;
inline constexpr uint32_t kPipChoiceKinds = 5;  // the choice kinds the pip scene has button counts and visuals for

// A movie: the name of the movie scene it nests (the console's +8).
struct uiPipItemMovie_s {
  char movie[kPipAidSize];
};

// A text: its loc text (+8), whether the loc text's tail is a wildcard (+136; uiXuiDsPipGetFirstTextId then names it
// with "*"), the journal page its journal button opens (+140, 0 for none), its speech cue (+144) and its speaker (+272:
// 0 none, 1 and 2 with the worm cursor).
struct uiPipItemText_s {
  char loc[kPipAidSize];
  uint32_t wildcard;
  int32_t journalPage;
  char cue[kPipCueSize];
  uint32_t speaker;
};

// A choice: its loc text (+8), the loc text of its buttons (+136), its kind (+264, below kPipChoiceKinds: an index into
// the kinds' button counts and visuals), the button to focus (+268, 3 the local player's own), the three buttons' player stats (+272) and
// its speech cue (+284).
struct uiPipItemChoice_s {
  char loc[kPipAidSize];
  char buttonLoc[kPipAidSize];
  uint32_t kind;
  uint32_t focus;
  int32_t stats[kPipChoiceButtons];
  char cue[kPipCueSize];
};

// A cutscene: its cutscene asset (+8, the eight bytes of its aid), its cue (+16), the volume (+144), the overlay text's
// loc text (+148, used when it names an aid) and whether it is seen through binoculars (+276).
struct uiPipItemCutscene_s {
  uint8_t cutscene[8];
  char cue[kPipCueSize];
  float volume;
  char overlay[kPipAidSize];
  uint32_t binoculars;
};

// Money: its loc text (+8), the loc text of its labels (+136), whether the funds (+264) and the total (+268) show, the
// most it may be (+272), and its speech cue (+276).
struct uiPipItemMoney_s {
  char loc[kPipAidSize];
  char labelLoc[kPipAidSize];
  uint32_t showFunds;
  uint32_t showTotal;
  int32_t amount;
  char cue[kPipCueSize];
};

// An item: its type and the members of that type (those of the other types stay cleared).
struct uiPipItem_s {
  int32_t type = kPipItemEnd;
  uiPipItemMovie_s movie{};
  uiPipItemText_s text{};
  uiPipItemChoice_s choice{};
  uiPipItemCutscene_s cutscene{};
  uiPipItemMoney_s money{};
};

// uiPipAsset_s: a pip asset, the data assetManOpen gives for it: the json's items in order, then an end item (native
// only, as the console's records ended in one).
struct uiPipAsset_s {
  std::vector<uiPipItem_s> items;
};

// A pip (496 bytes on the guest): the pip asset of a character, loaded with its bundles.
struct uiXuiDsPip_s {
  Ptr<const uiPipAsset_s> data;                 // +0x00 the open asset, null while the bundles load
  uint32_t next;                                // +0x04 the item shown next, an index into data's items (on the
                                                //       console a pointer into the records)
  uint8_t id[8];                                // +0x08 the asset's id
  uint32_t pending;                             // +0x10 the bundles were not loaded when it was made
  uint32_t unknown_14;                          // +0x14
  asset::assetDbPackageManagerLoadUnit_s load;  // +0x18
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(offsetof(uiXuiDsPip_s, pending) == 16 && offsetof(uiXuiDsPip_s, load) == 24);
#endif

}  // namespace detip::native::ui
