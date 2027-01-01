#pragma once

// actor mind goals, native: what the native goal files (the goal list, the goal ids, the goal serialisers and the mind
// class's own achieve and initialise) call that has no native version yet. Declared only, with the guest symbol each
// stands for; they get their definitions when their modules go native. The body's pending header is included for the
// avatar and string functions both use.
//
// Fields the original reads inline from structures that have no native layout yet (the avatar part of an actor, the
// pad) are declared as accessors with the offset the original uses. Declarations other pending headers already have
// are repeated here word for word.

#include <cstdint>

#include "game/actor/actor_body_pending.h"  // avatarInstGetScale, avatarInstGetTimerSecs, avatarInstGetCallouts, avatarCalloutIdGetId, avatarCalloutExec, gl::glStringCompare, actorBodyFlagIdDb_Serialise
#include "game/actor/actor_mind.h"          // actorMindScriptBegin
#include "game/ml/ml_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::pad {

struct padInfo_s;

}  // namespace detip::native::pad

namespace detip::native::avatar {

struct avatarInst_s;

// avatarMtxBuild(avatar) (sub_821EA3D8): the avatar's matrices built. (Also in pinatajuice_pending.h.)
void avatarMtxBuild(avatarInst_s* avatar);

// avatarAnimIsStreamAtEnd(avatar, stream) (sub_821DEAD0): nonzero once the stream's animation has played to its end.
// (game/avatar's avatar.h has the same declaration.)
int32_t avatarAnimIsStreamAtEnd(avatarInst_s* inst, uint32_t stream);

// The avatar's net sync dirty flags (+88, _netsync.actualDirtyFlags; 0x100 has its matrix rebuilt) and whether its
// matrix is valid (+648). Read and written inline. (Also in pinatajuice_pending.h.)
uint32_t* avatarInstGetNetSyncDirtyFlags(avatarInst_s* avatar);
uint32_t* avatarInstGetMtxIsValid(avatarInst_s* avatar);

}  // namespace detip::native::avatar

namespace detip::native::pad {

// padInfoSetButtonsManual(pad, buttons) (sub_822544F0): the buttons the pad reads as pressed next. (Also in
// actor_pending.h.)
void padInfoSetButtonsManual(padInfo_s* pad, uint32_t buttons);

// The pad's current frame (the frames from +0x14, 40 bytes each, indexed by the word at +0x14): its two sticks (four
// floats from its +20) and its two triggers (two floats from its +36). Written inline. (Also in actor_pending.h.)
float* padInfoGetCurrentFrameSticks(padInfo_s* pad);

}  // namespace detip::native::pad

namespace detip::native::ml {

// mlRndInstFloat(seed, chance) (sub_82249C98): the seed stepped, nonzero with the chance given.
bool mlRndInstFloat(uint32_t* seed, float chance);

// mlV2_Serialise(stream, v) (sub_8224ABB8): a two float vector (x, y).
int32_t mlV2_Serialise(serialise::serialiseStream_s* stream, mlV2_s* v);

}  // namespace detip::native::ml

namespace detip::native::support {

// supportPinataActorStateTransitionDb_Serialise(stream, transition) (sub_82555A18): a pinata state transition's 64 byte
// name.
int32_t supportPinataActorStateTransitionDb_Serialise(serialise::serialiseStream_s* stream, char* transition);

}  // namespace detip::native::support
