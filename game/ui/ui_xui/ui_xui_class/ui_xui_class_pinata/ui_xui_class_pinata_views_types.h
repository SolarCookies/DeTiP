#pragma once

// ui_xui_class_pinata views, native: the instances of the Viva Pinata element classes that show things rather than list
// them (stage 1 game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/): the experience bar's beads and wedges, the gamer
// picture and gamer tag plates, the scrolly list scene and the avatar viewer. The same names, fields and order as
// stage 1; offsets in the comments are the guest's, and in the 32 bit check mode the sizes are the guest's.
//
// Each class's vtable is an arena object of Fn slots built on first use (its <Class>GetFuncs function, native only and
// unmarked). The element classes with three slots use uiXuiElementFuncs_s, the scrolly list a scene table made with
// uiXuiSceneFuncsDerive, the avatar viewer its own seven slot table.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/asset/asset_types.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_body_types.h"
#include "game/support/support_pinata_world_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_types.h"
#include "render/render_types.h"

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::gpu {
struct D3DDevice;
}  // namespace detip::native::gpu

namespace detip::native::scene {
struct sceneObjDrawView_s;  // the captured render state a draw reads
}  // namespace detip::native::scene

namespace detip::native::stats {
struct statsManagerUnit_s;
}  // namespace detip::native::stats

namespace detip::native::ui {

// ---------------------------------------------------------------------------------------------------------------------
// The experience bar's beads and wedges (64 bytes each). The layouts are the ones the ingame experience bar's stand ins
// have (ui_xui_ingame_experiencebar_pending.h), field for field, so the two become one at consolidation.
// ---------------------------------------------------------------------------------------------------------------------

// What a wedge tells its user when it is done filling (1) or emptying (0), and what a wedge's flash and a bead's
// animations tell theirs when they end.
using ExperienceBarFillFunc = void (*)(void* user, uint32_t filled);
using ExperienceBarDoneFunc = void (*)(void* user);

// ExperienceBarWedge (vtbl_ExperienceBarWedge 0x8214AC0C).
struct ExperienceBarWedge_s {
  uiXuiElementImpl_s impl;              // +0x00
  int32_t state;                        // +0x08
  Fn<ExperienceBarFillFunc> filled;     // +0x0C
  Ptr<void> filledUser;                 // +0x10
  Fn<ExperienceBarDoneFunc> flashed;    // +0x14
  Ptr<void> flashedUser;                // +0x18
  int32_t wantedSubstate;               // +0x1C asked for while it could not show, 5 for none
  uiXuiHandle particle;                 // +0x20
  ml::mlVec start;                      // +0x24 the particle's flight
  ml::mlVec end;                        // +0x30
  float flightTime;                     // +0x3C
};

// ExperienceBarBead (vtbl_ExperienceBarBead 0x8214AB6C).
struct ExperienceBarBead_s {
  uiXuiElementImpl_s impl;              // +0x00
  int32_t state;                        // +0x08 1 appearing, 2 popping
  Fn<ExperienceBarDoneFunc> appeared;   // +0x0C
  Ptr<void> appearedUser;               // +0x10
  Fn<ExperienceBarDoneFunc> popped;     // +0x14
  Ptr<void> poppedUser;                 // +0x18
  int32_t spinning;                     // +0x1C it turns towards targetAngle (the bar's tick)
  float targetAngle;                    // +0x20
  float angle;                          // +0x24 its angle on the bar's circle
  float turn;                           // +0x28 its own turn
  float radius;                         // +0x2C
  ml::mlVec centre;                     // +0x30
  int32_t pendingState;                 // +0x3C a state waiting for the front buffer, 3 for none
};

// ---------------------------------------------------------------------------------------------------------------------
// The gamer picture and the gamer tag plate
// ---------------------------------------------------------------------------------------------------------------------

// XuiClassPinataGamerPic (vtbl_XuiClassPinataGamerPic 0x8214AC24, 52 bytes): a player's gamer picture.
struct uiXuiGamerPic_s {
  uiXuiElementImpl_s impl;              // +0x00
  Ptr<uiXuiSystem_s> system;            // +0x08
  uiXuiHandle brush;                    // +0x0C the picture's brush (HXUIBRUSH), handed out as its source image
  render::TextureId texture;            // +0x10 the picture's texture
  uint8_t unknown_14[16];
  uint32_t unknown_24;                  // +0x24
  uint32_t unknown_28;                  // +0x28
  uiXuiHandle tool;                     // +0x2C the tool icon of its visual
  uint8_t user;                         // +0x30 255 for none
  uint8_t unknown_31[3];
};

// XuiClassPinataGamerTag (vtbl_XuiClassPinataGamerTag 0x8214AD60, 48 bytes): a player's gamer tag plate.
struct uiXuiGamerTag_s {
  uiXuiElementImpl_s impl;              // +0x00
  uiXuiHandle rankText;                 // +0x08 "rank"
  uiXuiHandle microphone;               // +0x0C "microphone"
  uiXuiHandle soundwaves;               // +0x10 "soundwaves"
  uiXuiHandle privateChat;              // +0x14 "privatechat"
  uiXuiHandle couch;                    // +0x18 "couch"
  uiXuiHandle muted;                    // +0x1C "muted"
  uiXuiHandle rankSlide;                // +0x20 "rank_slide"
  int8_t user;                          // +0x24 the user it shows, -1 for none
  uint8_t unknown_25[3];
  uint32_t toolState;                   // +0x28 0 none, 1 limited, 2 the tool
  uint32_t hideRank;                    // +0x2C set in the lobby (scene 106)
};

// ---------------------------------------------------------------------------------------------------------------------
// The scrolly list (XuiClassPinataScrollyList, vtbl_XuiClassPinataScrollyList 0x8214B948, 624 bytes): a pinata scene
// with a rack of image triples that scroll through its entries.
// ---------------------------------------------------------------------------------------------------------------------

struct uiXuiScrollyList_s;

// What the list's owner is told: each step of the list (the list, the selection, the step's frames, the entry's
// repeat word and data, where it answers whether navigation is allowed, and the frames as a float), the select, back
// and exit presses (kind 1, 2 or 3; 0 keeps the scene open) and a select button press.
using uiXuiScrollyListNavigateFunc = uint32_t (*)(uiXuiScrollyList_s* list, uint32_t selection, uint32_t frames, uint32_t repeat, void* data, uint32_t* answer, float framesF);
using uiXuiScrollyListFinishedFunc = uint32_t (*)(uint32_t kind, uint32_t selection, void* data);
using uiXuiScrollyListSelectFunc = uint32_t (*)(uint32_t selection, void* data);

// The block the list's scene is made with (its init data, 28 bytes).
struct uiXuiScrollyListInit_s {
  Fn<uiXuiScrollyListNavigateFunc> navigate;  // +0x00
  Fn<uiXuiScrollyListFinishedFunc> finished;  // +0x04
  Fn<uiXuiScrollyListSelectFunc> select;      // +0x08
  uint32_t takesFocus;                        // +0x0C the scene's
  uint32_t arrowKeys;                         // +0x10 the arrows get their own visuals and the dpad keys
  uint32_t showLabel;                         // +0x14 the price label shown
  uint32_t pressable;                         // +0x18 steps on presses while held (OnPressing), else on presses
};

// One image triple of the rack (12 bytes): the image elements of an item.
inline constexpr uint32_t kScrollyListImages = 3;
struct uiXuiScrollyListImages_s {
  uiXuiHandle images[kScrollyListImages];
};

// An entry of the list (152 bytes).
inline constexpr uint32_t kScrollyListNameSize = 64;
struct uiXuiScrollyListItem_s {
  char16_t name[kScrollyListNameSize];        // +0x00 shown in the html text when selected
  Ptr<const void> images[kScrollyListImages]; // +0x80 the textures of its triple
  Ptr<void> data;                             // +0x8C handed to the callbacks
  uint32_t repeat;                            // +0x90 a step landing on it goes on
  int32_t label;                              // +0x94 the number its label shows
};

// The timeline's named frames the list plays (the start and end frame of each).
struct uiXuiScrollyListFrames_s {
  int32_t start;
  int32_t end;
};

struct uiXuiScrollyList_s {
  uiXuiScenePinata_s base;                    // +0x000
  int32_t state;                              // +0x1D8 0 idle, 1 and 3 forward, 2 and 4 back (3 and 4 held), 5 waiting
  uiXuiHandle arrowForward;                   // +0x1DC "button_forward"
  uiXuiHandle arrowBack;                      // +0x1E0 "button_back"
  uiXuiHandle textLabel;                      // +0x1E4 "text_label", the html text's element
  Ptr<uiXuiHtmlText_s> html;                  // +0x1E8
  uiXuiHandle label;                          // +0x1EC "itemPrice", then the two elements shown with it
  uiXuiHandle coin;                           // +0x1F0 "coin"
  uiXuiHandle coinBg;                         // +0x1F4 "coin_bg"
  ds::dsList2_s rack;                         // +0x1F8 uiXuiScrollyListImages_s, the rack's items
  ds::dsList2_s items;                        // +0x20C uiXuiScrollyListItem_s
  uint32_t idleShown;                         // +0x220 the idle state showed its entry
  uint32_t hasItems;                          // +0x224
  uint32_t holding;                           // +0x228 a held step is under way
  uint32_t playSound;                         // +0x22C
  uint32_t selection;                         // +0x230
  uint32_t navigatePending;                   // +0x234
  int32_t navigateTarget;                     // +0x238
  uint32_t navigateSettle;                    // +0x23C the settle timeline plays once it lands
  uint32_t enabled;                           // +0x240
  uint32_t pressable;                         // +0x244
  uiXuiScrollyListFrames_s idle;              // +0x248 "Rare_Idle_Begin" and "Rare_Idle_End"
  uiXuiScrollyListFrames_s forward;           // +0x250 "Rare_Forward_Begin" and "Rare_Forward_End"
  uiXuiScrollyListFrames_s back;              // +0x258 "Rare_Back_Begin" and "Rare_Back_End"
  Ptr<uiXuiTimeline_s> timeline;              // +0x260 the scene's
  Fn<uiXuiScrollyListNavigateFunc> navigate;  // +0x264
  Fn<uiXuiScrollyListFinishedFunc> finished;  // +0x268
  Fn<uiXuiScrollyListSelectFunc> select;      // +0x26C
};

// ---------------------------------------------------------------------------------------------------------------------
// The avatar viewer (XuiClassPinataAvatarViewer_c, vtbl_XuiClassPinataAvatarViewer_c 0x8214A730, 928 bytes): an
// avatar made in the viewer's scene and drawn to its render target
// ---------------------------------------------------------------------------------------------------------------------

struct uiXuiAvatarViewer_s;

// The vtable of the avatar viewer and the accessory viewer on it (seven slots): the two common ones, the avatar made,
// a focus change (message 12's word), the custom draw after each model pass (the inverse basis, the pass and, natively,
// the render state the viewer captured, without which a model draws nothing), whether it plays random animations
// (ReturnOne; the accessory viewer's rex_Null) and the deleting destructor.
using uiXuiAvatarViewerVoidFunc = void (*)(uiXuiAvatarViewer_s* self);
using uiXuiAvatarViewerWordFunc = void (*)(uiXuiAvatarViewer_s* self, uint32_t value);
using uiXuiAvatarViewerDrawFunc = void (*)(uiXuiAvatarViewer_s* self, const ml::mlMtx44* invBasis, uint32_t pass, const scene::sceneObjDrawView_s* view);
using uiXuiAvatarViewerAnswerFunc = int32_t (*)(uiXuiAvatarViewer_s* self);
struct uiXuiAvatarViewerFuncs_s {
  uiXuiImplFuncs_s impl;                                    // +0x00
  Fn<uiXuiAvatarViewerVoidFunc> onAvatarCreated;            // +0x08
  Fn<uiXuiAvatarViewerWordFunc> onSetFocus;                 // +0x0C
  Fn<uiXuiAvatarViewerDrawFunc> customDraw;                 // +0x10
  Fn<uiXuiAvatarViewerAnswerFunc> playsRandomAnims;         // +0x14
  Fn<uiXuiImplDeletingDestructorFunc> deletingDestructor;   // +0x18
};

// What the viewer tells its owner once the avatar is made: the viewer's element and the owner's word.
using uiXuiAvatarViewerCreatedFunc = void (*)(uiXuiHandle viewer, void* user);

// The stats bundles' load unit, which the guest holds in place in its 472 bytes. The native unit is smaller in 32 bit
// pointer mode, so the guest's room is kept around it.
inline constexpr uint32_t kAvatarViewerLoadUnitSize = 472;
union uiXuiAvatarViewerLoadUnit_u {
  asset::assetDbPackageManagerLoadUnit_s unit;
  uint8_t guestBytes[kAvatarViewerLoadUnitSize];
};

// The avatar viewer overrides of a stats record (statsCommonAvatarViewer_s): flag words, each followed by its float. A
// view of the stats record, which holds no pointers.
struct uiXuiAvatarViewerOverride_s {
  int32_t on;
  float value;
};
struct uiXuiAvatarViewerOverrides_s {
  uiXuiAvatarViewerOverride_s offsetX;           // +0x00 the offset correction
  uiXuiAvatarViewerOverride_s offsetY;           // +0x08
  uiXuiAvatarViewerOverride_s position[3];       // +0x10 x, y, z
  uiXuiAvatarViewerOverride_s rotation[3];       // +0x28
  uiXuiAvatarViewerOverride_s scale;             // +0x40
  uiXuiAvatarViewerOverride_s accessoryOffsetX;  // +0x48 the accessory viewer's own offset correction
  uiXuiAvatarViewerOverride_s accessoryOffsetY;  // +0x50
};

// XUIMessageSetSourceText (XM_SET_SOURCE_TEXT's data, 40 bytes): the item, its data index, whether it is item data and
// the text.
struct uiXuiSourceTextData_s {
  int32_t item;                      // +0x00
  int32_t index;                     // +0x04
  uint32_t isItemData;               // +0x08
  Ptr<const void> text;              // +0x0C
  uint8_t unknown_10[24];
};

struct uiXuiAvatarViewer_s {
  Ptr<const uiXuiAvatarViewerFuncs_s> vtable;          // +0x000
  uiXuiHandle handle;                                  // +0x004
  Ptr<uiXuiSystem_s> system;                           // +0x008
  int32_t restAnimCount;                               // +0x00C -1 for none
  int32_t standAnimCount;                              // +0x010 -1 for none
  int32_t standAnim;                                   // +0x014
  int32_t restAnim;                                    // +0x018
  uint32_t playingRest;                                // +0x01C
  float animTicker;                                    // +0x020
  float drawnScale;                                    // +0x024 the stats' scale the avatar is drawn at
  uint8_t unknown_028[8];
  float unitSize;                                      // +0x030 the fit's screen units per world unit
  float unitSizeX;                                     // +0x034
  float unitSizeY;                                     // +0x038
  float offsetCorrectionX;                             // +0x03C
  float offsetCorrectionY;                             // +0x040
  ml::mlVec maxOffset;                                 // +0x044 the avatar's extents and their centre
  ml::mlVec minOffset;                                 // +0x050
  ml::mlVec offset;                                    // +0x05C
  ml::mlMtx44 originalMtx;                             // +0x068 the avatar's matrix as it was made
  ml::mlVec defaultRotation;                           // +0x0A8
  ml::mlVec autoRotation;                              // +0x0B4 the turn each console frame while it turns on its own
  uint32_t autoRotate;                                 // +0x0C0
  float timeTilNextAnim;                               // +0x0C4
  uiXuiHandle brush;                                   // +0x0C8 the render target's brush, its source image
  render::TextureId renderTarget;                      // +0x0CC the offscreen target the draw resolves into
  int32_t rect[4];                                     // +0x0D0 the offscreen rectangle
  uint32_t bufferWidth;                                // +0x0E0
  uint32_t bufferHeight;                               // +0x0E4
  ml::mlVec2 offsetCorrectionGiven;                    // +0x0E8 as the stats give it
  float rates[2];                                      // +0x0F0 the steps towards the wanted x (also z) and y
  ml::mlVec wanted;                                    // +0x0F8
  ml::mlVec wantedRotation;                            // +0x104
  float unknown_110;                                   // +0x110
  float wantedScale;                                   // +0x114
  float scaleRate;                                     // +0x118
  ml::mlVec2 offsetCorrectionUsed;                     // +0x11C
  ml::mlVec current;                                   // +0x124
  ml::mlVec currentRotation;                           // +0x130
  float currentScale;                                  // +0x13C
  float timeSinceInput;                                // +0x140
  float resetDuration;                                 // +0x144 the seconds without input before it turns again
  int32_t colourDisplacement;                          // +0x148 -1 for none
  uint32_t enableLighting;                             // +0x14C
  int32_t subTag;                                      // +0x150 ViewPinataObject's; set for the accessory viewer
  uint8_t unknown_154[8];
  int32_t tag;                                         // +0x15C the tag shown (a class 36 tag shows its base)
  int32_t baseClass;                                   // +0x160 the shown tag's class
  entity::entityBodyPinataAnimalColourCycle_s colourCycle;  // +0x164 the chameleon's (tag 69)
  ml::mlVec2 dimensions;                               // +0x170 the avatar's width and height
  ml::mlVec2 dimensionsScaled;                         // +0x178
  Ptr<avatar::avatarInst_s> sceneAvatar;               // +0x180
  Ptr<avatar::avatarInst_s> avatar;                    // +0x184
  Ptr<stats::statsManagerUnit_s> stats;                // +0x188 the tag's stats
  uint8_t unknown_18C[4];
  uiXuiAvatarViewerLoadUnit_u bundle;                  // +0x190 the tag's stats bundles
  uint32_t wantAvatar;                                 // +0x368 the avatar is made once the bundles are in
  Fn<uiXuiAvatarViewerCreatedFunc> created;            // +0x36C
  Ptr<void> createdUser;                               // +0x370
  support::supportPinataBifJournalData_s journal;      // +0x374 a plant's or tree's growth journal
  Ptr<const void> catalystInfo;                        // +0x398 a plant's catalyst items (an open asset unit's data)
  uint32_t unlocked;                                   // +0x39C the tick draws the avatar only while set; 1 when made
};

// AccessoryAvatarViewer (928 bytes, the accessory shop's, ui_xui_ingame_shop_accessoriser.cpp): an avatar viewer with a
// table of its own that draws the shown animal's accessories by hand.
struct uiAccessoryAvatarViewer_s {
  uiXuiAvatarViewer_s viewer;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(ExperienceBarWedge_s) == 64 && sizeof(ExperienceBarBead_s) == 64);
static_assert(sizeof(uiXuiGamerPic_s) == 52 && sizeof(uiXuiGamerTag_s) == 48);
static_assert(sizeof(uiXuiScrollyListInit_s) == 28 && sizeof(uiXuiScrollyListItem_s) == 152 && sizeof(uiXuiScrollyList_s) == 624);
static_assert(offsetof(uiXuiScrollyList_s, rack) == 504 && offsetof(uiXuiScrollyList_s, items) == 524 && offsetof(uiXuiScrollyList_s, timeline) == 608);
static_assert(sizeof(uiXuiAvatarViewerFuncs_s) == 28 && sizeof(uiXuiAvatarViewerOverrides_s) == 88 && sizeof(uiXuiSourceTextData_s) == 40);
static_assert(offsetof(uiXuiAvatarViewer_s, brush) == 200 && offsetof(uiXuiAvatarViewer_s, current) == 292 && offsetof(uiXuiAvatarViewer_s, colourCycle) == 356);
static_assert(offsetof(uiXuiAvatarViewer_s, bundle) == 400 && offsetof(uiXuiAvatarViewer_s, journal) == 884 && sizeof(uiXuiAvatarViewer_s) == 928);
#endif

}  // namespace detip::native::ui
