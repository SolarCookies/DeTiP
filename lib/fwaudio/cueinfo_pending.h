#pragma once

// cueinfo_pending, native: what AudioCueInfo_c and the C entries audioCuePrepare and audioCuePlay call that has no
// native version yet and no declaration in another header of the folder. Each declaration carries the stage 1 symbol it
// stands for and moves to its owner's header once that is converted.
//
// The sound source manager's calls are virtual on the guest (AudioSoundSourceManager_c's vtable at 0x82096B40, the slot
// given with each); natively they are direct calls. Source handles are the manager's (-1 for none), sound handles the
// cues' (-1 for none).

#include <cstdint>

#include "ml/ml_types.h"

namespace detip::native::fwaudio {

struct AudioSoundSourceManager_c;

// audiosoundsourcemanager.cpp

// CreateSoundSource(self, type), slot 0x10: a new source of the type (0 a 3D point, 1 a 3D line, 2 stereo, 3 centre,
// 4 quad, 5 six channels) under a new handle. The handle, or -1.
int32_t AudioSoundSourceManager_c__CreateSoundSource(AudioSoundSourceManager_c* self, uint32_t type);                  // sub_82A584A0
// DestroySoundSource(self, source), slot 0x14: the source destroyed unless it is a global or a listener's one. Whether
// it was.
bool AudioSoundSourceManager_c__DestroySoundSource(AudioSoundSourceManager_c* self, int32_t source);                    // sub_82A59218
// SetSoundSourceProperties(self, source, position, flags, path, effectChain, connectionInfo), slot 0x30: the source's
// properties, with the audio path of the id (none for -1).
void AudioSoundSourceManager_c__SetSoundSourceProperties(AudioSoundSourceManager_c* self, int32_t source, const ml::mlVec* position, uint32_t flags, int32_t path, uint32_t effectChain, uint32_t connectionInfo);  // sub_82A57710
// SetSoundSourceOwnerGameObject(self, source, owner, part), slot 0x34: the game object the source follows.
void AudioSoundSourceManager_c__SetSoundSourceOwnerGameObject(AudioSoundSourceManager_c* self, int32_t source, void* owner, uint32_t part);  // sub_82A57790
// SetSoundSourceFireAndForgetFlag(self, source, fireAndForget): the source deleted once its sounds have ended.
void AudioSoundSourceManager_c__SetSoundSourceFireAndForgetFlag(AudioSoundSourceManager_c* self, int32_t source, bool fireAndForget);  // sub_82A572A0
// PrepareSound(self, source, cue, flags, delay, startOffset), slot 0x50: a sound of the cue (its token) prepared on the
// source, a 3D one only when the priority cap allows it. The sound's handle, or -1.
uint32_t AudioSoundSourceManager_c__PrepareSound(AudioSoundSourceManager_c* self, int32_t source, uint32_t cue, uint32_t flags, float delay, int32_t startOffset);  // sub_82A59270
// PrepareSoundMulti(self, cue, flags, delay, startOffset), slot 0x5C: the sound prepared on the global source with the
// cue's channel count. The sound's handle, or -1.
uint32_t AudioSoundSourceManager_c__PrepareSoundMulti(AudioSoundSourceManager_c* self, uint32_t cue, uint32_t flags, float delay, int32_t startOffset);  // sub_82A54FE8

}  // namespace detip::native::fwaudio
