#pragma once

// system_pending, native: what AudioSystem_c (stage 1 lib/fwaudio/audiosystem.cpp) calls that has no native version yet
// and no other header of the folder declares. Each declaration carries the stage 1 symbol (or the XACT, X3DAudio or
// XAudio call) it stands for and moves to its owner's header once that is converted.
//
// What is left is the game's random number generators. XACT's notification registration is the cue engine's
// (cue_engine.h), X3DAudio's start cue_x3d.h's, and XAudio's start, shut down, speaker configuration and counters the
// mixer's (platform_audio.h).

#include <cstdint>
#include <span>

#include "cue/cue_engine.h"
#include "platform/platform_audio.h"
#include "platform/platform_win32.h"

namespace detip::native::maths {

// mathRandFInit() and mathRandInit(): the float and the integer random number generators set up once (the shared
// states seeded, each a no op when done before).
void mathRandFInit();  // sub_8292B700
void mathRandInit();   // sub_82B154D0

}  // namespace detip::native::maths
