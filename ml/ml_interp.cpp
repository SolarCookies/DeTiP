// ml_interp, native: interpolation. Key tables looked up by bisection, the weather's hourly tables, timed blends
// between two values (mlFloatBlend_s) and the frame counters of particle animations (mlFloatPingPong_s).

#include "ml/ml_interp.h"

#include <algorithm>

#include "game/video/video.h"

#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::ml {

namespace {

constexpr float kHours = 24.0f;  // 0x821611D8

// Narrows low..high to the neighbouring keys around x by bisection: a key above x becomes high, any other (a NaN x
// too) low.
template <typename Key>
void Bisect(float x, const Key* table, int32_t& low, int32_t& high) {
  while (low + 1 < high) {
    const int32_t middle = low + (high - low) / 2;
    if (table[middle].key > x) {
      high = middle;
    } else {
      low = middle;
    }
  }
}

// The value at x between (low_key, low_value) and (high_key, high_value), kept between the two values whichever
// way round they are.
float LerpBetween(float x, float low_key, float high_key, float low_value, float high_value) {
  const float value = low_value + (x - low_key) / (high_key - low_key) * (high_value - low_value);
  if (high_value > low_value) {
    if (value > high_value) {
      return high_value;
    }
    return std::max(value, low_value);
  }
  if (value < high_value) {
    return high_value;
  }
  return std::min(value, low_value);
}

// The frame kept inside min..max by fsel, the minimum first.
float KeepFrame(float frame, float min, float max) {
  const float above_min = std::max(min, frame);
  return frame >= max ? max : above_min;
}

}  // namespace

// mlInterpTable(x, table, count, wrap): the value of the count key table at x, lerped between the keys either side
// and kept between their values. Outside the keys it lerps from the last key to the first; with wrap the keys are a
// cycle of length 1, so the outer key moves by 1. Equal keys give the upper key's value.
float mlInterpTable(float x, const mlInterpKey_s* table, int32_t count, int32_t wrap) {
  const int32_t last = count - 1;
  int32_t low = 0;
  int32_t high = last;
  float low_key;
  float high_key;
  if (x < table[0].key) {
    low = last;
    high = 0;
    high_key = table[0].key;
    low_key = wrap != 0 ? table[last].key - 1.0f : table[last].key;
  } else if (x > table[last].key) {
    low = last;
    high = 0;
    low_key = table[last].key;
    high_key = wrap != 0 ? table[0].key + 1.0f : table[0].key;
  } else {
    Bisect(x, table, low, high);
    high_key = table[high].key;
    low_key = table[low].key;
  }
  const float low_value = table[low].value;
  const float high_value = table[high].value;
  if (high_key == low_key) {
    return high_value;
  }
  return LerpBetween(x, low_key, high_key, low_value, high_value);
}
DETIP_NATIVE(sub_822425B8, mlInterpTable);

// stage 1 not verified yet
// mlInterpTable4(x, table, channels, count, wrap, out): mlInterpTable for a table of four channels, into out[0..3].
// This copy is built for the one caller's table: 7 keys, 4 channels, wrapping, so it never reads channels, count or
// wrap.
void mlInterpTable4(float x, const mlInterpKey4_s* table, [[maybe_unused]] int32_t channels, [[maybe_unused]] int32_t count, [[maybe_unused]] int32_t wrap, float* out) {
  constexpr int32_t kLast = 6;
  int32_t low = 0;
  int32_t high = kLast;
  float low_key;
  float high_key;
  if (x < table[0].key) {
    low = kLast;
    high = 0;
    high_key = table[0].key;
    low_key = table[kLast].key - 1.0f;
  } else if (x > table[kLast].key) {
    low = kLast;
    high = 0;
    low_key = table[kLast].key;
    high_key = table[0].key + 1.0f;
  } else {
    Bisect(x, table, low, high);
    low_key = table[low].key;
    high_key = table[high].key;
  }
  for (int channel = 0; channel < 4; ++channel) {
    const float high_value = table[high].value[channel];
    const float low_value = table[low].value[channel];
    out[channel] = high_key == low_key ? high_value : LerpBetween(x, low_key, high_key, low_value, high_value);
  }
}
DETIP_NATIVE(sub_822426F8, mlInterpTable4);

// weatherHourlyTableLerp(table, t, unused_a, unused_b, x, y, z, w): the table of 24 float4 entries, one an hour, at
// t * 24, lerped towards the next hour, which wraps from 23 to 0. The two unused arguments are never read. The
// original works the entry addresses in 32 bits, so the index keeps only the low 28 bits of the hour (a NaN t reads
// entries 0 and 1). out may be the table: each channel is stored before the next is read.
void weatherHourlyTableLerp(const mlVec4* table, float t, [[maybe_unused]] uint32_t unused_a, [[maybe_unused]] uint32_t unused_b, float* x, float* y, float* z, float* w) {
  const float at = t * kHours;
  const int32_t hour = fpu::ConvertToInt32TowardZero(at);
  const float fraction = at - static_cast<float>(hour);
  int32_t next = static_cast<int32_t>(static_cast<uint32_t>(hour) + 1u);
  if (!(next < 24)) {
    next = 0;
  }
  const mlVec4* from = &table[static_cast<uint32_t>(hour) & 0x0FFFFFFFu];
  const mlVec4* to = &table[static_cast<uint32_t>(next) & 0x0FFFFFFFu];
  *x = from->x + (to->x - from->x) * fraction;
  *y = from->y + (to->y - from->y) * fraction;
  *z = from->z + (to->z - from->z) * fraction;
  *w = from->w + (to->w - from->w) * fraction;
}
DETIP_NATIVE(sub_822432E8, weatherHourlyTableLerp);

// mlInterpKeepInRange(interp, value): value in interp's min..max, wrapped by whole ranges or clamped by its wrap flag.
// An empty range returns value as it is. A NaN wraps forever, as in the original.
float mlInterpKeepInRange(const mlFloatBlend_s* interp, float value) {
  const float min = interp->min;
  const float max = interp->max;
  if (min == max) {
    return value;
  }
  if (!interp->wrap) {
    value = std::max(value, min);
    value = std::min(value, max);
    return value;
  }
  const float range = max - min;
  while (value < min) {
    value += range;
  }
  if (value < max) {
    return value;
  }
  do {
    value -= range;
  } while (!(value < max));
  return value;
}
DETIP_NATIVE(sub_82242E88, mlInterpKeepInRange);

// stage 1 not verified yet
// mlInterpInit(interp, value, min, max, wrap): interp at rest at 0, in the range 0..max. The original reads neither
// value nor min: min is set to 0 and value, to and from to mlInterpKeepInRange(interp, 0). Does nothing for a null
// interp.
void mlInterpInit(mlFloatBlend_s* interp, [[maybe_unused]] float value, [[maybe_unused]] float min, float max, uint8_t wrap) {
  if (interp == nullptr) {
    return;
  }
  interp->max = max;
  interp->wrap = wrap != 0;
  interp->blendTime = 0.0f;
  interp->elapsedTime = 0.0f;
  interp->min = 0.0f;
  const float rest = mlInterpKeepInRange(interp, 0.0f);
  interp->value = rest;
  interp->to = rest;
  interp->from = rest;
}
DETIP_NATIVE(sub_82242EF8, mlInterpInit);

// mlInterpUpdate(interp, dt): advances the blend by dt. At the end value becomes to; before it, value is from lerped
// towards to at elapsed / blend time and kept in range. When wrapping, a step of more than half the range goes the
// other way round by 1 (not by the range). Does nothing for a null interp or a finished blend.
void mlInterpUpdate(mlFloatBlend_s* interp, float dt) {
  if (interp == nullptr) {
    return;
  }
  const float duration = interp->blendTime;
  float time = interp->elapsedTime;
  if (!(time < duration)) {
    return;
  }
  time += dt;
  interp->elapsedTime = time;
  if (!(time < duration)) {
    interp->value = interp->to;
    return;
  }
  const float t = time / duration;
  const float start = interp->from;
  float step = interp->to - start;
  const float min = interp->min;
  const float max = interp->max;
  if (min == max) {
    interp->value = start + step * t;
    return;
  }
  if (interp->wrap) {
    const float half_range = (max - min) * 0.5f;
    if (step > half_range) {
      step -= 1.0f;
    }
    if (step < -half_range) {
      step += 1.0f;
    }
  }
  interp->value = mlInterpKeepInRange(interp, start + step * t);
}
DETIP_NATIVE(sub_82242F50, mlInterpUpdate);

// mlFrameAnimUpdate(anim, dt): advances the frame (value) by rate * dt in the direction anim's flags set, and
// returns it. Past an end it turns round (ping pong, reflected and kept in range by fsel), wraps by whole spans (loop),
// or stops there, keeping only the direction flag.
float mlFrameAnimUpdate(mlFloatPingPong_s* anim, float dt) {
  const uint32_t flags = anim->flags;
  if ((flags & kFrameAnimBackward) != 0) {
    const float frame = anim->value - anim->rate * dt;
    const float min = anim->min;
    anim->value = frame;
    if (!(frame < min)) {
      return anim->value;
    }
    if ((flags & kFrameAnimPingPong) != 0) {
      const float max = anim->max;
      anim->flags = (flags & ~0x3u) | kFrameAnimForward;
      const float bounced = (min - frame) + min;
      anim->value = bounced;
      const float kept = KeepFrame(bounced, min, max);
      anim->value = kept;
      return kept;
    }
    if ((flags & kFrameAnimLoop) != 0) {
      const float max = anim->max;
      const float span = max - min;
      float wrapped;
      do {
        wrapped = span + anim->value;
        anim->value = wrapped;
      } while (wrapped < anim->min);
      const float kept = KeepFrame(wrapped, min, max);
      anim->value = kept;
      return kept;
    }
    anim->value = min;
    anim->flags = flags & kFrameAnimBackward;
    return anim->value;
  }
  if ((flags & kFrameAnimForward) != 0) {
    const float frame = anim->value + anim->rate * dt;
    const float max = anim->max;
    anim->value = frame;
    if (!(frame > max)) {
      return anim->value;
    }
    if ((flags & kFrameAnimPingPong) != 0) {
      const float min = anim->min;
      anim->flags = (flags & ~0x3u) | kFrameAnimBackward;
      const float bounced = max - (frame - max);
      anim->value = bounced;
      const float kept = KeepFrame(bounced, min, max);
      anim->value = kept;
      return kept;
    }
    if ((flags & kFrameAnimLoop) != 0) {
      const float span = max - anim->min;
      while (anim->value > max) {
        anim->value -= span;
      }
      const float kept = KeepFrame(anim->value, anim->min, max);
      anim->value = kept;
      return kept;
    }
    anim->value = max;
    anim->flags = flags & kFrameAnimForward;
    return anim->value;
  }
  return anim->value;
}
DETIP_NATIVE(sub_82242B00, mlFrameAnimUpdate);

// mlFrameAnimClampRate(anim): anim's rate kept to at most half the frame rate (50 in a 50 Hz video mode, else 60) times
// its frame span. Proposed name.
void mlFrameAnimClampRate(mlFloatPingPong_s* anim) {
  const float span = anim->max - anim->min;
  const uint32_t* const videoMode = video::videoMainGetModeFlags();
  const bool fiftyHertz = videoMode[0] != 0 && videoMode[1] == 0;
  const float frameRate = static_cast<float>(fiftyHertz ? 50 : 60);
  const float limit = (frameRate * 0.5f) * span;
  anim->rate = std::min(anim->rate, limit);
}
DETIP_NATIVE(sub_82242A80, mlFrameAnimClampRate);

}  // namespace detip::native::ml
