#pragma once

// ui_game, native: the saved alerts (stage 1 game/ui/ui_game_alert.cpp), what the journal keeps of an alert and shows
// again. Their own header so the pending headers of the alert scenes can include it alone.

#include <cstddef>
#include <cstdint>

#include "platform/platform_win32.h"

namespace detip::native::ui {

// ---------------------------------------------------------------------------------------------------------------------
// The saved alerts (what the journal keeps of an alert and shows again)
// ---------------------------------------------------------------------------------------------------------------------

// The kinds of saved alert, and the size of each (the guest's byte counts: a saved alert is copied and saved as its
// bytes, the player's alerts keep it whole).
inline constexpr uint32_t kSavedAlertAward = 1;
inline constexpr uint32_t kSavedAlertKind2 = 2;
inline constexpr uint32_t kSavedAlertFight = 3;
inline constexpr uint32_t kSavedAlertFirstSighting = 4;
inline constexpr uint32_t kSavedAlertMail = 5;
inline constexpr uint32_t kSavedAlertKinds = 5;

// What every saved alert starts with: its kind, its size, the garden's time of day when it was made (a quiet NaN
// without a running clock), the garden's day (counted from 1, 0 without a garden) and the player profile's word the
// original reads at +716.
struct uiGameAlertSaved_s {
  uint32_t kind;   // +0x00 kSavedAlert*
  uint32_t size;   // +0x04 the bytes of the whole saved alert
  float time;      // +0x08
  uint32_t day;    // +0x0C
  uint32_t count;  // +0x10
};

// Kind 1, an award: the position argument its pip is shown with, and the award's aid.
struct uiGameAlertSavedAward_s {
  uiGameAlertSaved_s head;
  uint32_t unknown_14;
  uint8_t pipAid[8];        // +0x18
  uint8_t awardAid[8];      // +0x20
};

// Kind 3, a fight: the two fighters' tags.
struct uiGameAlertSavedFight_s {
  uiGameAlertSaved_s head;
  int32_t tagA;             // +0x14
  int32_t tagB;             // +0x18
  uint32_t unknown_1C;
};

// Kind 4, a first sighting: the species.
struct uiGameAlertSavedFirstSighting_s {
  uiGameAlertSaved_s head;
  int32_t tag;              // +0x14
};

// Kind 5, a mail: its sender, its text, when it was sent, whether the player received it (clear for mail the player
// sent) and the mail's kind.
inline constexpr uint32_t kSavedMailSenderChars = 16;
inline constexpr uint32_t kSavedMailTextChars = 256;
struct uiGameAlertSavedMail_s {
  uiGameAlertSaved_s head;
  char16_t sender[kSavedMailSenderChars];  // +0x014
  char16_t text[kSavedMailTextChars];      // +0x034
  platform::SystemTime_s sent;             // +0x234
  uint32_t received;                       // +0x244
  int32_t kind;                            // +0x248
};

// The guest sizes of the kinds 1 to 5.
inline constexpr uint32_t kSavedAlertSizes[kSavedAlertKinds] = {40, 40, 32, 24, 588};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiGameAlertSaved_s) == 20 && sizeof(uiGameAlertSavedAward_s) == 40 && sizeof(uiGameAlertSavedFight_s) == 32);
static_assert(sizeof(uiGameAlertSavedFirstSighting_s) == 24 && sizeof(uiGameAlertSavedMail_s) == 588 && offsetof(uiGameAlertSavedMail_s, received) == 580);
#endif

}  // namespace detip::native::ui
