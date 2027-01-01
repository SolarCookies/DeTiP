// playback, native: the clock an animation runs on: a position through the cycle advanced by a time scale, played
// forwards or backwards, wrapped, stopped or turned at the ends by its play mode.
//
// playbackGetPlayCount, playbackGetPlayDirection, playbackGetPlayMode, playbackSetPlayMode, playbackSetPosition and
// playbackUpdateState have no stage 1 decompile yet: they are written from the retail disassembly.

#include "lib/playback/playback.h"

#include "math/math_scalar_b4.h"
#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::playback {

namespace fpu = ml::fpu;

namespace {

// The time scale keeps its sign (the play direction) and takes scale's magnitude.
void SetTimeScaleKeepingDirection(playback* time, float timeScale, float scale) {
  if (timeScale < 0.0f) {
    time->timeScale = static_cast<float>(-math::mathAbs(scale));
  } else {
    time->timeScale = static_cast<float>(math::mathAbs(scale));
  }
}

// fctiwz, then the low half of the word: the play count a position crossed to.
uint16_t CountOf(float position) {
  return static_cast<uint16_t>(fpu::ConvertToInt32TowardZero(static_cast<double>(position)));
}

// The play count back as a float: sign extended, fcfid, frsp.
float CountToFloat(int16_t count) {
  return static_cast<float>(count);
}

// The code playbackUpdateState branches into (82A73808): the new position, wrapped, stopped or turned at the ends of
// the cycle by the play mode, with the boundaries crossed counted in playCount (from 0 each update). Looping keeps the
// part past the boundary; playing once stops at 1 or 0; ping pong keeps it too, and on an odd count turns round, the
// position mirrored and the time scale negated. A mode of 3 or more leaves the position as it is.
void MoveTo(playback* time, float position) {
  const uint32_t mode = time->playMode;
  time->lastPosition = time->position;
  time->position = position;
  time->playCount = 0;
  if (mode == kPlayModeLoop) {
    uint16_t count;
    if (position < 1.0f) {
      if (!(position < 0.0f)) {
        return;
      }
      count = static_cast<uint16_t>(CountOf(position) - 1);
    } else {
      count = CountOf(position);
    }
    time->playCount = static_cast<int16_t>(count);
    time->position = position - CountToFloat(static_cast<int16_t>(count));
    return;
  }
  if (mode == kPlayModeOnce) {
    if (position > 1.0f) {
      time->playCount = static_cast<int16_t>(CountOf(position));
      time->position = 1.0f;
      return;
    }
    if (!(position < 0.0f)) {
      return;
    }
    time->playCount = static_cast<int16_t>(CountOf(position) - 1);
    time->position = 0.0f;
    return;
  }
  if (mode != kPlayModePingPong) {
    return;
  }
  if (position > 0.0f && position < 1.0f) {
    return;
  }
  uint16_t count = CountOf(position);
  time->playCount = static_cast<int16_t>(count);
  if (!(position > 0.0f)) {
    count = static_cast<uint16_t>(count - 1);
    time->playCount = static_cast<int16_t>(count);
  }
  const int16_t crossed = time->playCount;
  const float past = position - CountToFloat(crossed);
  time->position = past;
  if (static_cast<int32_t>(crossed) % 2 == 0) {
    return;
  }
  time->timeScale = -time->timeScale;
  time->position = 1.0f - past;
}

}  // namespace

// playbackGetPlayCount(time): the cycle boundaries the last update crossed, sign extended.
// Stage 1 not decompiled yet.
int16_t playbackGetPlayCount(const playback* time) {
  return time->playCount;
}
DETIP_NATIVE(sub_82A73688, playbackGetPlayCount);

// playbackGetPlayDirection(time): 1 when playing backwards (a negative time scale), else 0.
// Stage 1 not decompiled yet.
uint32_t playbackGetPlayDirection(const playback* time) {
  return time->timeScale < 0.0f ? kPlayBackwards : kPlayForwards;
}
DETIP_NATIVE(sub_82A73690, playbackGetPlayDirection);

// playbackGetPlayMode(time): the play mode. The retail linker folded it with every getter of a word at +0x10.
// Stage 1 not decompiled yet.
uint32_t playbackGetPlayMode(const playback* time) {
  return time->playMode;
}
DETIP_NATIVE(sub_828BF990, playbackGetPlayMode);

// playbackGetPosition(time): the position through the cycle.
float playbackGetPosition(const playback* time) {
  return time->position;
}
DETIP_NATIVE(sub_82A736B0, playbackGetPosition);

// playbackGetSpeed(time): the speed in frames per second.
float playbackGetSpeed(const playback* time) {
  return time->speed;
}
DETIP_NATIVE(sub_82A736B8, playbackGetSpeed);

// playbackGetRuntimeFrameskip(time): the runtime frameskip.
uint16_t playbackGetRuntimeFrameskip(const playback* time) {
  return time->runtimeFrameskip;
}
DETIP_NATIVE(sub_82A736C0, playbackGetRuntimeFrameskip);

// playbackSetPlayDirection(time, direction): plays forwards (0) or backwards (1) at the same speed; any other
// direction changes nothing.
void playbackSetPlayDirection(playback* time, uint32_t direction) {
  if (direction == kPlayForwards) {
    time->timeScale = static_cast<float>(math::mathAbs(time->timeScale));
  } else if (direction == kPlayBackwards) {
    time->timeScale = static_cast<float>(-math::mathAbs(time->timeScale));
  }
}
DETIP_NATIVE(sub_82A736C8, playbackSetPlayDirection);

// playbackSetPlayMode(time, mode): the play mode. The retail linker folded it with skeletonSetMatrixBuffer and every
// other setter of a word at +0x10.
// Stage 1 not decompiled yet.
void playbackSetPlayMode(playback* time, uint32_t mode) {
  time->playMode = mode;
}
DETIP_NATIVE(sub_82A73720, playbackSetPlayMode);

// playbackSetPosition(time, position): the position through the cycle, as it is (no wrapping, no play count).
// Stage 1 not decompiled yet.
void playbackSetPosition(playback* time, float position) {
  time->position = position;
}
DETIP_NATIVE(sub_82A73728, playbackSetPosition);

// playbackSetSpeed(time, speed, frameRate): the speed in frames per second; the time scale becomes speed / frameRate
// in the current direction, or 0 for a frame rate of 0.
void playbackSetSpeed(playback* time, float speed, float frameRate) {
  time->speed = speed;
  if (frameRate == 0.0f) {
    time->timeScale = 0.0f;
    return;
  }
  const float time_scale = time->timeScale;
  SetTimeScaleKeepingDirection(time, time_scale, speed / frameRate);
}
DETIP_NATIVE(sub_82A73730, playbackSetSpeed);

// playbackSetSpeedAsDuration(time, duration, frameRate): plays the animation through once in duration seconds: the
// speed becomes frameRate / duration and the time scale 1 / duration in the current direction. A duration of 0
// changes nothing.
void playbackSetSpeedAsDuration(playback* time, float duration, float frameRate) {
  if (duration == 0.0f) {
    return;
  }
  const float time_scale = time->timeScale;
  const float scale = 1.0f / duration;
  time->speed = scale * frameRate;
  SetTimeScaleKeepingDirection(time, time_scale, scale);
}
DETIP_NATIVE(sub_82A73798, playbackSetSpeedAsDuration);

// playbackInit(time): at the start of the cycle, playing forwards at speed 1 and time scale 1, looping, no plays
// counted.
void playbackInit(playback* time) {
  time->timeScale = 1.0f;
  time->playMode = kPlayModeLoop;
  time->timeScale = static_cast<float>(math::mathAbs(1.0f));
  playbackSetSpeed(time, 1.0f, 1.0f);
  time->playCount = 0;
  time->runtimeFrameskip = 0;
  time->position = 0.0f;
  time->lastPosition = 0.0f;
}
DETIP_NATIVE(sub_82A73978, playbackInit);

// playbackUpdateState(time, elapsedTime): advances the position by timeScale * elapsedTime, then
// wraps, stops or turns it at the ends of the cycle by the play mode (MoveTo). Every caller passes a float.
// Stage 1 not decompiled yet.
void playbackUpdateState(playback* time, float elapsedTime) {
  MoveTo(time, time->position + time->timeScale * elapsedTime);
}
DETIP_NATIVE(sub_82A739F8, playbackUpdateState);

}  // namespace detip::native::playback
