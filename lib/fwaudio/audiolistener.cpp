// audiolistener, native (stage 1 lib/fwaudio/audiolistener.cpp): AudioListener_c, one listener the 3D sounds are heard
// from. Each tick an active listener asks the game, through the listener callback the audio system was given, for its
// position, orientation and velocity and for the reverb it stands in, and keeps them twice: as vectors (+0x40) and as
// the X3DAUDIO_LISTENER the sound sources hand X3DAudio (+0x0C). A listener made while the audio system's reverb switch
// is on owns a reverb voice of its workspace's DSP manager, updated with each move.
//
// The file's twelve OVERDRIVEFX initializers are in fwaudio_overdrive_limits.cpp.

#include "core/native.h"
#include "lib/fwaudio/fwaudio_pending.h"
#include "lib/fwaudio/listener.h"
#include "lib/fwaudio/listener_pending.h"
#include "math/math_vec.h"

namespace detip::native::fwaudio {

// AudioListener_c::AudioListener_c(self, workspace, id, reverbOwner, reverbType, wetDryMix): an active listener at
// rest at the origin, on the workspace's DSP manager, its reverb voice assigned to the owner when the audio system's
// reverb switch is on. Returns self.
AudioListener_c* AudioListener_c__AudioListener_c(AudioListener_c* self, AudioWorkspace_c* workspace, uint32_t id, int32_t reverbOwner, uint32_t reverbType, float wetDryMix) {
  AudioDSPManager_c* dsp = workspace->dsp;
  self->wetDryMix = wetDryMix;
  self->workspace = workspace;
  self->id = id;
  self->reverbOwner = reverbOwner;
  self->reverbType = reverbType;
  self->dsp = dsp;
  self->active = 1;
  self->hasReverb = AudioSystem_c__Instance()->simpleReverb;
  math::mathVecZero(&self->front);
  math::mathVecZero(&self->top);
  math::mathVecZero(&self->position);
  math::mathVecZero(&self->velocity);
  if (self->hasReverb != 0) {
    AudioDSPManager_c__AssignReverbVoiceToOwner(self->dsp, reverbOwner);
  }
  self->x3d.cone = nullptr;
  return self;
}
DETIP_NATIVE(sub_82A633D8, AudioListener_c__AudioListener_c);

// AudioListener_c::~AudioListener_c(self): its reverb voice given back.
void AudioListener_c__dtor(AudioListener_c* self) {
  if (self->hasReverb == 0) {
    return;
  }
  AudioDSPManager_c__RemoveOwner(self->dsp, self->reverbOwner);
}
DETIP_NATIVE(sub_82A63488, AudioListener_c__dtor);

// AudioListener_c::Update(self, front, top, position, velocity): the listener placed (its vectors, then its
// X3DAUDIO_LISTENER), and its reverb voice updated with its owner, type and mix.
void AudioListener_c__Update(AudioListener_c* self, const ml::mlVec* front, const ml::mlVec* top, const ml::mlVec* position, const ml::mlVec* velocity) {
  const uint8_t hasReverb = self->hasReverb;
  self->front = *front;
  self->top = *top;
  self->position = *position;
  self->velocity = *velocity;
  self->x3d.front = *front;
  self->x3d.top = *top;
  self->x3d.position = *position;
  self->x3d.velocity = *velocity;
  if (hasReverb == 0) {
    return;
  }
  AudioDSPManager_c__UpdateReverbVoice(self->dsp, self->reverbOwner, self->reverbType, self->wetDryMix);
}
DETIP_NATIVE(sub_82A634A8, AudioListener_c__Update);

// AudioListener_c::Tick(self): an active listener asks the game's listener callback where it is and what reverb it
// stands in (the callback starts from the listener's own reverb type and mix), updates from the answer, then keeps the
// reverb type and mix the callback gave.
void AudioListener_c__Tick(AudioListener_c* self) {
  if (self->active == 0) {
    return;
  }
  const audioListenerFunc callback = AudioSystemGlobal()->listenerCallback;
  if (callback == nullptr) {
    return;
  }
  uint32_t reverbType = self->reverbType;
  float wetDryMix = self->wetDryMix;
  ml::mlVec front{};
  ml::mlVec top{};
  ml::mlVec position{};
  ml::mlVec velocity{};
  callback(self->id, &position, &velocity, &front, &top, &reverbType, &wetDryMix);
  AudioListener_c__Update(self, &front, &top, &position, &velocity);
  self->wetDryMix = wetDryMix;
  self->reverbType = reverbType;
}
DETIP_NATIVE(sub_82A63608, AudioListener_c__Tick);

}  // namespace detip::native::fwaudio
