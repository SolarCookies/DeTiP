#pragma once

// path_pending, native: what the audio paths call that has no native version yet. The rest they call is declared in
// the headers of the groups that are converted (listener.h, listener_pending.h, fwaudio_pending.h).

#include "lib/fwaudio/path_types.h"

namespace detip::native::fwaudio {

// audiosystem.cpp: the game's debug draw callbacks, AudioSystem_c +0x174 (a label) and +0x17C (a shape), each handed a
// draw record; nothing when the game set none (audiosystem_types.h's debugTextCallback and debugShapeCallback).
void AudioSystem_c__DrawDebugText(AudioSystem_c* self, audioPathDebugDraw_s* draw);   // AudioSystem_c +0x174
void AudioSystem_c__DrawDebugShape(AudioSystem_c* self, audioPathDebugDraw_s* draw);  // AudioSystem_c +0x17C

// fwaudio's debug switch for the path display: a byte the XEX leaves at zero and nothing writes, so the display is off.
bool AudioDebugShowPaths();  // 0x82C11167

}  // namespace detip::native::fwaudio
