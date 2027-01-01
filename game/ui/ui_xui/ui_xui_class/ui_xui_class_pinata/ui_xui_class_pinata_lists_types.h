#pragma once

// ui_xui_class_pinata_lists, native: the structs of the game's pinata list classes (stage 1
// game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/): the html text the lists show (XuiHTMLText), the hyper list and its
// units, the requirements list and its units, the accessories, competition and gamer tag lists, and the award lists.
// Same names, fields and order as stage 1; offsets in the comments are the guest's.
//
// Every list here is an XuiClassList_c (uiXuiList_s) underneath; its vtable extends XuiClassList_c's 22 slots
// (uiXuiListFuncs_s), each extended table starting with the one it extends.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"
#include "game/support/support_pinata_label_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_types.h"

namespace detip::native::ui {

// ---------------------------------------------------------------------------------------------------------------------
// XuiHTMLText (4124 bytes on the guest): the html a text element shows, with the icon glyphs it substituted.

inline constexpr uint32_t kHtmlTextChars = 2048;

struct uiXuiHtmlText_s {
  char16_t html[kHtmlTextChars];  // +0x0000
  ds::dsList2_s glyphs;           // +0x1000 the glyphs of its icon tokens, a uint16_t each
  uiXuiHandle element;            // +0x1014 the element showing it; its textures stay cached while it has one
  Ptr<char16_t> source;           // +0x1018 a copy of the text it was expanded from
};

// An icon glyph in use (12 bytes, the entries of g_uiTextIconList at 0x83DC25FC): the glyph, its open texture and how
// many html texts use it.
struct uiTextIcon_s {
  uint16_t glyph;     // +0x00
  uint8_t unknown_02[2];
  Ptr<void> texture;  // +0x04 the open texture unit's data
  uint32_t uses;      // +0x08
};

// XUIMessageSetSourceText's data (40 bytes): the item and its data index, whether the text is the item's and the text
// (a string, or an html text).
struct uiXuiSetSourceText_s {
  int32_t item;            // +0x00
  int32_t index;           // +0x04
  uint32_t isItemData;     // +0x08
  Ptr<const void> text;    // +0x0C
  uint8_t unknown_10[24];
};

// ---------------------------------------------------------------------------------------------------------------------
// XuiClassPinataHyperList_c (100 bytes): a list whose items each carry a unit of up to four links to game objects.

// A link of a unit (20 bytes): what it opens (its kind and data), the game id of the object, and whether it shows.
struct uiXuiHyperListLink_s {
  int32_t kind;                    // +0x00 0 none, 1 a tag, 13 a player's animal, 14 a player
  int32_t data;                    // +0x04 the tag
  obj::gameIdComplete_s gameId;    // +0x08 empty: id 0, key 0xFF
  uint8_t unknown_0E[2];
  uint32_t shown;                  // +0x10
};

// The unit's own word: what the list keeps for the item (an award's tag, a journal option).
union uiXuiHyperListData_u {
  uint32_t word;
  Ptr<void> pointer;
};

// A hyper list unit (176 bytes), one per item: its visual, its state for the list's tick and render, its links and the
// one selected.
inline constexpr uint32_t kHyperListVisualChars = 32;
inline constexpr uint32_t kHyperListLinks = 4;
struct uiXuiHyperListUnit_s {
  char16_t visual[kHyperListVisualChars];       // +0x00 the item's visual, empty for the list's own
  uint32_t dirty;                               // +0x40 the render brings the item's control up to date
  uint32_t selectionChanged;                    // +0x44 the item became the selection; the tick tells the list
  uint32_t selectionShown;                      // +0x48
  uiXuiHyperListLink_s links[kHyperListLinks];  // +0x4C
  uint32_t linkCount;                           // +0x9C
  uint32_t selected;                            // +0xA0 the current link
  uiXuiHyperListData_u data;                    // +0xA4
  uint32_t markerShown;                         // +0xA8 the visual's link_Top marker shows
  float scale;                                  // +0xAC the scale of the item's control
};

// What the list tells its owner when the selected link changes: the list's element, the selected item and its unit,
// the link's position on screen, its size and its angle.
using uiXuiHyperListSelectionFunc = void (*)(uiXuiHandle element, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);

inline constexpr uint32_t kHyperListEntryNameChars = 32;
struct uiXuiHyperList_s {
  uiXuiList_s list;                                    // +0x00
  Fn<uiXuiHyperListSelectionFunc> selectionChanged;    // +0x1C null for none
  char16_t entryName[kHyperListEntryNameChars];        // +0x20 the visual its items use
  uint32_t tickWhileTransitioning;                     // +0x60 the tick tells selection changes while the scene moves
};

// The hyper list's vtable (vtbl_XuiClassPinataHyperList_c 0x8214B3F0): XuiClassList_c's and the unit's fill (+0x58,
// nonzero when it filled the unit) and kill (+0x5C).
using uiXuiHyperListInitUnitFunc = uint32_t (*)(void* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index);
using uiXuiHyperListKillUnitFunc = void (*)(void* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index);
struct uiXuiHyperListFuncs_s {
  uiXuiListFuncs_s list;                                // +0x00
  Fn<uiXuiHyperListInitUnitFunc> initHyperListUnit;     // +0x58
  Fn<uiXuiHyperListKillUnitFunc> killHyperListUnit;     // +0x5C
};

// ---------------------------------------------------------------------------------------------------------------------
// XuiClassPinataReqsList_c (160 bytes): the hyper list of a requirement's units.

// A requirements list unit (584 bytes): its text, what it links to, its icon and kind, a player's label and animal, its
// progress and how it shows.
inline constexpr uint32_t kReqsListTextChars = 260;
inline constexpr int32_t kReqsListNoTag = 1;
struct uiXuiReqsListUnit_s {
  char16_t text[kReqsListTextChars];               // +0x000
  int32_t link;                                    // +0x208 the tag it links to, 1 for none
  uint32_t unknown_20C;
  uint8_t icon[8];                                 // +0x210 assetId_s
  int32_t kind;                                    // +0x218 0 none, 1 a tag, 13 a player's animal, 14 a player, 16 a manual entry
  support::supportPinataLabelRawData_s label;      // +0x21C a player's label
  obj::gameIdComplete_s gameId;                    // +0x226 a player's animal
  uint32_t progress;                               // +0x22C how far it is, or a player's score
  uint32_t target;                                 // +0x230
  int32_t met;                                     // +0x234
  int32_t notFirst;                                // +0x238 an alternative ("or") to the unit before
  int32_t placeholder;                             // +0x23C the "? ? ?" unit standing for the requirements not known yet
  int32_t hasProgress;                             // +0x240
  uint32_t unknown_244;
};

struct uiXuiReqsList_s {
  uiXuiHyperList_s hyper;   // +0x00 its entryName is the units' visual
  ds::dsList2_s units;      // +0x64 uiXuiReqsListUnit_s
  int32_t unitCount;        // +0x78 the units the list was told of
  int32_t metCount;         // +0x7C
  int32_t alternativeCount; // +0x80
  uint32_t mode;            // +0x84 the requirement index parsed
  Ptr<void> miscTexts;      // +0x88 the open "miscReqText" asset
  uint32_t unknown_8C;
  uint8_t textAid[8];       // +0x90 assetId_s the units' texts come from, 0 for the animal's own
  uint32_t competition;     // +0x98 the competition's visuals instead of the journal's
  uint32_t unknown_9C;
};

// ---------------------------------------------------------------------------------------------------------------------
// XuiClassPinataAccessoriesList: the hyper list of a pinata's accessories.

// An accessory shown: its tag and its value.
struct uiXuiAccessoriesListEntry_s {
  int32_t tag;     // +0
  int32_t value;   // +4
};

struct uiXuiAccessoriesList_s {
  uiXuiHyperList_s hyper;    // +0x00
  ds::dsList2_s accessories; // +0x64 uiXuiAccessoriesListEntry_s blocks
  uint32_t count;            // +0x78
};

// ---------------------------------------------------------------------------------------------------------------------
// XuiClassPinataCompetitionList and XuiClassPinataGamertagList (52 bytes): an XuiClassList_c over a list of blocks.

struct uiXuiBlockList_s {
  uiXuiList_s list;          // +0x00
  ds::dsList2_s entries;     // +0x1C
  uint32_t count;            // +0x30
};

// A competition entry (36 bytes): its name.
inline constexpr uint32_t kCompetitionListNameChars = 16;
struct uiXuiCompetitionListEntry_s {
  uint32_t unknown_00;
  char16_t name[kCompetitionListNameChars];   // +0x04
};

// A gamer tag entry (48 bytes): the xuid, the gamer tag, and whether it is the signed in user's own.
inline constexpr uint32_t kGamertagListChars = 16;
struct uiXuiGamertagListEntry_s {
  uint64_t xuid;                           // +0x00
  char16_t gamertag[kGamertagListChars];   // +0x08
  uint32_t isUser;                         // +0x28
  uint32_t unknown_2C;
};

// ---------------------------------------------------------------------------------------------------------------------
// AwardList (644 bytes): the journal's award lists (animals, plants, tools): rows of the shared award entries, an icon
// column per award and the textures they show.

// An award entry (136 bytes): the tag, its name and its order key.
inline constexpr uint32_t kAwardEntryNameChars = 64;
struct uiAwardListEntry_s {
  int32_t tag;                              // +0x00
  char16_t name[kAwardEntryNameChars];      // +0x04
  uint32_t level;                           // +0x84 the order the list sorts by
};

inline constexpr uint32_t kAwardListPathChars = 260;
struct uiAwardList_s {
  uiXuiHyperList_s hyper;                   // +0x000
  Ptr<ds::dsList2_s> entries;               // +0x064 the shared entries (uiAwardListEntry_s)
  int32_t firstRow;                         // +0x068
  int32_t rowCount;                         // +0x06C
  Ptr<ds::dsList2_s> columnTextures;        // +0x070 the open texture of each column (a Ptr<void> each)
  Ptr<ds::dsList2_s> columnPaths;           // +0x074 the texture url of each column (kAwardListPathChars each)
  Ptr<void> crossTexture;                   // +0x078 the open "crossIcon" texture
  char16_t crossPath[kAwardListPathChars];  // +0x07C its url
};

// The award list's vtable (vtbl_AwardList 0x8214AA60): the hyper list's, then the list's fill (+0x60), sort (+0x64),
// whether a column can be earned for a tag (+0x68), whether it was (+0x6C), the column count (+0x70) and the asset
// name of a column's icon (+0x74).
using uiAwardListVoidFunc = void (*)(void* self);
using uiAwardListColumnFunc = uint32_t (*)(void* self, int32_t tag, uint32_t column);
using uiAwardListCountFunc = uint32_t (*)(void* self);
using uiAwardListIconFunc = const char* (*)(void* self, uint32_t column);
struct uiAwardListFuncs_s {
  uiXuiHyperListFuncs_s hyper;                     // +0x00
  Fn<uiAwardListVoidFunc> fillList;                // +0x60
  Fn<uiAwardListVoidFunc> sortList;                // +0x64
  Fn<uiAwardListColumnFunc> getCanDoColumn;        // +0x68
  Fn<uiAwardListColumnFunc> getColumnEnabled;      // +0x6C
  Fn<uiAwardListCountFunc> getColumnCount;         // +0x70
  Fn<uiAwardListIconFunc> getColumnIcon;           // +0x74
};

static_assert(sizeof(uiXuiHyperListLink_s) == 20 && offsetof(uiXuiHyperListLink_s, shown) == 16);
static_assert(sizeof(uiXuiReqsListUnit_s) == 584 && offsetof(uiXuiReqsListUnit_s, gameId) == 550 && offsetof(uiXuiReqsListUnit_s, hasProgress) == 576);
static_assert(sizeof(uiXuiCompetitionListEntry_s) == 36 && sizeof(uiXuiGamertagListEntry_s) == 48 && sizeof(uiAwardListEntry_s) == 136);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiXuiHtmlText_s) == 4124 && sizeof(uiTextIcon_s) == 12 && sizeof(uiXuiSetSourceText_s) == 40);
static_assert(sizeof(uiXuiHyperListUnit_s) == 176 && offsetof(uiXuiHyperListUnit_s, linkCount) == 156 && offsetof(uiXuiHyperListUnit_s, scale) == 172);
static_assert(sizeof(uiXuiHyperList_s) == 100 && sizeof(uiXuiHyperListFuncs_s) == 96);
static_assert(sizeof(uiXuiReqsList_s) == 160 && offsetof(uiXuiReqsList_s, miscTexts) == 136 && offsetof(uiXuiReqsList_s, competition) == 152);
static_assert(sizeof(uiXuiAccessoriesList_s) == 124 && sizeof(uiXuiBlockList_s) == 52);
static_assert(sizeof(uiAwardList_s) == 644 && offsetof(uiAwardList_s, crossPath) == 124 && sizeof(uiAwardListFuncs_s) == 120);
#endif

}  // namespace detip::native::ui
