#pragma once

// ml, native: the remaining functions of stage 1 game/ml that are not in another ml header: the asset name copy the
// linker placed in ml_angle.cpp, the colour to text, the spring constraints' sort, Euler integration, the random seed
// from the clock, and the movie player code placed in ml_vec.cpp.

#include <cstdint>

#include "game/ml/ml_types.h"
#include "ml/ml_types.h"

namespace detip::native::movie {

struct moviePlayerWmv_s;

}  // namespace detip::native::movie

namespace detip::native::asset {

// ml_angle.cpp
int32_t assetIdGetNameCopy(char* name, const uint8_t* aid);

}  // namespace detip::native::asset

namespace detip::native::ml {

// The calls Euler integration makes on each step. (As in game/support/support_core_pending.h.)
using mlMotionAccelFunc = void (*)(void* data, const mlVec* velocity, const mlVec* position, mlVec* accel);
using mlMotionPostUpdateVelocityFunc = void (*)(void* data, const mlVec* velocityOld, mlVec* velocityNew);
using mlMotionPostUpdatePositionFunc = void (*)(void* data, const mlVec* positionOld, mlVec* positionNew);

// ml_colour.cpp
char* mlColourToHexString(uint32_t colour, char* text);

// ml_infspr/ml_infspr_constrain.cpp
void mlInfSprSortConstraints(mlInfSprSystem_s* system);

// ml_motion/ml_motion_euler.cpp
void mlMotionEulerIntegrateVec(mlVec* velocityResult, mlVec* positionResult, const mlVec* velocityOld, const mlVec* positionOld, float timeStep, uint32_t numTimeSteps, mlMotionAccelFunc accelFunc, mlMotionPostUpdateVelocityFunc postVelocityUpdateFunc, mlMotionPostUpdatePositionFunc postPositionUpdateFunc, void* data);

// ml_rnd/ml_rnd_volume.cpp
void mlRndInstSeed(uint32_t* seed);

// game/thread/thread_msg.cpp
// mlThreadId(): the calling thread's slot, 0 to 5 for the game's threads, which indexes everything the game keeps per
// thread (the scene graph's draw workspace, the weather's reflection and view matrices and more). Inlined on
// the guest as KeTlsGetValue of the thread id slot (0x83A54EC0), which each game thread set to its id as it started.
uint32_t mlThreadId();

}  // namespace detip::native::ml

namespace detip::native::movie {

// One movie of the movie table (0x82C4E570): its asset id, a float and a flag.
struct moviePlayerWmvMovie_s {
  uint8_t aid[8];
  float value;
  uint32_t flag;
};

inline constexpr uint32_t kMovieCount = 3;

// The movie table, filled on the first moviePlayerWmvInit, and whether it has been (the flag at 0x83D3CAE0).
moviePlayerWmvMovie_s* moviePlayerWmvGetMovieTable();
bool moviePlayerWmvMovieTableReady();

// ml_vec.cpp
moviePlayerWmv_s* moviePlayerWmvInit(uint32_t windowed);
const char* meGetFileNameForMovie(const char* tag);

}  // namespace detip::native::movie
