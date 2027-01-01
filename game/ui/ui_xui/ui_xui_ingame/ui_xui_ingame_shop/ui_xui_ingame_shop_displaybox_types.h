#pragma once

// ui_xui_ingame_shop_displaybox, native: the struct of ShopDisplayBox (scene 86, stage 1
// ui_xui_ingame_shop/ui_xui_ingame_shop_displaybox.cpp), the shop's display box: the item's name, cost and the amount
// bought or sold, sliding in and out as the shop wants it, and the shop keeper's speech bubble. Offsets in the comments
// are the guest's.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::pinataactor {

struct pinataactorSpeechPhrase_s;

}  // namespace detip::native::pinataactor

namespace detip::native::ui {

struct uiShopDisplayBox_s;

// ShopDisplayBox (552 bytes): its texts, icons and groups, the speech bubble and the scale the speech group grows to, two
// open assets (the second the icon's, which supportPinataXuiImageSetAsset sets), the phrase spoken, and the slide: whether
// the box is shown and sliding, and its y on screen, off screen and the one it slides to. The support module's two XUI
// setters fill its amount text (+476) and its icon (+488, the data at +520).
struct uiShopDisplayBox_s {
  uiXuiScenePinata_s scene;
  uint32_t unknown_1D8;                                    // +472
  uiXuiHandle amountText;                                  // +476 "CurrentBuySellAmountText"
  uiXuiHandle costText;                                    // +480 "ItemCostText"
  uiXuiHandle nameText;                                    // +484 "ItemNameText"
  uiXuiHandle iconItem;                                    // +488
  uiXuiHandle groupItem;                                   // +492
  uiXuiHandle groupBackground;                             // +496
  uiXuiHandle groupSpeech;                                 // +500
  uiXuiHandle iconAssistant;                               // +504
  Ptr<uiXuiSpeechBubble_s> bubble;                         // +508
  float bubbleScale;                                       // +512 the scale the speech group grows to
  Ptr<const void> unitA;                                   // +516
  Ptr<void> unitB;                                         // +520 the icon's asset data
  Ptr<pinataactor::pinataactorSpeechPhrase_s> phrase;      // +524 the shop keeper's speech phrase
  int32_t speakWhenGrown;                                  // +528
  uint32_t shown;                                          // +532 the box is on screen
  int32_t sliding;                                         // +536
  float shownY;                                            // +540
  float hiddenY;                                           // +544
  float targetY;                                           // +548
};

// ShopDisplayBox's table: the scene's, then whether the shop wants the box shown (+0x9C).
using uiShopDisplayBoxWantedFunc = uint32_t (*)(uiShopDisplayBox_s* self);
struct uiShopDisplayBoxFuncs_s {
  uiXuiSceneFuncs_s scene;
  Fn<uiShopDisplayBoxWantedFunc> wanted;  // +0x9C
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiShopDisplayBox_s) == 552 && offsetof(uiShopDisplayBox_s, bubble) == 508 && offsetof(uiShopDisplayBox_s, phrase) == 524 && offsetof(uiShopDisplayBox_s, targetY) == 548);
static_assert(sizeof(uiShopDisplayBoxFuncs_s) == 160);
#endif

}  // namespace detip::native::ui
