#pragma once

// ui_xui_ingame_options_audio, native: the struct of AudioOptions (scene 89, stage 1 ui_xui_ingame_options_audio.cpp),
// the audio options with their three volume sliders. Offsets in the comments are the guest's.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::scene {
struct sceneSfxUnit_s;
}  // namespace detip::native::scene

namespace detip::native::ui {

// AudioOptions (492 bytes): the handles of the sound effects, music and speech sliders, and the sound units the sound
// effects and speech sliders play their sample cue on (made by OnInit, released by AudioOptions::OnDestroy).
// ui_xui_ingame_journal_howto.h keeps a stand in of it (AudioOptions_s) for that OnDestroy, which the PDB puts in the
// journal's how to file; the layouts are the same.
struct uiAudioOptions_s {
  uiXuiScenePinata_s scene;
  uiXuiHandle sliderSfx;                       // +472 "slider_Sfx"
  uiXuiHandle sliderMusic;                     // +476 "slider_Music"
  uiXuiHandle sliderSpeech;                    // +480 "slider_Speech"
  Ptr<scene::sceneSfxUnit_s> sfxUnitSfx;       // +484
  Ptr<scene::sceneSfxUnit_s> sfxUnitSpeech;    // +488
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiAudioOptions_s) == 492 && offsetof(uiAudioOptions_s, sliderSfx) == 472 && offsetof(uiAudioOptions_s, sfxUnitSfx) == 484);
#endif

}  // namespace detip::native::ui
