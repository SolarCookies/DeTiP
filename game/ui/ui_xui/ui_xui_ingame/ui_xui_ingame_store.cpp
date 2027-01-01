// ui_xui_ingame_store, native: the store scene (scene 72), a scrolling grid of the shop's items with a cursor, scroll
// arrows and the selected item's name; and the confirm sale scene's CreateInstance (scene 73).

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/app/app.h"
#include "game/app/app_frame_rate.h"
#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/db/db_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_store/entity_avatar_pinata_store_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store_types.h"
#include "game/garden/garden.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/scene/scene_access.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/support/support_pinata_shop.h"
#include "game/ui/ui_loctext.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_displaybox_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_messagebox.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_store.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_store_pending.h"
#include "game/ui/ui_xui/ui_xui_system.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::ui {

namespace {

using entity::scenecontrol::entitySceneControlPinataStoreInst_s;

constexpr uint32_t kSceneId = 72;
constexpr uint32_t kConfirmSaleSceneId = 73;
constexpr float kFadeStep = std::bit_cast<float>(0x3E19999Au);      // 0.15, 0x82161138
constexpr float kItemScale = std::bit_cast<float>(0x3F333333u);     // 0.7, 0x8204E438
constexpr float kSaleMarkerScale = 1.5f;                            // 0x820F5AA8
constexpr float kArrowMinusOne = -1.0f;                             // 0x820F5ABC
constexpr float kCellSize = 128.0f;                                 // 0x82161134
constexpr float kGridWidth = 512.0f;                                // 0x821612C4
constexpr float kGridHeight = 384.0f;                               // 0x82161C1C
constexpr float kGridY = 168.0f;                                    // 0x82161C18
constexpr float kEdgeStep = 64.0f;                                  // 0x821613F0
constexpr float kArrowMargin = 48.0f;                               // 0x82161844
constexpr float kQuarterTurn = std::bit_cast<float>(0x3FC90FDBu);   // pi / 2, 0x82161234
constexpr float kMinusQuarterTurn = std::bit_cast<float>(0xBFC90FDBu);  // 0x82161230
constexpr float kHalfTurn = std::bit_cast<float>(0x40490FDBu);      // pi, 0x8216123C

constexpr int32_t kVisibleAcross = 4;
constexpr int32_t kVisibleDown = 3;
constexpr int32_t kNoTag = 1;
constexpr int32_t kVariantRed = 720;
constexpr int32_t kVariantGreen = 721;
constexpr int32_t kTagDinoSkull = 723;
constexpr int32_t kTagDinoSpine = 725;
constexpr int32_t kTagNotForSale = 208;
constexpr int32_t kTagNotForSale2 = 719;
constexpr int32_t kTagLargeIcon = 1627;

// The dinosaur bones' own textures by the store's variant (720 red, 721 green) and the bone (tags 723 to 725).
constexpr const char* kDinoBoneTextures[2][3] = {
    {"texture_dinoskullred", "texture_dinoribsred", "texture_dinospinered"},
    {"texture_dinoskullgreen", "texture_dinoribsgreen", "texture_dinospinegreen"},
};

// The keys and messages the store handles.
constexpr uint32_t kKeyDpadUp = 22560;
constexpr uint32_t kKeyDpadDown = 22561;
constexpr uint32_t kKeyDpadLeft = 22562;
constexpr uint32_t kKeyDpadRight = 22563;
constexpr uint32_t kMsgGame = 295;
constexpr uint32_t kMsgPlayerLeft = 315;
constexpr uint32_t kMsgParentClosed = 660;
constexpr uint32_t kNoAction = 220;
constexpr uint32_t kAbilityBuy = 9;
constexpr uint32_t kAbilityItem = 83;
constexpr uint32_t kAbilitySell = 103;
constexpr uint32_t kAbilityMark = 104;

// The ui game's can do counts the store keeps: stores (+224), the other player's (+100) and the player's own (+104)
// screens, and all open (+244).
constexpr uint32_t kCountStores = 224;
constexpr uint32_t kCountOtherPlayer = 100;
constexpr uint32_t kCountOwnPlayer = 104;
constexpr uint32_t kCountAll = 244;

// The messages are read through their senders' layouts: 295 a ui choice (supportPinataMsgAction_s: +4 the choice record,
// its id first, +12 handled, the user byte +16) and 660 a parent closing (supportPinataMsgProposeAlertsBarSwitch_s: +4
// nonzero keeps it open, +12 cleared). A common "+4 data, +12 handled" view of them is not one layout in 64 bit mode.

// The confirm sale box's class statics (0x83D216C8 and its base 0x83D216C4).
uiXuiClassStatics_s gConfirmSaleClass;

// A can do count raised, or lowered when above 0.
void Increase(int32_t set, uint32_t offset) {
  *uiGameCanDoGetCount(set, offset) += 1;
}
void Decrease(int32_t set, uint32_t offset) {
  int32_t* count = uiGameCanDoGetCount(set, offset);
  if (*count > 0) {
    *count -= 1;
  }
}

// Whether a handle is an image element (the image class known): the store reads an image's position, size and rotation
// only then.
bool IsImage(uiXuiHandle handle) {
  return ElementObjectOfClass(handle, uiXuiImageClass()) != nullptr;
}

// The main garden's store (the active unit's scene's garden's store controller). Retail quirk: without a unit or a scene
// the store is read through guest address 0; natively there is none.
entitySceneControlPinataStoreInst_s* MainGardenShop() {
  const app::appSceneUnit_s* unit = app::appSceneGetWorkspace()->activeScene;
  const app::appScene_s* scene = unit != nullptr ? unit->scene.get() : nullptr;
  if (scene == nullptr) {
    return nullptr;
  }
  return reinterpret_cast<entitySceneControlPinataStoreInst_s*>(app::appSceneGetGarden(scene)->store.get());
}

// A shop cell's item (the slot's items by row), null outside the shop.
entity::scenecontrol::entitySceneControlPinataStoreItem_s* CellItem(entitySceneControlPinataStoreInst_s* shop, uint32_t x, uint32_t y) {
  if (x >= shop->numStoreSlots || y >= shop->numItems) {
    return nullptr;
  }
  auto* slot = reinterpret_cast<entity::scenecontrol::entitySceneControlPinataStoreSlot_s*>(shop->slotList.base.get() + static_cast<uint32_t>(shop->slotList.blockSize) * x);
  return reinterpret_cast<entity::scenecontrol::entitySceneControlPinataStoreItem_s*>(slot->itemList.base.get() + static_cast<uint32_t>(slot->itemList.blockSize) * y);
}

// An image of `texture` at a position under `parent` (an element object, its handle first), centred or not, scaled and
// turned.
uiXuiObject_s* CreateImage(db::dbTexture_s* texture, float x, float y, float z, uint32_t centred, uiXuiObject_s* parent, float scale, float rotation) {
  return support::supportPinataXui_CXuiImageElement_Create(texture, ml::mlVec{x, y, z}, centred, scale, rotation, parent);
}

// A handle field as the element object the support module takes (the handle at its +0).
uiXuiObject_s* AsObject(uiXuiHandle* handle) {
  return reinterpret_cast<uiXuiObject_s*>(handle);
}

// The item at the cursor (row times the grid's width plus column along the list), null when the list is shorter.
uiStoreItem_s* CursorItem(const uiStore_s* self) {
  const int32_t index = self->curCursorItemY * self->totalCellsAcross + self->curCursorItemX;
  uiStoreItem_s* item = self->items.next;
  for (int32_t i = 0; item != nullptr && i != index; ++i) {
    item = item->link.next;
  }
  return item;
}

// A Store::Arrow: its image, position, velocity, shown flag and opacity, ticked once at 0.
uiStoreArrow_s* NewArrow(uiXuiHandle* image, float x, float y, float vx, float vy) {
  auto* arrow = New<uiStoreArrow_s>();
  if (arrow == nullptr) {
    return nullptr;
  }
  arrow->image = image;
  arrow->position = {x, y, 0.0f};
  arrow->velocity = {vx, vy, 0.0f};
  arrow->shown = 0;
  arrow->opacity = 0.0f;
  Store__Arrow__Tick(arrow, 0.0f);
  return arrow;
}

// The store's table (vtbl_Store 0x82159B20): the pinata scene's with the store's init, destroy, tick, press (in the key
// up slot, given the source and key) and message handler.
const uiXuiSceneFuncs_s* StoreFuncs() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void* init) { return Store__OnInit(SceneAs<uiStore_s>(scene), init); };
    table.onDestroy = +[](uiXuiScene_s* scene) { Store__OnDestroy(SceneAs<uiStore_s>(scene)); };
    table.onTick = +[](uiXuiScene_s* scene, float seconds) { Store__OnTick(SceneAs<uiStore_s>(scene), seconds); };
    table.onNotifyKeyUp = +[](uiXuiScene_s* scene, uiXuiHandle source, uint32_t key, uint32_t) { return Store__OnPressing(SceneAs<uiStore_s>(scene), source, key); };
    table.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { Store__GameMessageHandler(SceneAs<uiStore_s>(scene), msg); };
  });
}

// The open store (0x83E9A1F8).
uiStore_s* g_openStore = nullptr;

}  // namespace

uiStore_s*& StoreOpen() {
  return g_openStore;
}

// Store::CreateInstance(handle, out): a new store, constructed by Store::Store.
int32_t Store__CreateInstance(uiXuiHandle object, void** out) {
  uiStore_s* block = AllocInstance<uiStore_s>(out);
  if (block == nullptr) {
    return kXuiOutOfMemory;
  }
  uiStore_s* store = Store__Store(block);
  if (store == nullptr) {
    return kXuiOutOfMemory;
  }
  store->scene.scene.handle = object;
  *out = store;
  return kXuiOk;
}
DETIP_NATIVE(sub_8263D3B0, Store__CreateInstance);

// Store::Arrow::Tick(arrow, seconds): the arrow moved on by its velocity from its position and faded in or out (as it
// shows or not) by 0.15 a console frame within 0 and 1 (frame rate fix: the original's step is per frame; `seconds` is
// the pulse, not the frame's time).
void Store__Arrow__Tick(uiStoreArrow_s* arrow, float seconds) {
  const ml::mlVec position = arrow->position + arrow->velocity * seconds;
  uiXuiElementSetPosition(*arrow->image, &position);
  const float fade = kFadeStep * frame_rate::ConsoleFrames(frame_rate::FrameSeconds());
  float opacity = arrow->opacity;
  if (arrow->shown != 0) {
    opacity += fade;
    opacity = std::min(1.0f, opacity);
  } else {
    opacity -= fade;
    opacity = std::max(0.0f, opacity);
  }
  arrow->opacity = opacity;
  XuiElementSetOpacity(arrow->image, opacity);
}
DETIP_NATIVE(sub_8263D420, Store__Arrow__Tick);

// Store::DeleteItem(this, item): the item unlinked, its images destroyed, its texture closed and its block deleted; every
// item after it moves into the place of the one before it (an item that is not an image keeps the place it was handed),
// and the store has one item less.
void Store__DeleteItem(uiStore_s* self, uiStoreItem_s* item) {
  uiStoreItem_s* next = item->link.next;
  ml::mlVec position = {};
  uiXuiElementGetPosition(uiXuiObjectGetHandle(item->image), &position);
  if (item->link.prev != nullptr) {
    item->link.prev->next = item->link.next;
  }
  if (item->link.next != nullptr) {
    item->link.next->link.prev = item->link.prev;
  }
  item->link.prev = nullptr;
  item->link.next = nullptr;
  uiXuiDestroyObject(uiXuiObjectGetHandle(item->image));
  if (item->hasSaleMarker != 0) {
    uiXuiDestroyObject(uiXuiObjectGetHandle(item->saleMarker));
    item->hasSaleMarker = 0;
  }
  asset::assetManCloseUnitX(asset::meFindUnitByData(item->texture));
  Delete(item);
  ml::mlVec place = position;
  while (next != nullptr) {
    const uiXuiHandle image = uiXuiObjectGetHandle(next->image);
    if (IsImage(image)) {
      ml::mlVec own = {};
      uiXuiElementGetPosition(image, &own);
      place = own;
    }
    uiXuiElementSetPosition(image, &position);
    if (next->hasSaleMarker != 0) {
      uiXuiElementSetPosition(uiXuiObjectGetHandle(next->saleMarker), &position);
    }
    next = next->link.next;
    position = place;
  }
  --self->numItems;
}
DETIP_NATIVE(sub_8263DD58, Store__DeleteItem);

// Store::Store(this): the scene built with its textures, elements and images cleared, and the open counts of the current
// set raised (stores and all). Returns this.
uiStore_s* Store__Store(uiStore_s* self) {
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&self->scene, static_cast<int32_t>(kSceneId));
  self->scene.scene.vtable = StoreFuncs();
  self->selectedItemText = 0;
  self->cursorImage = 0;
  for (uiXuiHandle& image : self->arrowImages) {
    image = 0;
  }
  self->visibleGridScene = 0;
  self->totalGridScene = 0;
  self->textureSlot = nullptr;
  self->textureBorderTop = nullptr;
  self->textureBorderTopLeft = nullptr;
  self->textureSaleMarker = nullptr;
  self->numItems = 0;
  self->items.prev = nullptr;
  self->items.next = nullptr;
  self->cellBackgroundImages = nullptr;
  self->borderImages = nullptr;
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    Increase(set, kCountStores);
    Increase(set, kCountAll);
  }
  return self;
}
DETIP_NATIVE(sub_8263E060, Store__Store);

// Store::OnDestroy(this): the textures closed, the arrows deleted, the border images unlinked and destroyed, the cell
// backgrounds destroyed, every item deleted, the open counts lowered (stores, and this or the other player's), the
// store's avatar told its shop scene is gone, the open store let go and the pause and no controller holds released.
void Store__OnDestroy(uiStore_s* self) {
  Ptr<db::dbTexture_s>* const textures[] = {&self->textureSlot, &self->textureBorderTop, &self->textureBorderTopLeft, &self->textureSaleMarker};
  for (Ptr<db::dbTexture_s>* texture : textures) {
    asset::assetManCloseUnitX(asset::meFindUnitByData(texture->get()));
  }
  for (Ptr<db::dbTexture_s>* texture : textures) {
    *texture = nullptr;
  }
  for (Ptr<uiStoreArrow_s>& arrow : self->arrows) {
    Delete(arrow.get());
  }
  for (uint32_t index = 0; index < kStoreBorders; ++index) {
    const uiXuiHandle image = uiXuiObjectGetHandle(self->borderImages[index]);
    if (IsImage(image)) {
      uiXuiElementUnlink(image);
    }
    uiXuiDestroyObject(image);
  }
  DeleteArray(self->borderImages.get());
  self->borderImages = nullptr;
  for (int32_t y = 0; y < self->totalCellsDown; ++y) {
    for (int32_t x = 0; x < self->totalCellsAcross; ++x) {
      const uint32_t cell = static_cast<uint32_t>(self->totalCellsAcross * y + x);
      uiXuiDestroyObject(uiXuiObjectGetHandle(self->cellBackgroundImages[cell]));
    }
  }
  DeleteArray(self->cellBackgroundImages.get());
  self->cellBackgroundImages = nullptr;
  for (uiStoreItem_s* item = self->items.next; item != nullptr;) {
    uiStoreItem_s* next = item->link.next;
    Store__DeleteItem(self, item);
    item = next;
  }
  const int32_t firstSet = uiGameCanDoGetCurrentSet();
  if (firstSet == 0 || firstSet == 1) {
    Decrease(firstSet, kCountStores);
    Decrease(firstSet, kCountAll);
  }
  entity::StoreOf(self->storeAvatar)->shopScene = 0;
  const uint32_t counter = self->scene.scene.user == uiSystemInstGetUserIndex() ? kCountOwnPlayer : kCountOtherPlayer;
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    Decrease(set, counter);
    Decrease(set, kCountAll);
  }
  int32_t* pauses = app::appMainGetPauseDisable();
  uint32_t* blocks = app::appMainGetNoControllerHaltDisable();
  const int32_t pauseCount = *pauses;
  const uint32_t blockCount = *blocks;
  StoreOpen() = nullptr;
  *pauses = pauseCount - 1;
  *blocks = blockCount - 1;
}
DETIP_NATIVE(sub_8263E130, Store__OnDestroy);

// Store::OnInit(this, initData): the cursor, wobble and pulse speeds set and the cursor at 0, 0; the elements found, the
// four textures opened, the grid laid out for the main garden's shop (4 by 3 visible cells of 128) and the items listed;
// the store becomes the open one, the open counts raised and a pause and a no controller hold taken. Returns 1.
uint32_t Store__OnInit(uiStore_s* self, void* init) {
  self->scrollDuration = 6;
  self->cursorRot = 0.0f;
  self->cursorRotSpeed = std::bit_cast<float>(0x3CCCCCCDu);  // 0.025, 0x82161C3C
  self->storeAvatar = *static_cast<const Ptr<avatar::avatarInst_s>*>(init);
  self->arrowPulseSI = 0.0f;
  self->curCursorItemX = 0;
  self->arrowPulseSISpeed = 0.25f;  // 0x8212F904
  self->curCursorItemY = 0;
  self->arrowPulseMultiplier = 5.0f;  // 0x820E6E90
  self->nextCursorItemX = 0;
  self->arrowPulse = 0.0f;
  self->nextCursorItemY = 0;
  self->itemWobbleSI = 0.0f;
  self->isScrolling = 0;
  self->itemWobbleSISpeed = 0.125f;  // 0x821611F4
  self->scrollCount = 0.0f;
  self->itemWobbleMultiplier = std::bit_cast<float>(0x3ECCCCCDu);  // 0.4, 0x820C9F6C

  uiXuiElementGetChildById(self->scene.scene.handle, u"selectedItemText", &self->selectedItemText);
  uiXuiElementGetChildById(self->scene.scene.handle, u"cursorImage", &self->cursorImage);
  uiXuiElementGetChildById(self->scene.scene.handle, u"scrollUpArrowImage", &self->arrowImages[0]);
  uiXuiElementGetChildById(self->scene.scene.handle, u"scrollDownArrowImage", &self->arrowImages[1]);
  uiXuiElementGetChildById(self->scene.scene.handle, u"scrollLeftArrowImage", &self->arrowImages[2]);
  uiXuiElementGetChildById(self->scene.scene.handle, u"scrollRightArrowImage", &self->arrowImages[3]);
  uiXuiElementGetChildById(self->scene.scene.handle, u"visibleGridScene", &self->visibleGridScene);
  uiXuiElementGetChildById(self->visibleGridScene, u"totalGridScene", &self->totalGridScene);

  self->textureSlot = static_cast<db::dbTexture_s*>(asset::assetManOpen("aid_texture_pinata_ui_store_slot"));
  self->textureBorderTop = static_cast<db::dbTexture_s*>(asset::assetManOpen("aid_texture_pinata_ui_store_bordertop"));
  self->textureBorderTopLeft = static_cast<db::dbTexture_s*>(asset::assetManOpen("aid_texture_pinata_ui_store_bordertopleft"));
  self->textureSaleMarker = static_cast<db::dbTexture_s*>(asset::assetManOpen("aid_texture_pinata_ui_store_salemarker"));

  const entitySceneControlPinataStoreInst_s* shop = MainGardenShop();
  // The original also passes the visible cells (4 by 3), their size (128) and the window (640 by 360), which the grid's
  // own constants repeat.
  Store__InitialiseGrid(self, shop->numStoreSlots, shop->numItems);
  Store__PopulateList(self);
  StoreOpen() = self;
  uint32_t counter = kCountOwnPlayer;
  if (self->scene.scene.user != uiSystemInstGetUserIndex()) {
    self->scene.localPlayer = 1;
    counter = kCountOtherPlayer;
  } else {
    self->scene.localPlayer = 0;
  }
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    Increase(set, counter);
    Increase(set, kCountAll);
  }
  *app::appMainGetPauseDisable() += 1;
  *app::appMainGetNoControllerHaltDisable() += 1;
  return 1;
}
DETIP_NATIVE(sub_8263E3C0, Store__OnInit);

// Store::PopulateList(this): the items deleted, then one item made for every cell of the main garden's shop that has a
// tag (with the tag it had before a transmute, the store's variant), the selected item's text updated and no items
// marked for sale.
void Store__PopulateList(uiStore_s* self) {
  for (uiStoreItem_s* item = self->items.next; item != nullptr;) {
    uiStoreItem_s* next = item->link.next;
    Store__DeleteItem(self, item);
    item = next;
  }
  entitySceneControlPinataStoreInst_s* shop = MainGardenShop();
  const uint32_t across = shop->numStoreSlots;
  const uint32_t down = shop->numItems;
  for (uint32_t x = 0; x < across; ++x) {
    for (uint32_t y = 0; y < down; ++y) {
      const auto* tagEntry = CellItem(MainGardenShop(), x, y);
      const int32_t tag = tagEntry != nullptr ? tagEntry->tag : kNoTag;
      const auto* saleEntry = CellItem(MainGardenShop(), x, y);
      const int32_t variant = saleEntry != nullptr ? saleEntry->tagBeforeTransmute : kNoTag;
      if (tag == kNoTag) {
        continue;
      }
      uiStoreItem_s* item = New<uiStoreItem_s>();
      if (item != nullptr) {
        item = Store__Item__Item(item, tag, x, y, variant);
      }
      Store__AddItem(self, item);
    }
  }
  Store__UpdateSelectedItemText(self);
  self->saleMarkers = 0;
}
DETIP_NATIVE(sub_8263E6B8, Store__PopulateList);

// Store::RepositionStuff(this): the grid scrolled so the cursor's cell (between the current and the next cell while
// scrolling) stays in the visible cells, then the cursor image put over that cell.
void Store__RepositionStuff(uiStore_s* self) {
  const float cellWidth = self->cellWidth;
  const float cellHeight = self->cellHeight;
  float offsetX = static_cast<float>(self->curCursorItemX) * cellWidth;
  float offsetY = static_cast<float>(self->curCursorItemY) * cellHeight;
  if (self->isScrolling != 0) {
    const float count = self->scrollCount;
    const float nextX = static_cast<float>(self->nextCursorItemX) * cellWidth;
    const float nextY = static_cast<float>(self->nextCursorItemY) * cellHeight;
    const float t = count / static_cast<float>(self->scrollDuration);
    const float rest = 1.0f - t;
    const float restX = rest * offsetX;
    const float restY = rest * offsetY;
    offsetX = restX + nextX * t;
    offsetY = restY + nextY * t;
  }
  ml::mlVec pos = {};
  uiXuiElementGetPosition(self->totalGridScene, &pos);
  float x = pos.x;
  if (!(x + offsetX >= 0.0f)) {
    x = -offsetX;
    pos.x = x;
    uiXuiElementSetPosition(self->totalGridScene, &pos);
  }
  {
    const float width = self->cellWidth;
    const float right = width + offsetX;
    const float visible = static_cast<float>(self->visibleCellsAcross);
    if (!(right <= visible * width - x)) {
      x = visible * width - right;
      pos.x = x;
      uiXuiElementSetPosition(self->totalGridScene, &pos);
    }
  }
  float y = pos.y;
  if (!(y + offsetY >= 0.0f)) {
    y = -offsetY;
    pos.y = y;
    uiXuiElementSetPosition(self->totalGridScene, &pos);
  }
  {
    const float height = self->cellHeight;
    const float bottom = height + offsetY;
    const float visible = static_cast<float>(self->visibleCellsDown);
    if (!(bottom <= visible * height - y)) {
      y = visible * height - bottom;
      pos.y = y;
      uiXuiElementSetPosition(self->totalGridScene, &pos);
    }
  }
  ml::mlVec gridPos = {};
  uiXuiElementGetPosition(self->visibleGridScene, &gridPos);
  const float cursorX = gridPos.x + x;
  pos = {cursorX + offsetX, (gridPos.y + y) + offsetY, 0.0f};
  uiXuiElementSetPosition(self->cursorImage, &pos);
}
DETIP_NATIVE(sub_8263E848, Store__RepositionStuff);

// Store::UpdateSelectedItemText(this): the name of the item under the cursor (y times the width plus x along the list),
// none while scrolling or past the list's end; an item without a tag leaves the text as it is.
void Store__UpdateSelectedItemText(uiStore_s* self) {
  uiStoreItem_s* item = self->items.next;
  if (item != nullptr) {
    const int32_t wanted = self->curCursorItemY * self->totalCellsAcross + self->curCursorItemX;
    int32_t index = 0;
    while (index != wanted) {
      item = item->link.next;
      ++index;
      if (item == nullptr) {
        break;
      }
    }
  }
  if (item == nullptr || self->isScrolling != 0) {
    XuiTextElementSetText(&self->selectedItemText, u"");
    return;
  }
  const int32_t tag = item->tag;
  if (tag == kNoTag) {
    return;
  }
  XuiTextElementSetText(&self->selectedItemText, pinataobj::pinataobjGetLocName(tag));
}
DETIP_NATIVE(sub_8263EA70, Store__UpdateSelectedItemText);

// Store::OnPressing(this, source, key): unless already scrolling, the d-pad starts a scroll to the next cell within the
// grid (its right and left codes move along x as the original pairs them, up and down along y), and a scroll clears the
// selected item's text. Returns 0.
uint32_t Store__OnPressing(uiStore_s* self, [[maybe_unused]] uiXuiHandle source, uint32_t key) {
  if (self->isScrolling != 0) {
    return 0;
  }
  if (key == kKeyDpadRight) {
    const int32_t x = self->curCursorItemX;
    if (x > 0) {
      self->nextCursorItemX = x - 1;
      self->isScrolling = 1;
    }
  } else if (key == kKeyDpadLeft) {
    const int32_t x = self->curCursorItemX;
    if (x < self->totalCellsAcross - 1) {
      self->nextCursorItemX = x + 1;
      self->isScrolling = 1;
    }
  } else if (key == kKeyDpadUp) {
    const int32_t y = self->curCursorItemY;
    if (y > 0) {
      self->nextCursorItemY = y - 1;
      self->isScrolling = 1;
    }
  } else if (key == kKeyDpadDown) {
    const int32_t y = self->curCursorItemY;
    if (y < self->totalCellsDown - 1) {
      self->nextCursorItemY = y + 1;
      self->isScrolling = 1;
    }
  }
  if (self->isScrolling != 0) {
    XuiTextElementSetText(&self->selectedItemText, u"");
  }
  return 0;
}
DETIP_NATIVE(sub_8263F5A8, Store__OnPressing);

// StoreConfirmSale::CreateInstance(handle, out): a new confirm sale box (scene 73), its fields cleared.
int32_t StoreConfirmSale__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiStoreConfirmSale_s>(object, out, kConfirmSaleSceneId, StoreConfirmSaleGetFuncs(), [](uiStoreConfirmSale_s* box) {
    box->bubble = nullptr;
    box->wanted = 0;
    box->open = 0;
  });
}
DETIP_NATIVE(sub_8263F680, StoreConfirmSale__CreateInstance);

// Store::Item::Item(this, tag, x, y, variant): the item of a shop cell: its tag, its icon (the tag's stats icon, the
// dinosaur bones' own red or green texture in those stores, else the missing texture warning) opened and shown at 0.7
// scale, its cell, and no sale marker. Returns this.
uiStoreItem_s* Store__Item__Item(uiStoreItem_s* self, int32_t tag, uint32_t x, uint32_t y, int32_t variant) {
  uint8_t aid[8] = {};
  self->tag = tag;
  stats::statsManagerUnit_s* stats = stats::meLoadStats(tag);
  asset::statsCommonGetStatsAidFromTag("aid_texture_common_notexturewarning", aid);
  if (stats != nullptr) {
    if (stats->common != nullptr) {
      stats::statsCommonGetIconAid(stats->common, aid);
    }
    stats->refCount -= 1;
  }
  const int32_t bone = tag - kTagDinoSkull;
  if ((variant == kVariantRed || variant == kVariantGreen) && bone >= 0 && tag <= kTagDinoSpine) {
    game::gameAssetRefGetAid(kDinoBoneTextures[variant == kVariantGreen ? 1 : 0][bone], aid);
  }
  auto* texture = static_cast<db::dbTexture_s*>(asset::assetManOpen_821D1CD0(aid));
  self->texture = texture;
  self->image = CreateImage(texture, 0.0f, 0.0f, 0.0f, 1, nullptr, kItemScale, 0.0f);
  self->cellX = x;
  self->cellY = y;
  self->hasSaleMarker = 0;
  return self;
}
DETIP_NATIVE(sub_8263D4F0, Store__Item__Item);

// Store::InitialiseGrid(this, across, down): the grid laid out for a shop of across by down cells, 4 by 3 of them
// visible, 128 square: its 18 border pieces (the four corners round the 512 by 384 window at 384, 168, four top and
// bottom edges, three left and right ones), the window's size and place, a slot image per cell, and the four scroll
// arrows set beside the window (by the up arrow image's size and the window's position when they are images).
void Store__InitialiseGrid(uiStore_s* self, uint32_t across, uint32_t down) {
  ml::mlVec vec = {};
  self->cellWidth = kCellSize;
  self->cellHeight = kCellSize;
  const uint32_t cells = across * down;
  self->totalCellsAcross = static_cast<int32_t>(across);
  self->totalCellsDown = static_cast<int32_t>(down);
  self->visibleCellsAcross = kVisibleAcross;
  self->maxItems = static_cast<int32_t>(cells);
  self->visibleCellsDown = kVisibleDown;
  self->borderCount = static_cast<int32_t>(kStoreBorders);
  self->borderImages = NewArray<Ptr<uiXuiObject_s>>(kStoreBorders);

  uiXuiObject_s* parent = AsObject(&self->scene.scene.handle);
  const int32_t corner = static_cast<int32_t>(self->textureBorderTopLeft->width);
  const int32_t half = corner >> 1;
  const int32_t left = 384 - half;
  const int32_t top = 168 - half;
  const float x0 = static_cast<float>(left);
  const float y0 = static_cast<float>(top);
  const auto border = [&](uint32_t index, db::dbTexture_s* texture, float x, float y, float rotation) {
    self->borderImages[index] = CreateImage(texture, x, y, 0.0f, 1, parent, 1.0f, rotation);
  };
  border(0, self->textureBorderTopLeft, x0, y0, 0.0f);
  const float size = static_cast<float>(corner);
  const float x1 = size + x0 + kGridWidth;
  border(1, self->textureBorderTopLeft, x1, y0, kQuarterTurn);
  const float y1 = size + y0 + kGridHeight;
  border(2, self->textureBorderTopLeft, x0, y1, kMinusQuarterTurn);
  border(3, self->textureBorderTopLeft, x1, y1, kHalfTurn);

  vec.z = 0.0f;
  vec.y = y1;
  uint32_t index = 4;
  int32_t x = ml::fpu::ConvertToInt32TowardZero(static_cast<double>(static_cast<float>(half + left) + kEdgeStep));
  for (uint32_t edge = 0; edge < 4; ++edge, x += 128) {
    const float ex = static_cast<float>(x);
    border(index++, self->textureBorderTop, ex, y0, 0.0f);
    vec.x = ex;
    border(index++, self->textureBorderTop, ex, y1, kHalfTurn);
  }
  int32_t y = ml::fpu::ConvertToInt32TowardZero(static_cast<double>(static_cast<float>(half + top) + kEdgeStep));
  for (uint32_t edge = 0; edge < 3; ++edge, y += 128) {
    const float ey = static_cast<float>(y);
    vec.x = x0;
    vec.y = ey;
    border(index++, self->textureBorderTop, x0, ey, kMinusQuarterTurn);
    border(index++, self->textureBorderTop, x1, ey, kQuarterTurn);
  }

  support::CXuiElement_SetBounds(AsObject(&self->visibleGridScene), kGridWidth, kGridHeight);
  vec.x = kGridHeight;
  vec.z = 0.0f;
  vec.y = kGridY;
  uiXuiElementSetPosition(self->visibleGridScene, &vec);
  self->cellBackgroundImages = NewArray<Ptr<uiXuiObject_s>>(cells);
  for (int32_t row = 0; row < static_cast<int32_t>(down); ++row) {
    vec.z = 0.0f;
    const float cy = static_cast<float>(row) * kCellSize;
    vec.y = cy;
    for (int32_t column = 0; column < static_cast<int32_t>(across); ++column) {
      const float cx = static_cast<float>(column) * kCellSize;
      vec.x = cx;
      self->cellBackgroundImages[static_cast<uint32_t>(row) * across + static_cast<uint32_t>(column)] = CreateImage(self->textureSlot, cx, cy, 0.0f, 0, AsObject(&self->totalGridScene), 1.0f, 0.0f);
    }
  }

  // The up arrow image's size, else whatever the vector last held; the window's position, else the same.
  if (IsImage(self->arrowImages[0])) {
    uiXuiElementGetBounds(self->arrowImages[0], &vec.x, &vec.y);
  }
  float gridX;
  float gridY;
  if (IsImage(self->visibleGridScene)) {
    ml::mlVec grid = {};
    uiXuiElementGetPosition(self->visibleGridScene, &grid);
    gridX = grid.x;
    gridY = grid.y;
  } else {
    gridY = vec.y;
    gridX = vec.x;
  }
  float width = 0.0f;
  float height = 0.0f;
  XuiElementGetBounds(self->visibleGridScene, &width, &height);
  const float halfWidth = width * 0.5f;
  const float halfHeight = height * 0.5f;
  const float centreX = halfWidth + gridX - vec.x;
  const float centreY = halfHeight + gridY - vec.y;
  const float reachX = halfWidth + kArrowMargin;
  self->arrows[2] = NewArrow(&self->arrowImages[2], centreX - reachX, centreY, kArrowMinusOne, 0.0f);
  self->arrows[3] = NewArrow(&self->arrowImages[3], reachX + centreX, centreY, 1.0f, 0.0f);
  const float reachY = halfHeight + kArrowMargin;
  self->arrows[0] = NewArrow(&self->arrowImages[0], centreX, centreY - reachY, 0.0f, kArrowMinusOne);
  self->arrows[1] = NewArrow(&self->arrowImages[1], centreX, reachY + centreY, 0.0f, 1.0f);
}
DETIP_NATIVE(sub_8263D648, Store__InitialiseGrid);

// Store::AddItem(this, item): the item appended to the list and its image placed at the centre of its cell (by the count
// so far, rounded to whole pixels) in the grid. Returns 1, or 0 when the grid is full.
int32_t Store__AddItem(uiStore_s* self, uiStoreItem_s* item) {
  if (self->numItems >= self->maxItems) {
    return 0;
  }
  uiStoreItemLink_s* last = &self->items;
  if (self->items.next != nullptr) {
    do {
      last = &last->next->link;
    } while (last->next != nullptr);
  }
  last->next = item;
  item->link.prev = last;
  item->link.next = nullptr;
  const float cellHeight = self->cellHeight;
  const int32_t across = self->totalCellsAcross;
  const int32_t count = self->numItems;
  const float cellWidth = self->cellWidth;
  // The guest traps on a zero width and on INT32_MIN / -1 (twllei, twlgei); a shop never has either. Natively the row is
  // 0 there instead of a trap.
  const int32_t row = (across == 0 || (count == INT32_MIN && across == -1)) ? 0 : count / across;
  const int32_t column = static_cast<int32_t>(static_cast<uint32_t>(count) - static_cast<uint32_t>(row) * static_cast<uint32_t>(across));
  const int32_t px = ml::fpu::ConvertToInt32TowardZero(static_cast<double>(static_cast<float>(column) * cellWidth + cellWidth * 0.5f));
  const int32_t py = ml::fpu::ConvertToInt32TowardZero(static_cast<double>(static_cast<float>(row) * cellHeight + cellHeight * 0.5f));
  support::supportPinataXui_CXuiImageElement_SetPosX(item->image, ml::mlVec{static_cast<float>(px), static_cast<float>(py), 0.0f});
  CXuiElement__AddChild(&self->totalGridScene, uiXuiObjectGetHandle(item->image));
  ++self->numItems;
  return 1;
}
DETIP_NATIVE(sub_8263DED0, Store__AddItem);

// Store::OnTick(this, seconds): items the shop sold meanwhile sold here too (the list rebuilt); the sell button on with
// items marked; a scroll finished after its console frames (the cursor at its next cell); the item at the cursor gives the buy,
// item and mark buttons (none for the items that never sell, or for the other player); the scroll arrows shown where the
// grid reaches past the window, pulsing; the cursor turned, and the item at the cursor wobbling unless scrolling; the
// grid repositioned.
// Frame rate fix: the original scrolls, pulses, turns and wobbles by a fixed step a frame, so above 30 fps the shop's
// grid moved faster; each goes by the frame's length in console frames here.
void Store__OnTick(uiStore_s* self, float seconds) {
  const float frames = frame_rate::ConsoleFrames(seconds);
  entitySceneControlPinataStoreInst_s* shop = MainGardenShop();
  if (shop->okToSell != 0) {
    shop->okToSell = 0;
    bool sold = false;
    for (uiStoreItem_s* item = self->items.next; item != nullptr;) {
      const int32_t marked = item->hasSaleMarker;
      uiStoreItem_s* next = item->link.next;
      if (marked != 0) {
        entity::scenecontrol::entitySceneControlPinataStoreSellItem(shop, item->cellX, item->cellY);
        sold = true;
      }
      item = next;
    }
    if (sold) {
      Store__PopulateList(self);
    }
  }
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilitySell, self->saleMarkers != 0 ? 1u : 0u);
  if (self->isScrolling != 0) {
    const float count = self->scrollCount + frames;
    self->scrollCount = count;
    if (count >= static_cast<float>(self->scrollDuration)) {
      const int32_t nextX = self->nextCursorItemX;
      self->itemWobbleSI = 0.0f;
      const int32_t nextY = self->nextCursorItemY;
      self->isScrolling = 0;
      self->scrollCount = 0.0f;
      self->curCursorItemX = nextX;
      self->curCursorItemY = nextY;
      Store__UpdateSelectedItemText(self);
    }
  }
  uiStoreItem_s* item = CursorItem(self);
  if (item != nullptr) {
    garden::meSetTabEntryValue(reinterpret_cast<garden::gardenTabScene_s*>(&self->scene), 2, static_cast<int32_t>(item->hasSaleMarker != 0 ? kAbilityMark : kAbilityBuy));
  }
  const uint32_t has = item != nullptr ? 1u : 0u;
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityBuy, has);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityItem, has);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityMark, has);
  if (has != 0) {
    const int32_t tag = item->tag;
    if (tag == kTagNotForSale || tag == kTagNotForSale2) {
      XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityBuy, 0);
      XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityMark, 0);
    }
    if (self->scene.scene.user != uiSystemInstGetUserIndex()) {
      XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityBuy, 0);
      XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityMark, 0);
    }
  }

  ml::mlVec position = {};
  uiXuiElementGetPosition(self->totalGridScene, &position);
  const float gridX = position.x;
  const float gridY = position.y;
  self->arrows[0]->shown = gridY < 0.0f ? 1u : 0u;
  self->arrows[2]->shown = gridX < 0.0f ? 1u : 0u;
  const float cellHeight = self->cellHeight;
  const bool moreDown = gridY + static_cast<float>(self->totalCellsDown) * cellHeight > static_cast<float>(self->visibleCellsDown) * cellHeight;
  self->arrows[1]->shown = moreDown ? 1u : 0u;
  const float cellWidth = self->cellWidth;
  const float visibleWidth = static_cast<float>(self->visibleCellsAcross) * cellWidth;
  const bool moreRight = gridX + static_cast<float>(self->totalCellsAcross) * cellWidth > visibleWidth;
  self->arrows[3]->shown = moreRight ? 1u : 0u;

  self->arrowPulseSI += self->arrowPulseSISpeed * frames;
  const float pulseSin = static_cast<float>(std::sin(static_cast<double>(self->arrowPulseSI)));
  self->arrowPulse = self->arrowPulseMultiplier * pulseSin;
  for (Ptr<uiStoreArrow_s>& arrow : self->arrows) {
    Store__Arrow__Tick(arrow, self->arrowPulse);
  }
  const float cursorRot = self->cursorRotSpeed * frames + self->cursorRot;
  self->cursorRot = cursorRot;
  ml::mlQuat cursorQuat = {};
  d3dx::D3DXQuaternionRotationYawPitchRoll(&cursorQuat, 0.0f, 0.0f, cursorRot);
  if (IsImage(self->cursorImage)) {
    // The original writes the image's rotation and marks its transform changed (+240 bit 2).
    uiXuiElementSetRotation(self->cursorImage, &cursorQuat);
  }
  if (self->isScrolling == 0) {
    if (item != nullptr) {
      self->itemWobbleSI += self->itemWobbleSISpeed * frames;
      const float wobbleSin = static_cast<float>(std::sin(static_cast<double>(self->itemWobbleSI)));
      ml::mlQuat quat = {};
      d3dx::D3DXQuaternionRotationYawPitchRoll(&quat, 0.0f, 0.0f, self->itemWobbleMultiplier * wobbleSin);
      uiXuiElementSetRotation(uiXuiObjectGetHandle(item->image), &quat);
    }
  } else if (item != nullptr) {
    ml::mlQuat quat = {};
    d3dx::D3DXQuaternionRotationYawPitchRoll(&quat, 0.0f, 0.0f, 0.0f);
    uiXuiElementSetRotation(uiXuiObjectGetHandle(item->image), &quat);
  }
  Store__RepositionStuff(self);
}
DETIP_NATIVE(sub_8263EB10, Store__OnTick);

// Store::GameMessageHandler(this, msg): the pinata scene's own handler first. Then 660 closes the store unless its parent
// stays open (that one unhandled), 315 closes it for the other player, and on a game message (295): 9 marks the item at
// the cursor for sale (its marker shown, 64 lower right for tag 1627; never items 208 and 719), 104 unmarks it, 83 buys
// it (unpacked from the shop for the pressing player, the store closing when it worked) and 103 asks to confirm the sale
// of the marked items with their value (the confirm sale scene opened, its object kept).
void Store__GameMessageHandler(uiStore_s* self, obj::objMsg_s* msg) {
  XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
  const uint32_t id = msg->id;
  if (id == kMsgParentClosed) {
    auto* closing = reinterpret_cast<support::supportPinataMsgProposeAlertsBarSwitch_s*>(msg);
    if (closing->a != 0) {
      closing->accepted = 0;
      return;
    }
    XuiClass_Scene__Close(&self->scene.scene);
    return;
  }
  if (id == kMsgPlayerLeft) {
    if (self->scene.scene.user != uiSystemInstGetUserIndex()) {
      XuiClass_Scene__Close(&self->scene.scene);
    }
    return;
  }
  if (id != kMsgGame) {
    return;
  }
  const auto* choice = reinterpret_cast<const support::supportPinataMsgAction_s*>(msg);
  switch (choice->action != nullptr ? choice->action->action : kNoAction) {
    case kAbilityBuy: {
      uiStoreItem_s* item = CursorItem(self);
      if (item == nullptr) {
        return;
      }
      const int32_t tag = item->tag;
      if (tag == kTagNotForSale || tag == kTagNotForSale2) {
        return;
      }
      item->hasSaleMarker = 1;
      ml::mlVec position = {};
      uiXuiElementGetPosition(uiXuiObjectGetHandle(item->image), &position);
      if (item->tag == kTagLargeIcon) {
        position.x += kEdgeStep;
        position.y += kEdgeStep;
      }
      uiXuiObject_s* marker = CreateImage(self->textureSaleMarker, position.x, position.y, position.z, 0, nullptr, kSaleMarkerScale, 0.0f);
      item->saleMarker = marker;
      CXuiElement__AddChild(&self->totalGridScene, uiXuiObjectGetHandle(marker));
      ++self->saleMarkers;
      return;
    }
    case kAbilityItem: {
      uiStoreItem_s* item = CursorItem(self);
      entitySceneControlPinataStoreInst_s* shop = MainGardenShop();
      if (item == nullptr) {
        return;
      }
      if (entity::scenecontrol::entitySceneControlPinataStoreUnpackAvatar(shop, item->cellX, item->cellY, choice->flag) != nullptr) {
        XuiClass_Scene__Close(&self->scene.scene);
      }
      return;
    }
    case kAbilitySell: {
      entitySceneControlPinataStoreInst_s* shop = MainGardenShop();
      self->saleValue = 0;
      for (uiStoreItem_s* item = self->items.next; item != nullptr;) {
        const int32_t marked = item->hasSaleMarker;
        uiStoreItem_s* next = item->link.next;
        if (marked != 0) {
          const auto* cell = CellItem(shop, item->cellX, item->cellY);
          uint32_t value = 0;
          if (cell != nullptr && cell->tag != kNoTag) {
            value = static_cast<uint32_t>(cell->saleValue);
          }
          self->saleValue += value;
        }
        item = next;
      }
      char16_t* text = uiTextBuffer();
      text[0] = 0;
      char name[128];
      uint8_t locText[8] = {};
      asset::assetIdPrintf(name, "aid_loctext_pinata_text_pip_confirmation_store_sellitems");
      asset::statsCommonGetStatsAidFromTag(name, locText);
      const uint32_t value = self->saleValue;
      const char16_t* format = uiLocTextGetTextById(locText, "pip", "confirm");
      gl::glStringUnicodePrintf(text, kUiTextBufferSize, format, value);
      uiStoreConfirmSaleInit_s init = {};
      init.text = text;
      uiXuiSystem_s* system = uiSystemInstGetXuiSystem();
      const uint32_t handle = uiXuiSystemOpenScene(system, kConfirmSaleSceneId, &init, uiSystemInstGetUserIndex(), self->scene.scene.owner, 0, 0xFFFFFFFFu, 0, 0, 0, 0);
      const uiXuiHandle scene = uiXuiHandleManagerGetObj(system->handleManager, handle);
      self->confirmSale = static_cast<uiStoreConfirmSale_s*>(ObjectOfClass(scene, gConfirmSaleClass, u"StoreConfirmSale", u"XuiScene"));
      return;
    }
    case kAbilityMark: {
      uiStoreItem_s* item = CursorItem(self);
      if (item == nullptr) {
        return;
      }
      uiXuiObject_s* marker = item->saleMarker;
      item->hasSaleMarker = 0;
      if (uiXuiObjectGetHandle(marker) != 0) {
        uiXuiDestroyObject(uiXuiObjectGetHandle(marker));
      }
      --self->saleMarkers;
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_8263EF90, Store__GameMessageHandler);

}  // namespace detip::native::ui
