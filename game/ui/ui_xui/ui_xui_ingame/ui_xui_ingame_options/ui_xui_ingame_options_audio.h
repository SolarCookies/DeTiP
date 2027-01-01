#pragma once

// ui_xui_ingame_options_audio, native: AudioOptions' functions and the two XDK slider helpers its stage 1 file holds
// (each marked with its guest symbol where it is defined). AudioOptions::OnDestroy is the journal how to's
// (ui_xui_ingame_journal_howto.h).

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_options/ui_xui_ingame_options_audio_types.h"

namespace detip::native::obj {
struct objMsg_s;
}  // namespace detip::native::obj

namespace detip::native::ui {

int32_t AudioOptions__CreateInstance(uiXuiHandle object, void** out);
int32_t AudioOptions__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
uint32_t AudioOptions__OnInit(uiAudioOptions_s* self);
void AudioOptions__GameMessageHandler(uiAudioOptions_s* self, obj::objMsg_s* msg);
uint32_t AudioOptions__OnNotifyValueChanged(uiAudioOptions_s* self, uiXuiHandle source, const int32_t* value, uint32_t* handled);
uiXuiHandle AudioOptions__OnControlNavigate(uiAudioOptions_s* self, uiXuiHandle navigate);

// CXuiSlider::SetAccel(slider, unused, accel) and CXuiSlider::SetStep(slider, step): the slider of the handle field's
// acceleration and step. kXuiOk, or kXuiNoElement without a slider.
int32_t CXuiSlider__SetAccel(const uiXuiHandle* slider, int32_t unused, int32_t accel);
int32_t CXuiSlider__SetStep(const uiXuiHandle* slider, int32_t step);

}  // namespace detip::native::ui
