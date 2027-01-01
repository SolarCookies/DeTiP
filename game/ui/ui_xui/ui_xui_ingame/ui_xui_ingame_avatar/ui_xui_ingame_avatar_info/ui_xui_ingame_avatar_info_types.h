#pragma once

// ui_xui_ingame_avatar_info, native: the avatar info screen (AvatarInfo, scene 30), its tab list (AvatarInfoTabList),
// the tabbed card beside it (AvatarInfoDisplay and its animal, helper and plant kinds) and the card's pages
// (AvatarInfoTab and the nine pages of ui_xui_ingame_avatar_info_tab_contents). Each struct keeps the guest's fields in
// the guest's order after its base; the sizes are asserted in 32 bit mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_types.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_xui_pending.h"
#include "render/render_types.h"

namespace detip::native::db {
struct dbTexture_s;
}  // namespace detip::native::db

namespace detip::native::ui {

struct JournalCursor_s;  // the journal's cursor (ui_xui_ingame_journal_types.h, which can not be included beside the UI classes' list types yet)
struct uiAvatarInfo_s;
struct uiAvatarInfoTab_s;

// What a page tells the screen it is on when its list's selection moves (AvatarInfo::SetCursorStuff through its
// thunk): the screen, then the hyper list's selection change (the item, its unit, the link's position, size and angle).
using uiAvatarInfoSetCursorFunc = void (*)(uiAvatarInfo_s* info, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);

// The virtual functions a page adds to the pinata scene's (+156 and +160 of its table): fill the page for an avatar,
// and whether it has something to focus.
struct uiAvatarInfoTabVtable_s {
  uiXuiSceneFuncs_s scene;
  Fn<void (*)(uiAvatarInfoTab_s*, avatar::avatarInst_s*)> showInfo;  // +156
  Fn<uint32_t (*)(uiAvatarInfoTab_s*)> canBeSelected;                // +160
};

// AvatarInfoTab (484 bytes): one page of the card. Its takesFocus (+340) is set by ShowInfo while it has something to
// focus.
struct uiAvatarInfoTab_s {
  uiXuiScenePinata_s scene;
  Fn<uiAvatarInfoSetCursorFunc> setCursor;  // +472 the screen's SetCursorStuff, null for none
  Ptr<uiAvatarInfo_s> owner;                // +476 the screen it is on
  Ptr<const void> locText;                  // +480 the card's open loc text
};

// The pages (scenes 16 to 24), each its labels after the page.
struct uiAvatarInfoTabAnimalConditionStatus_s {
  uiAvatarInfoTab_s tab;
  uiXuiHandle mateReqs;          // +484
  uiXuiHandle residentReqs;      // +488
  uiXuiHandle mateReqCount;      // +492
  uiXuiHandle residentReqCount;  // +496
  uiXuiHandle helpBackground;    // +500
};

struct uiAvatarInfoTabAnimalBasicInfo_s {
  uiAvatarInfoTab_s tab;
  uiXuiHandle twin;               // +484
  uiXuiHandle age;                // +488
  uiXuiHandle distance;           // +492
  uiXuiHandle currentResidents;   // +496
  uiXuiHandle totalResidents;     // +500
};

struct uiAvatarInfoTabAnimalTag_s {
  uiAvatarInfoTab_s tab;
  uiXuiHandle currentText;             // +484
  uiXuiHandle currentImage;            // +488
  uiXuiHandle originalText;            // +492
  uiXuiHandle originalImage;           // +496
  Ptr<db::dbTexture_s> madeTexture;    // +500 the original label made from its raw data
  render::TextureId madeD3dTexture;    // +504
  Ptr<const void> noLabelIcon;         // +508 the open no label icon
};

struct uiAvatarInfoTabAnimalAccessories_s {
  uiAvatarInfoTab_s tab;
  uiXuiHandle accessories;   // +484
  uiXuiHandle count;         // +488
  uiXuiHandle costumeValue;  // +492
};

struct uiAvatarInfoTabAnimalValue_s {
  uiAvatarInfoTab_s tab;
  uint32_t unknown_1E4;            // +484 cleared, never found
  uiXuiHandle rawValue;            // +488
  uiXuiHandle twinValue;           // +492
  uiXuiHandle bonusValue;          // +496
  uiXuiHandle sweetsValue;         // +500
  uiXuiHandle ageValue;            // +504
  uiXuiHandle accessoriesValue;    // +508
  uiXuiHandle trickValue;          // +512
  uiXuiHandle totalValue;          // +516
};

struct uiAvatarInfoTabAnimalBonusInfo_s {
  uiAvatarInfoTab_s tab;
  uiXuiHandle offspringCount;  // +484
  uiXuiHandle healedCount;     // +488
  uiXuiHandle injuredCount;    // +492
  uiXuiHandle poisonedCount;   // +496
  uiXuiHandle shovelHits;      // +500
  uiXuiHandle fightsWon;       // +504
  uiXuiHandle partyCount;      // +508
  uiXuiHandle tricksLearnt;    // +512
};

struct uiAvatarInfoTabHelperBasicInfo_s {
  uiAvatarInfoTab_s tab;
  uint32_t unknown_1E4;         // +484 cleared, never found
  uiXuiHandle time;             // +488
  uiXuiHandle wage;             // +492
  uiXuiHandle totalValue;       // +496
  uint32_t unknown_1F4;         // +500 cleared, never found
  uiXuiHandle completedCount;   // +504
  uiXuiHandle completedCount1;  // +508
  uiXuiHandle workingHours;     // +512
};

struct uiAvatarInfoTabHelperBonusInfo_s {
  uiAvatarInfoTab_s tab;
  uiXuiHandle healedCount;   // +484
  uiXuiHandle injuredCount;  // +488
  uiXuiHandle wateredCount;  // +492
  uiXuiHandle shovelHits;    // +496
  uiXuiHandle fightsCount;   // +500
  uiXuiHandle distance;      // +504
};

struct uiAvatarInfoTabPlantBasicInfo_s {
  uiAvatarInfoTab_s tab;
  uint32_t unknown_1E4;        // +484 cleared, never found
  uiXuiHandle fruitPoints;     // +488
  uiXuiHandle age;             // +492
  uiXuiHandle fruitProduced;   // +496
  uiXuiHandle totalValue;      // +500
  uiXuiHandle rawValue;        // +504
  uiXuiHandle growthValue;     // +508
};

// AvatarInfoDisplay (484 bytes, over the tab scene): the card; its children (the scene's +384) are its pages' ids.
struct uiAvatarInfoDisplay_s {
  uiXuiScenePinata_s scene;
  Ptr<avatar::avatarInst_s> avatar;  // +472 null once it is gone
  Ptr<const void> locText;           // +476 the open "avatarinfo_loctext"
  uint32_t firstTab;                 // +480 the tab of the first page: 1 animal, 7 helper, 9 plant
};

// A tab of the tab list (88 bytes): its id, its name and its icons.
inline constexpr uint32_t kAvatarInfoTabTextChars = 32;
struct uiAvatarInfoTabEntry_s {
  uint32_t id;                                   // +0 the tab number the card turns to
  char16_t text[kAvatarInfoTabTextChars];        // +4
  uint8_t unknown_44[4];
  alignas(4) uint8_t icon[8];                    // +72 assetId_s
  uint8_t selectedIcon[8];                       // +80 assetId_s, zero for none
};

// AvatarInfoTabList (108 bytes): the hyper list of the screen's tabs.
struct uiAvatarInfoTabList_s {
  uiXuiHyperList_s hyper;          // its entryName is the tabs' visual
  Ptr<ds::dsList2_s> tabs;         // +100 uiAvatarInfoTabEntry_s blocks
  uint32_t count;                  // +104
};

// AvatarInfo (580 bytes, scene 30): the info screen of an avatar under the cursor. Its owner (+12) is the cursor.
struct uiAvatarInfo_s {
  uiXuiScenePinata_s scene;                 // its localPlayer (+468) picks the second view's layout
  uiXuiHandle viewer;                       // +472 the avatar viewer
  Ptr<uiXuiHtmlText_s> nameText;            // +476 the avatar's name
  uiXuiHandle speciesText;                  // +480 hidden when it equals the name
  uiXuiHandle tabsButton;                   // +484
  uiXuiHandle pageButton;                   // +488
  uiXuiHandle tabsBack;                     // +492
  uiXuiHandle pageBack;                     // +496
  uiXuiHandle hint;                         // +500
  Ptr<JournalCursor_s> journalCursor;       // +504 the tabs' cursor
  uint32_t hintPending;                     // +508
  Ptr<uiAvatarInfoTabList_s> tabList;       // +512
  Ptr<avatar::avatarInst_s> avatar;         // +516
  int32_t avatarKind;                       // +520 1 an animal, 2 a helper, 3 a plant
  uint32_t displayHandle;                   // +524 the nested card's id
  uint8_t unknown_210[28];                  // +528
  uint32_t renaming;                        // +556
  Ptr<uiAvatarInfoTab_s> page;              // +560 the page of the selected tab
  Ptr<uiXuiHyperListUnit_s> selectedData;   // +564 the selected unit while it is live
  uint32_t canAbility115;                   // +568 the commands the scene allowed when they were turned off
  uint32_t canAbility80;                    // +572
  uint32_t canAbility116;                   // +576
};

// The block the screen is opened with: the avatar's kind and the avatar.
struct uiAvatarInfoInit_s {
  int32_t kind;                      // +0
  Ptr<avatar::avatarInst_s> avatar;  // +4
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiAvatarInfoTabVtable_s) == 164);
static_assert(sizeof(uiAvatarInfoTab_s) == 484);
static_assert(sizeof(uiAvatarInfoTabAnimalConditionStatus_s) == 504 && sizeof(uiAvatarInfoTabAnimalBasicInfo_s) == 504 && sizeof(uiAvatarInfoTabAnimalTag_s) == 512);
static_assert(sizeof(uiAvatarInfoTabAnimalAccessories_s) == 496 && sizeof(uiAvatarInfoTabAnimalValue_s) == 520 && sizeof(uiAvatarInfoTabAnimalBonusInfo_s) == 516);
static_assert(sizeof(uiAvatarInfoTabHelperBasicInfo_s) == 516 && sizeof(uiAvatarInfoTabHelperBonusInfo_s) == 508 && sizeof(uiAvatarInfoTabPlantBasicInfo_s) == 512);
static_assert(sizeof(uiAvatarInfoDisplay_s) == 484);
static_assert(sizeof(uiAvatarInfoTabEntry_s) == 88 && offsetof(uiAvatarInfoTabEntry_s, icon) == 72);
static_assert(sizeof(uiAvatarInfoTabList_s) == 108);
static_assert(sizeof(uiAvatarInfo_s) == 580 && offsetof(uiAvatarInfo_s, renaming) == 556 && offsetof(uiAvatarInfo_s, canAbility116) == 576);
#endif

}  // namespace detip::native::ui
