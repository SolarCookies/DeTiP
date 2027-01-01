#pragma once

// ui_xui_ingame journal how to, native: the audio options' OnDestroy, which the PDB puts in the journal's how to file
// (stage 1 ui_xui_ingame_journal_howto.cpp), with the part of the audio options scene it reads.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::scene {
struct sceneSfxUnit_s;
}  // namespace detip::native::scene

namespace detip::native::ui {

// AudioOptions (stand in): the audio options scene as far as its OnDestroy reads it, two sound units it made.
struct AudioOptions_s {
  uiXuiScenePinata_s base;            // +0x000
  uint8_t unknown_1D8[12];
  Ptr<scene::sceneSfxUnit_s> sfxA;    // +0x1E4
  Ptr<scene::sceneSfxUnit_s> sfxB;    // +0x1E8
};

void AudioOptions__OnDestroy(AudioOptions_s* self);

}  // namespace detip::native::ui
