#pragma once

// ui_xui_ingame_bag_display, native: what the bag display calls that has no native version yet, besides the border
// files' pending header. Declared only, with the guest symbol or address each stands for.

#include <cstdint>

namespace detip::native::gl {

// glStringCompare(a, b) (sub_822276D0): 0 when the strings are the same. (As in actor_body_pending.h.)
int32_t glStringCompare(const char* a, const char* b);

}  // namespace detip::native::gl

namespace detip::native::ui {

// uiGameShowCredits(user) (sub_825B43D8) and uiGameCloseCredits() (sub_825B44D0): the credits shown and closed. (As in
// entity_scenecontrol_pinata_slotmachine_pending.h.)
void uiGameShowCredits(uint32_t a);
void uiGameCloseCredits();

// uiGameCanShowBagButton(remote) (sub_825AFAD8): whether the bag's button may show (for a cursor of another user when
// remote is set).
int32_t uiGameCanShowBagButton(uint32_t remote);

// The ui system's last chosen bag item of each bag shop (the words at 0x83DBD6A4, by the bag's shop less 39). Written
// inline; natively in ui_game_access.cpp.
int32_t* uiGameGetLastBagItem(uint32_t index);

}  // namespace detip::native::ui
