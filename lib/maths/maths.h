#pragma once

// maths, native: the maths library's planes, old 3x3 helpers, CRT wrappers and random numbers (stage 1 lib/maths:
// plane3d, deprecated, standard, rand and randf), and the two XDK title server helpers its source map files there.

#include <cstdint>

#include "ml/ml_types.h"

namespace detip::native::maths {

// mathRandState_s: one integer generator, an R250 shift register seeded by a linear congruential generator.
struct mathRandState_s {
  static constexpr uint32_t kTableSize = 250;

  uint32_t initialised;        // +0x000 set by mathRandInit for the shared state
  uint32_t seed;               // +0x004 the linear congruential seed
  int32_t index1;              // +0x008
  int32_t index2;              // +0x00C
  uint32_t table[kTableSize];  // +0x010
  uint8_t threadSafe;          // +0x3F8 lock the generators' mutex around each use
  uint8_t unknown_3F9[3];      // +0x3F9
};
static_assert(sizeof(mathRandState_s) == 0x3FC);

// mathRandFState_s: one float generator, Marsaglia and Zaman's RANMAR in single precision.
struct mathRandFState_s {
  static constexpr int32_t kLags = 97;

  uint32_t initialised;    // +0x000 set by mathRandFInit for the shared state
  uint8_t unknown_004[4];  // +0x004
  float u[kLags];          // +0x008 u[1] to u[97] of the algorithm
  float c;                 // +0x18C
  float cd;                // +0x190
  float cm;                // +0x194
  int32_t i97;             // +0x198
  int32_t j97;             // +0x19C
  uint8_t unknown_1A0[4];  // +0x1A0
  uint32_t seeded;         // +0x1A4 1 once seeded
  uint8_t threadSafe;      // +0x1A8 lock the generators' mutex around each use
  uint8_t unknown_1A9[3];  // +0x1A9
};
static_assert(sizeof(mathRandFState_s) == 0x1AC);

// The XDK's enumerated title server record (what its enumerator keeps per server) and the structure the caller is
// given (the guest's layout as titleServerCopyInfo writes it; its size past +0x134 is not known).
struct titleServerRecord_s {
  uint8_t unknown_00[8];   // +0x00
  uint32_t words[6];       // +0x08 copied to the info's +0x04
  uint8_t unknown_20[8];   // +0x20
  uint32_t word28;         // +0x28
  uint32_t word2C;         // +0x2C
  uint8_t unknown_30[8];   // +0x30
  uint32_t address;        // +0x38 the server's address
  uint32_t descriptionLength;  // +0x3C
  char description[200];   // +0x40
};

struct titleServerInfo_s {
  uint32_t address;        // +0x000
  uint32_t words[6];       // +0x004
  uint32_t word1C;         // +0x01C
  uint32_t word20;         // +0x020
  uint8_t unknown_24[8];   // +0x024
  char description[260];   // +0x02C terminated after the copied length
  uint8_t byte130;         // +0x130 cleared by the copy
  uint8_t unknown_131[3];  // +0x131
};
static_assert(sizeof(titleServerInfo_s) == 0x134);

// plane3d
float plane3dDistanceToPoint(const ml::mlVec4* plane, const ml::mlVec* point);
void titleServerCopyInfo(const titleServerRecord_s* source, titleServerInfo_s* dest);

// deprecated (mtx is nine floats, a row major 3x3 matrix)
void mtx33TransMultVec(const float* mtx, const ml::mlVec* v, ml::mlVec* out);

// standard
float mathTan(double angle);

// rand
int32_t GetRandomInteger(mathRandState_s* state);
int32_t GetRandomIntegerInRange(int32_t min, int32_t max, mathRandState_s* state);
int32_t mathRandInRange(int32_t min, int32_t max);
void mathRand_SeedRandomNumber(uint32_t seed, mathRandState_s* state);
void mathRandInit();
uint32_t XTitleServerCreateEnumerator(const char* serverInfo, uint32_t maxItems, uint32_t* bufferSize, uint32_t* handle);

// randf
void SeedRandomNumber(int32_t ij, int32_t kl, mathRandFState_s* state);
float GetRandomFloat(mathRandFState_s* state);
void mathRandFInit();
float mathRandF();

// The calling thread's own generators (the guest's TLS slots; null uses the shared one). Native only.
void mathRandSetThreadState(mathRandState_s* state);
void mathRandFSetThreadState(mathRandFState_s* state);

}  // namespace detip::native::maths
