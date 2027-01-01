#pragma once

// Sound output: one output device and a mixer of our own, in place of XAudio (docs/native_audio.md 4.2). The cue engine
// (cue) plays the game's cues on it, and the converted fwaudio will build its submix voices and effects on it.
//
// Sources. A Sound is 16 bit PCM in memory, any channel count up to eight (an installed wav, or samples made in code).
// A Stream is a wav on disk read as it plays (music, ambience beds, speech): a reader thread keeps about a second of it
// ahead of the mixer. Playing either starts a voice: volume, pitch, a start delay, a loop region played a number of
// times (or forever) that BreakLoop ends early, pause, and one more sound queued to follow without a gap.
//
// Routing. A voice sends to buses through channel matrices, its channels to the bus's (XAudio's output matrices). A
// bus is a submix voice: its own channel count, volume, effect chain and sends of its own. The master bus has six
// channels in the 5.1 order (front left, front right, centre, LFE, back left, back right), which SDL turns into the
// device's layout. A voice played without sends goes to the master with a pan: its first two channels to the front
// pair, the far side turned down.
//
// Categories (16) and a master volume are over every voice. 3D is the game's: a voice may carry a position, the
// listener has one, and a spatializer the game installs turns the two into a gain, pan and pitch each Update.
//
// Effects. A bus runs a chain of effects on its samples in place. Effects of a registered type are made by id from an
// init block (XAudio's effect table and effect chains): the built in four (XAudio's source, router, output and reverb)
// and those fwaudio registers when it starts the mixer (its overdrive, filter and peak meter). An effect with
// parameters is reached by its place in the bus's chain, and each can be turned off and on.
//
// Every call is from the game's threads; the mixer runs on SDL's audio thread (or in Render, without a device) and
// holds its lock while it mixes a block, bus effects included. Call Update once a frame.

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <vector>

namespace detip::native::platform::audio {

inline constexpr uint32_t kMaxChannels = 8;
inline constexpr uint32_t kOutputChannels = 6;
inline constexpr uint32_t kCategoryCount = 16;
inline constexpr uint32_t kMaxVoices = 256;
inline constexpr uint32_t kMaxBuses = 128;
inline constexpr uint32_t kMaxSends = 4;
inline constexpr uint32_t kLoopInfinite = 0xFFFFFFFFu;

// The master bus's channels.
enum Speaker : uint32_t { kFrontLeft, kFrontRight, kCentre, kLowFrequency, kBackLeft, kBackRight };

class Sound {
 public:
  // A wav file: 16 bit PCM as it is; any other format SDL reads is converted to 16 bit. Null, logged, when it cannot
  // be read.
  static std::shared_ptr<const Sound> FromWav(const std::filesystem::path& path);
  // Interleaved 16 bit samples, 1 to 8 channels.
  static std::shared_ptr<const Sound> FromPcm16(std::vector<int16_t> samples, uint32_t channels, uint32_t sampleRate);
  // Interleaved float samples, 1 to 8 channels, stored as 16 bit.
  static std::shared_ptr<const Sound> FromSamples(const std::vector<float>& samples, uint32_t channels, uint32_t sampleRate);

  uint32_t Channels() const { return channels_; }
  uint32_t SampleRate() const { return sampleRate_; }
  uint32_t FrameCount() const { return frameCount_; }
  double Seconds() const { return sampleRate_ ? static_cast<double>(frameCount_) / sampleRate_ : 0.0; }
  const int16_t* Samples() const { return samples_.data(); }

 private:
  std::vector<int16_t> samples_;
  uint32_t channels_ = 0;
  uint32_t sampleRate_ = 0;
  uint32_t frameCount_ = 0;
};

using SoundRef = std::shared_ptr<const Sound>;

// A 16 bit PCM wav to play from disk. Opening reads only its header; each voice playing it reads it on its own.
class Stream {
 public:
  // Null, logged, when the file is not a 16 bit PCM wav.
  static std::shared_ptr<const Stream> Open(const std::filesystem::path& path);

  const std::filesystem::path& Path() const { return path_; }
  uint32_t Channels() const { return channels_; }
  uint32_t SampleRate() const { return sampleRate_; }
  uint32_t FrameCount() const { return frameCount_; }
  uint64_t DataOffset() const { return dataOffset_; }

 private:
  std::filesystem::path path_;
  uint32_t channels_ = 0;
  uint32_t sampleRate_ = 0;
  uint32_t frameCount_ = 0;
  uint64_t dataOffset_ = 0;
};

using StreamRef = std::shared_ptr<const Stream>;

// Sound the program makes while it plays (a movie's, decoded as the movie is shown): 16 bit frames it writes into a
// ring that a voice plays from. A voice that catches up with the writer waits in silence for more. Finish says nothing
// more will come; the voice ends once it has played what was written. One thread writes; any thread may ask.
class Feed {
 public:
  // A feed of 1 to 8 channels at the rate, holding up to `seconds` of sound not yet played. Null for a bad format.
  static std::shared_ptr<Feed> Create(uint32_t channels, uint32_t sampleRate, double seconds);

  uint32_t Channels() const { return channels_; }
  uint32_t SampleRate() const { return sampleRate_; }
  // The frames there is room for now.
  uint32_t Room() const;
  // Writes whole frames of interleaved samples, as many as there is room for; the frames written.
  uint32_t Write(std::span<const int16_t> samples);
  void Finish();
  // The frames the voice has played so far.
  uint64_t FramesPlayed() const;

  // The ring itself, which only platform_audio.cpp knows.
  struct Ring;
  const std::shared_ptr<Ring>& ring() const { return ring_; }

 private:
  std::shared_ptr<Ring> ring_;
  uint32_t channels_ = 0;
  uint32_t sampleRate_ = 0;
};

using FeedRef = std::shared_ptr<Feed>;

// A playing voice, or a bus. A default id is none; one whose voice has finished (or bus was destroyed) is ignored by
// every call.
struct VoiceId {
  uint32_t index = 0;
  uint32_t generation = 0;  // 0 is never a live voice's
  explicit operator bool() const { return generation != 0; }
};

struct BusId {
  uint32_t index = 0;
  uint32_t generation = 0;
  explicit operator bool() const { return generation != 0; }
};

// One route out of a voice or a bus: a bus and the gains from each input channel to each of its channels.
struct Send {
  BusId bus;
  uint32_t inputs = 0;
  uint32_t outputs = 0;
  std::array<float, kMaxChannels * kMaxChannels> matrix{};  // row per input channel

  float& At(uint32_t input, uint32_t output) { return matrix[input * kMaxChannels + output]; }
  float At(uint32_t input, uint32_t output) const { return matrix[input * kMaxChannels + output]; }
  // Channel i to channel i, for the channels both have.
  static Send Identity(BusId bus, uint32_t inputs, uint32_t outputs);
};

struct PlayDesc {
  float volume = 1.0f;  // linear gain
  float pan = 0.0f;     // -1 left to 1 right, for a voice without sends; the far side is turned down
  float pitch = 1.0f;   // playback speed as a ratio, 2 an octave up
  bool loop = false;
  uint32_t loopStart = 0;  // in the sound's frames
  uint32_t loopEnd = 0;    // the frame after the loop's last; 0 is the end of the sound
  uint8_t category = 0;
  bool paused = false;
  uint32_t loopCount = kLoopInfinite;  // with loop: how many times the region repeats after its first pass
  uint32_t startDelayFrames = 0;       // mixer frames of silence before the voice starts
  std::vector<Send> sends{};           // empty: the master with the pan
};

struct AudioOptions {
  uint32_t sampleRate = 48000;  // the mixer's rate; SDL converts it to the device's
  // Every that many seconds Update logs what the mixer put out since the last line (frames mixed and streamed, the
  // playing voices, the front channels' peaks); 0 for never. Taking the levels this way leaves none for
  // TakeOutputLevels.
  uint32_t levelLogSeconds = 0;
};

// Opens the default output device. False (logged) when there is none: every call then still works, silently.
bool Init(const AudioOptions& options = {});
// Runs the mixer with no device: nothing plays until Render pulls it. For tests and offline rendering.
bool InitOffline(const AudioOptions& options = {});
bool IsOpen();
uint32_t MixRate();
// Without a device: mixes `frames` frames of the master bus into `out` (kOutputChannels floats a frame).
void Render(float* out, uint32_t frames);

VoiceId Play(SoundRef sound, const PlayDesc& desc = {});
VoiceId Play(StreamRef stream, const PlayDesc& desc = {});
// A feed's voice; its loop settings are ignored. A feed plays on one voice at a time.
VoiceId Play(FeedRef feed, const PlayDesc& desc = {});
void Stop(VoiceId voice);
void StopCategory(uint8_t category);
void StopAll();
bool IsPlaying(VoiceId voice);

void SetVolume(VoiceId voice, float volume);
void SetPan(VoiceId voice, float pan);
void SetPitch(VoiceId voice, float pitch);
void SetPaused(VoiceId voice, bool paused);
// Turns looping on or off. A loop end of 0 is the end of the sound.
void SetLoop(VoiceId voice, bool loop, uint32_t loopStart = 0, uint32_t loopEnd = 0);
// The pass under way is the loop's last: the voice plays on to the end of its sound.
void BreakLoop(VoiceId voice);
// How many times the voice has gone back to its loop's start.
uint32_t LoopsDone(VoiceId voice);
// The frame of the sound the voice is at (for a stream, the frames played); 0 for no voice.
uint32_t PlaybackFrame(VoiceId voice);
void SetSends(VoiceId voice, std::span<const Send> sends);
// Queues a sound to start where the voice's current one ends, with its own loop; false when one is queued already. A
// stream voice takes none.
bool QueueNext(VoiceId voice, SoundRef sound, uint32_t loopStart, uint32_t loopEnd, uint32_t loopCount, bool loop);
// How many sounds the voice has started: 1, and one more for each queued sound it moved on to.
uint32_t SoundsStarted(VoiceId voice);
bool HasQueued(VoiceId voice);

void SetCategoryVolume(uint8_t category, float volume);
float CategoryVolume(uint8_t category);
void SetMasterVolume(float volume);
float MasterVolume();

// A bus effect: XAudio's effect, run on the mixer's thread under its lock on the bus's samples in place (`frames`
// frames of `channels` floats). It must not call back into audio.
class BusEffect {
 public:
  virtual ~BusEffect() = default;
  virtual void Process(float* samples, uint32_t frames, uint32_t channels) = 0;
};

BusId MasterBus();
// A bus of 1 to 8 channels, sending to the master (identity) until told otherwise; none when all are in use.
BusId CreateBus(uint32_t channels);
// The bus is gone: sends to it are dropped.
void DestroyBus(BusId bus);
uint32_t BusChannels(BusId bus);
void SetBusVolume(BusId bus, float volume);
void SetBusSends(BusId bus, std::span<const Send> sends);
void SetBusEffects(BusId bus, std::vector<std::shared_ptr<BusEffect>> effects);
// Whether no voice and no other bus sends into the bus (XAudio's voice state for a submix nothing feeds).
bool BusIdle(BusId bus);

// Holds the mixer's lock, as fwaudio's effects held XAudio's while they changed their parameters.
class MixerLock {
 public:
  MixerLock();
  ~MixerLock();
  MixerLock(const MixerLock&) = delete;
  MixerLock& operator=(const MixerLock&) = delete;
};

// ---------------------------------------------------------------------------------------------------------------------
// Effects by type (XAudio's effect table, effect chains and effect parameters)

// What an XAudio effect's own Process was handed (XAudioFrameBuffer_GetProcessingData): kEffectFrameLength samples of
// each channel, channel after channel (channel c's sample i at samples[c * kEffectFrameLength + i]). XAudio's voices had
// at most kEffectMaxChannels channels. The mixer hands BusEffect::Process its own blocks; an effect written for
// XAudio's frames gathers them (fwaudio's AudioEffectAdapter).
inline constexpr uint32_t kEffectFrameLength = 256;
inline constexpr uint32_t kEffectMaxChannels = 6;

struct EffectFrame {
  uint32_t channels = 0;
  float* samples = nullptr;
};

// The status of the effect calls, as XAudio's HRESULT: 0 done, negative failed.
inline constexpr int32_t kEffectOk = 0;
inline constexpr int32_t kEffectFailed = static_cast<int32_t>(0x80004005u);  // E_FAIL

// An effect parameter (XAUDIOFXPARAM): a number, or a block the effect reads or fills with its size. A number leaves the
// size 0.
struct EffectParam {
  float number = 0.0f;
  void* buffer = nullptr;
  uint32_t bytes = 0;
};

// A bus effect with parameters by index (IXAudioEffect::GetParam and SetParam). SetBusEffectParam and GetBusEffectParam
// call them without holding the mixer's lock: the effect takes MixerLock itself while it reads or changes them, as
// fwaudio's effects took XAudio's lock.
class ParamBusEffect : public BusEffect {
 public:
  virtual int32_t GetParam(uint8_t index, EffectParam* value) = 0;
  virtual int32_t SetParam(uint8_t index, const EffectParam& value) = 0;
};

// Where a bus's effects are made (IXAudioBatchAllocator): cleared blocks that live until the bus is destroyed, after its
// effects are let go, and are never freed on their own. Null when out of memory.
class EffectAllocator;
void* EffectAllocate(EffectAllocator* allocator, uint32_t bytes);

// An effect type (XAUDIOFXTABLEENTRY's functions): the bytes one needs, and one made from its init (an effect chain
// entry: the type's id in its first byte, its context after) in the bus's allocator. Both return a status.
using EffectSizeFunc = int32_t (*)(const void* init, uint32_t* bytes);
using EffectCreateFunc = int32_t (*)(const void* init, EffectAllocator* allocator, std::shared_ptr<BusEffect>* effect);

struct EffectType {
  EffectSizeFunc size = nullptr;
  EffectCreateFunc create = nullptr;
};

inline constexpr uint32_t kMaxEffectTypes = 32;
inline constexpr uint8_t kNoEffectType = 0xFF;

// Registers an effect type (XAudioRegisterEffects) under the first free id; kNoEffectType when all are taken.
// Unregistering (XAudioUnregisterEffects) leaves the effects already made running.
uint8_t RegisterEffectType(const EffectType& type);
void UnregisterEffectType(uint8_t id);

// XAudio's own effect types, the head of the effect table XAudioInitialize took (ids 0 to 3): the stages of a voice
// playing a sound, of a bus mixing its inputs and of the device output, which pass their samples on as they are in a
// chain, and the reverb. The reverb keeps its two parameters (1, the settings as a block; 2, the wet/dry mix) and puts
// out nothing: the retail game only ever asks for reverb type None, whose room level of -10,000 mB is silence
// (docs/native_audio.md 1.7).
enum class BuiltinEffect : uint8_t { kSource, kRouter, kOutput, kReverb };
EffectType BuiltinEffectType(BuiltinEffect effect);

// One effect of the chain a bus is created with (XAudioCreateSubmixVoice's effect chain entry): made by the registered
// type the init's first byte names, in the bus's allocator. A status; the effect is null when it was not made. Hand the
// effects to SetBusEffects in the chain's order.
int32_t CreateBusEffect(BusId bus, const void* init, std::shared_ptr<BusEffect>* effect);

// The effect at place `effect` of a bus's chain: whether it runs (XAudioVoice_GetEffectState and SetEffectState; a bus's
// effects start on), and its parameters by index (XAudioVoice_SetEffectParam and GetEffectParam, for a ParamBusEffect).
// A status each: kEffectFailed for no such bus, effect or parameter.
int32_t GetBusEffectEnabled(BusId bus, uint8_t effect, bool* enabled);
int32_t SetBusEffectEnabled(BusId bus, uint8_t effect, bool enabled);
int32_t SetBusEffectParam(BusId bus, uint8_t effect, uint8_t param, const EffectParam& value);
int32_t GetBusEffectParam(BusId bus, uint8_t effect, uint8_t param, EffectParam* value);

// ---------------------------------------------------------------------------------------------------------------------
// The mixer as fwaudio starts it (XAudioInitialize and XAudioShutDown) and its counters

// One entry of the effect table the mixer is started with (XAUDIOFXTABLEENTRY): the id effect chains name the type by.
struct EffectTableEntry {
  uint8_t id = 0;
  EffectType type;
};

// How the mixer is started (XAUDIOENGINEINIT): the hardware threads it may run on (a mask; SDL picks the thread here),
// the submix stages, the most channels a voice has and the effect types by id.
struct MixerStart {
  uint8_t threadUsage = 0;
  uint8_t submixStages = 0;
  uint8_t maxVoiceChannels = 0;
  std::span<const EffectTableEntry> effects;
};

// XAudioInitialize: the effect types registered under their ids (replacing what had them). The device itself is
// platform::Init's: a missing device leaves the mixer running silently, as every call still works. kEffectOk, or
// kEffectFailed for a table entry without functions.
int32_t StartMixer(const MixerStart& start);

// XAudioShutDown: every voice stopped, every bus but the master destroyed (their effects let go) and the effect types
// StartMixer registered unregistered.
void StopMixer();

// XAudioGetSpeakerConfig(config): the output's speaker configuration, the analog one in the low half (1 surround, 2
// mono, 3 stereo bypass) and the digital one in the high half (0x10000 Dolby Digital, 0x20000 WMA Pro). The mixer puts
// out 5.1 and SDL folds it to the device: analog surround, with Dolby Digital when the device has six channels or more.
// 0 when it was read.
inline constexpr uint32_t kSpeakerAnalogSurround = 1;
inline constexpr uint32_t kSpeakerDigitalDolby = 0x10000;
int32_t GetSpeakerConfig(uint32_t* config);

// XAudioQueryPIXCounters: the voices active now, by kind (every sound is 16 bit PCM natively, so none is XMA).
struct VoiceCounters {
  int32_t total = 0;
  int32_t submix = 0;            // +0x04
  int32_t source = 0;            // +0x08
  int32_t pcm = 0;               // +0x0C
  int32_t xma = 0;               // +0x10
  int32_t xmaSamplesReady = 0;   // +0x14
  int32_t xmaSamplesUsed = 0;    // +0x18
};

void QueryVoiceCounters(VoiceCounters* counters);

// XAudioQueryDriverPerformance: the steady clock's ticks the mixer spent on a block (the least, the average and the
// most), the ticks counted in all, the tick rate, and the frames processed in XAudio's frames of kEffectFrameLength
// samples (the frames mixed over 256).
struct DriverPerformance {
  uint64_t ticksMin = 0;
  uint64_t ticksAverage = 0;     // +0x08
  uint64_t ticksMax = 0;         // +0x10
  uint64_t ticks = 0;            // +0x18
  uint64_t ticksPerSecond = 0;   // +0x20
  uint64_t frames = 0;           // +0x28
};

void QueryDriverPerformance(DriverPerformance* performance);

struct Vec3 {
  float x = 0.0f;
  float y = 0.0f;
  float z = 0.0f;
};

struct Listener {
  Vec3 position;
  Vec3 forward{0.0f, 0.0f, 1.0f};
  Vec3 up{0.0f, 1.0f, 0.0f};
};

// What a spatializer makes of a voice's position, over the voice's own volume, pan and pitch.
struct Spatial {
  float gain = 1.0f;   // times the voice's volume
  float pan = 0.0f;    // added to the voice's pan
  float pitch = 1.0f;  // times the voice's pitch
};

using Spatializer = Spatial (*)(const Vec3& position, const Listener& listener, void* user);

void SetVoicePosition(VoiceId voice, const Vec3& position);
void ClearVoicePosition(VoiceId voice);
void SetListener(const Listener& listener);
// Installs the function Update runs for every voice with a position; null takes it away.
void SetSpatializer(Spatializer spatializer, void* user);

// Once a frame: positioned voices are spatialized, finished voices let go of their sounds and streams.
void Update();

// Game time, for a recorded or replayed run (docs/native_replay.md, Determinism). The mixer runs on the device's clock,
// so how far it has played a voice when the game asks differs from run to run. From SetGameTimed(true) on, what the
// game reads of a sound or a stream voice (IsPlaying, LoopsDone, PlaybackFrame, SoundsStarted, HasQueued, and whether
// QueueNext takes a sound) follows a playhead of the voice's own instead, which AdvanceGameTime moves on by the game
// clock's steps with the rules the mixer plays the voice by (its start delay, pitch, pause, loop and queued sound). A
// voice is let go of once both the mixer and its playhead are done with it. Feeds (movies) keep following the mixer.
// The game's thread.
void SetGameTimed(bool on);
void AdvanceGameTime(uint64_t nanoseconds);

uint32_t ActiveVoiceCount();

// What the mixer has put out since the last call: the frames it mixed, the frames its stream voices took from their
// readers (in the streams' own frames), and the loudest sample of each output channel before the clamp. For tests and
// debug displays; taking it starts the next count.
struct OutputLevels {
  uint64_t frames = 0;
  uint64_t streamedFrames = 0;
  std::array<float, kOutputChannels> peak{};
};

OutputLevels TakeOutputLevels();

}  // namespace detip::native::platform::audio
