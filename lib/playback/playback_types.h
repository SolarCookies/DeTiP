#pragma once

// playback, native (stage 2): the structure of stage 1 lib/playback/playback_types.h on host data.
//
// Same names, fields and order as the guest structure, little endian. It holds no pointers, so it keeps the guest's
// size and offsets.

#include <cstdint>

namespace detip::native::playback {

// playback: the clock an animation runs on: a position through the cycle (0 to 1) advanced by the time scale, whose
// sign is the play direction.
struct playback {
  float position;             // through the cycle, 0 to 1 once the play mode has wrapped it
  float lastPosition;         // the position before the last update
  float speed;                // in frames per second
  float timeScale;            // speed over the frame rate: cycles per second, negative to play backwards
  uint32_t playMode;          // playbackPlayMode
  uint16_t runtimeFrameskip;
  int16_t playCount;          // the cycle boundaries the last update crossed, negative going backwards
};
static_assert(sizeof(playback) == 0x18);

// playbackPlayMode, by what playbackUpdateState does at the ends of the cycle (names proposed). A mode of 3 or more
// runs on past the ends.
inline constexpr uint32_t kPlayModeLoop = 0;      // wraps round
inline constexpr uint32_t kPlayModeOnce = 1;      // stops at the end
inline constexpr uint32_t kPlayModePingPong = 2;  // turns round

// The play directions of playbackSetPlayDirection.
inline constexpr uint32_t kPlayForwards = 0;
inline constexpr uint32_t kPlayBackwards = 1;

}  // namespace detip::native::playback
