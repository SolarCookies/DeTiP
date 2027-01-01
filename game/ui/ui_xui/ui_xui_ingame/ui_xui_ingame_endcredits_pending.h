#pragma once

// ui_xui_ingame_endcredits, native: what the end credits call or read inline that has no native version or accessor
// yet. Declared only, with the guest symbol or address each stands for.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_pending.h"

namespace detip::native::anim {
struct animPose_s;
}  // namespace detip::native::anim

namespace detip::native::model {
struct modelInst_s;
}  // namespace detip::native::model

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890). (As in ui_xui_ingame_experiencebar_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::render {

// The render globals' back buffer size (0x83A560A8: +180 its width, +184 its height). Read inline. (As in
// ui_xui_ingame_avatar_pending.h.)
int32_t renderGetBackBufferWidth();
int32_t renderGetBackBufferHeight();

}  // namespace detip::native::render

namespace detip::native::ui {

// The index of the ui system's signed in user (MeUiSystemInst +0x2C, 0x83DBD4EC). Read inline. (As in
// cursor_camera_pending.h.)
uint32_t uiSystemInstGetUserIndex();

// The html control an html text draws into (its +4116, written inline): native in ui_xui_class_pinata_htmltext.cpp.
// (As in ui_xui_ingame_experiencebar_pending.h.)
void uiXuiHtmlTextSetControl(uiXuiHtmlText_s* html, uiXuiHandle control);

// ExperienceBar::SendMessage2035(control) (sub_826010A0): native in ui_xui_ingame_experiencebar.cpp. (As in
// ui_xui_ingame_experiencebar.h, whose history headers this file does not need.)
int32_t ExperienceBar__SendMessage2035(uiXuiHandle control);

}  // namespace detip::native::ui
