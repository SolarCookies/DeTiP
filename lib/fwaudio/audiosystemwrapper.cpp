// audiosystemwrapper, native (stage 1 lib/fwaudio/audiosystemwrapper.cpp): fwaudio's C interface, what the game
// calls: each function finds the manager that owns the job and makes one call on it. A cue call first asks the audio
// system for the cue's workspace and the sound source playing it, then calls the workspace's sound source manager; when
// either is missing (-1) it does nothing. The managers' virtual calls are direct calls natively (one implementation
// each).

#include <cmath>
#include <cstdlib>
#include <unordered_map>

#include "core/native.h"
#include "lib/fwaudio/audiocategory.h"
#include "lib/fwaudio/audiosystem_types.h"
#include "lib/fwaudio/audiosystemwrapper.h"
#include "lib/fwaudio/fwaudio_overdrive_limits.h"
#include "lib/fwaudio/fwaudio_pending.h"
#include "platform/platform_audio.h"
#include "platform/platform_log.h"
#include "platform/platform_time.h"

namespace detip::native::audio {

using namespace fwaudio;

namespace {

constexpr double kNanosecondsPerMillisecond = 1'000'000.0;  // the game clock's ticks in a millisecond of the cue engine

constexpr int32_t kNone = -1;
constexpr float kSilenceDecibels = -96.0f;  // 0x82161934: the decibels of a volume of 0
constexpr double kDecibelScale = 20.0;      // 0x82062678

// The workspace a cue plays in and the sound source playing it.
struct CueOwner {
  int32_t workspace;
  int32_t source;
  bool Found() const { return workspace != kNone && source != kNone; }
  AudioSoundSourceManager_c* Manager() const { return AudioSoundSourceManager_c__GetManager(static_cast<uint32_t>(workspace)); }
};

CueOwner FindCueOwner(uint32_t cue) {
  AudioSystem_c* system = AudioSystem_c__Instance();
  CueOwner owner;
  owner.workspace = AudioSystem_c__GetWorkspaceOwningCue(system, cue);
  owner.source = audioCueGetOwningSoundSource(cue);
  return owner;
}

// DETIP_CUE_TRACE=1: every change of a cue's status as the game reads it (audioCueGetPlayingStatus) is logged with the
// game clock, to find what moves a cue's end between runs. The game's thread.
void TraceCueStatus(uint32_t cue, int32_t status) {
  static const bool on = std::getenv("DETIP_CUE_TRACE") != nullptr;
  if (!on) return;
  static std::unordered_map<uint32_t, int32_t> seen;
  const auto [found, added] = seen.try_emplace(cue, status);
  if (!added && found->second == status) return;
  const int32_t before = added ? -1 : found->second;
  found->second = status;
  platform::LogInfo("cue trace: cue {:#x} status {} -> {} at game {} ms", cue, before, status, static_cast<double>(platform::GameNow()) / kNanosecondsPerMillisecond);
}

// This file's copy of the overdrive limits (0x82C07124).
fwOverdriveLimits_s& OverdriveLimits() {
  static fwOverdriveLimits_s limits{};
  return limits;
}

}  // namespace

// audioInit(data): the audio system started with the game's init data.
void audioInit(audioInitData_s* data) {
  AudioSystem_c__Init(AudioSystem_c__Instance(), data);
}
DETIP_NATIVE(sub_82A49700, audioInit);

// audioLoad(project, path, aid): the audio system loads a project (its sound banks and wave banks), its id the aid's
// low word as the 64 bit register reaches the 32 bit parameter.
void audioLoad(const audioDatabaseProject_s* project, const char* path, uint64_t aid) {
  AudioSystem_c__Load(AudioSystem_c__Instance(), project, path, static_cast<uint32_t>(aid));
}
DETIP_NATIVE(sub_82A49740, audioLoad);

// audioTick(seconds): the audio system's tick.
void audioTick(float seconds) {
  AudioSystem_c__Tick(AudioSystem_c__Instance(), seconds);
}
DETIP_NATIVE(sub_82A49780, audioTick);

// audioWorkspaceCreate(workspace): a workspace (a set of sounds sharing listeners) created.
void audioWorkspaceCreate(uint32_t workspace) {
  AudioWorkspaceManager_c__Create(AudioWorkspaceManager_c__Instance(), workspace);
}
DETIP_NATIVE(sub_82A497C0, audioWorkspaceCreate);

// audioWorkspaceSetDistanceScalar(workspace, scalar): the scale of the workspace's distances.
void audioWorkspaceSetDistanceScalar(uint32_t workspace, float scalar) {
  AudioWorkspaceManager_c__SetDistanceScalar(AudioWorkspaceManager_c__Instance(), workspace, scalar);
}
DETIP_NATIVE(sub_82A49800, audioWorkspaceSetDistanceScalar);

// audioListenerCreate(listener, workspace): a listener of that id created in the workspace, its own reverb owner (-1),
// with reverb type 0 and a wet dry mix of 0.
void audioListenerCreate(uint32_t listener, uint32_t workspace) {
  AudioListenerManager_c__CreateListener(AudioListenerManager_c__GetManager(workspace), listener, kNone, 0, 0.0f);
}
DETIP_NATIVE(sub_82A49850, audioListenerCreate);

// audioListenerDestroy(listener, workspace): the listener destroyed.
void audioListenerDestroy(uint32_t listener, uint32_t workspace) {
  AudioListenerManager_c__DestroyListener(AudioListenerManager_c__GetManager(workspace), listener);
}
DETIP_NATIVE(sub_82A498A8, audioListenerDestroy);

// audioPrepare2d(token, workspace): a cue prepared to play without a position: no object, no path (-1), no slider. The
// second argument lands in audioCuePrepare's workspace (the game always passes 0, the global workspace). The cue.
uint32_t audioPrepare2d(uint32_t token, uint32_t flags) {
  return audioCuePrepare(token, nullptr, nullptr, nullptr, kNone, nullptr, 0, flags, 0.0f);
}
DETIP_NATIVE(sub_82A498F0, audioPrepare2d);

// audioPrepare3d(token, position, workspace): a cue prepared to play at a position. The cue.
uint32_t audioPrepare3d(uint32_t token, const ml::mlVec* position, uint32_t flags) {
  return audioCuePrepare(token, position, nullptr, nullptr, kNone, nullptr, 0, flags, 0.0f);
}
DETIP_NATIVE(sub_82A49918, audioPrepare3d);

// audioPlay2d(token, workspace): a cue played without a position. The cue.
uint32_t audioPlay2d(uint32_t token, uint32_t flags) {
  return audioCuePlay(token, nullptr, nullptr, nullptr, kNone, nullptr, 0, flags, 0.0f);
}
DETIP_NATIVE(sub_82A49938, audioPlay2d);

// audioCueGetOwningSoundSource(cue): the sound source playing the cue in its workspace, -1 for none.
int32_t audioCueGetOwningSoundSource(uint32_t cue) {
  const int32_t workspace = AudioSystem_c__GetWorkspaceOwningCue(AudioSystem_c__Instance(), cue);
  if (workspace == kNone) {
    return kNone;
  }
  return AudioSoundSourceManager_c__FindSoundSourceForSound(AudioSoundSourceManager_c__GetManager(static_cast<uint32_t>(workspace)), cue);
}
DETIP_NATIVE(sub_82A49960, audioCueGetOwningSoundSource);

// audioCueSetStoppedCallback(cue, callback, context): the function called once the cue stops.
void audioCueSetStoppedCallback(uint32_t cue, audioCueCallback callback, void* context) {
  const CueOwner owner = FindCueOwner(cue);
  if (owner.Found()) {
    AudioSoundSourceManager_c__SetSoundStoppedCallback(owner.Manager(), owner.source, cue, callback, context);
  }
}
DETIP_NATIVE(sub_82A499C0, audioCueSetStoppedCallback);

// audioCueSetPreparedCallback(cue, callback, context): the function called once the cue is prepared.
void audioCueSetPreparedCallback(uint32_t cue, audioCueCallback callback, void* context) {
  const CueOwner owner = FindCueOwner(cue);
  if (owner.Found()) {
    AudioSoundSourceManager_c__SetSoundPreparedCallback(owner.Manager(), owner.source, cue, callback, context);
  }
}
DETIP_NATIVE(sub_82A49A40, audioCueSetPreparedCallback);

// audioCuePause(cue, pause): the cue paused or resumed.
void audioCuePause(uint32_t cue, uint32_t pause) {
  const CueOwner owner = FindCueOwner(cue);
  if (owner.Found()) {
    AudioSoundSourceManager_c__PauseSound(owner.Manager(), owner.source, cue, pause);
  }
}
DETIP_NATIVE(sub_82A49AC0, audioCuePause);

// audioCueIsPaused(cue): whether the cue is paused, 0 for an unknown cue.
uint32_t audioCueIsPaused(uint32_t cue) {
  const CueOwner owner = FindCueOwner(cue);
  if (!owner.Found()) {
    return 0;
  }
  return AudioSoundSourceManager_c__IsSoundPaused(owner.Manager(), owner.source, cue);
}
DETIP_NATIVE(sub_82A49B38, audioCueIsPaused);

// audioCueStop(cue, flags): the cue stopped (flags pick an immediate stop or the cue's release).
void audioCueStop(uint32_t cue, uint32_t flags) {
  const CueOwner owner = FindCueOwner(cue);
  if (owner.Found()) {
    AudioSoundSourceManager_c__StopSound(owner.Manager(), owner.source, cue, flags);
  }
}
DETIP_NATIVE(sub_82A49BA8, audioCueStop);

// audioCueSetVolume(cue, volume): the cue's volume.
void audioCueSetVolume(uint32_t cue, float volume) {
  const CueOwner owner = FindCueOwner(cue);
  if (owner.Found()) {
    AudioSoundSourceManager_c__SetSoundVolume(owner.Manager(), owner.source, cue, volume);
  }
}
DETIP_NATIVE(sub_82A49C20, audioCueSetVolume);

// audioCueSetSliderValue(cue, slider, value): one of the cue's XACT variables (sliders) set.
void audioCueSetSliderValue(uint32_t cue, const char* slider, float value) {
  const CueOwner owner = FindCueOwner(cue);
  if (owner.Found()) {
    AudioSoundSourceManager_c__SetSliderValue(owner.Manager(), owner.source, cue, slider, value);
  }
}
DETIP_NATIVE(sub_82A49CA0, audioCueSetSliderValue);

// audioCueGetDuration(cue): the cue's length in seconds, 0 for an unknown cue.
float audioCueGetDuration(uint32_t cue) {
  const CueOwner owner = FindCueOwner(cue);
  if (!owner.Found()) {
    return 0.0f;
  }
  return AudioSoundSourceManager_c__GetDuration(owner.Manager(), owner.source, cue);
}
DETIP_NATIVE(sub_82A49D28, audioCueGetDuration);

// audioCueGetToken(cue): the token (the hashed name) of the cue's sound, -1 for an unknown cue.
uint32_t audioCueGetToken(uint32_t cue) {
  return AudioSystem_c__GetCueToken(AudioSystem_c__Instance(), cue);
}
DETIP_NATIVE(sub_82A49DA8, audioCueGetToken);

// audioCueGetPlayingStatus(cue): what the cue is doing (preparing, playing, stopped), 0 for an unknown cue.
int32_t audioCueGetPlayingStatus(uint32_t cue) {
  const CueOwner owner = FindCueOwner(cue);
  const int32_t status = owner.Found() ? AudioSoundSourceManager_c__GetCuePlayingStatus(owner.Manager(), owner.source, cue) : 0;
  TraceCueStatus(cue, status);
  return status;
}
DETIP_NATIVE(sub_82A49DE8, audioCueGetPlayingStatus);

// audioCueSetPosition(cue, position): the position of the cue's sound source (the source moves, not the cue).
void audioCueSetPosition(uint32_t cue, const ml::mlVec* position) {
  const CueOwner owner = FindCueOwner(cue);
  if (owner.Found()) {
    AudioSoundSourceManager_c__SetSoundSourcePosition(owner.Manager(), owner.source, position);
  }
}
DETIP_NATIVE(sub_82A49E58, audioCueSetPosition);

// audioCueSetDirection(cue, direction): the direction of the cue's sound source.
void audioCueSetDirection(uint32_t cue, const ml::mlVec* direction) {
  const CueOwner owner = FindCueOwner(cue);
  if (owner.Found()) {
    AudioSoundSourceManager_c__SetSoundSourceDirection(owner.Manager(), owner.source, direction);
  }
}
DETIP_NATIVE(sub_82A49ED0, audioCueSetDirection);

// audioCueSetCone(cue, eight floats): the sound cone of the cue's sound source, its floats passed through.
void audioCueSetCone(uint32_t cue, float inner, float outer, float innerVolume, float outerVolume, float innerLpf, float outerLpf, float innerReverb, float outerReverb) {
  const CueOwner owner = FindCueOwner(cue);
  if (owner.Found()) {
    AudioSoundSourceManager_c__SetSoundSourceCone(owner.Manager(), owner.source, inner, outer, innerVolume, outerVolume, innerLpf, outerLpf, innerReverb, outerReverb);
  }
}
DETIP_NATIVE(sub_82A49F48, audioCueSetCone);

// audioCueExists(token): 1 when the audio system knows a cue of the token.
uint32_t audioCueExists(uint32_t token) {
  return AudioSystem_c__GetCue(AudioSystem_c__Instance(), token) != nullptr ? 1u : 0u;
}
DETIP_NATIVE(sub_82A4A020, audioCueExists);

// sub_82A4A058(token): bit 0 of the flags of the token's cue info (a cue that loops), 0 for an unknown cue.
uint32_t audioCueInfoFlag(uint32_t token) {
  const AudioCueInfo_c* info = AudioSystem_c__GetCue(AudioSystem_c__Instance(), token);
  if (info == nullptr) {
    return 0;
  }
  return AudioCueInfo_c__Flags(info) & 1u;
}
DETIP_NATIVE(sub_82A4A058, audioCueInfoFlag);

// audioVolumeSetMute(mute): the audio system's mute byte.
void audioVolumeSetMute(uint32_t mute) {
  AudioSystem_c__Instance()->mute = static_cast<uint8_t>(mute);
}
DETIP_NATIVE(sub_82A4A098, audioVolumeSetMute);

// audioCategorySetVolume(category, volume, fade): a sound category's volume.
void audioCategorySetVolume(const char* category, float volume, float fade) {
  AudioCategoryManager_c__SetVolume(AudioCategoryManager_c__Instance(), category, volume, fade);
}
DETIP_NATIVE(sub_82A4A0C8, audioCategorySetVolume);

// audioCategoryDuckVolume(category, volume, fade): a sound category ducked (lowered under another). The duck's id.
uint32_t audioCategoryDuckVolume(const char* category, float volume, float fade) {
  return AudioCategoryManager_c__DuckVolume(AudioCategoryManager_c__Instance(), category, volume, fade);
}
DETIP_NATIVE(sub_82A4A128, audioCategoryDuckVolume);

// audioCategoryUnDuck(duck, fade): the duck of the id (from audioCategoryDuckVolume) lifted, in whichever category has
// it.
void audioCategoryUnDuck(uint32_t duck, float fade) {
  AudioCategoryManager_c__UnDuck(AudioCategoryManager_c__Instance(), duck, fade);
}
DETIP_NATIVE(sub_82A4A188, audioCategoryUnDuck);

// audioWavebankSetRequired(wavebank, required, keep): whether a wave bank (by id, -1 for all) must stay loaded.
void audioWavebankSetRequired(uint32_t wavebank, uint32_t required, uint32_t keep) {
  AudioWavebankManager_c__SetRequired(AudioWavebankManager_c__Instance(), wavebank, required, keep);
}
DETIP_NATIVE(sub_82A4A1D8, audioWavebankSetRequired);

// audioWavebankUnloadAllUnused(): every wave bank no cue needs unloaded.
void audioWavebankUnloadAllUnused() {
  AudioWavebankManager_c__UnloadAllUnused(AudioWavebankManager_c__Instance());
}
DETIP_NATIVE(sub_82A4A218, audioWavebankUnloadAllUnused);

// audioCuePlayPrepared(cue): a prepared cue played. The sound source may replace the cue, so it is passed by address;
// the cue it ends as, 0 when the cue has no owner. The sound sources keep the result as the cue to stop later.
uint32_t audioCuePlayPrepared(uint32_t cue) {
  uint32_t playing = cue;
  const int32_t workspace = AudioSystem_c__GetWorkspaceOwningCue(AudioSystem_c__Instance(), cue);
  const int32_t source = audioCueGetOwningSoundSource(playing);
  if (workspace == kNone || source == kNone) {
    return 0;
  }
  AudioSoundSourceManager_c__PlayPrepared(AudioSoundSourceManager_c__GetManager(static_cast<uint32_t>(workspace)), source, &playing);
  return playing;
}
DETIP_NATIVE(sub_82A4A248, audioCuePlayPrepared);

// audioVolumeGetDecibels(volume): a linear volume in decibels, 20 log10(volume), -96 for silence.
float audioVolumeGetDecibels(float volume) {
  if (volume == 0.0f) {
    return kSilenceDecibels;
  }
  return static_cast<float>(std::log10(static_cast<double>(volume)) * kDecibelScale);
}
DETIP_NATIVE(sub_82A4A2E0, audioVolumeGetDecibels);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN() {
  InitOverdriveLimit(OverdriveLimits(), kInputGainMin);
}
DETIP_NATIVE(sub_82B169D8, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MIN);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX() {
  InitOverdriveLimit(OverdriveLimits(), kInputGainMax);
}
DETIP_NATIVE(sub_82B16A18, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_MAX);

void dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT() {
  InitOverdriveLimit(OverdriveLimits(), kInputGainDefault);
}
DETIP_NATIVE(sub_82B16A58, dynamic_initializer_for_OVERDRIVEFX_INPUTGAIN_DEFAULT);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN() {
  InitOverdriveLimit(OverdriveLimits(), kOutputGainMin);
}
DETIP_NATIVE(sub_82B16A98, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MIN);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX() {
  InitOverdriveLimit(OverdriveLimits(), kOutputGainMax);
}
DETIP_NATIVE(sub_82B16AD8, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_MAX);

void dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT() {
  InitOverdriveLimit(OverdriveLimits(), kOutputGainDefault);
}
DETIP_NATIVE(sub_82B16B18, dynamic_initializer_for_OVERDRIVEFX_OUTPUTGAIN_DEFAULT);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN() {
  InitOverdriveLimit(OverdriveLimits(), kLowerThresholdMin);
}
DETIP_NATIVE(sub_82B16B58, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MIN);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX() {
  InitOverdriveLimit(OverdriveLimits(), kLowerThresholdMax);
}
DETIP_NATIVE(sub_82B16B98, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_MAX);

void dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT() {
  InitOverdriveLimit(OverdriveLimits(), kLowerThresholdDefault);
}
DETIP_NATIVE(sub_82B16BD8, dynamic_initializer_for_OVERDRIVEFX_LOWERTHRESHOLD_DEFAULT);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN() {
  InitOverdriveLimit(OverdriveLimits(), kUpperThresholdMin);
}
DETIP_NATIVE(sub_82B16C18, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MIN);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX() {
  InitOverdriveLimit(OverdriveLimits(), kUpperThresholdMax);
}
DETIP_NATIVE(sub_82B16C58, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_MAX);

void dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT() {
  InitOverdriveLimit(OverdriveLimits(), kUpperThresholdDefault);
}
DETIP_NATIVE(sub_82B16C98, dynamic_initializer_for_OVERDRIVEFX_UPPERTHRESHOLD_DEFAULT);

void audioFollowGameTime(uint32_t seed) {
  platform::audio::SetGameTimed(true);
  AudioSystem_c* system = AudioSystem_c__Instance();
  if (system == nullptr || system->engine == nullptr) {
    return;
  }
  system->engine->FollowGameTime([] { return static_cast<double>(platform::GameNow()) / kNanosecondsPerMillisecond; }, seed);
}

}  // namespace detip::native::audio
