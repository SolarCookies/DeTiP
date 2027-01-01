// audiocueinstance, native (stage 1 lib/fwaudio/audiocueinstance.cpp): AudioCueInstance_c, one playing cue: the cue
// engine's cue, its state, the cue variables set on it, its markers and its connection to the submix voices. This file
// has its life cycle: construction, initialising, preparing (deferred to a later frame when too many cues prepare at
// once), playing, the tick, the engine's notifications, pause (counted, so nested pauses need as many resumes), stop,
// the temporary stop of a distance culled cue, and destruction. The two submix voice creators and the vector erase the
// guest's linker placed here are here too. The file's twelve OVERDRIVEFX initializers are in
// fwaudio_overdrive_limits.cpp.
//
// XACT's IXACTSoundBank::Prepare and the IXACTCue calls are the cue engine's (docs/native_audio.md 4.3): Prepare, Play,
// Stop, Pause, Destroy, State, Properties, SetVariable and GetVariable on a cue::CueId. A cue's variable index is the
// engine's index of a cue instance variable (IXACTCue::GetVariableIndex names no global variable). The engine's State,
// Properties, GetVariable and Destroy answer with no result: where the guest warned that XACT refused one of them,
// natively it warns that the engine no longer has the cue (kNotFound), the one way they fail.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <optional>

#include "core/native.h"
#include "core/native_alloc.h"
#include "cue/cue_engine.h"
#include "lib/fwaudio/audiocategory.h"
#include "lib/fwaudio/audiosystemwrapper.h"
#include "lib/fwaudio/bank_types.h"
#include "lib/fwaudio/cueinfo.h"
#include "lib/fwaudio/cueinstance.h"
#include "lib/fwaudio/dsp.h"
#include "lib/fwaudio/dsp_pending.h"
#include "lib/fwaudio/listener.h"
#include "lib/fwaudio/listener_pending.h"
#include "lib/fwaudio/path_pending.h"
#include "lib/fwaudio/submix.h"
#include "math/math_trig.h"
#include "math/math_vec.h"
#include "ml/ml_fpu.h"

namespace detip::native::fwaudio {

namespace {

constexpr float kStartVolume = 1.0f;       // 0x82B9CE68: the volume a new cue starts at
constexpr float kMilliseconds = 0.001f;    // 0x8204A4A0
constexpr float kSilenceDecibels = -96.0f;  // 0x82161934
constexpr double kDecibelScale = 20.0;     // 0x82062678
constexpr uint32_t kTextBytes = 1024;

// Initialise's flags.
constexpr uint32_t kInitNoEffectChain = 0x0001;
constexpr uint32_t kInitNoReverb = 0x0002;
constexpr uint32_t kInitStartOffset = 0x1000;

// AudioCueInfo_c's flags (+0x78).
constexpr uint32_t kInfoNoReverb = 0x002;
constexpr uint32_t kInfoNeverDeferred = 0x010;
constexpr uint32_t kInfoRestartsOnStop = 0x040;
constexpr uint32_t kInfoDucksOthers = 0x080;
constexpr uint32_t kInfoStopsInteractively = 0x100;
constexpr uint32_t kInfoKeptWhenCulled = 0x045;      // looping (0x01), 0x04 or restarting on stop: culled for now, not stopped
constexpr uint32_t kInfoNotPausedWhenCulled = 0x00C;

// AudioSystem_c's status (+0x5C, its vtable's slot 0x14 reads it).
constexpr uint32_t kSystemRunning = 2;
constexpr uint32_t kSystemShuttingDown = 3;

// The connection models InitConnectionModel knows: 0 a volume voice heard by no listener, 1 and 2 one heard by a listener.
constexpr uint32_t kModelCount = 3;
constexpr uint32_t kModelListened = 1;

// The main voice's special effect kind whose angle comes from the cue's start offset (a line pass).
constexpr int32_t kEffectLinePassFromOffset = 1;

// The most duck handles operator new[] is asked for as they are; past them it is asked for 0xFFFFFFFF bytes.
constexpr uint32_t kMaxDuckHandles = 0x3FFFFFFF;
constexpr uint32_t kTooMany = 0xFFFFFFFFu;

constexpr const char* kDestroyingMessage = "AudioCueInstance_c::DestroyXactCue (0x%x) - Destroying XACT cue for %d (0x%08x)";                                    // 0x82099248
constexpr const char* kUnregisterDestroyedMessage = "AudioCueInstance_c::DestroyXactCue: could not unregister DESTROYED notification! %x";                   // 0x820991F0
constexpr const char* kDestroyFailedMessage = "AudioCueInstance_c::DestroyXactCue: could not destroy a cue! %x";                                              // 0x820991B0
constexpr const char* kPauseFailedMessage = "AudioCueInstance_c::Pause: cue pause failed! %x";                                                                // 0x8209931C
constexpr const char* kPausedMessage = "AudioCueInstance_c::Pause (0x%x) - Paused XACT cue 0x%08x (%d)";                                                      // 0x820992DC
constexpr const char* kUnpausedMessage = "AudioCueInstance_c::Pause (0x%x) - Unpaused XACT cue 0x%08x (%d)";                                                  // 0x82099298
constexpr const char* kIsPausedMessage = "AudioCueInstance_c::IsPaused: failed to get state of cue! %x";                                                      // 0x8209934C
constexpr const char* kStoppedTwiceMessage = "AudioCueInstance_c::Stop: cue %d has already been stopped, don't stop it twice!";                               // 0x82099400
constexpr const char* kStoppingMessage = "AudioCueInstance_c::Stop (0x%x) - Stopping XACT cue 0x%08x (%d)";                                                   // 0x820993C0
constexpr const char* kStopFailedMessage = "AudioCueInstance_c::Stop: could not stop cue! %x";                                                                // 0x8209938C
constexpr const char* kStopTemporarilyMessage = "AudioCueInstance_c::StopTemporarily (0x%x) - Temporarily stopping XACT cue 0x%08x (%d)";                     // 0x82099558
constexpr const char* kRestartMessage = "AudioCueInstance_c::Restart (0x%x) - Restarting XACT cue 0x%08x (%d)";                                               // 0x820995B0
constexpr const char* kDestructorMessage = "AudioCueInstance_c::~AudioCueInstance_c (0x%x) - Destructor for %d (0x%08x)";                                    // 0x82099BF0
constexpr const char* kChangeMessage = "AudioCueInstance_c::Change (0x%x) - IM Change called for XACT cue 0x%08x (%d)";                                       // 0x82099D90
constexpr const char* kAlreadyStoppedMessage = "AudioCueInstance_c::PlayPrepared: cue %d has already been stopped, don't play it again!";                    // 0x82099450
constexpr const char* kPlayRequestMessage = "AudioCueInstance_c::PlayPrepared (0x%x) - Play request for XACT cue 0x%08x (%d)";                                // 0x82099508
constexpr const char* kPlayFailedMessage = "AudioCueInstance_c::PlayPrepared: failed to play cue %d, but not due to instance limits! %x";                     // 0x820994A8
constexpr const char* kInitialiseMessage = "AudioCueInstance_c::Initialise (0x%x) - Initialising %s (%d)";                                                    // 0x8209A028
constexpr const char* kBanksNotReadyMessage = "AudioCueInstance_c::Initialise: wavebanks weren't ready for cue %s (0x%08x)!";                                // 0x82099FD8
constexpr const char* kDeferMessage = "AudioCueInstance_c::Prepare : deferring %s (%d) to a later frame";                                                     // 0x82099F08
constexpr const char* kPreparingMessage = "AudioCueInstance_c::Prepare (0x%x) - Preparing XACT cue for %s (%d)";                                              // 0x82099EC0
constexpr const char* kPrepareFailedMessage = "AudioCueInstance_c::Prepare: failed to prepare cue %s (0x%08x)! %x";                                          // 0x82099DE0
constexpr const char* kDestroyNotifyMessage = "AudioCueInstance_c::Prepare: could not register DESTROYED notification! %x";                                  // 0x82099E70
constexpr const char* kPreparedMessage = "AudioCueInstance_c::Prepare (0x%x) - Prepared XACT cue for %d (0x%08x)";                                           // 0x82099E28
constexpr const char* kMysteryStateMessage = "AudioCueInstance_c::Tick: cue 0x%08x (%d) in a mystery state?";                                                 // 0x82099F4C
constexpr const char* kTickBanksMessage = "AudioCueInstance_c::Tick: wavebanks weren't ready for cue %s (0x%08x)!";                                          // 0x82099F90
constexpr const char* kNotifyMessage = "AudioCueInstance_c::ProcessNotification (0x%x) - Recieved notification %d for XACT cue 0x%08x (%d)";                 // 0x82099B20
constexpr const char* kUnknownNotifyMessage = "AudioCueInstance_c::ProcessNotification: why are we receiving a cue notification %d?\n";                     // 0x82099AC8
constexpr const char* kDestroyedMessage = "AudioCueInstance_c::ProcessNotification: cue \"%s\" (%d) unexpectedly destroyed (0x%08x)\n";                     // 0x82099A70
constexpr const char* kConstructorMessage = "AudioCueInstance_c::AudioCueInstance_c (0x%x) - Constructor for %s (%d)";                                       // 0x82099D48
constexpr const char* kPropertiesMessage = "AudioCueInstance_c::InteractiveStateIsStop: could not get cue properties of %s (%d)! %x";                        // 0x820996F8
constexpr const char* kDistanceCullMessage = "AudioCueInstance_c::DistanceCull : Distance culling m_cue %s";                                                  // 0x82099750
constexpr const char* kSetSliderMessage = "AudioCueInstance_c::ApplySliderValue (0x%x) - Setting slider \"%s\" to %f for %s (%d)";                          // 0x82099650
constexpr const char* kSetVariableMessage = "AudioCueInstance_c::ApplySliderValue: could not set variable \"%s\" for %s! (%d) HR %x";                        // 0x820995F8
constexpr const char* kGetVariableMessage = "AudioCueInstance_c::GetSliderValue: could not get variable \"%s\"! %x";                                         // 0x82099890
constexpr const char* kConnectMessage = "AudioCueInstance_c::ConnectToSubmixVoice (0x%x) : Connecting XACT cue 0x%08x (%d) to submix voice %d";              // 0x82099B88
constexpr const char* kDurationMessage = "AudioCueInstance_c::GetDuration: could not get cue properties of %s (%d)! %x";                                      // 0x820996A8
constexpr const char* kRangeStoppedText = "(Range Stopped)";                                                                                                  // 0x820998F8
constexpr const char* kEmptyText = "";                                                                                                                         // 0x820A0E08
constexpr const char* k3DStringFormat = "%s (%d): %.2fm [ %.2f / %.2fdB ] %s";                                                                                // 0x820998D4
constexpr const char* kNullEffectMessage = "AudioCueInstance_c::UpdateSecondaryDSPEffect - Retrieved NULL pointer from effects vector";                      // 0x82099968
constexpr const char* kBadProviderMessage = "AudioCueInstance_c::UpdateSecondaryDSPEffect - Found invalid effect value provider %d (0x%.x)";                // 0x82099908
constexpr const char* kStatusFormat = "%s (0x%08x):    %s%s%s, handle %d, scene %x, vol %.2f, dist vol %.2f (actual dist %.2f, curve x value %f)";          // 0x82099790
constexpr const char* kRangeStoppedSuffix = " (range stopped)";                                                                                               // 0x82099808
constexpr const char* kPausedSuffix = " (paused)";                                                                                                            // 0x820997FC
constexpr const char* kBadModelMessage = "AudioCueInstance_c::InitConnectionModel - Invalid connection model.";                                              // 0x82099CA0
constexpr const char* kVolumeVoiceMessage = "AudioCueInstance_c::InitConnectionModel (0x%x) : Created volume submix voice %d for cue %s (%d)";              // 0x82099C40
constexpr const char* kMainVoiceMessage = "AudioCueInstance_c::CreateMainSubmixVoice (0x%x) : Created main submix voice %d for cue %s";                     // 0x82099CE8
constexpr const char* kCreatedVoiceMessage = "AudioSubmixVoiceManager_c::CreateSubmixVoice (0x%x) : Created submix voice %d (0x%x)";                        // 0x82099A18
constexpr const char* kCreateFailedMessage = "AudioSubmixVoiceManager_c::CreateSubmixVoice - Failed to create a submix voice.";                              // 0x820999C8

// ShowStatus's look of each state: its name and colour.
struct StatusLook {
  const char* text;
  uint8_t red;
  uint8_t green;
  uint8_t blue;
};

constexpr StatusLook kStatusLooks[8] = {
    {"Not playing", 255, 0, 0},             // 0x82099880
    {"Waiting for Wavebanks", 255, 128, 0},  // 0x82099868
    {"Deferred", 128, 128, 0},              // 0x8209985C
    {"Preparing", 255, 128, 0},             // 0x82099850
    {"Prepared", 0, 128, 0},                // 0x82099844
    {"Playing", 0, 255, 0},                 // 0x8209983C
    {"Stopping", 0, 128, 0},                // 0x82099830
    {"Destroying", 128, 0, 0},              // 0x82099824
};
constexpr StatusLook kUnknownStatus = {"??????", 255, 0, 0};  // 0x8209981C

cue::Engine* Engine() {
  return AudioSystemGlobal()->engine;
}

// The engine's result as the guest's messages print an HRESULT (%x).
int32_t ResultText(cue::Result result) {
  return static_cast<int32_t>(result);
}

// A cue as the guest's messages print the IXACTCue pointer (0x%08x): its index in the engine.
uint32_t CueText(cue::CueId cue) {
  return cue.index;
}

// Whether the engine still has the cue (State, Properties, GetVariable and Destroy have no other failure).
bool CueAlive(cue::CueId cue) {
  return Engine()->RefOf(cue).has_value();
}

// IXACTCue::GetVariableIndex(name): the engine's index of the cue instance variable of that name, none for a name that
// is not one.
std::optional<uint16_t> CueVariableIndex(const char* name) {
  const std::optional<uint16_t> index = Engine()->FindVariable(name);
  if (!index || !Engine()->project().variables[*index].perCue) {
    return std::nullopt;
  }
  return index;
}

// The name of the cue's AudioCueInfo_c.
const char* InfoName(const AudioCueInfo_c* info) {
  return msstd::StringData(AudioCueInfo_c__Name(info));
}

bool StoppedForNow(const AudioCueInstance_c* self) {
  return (self->flags & kCueInstanceStoppedForNow) != 0;
}

// The cue's log line with itself, its engine cue and its handle.
void LogCue(const AudioCueInstance_c* self, const char* message) {
  AudioSystem_c__PrintInfo(AudioSystemGlobal(), message, AddressText(self), CueText(self->cue), self->handle);
}

// IXACTCue::Pause(pause) on the cue, with its warning or log line.
void PauseCue(AudioCueInstance_c* self, bool pause, const char* message) {
  if (!self->cue) {
    return;
  }
  const cue::Result result = Engine()->Pause(self->cue, pause);
  if (result != cue::Result::kOk) {
    AudioSystem_c__PrintWarning(AudioSystemGlobal(), kPauseFailedMessage, ResultText(result));
    return;
  }
  if (AudioDebugShowCueInfo()) {
    LogCue(self, message);
  }
}

// The markers' tick: each AudioCueMarker_c of the vector updated.
void UpdateMarkers(AudioCueInstance_c* self) {
  for (Ptr<AudioCueMarker_c>* it = self->markers.first; it != self->markers.last.get(); ++it) {
    AudioCueMarker_c__Update(*it);
  }
}

// The volume sent to the volume voice when it or its scale changed (a NaN always counts as changed).
void ApplyVolume(AudioCueInstance_c* self) {
  const float volume = self->volume;
  if (volume == self->sentVolume && self->volumeScale == self->sentVolumeScale) {
    return;
  }
  AudioSubmixVoiceManager_c__SetSubmixVoiceVolume(self->submixVoices, self->volumeVoice, self->volumeScale * volume);
  self->sentVolume = self->volume;
  self->sentVolumeScale = self->volumeScale;
}

// A playing cue's ducking: each category it ducks set to 1 - (1 - duck volume) * scale * volume.
void DuckCategories(AudioCueInstance_c* self) {
  const AudioCueInfo_c* info = self->info;
  if (!self->duckHandles || (AudioCueInfo_c__Flags(info) & kInfoDucksOthers) == 0) {
    return;
  }
  for (uint32_t i = 0; i < AudioCueInfo_c__DuckCount(info); ++i) {
    const float kept = 1.0f - AudioCueInfo_c__DuckVolume(info, i);
    const float scaled = kept * self->volumeScale;
    const float volume = 1.0f - scaled * self->volume;
    const uint32_t duck = self->duckHandles.get()[i];
    AudioCategoryManager_c__ChangeDuckVolume(AudioCategoryManager_c__Instance(), duck, volume);
  }
}

// One of the game's callbacks of the cue, when set: told the info's token, the cue's handle and its context.
void CallBack(const AudioCueInstance_c* self, AudioCueCallback callback, void* context) {
  if (callback != nullptr) {
    callback(AudioCueInfo_c__Token(self->info), self->handle, context);
  }
}

// The cue started: each duck of its info started on its category (audioCategoryDuckVolume with the duck's volume and
// fade in) and the handles kept in a new array (the game's operator new[]) for the stop.
void StartDucks(AudioCueInstance_c* self) {
  const AudioCueInfo_c* info = self->info;
  self->state = kCueInstancePlaying;
  const uint32_t count = AudioCueInfo_c__DuckCount(info);
  if (count == 0) {
    self->duckHandles = nullptr;
    return;
  }
  self->duckHandles = static_cast<uint32_t*>(native::Allocate(count > kMaxDuckHandles ? kTooMany : count * static_cast<uint32_t>(sizeof(uint32_t))));
  for (uint32_t i = 0; i < AudioCueInfo_c__DuckCount(info); ++i) {
    const uint32_t duck = audio::audioCategoryDuckVolume(AudioCueInfo_c__DuckCategory(info, i), AudioCueInfo_c__DuckVolume(info, i), AudioCueInfo_c__DuckFadeIn(info, i));
    self->duckHandles.get()[i] = duck;
  }
}

// The cue stopped (or was destroyed): its ducks ended with their fade out and the handle array freed, the stopped
// callback called while the system runs, then the cue left stopped, or (stopped for now, or an info that restarts) its
// engine cue destroyed and the instance put back to wait: playing state 5 to restart in range, or waiting.
void Stopped(AudioCueInstance_c* self, const cue::Notification* notification) {
  if (self->duckHandles) {
    const AudioCueInfo_c* info = self->info;
    for (uint32_t i = 0; i < AudioCueInfo_c__DuckCount(info); ++i) {
      audio::audioCategoryUnDuck(self->duckHandles.get()[i], AudioCueInfo_c__DuckFadeOut(info, i));
    }
    native::Free(self->duckHandles.get());
    self->duckHandles = nullptr;
  }
  if (self->stoppedCallback && AudioSystem_c__Instance()->status == kSystemRunning) {
    CallBack(self, self->stoppedCallback, self->stoppedContext.get());
  }
  const bool gone = (self->flags & kCueInstanceStoppedByGame) != 0 || AudioSystemGlobal()->status == kSystemShuttingDown || notification->type == cue::NotificationType::kCueDestroyed;
  if (!gone) {
    int32_t state = kCueInstanceStopped;
    if (StoppedForNow(self)) {
      AudioCueInstance_c__DestroyXactCue(self);
      state = kCueInstancePlaying;
    } else if ((AudioCueInfo_c__Flags(self->info) & kInfoRestartsOnStop) != 0) {
      AudioCueInstance_c__DestroyXactCue(self);
      state = kCueInstanceWaiting;
    }
    if (state != kCueInstanceStopped) {
      self->state = state;
      self->flags = static_cast<uint16_t>(self->flags & ~kCueInstanceIsPlaying);
      return;
    }
  }
  self->state = kCueInstanceStopped;
}

// The sphere of influence the system's loudness callback gives a loudness or emitter class, 0 without one.
float Sphere(const AudioSystem_c* system, int32_t value) {
  if (!system->loudnessCallback) {
    return 0.0f;
  }
  return system->loudnessCallback(value);
}

// The speaker angles of a cue's channel count (the audio system's table), null for a count without them.
const float* SpeakerAngles(int32_t channels) {
  switch (channels) {
    case 1:
      return &AudioSystem_c__Instance()->channelAzimuths[0];
    case 2:
      return &AudioSystem_c__Instance()->channelAzimuths[1];
    case 4:
      return &AudioSystem_c__Instance()->channelAzimuths[3];
    case 6:
      return &AudioSystem_c__Instance()->channelAzimuths[7];
    default:
      return nullptr;
  }
}

void SetColour(uint8_t* colour, uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha) {
  colour[0] = red;
  colour[1] = green;
  colour[2] = blue;
  colour[3] = alpha;
}

// AudioSubmixVoiceManager_c::CreateSubmixVoice<Voice>: a voice made by Construct in fwaudio's memory, its sends found
// from the ids (FindConnectVoices) and its bus created (its Create, slot 0x2C, given the rest), then entered in the voice
// map under the next id. The id, or -1 when it could not be made. Each made voice uses an id up, its Create failed or
// not; a voice whose Create failed is left allocated.
template <typename Voice, Voice* (*Construct)(Voice*, AudioWorkspace_c*)>
int32_t CreateVoice(AudioSubmixVoiceManager_c* self, const AudioDSPEffectIdVector_s* ids, int32_t listener, uint32_t reverbType, int32_t channels, uint32_t flags, int32_t effectChain, const int32_t* levels, const int32_t* percents, const AudioSpecialEffectDesc_s* effect) {
  int32_t id = kCueInstanceNoVoice;
  Voice* voice = nullptr;
  if (void* memory = AudioWavebank_c__operator_new(static_cast<uint32_t>(sizeof(Voice)))) {
    voice = Construct(static_cast<Voice*>(memory), self->workspace);
  }
  if (voice == nullptr) {
    AudioSystem_c__OutOfMemory(AudioSystem_c__Instance(), 0);
    return id;
  }
  AudioSubmixVoicePtrVector_s sends{};
  AudioSubmixVoiceManager_c__FindConnectVoices(self, ids, listener, reverbType, &sends);
  if (voice->vtable->create(voice, &sends, channels, flags, effectChain, levels, percents, effect)) {
    id = self->nextClusterId;
    *msstd::tree::Index(&self->voices, id) = voice;
    if (AudioDebugShowSubmixInfo()) {
      AudioSystem_c__PrintInfo(AudioSystem_c__Instance(), kCreatedVoiceMessage, AddressText(self), id, AddressText(voice));
    }
  } else {
    AudioSystem_c__AudioSystemError(AudioSystem_c__Instance(), kErrorLevel, kCreateFailedMessage);
  }
  ++self->nextClusterId;
  msstd::vector::Tidy(&sends);
  return id;
}

}  // namespace

// AudioCueInstance_c::DestroyXactCue(self): the engine cue's destroyed notification dropped, the cue forgotten by the
// system and destroyed (each failure a warning), and the instance left without one.
void AudioCueInstance_c__DestroyXactCue(AudioCueInstance_c* self) {
  if (AudioDebugShowCueInfo()) {
    AudioSystem_c__PrintInfo(AudioSystemGlobal(), kDestroyingMessage, AddressText(self), self->handle, CueText(self->cue));
  }
  if (self->cue) {
    const cue::Result unregistered = Engine()->UnregisterCueNotification(self->cue, cue::NotificationType::kCueDestroyed);
    if (unregistered != cue::Result::kOk) {
      AudioSystem_c__PrintWarning(AudioSystemGlobal(), kUnregisterDestroyedMessage, ResultText(unregistered));
    }
    AudioSystem_c__UnregisterXactCue(AudioSystemGlobal(), self->cue);
    if (CueAlive(self->cue)) {
      Engine()->Destroy(self->cue);
    } else {
      AudioSystem_c__PrintWarning(AudioSystemGlobal(), kDestroyFailedMessage, ResultText(cue::Result::kNotFound));
    }
  }
  self->cue = {};
}
DETIP_NATIVE(sub_82A5F7B8, AudioCueInstance_c__DestroyXactCue);

// AudioCueInstance_c::Pause(self, pause): a counted pause: the engine's cue paused on the first pause and resumed on
// the last resume (a warning when the engine refuses, a log line otherwise).
void AudioCueInstance_c__Pause(AudioCueInstance_c* self, bool pause) {
  const uint16_t count = self->pauseCount;
  if (pause) {
    if (count == 0) {
      PauseCue(self, true, kPausedMessage);
    }
    self->pauseCount = static_cast<uint16_t>(self->pauseCount + 1);
    return;
  }
  if (count == 0) {
    return;
  }
  self->pauseCount = static_cast<uint16_t>(count - 1);
  if (self->pauseCount != 0) {
    return;
  }
  PauseCue(self, false, kUnpausedMessage);
}
DETIP_NATIVE(sub_82A5F8A8, AudioCueInstance_c__Pause);

// AudioCueInstance_c::IsPaused(self): whether the engine has the cue paused (a warning and false when it cannot say).
bool AudioCueInstance_c__IsPaused(AudioCueInstance_c* self) {
  if (!self->cue) {
    return false;
  }
  if (!CueAlive(self->cue)) {
    AudioSystem_c__PrintWarning(AudioSystemGlobal(), kIsPausedMessage, ResultText(cue::Result::kNotFound));
    return false;
  }
  return (Engine()->State(self->cue) & cue::kStatePaused) != 0;
}
DETIP_NATIVE(sub_82A5F9F0, AudioCueInstance_c__IsPaused);

// AudioCueInstance_c::Stop(self, immediate): a cue still waiting is stopped at once. Otherwise, unless it was already
// stopped and this is no immediate stop (a paused cue always stops immediately), the engine's cue is told to stop (a
// warning when it refuses) and the instance is stopping, or stopped without an engine cue.
void AudioCueInstance_c__Stop(AudioCueInstance_c* self, bool immediate) {
  if (self->state == kCueInstanceWaiting || self->state == kCueInstanceDeferred) {
    self->state = kCueInstanceStopped;
    self->flags = static_cast<uint16_t>(self->flags | kCueInstanceStoppedByGame);
    return;
  }
  if (AudioCueInstance_c__IsPaused(self)) {
    immediate = true;
  }
  if ((self->flags & kCueInstanceStoppedByGame) != 0 && !immediate) {
    if (AudioDebugShowCueInfo()) {
      AudioSystem_c__PrintInfo(AudioSystemGlobal(), kStoppedTwiceMessage, self->handle);
    }
    return;
  }
  if (AudioDebugShowCueInfo()) {
    LogCue(self, kStoppingMessage);
  }
  self->flags = static_cast<uint16_t>(self->flags | kCueInstanceStoppedByGame);
  if (!self->cue) {
    self->state = kCueInstanceStopped;
    return;
  }
  const cue::Result result = Engine()->Stop(self->cue, immediate);
  if (result != cue::Result::kOk) {
    AudioSystem_c__PrintWarning(AudioSystemGlobal(), kStopFailedMessage, ResultText(result));
  }
  self->state = kCueInstanceStopping;
}
DETIP_NATIVE(sub_82A5FA60, AudioCueInstance_c__Stop);

// AudioCueInstance_c::StopTemporarily(self): a playing cue's engine cue stopped at once (a stopping one through Stop),
// and the cue marked stopped for now, to restart when it comes back in range.
void AudioCueInstance_c__StopTemporarily(AudioCueInstance_c* self) {
  if (AudioDebugShowCueInfo()) {
    LogCue(self, kStopTemporarilyMessage);
  }
  if (self->state >= kCueInstancePreparing && self->state <= kCueInstancePlaying) {
    if (self->cue) {
      Engine()->Stop(self->cue, true);
    }
  } else if (self->state == kCueInstanceStopping) {
    AudioCueInstance_c__Stop(self, true);
  }
  self->flags = static_cast<uint16_t>(self->flags | kCueInstanceStoppedForNow);
}
DETIP_NATIVE(sub_82A5FCB8, AudioCueInstance_c__StopTemporarily);

// AudioCueInstance_c::Restart(self): a cue stopped for now goes back to waiting. Its handle.
uint32_t AudioCueInstance_c__Restart(AudioCueInstance_c* self) {
  if (AudioDebugShowCueInfo()) {
    LogCue(self, kRestartMessage);
  }
  self->state = kCueInstanceWaiting;
  self->flags = static_cast<uint16_t>(self->flags & ~kCueInstanceStoppedForNow);
  return self->handle;
}
DETIP_NATIVE(sub_82A5FD68, AudioCueInstance_c__Restart);

// AudioCueInstance_c::SetReverbVolume(self, volume): the reverb send of the cue's volume voice set to volume, or to 0
// when the cue does not keep its reverb. Nothing without a volume voice.
void AudioCueInstance_c__SetReverbVolume(AudioCueInstance_c* self, float volume) {
  if (self->volumeVoice == kCueInstanceNoVoice) {
    return;
  }
  const float sent = self->keepsReverb != 0 ? volume : 0.0f;
  AudioSubmixVoiceManager_c__SetSubmixVoiceReverbVolume(self->submixVoices, self->volumeVoice, sent);
}
DETIP_NATIVE(sub_82A5FDD8, AudioCueInstance_c__SetReverbVolume);

// AudioCueInstance_c::ClearConnections(self): the cue's volume voice released and forgotten.
void AudioCueInstance_c__ClearConnections(AudioCueInstance_c* self) {
  if (self->volumeVoice == kCueInstanceNoVoice) {
    return;
  }
  AudioSubmixVoiceManager_c__ReleaseSubmixVoice(self->submixVoices, self->volumeVoice);
  self->volumeVoice = kCueInstanceNoVoice;
}
DETIP_NATIVE(sub_82A5FE08, AudioCueInstance_c__ClearConnections);

// AudioCueInstance_c::EmptyMarkerList(self): every marker deleted (its scalar deleting destructor, the vtable's slot 0)
// and erased from the vector.
void AudioCueInstance_c__EmptyMarkerList(AudioCueInstance_c* self) {
  msstd::msVectorIterator_s<AudioCueMarkerPtrVector_s> it{&self->markers, self->markers.first};
  while (it.element != self->markers.last.get()) {
    if (AudioCueMarker_c* marker = *it.element) {
      AudioCueMarker_c__scalar_deleting_dtor(marker, 1);
    }
    msstd::msVectorIterator_s<AudioCueMarkerPtrVector_s> next;
    std__vector_AudioSoundSourceManager_c_ListenerInfoPtr__erase(&next, &self->markers, it);
    it = next;
  }
}
DETIP_NATIVE(sub_82A60898, AudioCueInstance_c__EmptyMarkerList);

// AudioCueInstance_c::~AudioCueInstance_c(self): the cue stopped for good, its volume voice released, its markers
// deleted, its engine cue destroyed, and its handle forgotten by the system; then its variable map and marker vector
// freed.
void AudioCueInstance_c__dtor(AudioCueInstance_c* self) {
  if (AudioDebugShowCueInfo()) {
    AudioSystem_c__PrintInfo(AudioSystemGlobal(), kDestructorMessage, AddressText(self), self->handle, CueText(self->cue));
  }
  self->state = kCueInstanceStopped;
  AudioCueInstance_c__ClearConnections(self);
  AudioCueInstance_c__EmptyMarkerList(self);
  AudioCueInstance_c__DestroyXactCue(self);
  AudioSystem_c__UnRegisterCue(AudioSystemGlobal(), self->handle);
  msstd::tree::Destroy(&self->variables);
  msstd::vector::Tidy(&self->markers);
}
DETIP_NATIVE(sub_82A61500, AudioCueInstance_c__dtor);

// AudioCueInstance_c::SetSliderValue(self, name, value): the cue variable's value remembered and applied to the cue.
void AudioCueInstance_c__SetSliderValue(AudioCueInstance_c* self, const char* name, float value) {
  msstd::msString_s key;
  msstd::std__basic_string_char__basic_string(&key, name);
  *msstd::tree::Index(&self->variables, key) = value;
  msstd::std__basic_string_char___Tidy(&key, true, 0);
  AudioCueInstance_c__ApplySliderValue(self, name, value);
}
DETIP_NATIVE(sub_82A61A60, AudioCueInstance_c__SetSliderValue);

// AudioCueInstance_c::Change(self, info): an interactive cue moved to another AudioCueInfo_c (the old info decides
// whether it is interactive), with the new info's interactive variable set.
void AudioCueInstance_c__Change(AudioCueInstance_c* self, AudioCueInfo_c* info) {
  if (!AudioCueInfo_c__ReusesInstance(self->info)) {
    return;
  }
  if (AudioDebugShowCueInfo()) {
    LogCue(self, kChangeMessage);
  }
  self->info = info;
  AudioCueInstance_c__SetSliderValue(self, msstd::StringData(AudioCueInfo_c__InteractiveVariable(info)), AudioCueInfo_c__InteractiveValue(info));
}
DETIP_NATIVE(sub_82A61AE0, AudioCueInstance_c__Change);

// AudioCueInstance_c::PlayPrepared(self): the prepared cue played. A cue the game stopped is not played again (a
// warning, 0); a cue still waiting, still in its delay, on no volume voice or already playing is only marked as asked
// to play and keeps its handle. A failed play stops it for good, with a warning unless the instance limit refused it.
// The cue's handle, or 0.
uint32_t AudioCueInstance_c__PlayPrepared(AudioCueInstance_c* self) {
  if ((self->flags & kCueInstanceStoppedByGame) != 0) {
    AudioSystem_c__PrintWarning(AudioSystemGlobal(), kAlreadyStoppedMessage, self->handle);
    return 0;
  }
  if (AudioDebugShowCueInfo()) {
    AudioSystem_c__PrintInfo(AudioSystemGlobal(), kPlayRequestMessage, AddressText(self), CueText(self->cue), self->handle);
  }
  const uint16_t flags = static_cast<uint16_t>(self->flags | kCueInstancePlayRequested);
  const int32_t state = self->state;
  self->flags = flags;
  if (state == kCueInstanceWaiting || state == kCueInstanceDeferred) {
    return self->handle;
  }
  if (self->waited < self->delay || self->volumeVoice == kCueInstanceNoVoice || (flags & kCueInstanceIsPlaying) != 0) {
    return self->handle;
  }
  const cue::Result result = Engine()->Play(self->cue);
  if (result == cue::Result::kOk) {
    self->state = kCueInstancePlaying;
    self->flags = static_cast<uint16_t>(self->flags | kCueInstanceIsPlaying);
    return self->handle;
  }
  if (result != cue::Result::kInstanceLimitFailToPlay) {
    AudioSystem_c__PrintWarning(AudioSystemGlobal(), kPlayFailedMessage, self->handle, ResultText(result));
  }
  self->state = kCueInstanceStopped;
  self->flags = static_cast<uint16_t>(self->flags | kCueInstanceStoppedByGame);
  return 0;
}
DETIP_NATIVE(sub_82A5FB88, AudioCueInstance_c__PlayPrepared);

// AudioCueInstance_c::Prepare(self): the engine's cue prepared from its sound bank, unless the frame's cap of prepares
// is reached for a cue that may wait and has not waited past the system's defer time (then it is deferred). A prepared
// cue counts towards the cap, marks its wave banks used, is registered by its engine cue with a destroyed notification,
// joins its volume voice, and gets its cue variables and the interactive variable set. False when the engine refused
// it (stopped; a warning unless the instance limit refused it).
bool AudioCueInstance_c__Prepare(AudioCueInstance_c* self) {
  AudioSystem_c* system = AudioSystemGlobal();
  const uint32_t cap = system->maxCuesToPreparePerFrame;
  const AudioCueInfo_c* info = self->info;
  if (cap != 0 && !(cap > system->cuesPreparedThisFrame) && (AudioCueInfo_c__Flags(info) & kInfoNeverDeferred) == 0) {
    if (!(self->waited > system->maxCueDeferTime)) {
      if (self->state != kCueInstanceDeferred && AudioDebugShowCueInfo()) {
        AudioSystem_c__PrintInfo(system, kDeferMessage, InfoName(info), self->handle);
      }
      self->state = kCueInstanceDeferred;
      return true;
    }
  }
  if (AudioDebugShowCueInfo()) {
    AudioSystem_c__PrintInfo(system, kPreparingMessage, AddressText(self), InfoName(self->info), self->handle);
  }
  const AudioCueInfo_c* cueInfo = self->info;
  const cue::CueRef ref{static_cast<uint16_t>(AudioCueInfo_c__Soundbank(cueInfo)->engineBank), AudioCueInfo_c__CueIndex(cueInfo)};
  const cue::Result result = Engine()->Prepare(ref, self->cue);
  if (result != cue::Result::kOk) {
    if (result != cue::Result::kInstanceLimitFailToPlay) {
      const AudioCueInfo_c* failed = self->info;
      AudioSystem_c__PrintWarning(AudioSystemGlobal(), kPrepareFailedMessage, InfoName(failed), AudioCueInfo_c__Token(failed), ResultText(result));
    }
    self->state = kCueInstanceStopped;
    return false;
  }
  ++AudioSystemGlobal()->cuesPreparedThisFrame;
  self->state = kCueInstancePreparing;
  AudioCueInfo_c__MarkWavebanksAsUsed(self->info);
  AudioSystem_c__RegisterXactCue(AudioSystemGlobal(), self->cue, self);
  const cue::Result registered = Engine()->RegisterCueNotification(self->cue, cue::NotificationType::kCueDestroyed);
  if (registered != cue::Result::kOk) {
    AudioSystem_c__PrintWarning(AudioSystemGlobal(), kDestroyNotifyMessage, ResultText(registered));
  }
  if (self->volumeVoice != kCueInstanceNoVoice) {
    AudioCueInstance_c__ConnectToSubmixVoice(self);
  }
  for (AudioCueVariableMap_s::Node* node = self->variables.head->left; node != self->variables.head.get(); node = msstd::tree::Next(node)) {
    AudioCueInstance_c__ApplySliderValue(self, msstd::StringData(&node->key), node->value);
  }
  const AudioCueInfo_c* interactive = self->info;
  if (AudioCueInfo_c__ReusesInstance(interactive)) {
    AudioCueInstance_c__SetSliderValue(self, msstd::StringData(AudioCueInfo_c__InteractiveVariable(interactive)), AudioCueInfo_c__InteractiveValue(interactive));
  }
  if (AudioDebugShowCueInfo()) {
    AudioSystem_c__PrintInfo(AudioSystemGlobal(), kPreparedMessage, AddressText(self), self->handle, CueText(self->cue));
  }
  return true;
}
DETIP_NATIVE(sub_82A61B80, AudioCueInstance_c__Prepare);

// AudioCueInstance_c::Initialise(self, flags, startOffset, positional, playThreshold): the cue prepared when its wave
// banks are ready, or the banks requested and the cue left waiting when they may load on request (else a warning and
// false); then whether its volume voice goes without the effect chain, its reverb choice, whether it is positional, its
// delay (playThreshold) and, when the flags ask, its start offset set. False when it could not start.
bool AudioCueInstance_c__Initialise(AudioCueInstance_c* self, uint32_t flags, int32_t startOffset, bool positional, float playThreshold) {
  if (AudioDebugShowCueInfo()) {
    AudioSystem_c__PrintInfo(AudioSystemGlobal(), kInitialiseMessage, AddressText(self), InfoName(self->info), self->handle);
  }
  if (AudioCueInfo_c__AreWavebanksReady(self->info)) {
    if (!AudioCueInstance_c__Prepare(self)) {
      return false;
    }
  } else {
    if (AudioSystemGlobal()->loadWavebanksOnRequest == 0) {
      const AudioCueInfo_c* info = self->info;
      AudioSystem_c__PrintWarning(AudioSystemGlobal(), kBanksNotReadyMessage, InfoName(info), AudioCueInfo_c__Token(info));
      return false;
    }
    AudioCueInfo_c__RequestWavebanks(self->info);
    self->state = kCueInstanceWaiting;
  }
  self->noEffectChain = static_cast<uint8_t>(flags & kInitNoEffectChain);
  const bool reverb = (flags & kInitNoReverb) == 0 && (AudioCueInfo_c__Flags(self->info) & kInfoNoReverb) == 0;
  self->delay = playThreshold;
  self->positional = positional ? 1 : 0;
  self->keepsReverb = reverb ? 1 : 0;
  if ((flags & kInitStartOffset) != 0) {
    self->startOffset = static_cast<float>(startOffset);
  }
  return true;
}
DETIP_NATIVE(sub_82A621E0, AudioCueInstance_c__Initialise);

// AudioCueInstance_c::Tick(self, seconds): the cue's wave banks marked used; on a volume voice its distance volume,
// volume and secondary effects updated; its tag cleared and its markers updated; then by state: a waiting or deferred
// cue waits for its wave banks (asking for them when they may load on request) and is prepared, played when asked and
// paused again when it was; a preparing or prepared cue plays once asked; a playing or stopping cue ducks its
// categories and stops when its interactive state says so. Time spent before playing adds to waited. False for a cue
// that is gone (or whose banks are missing), else true.
bool AudioCueInstance_c__Tick(AudioCueInstance_c* self, float seconds) {
  AudioCueInfo_c__MarkWavebanksAsUsed(self->info);
  if (self->volumeVoice != kCueInstanceNoVoice) {
    if (self->positional != 0) {
      AudioCueInstance_c__DoDistanceCalculations(self);
    }
    ApplyVolume(self);
    if (self->effectChain != kCueInstanceNoVoice) {
      AudioCueInstance_c__UpdateSecondaryDSPEffect(self);
    }
  }
  // Retail quirk: the tag is cleared every tick, so a tag lasts until the next tick.
  self->tag = -1;
  UpdateMarkers(self);
  switch (self->state) {
    case kCueInstanceNotPlaying:
    case kCueInstanceStopped:
      return false;
    case kCueInstanceWaiting:
    case kCueInstanceDeferred: {
      self->waited += seconds;
      if (!AudioCueInfo_c__AreWavebanksReady(self->info)) {
        if (AudioSystemGlobal()->loadWavebanksOnRequest != 0) {
          AudioCueInfo_c__RequestWavebanks(self->info);
          return true;
        }
        const AudioCueInfo_c* info = self->info;
        AudioSystem_c__PrintWarning(AudioSystemGlobal(), kTickBanksMessage, InfoName(info), AudioCueInfo_c__Token(info));
        return false;
      }
      if (StoppedForNow(self)) {
        return true;
      }
      if (!AudioCueInstance_c__Prepare(self)) {
        return false;
      }
      if (self->state != kCueInstancePreparing) {
        return true;
      }
      if ((self->flags & kCueInstancePlayRequested) != 0) {
        AudioCueInstance_c__PlayPrepared(self);
      }
      // A cue paused while it was waiting: paused for real now, its pause count kept.
      const uint16_t pauses = self->pauseCount;
      if (pauses != 0) {
        self->pauseCount = 0;
        AudioCueInstance_c__Pause(self, true);
        self->pauseCount = pauses;
      }
      return true;
    }
    case kCueInstancePreparing:
    case kCueInstancePrepared: {
      self->waited += seconds;
      const uint16_t flags = self->flags;
      if ((flags & kCueInstancePlayRequested) != 0 && (flags & kCueInstanceIsPlaying) == 0) {
        AudioCueInstance_c__PlayPrepared(self);
      }
      return true;
    }
    case kCueInstancePlaying:
    case kCueInstanceStopping:
      DuckCategories(self);
      if (AudioCueInstance_c__InteractiveStateIsStop(self) && (AudioCueInfo_c__Flags(self->info) & kInfoStopsInteractively) != 0) {
        AudioCueInstance_c__Stop(self, false);
      }
      return true;
    default:
      AudioSystem_c__PrintWarning(AudioSystemGlobal(), kMysteryStateMessage, AddressText(self), self->handle);
      return true;
  }
}
DETIP_NATIVE(sub_82A61EA0, AudioCueInstance_c__Tick);

// AudioCueInstance_c::ProcessNotification(self, notification): the engine's news of the cue. Prepared: preparing
// becomes prepared, its wave banks are marked used and the prepared callback is called. Play: its ducks start.
// Destroyed (not asked for, a warning): the cue forgotten, then as a stop. Stop: Stopped. Marker: the marker callback,
// and an AudioCueMarker_c kept for the marker. Anything else is a warning.
void AudioCueInstance_c__ProcessNotification(AudioCueInstance_c* self, const cue::Notification* notification) {
  const uint32_t type = static_cast<uint32_t>(notification->type);
  if (AudioDebugShowCueInfo()) {
    AudioSystem_c__PrintInfo(AudioSystemGlobal(), kNotifyMessage, AddressText(self), type, CueText(self->cue), self->handle);
  }
  switch (notification->type) {
    case cue::NotificationType::kCuePrepared:
      if (self->state == kCueInstancePreparing) {
        self->state = kCueInstancePrepared;
      }
      AudioCueInfo_c__MarkWavebanksAsUsed(self->info);
      CallBack(self, self->preparedCallback, self->preparedContext.get());
      return;
    case cue::NotificationType::kCuePlay:
      StartDucks(self);
      return;
    case cue::NotificationType::kCueDestroyed: {
      const AudioCueInfo_c* info = self->info;
      AudioSystem_c__PrintWarning(AudioSystemGlobal(), kDestroyedMessage, InfoName(info), self->handle, CueText(notification->cue));
      AudioSystem_c__UnregisterXactCue(AudioSystemGlobal(), self->cue);
      self->cue = {};
      Stopped(self, notification);
      return;
    }
    case cue::NotificationType::kCueStop:
      Stopped(self, notification);
      return;
    case cue::NotificationType::kMarker: {
      const uint32_t data = cue::NotificationMarkerData(*notification);
      if (self->markerCallback) {
        self->markerCallback(AudioCueInfo_c__Token(self->info), self->handle, self->markerContext.get(), data);
      }
      AudioCueMarker_c* marker = nullptr;
      if (void* memory = AudioWavebank_c__operator_new(static_cast<uint32_t>(sizeof(AudioCueMarker_c)))) {
        const msstd::msString_s* name = AudioCueInfo_c__MarkerName(self->info);
        const uint32_t frame = AudioSystem_c__GetFrameNumber(AudioSystemGlobal());
        const uint32_t ticks = platform::TickCount();
        marker = AudioCueMarker_c__AudioCueMarker_c(static_cast<AudioCueMarker_c*>(memory), ticks, frame, data, name);
      }
      msstd::vector::PushBack(&self->markers, Ptr<AudioCueMarker_c>(marker), kMaxVectorWords);
      return;
    }
    default:
      AudioSystem_c__PrintWarning(AudioSystemGlobal(), kUnknownNotifyMessage, type);
      return;
  }
}
DETIP_NATIVE(sub_82A60EF0, AudioCueInstance_c__ProcessNotification);

// AudioCueInstance_c::AudioCueInstance_c(self, info, workspace): a cue instance of the info in the workspace, with the
// workspace's managers, the next sound handle, its start tick and frame, full volume, no engine cue, no voices and an
// empty variable map, registered with the system under its handle. Its delay is left as the memory had it until
// Initialise sets it. Returns self.
AudioCueInstance_c* AudioCueInstance_c__AudioCueInstance_c(AudioCueInstance_c* self, AudioCueInfo_c* info, AudioWorkspace_c* workspace) {
  self->workspace = workspace;
  self->listeners = workspace->listeners;
  self->submixVoices = workspace->submixVoices;
  self->sources = workspace->sources;
  self->handle = AudioSystem_c__GetNextSoundHandle(AudioSystemGlobal());
  self->cue = {};
  self->state = kCueInstanceNotPlaying;
  self->startTick = platform::TickCount();
  self->startFrame = AudioSystem_c__GetFrameNumber(AudioSystemGlobal());
  self->volume = kStartVolume;
  self->info = info;
  self->sentVolume = 0.0f;
  self->volumeScale = 1.0f;
  self->sentVolumeScale = 0.0f;
  self->distance = 0.0f;
  self->cueId = AudioCueInfo_c__Token(info);
  self->preparedCallback = nullptr;
  self->preparedContext = nullptr;
  self->stoppedCallback = nullptr;
  self->stoppedContext = nullptr;
  self->markerCallback = nullptr;
  self->markerContext = nullptr;
  self->markers.first = nullptr;
  self->markers.last = nullptr;
  self->markers.end = nullptr;
  msstd::tree::Construct(&self->variables);
  self->waited = 0.0f;
  self->noEffectChain = 0;
  self->startOffset = 0.0f;
  self->mainVoice = kCueInstanceNoVoice;
  self->volumeVoice = kCueInstanceNoVoice;
  self->effectChain = kCueInstanceNoVoice;
  self->keepsReverb = 0;
  self->positional = 0;
  self->flags = 0;
  self->tag = -1;
  self->pauseCount = 0;
  self->duckHandles = nullptr;
  if (AudioDebugShowCueInfo()) {
    AudioSystem_c__PrintInfo(AudioSystemGlobal(), kConstructorMessage, AddressText(self), InfoName(self->info), self->handle);
  }
  AudioSystem_c__RegisterCue(AudioSystemGlobal(), self->handle, workspace->id);
  return self;
}
DETIP_NATIVE(sub_82A618F8, AudioCueInstance_c__AudioCueInstance_c);

// AudioCueInstance_c::InteractiveStateIsStop(self): for an interactive cue with an engine cue, whether the engine plays
// no variation of it (XACT's variation index 0xFFFF, the engine's -1). A cue the engine no longer has is a warning.
bool AudioCueInstance_c__InteractiveStateIsStop(AudioCueInstance_c* self) {
  if (!AudioCueInfo_c__ReusesInstance(self->info) || !self->cue) {
    return false;
  }
  if (!CueAlive(self->cue)) {
    AudioSystem_c__PrintWarning(AudioSystemGlobal(), kPropertiesMessage, InfoName(self->info), self->handle, ResultText(cue::Result::kNotFound));
    return false;
  }
  return Engine()->Properties(self->cue).variation < 0;
}
DETIP_NATIVE(sub_82A60350, AudioCueInstance_c__InteractiveStateIsStop);

// AudioCueInstance_c::DistanceCull(self, cullDistance, distance): past the info's maximum distance (scaled by the
// workspace) a cue the info does not keep is stopped, and one it keeps is stopped for now (unless the info never
// pauses it or it already is); back in range a cue stopped for now restarts. cullDistance is not read.
void AudioCueInstance_c__DistanceCull(AudioCueInstance_c* self, float cullDistance, float distance) {
  (void)cullDistance;
  const AudioCueInfo_c* info = self->info;
  const float limit = AudioCueInfo_c__MaxDistance(info) * self->workspace->distanceScalar;
  if (!(distance > limit)) {
    if (StoppedForNow(self)) {
      AudioCueInstance_c__Restart(self);
    }
    return;
  }
  const uint32_t flags = AudioCueInfo_c__Flags(info);
  if ((flags & kInfoKeptWhenCulled) == 0) {
    AudioCueInstance_c__Stop(self, true);
    return;
  }
  if ((flags & kInfoNotPausedWhenCulled) != 0 || StoppedForNow(self)) {
    return;
  }
  if (AudioDebugShowSourceInfo()) {
    AudioSystem_c__PrintInfo(AudioSystemGlobal(), kDistanceCullMessage, InfoName(info));
  }
  AudioCueInstance_c__StopTemporarily(self);
}
DETIP_NATIVE(sub_82A60430, AudioCueInstance_c__DistanceCull);

// AudioCueInstance_c::ApplySliderValue(self, name, value): the engine cue's variable of that name set (nothing without
// a cue or such a variable; a warning when the engine refuses).
void AudioCueInstance_c__ApplySliderValue(AudioCueInstance_c* self, const char* name, float value) {
  if (!self->cue) {
    return;
  }
  if (AudioDebugShowCueInfo()) {
    AudioSystem_c__PrintInfo(AudioSystemGlobal(), kSetSliderMessage, AddressText(self), name, static_cast<double>(value), InfoName(self->info), self->handle);
  }
  const std::optional<uint16_t> index = CueVariableIndex(name);
  if (!index) {
    return;
  }
  const cue::Result result = Engine()->SetVariable(self->cue, *index, value);
  if (result != cue::Result::kOk) {
    AudioSystem_c__PrintWarning(AudioSystemGlobal(), kSetVariableMessage, name, InfoName(self->info), self->handle, ResultText(result));
  }
}
DETIP_NATIVE(sub_82A60140, AudioCueInstance_c__ApplySliderValue);

// AudioCueInstance_c::GetSliderValue(self, name): the engine cue's variable of that name (a warning when the engine
// cannot give it), or without a cue the value kept in the variable map; 0 when there is none.
float AudioCueInstance_c__GetSliderValue(AudioCueInstance_c* self, const char* name) {
  float value = 0.0f;
  if (self->cue) {
    if (const std::optional<uint16_t> index = CueVariableIndex(name)) {
      if (CueAlive(self->cue)) {
        value = Engine()->GetVariable(self->cue, *index);
      } else {
        AudioSystem_c__PrintWarning(AudioSystemGlobal(), kGetVariableMessage, name, ResultText(cue::Result::kNotFound));
      }
    }
  } else {
    msstd::msString_s key;
    msstd::std__basic_string_char__basic_string(&key, name);
    AudioCueVariableMap_s::Node* node = msstd::tree::Find(&self->variables, key);
    msstd::std__basic_string_char___Tidy(&key, true, 0);
    if (node != self->variables.head.get()) {
      value = node->value;
    }
  }
  return value;
}
DETIP_NATIVE(sub_82A60970, AudioCueInstance_c__GetSliderValue);

// AudioCueInstance_c::ConnectToSubmixVoice(self): a cue with a volume voice gets the voice's volume set and the voice
// updated, then the cue connected to it (ConnectCue with the voice as the id list, the cue info's channels and the
// cue's volume).
void AudioCueInstance_c__ConnectToSubmixVoice(AudioCueInstance_c* self) {
  if (self->volumeVoice == kCueInstanceNoVoice) {
    return;
  }
  if (AudioDebugShowSubmixInfo()) {
    AudioSystem_c__PrintInfo(AudioSystemGlobal(), kConnectMessage, AddressText(self), CueText(self->cue), self->handle, self->volumeVoice);
  }
  AudioSubmixVoiceManager_c__SetSubmixVoiceVolume(self->submixVoices, self->volumeVoice, self->volumeScale * self->volume);
  AudioSubmixVoiceManager_c__ForceUpdateSubmixVoice(self->submixVoices, self->volumeVoice);
  AudioDSPEffectIdVector_s voices{};
  msstd::vector::PushBack(&voices, static_cast<uint32_t>(self->volumeVoice), kMaxVectorWords);
  AudioSubmixVoiceManager_c__ConnectCue(self->submixVoices, self->cue, &voices, kNoListener, 0, AudioCueInfo_c__Channels(self->info), self->volume);
  std__vector_int___Tidy(&voices);
}
DETIP_NATIVE(sub_82A612D0, AudioCueInstance_c__ConnectToSubmixVoice);

// AudioCueInstance_c::GetDuration(self): the cue's longest variation in seconds, 0 without a cue (a warning when the
// engine no longer has it). The engine gives the longest variation's length (XACT gave each variation's to walk).
float AudioCueInstance_c__GetDuration(AudioCueInstance_c* self) {
  float longest = 0.0f;
  if (!self->cue) {
    return longest;
  }
  if (!CueAlive(self->cue)) {
    AudioSystem_c__PrintWarning(AudioSystemGlobal(), kDurationMessage, InfoName(self->info), self->handle, ResultText(cue::Result::kNotFound));
    return longest;
  }
  const cue::CueProperties properties = Engine()->Properties(self->cue);
  const float seconds = static_cast<float>(static_cast<int32_t>(properties.durationMs)) * kMilliseconds;
  longest = std::max(seconds, longest);
  return longest;
}
DETIP_NATIVE(sub_82A60250, AudioCueInstance_c__GetDuration);

// AudioCueInstance_c::Get3DString(result, self): the cue's 3D debug line ("name (handle): distance [ volume /
// decibels ] range stopped") made as a std::string at result. Returns result.
msstd::msString_s* AudioCueInstance_c__Get3DString(msstd::msString_s* result, AudioCueInstance_c* self) {
  char text[kTextBytes] = {};
  const char* stopped = StoppedForNow(self) ? kRangeStoppedText : kEmptyText;
  const float volume = self->volumeScale;
  float decibels = kSilenceDecibels;
  if (volume > 0.0f) {
    AudioSystem_c__Instance();
    if (!(volume == 0.0f)) {
      decibels = static_cast<float>(std::log10(static_cast<double>(volume)) * kDecibelScale);
    }
  }
  std::snprintf(text, kTextBytes, k3DStringFormat, InfoName(self->info), self->handle, static_cast<double>(self->distance), static_cast<double>(self->volumeScale), static_cast<double>(decibels), stopped);
  msstd::std__basic_string_char__basic_string(result, text);
  return result;
}
DETIP_NATIVE(sub_82A60A98, AudioCueInstance_c__Get3DString);

// AudioCueInstance_c::DoDistanceCalculations(self): the cue's distance volume from its distance curve: the distance
// over the cue's maximum distance (scaled by the workspace's), clamped to 0 to 1, interpolated between the curve's
// points (1 before the first); 0 past the maximum or once the cue is stopped.
void AudioCueInstance_c__DoDistanceCalculations(AudioCueInstance_c* self) {
  const AudioCueInfo_c* info = self->info;
  const float distance = self->distance;
  const float maximum = AudioCueInfo_c__MaxDistance(info) * self->workspace->distanceScalar;
  float volume = 0.0f;
  if (!(distance > maximum) && self->state != kCueInstanceStopped) {
    float along = distance / maximum;
    if (along < 0.0f) {
      along = 0.0f;
    } else if (along > 1.0f) {
      along = 1.0f;
    }
    const cue::X3DDistanceCurvePoint* points = AudioCueInfo_c__DistanceCurvePoints(info);
    const uint32_t count = AudioCueInfo_c__DistanceCurvePointCount(info);
    float fromX = 0.0f;
    float fromY = 1.0f;
    float toX = 0.0f;
    float toY = 0.0f;
    if (count != 0) {
      fromY = points[0].setting;
    }
    for (uint32_t i = 0; i < count; ++i) {
      if (along < points[i].distance) {
        toX = points[i].distance;
        toY = points[i].setting;
        break;
      }
      fromY = points[i].setting;
      fromX = points[i].distance;
    }
    if (toX > fromX) {
      const float share = std::fabs((along - fromX) / (toX - fromX));
      volume = fromY + share * (toY - fromY);
    }
  }
  self->volumeScale = volume;
}
DETIP_NATIVE(sub_82A60730, AudioCueInstance_c__DoDistanceCalculations);

// AudioCueInstance_c::UpdateSecondaryDSPEffect(self): the game's secondary DSP effect requests (from the system's
// callback) applied to the cue's volume voice, each request's value a constant, a global variable or one of the cue's
// variables; each request is freed (the game's operator delete) and erased as it is used.
void AudioCueInstance_c__UpdateSecondaryDSPEffect(AudioCueInstance_c* self) {
  AudioSecondaryEffectVector_s requests{};
  if (AudioSecondaryEffectsFunc fill = AudioSystem_c__SecondaryEffectsCallback(AudioSystemGlobal())) {
    fill(&requests);
    if (requests.first && msstd::vector::Size(&requests) != 0) {
      msstd::msVectorIterator_s<AudioSecondaryEffectVector_s> it{&requests, requests.first};
      while (it.element != requests.last.get()) {
        AudioSecondaryEffectRequest_s* request = *it.element;
        if (request == nullptr) {
          AudioSystem_c__AudioSystemError(AudioSystemGlobal(), kWarningLevel, kNullEffectMessage);
        } else {
          const uint32_t provider = request->provider;
          float value = 0.0f;
          if (provider == kSecondaryEffectConstant) {
            value = request->value;
          } else if (provider == kSecondaryEffectGlobalVariable) {
            value = AudioSystem_c__GlobalVariableGetValue(AudioSystemGlobal(), msstd::StringData(&request->name));
          } else if (provider == kSecondaryEffectCueVariable) {
            value = AudioCueInstance_c__GetSliderValue(self, msstd::StringData(&request->name));
          } else {
            AudioSystem_c__AudioSystemError(AudioSystemGlobal(), kWarningLevel, kBadProviderMessage, provider, provider);
          }
          AudioSubmixVoiceManager_c__UpdateSubmixVoiceEffect(self->submixVoices, self->volumeVoice, request->effect, request->param, value);
          msstd::std__basic_string_char___Tidy(&request->name, true, 0);
          native::Free(request);
        }
        msstd::msVectorIterator_s<AudioSecondaryEffectVector_s> next;
        std__vector_AudioSoundSourceManager_c_ListenerInfoPtr__erase(&next, &requests, it);
        it = next;
      }
    }
  }
  msstd::vector::Tidy(&requests);
}
DETIP_NATIVE(sub_82A60B90, AudioCueInstance_c__UpdateSecondaryDSPEffect);

// AudioCueInstance_c::ShowStatus(self): the cue's debug line in its state's colour handed to the system's text
// callback: name, cue token, state, paused and range stopped, handle, workspace, volumes, distance and its share of the
// workspace's distance scale.
void AudioCueInstance_c__ShowStatus(AudioCueInstance_c* self) {
  char text[kTextBytes] = {};
  AudioSystemTextLine_s line{};
  const uint32_t state = static_cast<uint32_t>(self->state);
  const StatusLook look = state <= 7 ? kStatusLooks[state] : kUnknownStatus;
  SetColour(line.colour, look.red, look.green, look.blue, 255);
  const char* stopped = StoppedForNow(self) ? kRangeStoppedSuffix : kEmptyText;
  const char* paused = AudioCueInstance_c__IsPaused(self) ? kPausedSuffix : kEmptyText;
  const AudioCueInfo_c* info = self->info;
  const AudioWorkspace_c* workspace = self->workspace;
  const float distance = self->distance;
  const float share = distance / workspace->distanceScalar;
  std::snprintf(text, kTextBytes, kStatusFormat, InfoName(info), self->cueId, look.text, paused, stopped, self->handle, workspace->id, static_cast<double>(self->volume), static_cast<double>(self->volumeScale), static_cast<double>(distance), static_cast<double>(share));
  line.text = text;
  if (AudioSystemTextFunc show = AudioSystemGlobal()->showText) {
    show(&line);
  }
}
DETIP_NATIVE(sub_82A60518, AudioCueInstance_c__ShowStatus);

// AudioCueInstance_c::Draw3DRange(self, position): the cue's range drawn as spheres at the position (the system's
// debug shape callback): its maximum distance (with its minimum too when the system uses the distance slider), its loud
// sound's sphere of influence, and for an emitter class one sphere per channel placed around the position at the
// speaker angles.
void AudioCueInstance_c__Draw3DRange(AudioCueInstance_c* self, const ml::mlVec* position) {
  audioPathDebugDraw_s draw{};
  math::mathVecCopy(position, &draw.point);
  draw.kind = 0;
  AudioSystem_c* system = AudioSystemGlobal();
  const bool ranges = system->useDistanceSlider != 0;
  draw.colour[2] = 0;
  draw.colour[0] = 0;
  float radius = 0.0f;
  if (ranges) {
    draw.colour[1] = 128;
    draw.colour[3] = 64;
    const float minimum = AudioCueInfo_c__MinDistance(self->info) * self->workspace->distanceScalar;
    draw.radius = minimum * system->distanceScalar;
    AudioSystem_c__DrawDebugShape(system, &draw);
    SetColour(draw.colour, 0, 255, 0, 64);
    const float maximum = AudioCueInfo_c__MaxDistance(self->info) * self->workspace->distanceScalar;
    radius = maximum * system->distanceScalar;
  } else {
    draw.colour[3] = 64;
    draw.colour[1] = 255;
    radius = self->workspace->distanceScalar * system->distanceScalar;
  }
  draw.radius = radius;
  AudioSystem_c__DrawDebugShape(system, &draw);

  const int32_t loudness = AudioCueInfo_c__Loudness(self->info);
  if (loudness > 0) {
    const float sphere = Sphere(system, loudness);
    const float scale = self->workspace->distanceScalar * system->distanceScalar;
    SetColour(draw.colour, 255, 255, 255, 255);
    draw.radius = scale * sphere;
    AudioSystem_c__DrawDebugShape(system, &draw);
  }

  const AudioCueInfo_c* info = self->info;
  if (AudioCueInfo_c__EmitterClass(info) <= 0) {
    return;
  }
  draw.colour[3] = 255;
  draw.radius = self->workspace->distanceScalar * system->distanceScalar;
  draw.colour[0] = 255;
  draw.colour[1] = 255;
  draw.colour[2] = 255;
  const float* angles = SpeakerAngles(AudioCueInfo_c__Channels(info));
  if (angles == nullptr) {
    return;
  }
  // The emitter class's radius from the system's loudness callback (0 without one).
  const auto emitterRadius = [&] { return Sphere(AudioSystem_c__Instance(), AudioCueInfo_c__EmitterClass(self->info)); };
  for (int32_t channel = 0; channel < AudioCueInfo_c__Channels(self->info); ++channel, ++angles) {
    math::mathVecCopy(position, &draw.point);
    float reach = emitterRadius();
    const float sine = math::mathSin(static_cast<double>(*angles));
    draw.point.x = static_cast<float>(std::fma(static_cast<double>(sine), static_cast<double>(reach), static_cast<double>(draw.point.x)));
    reach = emitterRadius();
    const float cosine = math::mathCos(static_cast<double>(*angles));
    draw.point.z = static_cast<float>(std::fma(static_cast<double>(cosine), static_cast<double>(reach), static_cast<double>(draw.point.z)));
    AudioSystem_c__DrawDebugShape(AudioSystemGlobal(), &draw);
  }
}
DETIP_NATIVE(sub_82A5FE50, AudioCueInstance_c__Draw3DRange);

// AudioSubmixVoiceManager_c::CreateSubmixVoice<AudioSubmixVoiceVolume_c>(self, ids, listener, reverbType, channels,
// flags, effectChain, levels, percents, effect).
int32_t AudioSubmixVoiceManager_c__CreateSubmixVoice_AudioSubmixVoiceVolume_c(AudioSubmixVoiceManager_c* self, const AudioDSPEffectIdVector_s* ids, int32_t listener, uint32_t reverbType, int32_t channels, uint32_t flags, int32_t effectChain, const int32_t* levels, const int32_t* percents, const AudioSpecialEffectDesc_s* effect) {
  return CreateVoice<AudioSubmixVoiceVolume_c, AudioSubmixVoiceVolume_c__AudioSubmixVoiceVolume_c>(self, ids, listener, reverbType, channels, flags, effectChain, levels, percents, effect);
}
DETIP_NATIVE(sub_82A60DA0, AudioSubmixVoiceManager_c__CreateSubmixVoice_AudioSubmixVoiceVolume_c);

// AudioSubmixVoiceManager_c::CreateSubmixVoice<AudioSubmixVoiceMulti_c>(self, ids, listener, reverbType, channels,
// flags, effectChain, levels, percents, effect).
int32_t AudioSubmixVoiceManager_c__CreateSubmixVoice_AudioSubmixVoiceMulti_c(AudioSubmixVoiceManager_c* self, const AudioDSPEffectIdVector_s* ids, int32_t listener, uint32_t reverbType, int32_t channels, uint32_t flags, int32_t effectChain, const int32_t* levels, const int32_t* percents, const AudioSpecialEffectDesc_s* effect) {
  return CreateVoice<AudioSubmixVoiceMulti_c, AudioSubmixVoiceMulti_c__AudioSubmixVoiceMulti_c>(self, ids, listener, reverbType, channels, flags, effectChain, levels, percents, effect);
}
DETIP_NATIVE(sub_82A613B0, AudioSubmixVoiceManager_c__CreateSubmixVoice_AudioSubmixVoiceMulti_c);

// AudioCueInstance_c::InitConnectionModel(self, model, voice, connectionInfo, reverbOwner, reverbType): the cue's volume
// voice made anew over `voice` (the old one released): model 0 one heard by no listener, 1 and 2 one heard by
// reverbOwner with reverbType, anything else an error (and no voice to send to). Its effect chain is connectionInfo
// unless the cue goes without one; it is referenced, its reverb volume set (full when the cue keeps its reverb) and the
// cue connected.
void AudioCueInstance_c__InitConnectionModel(AudioCueInstance_c* self, uint32_t model, int32_t voice, uint32_t connectionInfo, int32_t reverbOwner, uint32_t reverbType) {
  AudioDSPEffectIdVector_s ids{};
  int32_t listener = kNoListener;
  uint32_t type = 0;
  if (model < kModelListened) {
    msstd::vector::PushBack(&ids, static_cast<uint32_t>(voice), kMaxVectorWords);
  } else if (model < kModelCount) {
    listener = reverbOwner;
    type = reverbType;
    msstd::vector::PushBack(&ids, static_cast<uint32_t>(voice), kMaxVectorWords);
  } else {
    AudioSystem_c__AudioSystemError(AudioSystemGlobal(), kErrorLevel, kBadModelMessage);
  }
  if (self->volumeVoice != kCueInstanceNoVoice) {
    AudioSubmixVoiceManager_c__ReleaseSubmixVoice(self->submixVoices, self->volumeVoice);
    self->volumeVoice = kCueInstanceNoVoice;
  }
  const int32_t effectChain = self->noEffectChain != 0 ? kCueInstanceNoVoice : static_cast<int32_t>(connectionInfo);
  AudioSubmixVoiceManager_c* manager = self->submixVoices;
  self->effectChain = effectChain;
  const int32_t created = AudioSubmixVoiceManager_c__CreateSubmixVoice_AudioSubmixVoiceVolume_c(manager, &ids, listener, type, AudioCueInfo_c__Channels(self->info), 0, effectChain, manager->levels, manager->percents, &manager->effect);
  self->volumeVoice = created;
  if (AudioDebugShowSubmixInfo()) {
    AudioSystem_c__PrintInfo(AudioSystemGlobal(), kVolumeVoiceMessage, AddressText(self), created, InfoName(self->info), self->handle);
  }
  AudioSubmixVoiceManager_c__AddSubmixVoiceRef(self->submixVoices, self->volumeVoice);
  const bool keeps = self->keepsReverb != 0;
  if (self->volumeVoice != kCueInstanceNoVoice) {
    AudioSubmixVoiceManager_c__SetSubmixVoiceReverbVolume(self->submixVoices, self->volumeVoice, keeps ? 1.0f : 0.0f);
  }
  if (self->cue) {
    AudioCueInstance_c__ConnectToSubmixVoice(self);
  }
  std__vector_int___Tidy(&ids);
}
DETIP_NATIVE(sub_82A615A0, AudioCueInstance_c__InitConnectionModel);

// AudioCueInstance_c::CreateMainSubmixVoice(self, listener, effectChain, connectionInfo): the cue's main voice, made
// when it has no valid one: a multi voice to the mastering voice with the cue info's levels, percentages and special
// effect (a line pass entering at the cue's start offset when the effect's kind is 1), heard by `listener`; the volume
// voice's reverb owner and type come from the listener when the system uses reverb and the cue has at most two
// channels. The volume voice is then made over it (InitConnectionModel 1).
void AudioCueInstance_c__CreateMainSubmixVoice(AudioCueInstance_c* self, int32_t listener, uint32_t effectChain, uint32_t connectionInfo) {
  AudioSubmixVoiceManager_c* voices = self->workspace->submixVoices;
  if (!AudioSubmixVoiceManager_c__IsSubmixVoiceValid(voices, self->mainVoice)) {
    self->mainVoice = kCueInstanceNoVoice;
  }
  if (self->mainVoice != kCueInstanceNoVoice) {
    return;
  }
  int32_t owner = kCueInstanceNoVoice;
  uint32_t reverbType = 0;
  if (listener != kNoListener && AudioSystemGlobal()->useReverb != 0 && AudioCueInfo_c__Channels(self->info) <= 2) {
    owner = AudioListenerManager_c__GetListenerReverbOwnerID(self->listeners, static_cast<uint32_t>(listener));
    reverbType = AudioListenerManager_c__GetListenerReverbType(self->listeners, static_cast<uint32_t>(owner));
  }
  AudioDSPEffectIdVector_s ids{};
  msstd::vector::PushBack(&ids, static_cast<uint32_t>(kMasterVoiceId), kMaxVectorWords);
  const AudioCueInfo_c* info = self->info;
  AudioSpecialEffectDesc_s effect = *AudioCueInfo_c__SpecialEffect(info);
  if (effect.kind == kEffectLinePassFromOffset) {
    effect.angle = ml::fpu::ConvertToInt32TowardZero(static_cast<double>(self->startOffset));
  }
  const int32_t created = AudioSubmixVoiceManager_c__CreateSubmixVoice_AudioSubmixVoiceMulti_c(self->submixVoices, &ids, kNoListener, 0, AudioCueInfo_c__Channels(info), 1, static_cast<int32_t>(effectChain), AudioCueInfo_c__Levels(info), AudioCueInfo_c__Percents(info), &effect);
  self->mainVoice = created;
  if (AudioDebugShowSourceInfo()) {
    AudioSystem_c__PrintInfo(AudioSystemGlobal(), kMainVoiceMessage, AddressText(self), created, msstd::StringData(AudioCueInfo_c__MarkerName(self->info)));
  }
  AudioSubmixVoiceManager_c__SetSubmixVoiceListener(self->submixVoices, self->mainVoice, listener);
  AudioCueInstance_c__InitConnectionModel(self, kModelListened, self->mainVoice, connectionInfo, owner, reverbType);
  std__vector_int___Tidy(&ids);
}
DETIP_NATIVE(sub_82A61738, AudioCueInstance_c__CreateMainSubmixVoice);

// ---------------------------------------------------------------------------------------------------------------------
// Native only: the size and the field accessors the sound sources use (source_pending.h)

uint32_t AudioCueInstance_c__SizeOf() {
  return static_cast<uint32_t>(sizeof(AudioCueInstance_c));
}

uint32_t AudioCueInstance_c__Handle(const AudioCueInstance_c* self) {
  return self->handle;
}

int32_t AudioCueInstance_c__State(const AudioCueInstance_c* self) {
  return self->state;
}

uint32_t AudioCueInstance_c__StartTick(const AudioCueInstance_c* self) {
  return self->startTick;
}

uint32_t AudioCueInstance_c__StartFrame(const AudioCueInstance_c* self) {
  return self->startFrame;
}

float AudioCueInstance_c__Volume(const AudioCueInstance_c* self) {
  return self->volume;
}

void AudioCueInstance_c__SetVolume(AudioCueInstance_c* self, float volume) {
  self->volume = volume;
}

float AudioCueInstance_c__VolumeScale(const AudioCueInstance_c* self) {
  return self->volumeScale;
}

AudioCueInfo_c* AudioCueInstance_c__Info(const AudioCueInstance_c* self) {
  return self->info;
}

uint32_t AudioCueInstance_c__CueId(const AudioCueInstance_c* self) {
  return self->cueId;
}

void AudioCueInstance_c__SetDistance(AudioCueInstance_c* self, float distance) {
  self->distance = distance;
}

void AudioCueInstance_c__SetPreparedCallback(AudioCueInstance_c* self, AudioCueCallback callback, void* context) {
  self->preparedCallback = callback;
  self->preparedContext = context;
}

void AudioCueInstance_c__SetStoppedCallback(AudioCueInstance_c* self, AudioCueCallback callback, void* context) {
  self->stoppedCallback = callback;
  self->stoppedContext = context;
}

void AudioCueInstance_c__SetMarkerCallback(AudioCueInstance_c* self, AudioCueMarkerCallback callback, void* context) {
  self->markerCallback = callback;
  self->markerContext = context;
}

int32_t AudioCueInstance_c__Tag(const AudioCueInstance_c* self) {
  return self->tag;
}

void AudioCueInstance_c__SetTag(AudioCueInstance_c* self, int32_t tag) {
  self->tag = tag;
}

}  // namespace detip::native::fwaudio
