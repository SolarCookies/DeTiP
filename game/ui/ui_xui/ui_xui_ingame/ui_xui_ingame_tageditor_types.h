#pragma once

// ui_xui_ingame_tageditor, native: the tag (label) editor's structures (stage 1 ui_xui_ingame_tageditor.cpp and the
// tag editor list helpers of ui_xui_ingame_time.cpp): the items of its bars (button lists, texture lists and the tag
// colours), the bars that scroll them, and the TagEditor_MainMenu scene. Fields keep the guest's order; the sizes are
// asserted in 32 bit mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/scene/scene_sfx_unit_types.h"
#include "game/support/support_pinata_label_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::ui {

struct JournalCursor_s;  // the cursor the highlight moves with (ui_xui_ingame_journal)

// ---------------------------------------------------------------------------------------------------------------------
// The items of the bars
// ---------------------------------------------------------------------------------------------------------------------

struct uiTagEditorItem_s;

// The virtual functions every item of a bar has (the button list's table 0x8215A20C has the first three, the texture
// list's 0x8215A218 and the tag colour's 0x8215A228 add or share them): drawn into a rect of the bar's texture with the
// label being edited, the label workspace and an alpha; its name (the button's, null for the others); whether it can be
// selected; and the texture list's deleting destructor.
using uiTagEditorItemDrawFunc = void (*)(uiTagEditorItem_s* self, const support::supportPinataLabelRect_s* rect, support::supportPinataLabel_s* label, support::supportPinataLabelWorkspace_s* workspace, float alpha);
using uiTagEditorItemNameFunc = const char16_t* (*)(uiTagEditorItem_s* self);
using uiTagEditorItemUsableFunc = uint32_t (*)(uiTagEditorItem_s* self);
using uiTagEditorItemDeletingDestructorFunc = uiTagEditorItem_s* (*)(uiTagEditorItem_s* self, uint32_t flags);
struct uiTagEditorItemFuncs_s {
  Fn<uiTagEditorItemDrawFunc> draw;                               // +0x00
  Fn<uiTagEditorItemNameFunc> getName;                            // +0x04
  Fn<uiTagEditorItemUsableFunc> isUsable;                         // +0x08
  Fn<uiTagEditorItemDeletingDestructorFunc> deletingDestructor;   // +0x0C the texture list's only
};

// What every item starts with: its table.
struct uiTagEditorItem_s {
  Ptr<const uiTagEditorItemFuncs_s> vtable;
};

// TagEditor_ButtonList (1052 bytes on the guest): a button of the button and shape bars, drawn as two textures (each
// over three quarters of its rect), one texture, or the label's element it edits; its name from the loc text.
inline constexpr uint32_t kTagEditorButtonNameChars = 512;
struct uiTagEditorButtonList_s {
  uiTagEditorItem_s item;                       // +0x00
  uint32_t index;                               // +0x04 the button bar's button (0 random colours, 1 custom, 2 random shape)
  uint32_t element;                             // +0x08 the label element it edits (kLabelElement*)
  Ptr<db::dbTexture_s> texture0;                // +0x0C null for an element button
  Ptr<db::dbTexture_s> texture1;                // +0x10
  float alpha0;                                 // +0x14
  float alpha1;                                 // +0x18
  char16_t name[kTagEditorButtonNameChars];     // +0x1C
};

// TagEditor_TextureList (164 bytes on the guest): one texture a label element can take, opened while it is near the
// selection of a bar and closed again when it scrolls away.
inline constexpr uint32_t kTagEditorTextureNameSize = 128;
struct uiTagEditorTextureList_s {
  uiTagEditorItem_s item;                       // +0x00
  int32_t id;                                   // +0x04 its number in the element's list, from 1
  uint32_t element;                             // +0x08 the label element (kLabelElement*)
  char name[kTagEditorTextureNameSize];         // +0x0C the texture's aid name
  Ptr<db::dbTexture_s> texture;                 // +0x8C the open texture, null when closed
  int32_t loading;                              // +0x90 an asynchronous open is under way
  int32_t wanted;                               // +0x94
  int32_t inUse;                                // +0x98 a bar of the menu holds it as the label's choice
  int32_t shouldColourise;                      // +0x9C drawn tinted with the label's colours
  uint32_t usable;                              // +0xA0 what CheckRequirements answered (its table's slot 8)
};

// A tag colour of the colour bars (12 bytes on the guest, table 0x8215A228; made by the label workspace): its index and
// its colour (0xRRGGBB00).
struct uiTagEditorTagColour_s {
  uiTagEditorItem_s item;                       // +0x00
  int32_t index;                                // +0x04
  uint32_t colour;                              // +0x08
};

// ---------------------------------------------------------------------------------------------------------------------
// The bars
// ---------------------------------------------------------------------------------------------------------------------

struct uiTagEditorBar_s;

// A bar's one virtual function (the bars' table 0x8215A204, the colour picker's 0x8215A208): the entry at an index
// selected (the picker opens the textures around it, now or asynchronously).
using uiTagEditorBarSelectFunc = void (*)(uiTagEditorBar_s* bar, uint32_t index, uint32_t now);
struct uiTagEditorBarFuncs_s {
  Fn<uiTagEditorBarSelectFunc> select;  // +0x00
};

// A bar (72 bytes on the guest): a row of items drawn into a texture around the selected one, scrolled by speed and
// offset; its list holds Ptr<uiTagEditorItem_s> blocks.
struct uiTagEditorBar_s {
  Ptr<const uiTagEditorBarFuncs_s> vtable;                    // +0x00
  Ptr<db::dbTexture_s> texture;                               // +0x04 the texture it draws into
  int32_t itemWidth;                                          // +0x08
  int32_t itemGap;                                            // +0x0C
  Ptr<ds::dsList2_s> list;                                    // +0x10 its items, null for the picker until it opens
  int32_t index;                                              // +0x14 the selected entry, -1 for none
  int32_t changed;                                            // +0x18 the selection changed this tick
  Ptr<Ptr<uiTagEditorItem_s>> selected;                       // +0x1C the selected entry's block of the list
  float acceleration;                                         // +0x20
  float topSpeed;                                             // +0x24
  float speed;                                                // +0x28
  float offset;                                               // +0x2C a whole item each way moves the selection
  float unknown_30;                                           // +0x30 1
  int32_t direction;                                          // +0x34 the scroll's way: -1, 0 or 1
  int32_t stopAtNext;                                         // +0x38 the scroll stops at the next item (a key went up)
  Ptr<support::supportPinataLabel_s> label;                   // +0x3C
  Ptr<support::supportPinataLabelWorkspace_s> workspace;      // +0x40
  int32_t dirty;                                              // +0x44 drawn again
};

// ---------------------------------------------------------------------------------------------------------------------
// TagEditor_MainMenu (scene 27)
// ---------------------------------------------------------------------------------------------------------------------

inline constexpr uint32_t kTagEditorBarLists = 3;
inline constexpr uint32_t kTagEditorCueSize = 128;

// A bar's texture and the renderer's texture behind it (supportPinataLabelCreateTexture's two outputs).
struct uiTagEditorBarTexture_s {
  db::dbTexture_s texture;
  render::TextureId d3dTexture;
};

// TagEditor_MainMenu (912 bytes on the guest).
struct uiTagEditorMainMenu_s {
  uiXuiScenePinata_s scene;
  uiXuiHandle cursor;                                         // +0x1D8 "cursor"
  uiXuiHandle previewImage;                                   // +0x1DC "previewimage"
  uiXuiHandle buttonBarImage;                                 // +0x1E0 "buttonbar"
  uiXuiHandle primaryBarImage;                                // +0x1E4 "primarycolourbar"
  uiXuiHandle secondaryBarImage;                              // +0x1E8 "secondarycolourbar"
  uiXuiHandle buttonBarHighlight;                             // +0x1EC "buttonbarhighlight"
  uiXuiHandle primaryHighlight;                               // +0x1F0 "primarycolourbarhighlight"
  uiXuiHandle secondaryHighlight;                             // +0x1F4 "secondarycolourbarhighlight"
  uiXuiHandle upButton;                                       // +0x1F8 "upbutton"
  uiXuiHandle downButton;                                     // +0x1FC "downbutton"
  uiXuiHandle leftButton;                                     // +0x200 "leftbutton"
  uiXuiHandle rightButton;                                    // +0x204 "rightbutton"
  uiXuiHandle selectionTitle;                                 // +0x208 "selectiontitle"
  uiXuiHandle inputHandler;                                   // +0x20C "inputhandler"
  Ptr<support::supportPinataLabel_s> label;                   // +0x210 the tag being edited
  Ptr<support::supportPinataLabelWorkspace_s> workspace;      // +0x214 the garden's label workspace
  Ptr<JournalCursor_s> cursorObject;                          // +0x218 the cursor the highlight moves with
  uiTagEditorBarTexture_s barTextures[kTagEditorBarLists];    // +0x21C the button bar's and the two colour bars'
  Ptr<uiTagEditorBar_s> buttonBar;                            // +0x27C
  Ptr<uiTagEditorBar_s> shapeBar;                             // +0x280
  Ptr<uiTagEditorBar_s> pickerBar;                            // +0x284 the colour picker: an element's textures
  Ptr<uiTagEditorBar_s> primaryBar;                           // +0x288
  Ptr<uiTagEditorBar_s> secondaryBar;                         // +0x28C
  Ptr<uiTagEditorBar_s> activeBar;                            // +0x290 the bar of the upper row
  Ptr<uiTagEditorBar_s> cursorBar;                            // +0x294 the bar the cursor is on
  Ptr<uiTagEditorBar_s> shownBar;                             // +0x298 the bar the label was last updated from
  Ptr<uiTagEditorTextureList_s> barLists[kTagEditorBarLists]; // +0x29C the label's texture of each element
  int32_t labelChanged;                                       // +0x2A8 the label differs from the player's (5 at init)
  int32_t onPicker;                                           // +0x2AC the active bar is the picker
  int32_t refreshImages;                                      // +0x2B0 the bar images get their textures again
  int32_t helpLineDone;                                       // +0x2B4 the help line asked to stay (else it leaves)
  char cue[kTagEditorCueSize];                                // +0x2B8 the pause cue's name
  scene::sceneSfxUnit_s sfxUnit;                              // +0x338 the pause cue's sound
  int32_t helpLine;                                           // +0x38C the help line's event, -1 for none
};

// ---------------------------------------------------------------------------------------------------------------------
// BinaryReader (its destructors sit among the tag editor's)
// ---------------------------------------------------------------------------------------------------------------------

// BinaryReader: its table (0x8209EDC0, the one slot its deleting destructor) is all the link here shows of it.
struct BinaryReader_s;
using BinaryReaderDeletingDestructorFunc = BinaryReader_s* (*)(BinaryReader_s* self, uint32_t flags);
struct BinaryReaderFuncs_s {
  Fn<BinaryReaderDeletingDestructorFunc> deletingDestructor;
};
struct BinaryReader_s {
  Ptr<const BinaryReaderFuncs_s> vtable;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiTagEditorItemFuncs_s) == 16 && sizeof(uiTagEditorBarFuncs_s) == 4);
static_assert(sizeof(uiTagEditorButtonList_s) == 1052 && sizeof(uiTagEditorTextureList_s) == 164 && sizeof(uiTagEditorTagColour_s) == 12);
static_assert(offsetof(uiTagEditorTextureList_s, texture) == 140 && offsetof(uiTagEditorTextureList_s, usable) == 160);
static_assert(sizeof(uiTagEditorBar_s) == 72 && offsetof(uiTagEditorBar_s, selected) == 28 && offsetof(uiTagEditorBar_s, label) == 60);
static_assert(sizeof(uiTagEditorBarTexture_s) == 32);
static_assert(sizeof(uiTagEditorMainMenu_s) == 912 && offsetof(uiTagEditorMainMenu_s, label) == 528 && offsetof(uiTagEditorMainMenu_s, barTextures) == 540);
static_assert(offsetof(uiTagEditorMainMenu_s, buttonBar) == 636 && offsetof(uiTagEditorMainMenu_s, barLists) == 668 && offsetof(uiTagEditorMainMenu_s, labelChanged) == 680);
static_assert(offsetof(uiTagEditorMainMenu_s, cue) == 696 && offsetof(uiTagEditorMainMenu_s, sfxUnit) == 824 && offsetof(uiTagEditorMainMenu_s, helpLine) == 908);
#endif

}  // namespace detip::native::ui
