#include "cue/cue_engine.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>
#include <random>
#include <unordered_set>

#include "cue/cue_wave_reader.h"
#include "cue/cue_xact.h"
#include "platform/platform_log.h"

namespace detip::native::cue {

namespace {

namespace mixer = platform::audio;

constexpr uint16_t kNoPick = 0xFFFF;
constexpr uint32_t kMaxInstances = 512;
constexpr float kInvSqrt2 = 0.70710678f;
constexpr double kCentiDegreesToRadians = 0.000174533;

// A loaded wave bank: its entries' waves, a null one for an entry the install lacks.
struct LoadedBank {
  bool loaded = false;
  std::vector<std::shared_ptr<BankWave>> waves;  // an in memory bank's
  std::vector<mixer::StreamRef> streams;         // a streaming bank's, opened as they first play
};

// One track of a playing cue.
struct TrackState {
  const Track* track = nullptr;
  const PlayEvent* event = nullptr;
  uint32_t trackIndex = 0;
  WaveChoice wave;            // the wave playing (the last one picked)
  mixer::VoiceId voice;
  bool started = false;
  bool done = false;
  double startMs = 0.0;       // when its event starts, for AttackTime
  double stopMs = -1.0;       // when a stop with release was asked for, for ReleaseTime
  bool releaseEnvelope = false;
  float variationCents = 0.0f;
  bool variationVolume = false;
  float variationGain = 1.0f;  // replaces the track's volume when variationVolume
  uint32_t passesLeft = 0;     // a new wave on each loop: waves still to queue (kLoopInfinite forever)
  uint32_t soundsSeen = 1;
  uint32_t loopsSeen = 0;
  float speakerAngle = 0.0f;   // radians, for a wave placed by its speaker position
};

struct Instance {
  bool live = false;
  uint32_t generation = 0;
  CueRef ref;
  uint32_t state = 0;
  int32_t sound = -1;
  int32_t variation = -1;
  std::vector<float> variables;  // every variable's value; the per cue ones are this cue's
  std::vector<TrackState> tracks;
  std::vector<mixer::BusId> outputs;  // SetOutputs: channel to channel
  std::vector<mixer::Send> sends;     // SetOutputSends: through channel maps
  uint32_t notifications = 0;         // the types registered for this cue alone, a bit each
  double playMs = 0.0;
  bool counted = false;  // counted against its cue's instance limit
  uint32_t instanceDurationMs = 0;
  bool instanceForever = false;
  bool instanceExact = true;
};

// A sound bank's variation state: the last pick of each cue table and of each track's event, kept while the project is
// open and shared by every instance (XACT keeps it in the loaded bank's bytes).
struct BankState {
  std::vector<uint16_t> cueLast;
  std::vector<std::vector<uint16_t>> eventLast;  // [sound][track]
  std::vector<uint32_t> active;                  // per cue: instances playing, for the instance limit
};

}  // namespace

struct Engine::Impl {
  EngineOptions options;
  Project project;
  std::vector<LoadedBank> banks;
  WaveReader waveReader;
  mutable std::vector<std::optional<InstalledWaveBank>> installed;  // each bank's json, read when first needed
  std::vector<BankState> bankState;
  std::vector<Instance> instances;
  uint32_t nextGeneration = 1;
  std::vector<float> categoryVolume;  // the runtime volumes, over the static ones
  std::vector<float> globals;
  std::vector<float> chainGain;       // each category's gain down its chain, this DoWork
  std::mt19937 random;
  std::vector<Notification> pending;
  uint32_t notifications = 0;  // the types registered for every cue, a bit each
  std::function<void(const Notification&)> callback;
  std::chrono::steady_clock::time_point started = std::chrono::steady_clock::now();

  double Now() const {
    if (options.clockMs) return options.clockMs();
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
  }

  uint32_t RandomInt(uint32_t low, uint32_t high) {
    if (high <= low) return low;
    return std::uniform_int_distribution<uint32_t>(low, high)(random);
  }

  int32_t RandomSigned(int32_t low, int32_t high) {
    if (high <= low) return low;
    return std::uniform_int_distribution<int32_t>(low, high)(random);
  }

  const InstalledWaveBank* Installed(uint32_t bank) const {
    if (bank >= installed.size()) return nullptr;
    if (!installed[bank]) {
      std::string why;
      std::optional<InstalledWaveBank> read = cue::LoadWaveBank(project, project.waveBanks[bank], options.language, &why, options.readFile);
      if (!read) {
        platform::LogWarn("cue: wave bank {}: {}", project.waveBanks[bank].name, why);
        read = InstalledWaveBank{true, {}};
      }
      installed[bank] = std::move(read);
    }
    return &*installed[bank];
  }

  const WaveEntry* Entry(const SoundBank& soundBank, const WaveChoice& wave) const {
    if (wave.bank >= soundBank.waveBanks.size()) return nullptr;
    const InstalledWaveBank* bank = Installed(soundBank.waveBanks[wave.bank]);
    if (!bank || bank->missing || wave.entry >= bank->entries.size() || bank->entries[wave.entry].missing) return nullptr;
    return &bank->entries[wave.entry];
  }

  Instance* Find(CueId id) {
    if (!id || id.index >= instances.size()) return nullptr;
    Instance& instance = instances[id.index];
    return instance.live && instance.generation == id.generation ? &instance : nullptr;
  }

  const Instance* Find(CueId id) const { return const_cast<Impl*>(this)->Find(id); }

  static uint32_t Bit(NotificationType type) { return 1u << (static_cast<uint32_t>(type) & 31u); }

  // A notification queued when it was asked for, for every cue or for this one.
  void Notify(NotificationType type, CueId cue, CueRef ref, uint32_t waveBank = 0) {
    const Instance* instance = Find(cue);
    const uint32_t wanted = notifications | (instance ? instance->notifications : 0u);
    if (wanted & Bit(type)) pending.push_back({type, cue, ref, waveBank, 0});
  }

  // XACT's weighted pick (PickRandomIndex): each entry weighs its max byte plus one; a number from 1 to the total is
  // matched walking from the last entry down.
  template <typename WeightOf>
  uint16_t PickWeighted(uint32_t count, WeightOf weightOf) {
    uint32_t total = 0;
    for (uint32_t i = 0; i < count; ++i) total += weightOf(i);
    const uint32_t r = RandomInt(1, std::max<uint32_t>(total, 1));
    uint32_t sum = 0;
    for (uint32_t i = count; i-- > 0;) {
      sum += weightOf(i);
      if (sum >= r) return static_cast<uint16_t>(i);
    }
    return 0;
  }

  // XACT's SelectVariation over `count` entries, keeping the last pick in `last`.
  template <typename WeightOf>
  uint16_t Select(VariationMode mode, uint32_t count, uint16_t& last, WeightOf weightOf) {
    if (count <= 1) {
      last = 0;
      return 0;
    }
    uint16_t pick = 0;
    switch (mode) {
      case VariationMode::kOrdered:
        pick = last == kNoPick ? 0 : static_cast<uint16_t>((last + 1u) % count);
        break;
      case VariationMode::kOrderedFromRandom:
        pick = last == kNoPick ? PickWeighted(count, weightOf) : static_cast<uint16_t>((last + 1u) % count);
        break;
      case VariationMode::kRandom:
        pick = PickWeighted(count, weightOf);
        break;
      case VariationMode::kRandomNoImmediateRepeat:
      case VariationMode::kShuffle:
        // Shuffle reshuffles whenever it wraps; no wave or cue of this game uses it, so it draws as no repeat does.
        do pick = PickWeighted(count, weightOf);
        while (pick == last);
        break;
    }
    last = pick;
    return pick;
  }

  WaveChoice PickWave(BankState& state, uint32_t sound, uint32_t track, const PlayEvent& event) {
    if (!event.hasVariation || event.waves.size() <= 1) return event.waves.front();
    uint16_t& last = state.eventLast[sound][track];
    const uint16_t pick = Select(event.mode, static_cast<uint32_t>(event.waves.size()), last, [&](uint32_t i) { return event.waves[i].weightMax + 1u; });
    return event.waves[pick];
  }

  // The random pitch and volume of an event (CEvent::SetPitchAndVolumeVariation), drawn at play and again on a loop
  // when the event says so.
  void DrawEffect(TrackState& t, const Track& track, bool loop) {
    if (!t.event->effect) return;
    const EffectVariation& v = *t.event->effect;
    if (v.PitchOn() && (!loop || v.PitchEachLoop())) {
      const float drawn = static_cast<float>(RandomSigned(v.pitchMin, v.pitchMax));
      switch (v.PitchOperation()) {
        case 0: t.variationCents = drawn; break;
        case 1: t.variationCents += drawn; break;
        case 2: t.variationCents -= drawn; break;
        default: t.variationCents = t.variationCents * drawn * 0.01f; break;
      }
      t.variationCents = ClampCents(t.variationCents);
    }
    if (v.VolumeOn() && (!loop || v.VolumeEachLoop())) {
      const int32_t drawn = VolumeMillibels(static_cast<uint8_t>(RandomInt(v.volumeMin, v.volumeMax)));
      const int32_t current = GainMillibels(t.variationVolume ? t.variationGain : TrackGain(track));
      int32_t millibels = drawn;
      switch (v.VolumeOperation()) {
        case 0: millibels = drawn; break;
        case 1: millibels = current + drawn; break;
        case 2: millibels = current - drawn; break;
        default: millibels = static_cast<int32_t>(static_cast<float>(drawn) * static_cast<float>(current) * 0.01f); break;
      }
      t.variationVolume = true;
      t.variationGain = MillibelsGain(millibels);
    }
  }

  static float TrackGain(const Track& track) { return track.unitVolume ? 1.0f : VolumeGain(track.volume); }

  // A curve's value at x (CRPC::Calculate): the first y before its start, the last after its end (`pastEnd`), between
  // points by the left point's shape. Only linear segments occur in this game; the eased shapes (1 and 2, a Bezier
  // ease whose control points the runtime keeps elsewhere) are taken as linear and the sine shape (3) as a cosine
  // ease.
  static float Evaluate(const RpcCurve& curve, float x, bool& pastEnd) {
    pastEnd = false;
    const std::vector<CurvePoint>& p = curve.points;
    if (p.empty()) return 0.0f;
    if (x <= p.front().x) return p.front().y;
    if (x >= p.back().x) {
      pastEnd = true;
      return p.back().y;
    }
    for (size_t i = 0; i + 1 < p.size(); ++i) {
      if (x >= p[i + 1].x) continue;
      const float span = p[i + 1].x - p[i].x;
      float t = span > 0.0f ? (x - p[i].x) / span : 1.0f;
      if (p[i].shape == 3) t = 0.5f - 0.5f * std::cos(t * std::numbers::pi_v<float>);
      return p[i].y + (p[i + 1].y - p[i].y) * t;
    }
    return p.back().y;
  }

  float VariableValue(const Instance& instance, const TrackState* track, uint16_t variable, double now) const {
    if (variable == kVariableAttackTime && track) return static_cast<float>(std::max(0.0, now - track->startMs));
    if (variable == kVariableReleaseTime && track) return track->stopMs < 0.0 ? 0.0f : static_cast<float>(std::max(0.0, now - track->stopMs));
    if (variable >= project.variables.size()) return 0.0f;
    return project.variables[variable].perCue ? instance.variables[variable] : globals[variable];
  }

  // The RPC volume (a gain) and pitch (cents) of a list of curves; `releaseEnded` when a release curve on volume is
  // past its end.
  void ApplyCurves(const std::vector<uint16_t>& curves, const Instance& instance, const TrackState* track, double now, float& gain, float& cents, bool& releaseEnded) const {
    for (const uint16_t index : curves) {
      if (index >= project.curves.size()) continue;
      const RpcCurve& curve = project.curves[index];
      bool pastEnd = false;
      const float y = Evaluate(curve, VariableValue(instance, track, curve.variable, now), pastEnd);
      if (curve.parameter == kParameterVolume) {
        gain *= MillibelsGain(static_cast<int32_t>(y));
        if (pastEnd && curve.variable == kVariableReleaseTime && track && track->stopMs >= 0.0) releaseEnded = true;
      } else if (curve.parameter == kParameterPitch) {
        cents += ClampCents(y);
      }
    }
    gain = std::max(gain, 0.0f);
  }

  void UpdateChainGains() {
    chainGain.assign(project.categories.size(), 1.0f);
    for (size_t c = 0; c < project.categories.size(); ++c) {
      float gain = 1.0f;
      int32_t at = static_cast<int32_t>(c);
      for (int depth = 0; at >= 0 && depth < 64; ++depth) {
        gain *= VolumeGain(project.categories[at].volume) * categoryVolume[at];
        at = project.categories[at].parent;
      }
      chainGain[c] = gain;
    }
  }

  bool InSubtree(uint16_t category, uint16_t root) const {
    int32_t at = category;
    for (int depth = 0; at >= 0 && depth < 64; ++depth) {
      if (at == root) return true;
      at = project.categories[at].parent;
    }
    return false;
  }

  // The voice's gain and pitch ratio now (CTrack::SetVolume and the pitch sum), before the mixer's rate step.
  void TrackLevels(const Instance& instance, const TrackState& t, double now, float& gain, float& ratio, bool& releaseEnded) const {
    const SoundBank& bank = project.soundBanks[instance.ref.soundBank];
    const SoundDef& sound = bank.sounds[instance.sound];
    float soundGain = 1.0f, soundCents = 0.0f, trackRpcGain = 1.0f, trackCents = 0.0f;
    bool unused = false;
    ApplyCurves(sound.rpcs, instance, &t, now, soundGain, soundCents, unused);
    ApplyCurves(t.track->rpcs, instance, &t, now, trackRpcGain, trackCents, releaseEnded);
    const float category = sound.category < chainGain.size() ? chainGain[sound.category] : 1.0f;
    const float trackVolume = t.variationVolume ? t.variationGain : TrackGain(*t.track);
    gain = category * soundGain * VolumeGain(sound.volume) * trackRpcGain * trackVolume;
    const float cents = soundCents + ClampCents(static_cast<float>(sound.pitch)) + trackCents + t.variationCents;
    ratio = CentsRatio(cents);
  }

  // Where a voice of `channels` channels goes: the cue's buses channel to channel, or the master flat (a mono wave
  // equally to the front pair, unless it is placed by its speaker position).
  std::vector<mixer::Send> Sends(const Instance& instance, const TrackState& t, uint32_t channels) const {
    std::vector<mixer::Send> sends;
    for (const mixer::BusId bus : instance.outputs) sends.push_back(mixer::Send::Identity(bus, channels, mixer::BusChannels(bus)));
    for (const mixer::Send& routed : instance.sends) sends.push_back(FitSend(routed, channels));
    if (!sends.empty()) return sends;
    mixer::Send send;
    send.bus = mixer::MasterBus();
    send.inputs = channels;
    send.outputs = mixer::kOutputChannels;
    if (channels == 1) {
      if (t.event->flags & kWaveUseSpeakerPosition) {
        // Placed on the speaker ring at its angle (0 straight ahead, clockwise), between the two nearest speakers.
        constexpr float kSpeakerAngles[4] = {-0.5236f, 0.5236f, 1.9199f, -1.9199f};  // front left, front right, back right, back left
        constexpr uint32_t kSpeakers[4] = {mixer::kFrontLeft, mixer::kFrontRight, mixer::kBackRight, mixer::kBackLeft};
        float angle = std::remainder(t.speakerAngle, 2.0f * std::numbers::pi_v<float>);
        for (uint32_t s = 0; s < 4; ++s) {
          const float from = kSpeakerAngles[s];
          float to = kSpeakerAngles[(s + 1) % 4];
          float a = angle;
          if (to < from) to += 2.0f * std::numbers::pi_v<float>;
          if (a < from) a += 2.0f * std::numbers::pi_v<float>;
          if (a >= from && a <= to) {
            const float share = (a - from) / (to - from);
            send.At(0, kSpeakers[s]) = std::cos(share * std::numbers::pi_v<float> * 0.5f);
            send.At(0, kSpeakers[(s + 1) % 4]) = std::sin(share * std::numbers::pi_v<float> * 0.5f);
            break;
          }
        }
      } else {
        send.At(0, mixer::kFrontLeft) = kInvSqrt2;
        send.At(0, mixer::kFrontRight) = kInvSqrt2;
      }
    } else if (channels == 2) {
      send.At(0, mixer::kFrontLeft) = 1.0f;
      send.At(1, mixer::kFrontRight) = 1.0f;
    } else if (channels == 4) {
      send.At(0, mixer::kFrontLeft) = 1.0f;
      send.At(1, mixer::kFrontRight) = 1.0f;
      send.At(2, mixer::kBackLeft) = 1.0f;
      send.At(3, mixer::kBackRight) = 1.0f;
    } else {
      for (uint32_t c = 0; c < channels && c < mixer::kOutputChannels; ++c) send.At(c, c) = 1.0f;
    }
    sends.push_back(send);
    return sends;
  }

  // A send made for the cue's channels fitted to a wave of `channels`: its rows as they are, the last one repeated for
  // channels past the cue's.
  static mixer::Send FitSend(const mixer::Send& routed, uint32_t channels) {
    if (routed.inputs == channels || routed.inputs == 0) return routed;
    mixer::Send send = routed;
    send.inputs = channels;
    for (uint32_t input = routed.inputs; input < channels && input < mixer::kMaxChannels; ++input) {
      for (uint32_t output = 0; output < mixer::kMaxChannels; ++output) send.At(input, output) = routed.At(routed.inputs - 1, output);
    }
    return send;
  }

  // The cue's voices given their routes again (after SetOutputs or SetOutputSends).
  void Reroute(Instance& instance) {
    const SoundBank& bank = project.soundBanks[instance.ref.soundBank];
    for (TrackState& t : instance.tracks) {
      if (!t.voice) continue;
      if (const WaveEntry* entry = Entry(bank, t.wave)) {
        const std::vector<mixer::Send> sends = Sends(instance, t, entry->channels);
        mixer::SetSends(t.voice, sends);
      }
    }
  }

  mixer::SoundRef SoundOf(const SoundBank& soundBank, const WaveChoice& wave) const {
    if (wave.bank >= soundBank.waveBanks.size()) return nullptr;
    const LoadedBank& bank = banks[soundBank.waveBanks[wave.bank]];
    if (!bank.loaded || wave.entry >= bank.waves.size() || !bank.waves[wave.entry]) return nullptr;
    return bank.waves[wave.entry]->Sound();
  }

  mixer::StreamRef StreamOf(const SoundBank& soundBank, const WaveChoice& wave) {
    if (wave.bank >= soundBank.waveBanks.size()) return nullptr;
    const uint32_t index = soundBank.waveBanks[wave.bank];
    LoadedBank& bank = banks[index];
    if (!bank.loaded || wave.entry >= bank.streams.size()) return nullptr;
    if (!bank.streams[wave.entry]) {
      const WaveEntry* entry = Entry(soundBank, wave);
      if (entry) bank.streams[wave.entry] = mixer::Stream::Open(entry->file);
    }
    return bank.streams[wave.entry];
  }

  // How long a wave plays with `loops` repeats of its region (CEventPlayWave's timing), at `ratio` times its speed.
  static double WaveMs(const WaveEntry& entry, uint32_t loops, double ratio) {
    const uint32_t length = entry.loopLength ? entry.loopLength : entry.frames;
    const double frames = static_cast<double>(entry.frames) + static_cast<double>(loops) * length;
    return frames * 1000.0 / entry.rate / std::max(ratio, 1e-6);
  }

  // Starts one track's voice. False when its wave is not loaded.
  bool StartTrack(Instance& instance, TrackState& t, double now) {
    const SoundBank& soundBank = project.soundBanks[instance.ref.soundBank];
    const WaveEntry* entry = Entry(soundBank, t.wave);
    if (!entry) return false;
    const PlayEvent& event = *t.event;
    const bool streaming = project.waveBanks[soundBank.waveBanks[t.wave.bank]].streaming;
    DrawEffect(t, *t.track, false);
    const uint32_t delayMs = event.timeMs + (event.randomMs ? RandomInt(0, event.randomMs) : 0);
    t.startMs = now + delayMs;
    if (event.flags & kWaveUseSpeakerPosition) t.speakerAngle = static_cast<float>((event.angle + RandomInt(0, event.arc)) * kCentiDegreesToRadians);

    float gain = 1.0f, ratio = 1.0f;
    bool releaseEnded = false;
    TrackLevels(instance, t, now, gain, ratio, releaseEnded);
    mixer::PlayDesc desc;
    desc.volume = gain;
    desc.pitch = ratio;
    desc.startDelayFrames = static_cast<uint32_t>(static_cast<uint64_t>(delayMs) * mixer::MixRate() / 1000);
    desc.sends = Sends(instance, t, entry->channels);
    desc.paused = (instance.state & kStatePaused) != 0;
    const bool newWaveOnLoop = event.newWaveOnLoop && !streaming;
    if (event.loopCount > 0 && !newWaveOnLoop) {
      desc.loop = true;
      desc.loopCount = event.loopCount == kLoopForever ? mixer::kLoopInfinite : event.loopCount;
      desc.loopStart = entry->loopLength ? entry->loopStart : 0;
      desc.loopEnd = entry->loopLength ? entry->loopStart + entry->loopLength : 0;
    }
    t.passesLeft = newWaveOnLoop ? (event.loopCount == kLoopForever ? mixer::kLoopInfinite : event.loopCount) : 0;
    if (streaming) {
      const mixer::StreamRef stream = StreamOf(soundBank, t.wave);
      if (!stream) return false;
      t.voice = mixer::Play(stream, desc);
      // A streamed wave is music or a long ambience: its start is logged, so a run's log shows which cue plays.
      const CueDef& cue = soundBank.cues[instance.ref.cue];
      platform::LogInfo("cue: {} ({}, token {}) streams from wave bank {}", cue.name, soundBank.name, cue.token, project.waveBanks[soundBank.waveBanks[t.wave.bank]].name);
    } else {
      const mixer::SoundRef sound = SoundOf(soundBank, t.wave);
      if (!sound) return false;
      t.voice = mixer::Play(sound, desc);
    }
    t.started = true;
    t.soundsSeen = 1;
    t.loopsSeen = 0;
    QueueNextWave(instance, t);

    // This instance's length, for its properties.
    const uint32_t loops = (event.loopCount == kLoopForever || newWaveOnLoop) ? 0 : event.loopCount;
    if (event.loopCount == kLoopForever) instance.instanceForever = true;
    double ms = delayMs + WaveMs(*entry, loops, ratio);
    if (newWaveOnLoop && event.loopCount != kLoopForever) {
      ms += event.loopCount * WaveMs(*entry, 0, ratio);
      if (event.loopCount > 0) instance.instanceExact = false;
    }
    instance.instanceDurationMs = std::max(instance.instanceDurationMs, static_cast<uint32_t>(ms));
    return static_cast<bool>(t.voice);
  }

  // A new wave on each loop: keeps the next wave queued on the voice while passes remain.
  void QueueNextWave(Instance& instance, TrackState& t) {
    if (t.passesLeft == 0 || !t.voice || mixer::HasQueued(t.voice)) return;
    const SoundBank& soundBank = project.soundBanks[instance.ref.soundBank];
    BankState& state = bankState[instance.ref.soundBank];
    const WaveChoice next = PickWave(state, static_cast<uint32_t>(instance.sound), t.trackIndex, *t.event);
    const mixer::SoundRef sound = SoundOf(soundBank, next);
    if (!sound || !mixer::QueueNext(t.voice, sound, 0, 0, 0, false)) {
      t.passesLeft = 0;
      return;
    }
    t.wave = next;
    if (t.passesLeft != mixer::kLoopInfinite) --t.passesLeft;
  }

  void FinishInstance(Instance& instance, CueId id) {
    for (TrackState& t : instance.tracks) {
      if (t.voice) mixer::Stop(t.voice);
      t.voice = {};
      t.done = true;
    }
    if (instance.counted) {
      BankState& state = bankState[instance.ref.soundBank];
      --state.active[instance.ref.cue];
      instance.counted = false;
    }
    if (!(instance.state & kStateStopped)) {
      instance.state = kStateStopped;
      Notify(NotificationType::kCueStop, id, instance.ref);
    }
  }

  void StopTrack(TrackState& t) {
    if (t.voice) mixer::Stop(t.voice);
    t.voice = {};
    t.done = true;
    t.passesLeft = 0;
  }

  void ReleaseTrack(TrackState& t, double now) {
    if (t.done) return;
    const bool looping = t.event->loopCount > 0;
    if ((t.event->flags & kWaveBreakLoopOnRelease) && looping) {
      if (t.voice) mixer::BreakLoop(t.voice);
      t.passesLeft = 0;
    } else if (t.releaseEnvelope) {
      if (t.stopMs < 0.0) t.stopMs = now;
    } else {
      StopTrack(t);
    }
  }

  void UpdateInstance(Instance& instance, CueId id, double now) {
    if (!(instance.state & (kStatePlaying | kStateStopping))) return;
    // The cue variables XACT keeps.
    instance.variables[kVariableNumCueInstances] = static_cast<float>(bankState[instance.ref.soundBank].active[instance.ref.cue]);
    bool allDone = true;
    for (TrackState& t : instance.tracks) {
      if (t.done) continue;
      if (t.started && (!t.voice || !mixer::IsPlaying(t.voice))) {
        t.done = true;
        continue;
      }
      allDone = false;
      float gain = 1.0f, ratio = 1.0f;
      bool releaseEnded = false;
      // A new wave or a new loop pass may draw new effect values.
      const uint32_t sounds = mixer::SoundsStarted(t.voice);
      const uint32_t loops = mixer::LoopsDone(t.voice);
      if (sounds != t.soundsSeen || loops != t.loopsSeen) {
        if (t.event->flags & kWaveNewSpeakerPositionOnLoop) t.speakerAngle = static_cast<float>((t.event->angle + RandomInt(0, t.event->arc)) * kCentiDegreesToRadians);
        DrawEffect(t, *t.track, true);
        t.soundsSeen = sounds;
        t.loopsSeen = loops;
      }
      QueueNextWave(instance, t);
      TrackLevels(instance, t, now, gain, ratio, releaseEnded);
      if (releaseEnded) {
        StopTrack(t);
        continue;
      }
      mixer::SetVolume(t.voice, gain);
      mixer::SetPitch(t.voice, ratio);
    }
    if (allDone) FinishInstance(instance, id);
  }
};

Engine::Engine() : impl_(std::make_unique<Impl>()) {}
Engine::~Engine() { Close(); }

bool Engine::Open(const EngineOptions& options, std::string* why) {
  Close();
  std::optional<Project> project = LoadProject(options.audioFolder, why, options.readFile);
  if (!project) return false;
  Impl& m = *impl_;
  m.options = options;
  m.project = std::move(*project);
  m.banks.assign(m.project.waveBanks.size(), {});
  m.installed.assign(m.project.waveBanks.size(), std::nullopt);
  m.bankState.clear();
  for (const SoundBank& bank : m.project.soundBanks) {
    BankState state;
    state.cueLast.assign(bank.cues.size(), kNoPick);
    state.active.assign(bank.cues.size(), 0);
    for (const SoundDef& sound : bank.sounds) state.eventLast.emplace_back(sound.tracks.size(), kNoPick);
    m.bankState.push_back(std::move(state));
  }
  m.categoryVolume.assign(m.project.categories.size(), 1.0f);
  m.notifications = 0;
  m.globals.clear();
  for (const Variable& variable : m.project.variables) m.globals.push_back(variable.initial);
  m.random.seed(options.seed ? options.seed : static_cast<uint32_t>(std::chrono::steady_clock::now().time_since_epoch().count()));
  m.instances.clear();
  m.UpdateChainGains();
  return true;
}

void Engine::Close() {
  Impl& m = *impl_;
  for (Instance& instance : m.instances) {
    for (TrackState& t : instance.tracks) {
      if (t.voice) mixer::Stop(t.voice);
    }
  }
  m.instances.clear();
  m.banks.clear();
  m.installed.clear();
  m.pending.clear();
}

const Project& Engine::project() const { return impl_->project; }

std::optional<CueRef> Engine::FindCue(uint32_t token) const {
  const auto found = impl_->project.cueByToken.find(token);
  if (found == impl_->project.cueByToken.end()) return std::nullopt;
  return found->second;
}

std::optional<CueRef> Engine::FindCue(std::string_view soundBank, std::string_view cue) const {
  const Project& p = impl_->project;
  const auto bank = p.soundBankByName.find(std::string(soundBank));
  if (bank == p.soundBankByName.end()) return std::nullopt;
  const auto found = p.soundBanks[bank->second].cueByName.find(std::string(cue));
  if (found == p.soundBanks[bank->second].cueByName.end()) return std::nullopt;
  return CueRef{bank->second, found->second};
}

std::optional<uint32_t> Engine::FindWaveBank(std::string_view name) const {
  const auto found = impl_->project.waveBankByName.find(std::string(name));
  if (found == impl_->project.waveBankByName.end()) return std::nullopt;
  return found->second;
}

std::optional<uint16_t> Engine::FindCategory(std::string_view name) const {
  const auto found = impl_->project.categoryByName.find(std::string(name));
  if (found == impl_->project.categoryByName.end()) return std::nullopt;
  return found->second;
}

std::optional<uint16_t> Engine::FindVariable(std::string_view name) const {
  const std::vector<Variable>& variables = impl_->project.variables;
  for (size_t i = 0; i < variables.size(); ++i) {
    if (variables[i].name == name) return static_cast<uint16_t>(i);
  }
  return std::nullopt;
}

std::vector<uint32_t> Engine::WaveBanksOf(CueRef ref) const {
  const Project& p = impl_->project;
  const SoundBank& bank = p.soundBanks[ref.soundBank];
  const CueDef& cue = bank.cues[ref.cue];
  std::vector<uint32_t> sounds;
  if (cue.sound >= 0) sounds.push_back(static_cast<uint32_t>(cue.sound));
  for (const CueVariationEntry& entry : cue.variation) sounds.push_back(entry.sound);
  std::vector<uint32_t> out;
  for (const uint32_t s : sounds) {
    for (const Track& track : bank.sounds[s].tracks) {
      for (const PlayEvent& event : track.events) {
        for (const WaveChoice& wave : event.waves) {
          const uint32_t index = bank.waveBanks[wave.bank];
          if (std::find(out.begin(), out.end(), index) == out.end()) out.push_back(index);
        }
      }
    }
  }
  return out;
}

bool Engine::LoadWaveBank(uint32_t index) {
  Impl& m = *impl_;
  if (index >= m.banks.size()) return false;
  LoadedBank& bank = m.banks[index];
  if (bank.loaded) return true;
  const InstalledWaveBank* installed = m.Installed(index);
  if (!installed || installed->missing) {
    platform::LogWarn("cue: wave bank {} is not installed", m.project.waveBanks[index].name);
    return false;
  }
  if (m.project.waveBanks[index].streaming) {
    bank.streams.assign(installed->entries.size(), nullptr);
  } else {
    bank.waves.reserve(installed->entries.size());
    for (const WaveEntry& entry : installed->entries) bank.waves.push_back(entry.missing ? nullptr : std::make_shared<BankWave>(entry.file));
    m.waveReader.ReadAhead(bank.waves);
  }
  bank.loaded = true;
  m.Notify(NotificationType::kWaveBankPrepared, {}, {}, index);
  return true;
}

void Engine::UnloadWaveBank(uint32_t index) {
  Impl& m = *impl_;
  if (index >= m.banks.size()) return;
  m.banks[index] = {};
}

bool Engine::WaveBankLoaded(uint32_t index) const {
  return index < impl_->banks.size() && impl_->banks[index].loaded;
}

Result Engine::Prepare(CueRef ref, CueId& out) {
  Impl& m = *impl_;
  out = {};
  if (ref.soundBank >= m.project.soundBanks.size() || ref.cue >= m.project.soundBanks[ref.soundBank].cues.size()) return Result::kNotFound;
  const SoundBank& bank = m.project.soundBanks[ref.soundBank];
  const CueDef& cue = bank.cues[ref.cue];
  BankState& state = m.bankState[ref.soundBank];

  // The cue's sound (CComplexCue::Prepare): its one sound, or one from its table.
  int32_t sound = cue.sound;
  int32_t variation = -1;
  if (sound < 0) {
    if (cue.variation.empty()) return Result::kNotFound;
    const uint16_t pick = m.Select(cue.mode, static_cast<uint32_t>(cue.variation.size()), state.cueLast[ref.cue], [&](uint32_t i) { return cue.variation[i].weightMax + 1u; });
    variation = pick;
    sound = static_cast<int32_t>(cue.variation[pick].sound);
  }
  const SoundDef& def = bank.sounds[sound];

  // Each track's wave, picked now as XACT picks at prepare; every one must be in a loaded bank.
  std::vector<TrackState> tracks;
  for (uint32_t t = 0; t < def.tracks.size(); ++t) {
    const Track& track = def.tracks[t];
    for (const PlayEvent& event : track.events) {
      TrackState ts;
      ts.track = &track;
      ts.event = &event;
      ts.trackIndex = t;
      ts.wave = m.PickWave(state, static_cast<uint32_t>(sound), t, event);
      ts.releaseEnvelope = std::any_of(track.rpcs.begin(), track.rpcs.end(), [&](uint16_t c) { return c < m.project.curves.size() && m.project.curves[c].variable == kVariableReleaseTime && m.project.curves[c].parameter == kParameterVolume; });
      if (ts.wave.bank >= bank.waveBanks.size() || !m.banks[bank.waveBanks[ts.wave.bank]].loaded || !m.Entry(bank, ts.wave)) return Result::kWaveBankNotPrepared;
      tracks.push_back(ts);
    }
  }

  // A free instance slot.
  uint32_t index = 0;
  while (index < m.instances.size() && m.instances[index].live) ++index;
  if (index == m.instances.size()) {
    if (m.instances.size() >= kMaxInstances) return Result::kInvalidState;
    m.instances.emplace_back();
  }
  Instance& instance = m.instances[index];
  instance = {};
  instance.live = true;
  instance.generation = m.nextGeneration++;
  if (m.nextGeneration == 0) m.nextGeneration = 1;
  instance.ref = ref;
  instance.state = kStatePrepared;
  instance.sound = sound;
  instance.variation = variation;
  for (const Variable& v : m.project.variables) instance.variables.push_back(v.initial);
  instance.tracks = std::move(tracks);
  out = {index, instance.generation};
  m.Notify(NotificationType::kCuePrepared, out, ref);
  return Result::kOk;
}

Result Engine::Play(CueId id) {
  Impl& m = *impl_;
  Instance* instance = m.Find(id);
  if (!instance) return Result::kNotFound;
  if (!(instance->state & kStatePrepared)) return Result::kInvalidState;
  const CueDef& cue = m.project.soundBanks[instance->ref.soundBank].cues[instance->ref.cue];
  BankState& state = m.bankState[instance->ref.soundBank];
  // The instance limit (CGlobalSettings::LimitCue): behaviour 0 fails to play. The others (queue, replace) appear in
  // no cue of this game and fail too.
  if (cue.instanceLimit != kNoInstanceLimit && state.active[instance->ref.cue] >= cue.instanceLimit) {
    instance->state = kStateStopped;
    return Result::kInstanceLimitFailToPlay;
  }
  ++state.active[instance->ref.cue];
  instance->counted = true;
  const double now = m.Now();
  instance->playMs = now;
  instance->state = kStatePlaying;
  m.UpdateChainGains();
  for (TrackState& t : instance->tracks) {
    if (!m.StartTrack(*instance, t, now)) t.done = true;
  }
  if (instance->instanceForever) instance->instanceDurationMs = 0;
  m.Notify(NotificationType::kCuePlay, id, instance->ref);
  if (std::all_of(instance->tracks.begin(), instance->tracks.end(), [](const TrackState& t) { return t.done; })) m.FinishInstance(*instance, id);
  return Result::kOk;
}

Result Engine::Stop(CueId id, bool immediate) {
  Impl& m = *impl_;
  Instance* instance = m.Find(id);
  if (!instance) return Result::kNotFound;
  if (instance->state & kStateStopped) return Result::kOk;
  if (instance->state & kStatePrepared || immediate || (instance->state & kStatePaused)) {
    m.FinishInstance(*instance, id);
    return Result::kOk;
  }
  const double now = m.Now();
  for (TrackState& t : instance->tracks) m.ReleaseTrack(t, now);
  instance->state = kStateStopping;
  if (instance->counted) {
    --m.bankState[instance->ref.soundBank].active[instance->ref.cue];
    instance->counted = false;
  }
  if (std::all_of(instance->tracks.begin(), instance->tracks.end(), [](const TrackState& t) { return t.done; })) m.FinishInstance(*instance, id);
  return Result::kOk;
}

Result Engine::Pause(CueId id, bool pause) {
  Impl& m = *impl_;
  Instance* instance = m.Find(id);
  if (!instance) return Result::kNotFound;
  if (pause) instance->state |= kStatePaused;
  else instance->state &= ~kStatePaused;
  for (TrackState& t : instance->tracks) {
    if (t.voice) mixer::SetPaused(t.voice, pause);
  }
  return Result::kOk;
}

void Engine::Destroy(CueId id) {
  Impl& m = *impl_;
  Instance* instance = m.Find(id);
  if (!instance) return;
  m.FinishInstance(*instance, id);
  m.Notify(NotificationType::kCueDestroyed, id, instance->ref);
  *instance = {};
}

uint32_t Engine::State(CueId id) const {
  const Instance* instance = impl_->Find(id);
  return instance ? instance->state : 0;
}

CueProperties Engine::Properties(CueId id) const {
  CueProperties properties;
  const Instance* instance = impl_->Find(id);
  if (!instance) return properties;
  properties.variation = instance->variation;
  properties.durationMs = CueDurationMs(instance->ref, properties.forever);
  properties.instanceDurationMs = instance->instanceDurationMs;
  properties.instanceForever = instance->instanceForever;
  properties.instanceExact = instance->instanceExact;
  return properties;
}

std::optional<CueRef> Engine::RefOf(CueId id) const {
  const Instance* instance = impl_->Find(id);
  if (!instance) return std::nullopt;
  return instance->ref;
}

Result Engine::SetVariable(CueId id, uint16_t variable, float value) {
  Impl& m = *impl_;
  Instance* instance = m.Find(id);
  if (!instance) return Result::kNotFound;
  if (variable >= m.project.variables.size() || !m.project.variables[variable].perCue) return Result::kInvalidArgument;
  const Variable& v = m.project.variables[variable];
  instance->variables[variable] = std::clamp(value, v.min, v.max);
  return Result::kOk;
}

float Engine::GetVariable(CueId id, uint16_t variable) const {
  const Instance* instance = impl_->Find(id);
  if (!instance || variable >= instance->variables.size()) return 0.0f;
  return instance->variables[variable];
}

Result Engine::SetOutputs(CueId id, std::span<const platform::audio::BusId> buses) {
  Impl& m = *impl_;
  Instance* instance = m.Find(id);
  if (!instance) return Result::kNotFound;
  instance->outputs.assign(buses.begin(), buses.end());
  instance->sends.clear();
  m.Reroute(*instance);
  return Result::kOk;
}

Result Engine::SetOutputSends(CueId id, std::span<const platform::audio::Send> sends) {
  Impl& m = *impl_;
  Instance* instance = m.Find(id);
  if (!instance) return Result::kNotFound;
  if (sends.size() > mixer::kMaxSends) return Result::kInvalidArgument;
  instance->sends.assign(sends.begin(), sends.end());
  instance->outputs.clear();
  m.Reroute(*instance);
  return Result::kOk;
}

uint32_t Engine::InstanceCount() const {
  return static_cast<uint32_t>(std::count_if(impl_->instances.begin(), impl_->instances.end(), [](const Instance& i) { return i.live; }));
}

Result Engine::SetCategoryVolume(uint16_t category, float volume) {
  Impl& m = *impl_;
  if (category >= m.categoryVolume.size()) return Result::kNotFound;
  m.categoryVolume[category] = std::max(volume, 0.0f);
  return Result::kOk;
}

Result Engine::PauseCategory(uint16_t category, bool pause) {
  Impl& m = *impl_;
  if (category >= m.project.categories.size()) return Result::kNotFound;
  for (uint32_t i = 0; i < m.instances.size(); ++i) {
    Instance& instance = m.instances[i];
    if (!instance.live || !(instance.state & (kStatePlaying | kStateStopping))) continue;
    const SoundDef& sound = m.project.soundBanks[instance.ref.soundBank].sounds[instance.sound];
    if (m.InSubtree(sound.category, category)) Pause({i, instance.generation}, pause);
  }
  return Result::kOk;
}

Result Engine::StopCategory(uint16_t category, bool immediate) {
  Impl& m = *impl_;
  if (category >= m.project.categories.size()) return Result::kNotFound;
  for (uint32_t i = 0; i < m.instances.size(); ++i) {
    Instance& instance = m.instances[i];
    if (!instance.live || (instance.state & kStateStopped)) continue;
    const SoundDef& sound = m.project.soundBanks[instance.ref.soundBank].sounds[instance.sound];
    if (m.InSubtree(sound.category, category)) Stop({i, instance.generation}, immediate);
  }
  return Result::kOk;
}

Result Engine::SetGlobalVariable(uint16_t variable, float value) {
  Impl& m = *impl_;
  if (variable >= m.project.variables.size() || m.project.variables[variable].perCue) return Result::kInvalidArgument;
  const Variable& v = m.project.variables[variable];
  m.globals[variable] = std::clamp(value, v.min, v.max);
  return Result::kOk;
}

float Engine::GetGlobalVariable(uint16_t variable) const {
  return variable < impl_->globals.size() ? impl_->globals[variable] : 0.0f;
}

Result Engine::StopSoundBank(uint16_t soundBank, bool immediate) {
  Impl& m = *impl_;
  if (soundBank >= m.project.soundBanks.size()) return Result::kNotFound;
  for (uint32_t i = 0; i < m.instances.size(); ++i) {
    Instance& instance = m.instances[i];
    if (instance.live && instance.ref.soundBank == soundBank && !(instance.state & kStateStopped)) Stop({i, instance.generation}, immediate);
  }
  return Result::kOk;
}

Result Engine::DestroySoundBank(uint16_t soundBank) {
  Impl& m = *impl_;
  if (soundBank >= m.project.soundBanks.size()) return Result::kNotFound;
  for (uint32_t i = 0; i < m.instances.size(); ++i) {
    Instance& instance = m.instances[i];
    if (instance.live && instance.ref.soundBank == soundBank) Destroy({i, instance.generation});
  }
  return Result::kOk;
}

Result Engine::RegisterNotification(NotificationType type) {
  impl_->notifications |= Impl::Bit(type);
  return Result::kOk;
}

Result Engine::UnregisterNotification(NotificationType type) {
  impl_->notifications &= ~Impl::Bit(type);
  return Result::kOk;
}

Result Engine::RegisterCueNotification(CueId id, NotificationType type) {
  Instance* instance = impl_->Find(id);
  if (!instance) return Result::kNotFound;
  instance->notifications |= Impl::Bit(type);
  return Result::kOk;
}

Result Engine::UnregisterCueNotification(CueId id, NotificationType type) {
  Instance* instance = impl_->Find(id);
  if (!instance) return Result::kNotFound;
  instance->notifications &= ~Impl::Bit(type);
  return Result::kOk;
}

void Engine::DoWork() {
  Impl& m = *impl_;
  const double now = m.Now();
  m.UpdateChainGains();
  for (uint32_t i = 0; i < m.instances.size(); ++i) {
    Instance& instance = m.instances[i];
    if (instance.live) m.UpdateInstance(instance, {i, instance.generation}, now);
  }
  std::vector<Notification> pending;
  pending.swap(m.pending);
  if (m.callback) {
    for (const Notification& notification : pending) m.callback(notification);
  }
}

void Engine::FollowGameTime(std::function<double()> clockMs, uint32_t seed) {
  Impl& m = *impl_;
  const double before = m.Now();
  m.options.clockMs = std::move(clockMs);
  const double shift = m.Now() - before;
  for (Instance& instance : m.instances) {
    if (!instance.live) continue;
    instance.playMs += shift;
    for (TrackState& t : instance.tracks) {
      t.startMs += shift;
      if (t.stopMs >= 0.0) t.stopMs += shift;
    }
  }
  m.random.seed(seed);
}

void Engine::SetNotificationCallback(std::function<void(const Notification&)> callback) {
  impl_->callback = std::move(callback);
}

uint32_t Engine::CueDurationMs(CueRef ref, bool& forever) const {
  const Impl& m = *impl_;
  forever = false;
  const SoundBank& bank = m.project.soundBanks[ref.soundBank];
  const CueDef& cue = bank.cues[ref.cue];
  std::vector<uint32_t> sounds;
  if (cue.sound >= 0) sounds.push_back(static_cast<uint32_t>(cue.sound));
  for (const CueVariationEntry& entry : cue.variation) sounds.push_back(entry.sound);
  double longest = 0.0;
  for (const uint32_t s : sounds) {
    for (const Track& track : bank.sounds[s].tracks) {
      for (const PlayEvent& event : track.events) {
        if (event.loopCount == kLoopForever) forever = true;
        for (const WaveChoice& wave : event.waves) {
          const WaveEntry* entry = m.Entry(bank, wave);
          if (!entry) continue;
          const uint32_t loops = event.newWaveOnLoop ? 0 : event.loopCount;
          double ms = event.timeMs + Impl::WaveMs(*entry, event.loopCount == kLoopForever ? 0 : loops, 1.0);
          if (event.newWaveOnLoop && event.loopCount != kLoopForever) ms += event.loopCount * Impl::WaveMs(*entry, 0, 1.0);
          longest = std::max(longest, ms);
        }
      }
    }
  }
  return forever ? 0 : static_cast<uint32_t>(longest);
}

}  // namespace detip::native::cue
