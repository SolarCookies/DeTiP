#pragma once

// ui_xui_ingame_options_video, native: VideoOptions' functions (each marked with its guest symbol where it is defined).
// The TV type texts (SetTVText and the five it picks from) are in the pip's file, ui_xui_ingame_pip.cpp, as the link
// has them.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_options/ui_xui_ingame_options_video_types.h"

namespace detip::native::obj {
struct objMsg_s;
}  // namespace detip::native::obj

namespace detip::native::ui {

// ui_xui_ingame_options_video.cpp
int32_t VideoOptions__CreateInstance(uiXuiHandle object, void** out);
int32_t VideoOptions__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
uint32_t VideoOptions__OnInit(uiVideoOptions_s* self);
void VideoOptions__GameMessageHandler(uiVideoOptions_s* self, obj::objMsg_s* msg);
uiXuiHandle VideoOptions__OnControlNavigate(uiVideoOptions_s* self, uiXuiHandle to, uiXuiHandle from);
uint32_t VideoOptions__OnNotifyValueChanged(uiVideoOptions_s* self, uiXuiHandle source, const int32_t* value);
void VideoOptions__OnDestroy(uiVideoOptions_s* self);

// ui_xui_ingame_pip.cpp
void VideoOptions__SetTVText(uiVideoOptions_s* self, uint32_t type);
void VideoOptions__SetTVTextCRT(uiVideoOptions_s* self);
void VideoOptions__SetTVTextLCD(uiVideoOptions_s* self);
void VideoOptions__SetTVTextPlasma(uiVideoOptions_s* self);
void VideoOptions__SetTVTextDLP(uiVideoOptions_s* self);
void VideoOptions__SetTVTextCustom(uiVideoOptions_s* self);

}  // namespace detip::native::ui
