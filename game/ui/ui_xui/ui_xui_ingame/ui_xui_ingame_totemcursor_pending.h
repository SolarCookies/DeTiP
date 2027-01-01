#pragma once

// ui_xui_ingame_totemcursor, native: what the totem cursor scene calls that has no native version yet. Declared only,
// with the guest symbol each stands for; fields the original reads inline from structures with no native layout yet
// (the cursor's marker and projected texture, the totem pole's heads, a totem piece's stats) are accessors with the
// offset the original uses.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::ds {
struct dsList2_s;
}  // namespace detip::native::ds

namespace detip::native::stats {
struct statsCommon_s;
}  // namespace detip::native::stats

namespace detip::native::cursor {

struct cursorInst_s;
struct cursorMarker_s;            // a cursor's marker (cursorInst_s.marker, its +224)
struct cursorProjectedTexture_s;  // a cursor avatar's projected texture

// A marker's cursor (+8) and its two fx cursor avatars (+36 and +40).
cursorInst_s* cursorMarkerGetCursor(const cursorMarker_s* marker);
avatar::avatarInst_s* cursorMarkerGetFxCursor(const cursorMarker_s* marker, uint32_t which);

}  // namespace detip::native::cursor

namespace detip::native::entity {

// The totem pole's heads (its avatar's +3800, a dsList2 of avatar pointers). (Native in entity_avatar_pinata_prop.h.)
ds::dsList2_s* entityAvatarPinataTotemPoleGetHeads(avatar::avatarInst_s* pole);

}  // namespace detip::native::entity

namespace detip::native::pinataobj {

// pinataobjGetLocName(tag) (sub_82523B38): the tag's localised name. (As in entity_avatar_pinata_bag_pending.h.)
const char16_t* pinataobjGetLocName(int32_t tag);

}  // namespace detip::native::pinataobj

namespace detip::native::ui {

struct uiXuiObject_s;  // an XUI element wrapper, its handle first (support_pinata_shop_pending.h)

}  // namespace detip::native::ui

namespace detip::native::support {

// CXuiElement_SetBounds(element, width, height) (sub_825A6FC0): native in support_pinata_xui.cpp, declared in
// support_pinata_shop.h; stage 1 hands it the address of a handle field. (As in ui_xui_ingame_competition_pending.h.)
uint32_t CXuiElement_SetBounds(ui::uiXuiObject_s* element, float width, float height);

}  // namespace detip::native::support
