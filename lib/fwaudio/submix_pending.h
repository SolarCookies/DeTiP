#pragma once

// submix_pending, native: what fwaudio's submix voices and clusters (stage 1 lib/fwaudio/audiosubmixvoice.cpp,
// audiosubmixvoice3d.cpp, audiosubmixvoicemulti.cpp, audiosubmixvoicereverb.cpp, audiosubmixvoicevolume.cpp,
// audiosubmixvoicemanager.cpp and audiocluster.cpp) call that has no native version yet. Each declaration carries the
// stage 1 symbol it stands for and moves to its owner's header once that is converted.
//
// What is left is fwaudio's own: the audio system's functions and fields the voices read, and the debug switches.
// X3DAudio's calculation is the cue engine's (cue/cue_x3d.h), a cue's routing through channel maps the engine's
// SetOutputSends, and a bus's effects the mixer's CreateBusEffect (platform_audio.h).

#include <cstdint>
#include <memory>
#include <span>

#include "core/native_ptr.h"
#include "cue/cue_engine.h"
#include "cue/cue_x3d.h"
#include "lib/fwaudio/audiosystem_types.h"
#include "lib/fwaudio/listener_types.h"
#include "ml/ml_types.h"
#include "platform/platform_audio.h"
#include "platform/platform_win32.h"

namespace detip::native::fwaudio {

struct AudioSystem_c;

// audiosystem.cpp
// AudioSystem_c::PrintError(self, format, ...): an error formatted, tagged "[AUDIO ERROR] " and handed to the game's
// message callback.
void AudioSystem_c__PrintError(AudioSystem_c* self, const char* format, ...);                                            // sub_82A4CA60
// AudioSystem_c::GetGlobalDistanceScalar(self), its vtable's slot 0x20: the global distance scale (+0x44).
float AudioSystem_c__GetGlobalDistanceScalar(AudioSystem_c* self);                                     // sub_82A4DC70
// AudioSystem_c::GetFrameTimeInFrames(self): the frame's length in frames from the game's frame callback, 0 without one.
float AudioSystem_c__GetFrameTimeInFrames(AudioSystem_c* self);                                        // sub_82A4A4B0

// What the game's occlusion callback is asked (16): the listener's and the cluster's positions in, the occlusion level
// (0 open to 1 closed) and whether the path is obstructed rather than occluded out.
struct AudioOcclusionQuery_s {
  Ptr<const ml::mlVec> listener;
  Ptr<const ml::mlVec> position;  // +0x04
  float level;                    // +0x08
  uint8_t obstructed;             // +0x0C
  uint8_t pad_0D[3];
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(AudioOcclusionQuery_s) == 16);
#endif

using AudioOcclusionFunc = void (*)(AudioOcclusionQuery_s* query);

// The game's occlusion callback (AudioSystem_c +0x184, occlusionCallback in audiosystem_types.h; audioInitData +0x74,
// callback74), null when the game gives none. An accessor until audiosystem_types.h names the field as a function.
AudioOcclusionFunc AudioSystem_c__OcclusionCallback(const AudioSystem_c* self);

// fwaudio's debug switches: bytes the XEX leaves at zero and nothing writes, so every print they guard is off.
bool AudioDebugShowSubmixCounts();    // 0x82C11169: AudioSubmixVoiceManager_c::DisplayDebugInfo's counts
bool AudioDebugShowOcclusionInfo();   // 0x82C11172: the clusters' occlusion levels

}  // namespace detip::native::fwaudio
