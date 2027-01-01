#include "platform/platform_audio.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <fstream>
#include <mutex>
#include <new>
#include <thread>
#include <utility>

#include <SDL3/SDL_audio.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_timer.h>

#include "core/frame_stats.h"
#include "core/profile.h"
#include "platform/platform_files.h"
#include "platform/platform_internal.h"
#include "platform/platform_log.h"
#include "platform/platform_thread.h"

namespace detip::native::platform::audio {

// A bus's effect memory (XAudio's batch allocator): cleared blocks, all freed together when the bus goes.
class EffectAllocator {
 public:
  void* Allocate(uint32_t bytes) {
    constexpr std::align_val_t kAlignment{16};
    void* block = ::operator new(std::max<uint32_t>(bytes, 1), kAlignment, std::nothrow);
    if (block == nullptr) return nullptr;
    std::memset(block, 0, bytes);
    blocks_.emplace_back(block);
    return block;
  }

  ~EffectAllocator() {
    for (void* block : blocks_) ::operator delete(block, std::align_val_t{16});
  }

 private:
  std::vector<void*> blocks_;
};

namespace {

// Frames mixed at a time; a gain change is ramped across one block so it never clicks.
constexpr uint32_t kMixBlockFrames = 512;
constexpr float kMinPitch = 1.0f / 64.0f;
constexpr float kMaxPitch = 16.0f;
constexpr float kSampleScale = 1.0f / 32768.0f;
constexpr uint32_t kMasterIndex = 0;
// A stream keeps this many seconds read ahead, and is read in pieces of a quarter of that.
constexpr double kStreamAheadSeconds = 1.0;
constexpr auto kReaderSleep = std::chrono::milliseconds(10);
constexpr uint64_t kNanosecondsPerSecond = 1'000'000'000;

// ---------------------------------------------------------------------------------------------------------------------
// Wav files

struct WavInfo {
  uint16_t format = 0;
  uint32_t channels = 0;
  uint32_t rate = 0;
  uint32_t bits = 0;
  uint64_t dataOffset = 0;
  uint64_t dataBytes = 0;
};

uint32_t LittleU32(const uint8_t* p) { return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24); }
uint16_t LittleU16(const uint8_t* p) { return uint16_t(p[0] | (p[1] << 8)); }

// The format and where the samples are, from a RIFF WAVE's chunks.
bool ReadWavInfo(std::ifstream& file, WavInfo& info) {
  uint8_t header[12];
  if (!file.read(reinterpret_cast<char*>(header), 12) || std::memcmp(header, "RIFF", 4) != 0 || std::memcmp(header + 8, "WAVE", 4) != 0) return false;
  bool haveFormat = false;
  for (;;) {
    uint8_t chunk[8];
    if (!file.read(reinterpret_cast<char*>(chunk), 8)) return false;
    const uint32_t size = LittleU32(chunk + 4);
    const uint64_t body = static_cast<uint64_t>(file.tellg());
    if (std::memcmp(chunk, "fmt ", 4) == 0 && size >= 16) {
      uint8_t format[16];
      if (!file.read(reinterpret_cast<char*>(format), 16)) return false;
      info.format = LittleU16(format);
      info.channels = LittleU16(format + 2);
      info.rate = LittleU32(format + 4);
      info.bits = LittleU16(format + 14);
      haveFormat = true;
    } else if (std::memcmp(chunk, "data", 4) == 0) {
      info.dataOffset = body;
      info.dataBytes = size;
      return haveFormat;
    }
    file.seekg(static_cast<std::streamoff>(body + size + (size & 1)));
  }
}

bool IsPcm16(const WavInfo& info) { return info.format == 1 && info.bits == 16 && info.channels >= 1 && info.channels <= kMaxChannels && info.rate > 0; }

std::string PathText(const std::filesystem::path& path) {
  const std::u8string utf8 = path.u8string();
  return std::string(utf8.begin(), utf8.end());
}

// ---------------------------------------------------------------------------------------------------------------------
// Streams: a reader per playing stream voice, filled by one reader thread

// What a stream voice reads from: a single producer, single consumer ring of 16 bit frames. The reader thread writes
// frames (with the loop applied) and the mixer consumes them; `written` and `consumed` count frames since the start. A
// feed's ring has no stream: its Feed writes it.
struct StreamReader {
  StreamRef stream;
  std::ifstream file;
  std::vector<int16_t> ring;
  uint32_t capacity = 0;  // frames
  uint32_t channels = 0;
  std::atomic<uint64_t> written{0};
  std::atomic<uint64_t> consumed{0};
  std::atomic<bool> finished{false};  // the reader has written the last frame
  std::atomic<bool> closed{false};    // the voice let go; the reader thread drops it
  std::atomic<bool> breakLoop{false};
  std::atomic<uint32_t> loopsDone{0};
  // The reader thread's own state.
  uint32_t fileFrame = 0;  // the next frame of the file to read
  bool loop = false;
  uint32_t loopStart = 0;
  uint32_t loopEnd = 0;
  uint32_t loopsLeft = 0;

  std::mutex fillMutex;  // the reader thread fills, and without a device the mixer itself when it runs dry

  // Reads as much as there is room for, at most `most` frames. Returns the frames written.
  uint32_t Fill(uint32_t most) {
    std::lock_guard lock(fillMutex);
    if (!stream || finished.load(std::memory_order_relaxed)) return 0;  // a feed's ring is written by its feed
    const uint64_t free = capacity - (written.load(std::memory_order_relaxed) - consumed.load(std::memory_order_acquire));
    uint32_t wanted = static_cast<uint32_t>(std::min<uint64_t>(free, most));
    uint32_t done = 0;
    std::vector<int16_t> piece;
    while (done < wanted) {
      const bool looping = loop && !breakLoop.load(std::memory_order_relaxed) && loopsLeft > 0;
      const uint32_t end = looping ? loopEnd : stream->FrameCount();
      if (fileFrame >= end) {
        if (looping) {
          fileFrame = loopStart;
          if (loopsLeft != kLoopInfinite) --loopsLeft;
          loopsDone.fetch_add(1, std::memory_order_relaxed);
          continue;
        }
        finished.store(true, std::memory_order_release);
        break;
      }
      const uint32_t count = std::min(wanted - done, end - fileFrame);
      piece.resize(static_cast<size_t>(count) * channels);
      file.seekg(static_cast<std::streamoff>(stream->DataOffset() + static_cast<uint64_t>(fileFrame) * channels * 2));
      file.read(reinterpret_cast<char*>(piece.data()), static_cast<std::streamsize>(piece.size() * 2));
      if (!file) {
        file.clear();
        finished.store(true, std::memory_order_release);
        break;
      }
      const uint64_t at = written.load(std::memory_order_relaxed);
      for (uint32_t f = 0; f < count; ++f) {
        const size_t slot = static_cast<size_t>((at + f) % capacity) * channels;
        std::memcpy(&ring[slot], &piece[static_cast<size_t>(f) * channels], channels * sizeof(int16_t));
      }
      written.store(at + count, std::memory_order_release);
      fileFrame += count;
      done += count;
    }
    return done;
  }
};

class ReaderThread {
 public:
  ~ReaderThread() {
    {
      std::lock_guard lock(mutex_);
      stop_ = true;
    }
    wake_.notify_all();
    if (thread_.joinable()) thread_.join();
  }

  void Add(std::shared_ptr<StreamReader> reader) {
    std::lock_guard lock(mutex_);
    readers_.push_back(std::move(reader));
    if (!thread_.joinable()) thread_ = std::thread([this] { Run(); });
    wake_.notify_all();
  }

 private:
  void Run() {
    SetCurrentThreadName("audio stream");
    std::unique_lock lock(mutex_);
    while (!stop_) {
      std::vector<std::shared_ptr<StreamReader>> readers = readers_;
      lock.unlock();
      for (const std::shared_ptr<StreamReader>& reader : readers) {
        if (!reader->closed.load(std::memory_order_acquire)) reader->Fill(reader->capacity / 4);
      }
      lock.lock();
      std::erase_if(readers_, [](const std::shared_ptr<StreamReader>& reader) { return reader->closed.load(std::memory_order_acquire) || reader->finished.load(std::memory_order_acquire); });
      wake_.wait_for(lock, kReaderSleep);
    }
  }

  std::mutex mutex_;
  std::condition_variable wake_;
  std::vector<std::shared_ptr<StreamReader>> readers_;
  std::thread thread_;
  bool stop_ = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// The mixer's state

enum class VoiceState : uint8_t { kFree, kPlaying, kFinished };

// One send as the mixer keeps it: the send, and the gains the last block ended on, where the next block's ramp
// starts.
struct LiveSend {
  Send send;
  std::array<float, kMaxChannels * kMaxChannels> last{};
  bool started = false;
};

struct Queued {
  SoundRef sound;
  bool loop = false;
  uint32_t loopStart = 0;
  uint32_t loopEnd = 0;
  uint32_t loopCount = 0;
};

// A voice as the game sees it while the mixer follows the game's clock (SetGameTimed): where it is in the sound under
// way, moved on by AdvanceGameTime with the rules RenderSound plays it by, and the loop and queued sound that go with
// it. A stream counts in its file's frames, its loop as its reader takes it.
struct GamePlayhead {
  bool on = false;  // the game reads this rather than the mixer's state
  bool finished = false;
  SoundRef sound;           // the in memory sound under way (null for a stream)
  uint32_t frames = 0;      // the frames of the sound under way, or of the stream's file
  uint32_t rate = 0;
  double position = 0.0;
  uint32_t delay = 0;
  bool loop = false;
  uint32_t loopStart = 0;
  uint32_t loopEnd = 0;
  uint32_t loopsLeft = 0;
  uint32_t loopsDone = 0;
  bool breakLoop = false;
  Queued next;
  bool hasNext = false;
  uint32_t soundsStarted = 1;
};

struct Voice {
  VoiceState state = VoiceState::kFree;
  uint32_t generation = 0;
  SoundRef sound;
  std::shared_ptr<StreamReader> reader;
  uint32_t channels = 0;
  uint32_t rate = 0;
  PlayDesc desc;  // its sends are kept in `sends`
  std::array<LiveSend, kMaxSends> sends{};
  uint32_t sendCount = 0;
  double position = 0.0;  // in the sound's frames, or in the stream's frames played
  uint32_t loopsLeft = 0;
  uint32_t loopsDone = 0;
  bool breakLoop = false;
  uint32_t delay = 0;  // mixer frames still to wait
  Queued next;
  bool hasNext = false;
  uint32_t soundsStarted = 1;
  bool panned = true;  // no sends of its own: the master with the pan
  bool positioned = false;
  Vec3 worldPosition;
  Spatial spatial;
  GamePlayhead game;
};

struct Bus {
  bool live = false;
  uint32_t generation = 0;
  uint32_t channels = 0;
  float volume = 1.0f;
  std::array<LiveSend, kMaxSends> sends{};
  uint32_t sendCount = 0;
  // Made on its first effect; outlives the effects made in it, so it is declared before them: a bus still holding
  // effects as the program ends (the mixer is a static) lets them go before the memory they live in.
  std::shared_ptr<EffectAllocator> allocator;
  std::vector<std::shared_ptr<BusEffect>> effects;
  std::vector<uint8_t> effectOn;  // per effect: whether it runs
  std::vector<float> buffer;
  bool fed = false;  // something sent into it this block
};

// The mixer's time on its blocks, for QueryDriverPerformance.
struct BlockTimes {
  uint64_t min = 0;
  uint64_t max = 0;
  uint64_t total = 0;
  uint64_t blocks = 0;
  uint64_t frames = 0;
};

struct Mixer {
  std::mutex mutex;
  SDL_AudioStream* stream = nullptr;
  bool offline = false;
  uint32_t rate = 48000;
  uint32_t levelLogSeconds = 0;  // AudioOptions::levelLogSeconds
  uint64_t nextLevelLog = 0;     // SDL_GetTicks milliseconds
  std::array<Voice, kMaxVoices> voices;
  std::array<Bus, kMaxBuses> buses;
  std::vector<uint32_t> busOrder;  // every live bus, each before the buses it sends to; the master last
  bool orderDirty = true;
  uint32_t nextGeneration = 1;
  std::array<float, kCategoryCount> categoryVolume{};
  float masterVolume = 1.0f;
  Listener listener;
  Spatializer spatializer = nullptr;
  void* spatializerUser = nullptr;
  std::vector<float> scratch;  // one voice's frames before they are sent
  OutputLevels levels;         // since TakeOutputLevels last took them
  BlockTimes times;
  std::array<EffectType, kMaxEffectTypes> effectTypes{};  // by id; a type without create is a free id
  std::vector<uint8_t> startedTypes;                      // the ids StartMixer registered
  ReaderThread readers;
  bool gameTimed = false;          // SetGameTimed: the game reads its voices' game playheads
  uint64_t gameTimeRemainder = 0;  // what the last steps left below a mixer frame, in nanoseconds times the rate

  Mixer() {
    categoryVolume.fill(1.0f);
    Bus& master = buses[kMasterIndex];
    master.live = true;
    master.generation = NextGeneration();
    master.channels = kOutputChannels;
    master.buffer.assign(static_cast<size_t>(kMixBlockFrames) * kOutputChannels, 0.0f);
    scratch.assign(static_cast<size_t>(kMixBlockFrames) * kMaxChannels, 0.0f);
  }

  uint32_t NextGeneration() {
    const uint32_t generation = nextGeneration++;
    if (nextGeneration == 0) nextGeneration = 1;
    return generation;
  }
};

Mixer& State() {
  static Mixer mixer;
  return mixer;
}

// ---------------------------------------------------------------------------------------------------------------------
// XAudio's own effect types

// XAudio's source, router and output stages: in a chain they hand their samples on as they are.
class PassEffect final : public BusEffect {
 public:
  void Process(float*, uint32_t, uint32_t) override {}
};

// XAudio's reverb as the retail game uses it: always type None, whose room level of -10,000 mB is silence. Its two
// parameters are kept and given back; what it puts out is nothing (the reverb voice is wet only, its dry signal reaches
// the speakers through the cue's other voices).
class ReverbEffect final : public ParamBusEffect {
 public:
  static constexpr uint8_t kParamSettings = 1;
  static constexpr uint8_t kParamWetDry = 2;

  void Process(float* samples, uint32_t frames, uint32_t channels) override { std::fill_n(samples, static_cast<size_t>(frames) * channels, 0.0f); }

  int32_t GetParam(uint8_t index, EffectParam* value) override {
    MixerLock lock;
    if (index == kParamWetDry) {
      value->number = wetDry_;
      value->bytes = 0;
      return kEffectOk;
    }
    if (index == kParamSettings && value->buffer != nullptr) {
      const uint32_t bytes = std::min<uint32_t>(value->bytes, static_cast<uint32_t>(settings_.size()));
      std::memcpy(value->buffer, settings_.data(), bytes);
      value->bytes = static_cast<uint32_t>(settings_.size());
      return kEffectOk;
    }
    return kEffectFailed;
  }

  int32_t SetParam(uint8_t index, const EffectParam& value) override {
    MixerLock lock;
    if (index == kParamWetDry) {
      wetDry_ = value.number;
      return kEffectOk;
    }
    if (index == kParamSettings && value.buffer != nullptr) {
      const auto* bytes = static_cast<const uint8_t*>(value.buffer);
      settings_.assign(bytes, bytes + value.bytes);
      return kEffectOk;
    }
    return kEffectFailed;
  }

 private:
  std::vector<uint8_t> settings_;
  float wetDry_ = 0.0f;
};

template <typename Effect>
int32_t BuiltinSize(const void*, uint32_t* bytes) {
  *bytes = static_cast<uint32_t>(sizeof(Effect));
  return kEffectOk;
}

template <typename Effect>
int32_t BuiltinCreate(const void*, EffectAllocator*, std::shared_ptr<BusEffect>* effect) {
  *effect = std::make_shared<Effect>();
  return kEffectOk;
}

// The voice a VoiceId names while the mixer plays it, or null. The mixer's lock must be held.
Voice* Find(Mixer& mixer, VoiceId id) {
  if (!id || id.index >= kMaxVoices) return nullptr;
  Voice& voice = mixer.voices[id.index];
  return voice.state == VoiceState::kPlaying && voice.generation == id.generation ? &voice : nullptr;
}

// The voice stopped, for the mixer and the game alike.
void Finish(Voice& voice) {
  voice.state = VoiceState::kFinished;
  voice.game.finished = true;
}

// The voice a VoiceId names while the game sees it playing, or null: while the mixer plays it, or, on game time, until
// its game playhead is done (the mixer may have finished it sooner). The mixer's lock must be held.
Voice* FindForGame(Mixer& mixer, VoiceId id) {
  if (!id || id.index >= kMaxVoices) return nullptr;
  Voice& voice = mixer.voices[id.index];
  if (voice.generation != id.generation || voice.state == VoiceState::kFree) return nullptr;
  const bool playing = voice.game.on ? !voice.game.finished : voice.state == VoiceState::kPlaying;
  return playing ? &voice : nullptr;
}

Bus* FindBus(Mixer& mixer, BusId id) {
  if (!id || id.index >= kMaxBuses) return nullptr;
  Bus& bus = mixer.buses[id.index];
  return bus.live && bus.generation == id.generation ? &bus : nullptr;
}

BusId IdOf(const Mixer& mixer, uint32_t index) { return {index, mixer.buses[index].generation}; }

void AssignSends(std::array<LiveSend, kMaxSends>& out, uint32_t& count, std::span<const Send> sends) {
  const uint32_t wanted = std::min<uint32_t>(static_cast<uint32_t>(sends.size()), kMaxSends);
  for (uint32_t i = 0; i < wanted; ++i) {
    // A send to the same bus as before keeps its ramp; a new one starts at its gains.
    const bool same = i < count && out[i].send.bus.index == sends[i].bus.index && out[i].send.bus.generation == sends[i].bus.generation;
    out[i].send = sends[i];
    if (!same) out[i].started = false;
  }
  count = wanted;
}

// The send a voice without sends gets: the master, its first two channels to the front pair with the pan.
Send PanSend(const Mixer& mixer, uint32_t channels, float pan) {
  Send send;
  send.bus = IdOf(mixer, kMasterIndex);
  send.inputs = channels;
  send.outputs = kOutputChannels;
  const float left = std::min(1.0f, 1.0f - pan);
  const float right = std::min(1.0f, 1.0f + pan);
  if (channels == 1) {
    send.At(0, kFrontLeft) = left;
    send.At(0, kFrontRight) = right;
  } else {
    send.At(0, kFrontLeft) = left;
    send.At(1, kFrontRight) = right;
    for (uint32_t c = 2; c < channels && c < kOutputChannels; ++c) send.At(c, c) = 1.0f;
  }
  return send;
}

// Orders the live buses so that each comes before every bus it sends to, the master last. A send that would close a
// loop is ignored by the order (and so mixes a block late).
void SortBuses(Mixer& mixer) {
  mixer.busOrder.clear();
  std::array<uint8_t, kMaxBuses> mark{};  // 0 new, 1 visiting, 2 done
  auto visit = [&](auto&& self, uint32_t index) -> void {
    if (mark[index] != 0) return;
    mark[index] = 1;
    const Bus& bus = mixer.buses[index];
    for (uint32_t s = 0; s < bus.sendCount; ++s) {
      const uint32_t target = bus.sends[s].send.bus.index;
      if (target < kMaxBuses && mixer.buses[target].live && mark[target] == 0) self(self, target);
    }
    mark[index] = 2;
    mixer.busOrder.push_back(index);
  };
  for (uint32_t i = 0; i < kMaxBuses; ++i) {
    if (mixer.buses[i].live) visit(visit, i);
  }
  std::reverse(mixer.busOrder.begin(), mixer.busOrder.end());
  mixer.orderDirty = false;
}

// Adds `frames` frames of `channels` interleaved samples into a bus through a send, ramping each gain from where the
// last block ended to `scale` times the send's.
void MixInto(Mixer& mixer, LiveSend& live, const float* in, uint32_t channels, uint32_t frames, float scale) {
  Bus* bus = FindBus(mixer, live.send.bus);
  if (!bus) return;
  bus->fed = true;
  const uint32_t outputs = bus->channels;
  const uint32_t inputs = std::min(channels, live.send.inputs);
  float* out = bus->buffer.data();
  const float step = 1.0f / static_cast<float>(frames);
  for (uint32_t i = 0; i < inputs; ++i) {
    for (uint32_t o = 0; o < outputs && o < live.send.outputs; ++o) {
      const size_t slot = static_cast<size_t>(i) * kMaxChannels + o;
      const float target = live.send.matrix[slot] * scale;
      const float from = live.started ? live.last[slot] : target;
      live.last[slot] = target;
      if (from == 0.0f && target == 0.0f) continue;
      const float delta = (target - from) * step;
      float gain = from;
      for (uint32_t f = 0; f < frames; ++f) {
        gain += delta;
        out[static_cast<size_t>(f) * outputs + o] += in[static_cast<size_t>(f) * channels + i] * gain;
      }
    }
  }
  live.started = true;
}

// Starts the voice's queued sound where its current one ended.
bool MoveToNext(Voice& voice) {
  if (!voice.hasNext) return false;
  voice.position -= voice.sound->FrameCount();
  if (voice.position < 0.0) voice.position = 0.0;
  voice.sound = std::move(voice.next.sound);
  voice.rate = voice.sound->SampleRate();
  voice.desc.loop = voice.next.loop;
  voice.desc.loopStart = voice.next.loopStart;
  voice.desc.loopEnd = voice.next.loopEnd;
  voice.loopsLeft = voice.next.loopCount;
  voice.breakLoop = false;
  voice.hasNext = false;
  ++voice.soundsStarted;
  return true;
}

// A voice's loop as frames of its sound, start before end: loop points outside the sound fall back to the whole sound.
void LoopRange(const Voice& voice, uint32_t frames, uint32_t& start, uint32_t& end) {
  start = voice.desc.loopStart < frames ? voice.desc.loopStart : 0;
  end = voice.desc.loopEnd ? std::min(voice.desc.loopEnd, frames) : frames;
  if (end <= start) {
    start = 0;
    end = frames;
  }
}

// Renders `frames` frames of an in memory voice into `out` (its own channels), resampled by `step`.
uint32_t RenderSound(Voice& voice, float* out, uint32_t frames, double step) {
  const uint32_t channels = voice.channels;
  for (uint32_t i = 0; i < frames; ++i) {
    const Sound* sound = voice.sound.get();
    const uint32_t count = sound->FrameCount();
    uint32_t loopStart = 0, loopEnd = 0;
    LoopRange(voice, count, loopStart, loopEnd);
    const bool looping = voice.desc.loop && !voice.breakLoop && voice.loopsLeft > 0;
    if (looping && voice.position >= loopEnd) {
      voice.position -= loopEnd - loopStart;
      if (voice.loopsLeft != kLoopInfinite) --voice.loopsLeft;
      ++voice.loopsDone;
    }
    if (voice.position >= count) {
      if (MoveToNext(voice)) {
        --i;
        continue;
      }
      voice.state = VoiceState::kFinished;
      return i;
    }
    const uint32_t frame = static_cast<uint32_t>(voice.position);
    const float fraction = static_cast<float>(voice.position - frame);
    uint32_t nextFrame = frame + 1;
    if (looping && nextFrame >= loopEnd) nextFrame = loopStart;
    const int16_t* a = sound->Samples() + static_cast<size_t>(frame) * channels;
    const int16_t* b = nextFrame < count ? sound->Samples() + static_cast<size_t>(nextFrame) * channels : nullptr;
    for (uint32_t c = 0; c < channels; ++c) {
      const float s0 = a[c] * kSampleScale;
      const float s1 = b ? b[c] * kSampleScale : 0.0f;
      out[static_cast<size_t>(i) * channels + c] = s0 + (s1 - s0) * fraction;
    }
    voice.position += step;
  }
  return frames;
}

// Renders a stream voice from its ring. A frame the reader has not written yet is silence and the voice waits on it;
// without a device (rendering faster than real time) the mixer reads it itself instead.
uint32_t RenderStream(Voice& voice, float* out, uint32_t frames, double step, bool offline) {
  StreamReader& reader = *voice.reader;
  const uint32_t channels = voice.channels;
  for (uint32_t i = 0; i < frames; ++i) {
    uint64_t written = reader.written.load(std::memory_order_acquire);
    const uint64_t frame = static_cast<uint64_t>(voice.position);
    if (offline && frame + 1 >= written && !reader.finished.load(std::memory_order_acquire)) {
      reader.Fill(reader.capacity);
      written = reader.written.load(std::memory_order_acquire);
    }
    if (frame >= written) {
      if (reader.finished.load(std::memory_order_acquire) && reader.written.load(std::memory_order_acquire) <= frame) {
        voice.state = VoiceState::kFinished;
        return i;
      }
      std::fill_n(out + static_cast<size_t>(i) * channels, channels, 0.0f);
      continue;
    }
    const float fraction = static_cast<float>(voice.position - static_cast<double>(frame));
    const int16_t* a = &reader.ring[static_cast<size_t>(frame % reader.capacity) * channels];
    const int16_t* b = frame + 1 < written ? &reader.ring[static_cast<size_t>((frame + 1) % reader.capacity) * channels] : nullptr;
    for (uint32_t c = 0; c < channels; ++c) {
      const float s0 = a[c] * kSampleScale;
      const float s1 = b ? b[c] * kSampleScale : s0;
      out[static_cast<size_t>(i) * channels + c] = s0 + (s1 - s0) * fraction;
    }
    voice.position += step;
    reader.consumed.store(static_cast<uint64_t>(voice.position), std::memory_order_release);
  }
  return frames;
}

void MixVoice(Mixer& mixer, Voice& voice, uint32_t frames) {
  const float gain = voice.desc.volume * voice.spatial.gain * mixer.categoryVolume[voice.desc.category % kCategoryCount];
  if (voice.desc.paused) return;
  uint32_t offset = 0;
  if (voice.delay > 0) {
    offset = std::min(voice.delay, frames);
    voice.delay -= offset;
    if (offset == frames) return;
  }
  const uint32_t count = frames - offset;
  const float pitch = std::clamp(voice.desc.pitch * voice.spatial.pitch, kMinPitch, kMaxPitch);
  const double step = static_cast<double>(voice.rate) / mixer.rate * pitch;
  float* scratch = mixer.scratch.data();
  std::fill_n(scratch, static_cast<size_t>(frames) * voice.channels, 0.0f);
  float* into = scratch + static_cast<size_t>(offset) * voice.channels;
  if (voice.reader) {
    const uint64_t before = static_cast<uint64_t>(voice.position);
    RenderStream(voice, into, count, step, mixer.offline);
    mixer.levels.streamedFrames += static_cast<uint64_t>(voice.position) - before;
  } else {
    RenderSound(voice, into, count, step);
  }
  if (voice.panned) {
    // The pan send follows the pan and keeps its ramp.
    voice.sends[0].send = PanSend(mixer, voice.channels, std::clamp(voice.desc.pan + voice.spatial.pan, -1.0f, 1.0f));
    voice.sendCount = 1;
  }
  for (uint32_t s = 0; s < voice.sendCount; ++s) MixInto(mixer, voice.sends[s], scratch, voice.channels, frames, gain);
}

// Mixes one block of at most kMixBlockFrames frames into `out` (kOutputChannels floats a frame).
void RunEffects(Bus& bus, uint32_t frames) {
  for (size_t e = 0; e < bus.effects.size(); ++e) {
    if (e < bus.effectOn.size() && bus.effectOn[e] == 0) continue;
    bus.effects[e]->Process(bus.buffer.data(), frames, bus.channels);
  }
}

void MixBlock(Mixer& mixer, float* out, uint32_t frames) {
  std::lock_guard lock(mixer.mutex);
  const auto started = std::chrono::steady_clock::now();
  if (mixer.orderDirty) SortBuses(mixer);
  for (const uint32_t index : mixer.busOrder) {
    Bus& bus = mixer.buses[index];
    std::fill_n(bus.buffer.data(), static_cast<size_t>(frames) * bus.channels, 0.0f);
    bus.fed = false;
  }
  for (Voice& voice : mixer.voices) {
    if (voice.state == VoiceState::kPlaying) MixVoice(mixer, voice, frames);
  }
  for (const uint32_t index : mixer.busOrder) {
    Bus& bus = mixer.buses[index];
    if (index == kMasterIndex) continue;
    RunEffects(bus, frames);
    for (uint32_t s = 0; s < bus.sendCount; ++s) MixInto(mixer, bus.sends[s], bus.buffer.data(), bus.channels, frames, bus.volume);
  }
  Bus& master = mixer.buses[kMasterIndex];
  RunEffects(master, frames);
  const float volume = master.volume * mixer.masterVolume;
  for (uint32_t i = 0; i < frames * kOutputChannels; ++i) {
    const float sample = master.buffer[i] * volume;
    float& peak = mixer.levels.peak[i % kOutputChannels];
    peak = std::max(peak, std::fabs(sample));
    out[i] = std::clamp(sample, -1.0f, 1.0f);
  }
  mixer.levels.frames += frames;
  const uint64_t ticks = static_cast<uint64_t>((std::chrono::steady_clock::now() - started).count());
  BlockTimes& times = mixer.times;
  times.min = times.blocks == 0 ? ticks : std::min(times.min, ticks);
  times.max = std::max(times.max, ticks);
  times.total += ticks;
  ++times.blocks;
  times.frames += frames;
}

void Mix(Mixer& mixer, float* out, uint32_t frames) {
  while (frames > 0) {
    const uint32_t block = std::min(frames, kMixBlockFrames);
    MixBlock(mixer, out, block);
    out += static_cast<size_t>(block) * kOutputChannels;
    frames -= block;
  }
}

void SDLCALL MixCallback(void* user, SDL_AudioStream* stream, int additionalBytes, int totalBytes) {
  Mixer& mixer = *static_cast<Mixer*>(user);
  thread_local bool named = false;  // SDL's own thread, named on its first mix
  if (!named) {
    SetCurrentThreadName("audio mixer");
    named = true;
  }
  DETIP_ZONE("audio mix");
  constexpr int kFrameBytes = static_cast<int>(sizeof(float) * kOutputChannels);
  thread_local std::vector<float> block(static_cast<size_t>(kMixBlockFrames) * kOutputChannels);
  int framesWanted = additionalBytes / kFrameBytes;
  while (framesWanted > 0) {
    const uint32_t frames = std::min<uint32_t>(static_cast<uint32_t>(framesWanted), kMixBlockFrames);
    MixBlock(mixer, block.data(), frames);
    SDL_PutAudioStreamData(stream, block.data(), static_cast<int>(frames) * kFrameBytes);
    framesWanted -= static_cast<int>(frames);
  }
}

template <typename Change>
void WithVoice(VoiceId id, Change change) {
  Mixer& mixer = State();
  std::lock_guard lock(mixer.mutex);
  if (Voice* voice = FindForGame(mixer, id)) change(*voice);
}

template <typename Change>
void WithBus(BusId id, Change change) {
  Mixer& mixer = State();
  std::lock_guard lock(mixer.mutex);
  if (Bus* bus = FindBus(mixer, id)) change(*bus);
}

// A free voice slot made live, or null when all are playing. The mixer's lock must be held.
Voice* TakeVoice(Mixer& mixer, VoiceId& id) {
  for (uint32_t index = 0; index < kMaxVoices; ++index) {
    Voice& voice = mixer.voices[index];
    if (voice.state != VoiceState::kFree) continue;
    voice = {};
    voice.state = VoiceState::kPlaying;
    voice.generation = mixer.NextGeneration();
    id = {index, voice.generation};
    return &voice;
  }
  LogWarn("audio: all {} voices are in use; a sound was dropped", kMaxVoices);
  return nullptr;
}

void StartVoice(Mixer& mixer, Voice& voice, const PlayDesc& desc) {
  voice.desc = desc;
  voice.desc.category = static_cast<uint8_t>(desc.category % kCategoryCount);
  voice.loopsLeft = desc.loop ? desc.loopCount : 0;
  voice.delay = desc.startDelayFrames;
  AssignSends(voice.sends, voice.sendCount, desc.sends);
  voice.desc.sends.clear();
  voice.panned = desc.sends.empty();
}

// A sound or stream voice's game playhead started where the mixer starts the voice (a feed has none).
void StartGamePlayhead(Voice& voice, uint32_t frames) {
  GamePlayhead& game = voice.game;
  game = {};
  game.on = true;
  game.sound = voice.sound;
  game.frames = frames;
  game.rate = voice.rate;
  game.delay = voice.desc.startDelayFrames;
  game.loop = voice.desc.loop;
  game.loopStart = voice.desc.loopStart;
  game.loopEnd = voice.desc.loopEnd;
  game.loopsLeft = voice.loopsLeft;
}

// The game playhead moved on by `frames` mixer frames, by RenderSound's rules: the start delay first, nothing while
// paused, back to the loop's start at its end while passes are left, then on to the queued sound or done.
void AdvanceGamePlayhead(const Mixer& mixer, Voice& voice, uint64_t frames) {
  GamePlayhead& game = voice.game;
  while (frames > 0 && !game.finished) {
    if (game.delay > 0) {
      const uint64_t waited = std::min<uint64_t>(game.delay, frames);
      game.delay -= static_cast<uint32_t>(waited);
      frames -= waited;
      continue;
    }
    if (voice.desc.paused) return;
    uint32_t loopStart = game.loopStart < game.frames ? game.loopStart : 0;
    uint32_t loopEnd = game.loopEnd ? std::min(game.loopEnd, game.frames) : game.frames;
    if (loopEnd <= loopStart) {
      loopStart = 0;
      loopEnd = game.frames;
    }
    const bool looping = game.loop && !game.breakLoop && game.loopsLeft > 0;
    if (looping && game.position >= loopEnd) {
      game.position -= loopEnd - loopStart;
      if (game.loopsLeft != kLoopInfinite) --game.loopsLeft;
      ++game.loopsDone;
      continue;
    }
    if (game.position >= game.frames) {
      if (!game.hasNext) {
        game.finished = true;
        return;
      }
      game.position -= game.frames;
      if (game.position < 0.0) game.position = 0.0;
      game.sound = std::move(game.next.sound);
      game.frames = game.sound->FrameCount();
      game.rate = game.sound->SampleRate();
      game.loop = game.next.loop;
      game.loopStart = game.next.loopStart;
      game.loopEnd = game.next.loopEnd;
      game.loopsLeft = game.next.loopCount;
      game.breakLoop = false;
      game.hasNext = false;
      ++game.soundsStarted;
      continue;
    }
    const float pitch = std::clamp(voice.desc.pitch * voice.spatial.pitch, kMinPitch, kMaxPitch);
    const double step = static_cast<double>(game.rate) / mixer.rate * pitch;
    const double boundary = looping ? loopEnd : game.frames;
    const uint64_t reach = std::max<uint64_t>(1, static_cast<uint64_t>(std::ceil((boundary - game.position) / step)));
    const uint64_t taken = std::min(reach, frames);
    game.position += static_cast<double>(taken) * step;
    frames -= taken;
  }
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// Sounds and streams

std::shared_ptr<const Sound> Sound::FromWav(const std::filesystem::path& path) {
  const profile::FileTimeScope time;
  {
    std::ifstream file(path, std::ios::binary);
    WavInfo info;
    if (file && ReadWavInfo(file, info) && IsPcm16(info)) {
      std::vector<int16_t> samples(static_cast<size_t>(info.dataBytes / 2));
      file.seekg(static_cast<std::streamoff>(info.dataOffset));
      if (file.read(reinterpret_cast<char*>(samples.data()), static_cast<std::streamsize>(samples.size() * 2))) return FromPcm16(std::move(samples), info.channels, info.rate);
    }
  }
  // Anything else SDL reads, converted to 16 bit.
  const std::string name = PathText(path);
  SDL_AudioSpec spec{};
  Uint8* data = nullptr;
  Uint32 bytes = 0;
  if (!SDL_LoadWAV(name.c_str(), &spec, &data, &bytes)) {
    LogWarn("audio: {} could not be read: {}", name, SDL_GetError());
    return nullptr;
  }
  const SDL_AudioSpec target{SDL_AUDIO_S16LE, std::min(spec.channels, static_cast<int>(kMaxChannels)), spec.freq};
  Uint8* converted = nullptr;
  int convertedBytes = 0;
  const bool ok = SDL_ConvertAudioSamples(&spec, data, static_cast<int>(bytes), &target, &converted, &convertedBytes);
  SDL_free(data);
  if (!ok) {
    LogWarn("audio: {} could not be converted: {}", name, SDL_GetError());
    return nullptr;
  }
  std::vector<int16_t> samples(static_cast<size_t>(convertedBytes) / sizeof(int16_t));
  std::memcpy(samples.data(), converted, samples.size() * sizeof(int16_t));
  SDL_free(converted);
  return FromPcm16(std::move(samples), static_cast<uint32_t>(target.channels), static_cast<uint32_t>(target.freq));
}

std::shared_ptr<const Sound> Sound::FromPcm16(std::vector<int16_t> samples, uint32_t channels, uint32_t sampleRate) {
  if (channels < 1 || channels > kMaxChannels || sampleRate == 0) {
    LogWarn("audio: a sound needs 1 to {} channels and a rate, not {} and {}", kMaxChannels, channels, sampleRate);
    return nullptr;
  }
  auto sound = std::make_shared<Sound>();
  sound->channels_ = channels;
  sound->sampleRate_ = sampleRate;
  sound->frameCount_ = static_cast<uint32_t>(samples.size() / channels);
  sound->samples_ = std::move(samples);
  return sound;
}

std::shared_ptr<const Sound> Sound::FromSamples(const std::vector<float>& samples, uint32_t channels, uint32_t sampleRate) {
  std::vector<int16_t> pcm(samples.size());
  for (size_t i = 0; i < samples.size(); ++i) pcm[i] = static_cast<int16_t>(std::lround(std::clamp(samples[i], -1.0f, 1.0f) * 32767.0f));
  return FromPcm16(std::move(pcm), channels, sampleRate);
}

std::shared_ptr<const Stream> Stream::Open(const std::filesystem::path& path) {
  const profile::FileTimeScope time;
  std::ifstream file(path, std::ios::binary);
  WavInfo info;
  if (!file || !ReadWavInfo(file, info) || !IsPcm16(info)) {
    LogWarn("audio: {} is not a 16 bit PCM wav to stream", PathText(path));
    return nullptr;
  }
  auto stream = std::make_shared<Stream>();
  stream->path_ = path;
  stream->channels_ = info.channels;
  stream->sampleRate_ = info.rate;
  stream->frameCount_ = static_cast<uint32_t>(info.dataBytes / (2ull * info.channels));
  stream->dataOffset_ = info.dataOffset;
  return stream;
}

Send Send::Identity(BusId bus, uint32_t inputs, uint32_t outputs) {
  Send send;
  send.bus = bus;
  send.inputs = inputs;
  send.outputs = outputs;
  for (uint32_t c = 0; c < inputs && c < outputs; ++c) send.At(c, c) = 1.0f;
  return send;
}

// ---------------------------------------------------------------------------------------------------------------------
// The device

bool Init(const AudioOptions& options) {
  Mixer& mixer = State();
  if (mixer.stream || mixer.offline) return true;
  mixer.rate = options.sampleRate;
  mixer.levelLogSeconds = options.levelLogSeconds;
  const SDL_AudioSpec spec{SDL_AUDIO_F32, static_cast<int>(kOutputChannels), static_cast<int>(options.sampleRate)};
  mixer.stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, MixCallback, &mixer);
  if (!mixer.stream) {
    LogWarn("audio: no output device: {}", SDL_GetError());
    return false;
  }
  SDL_ResumeAudioStreamDevice(mixer.stream);
  LogInfo("audio: mixing {} Hz, 5.1 (SDL converts it to the device's layout)", mixer.rate);
  return true;
}

bool InitOffline(const AudioOptions& options) {
  Mixer& mixer = State();
  if (mixer.stream) return false;
  mixer.rate = options.sampleRate;
  mixer.offline = true;
  return true;
}

bool IsOpen() {
  const Mixer& mixer = State();
  return mixer.stream != nullptr || mixer.offline;
}

uint32_t MixRate() {
  return State().rate;
}

void Render(float* out, uint32_t frames) {
  Mixer& mixer = State();
  if (!mixer.offline) {
    std::fill_n(out, static_cast<size_t>(frames) * kOutputChannels, 0.0f);
    return;
  }
  Mix(mixer, out, frames);
}

// ---------------------------------------------------------------------------------------------------------------------
// Voices

VoiceId Play(SoundRef sound, const PlayDesc& desc) {
  if (!sound || sound->FrameCount() == 0) return {};
  Mixer& mixer = State();
  std::lock_guard lock(mixer.mutex);
  VoiceId id;
  Voice* voice = TakeVoice(mixer, id);
  if (!voice) return {};
  voice->channels = sound->Channels();
  voice->rate = sound->SampleRate();
  voice->sound = std::move(sound);
  StartVoice(mixer, *voice, desc);
  if (mixer.gameTimed) StartGamePlayhead(*voice, voice->sound->FrameCount());
  return id;
}

VoiceId Play(StreamRef stream, const PlayDesc& desc) {
  if (!stream || stream->FrameCount() == 0) return {};
  const profile::FileTimeScope time;
  auto reader = std::make_shared<StreamReader>();
  reader->stream = stream;
  reader->file = std::ifstream(stream->Path(), std::ios::binary);
  if (!reader->file) {
    LogWarn("audio: {} could not be opened to stream", PathText(stream->Path()));
    return {};
  }
  reader->channels = stream->Channels();
  reader->capacity = std::max<uint32_t>(4096, static_cast<uint32_t>(stream->SampleRate() * kStreamAheadSeconds));
  reader->ring.assign(static_cast<size_t>(reader->capacity) * reader->channels, 0);
  reader->loop = desc.loop;
  const uint32_t frames = stream->FrameCount();
  reader->loopStart = desc.loopStart < frames ? desc.loopStart : 0;
  reader->loopEnd = desc.loopEnd ? std::min(desc.loopEnd, frames) : frames;
  if (reader->loopEnd <= reader->loopStart) {
    reader->loopStart = 0;
    reader->loopEnd = frames;
  }
  reader->loopsLeft = desc.loop ? desc.loopCount : 0;
  // The first quarter second is read here, so the voice never starts on an empty ring.
  reader->Fill(reader->capacity / 4);

  Mixer& mixer = State();
  VoiceId id;
  {
    std::lock_guard lock(mixer.mutex);
    Voice* voice = TakeVoice(mixer, id);
    if (!voice) return {};
    voice->channels = stream->Channels();
    voice->rate = stream->SampleRate();
    voice->reader = reader;
    StartVoice(mixer, *voice, desc);
    if (mixer.gameTimed) StartGamePlayhead(*voice, stream->FrameCount());
  }
  mixer.readers.Add(std::move(reader));
  return id;
}

// ---------------------------------------------------------------------------------------------------------------------
// Feeds

struct Feed::Ring {
  std::shared_ptr<StreamReader> reader;
};

std::shared_ptr<Feed> Feed::Create(uint32_t channels, uint32_t sampleRate, double seconds) {
  if (channels == 0 || channels > kMaxChannels || sampleRate == 0 || seconds <= 0.0) return nullptr;
  auto feed = std::make_shared<Feed>();
  feed->channels_ = channels;
  feed->sampleRate_ = sampleRate;
  feed->ring_ = std::make_shared<Ring>();
  auto reader = std::make_shared<StreamReader>();
  reader->channels = channels;
  reader->capacity = std::max<uint32_t>(4096, static_cast<uint32_t>(sampleRate * seconds));
  reader->ring.assign(static_cast<size_t>(reader->capacity) * channels, 0);
  feed->ring_->reader = std::move(reader);
  return feed;
}

uint32_t Feed::Room() const {
  const StreamReader& reader = *ring_->reader;
  return static_cast<uint32_t>(reader.capacity - (reader.written.load(std::memory_order_relaxed) - reader.consumed.load(std::memory_order_acquire)));
}

uint32_t Feed::Write(std::span<const int16_t> samples) {
  StreamReader& reader = *ring_->reader;
  if (reader.finished.load(std::memory_order_relaxed)) return 0;
  const uint32_t count = std::min<uint32_t>(Room(), static_cast<uint32_t>(samples.size() / channels_));
  const uint64_t at = reader.written.load(std::memory_order_relaxed);
  for (uint32_t f = 0; f < count; ++f) {
    const size_t slot = static_cast<size_t>((at + f) % reader.capacity) * channels_;
    std::memcpy(&reader.ring[slot], &samples[static_cast<size_t>(f) * channels_], channels_ * sizeof(int16_t));
  }
  reader.written.store(at + count, std::memory_order_release);
  return count;
}

void Feed::Finish() {
  ring_->reader->finished.store(true, std::memory_order_release);
}

uint64_t Feed::FramesPlayed() const {
  return ring_->reader->consumed.load(std::memory_order_acquire);
}

VoiceId Play(FeedRef feed, const PlayDesc& desc) {
  if (!feed) return {};
  PlayDesc once = desc;
  once.loop = false;
  Mixer& mixer = State();
  std::lock_guard lock(mixer.mutex);
  VoiceId id;
  Voice* voice = TakeVoice(mixer, id);
  if (!voice) return {};
  voice->channels = feed->Channels();
  voice->rate = feed->SampleRate();
  voice->reader = feed->ring()->reader;
  StartVoice(mixer, *voice, once);
  return id;
}

void Stop(VoiceId voice) {
  WithVoice(voice, Finish);
}

void StopCategory(uint8_t category) {
  Mixer& mixer = State();
  std::lock_guard lock(mixer.mutex);
  for (Voice& voice : mixer.voices) {
    if (voice.state != VoiceState::kFree && voice.desc.category == category % kCategoryCount) Finish(voice);
  }
}

void StopAll() {
  Mixer& mixer = State();
  std::lock_guard lock(mixer.mutex);
  for (Voice& voice : mixer.voices) {
    if (voice.state != VoiceState::kFree) Finish(voice);
  }
}

bool IsPlaying(VoiceId voice) {
  Mixer& mixer = State();
  std::lock_guard lock(mixer.mutex);
  return FindForGame(mixer, voice) != nullptr;
}

void SetVolume(VoiceId voice, float volume) {
  WithVoice(voice, [&](Voice& v) { v.desc.volume = std::max(volume, 0.0f); });
}

void SetPan(VoiceId voice, float pan) {
  WithVoice(voice, [&](Voice& v) { v.desc.pan = std::clamp(pan, -1.0f, 1.0f); });
}

void SetPitch(VoiceId voice, float pitch) {
  WithVoice(voice, [&](Voice& v) { v.desc.pitch = pitch; });
}

void SetPaused(VoiceId voice, bool paused) {
  WithVoice(voice, [&](Voice& v) { v.desc.paused = paused; });
}

void SetLoop(VoiceId voice, bool loop, uint32_t loopStart, uint32_t loopEnd) {
  WithVoice(voice, [&](Voice& v) {
    v.desc.loop = loop;
    v.desc.loopStart = loopStart;
    v.desc.loopEnd = loopEnd;
    if (loop && v.loopsLeft == 0) v.loopsLeft = kLoopInfinite;
    v.game.loop = loop;
    v.game.loopStart = loopStart;
    v.game.loopEnd = loopEnd;
    if (loop && v.game.loopsLeft == 0) v.game.loopsLeft = kLoopInfinite;
  });
}

void BreakLoop(VoiceId voice) {
  WithVoice(voice, [](Voice& v) {
    v.breakLoop = true;
    v.game.breakLoop = true;
    if (v.reader) v.reader->breakLoop.store(true, std::memory_order_relaxed);
  });
}

uint32_t LoopsDone(VoiceId voice) {
  uint32_t loops = 0;
  WithVoice(voice, [&](Voice& v) {
    if (v.game.on) {
      loops = v.game.loopsDone;
    } else {
      loops = v.reader ? v.reader->loopsDone.load(std::memory_order_relaxed) : v.loopsDone;
    }
  });
  return loops;
}

uint32_t PlaybackFrame(VoiceId voice) {
  uint32_t frame = 0;
  WithVoice(voice, [&](Voice& v) { frame = static_cast<uint32_t>(v.game.on ? v.game.position : v.position); });
  return frame;
}

void SetSends(VoiceId voice, std::span<const Send> sends) {
  WithVoice(voice, [&](Voice& v) {
    AssignSends(v.sends, v.sendCount, sends);
    v.panned = sends.empty();
  });
}

bool QueueNext(VoiceId voice, SoundRef sound, uint32_t loopStart, uint32_t loopEnd, uint32_t loopCount, bool loop) {
  if (!sound) return false;
  bool queued = false;
  WithVoice(voice, [&](Voice& v) {
    if (v.reader || sound->Channels() != v.channels) return;
    const Queued next{std::move(sound), loop, loopStart, loopEnd, loopCount};
    // On game time the game's playhead decides; the mixer takes the sound too unless it is past wanting one.
    const bool mixerTakes = v.state == VoiceState::kPlaying && !v.hasNext;
    if (v.game.on) {
      if (v.game.hasNext) return;
      v.game.next = next;
      v.game.hasNext = true;
      queued = true;
    } else {
      queued = mixerTakes;
    }
    if (mixerTakes) {
      v.next = next;
      v.hasNext = true;
    }
  });
  return queued;
}

uint32_t SoundsStarted(VoiceId voice) {
  uint32_t count = 0;
  WithVoice(voice, [&](Voice& v) { count = v.game.on ? v.game.soundsStarted : v.soundsStarted; });
  return count;
}

bool HasQueued(VoiceId voice) {
  bool queued = false;
  WithVoice(voice, [&](Voice& v) { queued = v.game.on ? v.game.hasNext : v.hasNext; });
  return queued;
}

void SetCategoryVolume(uint8_t category, float volume) {
  Mixer& mixer = State();
  std::lock_guard lock(mixer.mutex);
  mixer.categoryVolume[category % kCategoryCount] = std::max(volume, 0.0f);
}

float CategoryVolume(uint8_t category) {
  Mixer& mixer = State();
  std::lock_guard lock(mixer.mutex);
  return mixer.categoryVolume[category % kCategoryCount];
}

void SetMasterVolume(float volume) {
  Mixer& mixer = State();
  std::lock_guard lock(mixer.mutex);
  mixer.masterVolume = std::max(volume, 0.0f);
}

float MasterVolume() {
  Mixer& mixer = State();
  std::lock_guard lock(mixer.mutex);
  return mixer.masterVolume;
}

// ---------------------------------------------------------------------------------------------------------------------
// Buses

BusId MasterBus() {
  const Mixer& mixer = State();
  return IdOf(mixer, kMasterIndex);
}

BusId CreateBus(uint32_t channels) {
  if (channels < 1 || channels > kMaxChannels) return {};
  Mixer& mixer = State();
  std::lock_guard lock(mixer.mutex);
  for (uint32_t index = 1; index < kMaxBuses; ++index) {
    Bus& bus = mixer.buses[index];
    if (bus.live) continue;
    bus = {};
    bus.live = true;
    bus.generation = mixer.NextGeneration();
    bus.channels = channels;
    bus.buffer.assign(static_cast<size_t>(kMixBlockFrames) * channels, 0.0f);
    bus.sends[0] = {};
    bus.sends[0].send = Send::Identity(IdOf(mixer, kMasterIndex), channels, kOutputChannels);
    bus.sendCount = 1;
    mixer.orderDirty = true;
    return IdOf(mixer, index);
  }
  LogWarn("audio: all {} buses are in use", kMaxBuses);
  return {};
}

void DestroyBus(BusId id) {
  if (id.index == kMasterIndex) return;
  // The effects are let go of outside the lock, and before the allocator their memory came from.
  std::shared_ptr<EffectAllocator> allocator;
  std::vector<std::shared_ptr<BusEffect>> effects;
  {
    Mixer& mixer = State();
    std::lock_guard lock(mixer.mutex);
    Bus* bus = FindBus(mixer, id);
    if (!bus) return;
    effects = std::move(bus->effects);
    allocator = std::move(bus->allocator);
    bus->effectOn.clear();
    bus->live = false;
    mixer.orderDirty = true;
  }
}

uint32_t BusChannels(BusId id) {
  uint32_t channels = 0;
  WithBus(id, [&](Bus& bus) { channels = bus.channels; });
  return channels;
}

void SetBusVolume(BusId id, float volume) {
  WithBus(id, [&](Bus& bus) { bus.volume = std::max(volume, 0.0f); });
}

void SetBusSends(BusId id, std::span<const Send> sends) {
  if (id.index == kMasterIndex) return;
  Mixer& mixer = State();
  std::lock_guard lock(mixer.mutex);
  if (Bus* bus = FindBus(mixer, id)) {
    AssignSends(bus->sends, bus->sendCount, sends);
    mixer.orderDirty = true;
  }
}

void SetBusEffects(BusId id, std::vector<std::shared_ptr<BusEffect>> effects) {
  WithBus(id, [&](Bus& bus) {
    std::swap(bus.effects, effects);
    bus.effectOn.assign(bus.effects.size(), 1);
  });
}

bool BusIdle(BusId id) {
  Mixer& mixer = State();
  std::lock_guard lock(mixer.mutex);
  for (const Voice& voice : mixer.voices) {
    if (voice.state != VoiceState::kPlaying) continue;
    for (uint32_t s = 0; s < voice.sendCount; ++s) {
      if (voice.sends[s].send.bus.index == id.index && voice.sends[s].send.bus.generation == id.generation) return false;
    }
  }
  for (const Bus& bus : mixer.buses) {
    if (!bus.live) continue;
    for (uint32_t s = 0; s < bus.sendCount; ++s) {
      if (bus.sends[s].send.bus.index == id.index && bus.sends[s].send.bus.generation == id.generation) return false;
    }
  }
  return true;
}

MixerLock::MixerLock() { State().mutex.lock(); }
MixerLock::~MixerLock() { State().mutex.unlock(); }

// ---------------------------------------------------------------------------------------------------------------------
// Effects by type

void* EffectAllocate(EffectAllocator* allocator, uint32_t bytes) {
  return allocator != nullptr ? allocator->Allocate(bytes) : nullptr;
}

uint8_t RegisterEffectType(const EffectType& type) {
  if (!type.create) return kNoEffectType;
  Mixer& mixer = State();
  std::lock_guard lock(mixer.mutex);
  for (uint32_t id = 0; id < kMaxEffectTypes; ++id) {
    if (mixer.effectTypes[id].create) continue;
    mixer.effectTypes[id] = type;
    return static_cast<uint8_t>(id);
  }
  LogWarn("audio: all {} effect types are registered", kMaxEffectTypes);
  return kNoEffectType;
}

void UnregisterEffectType(uint8_t id) {
  if (id >= kMaxEffectTypes) return;
  Mixer& mixer = State();
  std::lock_guard lock(mixer.mutex);
  mixer.effectTypes[id] = {};
}

EffectType BuiltinEffectType(BuiltinEffect effect) {
  if (effect == BuiltinEffect::kReverb) return {BuiltinSize<ReverbEffect>, BuiltinCreate<ReverbEffect>};
  return {BuiltinSize<PassEffect>, BuiltinCreate<PassEffect>};
}

int32_t CreateBusEffect(BusId id, const void* init, std::shared_ptr<BusEffect>* effect) {
  effect->reset();
  if (init == nullptr) return kEffectFailed;
  const uint8_t type = *static_cast<const uint8_t*>(init);
  EffectCreateFunc create = nullptr;
  EffectAllocator* allocator = nullptr;
  {
    Mixer& mixer = State();
    std::lock_guard lock(mixer.mutex);
    Bus* bus = FindBus(mixer, id);
    if (!bus || type >= kMaxEffectTypes || !mixer.effectTypes[type].create) return kEffectFailed;
    create = mixer.effectTypes[type].create;
    if (!bus->allocator) bus->allocator = std::make_shared<EffectAllocator>();
    allocator = bus->allocator.get();
  }
  // The type's own create runs without the lock: an effect may take MixerLock while it starts.
  return create(init, allocator, effect);
}

int32_t GetBusEffectEnabled(BusId id, uint8_t effect, bool* enabled) {
  int32_t status = kEffectFailed;
  WithBus(id, [&](Bus& bus) {
    if (effect >= bus.effects.size()) return;
    *enabled = effect >= bus.effectOn.size() || bus.effectOn[effect] != 0;
    status = kEffectOk;
  });
  return status;
}

int32_t SetBusEffectEnabled(BusId id, uint8_t effect, bool enabled) {
  int32_t status = kEffectFailed;
  WithBus(id, [&](Bus& bus) {
    if (effect >= bus.effects.size()) return;
    bus.effectOn.resize(bus.effects.size(), 1);
    bus.effectOn[effect] = enabled ? 1 : 0;
    status = kEffectOk;
  });
  return status;
}

namespace {

// The effect at place `effect` of a bus's chain that has parameters, held so it can be called without the lock.
std::shared_ptr<ParamBusEffect> ParamEffect(BusId id, uint8_t effect) {
  std::shared_ptr<BusEffect> found;
  WithBus(id, [&](Bus& bus) {
    if (effect < bus.effects.size()) found = bus.effects[effect];
  });
  return std::dynamic_pointer_cast<ParamBusEffect>(found);
}

}  // namespace

int32_t SetBusEffectParam(BusId id, uint8_t effect, uint8_t param, const EffectParam& value) {
  const std::shared_ptr<ParamBusEffect> target = ParamEffect(id, effect);
  return target ? target->SetParam(param, value) : kEffectFailed;
}

int32_t GetBusEffectParam(BusId id, uint8_t effect, uint8_t param, EffectParam* value) {
  const std::shared_ptr<ParamBusEffect> target = ParamEffect(id, effect);
  return target ? target->GetParam(param, value) : kEffectFailed;
}

// ---------------------------------------------------------------------------------------------------------------------
// The mixer as fwaudio starts it

int32_t StartMixer(const MixerStart& start) {
  for (const EffectTableEntry& entry : start.effects) {
    if (!entry.type.create || entry.id >= kMaxEffectTypes) return kEffectFailed;
  }
  Mixer& mixer = State();
  std::lock_guard lock(mixer.mutex);
  for (const EffectTableEntry& entry : start.effects) {
    mixer.effectTypes[entry.id] = entry.type;
    mixer.startedTypes.push_back(entry.id);
  }
  LogInfo("audio: the mixer started with {} effect types, {} submix stages, voices of up to {} channels", start.effects.size(), start.submixStages, start.maxVoiceChannels);
  return kEffectOk;
}

void StopMixer() {
  StopAll();
  for (uint32_t index = 1; index < kMaxBuses; ++index) {
    BusId id;
    {
      Mixer& mixer = State();
      std::lock_guard lock(mixer.mutex);
      if (!mixer.buses[index].live) continue;
      id = IdOf(mixer, index);
    }
    DestroyBus(id);
  }
  SetBusEffects(MasterBus(), {});
  Mixer& mixer = State();
  std::lock_guard lock(mixer.mutex);
  for (const uint8_t id : mixer.startedTypes) mixer.effectTypes[id] = {};
  mixer.startedTypes.clear();
}

int32_t GetSpeakerConfig(uint32_t* config) {
  SDL_AudioSpec spec{};
  int frames = 0;
  const bool known = SDL_WasInit(SDL_INIT_AUDIO) != 0 && SDL_GetAudioDeviceFormat(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, &frames);
  *config = kSpeakerAnalogSurround | (known && spec.channels >= static_cast<int>(kOutputChannels) ? kSpeakerDigitalDolby : 0);
  return 0;
}

void QueryVoiceCounters(VoiceCounters* counters) {
  Mixer& mixer = State();
  std::lock_guard lock(mixer.mutex);
  *counters = {};
  for (const Voice& voice : mixer.voices) {
    if (voice.state == VoiceState::kPlaying) ++counters->source;
  }
  for (uint32_t index = 1; index < kMaxBuses; ++index) {
    if (mixer.buses[index].live) ++counters->submix;
  }
  counters->pcm = counters->source;
  counters->total = counters->source + counters->submix;
}

void QueryDriverPerformance(DriverPerformance* performance) {
  Mixer& mixer = State();
  std::lock_guard lock(mixer.mutex);
  const BlockTimes& times = mixer.times;
  performance->ticksMin = times.min;
  performance->ticksMax = times.max;
  performance->ticksAverage = times.blocks ? times.total / times.blocks : 0;
  performance->ticks = times.total;
  performance->ticksPerSecond = static_cast<uint64_t>(std::chrono::steady_clock::period::den / std::chrono::steady_clock::period::num);
  performance->frames = times.frames / kEffectFrameLength;
}

// ---------------------------------------------------------------------------------------------------------------------
// 3D hooks and the frame's update

void SetVoicePosition(VoiceId voice, const Vec3& position) {
  WithVoice(voice, [&](Voice& v) {
    v.positioned = true;
    v.worldPosition = position;
  });
}

void ClearVoicePosition(VoiceId voice) {
  WithVoice(voice, [](Voice& v) {
    v.positioned = false;
    v.spatial = {};
  });
}

void SetListener(const Listener& listener) {
  Mixer& mixer = State();
  std::lock_guard lock(mixer.mutex);
  mixer.listener = listener;
}

void SetSpatializer(Spatializer spatializer, void* user) {
  Mixer& mixer = State();
  std::lock_guard lock(mixer.mutex);
  mixer.spatializer = spatializer;
  mixer.spatializerUser = user;
}

// The mixer's output since the last line, logged every levelLogSeconds seconds (AudioOptions).
void LogLevelsWhenDue(Mixer& mixer) {
  if (mixer.levelLogSeconds == 0) return;
  const uint64_t now = SDL_GetTicks();
  if (mixer.nextLevelLog == 0) mixer.nextLevelLog = now + uint64_t(mixer.levelLogSeconds) * 1000;
  if (now < mixer.nextLevelLog) return;
  mixer.nextLevelLog = now + uint64_t(mixer.levelLogSeconds) * 1000;
  OutputLevels levels;
  uint32_t playing = 0;
  {
    std::lock_guard lock(mixer.mutex);
    levels = std::exchange(mixer.levels, {});
    playing = static_cast<uint32_t>(std::count_if(mixer.voices.begin(), mixer.voices.end(), [](const Voice& v) { return v.state == VoiceState::kPlaying; }));
  }
  const auto decibels = [](float peak) { return peak > 0.0f ? 20.0f * std::log10(peak) : -999.0f; };
  LogInfo("audio: {} frames mixed, {} streamed, {} voices playing, peak front left {:.1f} dB, front right {:.1f} dB", levels.frames, levels.streamedFrames, playing, decibels(levels.peak[kFrontLeft]), decibels(levels.peak[kFrontRight]));
}

void Update() {
  Mixer& mixer = State();
  LogLevelsWhenDue(mixer);
  // Sounds and streams are let go of here, on the game's thread, so the audio thread never frees one.
  std::vector<SoundRef> released;
  std::vector<std::shared_ptr<StreamReader>> closed;
  struct Positioned {
    uint32_t index;
    uint32_t generation;
    Vec3 position;
    Spatial spatial;
  };
  std::vector<Positioned> positioned;
  Spatializer spatializer = nullptr;
  void* spatializerUser = nullptr;
  Listener listener;
  {
    std::lock_guard lock(mixer.mutex);
    for (uint32_t index = 0; index < kMaxVoices; ++index) {
      Voice& voice = mixer.voices[index];
      if (voice.state == VoiceState::kFinished && (!voice.game.on || voice.game.finished)) {
        released.push_back(std::move(voice.sound));
        released.push_back(std::move(voice.next.sound));
        released.push_back(std::move(voice.game.sound));
        released.push_back(std::move(voice.game.next.sound));
        if (voice.reader) {
          voice.reader->closed.store(true, std::memory_order_release);
          closed.push_back(std::move(voice.reader));
        }
        voice.state = VoiceState::kFree;
      } else if (voice.state == VoiceState::kPlaying && voice.positioned) {
        positioned.push_back({index, voice.generation, voice.worldPosition, {}});
      }
    }
    spatializer = mixer.spatializer;
    spatializerUser = mixer.spatializerUser;
    listener = mixer.listener;
  }
  // The spatializer runs without the lock, so it may call back into audio.
  for (Positioned& item : positioned) {
    if (spatializer) item.spatial = spatializer(item.position, listener, spatializerUser);
  }
  std::lock_guard lock(mixer.mutex);
  for (const Positioned& item : positioned) {
    if (Voice* voice = Find(mixer, {item.index, item.generation})) voice->spatial = item.spatial;
  }
}

void SetGameTimed(bool on) {
  Mixer& mixer = State();
  std::lock_guard lock(mixer.mutex);
  mixer.gameTimed = on;
  mixer.gameTimeRemainder = 0;
  for (Voice& voice : mixer.voices) {
    const bool feed = voice.reader && !voice.reader->stream;
    if (!on || voice.state == VoiceState::kFree || feed) {
      voice.game.on = false;
      continue;
    }
    // A voice the boot left playing goes on from where the mixer has it.
    StartGamePlayhead(voice, voice.reader ? voice.reader->stream->FrameCount() : voice.sound->FrameCount());
    voice.game.finished = voice.state != VoiceState::kPlaying;
    voice.game.position = voice.position;
    voice.game.delay = voice.delay;
    voice.game.loopsLeft = voice.loopsLeft;
    voice.game.breakLoop = voice.breakLoop;
    voice.game.next = voice.next;
    voice.game.hasNext = voice.hasNext;
    voice.game.soundsStarted = voice.soundsStarted;
  }
}

void AdvanceGameTime(uint64_t nanoseconds) {
  Mixer& mixer = State();
  std::lock_guard lock(mixer.mutex);
  if (!mixer.gameTimed) return;
  const uint64_t scaled = nanoseconds * mixer.rate + mixer.gameTimeRemainder;
  const uint64_t frames = scaled / kNanosecondsPerSecond;
  mixer.gameTimeRemainder = scaled % kNanosecondsPerSecond;
  for (Voice& voice : mixer.voices) {
    if (voice.state == VoiceState::kFree || !voice.game.on || voice.game.finished) continue;
    AdvanceGamePlayhead(mixer, voice, frames);
    // Done for the game, done for the mixer too: a voice's slot is in use exactly as long on every run.
    if (voice.game.finished) voice.state = VoiceState::kFinished;
  }
}

OutputLevels TakeOutputLevels() {
  Mixer& mixer = State();
  std::lock_guard lock(mixer.mutex);
  return std::exchange(mixer.levels, {});
}

uint32_t ActiveVoiceCount() {
  Mixer& mixer = State();
  std::lock_guard lock(mixer.mutex);
  return static_cast<uint32_t>(std::count_if(mixer.voices.begin(), mixer.voices.end(), [](const Voice& v) { return v.state == VoiceState::kPlaying; }));
}

}  // namespace detip::native::platform::audio

namespace detip::native::platform::detail {

void AudioShutdown() {
  audio::Mixer& mixer = audio::State();
  if (mixer.stream) SDL_DestroyAudioStream(mixer.stream);
  mixer.stream = nullptr;
  mixer.offline = false;
  std::lock_guard lock(mixer.mutex);
  for (audio::Voice& voice : mixer.voices) {
    if (voice.reader) voice.reader->closed.store(true, std::memory_order_release);
    voice = {};
  }
}

}  // namespace detip::native::platform::detail
