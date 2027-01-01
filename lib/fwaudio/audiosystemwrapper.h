#pragma once

// audiosystemwrapper, native: fwaudio's C interface, what the game calls (game/audio, the scene's sounds, the avatars
// and the scene controllers; docs/re/audio.md 4.1). Each function finds the manager that owns the job and makes one
// call on it.
//
// A cue is a sound handle: the number AudioSystem_c::GetNextSoundHandle gave it, not a pointer. A handle the engine
// no longer knows is harmless: every call looks up the handle's workspace and sound source first and does nothing
// without them. The prepare and play calls give 0 when they could not make the cue.
//
// These functions are in namespace audio, as the game's modules declare them, rather than fwaudio's own namespace.

#include <cstdint>

#include "ml/ml_types.h"

namespace detip::native::fwaudio {

struct audioInitData_s;
struct audioDatabaseProject_s;

}  // namespace detip::native::fwaudio

namespace detip::native::audio {

// What a cue's stopped and prepared callbacks are told: the cue's token, its handle and the context given.
using audioCueCallback = void (*)(uint32_t token, uint32_t handle, void* context);

void audioInit(fwaudio::audioInitData_s* data);
void audioLoad(const fwaudio::audioDatabaseProject_s* project, const char* path, uint64_t aid);
void audioTick(float seconds);
void audioWorkspaceCreate(uint32_t workspace);
void audioWorkspaceSetDistanceScalar(uint32_t workspace, float scalar);
void audioListenerCreate(uint32_t listener, uint32_t workspace);
void audioListenerDestroy(uint32_t listener, uint32_t workspace);

uint32_t audioPrepare2d(uint32_t token, uint32_t flags);
uint32_t audioPrepare3d(uint32_t token, const ml::mlVec* position, uint32_t flags);
uint32_t audioPlay2d(uint32_t token, uint32_t flags);
uint32_t audioCuePlayPrepared(uint32_t cue);

int32_t audioCueGetOwningSoundSource(uint32_t cue);
void audioCueSetStoppedCallback(uint32_t cue, audioCueCallback callback, void* context);
void audioCueSetPreparedCallback(uint32_t cue, audioCueCallback callback, void* context);
void audioCuePause(uint32_t cue, uint32_t pause);
uint32_t audioCueIsPaused(uint32_t cue);
void audioCueStop(uint32_t cue, uint32_t flags);
void audioCueSetVolume(uint32_t cue, float volume);
void audioCueSetSliderValue(uint32_t cue, const char* slider, float value);
float audioCueGetDuration(uint32_t cue);
uint32_t audioCueGetToken(uint32_t cue);
int32_t audioCueGetPlayingStatus(uint32_t cue);
void audioCueSetPosition(uint32_t cue, const ml::mlVec* position);
void audioCueSetDirection(uint32_t cue, const ml::mlVec* direction);
void audioCueSetCone(uint32_t cue, float inner, float outer, float innerVolume, float outerVolume, float innerLpf, float outerLpf, float innerReverb, float outerReverb);
uint32_t audioCueExists(uint32_t token);
uint32_t audioCueInfoFlag(uint32_t token);

void audioVolumeSetMute(uint32_t mute);
float audioVolumeGetDecibels(float volume);

// Native only: from a recorded or replayed run's first frame the sound follows the game's clock (docs/native_replay.md,
// Determinism): when a cue ends, loops or moves on is counted in the game's time rather than the device's, and the cue
// engine's clock and random numbers (its variations, delays and pitches) start from the game clock and `seed`.
void audioFollowGameTime(uint32_t seed);
void audioCategorySetVolume(const char* category, float volume, float fade);
uint32_t audioCategoryDuckVolume(const char* category, float volume, float fade);
void audioCategoryUnDuck(uint32_t duck, float fade);
void audioWavebankSetRequired(uint32_t wavebank, uint32_t required, uint32_t keep);
void audioWavebankUnloadAllUnused();

}  // namespace detip::native::audio
