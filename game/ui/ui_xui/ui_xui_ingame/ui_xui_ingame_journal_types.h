#pragma once

// ui_xui_ingame journal, native: the structures of the journal's scenes (stage 1 ui_xui_ingame_journal.cpp and
// ui_xui_ingame_journal/), and the JournalCursor every journal page and the alerts bar move over their controls. Stage 1
// reaches the fields by offset; the names here come from its comments. Offsets in the comments are the guest's, and in
// the 32 bit check mode the sizes are the guest's (asserted below).
//
// Each class's instance starts with its base class's: a scene's `base` (uiXuiScenePinata_s), a list's `hyper` (the
// hyper list of ui_xui_class_pinata_lists_types.h) and the border's `border`. The journal's avatar viewer is in
// ui_xui_ingame_journal/ui_xui_ingame_journal_entry.h, with the avatar viewer's types.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_core_pending.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::ui {

// JournalCursor (72 bytes, operator new): a highlight that eases over the control the player points at.
struct JournalCursor_s {
  uint32_t target;          // +0x00 what it points at
  uiXuiHandle control;      // +0x04 the element it moves
  uint32_t shown;           // +0x08
  float timeLeft;           // +0x0C a move's time left
  uint32_t lit;             // +0x10
  float x;                  // +0x14 the current position, size, rotation and opacity
  float y;                  // +0x18
  float width;              // +0x1C
  float height;             // +0x20
  float rotation;           // +0x24
  float opacity;            // +0x28
  float wantedX;            // +0x2C the wanted ones
  float wantedY;            // +0x30
  float wantedWidth;        // +0x34
  float wantedHeight;       // +0x38
  float wantedRotation;     // +0x3C
  float wantedOpacity;      // +0x40
  Ptr<void> data;           // +0x44 the page's data
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(JournalCursor_s) == 72);
#endif

// The cursor's `shown` word holds what the pointed at item stands for (a tag, a box's state, a link's data; 1 for
// nothing), which the pages read back to open it.

struct JournalNavigation_s;

// The journal's record of an open page (made by the journal's scene control and handed to the page as its init data):
// what it shows and where its lists stood, kept while the player moves between pages. The same record as the scene
// control's entitySceneControlPinataJournalPage_s, seen from the pages, so the two keep one layout at every pointer size
// (asserted in entity_scenecontrol_pinata_journal.cpp).
struct JournalPage_s {
  uint32_t unknown_00;                  // +0x00 the page's kind
  Ptr<JournalPage_s> previous;          // +0x04 the page before it in the journal's history, null for none
  uint32_t section;                     // +0x08 the journal section the page belongs to
  uint32_t howTo;                       // +0x0C the how to page it shows
  uint32_t unknown_10;
  int32_t tag;                          // +0x14 the tag of the entry
  Ptr<avatar::avatarInst_s> ownPinata;  // +0x18 the player's own pinata the entry is of, null for none
  Ptr<JournalNavigation_s> navigation;  // +0x1C the journal's page buttons
  int32_t top;                          // +0x20 the first list's top item (an images page's first image)
  int32_t selection;                    // +0x24 the first list's selection (the option shown)
  int32_t secondTop;                    // +0x28 the second list's top item
  int32_t secondSelection;              // +0x2C the second list's selection (the box under the cursor)
  int32_t second;                       // +0x30 the second list (or a box) has the focus
  int32_t depth;                        // +0x34 the pages before it, which the page hands its cursor
  int32_t focused;                      // +0x38 the page has the focus (the entry page: its lists are ready)
};

// What a page hands its cursor: its depth word, which the cursor keeps (JournalCursor_s.data) and never reads.
inline void* JournalPageCursorData(const JournalPage_s* page) {
  return reinterpret_cast<void*>(static_cast<intptr_t>(page->depth));
}

// The page before a page in the journal's history, and the page of a page's init data.
inline JournalPage_s* JournalPageGetPrevious(const JournalPage_s* page) {
  return page->previous;
}

// The init data of the entry pages: the page and the option asked for (below 22 to select one).
struct JournalEntryInit_s {
  uint32_t unknown_00;
  Ptr<JournalPage_s> page;   // +0x04
  int32_t option;            // +0x08
};

// The init data of the other pages: the page, the gossip page's log flag and the images page's default image.
struct JournalPageInit_s {
  Ptr<JournalPage_s> page;    // +0x00
  int32_t log;                // +0x04
  uint8_t defaultImage[8];    // +0x08
};

// The vtable of the journal pages with a list: the scene's slots and the selection change of their lists (+156).
using JournalNotifySelChangedFunc = uint32_t (*)(uiXuiScene_s* self, uiXuiHandle source, uint32_t a, uint32_t* handled);
struct JournalPageFuncs_s {
  uiXuiSceneFuncs_s scene;                            // +0x00
  Fn<JournalNotifySelChangedFunc> onNotifySelChanged;  // +0x9C
};

// JournalEntry (scene 49, 556 bytes): an animal's, plant's or object's entry with its options and requirements.
inline constexpr uint32_t kJournalEntryVariants = 3;
struct JournalEntry_s {
  uiXuiScenePinata_s base;                 // +0x000
  uiXuiHandle entryIdText;                 // +0x1D8 text_EntryID
  uiXuiHandle infoTitleText;               // +0x1DC text_InfoTitle
  uiXuiHandle infoText;                    // +0x1E0 text_Info
  uiXuiHandle infoBackground;              // +0x1E4 bg_Info
  uiXuiHandle levelText;                   // +0x1E8 text_LevelValue
  uiXuiHandle valueText;                   // +0x1EC text_ValueValue
  uint32_t unknown_1F0;
  uint32_t unknown_1F4;
  uiXuiHandle optionList;                  // +0x1F8 list_Options
  uiXuiHandle reqsList;                    // +0x1FC list_Requirements
  uiXuiHandle entryViewer;                 // +0x200 control_EntryViewer
  uiXuiHandle eggViewer;                   // +0x204 control_EggViewer
  uiXuiHandle cursorButton;                // +0x208 button_Cursor
  uint32_t kind;                           // +0x20C 0 an animal, 1 a plant, 2 anything else
  Ptr<JournalCursor_s> cursor;             // +0x210
  Ptr<JournalPage_s> page;                 // +0x214
  int32_t listsReady;                      // +0x218 the lists may report their selections
  int32_t optionMoved;                     // +0x21C the options selection moved
  uint32_t variants[kJournalEntryVariants];  // +0x220 an animal's three colour variants
};

// JournalEntryOptionList (136 bytes): the entry's options, an animal's or a plant's.
struct JournalEntryOptionList_s {
  uiXuiHyperList_s hyper;       // +0x00
  ds::dsList2_s options;        // +0x64 the option numbers, a word each
  Ptr<const void> textAsset;    // +0x78 the scene's open loc text asset
  uint32_t kind;                // +0x7C 0 an animal's options, 1 a plant's, 2 none
  int32_t tag;                  // +0x80
  uint32_t unknown_84;
};

// JournalHtmlControl (4140 bytes on the guest): an html control that scrolls its text to the end once it has waited.
// The guest keeps its XuiHTMLText inline from +8; natively the text object is the UI's, held by pointer, so the fields
// after it do not sit at the guest's offsets.
struct JournalHtmlControl_s {
  uiXuiElementImpl_s base;          // +0x000
  Ptr<uiXuiHtmlText_s> html;        // +0x008
  uiXuiHandle textHandle;           // +0x101C the control's element, kept by its init
  float delay;                      // +0x1024 seconds before it scrolls
  int32_t scrolled;                 // +0x1028
};

// JournalEntry2 (scene 50, 632 bytes): the entry of a pinata object with a link.
inline constexpr uint32_t kJournalLinkNameSize = 128;
struct JournalEntry2_s {
  uiXuiScenePinata_s base;              // +0x000
  uiXuiHandle nameText;                 // +0x1D8 text_EntryID
  uiXuiHandle infoText;                 // +0x1DC text_Info
  uiXuiHandle valueText;                // +0x1E0 text_ValueValue
  uiXuiHandle levelText;                // +0x1E4 text_LevelValue
  uiXuiHandle entryViewer;              // +0x1E8 control_EntryViewer
  Ptr<JournalPage_s> page;              // +0x1EC
  uint8_t linkAid[8];                   // +0x1F0 the asset the entry links to, 0 for none
  char linkName[kJournalLinkNameSize];  // +0x1F8
};

// JournalHowTo (scene 51, 484 bytes): a how to page.
struct JournalHowTo_s {
  uiXuiScenePinata_s base;   // +0x000
  Ptr<JournalPage_s> page;   // +0x1D8
  uiXuiHandle titleText;     // +0x1DC text_EntryID
  uiXuiHandle infoText;      // +0x1E0 text_Info
};

// JournalBorder (scene 124, 580 bytes): the border the journal opens in, holding the scene's time still.
struct JournalBorder_s {
  uiBorder_s border;        // +0x000
  float oldTimeScale;       // +0x23C the scene's time scale to give back
  int32_t exiting;          // +0x240 on its way out
};

// JournalNavigation (scene 66, 484 bytes): the journal's previous and next page buttons.
struct JournalNavigation_s {
  uiXuiScenePinata_s base;   // +0x000
  uiXuiHandle prevButton;    // +0x1D8 button_Prev
  uiXuiHandle nextButton;    // +0x1DC button_Next
  uint32_t owner;            // +0x1E0 the id of the scene told of a press, -1 for none
};

// A box of the space page: its state (a tag, 1 for empty) and its element.
struct JournalSpaceBox_s {
  int32_t state;
  uiXuiHandle handle;
};

// An icon of the space page: a tag and its open icon texture.
struct JournalSpaceIcon_s {
  int32_t tag;
  Ptr<void> unit;
};

// JournalSpace (scene 61, 1376 bytes): a grid of 100 boxes showing how the garden's surface or space is used.
inline constexpr uint32_t kJournalSpaceBoxes = 100;
inline constexpr uint32_t kJournalSpaceTextures = 14;
inline constexpr int32_t kJournalSpaceFirstState = 664;
struct JournalSpace_s {
  uiXuiScenePinata_s base;                          // +0x000
  JournalSpaceBox_s boxes[kJournalSpaceBoxes];      // +0x1D8 box_0 to box_99
  uiXuiHandle list;                                 // +0x4F8 list_Options
  uiXuiHandle cursorButton;                         // +0x4FC button_Cursor
  uiXuiHandle infoText;                             // +0x500 text_Info
  Ptr<JournalCursor_s> cursor;                      // +0x504
  Ptr<JournalPage_s> page;                          // +0x508
  int32_t focused;                                  // +0x50C the page's focus as last seen
  Ptr<void> blankTexture;                           // +0x510 gardenspace_blanktex
  Ptr<void> textures[kJournalSpaceTextures];        // +0x514 a texture per surface state, from 664
  ds::dsList2_s icons;                              // +0x54C JournalSpaceIcon_s
};

// JournalSpaceList (100 bytes): the space page's two options.
struct JournalSpaceList_s {
  uiXuiHyperList_s hyper;   // +0x00
};

// JournalUnlockedImagesList (112 bytes): two of the unlocked images.
struct JournalUnlockedImagesList_s {
  uiXuiHyperList_s hyper;        // +0x00
  Ptr<ds::dsList2_s> images;     // +0x64 the shared unlocked images
  uint32_t first;                // +0x68 the first image it shows
  int32_t shown;                 // +0x6C how many it shows (2 at most)
};

// An unlocked image of the shared list: seen on a page already, and its index in the image book.
struct JournalUnlockedImage_s {
  int32_t seen;
  int32_t index;
};

// JournalUnlockedImages (scene 69, 548 bytes): the unlocked images, four to a page in two lists.
inline constexpr uint32_t kJournalImagesLists = 2;
inline constexpr uint32_t kJournalImagesPerPage = 4;
struct JournalUnlockedImages_s {
  uiXuiScenePinata_s base;                       // +0x000
  uiXuiHandle lists[kJournalImagesLists];        // +0x1D8 list_Entries1, list_Entries2
  uiXuiHandle cursorButton;                      // +0x1E0 button_Cursor
  uiXuiHandle prevButton;                        // +0x1E4 backButton
  uiXuiHandle nextButton;                        // +0x1E8 forwardButton
  Ptr<JournalPage_s> page;                       // +0x1EC
  int32_t focused;                               // +0x1F0
  Ptr<JournalCursor_s> cursor;                   // +0x1F4
  uint32_t currentList;                          // +0x1F8 the list with the focus
  int32_t selection;                             // +0x1FC
  int32_t leaving;                               // +0x200 an action leaves the page
  int32_t state;                                 // +0x204 1 build, 2 mark new, 3 browse, 4 open, 5 showing, 6 closed
  uint32_t imageScene;                           // +0x208 the open image scene's id, -1 once it closed
  int32_t pendingImage;                          // +0x20C what the image scene picked
  Ptr<void> image;                               // +0x210 the open image
  Ptr<void> thumbs[kJournalImagesPerPage];       // +0x214 the open thumbnails, one per place
};

// JournalVillageGossip (scene 53, 500 bytes): the conversations heard (or the player log's), with their text.
struct JournalVillageGossip_s {
  uiXuiScenePinata_s base;       // +0x000
  uiXuiHandle text;              // +0x1D8 text_Gossip
  uiXuiHandle list;              // +0x1DC list_Gossip
  uiXuiHandle cursorButton;      // +0x1E0 button_Cursor
  Ptr<JournalCursor_s> cursor;   // +0x1E4
  Ptr<JournalPage_s> page;       // +0x1E8
  int32_t active;                // +0x1EC
  int32_t log;                   // +0x1F0 the player log rather than the gossip
};

// JournalVillageGossipList (128 bytes): the conversations, newest first.
struct JournalVillageGossipList_s {
  uiXuiHyperList_s hyper;        // +0x00
  ds::dsList2_s conversations;   // +0x64 player::playerConversationsItem_s (game/player/player_types.h)
  int32_t count;                 // +0x78
  int32_t log;                   // +0x7C
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(JournalPage_s) == 60 && sizeof(JournalEntryInit_s) == 12 && sizeof(JournalPageInit_s) == 16);
static_assert(sizeof(JournalPageFuncs_s) == 160);
static_assert(sizeof(JournalEntry_s) == 556 && offsetof(JournalEntry_s, cursor) == 528 && offsetof(JournalEntry_s, variants) == 544);
static_assert(sizeof(JournalEntryOptionList_s) == 136 && offsetof(JournalEntryOptionList_s, textAsset) == 120);
static_assert(sizeof(JournalEntry2_s) == 632 && offsetof(JournalEntry2_s, linkName) == 504);
static_assert(sizeof(JournalHowTo_s) == 484 && sizeof(JournalBorder_s) == 580 && sizeof(JournalNavigation_s) == 484);
static_assert(sizeof(JournalSpace_s) == 1376 && offsetof(JournalSpace_s, list) == 1272 && offsetof(JournalSpace_s, textures) == 1300);
static_assert(sizeof(JournalUnlockedImagesList_s) == 112 && sizeof(JournalUnlockedImages_s) == 548 && offsetof(JournalUnlockedImages_s, thumbs) == 532);
static_assert(sizeof(JournalVillageGossip_s) == 500 && sizeof(JournalVillageGossipList_s) == 128);
#endif

}  // namespace detip::native::ui
