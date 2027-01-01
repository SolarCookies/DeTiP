#pragma once

// ui_xui_ingame_options_audio, native: what the audio and video options call that is not native yet, or is native
// where its header can not be included beside these.

#include <cstdint>

#include "game/scene/scene_fwd.h"

namespace detip::native::desc {

// The saved category volumes (0x82BF73EC, four floats: +0 sound effects, +4 speech, +8 music, +12 a fourth), owned by
// the audio volumes description (stage 1 game/desc/desc_execute/desc_execute_audiovolumes.cpp). Read and written
// inline. (As in ui_xui_pinata_pending.h.)
float* descAudioVolumesGet();

}  // namespace detip::native::desc

namespace detip::native::ui {

// The XUI slider element object's step (+28), and its acceleration step delay (+32) and acceleration (+36), written
// inline by CXuiSlider::SetStep and SetAccel after the slider class's cast. (As in ui_xui_ingame_avatar_xui_pending.h,
// native in ui/ui_slider.cpp.)
void uiXuiSliderElementSetStepField(void* slider, int32_t step);
void uiXuiSliderElementSetAccelFields(void* slider, int32_t accelDelay, int32_t accel);

// The profile's options changed flag (g_gameProfileOptionsChanged, the word at 0x83DC35C4): set when a volume or a
// video setting changes, for the profile to be saved. Written inline. (ui_xui_frontend_starmenu_pending.h reads it as
// uiPauseMenuFlags_s.optionsChanged, ui_xui_ingame_starmenu_pending.h as uiGameGetCrateHeldAbility.)
int32_t* uiGameGetOptionsChanged();

// uiSystemPinataPlayShortDownSfx(scene) (sub_825B6DF8): native in ui_xui_ingame_journal_storymenu.cpp; its header
// (ui_xui_ingame_journal.h) brings the journal's list stand ins, so the signature is copied.
void uiSystemPinataPlayShortDownSfx(app::appScene_s* scene);

}  // namespace detip::native::ui
