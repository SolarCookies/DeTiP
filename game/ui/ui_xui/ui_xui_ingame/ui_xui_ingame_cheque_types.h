#pragma once

// ui_xui_ingame_cheque, native: the struct of Cheque (scene 121, stage 1 ui_xui_ingame_cheque.cpp), the cheque a
// visiting player's money comes on. Offsets in the comments are the guest's.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::ui {

// The block the cheque is opened with: the amount and the payer's gamertag.
struct uiChequeInit_s {
  uint32_t amount;                 // +0
  Ptr<const char16_t> gamertag;    // +4
};

// Cheque (480 bytes): the seconds before it closes by itself and the money not paid yet.
struct uiCheque_s {
  uiXuiScenePinata_s scene;
  float timeLeft;                  // +472
  uint32_t amount;                 // +476
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiCheque_s) == 480 && offsetof(uiCheque_s, amount) == 476);
#endif

}  // namespace detip::native::ui
