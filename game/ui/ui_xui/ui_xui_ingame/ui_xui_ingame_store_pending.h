#pragma once

// ui_xui_ingame_store, native: what the store scene calls that has no native version yet, or whose native version sits
// in a header that can not be included beside these (copied word for word, as noted).

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_pending.h"
#include "ml/ml_types.h"

namespace detip::native::d3dx {

// D3DXQuaternionRotationYawPitchRoll(out, yaw, pitch, roll) (sub_82712728). (As in ui_xui_ingame_experiencebar_pending.h.)
ml::mlQuat* D3DXQuaternionRotationYawPitchRoll(ml::mlQuat* out, float yaw, float pitch, float roll);

}  // namespace detip::native::d3dx

namespace detip::native::pinataobj {

// pinataobjGetLocName(tag) (sub_82523B38): the tag's localised name. (As in ui_xui_ingame_journal_pages_pending.h.)
const char16_t* pinataobjGetLocName(int32_t tag);

}  // namespace detip::native::pinataobj

namespace detip::native::ui {

struct uiXuiObject_s;

// An XUI element object's handle (its first word). (As in support_pinata_shop_pending.h.)
uint32_t uiXuiObjectGetHandle(const uiXuiObject_s* object);

// XuiElementSetOpacity(element, opacity) (sub_82290758). (As in ui_xui_ingame_buttonmenu_pending.h.)
void XuiElementSetOpacity(const uiXuiHandle* element, float opacity);

// The XUI image element class (its runtime static at 0x83E9D28C), null before the UI knows it, and Xui::XuiElement::
// Unlink(element, a) (sub_826BD520): an element taken out of its parent. UI service calls the store needs that
// ui_xui_pending.h does not offer yet.
uiXuiClass_s* uiXuiImageClass();
void uiXuiElementUnlink(uiXuiHandle element);

}  // namespace detip::native::ui
