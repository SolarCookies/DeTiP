// cursor_marker_access, native: the marker's field accessors other native modules declared before the marker was native
// (the cursor's pending headers above all), defined over cursorMarker_s. They stand for fields stage 1 reads and
// writes inline, so they carry no marker. Each returns the field the declaring header names by its guest offset.

#include <cstdint>
#include <cstring>

#include "core/native_ptr.h"
#include "game/cursor/cursor_inst_pending.h"
#include "game/cursor/cursor_inst_tick_pending.h"
#include "game/cursor/cursor_marker/cursor_marker_shop.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/cursor/cursor_pending.h"
#include "game/cursor/cursor_tool/cursor_tool_bag_pending.h"
#include "game/cursor/cursor_tool_pending.h"
#include "game/cursor/cursor_types.h"

namespace detip::native::cursor {

struct cursorUi_s;      // the marker as the frontend names it (cursor_access.h)
struct cursorUiTask_s;  // a cursor's tool as the frontend names it

app::appScene_s* cursorInstGetScene(const cursorInst_s* cursor);  // cursor_access.h

namespace {

// The guest offsets cursorMarkerGetShopWord is asked for: the shop (+308), the item's cost (+328), the total (+332),
// the count (+340), the limit (+344), the slot machine shortcut (+348), placed (+836) and from the shop (+840).
constexpr uint32_t kShopWordShop = 308;
constexpr uint32_t kShopWordCost = 328;
constexpr uint32_t kShopWordTotal = 332;
constexpr uint32_t kShopWordCount = 340;
constexpr uint32_t kShopWordLimit = 344;
constexpr uint32_t kShopWordShortcut = 348;
constexpr uint32_t kShopWordPlaceDone = 836;
constexpr uint32_t kShopWordFromShop = 840;

// What a shop word nobody names lands on, so a write through it is harmless.
uint32_t g_unknownShopWord = 0;

}  // namespace

// cursor_pending.h
int32_t cursorMarkerGetMode(const cursorMarker_s* marker) {
  return marker->mode;
}

cursorInst_s* cursorMarkerGetCursor(const cursorMarker_s* marker) {
  return marker->cursor;
}

// Whether the marker's tokens are hidden (+16) and whether that hiding holds a ui game count (+28), as the co-op hud
// sets them while a joined player's cursor is taken over.
int32_t* cursorMarkerGetHidden(cursorMarker_s* marker) {
  return &marker->hidden;
}

int32_t* cursorMarkerGetHideHeld(cursorMarker_s* marker) {
  return &marker->hideHeld;
}

avatar::avatarInst_s* cursorMarkerGetWedge(const cursorMarker_s* marker, uint32_t which) {
  return marker->tokens[which];
}

int32_t cursorMarkerGetHelpMode(const cursorMarker_s* marker) {
  return marker->helpMode;
}

uint32_t* cursorMarkerGetCarryState(cursorMarker_s* marker) {
  return &marker->shopCount;
}

// cursor_inst_pending.h
int32_t cursorMarkerGetBusy(const cursorMarker_s* marker) {
  return marker->busy;
}

int32_t cursorMarkerGetMenuOpen(const cursorMarker_s* marker) {
  return static_cast<int32_t>(marker->placing);
}

int32_t cursorMarkerGetAccessoryShown(const cursorMarker_s* marker) {
  return marker->accessory.shown;
}

int32_t cursorMarkerGetStarMenuScene(const cursorMarker_s* marker) {
  return marker->starMenuScene;
}

Ptr<scene::scenePathObject_s>* cursorMarkerGetPathObject(cursorMarker_s* marker) {
  return &marker->pathObject;
}

// cursor_inst_tick_pending.h
int32_t* cursorMarkerGetHolding(cursorMarker_s* marker) {
  return &marker->hidden;
}

int32_t* cursorMarkerGetHeldNode(cursorMarker_s* marker) {
  return &marker->hideHeld;
}

int32_t cursorMarkerGetAttachedToAvatar(const cursorMarker_s* marker) {
  return marker->attached;
}

entity::scenecontrol::entitySceneControlPinataFrontendInst_s* cursorMarkerGetFrontend(const cursorMarker_s* marker) {
  return marker->frontend;
}

// cursor_tool/cursor_tool_bag_pending.h
int32_t cursorMarkerGetWantedMode(const cursorMarker_s* marker) {
  return marker->enteringMode;
}

// The shop's words by their guest offsets. The shop (+308) is a pointer: asking for it clears it (its callers only
// write 0 through the word, which in 64 bit mode would leave the pointer's high half).
uint32_t* cursorMarkerGetShopWord(cursorMarker_s* marker, uint32_t offset) {
  switch (offset) {
    case kShopWordShop:
      marker->shop = nullptr;
      return &g_unknownShopWord;
    case kShopWordCost:
      return reinterpret_cast<uint32_t*>(&marker->shopCost);
    case kShopWordTotal:
      return reinterpret_cast<uint32_t*>(&marker->shopTotal);
    case kShopWordCount:
      return &marker->shopCount;
    case kShopWordLimit:
      return &marker->shopLimit;
    case kShopWordShortcut:
      return &marker->shopShortcut;
    case kShopWordPlaceDone:
      return &marker->placeDone;
    case kShopWordFromShop:
      return &marker->fromShop;
    default:
      return &g_unknownShopWord;
  }
}

void cursorMarkerSetShopPlayer(cursorMarker_s* marker, player::playerInst_s* player) {
  marker->shopPlayer = player;
}

void cursorMarkerSetShopOwner(cursorMarker_s* marker, void* owner) {
  marker->shop = static_cast<entity::scenecontrol::entitySceneControlPinataSlotMachineInst_s*>(owner);
}

// cursor_marker/cursor_marker_shop.h: the words the shop's controller writes.
uint32_t* cursorMarkerGetShopShortcut(cursorMarker_s* marker) {
  return &marker->fromShop;
}

uint32_t* cursorMarkerGetHuntedItem(cursorMarker_s* marker) {
  return &marker->shopShortcut;
}

void cursorMarkerResetPlacedCount(cursorMarker_s* marker) {
  marker->shopTotal = 0;
  marker->shopCount = 0;
}

// The gift's image is copied only when it differs, as the original's inlined copy.
void cursorMarkerSetGift(cursorMarker_s* marker, const uint8_t* image, uint32_t imageSize, const uint32_t* look, int32_t tag, uint32_t extra) {
  cursorMarkerGift_s& gift = marker->gift;
  if (std::memcmp(gift.image, image, sizeof(gift.image)) != 0) {
    std::memcpy(gift.image, image, sizeof(gift.image));
  }
  gift.imageSize = imageSize;
  std::memcpy(gift.look, look, sizeof(gift.look));
  gift.tag = tag;
  gift.extra = extra;
}

// cursor_tool_pending.h
uint32_t cursorMarkerGetGiftExtra(const cursorMarker_s* marker) {
  return marker->gift.extra;
}

// The marker as the frontend's cursor ui (a view of cursorMarker_s): the tool of its cursor (its +4040) as the garden's
// task, its cursor's scene (+108), whether it is hidden (+16) and holds a ui game count for it (+28), its two tokens
// (+36) and the frontend it belongs to (+1404).
cursorUiTask_s* cursorUiGetTask(const cursorUi_s* ui) {
  return reinterpret_cast<cursorUiTask_s*>(reinterpret_cast<const cursorMarker_s*>(ui)->cursor->tool.get());
}

app::appScene_s* cursorUiGetScene(const cursorUi_s* ui) {
  return cursorInstGetScene(reinterpret_cast<const cursorMarker_s*>(ui)->cursor);
}

int32_t* cursorUiGetTaken(cursorUi_s* ui) {
  return &reinterpret_cast<cursorMarker_s*>(ui)->hidden;
}

int32_t* cursorUiGetTakenToo(cursorUi_s* ui) {
  return &reinterpret_cast<cursorMarker_s*>(ui)->hideHeld;
}

avatar::avatarInst_s* cursorUiGetPip(const cursorUi_s* ui, uint32_t pip) {
  return reinterpret_cast<const cursorMarker_s*>(ui)->tokens[pip];
}

void cursorUiSetFrontend(cursorUi_s* ui, void* frontend) {
  reinterpret_cast<cursorMarker_s*>(ui)->frontend = static_cast<entity::scenecontrol::entitySceneControlPinataFrontendInst_s*>(frontend);
}

void cursorMarkerRecoil(cursorUi_s* ui, uint32_t a, uint32_t b) {
  cursorMarkerRecoil(reinterpret_cast<cursorMarker_s*>(ui), a, b);
}

// Whether a cursor has its tool (+4040).
int32_t cursorInstGetReady(const cursorInst_s* cursor) {
  return cursor->tool != nullptr ? 1 : 0;
}

// The marker's mode as the star and button menus name it, and its two tokens as the cursor's effects.
int32_t cursorMarkerGetKind(const cursorMarker_s* marker) {
  return marker->mode;
}

avatar::avatarInst_s* cursorMarkerGetFxCursor(const cursorMarker_s* marker, uint32_t which) {
  return marker->tokens[which];
}

// The tokens as the couch camera names them, the two players' cursors, and the cursor's tool as it reads it: its words
// from the one before its type, so the type is the second, or null without a tool.
cursorInst_s* cursorMarkerGetFirstCursor(const cursorMarker_s* marker) {
  return reinterpret_cast<cursorInst_s*>(marker->tokens[0].get());
}

cursorInst_s* cursorMarkerGetSecondCursor(const cursorMarker_s* marker) {
  return reinterpret_cast<cursorInst_s*>(marker->tokens[1].get());
}

const int32_t* cursorMarkerGetHolderPlayers(const cursorMarker_s* marker) {
  const cursorTool_s* const tool = marker->cursor->tool;
  return tool != nullptr ? &tool->type - 1 : nullptr;
}

// A cursor's scene (+108) as the modules that only ask whether it is active name it.
int32_t cursorInstGetActive(const cursorInst_s* cursor) {
  return cursorInstGetScene(cursor) != nullptr ? 1 : 0;
}

player::playerInst_s* cursorInstGetPlayer(const cursorInst_s* cursor) {
  return reinterpret_cast<player::playerInst_s*>(cursorInstGetScene(cursor));
}

}  // namespace detip::native::cursor
