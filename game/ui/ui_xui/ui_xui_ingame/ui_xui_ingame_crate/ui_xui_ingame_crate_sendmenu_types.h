#pragma once

// ui_xui_ingame_crate_sendmenu, native: the structs of the crate's send menu (CrateSendMenu, scene 78: pick a friend to
// send the crate to, or type a message for it) and of the crate's display box (CrateDisplayBox, scene 79: a shop display
// box showing what the crate holds), stage 1 ui_xui_ingame_crate/ui_xui_ingame_crate_sendmenu.cpp. Offsets in the
// comments are the guest's.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_crate/ui_xui_ingame_crate_sendmenu_init.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_displaybox_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::live {

struct liveFriendsListInst_s;                      // a friends list (game/live/live_types.h)
using liveFriendsList_s = liveFriendsListInst_s;

}  // namespace detip::native::live

namespace detip::native::ui {

struct uiCrateDisplayBox_s;
struct uiXuiBlockList_s;          // the gamer tag list (XuiClassPinataGamertagList, ui_xui_class_pinata_lists_types.h)
struct uiXuiGamertagListEntry_s;  // one of its entries: the xuid, the gamer tag and whether it is the user's

// CrateDisplayBox (560 bytes): a shop display box and the aid of the "questionmark" texture shown for an unknown item.
struct uiCrateDisplayBox_s {
  uiShopDisplayBox_s box;
  uint8_t questionMark[8];   // +552
};

// CrateDisplayBox's table: the display box's (its +0x9C answers whether a send menu may open), then the item's texture
// set (+0xA0).
using uiCrateDisplayBoxSetTextureFunc = uint32_t (*)(uiCrateDisplayBox_s* self, const uint8_t* aid);
struct uiCrateDisplayBoxFuncs_s {
  uiShopDisplayBoxFuncs_s box;
  Fn<uiCrateDisplayBoxSetTextureFunc> setItemTexture;  // +0xA0
};

// The modes of the send menu: loading the friends, picking a friend, typing a message, sent.
inline constexpr uint32_t kCrateSendMenuLoading = 1;
inline constexpr uint32_t kCrateSendMenuPicking = 2;
inline constexpr uint32_t kCrateSendMenuTyping = 3;
inline constexpr uint32_t kCrateSendMenuSent = 4;

inline constexpr uint32_t kCrateMessageChars = 256;

// CrateSendMenu (1024 bytes).
struct uiCrateSendMenu_s {
  uiXuiScenePinata_s scene;
  uint32_t mode;                                // +472 kCrateSendMenu*
  Ptr<avatar::avatarInst_s> crate;              // +476 the crate being sent, null once it is gone
  Ptr<live::liveFriendsList_s> friends;         // +480
  Ptr<uiXuiBlockList_s> gamertagList;           // +484
  Ptr<uiXuiGamertagListEntry_s> gamertag;       // +488 the friend picked
  uint32_t alert;                               // +492 the confirmation alert's game event, -1 for none
  Fn<uiCrateSendFunc> send;                     // +496
  Ptr<void> context;                            // +500
  char16_t message[kCrateMessageChars];         // +504 the message typed for the crate
  uiXuiHandle noFriendsLabel;                   // +1016
  uint32_t userOnly;                            // +1020 the list holds the user alone
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiCrateDisplayBox_s) == 560 && sizeof(uiCrateDisplayBoxFuncs_s) == 164);
static_assert(sizeof(uiCrateSendMenu_s) == 1024 && offsetof(uiCrateSendMenu_s, message) == 504 && offsetof(uiCrateSendMenu_s, noFriendsLabel) == 1016);
#endif

}  // namespace detip::native::ui
