#pragma once

// cursor_marker_shop, native: the marker in a shop (stage 1 game/cursor/cursor_marker/cursor_marker_shop.cpp): billing
// and unbilling the player for marked items, unmarking items and the doctor's and tinker's markups, the display box's
// speech and float icon, the markup and checkout buttons, selling and buying at the checkout, placing a bought item,
// the undo of one or all marked items, leaving the shop, and the sell and callout ui for a new cursor target.
//
// The service index the functions take (`service`) is the shop the cursor's player uses (0 to 8; 2 the doctor, 6 the
// tinker, 8 the post office), the index of its list of marked items. Where callers declared a function before it was
// native, the signature here is theirs (support_pinata_shop_pending.h, cursor_cookiecutter_pending.h, garden_pending.h).

#include <cstdint>

#include "game/cursor/cursor_marker_types.h"
#include "game/cursor/cursor_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::ds {

struct dsList2_s;

}  // namespace detip::native::ds

namespace detip::native::cursor {

// A shop's list of the items its player marked (shop 0 to 8; the services' workspace, which stage 1 indexes inline at
// 0x83DC1FA8): the shop's controller empties it as the shop opens, the host's shop reply as the player goes back.
ds::dsList2_s* cursorMarkerShopGetList(int32_t shop);

// The marker's words the shop's controller writes inline (cursor_marker_access.cpp): whether the shop was entered by a
// shortcut (+840, fromShop) and whether what the marker places came from the slot machine, which is told and gone
// back to once it is placed (+348, shopShortcut; set for the hunter's fetched animal).
uint32_t* cursorMarkerGetShopShortcut(cursorMarker_s* marker);
uint32_t* cursorMarkerGetHuntedItem(cursorMarker_s* marker);

// Billing, unbilling and the display box's speeches.
void cursorMarkerShopPerformSpecialPostPlacementAction(cursorMarker_s* marker);
void cursorMarkerShopShowMarkSpeech(cursorMarker_s* marker);
void cursorMarkerShopShowUnmarkSpeech(cursorMarker_s* marker);
void cursorMarkerShopUpdateUIAfterUnmarkingItem(cursorMarker_s* marker, uint32_t service, avatar::avatarInst_s* avatar);
void cursorMarkerShopBillPlayerForSelectedItem(cursorMarker_s* marker);
void cursorMarkerShopUnBillPlayerForItem(cursorMarker_s* marker, avatar::avatarInst_s* avatar, uint32_t service, const int32_t* cost);
void cursorMarkerShopUnBillPlayerForSelectedItem(cursorMarker_s* marker, avatar::avatarInst_s* avatar, int32_t cost);
void cursorMarkerShopDebugOrHunterPlacementComplete(cursorMarker_s* marker);

// Unmarking a doctor's or tinker's item (returns the cost its list entry held) and the ui of a callout markup.
int32_t cursorMarkerShopUnMarkItemForDoctorOrTinker(cursorMarker_s* marker, avatar::avatarInst_s* avatar, uint32_t remote);
void cursorMarkerShopUpdateUIForCalloutMarkup(cursorMarker_s* marker, avatar::avatarInst_s* avatar);

// Back to buying, and buying fertiliser.
void cursorMarkerShopReturnToBuying(cursorMarker_s* marker);
void cursorMarkerShopBuyFertiliser(cursorMarker_s* marker);

// Unmarking items and an item leaving the list, the doctor's and tinker's markup, the total given back, back to
// selling and the clean up after a shortcutted shop.
void cursorMarkerShopUnMarkItem(cursorMarker_s* marker, avatar::avatarInst_s* avatar);
void cursorMarkerShopMarkItemForDoctorOrTinker(cursorMarker_s* marker, avatar::avatarInst_s* item);
void cursorMarkerShopReturnToSelling(cursorMarker_s* marker, avatar::avatarInst_s* target);
void cursorMarkerShopHandleItemOnListBeingRemoved(cursorMarker_s* marker, int32_t data, avatar::avatarInst_s* avatar, uint32_t service);
void cursorMarkerShopUnBillAll(cursorMarker_s* marker);
void cursorMarkerShopCleanUpAfterLeavingShortcutted(cursorMarker_s* marker);

// The markup interface actions, the checkout button, whether a callout markup is possible and the float icon.
void cursorMarkerShopUpdateCheckOutButton(cursorMarker_s* marker, avatar::avatarInst_s* avatar, uint32_t mode);
void cursorMarkerShopPerformMarkupInterfaceActions(cursorMarker_s* marker, avatar::avatarInst_s* avatar, uint32_t a, uint32_t b, uint32_t first);
uint32_t cursorMarkerShopIsAbleToMarkupItemForDoctorOrTinker(cursorMarker_s* marker);
void cursorMarkerShopDisplayShopFloatIcon(cursorMarker_s* marker);

// Selling at the checkout, the ui after an item leaves the list, and back to the shop's items.
uint32_t cursorMarkerShopCheckoutSell(cursorMarker_s* marker);
void cursorMarkerShopUpdateUiForItemBeingRemoved(cursorMarker_s* marker, uint32_t service);
uint32_t cursorMarkerShopReturnToItems(cursorMarker_s* marker);

// Buying at the checkout, placing a bought item, the undo of one or all marked items, leaving the shop, and the ui for a
// new cursor target. PlaceItem's data (the action's data) is not read.
void cursorMarkerShopCheckoutBuy(cursorMarker_s* marker);
uint32_t cursorMarkerShopIsAbleToBuyItem(cursorMarker_s* marker, avatar::avatarInst_s* item);
void cursorMarkerShopMarkItemForSale(cursorMarker_s* marker, avatar::avatarInst_s* item);
avatar::avatarInst_s* cursorMarkerShopPlaceItem(cursorMarker_s* marker, const void* data, uint32_t plantAfterBuy, uint32_t bait);
void cursorMarkerShopExit(cursorMarker_s* marker, uint32_t a);
void cursorMarkerShopUndoSingle(cursorMarker_s* marker);
void cursorMarkerShopUndoAll(cursorMarker_s* marker, void* target);
void cursorMarkerShopUpdateSellUIForNewCursorTarget(cursorMarker_s* marker, avatar::avatarInst_s* target);
void cursorMarkerShopUpdateCalloutUIForNewCursorTarget(cursorMarker_s* marker, avatar::avatarInst_s* target);

}  // namespace detip::native::cursor
