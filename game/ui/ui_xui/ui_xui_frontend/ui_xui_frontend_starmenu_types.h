#pragma once

// ui_xui_frontend_starmenu, native: the structures the star menu's front end part (stage 1
// ui_xui_frontend_starmenu.cpp) adds to the star menu's own (ui_xui_ingame_starmenu_types.h): a save game slot of the
// front end's save game list and the two objects a slot may hold. Fields keep the guest's order; the sizes are asserted
// in 32 bit mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/fs/fs_pending.h"

namespace detip::native::ui {

// The objects a save game slot holds (+312 and +316), which no native module lays out yet: the slot lets go of them
// through the accessors of ui_xui_frontend_starmenu_pending.h. Nothing in the front end sets them; the slots it makes
// hold null.
struct uiStarMenuSaveThumbnail_s;
struct uiStarMenuSaveTexture_s;

// A save game slot (920 bytes on the guest, a block of the menu's saveList): the save's slot number, its content as
// the enumeration found it, the two objects above, its name ("req%d", the slots counted so far) and the text the menu
// shows for it ("%s" of the content's display name).
inline constexpr uint32_t kStarMenuSaveNameChars = 32;
inline constexpr uint32_t kStarMenuSaveDescriptionChars = 256;
struct uiStarMenuSaveEntry_s {
  int32_t slot;                                        // +0x000 supportPinataSaveGameGetSaveGameSlot's answer
  platform::ContentData_s content;                     // +0x004
  Ptr<uiStarMenuSaveThumbnail_s> thumbnail;            // +0x138
  Ptr<uiStarMenuSaveTexture_s> texture;                // +0x13C
  char name[kStarMenuSaveNameChars];                   // +0x140
  uint8_t unknown_160[56];                             // +0x160
  char16_t description[kStarMenuSaveDescriptionChars]; // +0x198
};

static_assert(sizeof(platform::ContentData_s) == 308);
#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiStarMenuSaveEntry_s) == 920 && offsetof(uiStarMenuSaveEntry_s, thumbnail) == 312 && offsetof(uiStarMenuSaveEntry_s, name) == 320);
static_assert(offsetof(uiStarMenuSaveEntry_s, description) == 408);
#endif

}  // namespace detip::native::ui
