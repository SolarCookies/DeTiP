// db_floatstream, native: streams of float keys spread evenly over a duration, as cameras keep their animation.

#include "game/db/db.h"

#include <bit>

#include "core/native.h"
#include "game/db/db_support.h"

namespace detip::native::db {

namespace {

constexpr double kJustUnderHalf = std::bit_cast<double>(0x3FDFFFFFF543388Full);  // 0x821611A0: 0.49999999

}  // namespace

// dbFloatStreamGetLinearlyInterpolatedPositionAtTime(stream, time, from, to): the two keys around time in from and
// to, and how far (0 to 1) time is from the first to the second. One key gives it twice and 0; before the second key
// the first two; past the last but one key the last two and 1.
float dbFloatStreamGetLinearlyInterpolatedPositionAtTime(const dbFloatStream_s* stream, float time, float* from, float* to) {
  const uint32_t count = stream->numKeys;
  const float* keys = stream->keys;
  if (count == 1) {
    const float key = keys[0];
    *to = key;
    *from = key;
    return 0.0f;
  }
  const float position = time / stream->duration * static_cast<float>(static_cast<int32_t>(count));
  if (position < 1.0f) {
    *from = keys[0];
    *to = keys[1];
    return position;
  }
  const uint32_t key = static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(position));
  if (key >= count - 1) {
    *from = keys[count - 2];
    *to = keys[stream->numKeys - 1];
    return 1.0f;
  }
  *from = keys[key];
  *to = keys[key + 1];
  const float whole = static_cast<float>(fpu::ConvertToInt64(static_cast<double>(position) - kJustUnderHalf));
  return position - whole;
}
DETIP_NATIVE(sub_821FAC60, dbFloatStreamGetLinearlyInterpolatedPositionAtTime);

}  // namespace detip::native::db
