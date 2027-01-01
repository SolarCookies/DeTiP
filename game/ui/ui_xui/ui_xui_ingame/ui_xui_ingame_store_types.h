#pragma once

// ui_xui_ingame_store, native: the structs of the store scene (Store, scene 72, stage 1 ui_xui_ingame_store.cpp): a
// scrolling grid of the shop's items with a cursor, scroll arrows and the selected item's name. Offsets in the comments
// are the guest's.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_messagebox_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::db {

struct dbTexture_s;

}  // namespace detip::native::db

namespace detip::native::ui {

struct uiStoreItem_s;
struct uiXuiObject_s;  // an XUI element object the support module makes (its handle first)

// The links of the store's item list: the item before (the store's list head for the first) and the item after.
struct uiStoreItemLink_s {
  Ptr<uiStoreItemLink_s> prev;   // +0
  Ptr<uiStoreItem_s> next;       // +4
};

// Store::Item (36 bytes): a node of the item list: its tag (1 for none), its icon's texture and image, its sale marker
// and the shop cell it shows.
struct uiStoreItem_s {
  uiStoreItemLink_s link;            // +0
  int32_t tag;                       // +8
  Ptr<db::dbTexture_s> texture;      // +12
  Ptr<uiXuiObject_s> image;          // +16
  Ptr<uiXuiObject_s> saleMarker;     // +20
  uint32_t cellX;                    // +24
  uint32_t cellY;                    // +28
  int32_t hasSaleMarker;             // +32
};

// Store::Arrow (36 bytes): the arrow image's handle field, its position, its velocity, whether it shows and its opacity.
struct uiStoreArrow_s {
  Ptr<uiXuiHandle> image;            // +0
  ml::mlVec position;                // +4
  ml::mlVec velocity;                // +16
  uint8_t shown;                     // +28
  uint8_t unknown_1D[3];
  float opacity;                     // +32
};

inline constexpr uint32_t kStoreArrows = 4;   // up, down, left and right
inline constexpr uint32_t kStoreBorders = 18;

// Store (668 bytes): whether it is the other player's (the pinata scene's +468), the store's avatar, the arrows, the
// item list, the textures and elements, the grid, the cursor's cells and scroll, the cursor's turn, the wobble and the
// arrows' pulse, the border and cell images, the confirm sale box, the sale's value and the items marked for sale.
struct uiStore_s {
  uiXuiScenePinata_s scene;                      // its localPlayer (+468) is set for the other player's store
  Ptr<avatar::avatarInst_s> storeAvatar;         // +472 the first word of the init data
  Ptr<uiStoreArrow_s> arrows[kStoreArrows];      // +476
  uiStoreItemLink_s items;                       // +492 the list head (its next, +496, the first item)
  int32_t numItems;                              // +500
  Ptr<db::dbTexture_s> textureSlot;              // +504
  Ptr<db::dbTexture_s> textureBorderTop;         // +508
  Ptr<db::dbTexture_s> textureBorderTopLeft;     // +512
  Ptr<db::dbTexture_s> textureSaleMarker;        // +516
  uiXuiHandle selectedItemText;                  // +520
  uiXuiHandle cursorImage;                       // +524
  uiXuiHandle arrowImages[kStoreArrows];         // +528 up, down, left, right
  uiXuiHandle visibleGridScene;                  // +544
  uiXuiHandle totalGridScene;                    // +548
  int32_t totalCellsAcross;                      // +552
  int32_t totalCellsDown;                        // +556
  int32_t maxItems;                              // +560
  int32_t visibleCellsAcross;                    // +564
  int32_t visibleCellsDown;                      // +568
  float cellWidth;                               // +572
  float cellHeight;                              // +576
  int32_t curCursorItemX;                        // +580
  int32_t curCursorItemY;                        // +584
  int32_t nextCursorItemX;                       // +588
  int32_t nextCursorItemY;                       // +592
  uint8_t isScrolling;                           // +596
  uint8_t unknown_255[3];
  float scrollCount;                             // +600 console frames scrolled (an int32_t of frames in the original)
  int32_t scrollDuration;                        // +604
  float cursorRot;                               // +608
  float cursorRotSpeed;                          // +612
  float itemWobbleSI;                            // +616
  float itemWobbleSISpeed;                       // +620
  float itemWobbleMultiplier;                    // +624
  float arrowPulseSI;                            // +628
  float arrowPulseSISpeed;                       // +632
  float arrowPulseMultiplier;                    // +636
  float arrowPulse;                              // +640
  int32_t borderCount;                           // +644
  Ptr<Ptr<uiXuiObject_s>> borderImages;          // +648 kStoreBorders of them
  Ptr<Ptr<uiXuiObject_s>> cellBackgroundImages;  // +652 across times down of them
  Ptr<uiStoreConfirmSale_s> confirmSale;         // +656
  uint32_t saleValue;                            // +660
  int32_t saleMarkers;                           // +664 the items marked for sale (the list is clean when 0)
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiStoreItem_s) == 36 && sizeof(uiStoreArrow_s) == 36 && offsetof(uiStoreArrow_s, shown) == 28);
static_assert(sizeof(uiStore_s) == 668 && offsetof(uiStore_s, items) == 492 && offsetof(uiStore_s, selectedItemText) == 520 && offsetof(uiStore_s, totalCellsAcross) == 552);
static_assert(offsetof(uiStore_s, isScrolling) == 596 && offsetof(uiStore_s, borderImages) == 648 && offsetof(uiStore_s, saleMarkers) == 664);
#endif

}  // namespace detip::native::ui
