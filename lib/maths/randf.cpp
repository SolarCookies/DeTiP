// randf, native: the maths library's float random numbers: Marsaglia and Zaman's universal generator (RANMAR) in
// single precision, per thread or from one shared state, optionally behind a lock. The guest's TLS slot is a
// thread_local pointer and its critical section a mutex.

#include <bit>
#include <mutex>

#include "core/native.h"
#include "lib/maths/maths.h"

#pragma clang fp contract(off)

namespace detip::native::maths {

namespace {

constexpr int32_t kLags = mathRandFState_s::kLags;

constexpr float kHalf = 0.5f;                             // 0x82000AB8
constexpr float kC = std::bit_cast<float>(0x3CB0F880u);   // 0x820481E8: 362436 / 2^24
constexpr float kCd = std::bit_cast<float>(0x3EE99762u);  // 0x820481E4: 7654321 / 2^24
constexpr float kCm = std::bit_cast<float>(0x3F7FFFFDu);  // 0x820481E0: 16777213 / 2^24

// The guest's critical section at 0x82BFA4C0.
std::mutex& RandFLock() {
  static std::mutex lock;
  return lock;
}

// The shared state at 0x82BFA4E0, for threads without their own.
mathRandFState_s& SharedState() {
  static mathRandFState_s state{};
  return state;
}

// The TLS slot at 0x82B94B40.
thread_local mathRandFState_s* t_threadState = nullptr;

// The seeds' ranges (the algorithm wants 0 <= ij <= 31328 and 0 <= kl <= 30081): a seed outside is wrapped into it.
int32_t WrapSeed(int32_t seed, uint32_t limit) {
  if (seed < 0) {
    seed = static_cast<int32_t>(static_cast<uint32_t>(seed) + ((static_cast<uint32_t>(-1 - seed)) / limit + 1) * limit);
  }
  if (seed > static_cast<int32_t>(limit)) {
    seed = static_cast<int32_t>(static_cast<uint32_t>(seed) - ((static_cast<uint32_t>(seed) - (limit + 1)) / limit + 1) * limit);
  }
  return seed;
}

}  // namespace

// SeedRandomNumber(ij, kl, state): seeds RANMAR from ij and kl, each first wrapped into its range.
void SeedRandomNumber(int32_t ij, int32_t kl, mathRandFState_s* state) {
  ij = WrapSeed(ij, 31328);
  kl = WrapSeed(kl, 30081);
  int32_t i = (ij / 177) % 177 + 2;
  int32_t j = ij % 177 + 2;
  int32_t k = (kl / 169) % 178 + 1;
  int32_t l = kl % 169;
  const bool threadSafe = state->threadSafe != 0;
  if (threadSafe) {
    RandFLock().lock();
  }
  for (int32_t ii = 0; ii < kLags; ++ii) {
    float s = 0.0f;
    float t = kHalf;
    for (int jj = 0; jj < 24; ++jj) {
      const int32_t m = (((i * j) % 179) * k) % 179;
      i = j;
      j = k;
      k = m;
      l = (53 * l + 1) % 169;
      if ((l * m) % 64 >= 32) {
        s += t;
      }
      t *= kHalf;
    }
    state->u[ii] = s;
  }
  const uint8_t unlock = state->threadSafe;
  state->j97 = 33;
  state->i97 = kLags;
  state->c = kC;
  state->cd = kCd;
  state->seeded = 1;
  state->cm = kCm;
  if (unlock != 0) {
    RandFLock().unlock();
  }
}
DETIP_NATIVE(sub_8292AF60, SeedRandomNumber);

// GetRandomFloat(state): the next number of the generator, in [0, 1).
float GetRandomFloat(mathRandFState_s* state) {
  if (state->threadSafe != 0) {
    RandFLock().lock();
  }
  float& first = state->u[state->i97 - 1];
  float uni = first - state->u[state->j97 - 1];
  if (uni < 0.0f) {
    uni += 1.0f;
  }
  first = uni;
  --state->i97;
  if (state->i97 == 0) {
    state->i97 = kLags;
  }
  --state->j97;
  if (state->j97 == 0) {
    state->j97 = kLags;
  }
  const float c = state->c - state->cd;
  state->c = c;
  if (c < 0.0f) {
    state->c = state->cm + c;
  }
  const float result = uni - state->c;
  if (state->threadSafe != 0) {
    RandFLock().unlock();
  }
  if (result < 0.0f) {
    return result + 1.0f;
  }
  return result;
}
DETIP_NATIVE(sub_8292B5D8, GetRandomFloat);

// mathRandFInit(): once: the shared state, thread safe and seeded with 1802 and 9373 (the algorithm's own test seeds).
void mathRandFInit() {
  static bool initialised = false;
  if (initialised) {
    return;
  }
  initialised = true;
  mathRandFState_s& shared = SharedState();
  shared.threadSafe = 1;
  SeedRandomNumber(1802, 9373, &shared);
  shared.initialised = 1;
}
DETIP_NATIVE(sub_8292B700, mathRandFInit);

// mathRandF(): a number in [0, 1) from the thread's state or the shared one.
float mathRandF() {
  mathRandFState_s* state = t_threadState;
  if (state == nullptr) {
    state = &SharedState();
  }
  return GetRandomFloat(state);
}
DETIP_NATIVE(sub_8292B770, mathRandF);

void mathRandFSetThreadState(mathRandFState_s* state) {
  t_threadState = state;
}

}  // namespace detip::native::maths
