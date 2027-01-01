#pragma once

// ui_xui_ingame_border, native: the structs of Border, the base of the game's border scenes (the house, credits, mate
// mini game, sub garden, shop, loading and boot borders), of BootBorder, and of BouncerBoard (the board of the garden's
// bouncer) with its species grid, its list of portraits and the grid cursor that moves over them (stage 1
// ui_xui_ingame_border.cpp and ui_xui_ingame_builder.cpp). Each struct keeps the guest's fields in the guest's order
// after its base; the sizes and key offsets are asserted in 32 bit mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {
struct avatarInst_s;  // an object in the world (game/avatar)
}  // namespace detip::native::avatar

namespace detip::native::cursor {
struct cursorInst_s;  // a player's cursor (game/cursor)
}  // namespace detip::native::cursor

namespace detip::native::ui {

// ---------------------------------------------------------------------------------------------------------------------
// Border (vtbl_Border 0x8214FEE8, 572 bytes)
// ---------------------------------------------------------------------------------------------------------------------

struct uiBorder_s;

// The virtual functions Border adds to the pinata scene's (+156 to +180). The border calls them as its timeline passes
// its named frames and as its loading loop ends. showBorder takes whether the border's own frame appears (1) or goes (0).
struct uiBorderVtable_s {
  uiXuiSceneFuncs_s scene;
  Fn<void (*)(uiBorder_s*)> appearSweptIn;               // +156 the appear swoop is in ("trans_loop_start" passed)
  Fn<void (*)(uiBorder_s*)> loadingFinished;             // +160 the loading loop ended
  Fn<void (*)(uiBorder_s*)> appearSweptOut;              // +164 "mate_dance_disappear_start" passed
  Fn<void (*)(uiBorder_s*)> disappearSweptIn;            // +168 "trans_disappear_start" passed
  Fn<uint32_t (*)(uiBorder_s*)> loadingDone;             // +172 whether the loading loop may end
  Fn<void (*)(uiBorder_s*)> finished;                    // +176 "scene_end" passed
  Fn<void (*)(uiBorder_s*, uint32_t)> showBorder;        // +180
};

// The characters of the timeline range a border keeps (its start's name, the end told apart by it).
inline constexpr uint32_t kBorderRangeChars = 32;

// Border: a pinata scene that swoops in and out by playing ranges of its visual's timeline, plays the loading loop
// with its music while the game loads behind it, and holds the topmost garden's cursor and a can do count while it
// shows.
struct uiBorder_s {
  uiXuiScenePinata_s scene;
  char16_t range[kBorderRangeChars];  // +472 the start of the range playing
  uint32_t waitForSave;               // +536 the appear swoop is held until no save runs
  uint32_t looping;                   // +540 the loading loop plays
  uint32_t loadingCue;                // +544 the loading music's cue, 0 for none
  uint32_t unknown_548;               // +548 set by the shop border
  uint32_t unknown_552;               // +552 set by the shop border
  uint32_t playsMusic;                // +556 the loading loop plays the loading music
  uint32_t holdsFrontBuffer;          // +560 the border counts in the front buffer's users
  uint32_t refocusCursor;             // +564 the topmost garden cursor's marker refocuses when the border goes
  uint32_t waitForSaveAtLoop;         // +568 at "trans_loop_start" the border waits for the save first
};

// ---------------------------------------------------------------------------------------------------------------------
// BootBorder (0x8214FBA8, scene 147, 576 bytes): the border shown while the game boots
// ---------------------------------------------------------------------------------------------------------------------

struct uiBootBorder_s {
  uiBorder_s border;
  uint32_t framesLeft;  // +572 ticks the loading still shows once it is done
};

// ---------------------------------------------------------------------------------------------------------------------
// The game messages the borders handle (the obj message's own words after its id)
// ---------------------------------------------------------------------------------------------------------------------

// A button or ability message (295): the ability pressed (its kind first) and the handled word.
struct uiBorderMsgButton_s {
  obj::objMsg_s head;
  Ptr<const int32_t> button;  // +4
  Ptr<const void> trigger;    // +8 the action's trigger (supportPinataMsgAction_s): the handled word comes after it
  uint32_t handled;           // +12
};

// A message naming an object (160 a house gone, 164 a cursor lost, 702 a player changed).
struct uiBorderMsgObject_s {
  obj::objMsg_s head;
  Ptr<void> object;  // +4
};

// A message of plain words (294, 660 a close request, 663 an enable, the loading border's failures).
struct uiBorderMsgWords_s {
  obj::objMsg_s head;
  uint32_t word04;
  uint32_t word08;
  uint32_t word0C;
};

// ---------------------------------------------------------------------------------------------------------------------
// BouncerBoard (0x82150178, scene 82, 508 bytes): the board of the garden's bouncer
// ---------------------------------------------------------------------------------------------------------------------

struct uiBouncerBoard_s;
struct uiBouncerBoardGrid_s;
struct uiBouncerBoardList_s;

// A species of the grid (112 bytes): its tag, its order, its name and icon, whether the garden has unlocked it and
// whether it is allowed in. Its icon loads asynchronously: 0 none, 1 loading, 2 let go while loading, 3 loaded.
inline constexpr uint32_t kBouncerBoardNameChars = 32;
inline constexpr int32_t kBouncerIconNone = 0;
inline constexpr int32_t kBouncerIconLoading = 1;
inline constexpr int32_t kBouncerIconLetGo = 2;
inline constexpr int32_t kBouncerIconLoaded = 3;
struct uiBouncerBoardGridEntry_s {
  Ptr<uiBouncerBoardGrid_s> grid;           // +0
  int32_t tag;                              // +4 the species' tag, 1 for an empty entry
  uint32_t order;                           // +8 the stats' sort order (their half word at +668)
  char16_t name[kBouncerBoardNameChars];    // +12
  uint32_t unknown_4C;                      // +76
  uint8_t iconAid[8];                       // +80
  Ptr<const void> icon;                     // +88 the icon's data once loaded
  int32_t iconState;                        // +92 kBouncerIcon*
  uint32_t wanted;                          // +96 the icon is wanted on the list's panel
  uint32_t unlocked;                        // +100 the garden's unlocked flag of the species
  uint32_t allowed;                         // +104 the garden's allowed flag of the species
  uint32_t unknown_6C;                      // +108
};

// The grid (19272 bytes): every species of the garden's bouncer board (tags 3 to 168), their order and their counts.
// It is sized for the base game's species, as the scene's layout is; the garden's flags are by species index
// (docs/native_tags.md).
inline constexpr uint32_t kBouncerBoardSpecies = 166;
struct uiBouncerBoardGrid_s {
  Ptr<uiBouncerBoard_s> board;                                     // +0
  uint32_t unknown_04;                                             // +4
  uiBouncerBoardGridEntry_s entries[kBouncerBoardSpecies];         // +8
  Ptr<uiBouncerBoardGridEntry_s> order[kBouncerBoardSpecies];      // +18600 the entries sorted, five to a row
  int32_t count;                                                   // +19264 the entries made
  int32_t unlockedCount;                                           // +19268 those the garden has unlocked
};

// A row of the list (40 bytes): its portrait's image, backdrop and cross, the image's and backdrop's home positions and
// the entry it shows.
struct uiBouncerBoardListRow_s {
  uiXuiHandle image;                         // +0 "portrait_image_%02d"
  uiXuiHandle backdrop;                      // +4 "portrait_backdrop_%02d"
  uiXuiHandle cross;                         // +8 "portrait_cross_%02d"
  ml::mlVec imageHome;                       // +12
  ml::mlVec backdropHome;                    // +24
  Ptr<uiBouncerBoardGridEntry_s> entry;      // +36
};

// The panel's four elements: the large portrait's image, backdrop, empty frame and cross.
inline constexpr uint32_t kBouncerPanelImage = 0;
inline constexpr uint32_t kBouncerPanelBackdrop = 1;
inline constexpr uint32_t kBouncerPanelEmpty = 2;
inline constexpr uint32_t kBouncerPanelCross = 3;
inline constexpr uint32_t kBouncerPanelElements = 4;

// The list (868 bytes): 20 rows (15 on show, five a row, and five spare for the scroll), its pages and the scroll's
// slide, and the panel that shows one allowed resident at a time.
inline constexpr uint32_t kBouncerListRows = 20;
inline constexpr uint32_t kBouncerListRowsShown = 15;
struct uiBouncerBoardList_s {
  Ptr<uiBouncerBoard_s> board;                            // +0
  uint32_t filled;                                        // +4 the rows showing an entry
  uiBouncerBoardListRow_s rows[kBouncerListRows];         // +8
  int32_t pages;                                          // +808 the order's rows with an unlocked entry
  int32_t page;                                           // +812 the order row shown first
  int32_t targetPage;                                     // +816 the one being scrolled to
  uint32_t sliding;                                       // +820
  ml::mlVec slide;                                        // +824 one row's step against the scroll
  float slideProgress;                                    // +836 0 to 1
  uiXuiHandle panel[kBouncerPanelElements];               // +840
  Ptr<uiBouncerBoardGridEntry_s> panelEntry;              // +856 the resident the panel shows
  Ptr<uiBouncerBoardGridEntry_s> panelNext;               // +860 the one it shows next
  float panelTime;                                        // +864 the seconds before the next shows
};

// The grid cursor (BuilderGridCursor, 88 bytes): the cell of the list it is on (five by three), the one it slides to,
// its element and position, the slide and its spin, and the four buttons that move it.
inline constexpr uint32_t kBouncerCursorButtons = 4;
struct uiBuilderGridCursor_s {
  Ptr<uiBouncerBoard_s> board;                       // +0
  int32_t x;                                         // +4
  int32_t y;                                         // +8
  int32_t floor;                                     // +12 the order row of the cell
  int32_t targetX;                                   // +16
  int32_t targetY;                                   // +20
  int32_t targetFloor;                               // +24
  Ptr<uiBouncerBoardListRow_s> cell;                 // +28
  uiXuiHandle element;                               // +32 "cursor_icon"
  ml::mlVec position;                                // +36
  uint32_t sliding;                                  // +48
  ml::mlVec slide;                                   // +52
  float slideProgress;                               // +64
  float spin;                                        // +68
  uiXuiHandle buttons[kBouncerCursorButtons];        // +72 "cursor_button_L", _R, _U and _D
};

// The board: the garden's bouncer board avatar, whether the list shows, the buttons' state, its grid, list and
// cursor, and the player's cursor it holds while open.
struct uiBouncerBoard_s {
  uiXuiScenePinata_s scene;
  Ptr<avatar::avatarInst_s> boardAvatar;     // +472 the garden's bouncer board (its sign shows the panel's name)
  uint32_t listShown;                        // +476
  uint32_t enabled;                          // +480
  uint32_t closing;                          // +484 the board closes at the next enable message
  uint32_t selecting;                        // +488 the board closes at its next tick
  Ptr<uiBouncerBoardGrid_s> grid;            // +492
  Ptr<uiBouncerBoardList_s> list;            // +496
  Ptr<uiBuilderGridCursor_s> cursor;         // +500
  Ptr<cursor::cursorInst_s> playerCursor;    // +504 the cursor the board holds
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiBorderVtable_s) == 184 && sizeof(uiBorder_s) == 572 && offsetof(uiBorder_s, waitForSave) == 536);
static_assert(offsetof(uiBorder_s, loadingCue) == 544 && offsetof(uiBorder_s, playsMusic) == 556 && offsetof(uiBorder_s, waitForSaveAtLoop) == 568);
static_assert(sizeof(uiBootBorder_s) == 576);
static_assert(sizeof(uiBouncerBoardGridEntry_s) == 112 && offsetof(uiBouncerBoardGridEntry_s, iconAid) == 80 && offsetof(uiBouncerBoardGridEntry_s, allowed) == 104);
static_assert(sizeof(uiBouncerBoardGrid_s) == 19272 && offsetof(uiBouncerBoardGrid_s, order) == 18600 && offsetof(uiBouncerBoardGrid_s, count) == 19264);
static_assert(sizeof(uiBouncerBoardListRow_s) == 40 && sizeof(uiBouncerBoardList_s) == 868 && offsetof(uiBouncerBoardList_s, pages) == 808);
static_assert(offsetof(uiBouncerBoardList_s, slideProgress) == 836 && offsetof(uiBouncerBoardList_s, panelEntry) == 856 && offsetof(uiBouncerBoardList_s, panelTime) == 864);
static_assert(sizeof(uiBuilderGridCursor_s) == 88 && offsetof(uiBuilderGridCursor_s, position) == 36 && offsetof(uiBuilderGridCursor_s, buttons) == 72);
static_assert(sizeof(uiBouncerBoard_s) == 508 && offsetof(uiBouncerBoard_s, grid) == 492 && offsetof(uiBouncerBoard_s, playerCursor) == 504);
#endif

}  // namespace detip::native::ui
