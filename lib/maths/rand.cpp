// rand, native: the maths library's integer random numbers: an R250 shift register generator seeded by a linear
// congruential one, per thread or from one shared state, optionally behind a lock. The guest's TLS slot is a
// thread_local pointer and its critical section a recursive mutex (the seeding takes it twice, as the guest does).

#include <cstring>
#include <mutex>

#include "core/native.h"
#include "lib/maths/maths.h"
#include "lib/maths/maths_pending.h"
#include "math/math_scalar_b4.h"

namespace detip::native::maths {

namespace {

constexpr int32_t kWrap = 249;  // where both indices wrap to 0 (the last word only ever takes the xor)

constexpr uint32_t kLcgMultiplier = 0x41C64E6D;  // 1103515245
constexpr uint32_t kLcgIncrement = 12345;

// The guest's critical section at 0x82C33910.
std::recursive_mutex& RandLock() {
  static std::recursive_mutex lock;
  return lock;
}

// The shared state at 0x82C33930, for threads without their own.
mathRandState_s& SharedState() {
  static mathRandState_s state{};
  return state;
}

// The TLS slot at 0x82B9EE88 (allocated by mathRandInit on the guest).
thread_local mathRandState_s* t_threadState = nullptr;

void Lock(const mathRandState_s* state) {
  if (state->threadSafe != 0) {
    RandLock().lock();
  }
}

void Unlock(const mathRandState_s* state) {
  if (state->threadSafe != 0) {
    RandLock().unlock();
  }
}

}  // namespace

// GetRandomInteger(state): the next number of the generator, made non negative by mathAbsInt (INT32_MIN stays).
int32_t GetRandomInteger(mathRandState_s* state) {
  Lock(state);
  uint32_t& word = state->table[state->index1];
  word ^= state->table[state->index2];
  const int32_t result = math::mathAbsInt(static_cast<int32_t>(state->table[state->index1]));
  ++state->index1;
  if (state->index1 == kWrap) {
    state->index1 = 0;
  }
  ++state->index2;
  if (state->index2 == kWrap) {
    state->index2 = 0;
  }
  Unlock(state);
  return result;
}
DETIP_NATIVE(sub_82B15210, GetRandomInteger);

// GetRandomIntegerInRange(min, max, state): a number from min to max inclusive (min when max is below it).
int32_t GetRandomIntegerInRange(int32_t min, int32_t max, mathRandState_s* state) {
  if (max < min) {
    return min;
  }
  const int64_t range = static_cast<int64_t>(max) - static_cast<int64_t>(min) + 1;
  if (range == 1) {
    return min;
  }
  const int64_t value = GetRandomInteger(state);
  return static_cast<int32_t>(static_cast<uint32_t>(static_cast<int32_t>(value % range)) + static_cast<uint32_t>(min));
}
DETIP_NATIVE(sub_82B152D0, GetRandomIntegerInRange);

// mathRandInRange(min, max): a number from min to max inclusive, from the thread's state or the shared one.
int32_t mathRandInRange(int32_t min, int32_t max) {
  mathRandState_s* state = t_threadState;
  if (state == nullptr) {
    state = &SharedState();
  }
  return GetRandomIntegerInRange(min, max, state);
}
DETIP_NATIVE(sub_82B15360, mathRandInRange);

// mathRand_SeedRandomNumber(seed, state): seeds the generator: every word from the linear congruential generator (last
// word first), then the words 3, 10, 17 and so on given one more leading bit each so the words are linearly
// independent.
void mathRand_SeedRandomNumber(uint32_t seed, mathRandState_s* state) {
  Lock(state);
  state->seed = seed;
  state->index1 = 0;
  state->index2 = 103;
  for (int32_t k = mathRandState_s::kTableSize - 1; k >= 0; --k) {
    Lock(state);
    const uint32_t s = state->seed;
    const uint32_t low = s & 0xFFFF;
    const int32_t high = static_cast<int32_t>(s) >> 16;
    state->seed = s * kLcgMultiplier + kLcgIncrement;
    Unlock(state);
    const uint32_t carry = ((low * 20077 + kLcgIncrement) >> 16) & 0xFFFF;
    state->table[k] = carry + low * 16838 + static_cast<uint32_t>(high) * kLcgMultiplier;
  }
  uint32_t mask = 0xFFFFFFFFu;
  uint32_t bit = 0x80000000u;
  for (uint32_t k = 3; bit != 0; k += 7) {
    state->table[k] = (state->table[k] & mask) | bit;
    mask >>= 1;
    bit >>= 1;
  }
  Unlock(state);
}
DETIP_NATIVE(sub_82B153C0, mathRand_SeedRandomNumber);

// mathRandInit(): once: the shared state, thread safe and seeded with 1. (The guest allocates its TLS slot and
// critical section here; natively both exist from the start.)
void mathRandInit() {
  static bool initialised = false;
  if (initialised) {
    return;
  }
  initialised = true;
  mathRandState_s& shared = SharedState();
  shared.threadSafe = 1;
  mathRand_SeedRandomNumber(1, &shared);
  shared.initialised = 1;
}
DETIP_NATIVE(sub_82B154D0, mathRandInit);

void mathRandSetThreadState(mathRandState_s* state) {
  t_threadState = state;
}

namespace {

constexpr uint32_t kErrorInvalidParameter = 87;  // ERROR_INVALID_PARAMETER
constexpr uint32_t kMaxServerInfoName = 199;     // the longest server name the enumerator takes
constexpr uint32_t kMaxServerItems = 1000;
constexpr uint32_t kServerInfoBytes = 208;       // what the caller's buffer holds per server

}  // namespace

// XTitleServerCreateEnumerator(serverInfo, maxItems, bufferSize, handle): the XDK's enumerator of the title's servers
// whose name matches serverInfo (at most 199 characters), which the source map also puts here. Checks the arguments as
// the guest does, writes the buffer size the caller needs and the handle, and returns a Win32 error code. The
// enumerator itself is the online layer's.
uint32_t XTitleServerCreateEnumerator(const char* serverInfo, uint32_t maxItems, uint32_t* bufferSize, uint32_t* handle) {
  char name[kMaxServerInfoName + 1] = {};
  if (serverInfo != nullptr) {
    const size_t length = std::strlen(serverInfo);
    if (length > kMaxServerInfoName) {
      return kErrorInvalidParameter;
    }
    std::memcpy(name, serverInfo, length);
  }
  if (maxItems == 0 || maxItems > kMaxServerItems || handle == nullptr) {
    return kErrorInvalidParameter;
  }
  uint32_t created = 0;
  const uint32_t result = platform::online::CreateTitleServerEnumerator(name, maxItems, &created);
  if (result != 0) {
    return result;
  }
  if (bufferSize != nullptr) {
    *bufferSize = maxItems * kServerInfoBytes;
  }
  *handle = created;
  return 0;
}
DETIP_NATIVE(sub_82B15538, XTitleServerCreateEnumerator);

}  // namespace detip::native::maths
