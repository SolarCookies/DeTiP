#pragma once

// ui_xui_ingame_live_coop_hud, native: the struct of CoOpHud (scene 26, or scene 106 for the competition's disabled
// hud; stage 1 ui_xui_ingame_live/ui_xui_ingame_live_coop/ui_xui_ingame_live_coop_hud.cpp), the co-op hud where a
// second player joins and picks which gamer tag to act for, with the cursor that walks up and down the gamer tags. The
// competition's stand in (ui_xui_ingame_competition_pending.h) keeps the same size and offsets; the fields it names
// selectedTag, active and prompt are the cursor's index, pressed word and icon here. Offsets in the comments are the
// guest's.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

struct cursorMarker_s;

}  // namespace detip::native::cursor

namespace detip::native::ui {

struct uiCoOpHud_s;
struct uiXuiGamerTag_s;  // a gamer tag control (XuiClassPinataGamerTag, ui_xui_class_pinata_views_types.h)

inline constexpr uint32_t kCoOpHudTags = 4;

// CoOpHudCursor (60 bytes at the hud's +476): its hud, the gamer tag it is on, the up and down buttons, whether it
// moves and whether it is pressed (the hud active), its icon and texture, its position and the wanted one, its spin.
struct uiCoOpHudCursor_s {
  Ptr<uiCoOpHud_s> hud;          // +0x00
  int32_t index;                 // +0x04 the gamer tag acted for (the hud's +480)
  uiXuiHandle buttonUp;          // +0x08 "cursor_button_U"
  uiXuiHandle buttonDown;        // +0x0C "cursor_button_D"
  int32_t moving;                // +0x10 (the hud's +492)
  int32_t pressed;               // +0x14 the hud is active (the hud's +496)
  uiXuiHandle icon;              // +0x18 "cursor_icon", the hud's prompt (+500)
  Ptr<const void> texture;       // +0x1C the alerts cursor texture (open asset data)
  ml::mlVec position;            // +0x20
  ml::mlVec wanted;              // +0x2C
  float spin;                    // +0x38
};

// CoOpHud (580 bytes): the joining player's marker, the cursor, whether the hud is the disabled one, the gamer tags
// shown and their players' session members (-2 for none), the four gamer tags ("pic1" to "pic4", the fourth the own
// player's), the cursor's x, the first tag's y and the step between tags, and the message showing (-1 none).
struct uiCoOpHud_s {
  uiXuiScenePinata_s scene;
  Ptr<cursor::cursorMarker_s> player;       // +472
  uiCoOpHudCursor_s cursor;                 // +476
  int32_t disabled;                         // +536
  int32_t tagCount;                         // +540
  int8_t tagKeys[kCoOpHudTags];             // +544
  Ptr<uiXuiGamerTag_s> tags[kCoOpHudTags];  // +548
  float tagX;                               // +564
  float tagY;                               // +568
  float tagStep;                            // +572
  int32_t message;                          // +576
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiCoOpHudCursor_s) == 60 && offsetof(uiCoOpHudCursor_s, icon) == 24 && offsetof(uiCoOpHudCursor_s, spin) == 56);
static_assert(sizeof(uiCoOpHud_s) == 580 && offsetof(uiCoOpHud_s, cursor) == 476 && offsetof(uiCoOpHud_s, disabled) == 536 && offsetof(uiCoOpHud_s, tags) == 548 && offsetof(uiCoOpHud_s, message) == 576);
#endif

}  // namespace detip::native::ui
