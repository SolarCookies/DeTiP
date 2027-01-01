#pragma once

// scene, native: the placed sound unit (sceneSfxUnit_s) an object holds and asks the scene's sounds to play
// (scene_sfx.cpp). Kept apart from scene_sfx_types.h because the scene itself does not embed one: only the files that
// work on units include it.

#include <cstddef>
#include <cstdint>

#include "game/ds/ds_types.h"
#include "game/marker/marker_types.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::scene {

// The slider a unit sets on its cue while it plays: the slider's name and its value.
inline constexpr uint32_t kSceneSfxSliderNameSize = 16;
struct sceneSfxUnitRpc_s {
  char variable[kSceneSfxSliderNameSize];
  float value;
};

// sceneSfxUnit_s: a sound an object asks the scene to play (84 bytes, held by its owner; sceneSfxUnitInit clears one).
// A request waits in a list's request units until meStartNewSounds starts it, then sits in the active units while
// its cue plays.
struct sceneSfxUnit_s {
  ds::dsLinkedListNode_s listNode;   // in a list's active or request units
  uint32_t sfxRef;                   // the sound handle playing it (audiosystemwrapper.h), 0 for none
  Ptr<avatar::avatarInst_s> avatar;  // told as its sound starts, plays, moves and finishes
  audio::audioCueHash_s cue;
  uint16_t channel;
  uint8_t unknown_16[2];
  int32_t isFirstFrame;              // 1 until its cue has played a tick, and again once it has nothing to play
  int32_t is3D;
  ml::mlVec position;
  ml::mlVec direction;
  float distanceSqr;                 // to the listener, for the request sort
  float runTimeVolumeScale;          // 0 to 1
  sceneSfxUnitRpc_s rpc;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(sceneSfxUnit_s) == 84 && offsetof(sceneSfxUnit_s, cue) == 0x10 && offsetof(sceneSfxUnit_s, isFirstFrame) == 0x18 && offsetof(sceneSfxUnit_s, rpc) == 0x40);
#endif

}  // namespace detip::native::scene
