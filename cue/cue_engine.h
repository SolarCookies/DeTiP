#pragma once

// The cue engine: the part of the game's sound XACT did, played on the platform mixer (docs/native_audio.md 4.3). It
// turns a cue into playing waves with XACT's rules as the retail runtime has them: a cue's sound picked from its
// variation table, each track's wave picked by its variation mode (the last pick kept in the loaded bank, shared by
// every instance), random pitch and volume, start delays, loop regions and loop counts, a new wave on each loop, play
// release, RPC curves on volume and pitch over cue and global variables (AttackTime and ReleaseTime kept by the
// engine), the category tree's volumes, pauses and stops, the instance limit, and XACT's notifications.
//
// Its interface is the part of IXACTEngine, IXACTSoundBank and IXACTCue the game's middleware calls
// (docs/native_audio.md 1.9), so the converted fwaudio keeps its logic and only changes what it calls. 3D and effects
// are not the engine's: fwaudio routes each cue into its own buses (SetOutputs) and positions them there; a cue with
// no outputs plays flat on the master.
//
// Everything is called from the game's thread; DoWork runs the engine once a frame (XACT's DoWork) and delivers the
// notifications. As XACT, the engine delivers only the notifications asked for: a type for every cue
// (RegisterNotification), or a type for one cue (RegisterCueNotification).

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "cue/cue_project.h"
#include "platform/platform_audio.h"

namespace detip::native::cue {

struct CueId {
  uint32_t index = 0;
  uint32_t generation = 0;  // 0 is never a live cue's
  explicit operator bool() const { return generation != 0; }
};

// XACT's cue state bits.
inline constexpr uint32_t kStateCreated = 0x01;
inline constexpr uint32_t kStatePreparing = 0x02;
inline constexpr uint32_t kStatePrepared = 0x04;
inline constexpr uint32_t kStatePlaying = 0x08;
inline constexpr uint32_t kStateStopping = 0x10;
inline constexpr uint32_t kStateStopped = 0x20;
inline constexpr uint32_t kStatePaused = 0x40;

enum class Result : int32_t {
  kOk = 0,
  kNotFound,                 // no such cue, category, variable or wave bank
  kWaveBankNotPrepared,      // a wave the cue may play is in a bank not loaded (or missing from the install)
  kInstanceLimitFailToPlay,  // XACTENGINE_E_INSTANCELIMITFAILTOPLAY
  kInvalidState,
  kInvalidArgument,
};

enum class NotificationType : uint8_t {
  kCuePrepared = 1,
  kCuePlay = 2,
  kCueStop = 3,
  kCueDestroyed = 4,
  kMarker = 5,
  kWaveBankPrepared = 17,
};

struct Notification {
  NotificationType type = NotificationType::kCuePrepared;
  CueId cue;
  CueRef ref;
  uint32_t waveBank = 0;
  uint32_t markerData = 0;  // a marker's value (XACT_NOTIFICATION_MARKER's dwData); no sound of this game has a marker
};

// The value a marker notification carries.
inline uint32_t NotificationMarkerData(const Notification& notification) { return notification.markerData; }

// What XACT's GetProperties tells of a cue, and what this instance will do.
struct CueProperties {
  int32_t variation = -1;            // the variation table's entry playing, -1 for a cue of one sound
  uint32_t durationMs = 0;           // the longest the cue can play, any variation (0 when it loops forever)
  bool forever = false;
  uint32_t instanceDurationMs = 0;   // how long this instance plays, from its picks, delays and pitch at play
  bool instanceForever = false;
  bool instanceExact = true;         // false when a new wave on each loop makes it depend on later picks
};

struct EngineOptions {
  std::filesystem::path audioFolder;  // the install's content/audio
  std::string language = "english";
  uint32_t seed = 0;                  // the random numbers' seed; 0 takes one from the clock
  std::function<double()> clockMs;    // the engine's time in milliseconds; null for the steady clock
  FileReader readFile = ReadFileFromDisk;  // how the project's and the wave banks' json are read, on the thread that asks
};

class Engine {
 public:
  Engine();
  ~Engine();
  Engine(const Engine&) = delete;
  Engine& operator=(const Engine&) = delete;

  // Reads the project. False, with `why`, when it can't.
  bool Open(const EngineOptions& options, std::string* why);
  // Stops everything and unloads every wave bank.
  void Close();
  const Project& project() const;

  // Lookups.
  std::optional<CueRef> FindCue(uint32_t token) const;
  std::optional<CueRef> FindCue(std::string_view soundBank, std::string_view cue) const;
  std::optional<uint32_t> FindWaveBank(std::string_view name) const;
  std::optional<uint16_t> FindCategory(std::string_view name) const;
  std::optional<uint16_t> FindVariable(std::string_view name) const;
  // The wave banks a cue may play from.
  std::vector<uint32_t> WaveBanksOf(CueRef cue) const;

  // Wave banks: an in memory bank's waves are read ahead on a thread of their own (cue_wave_reader.h); a streaming one
  // only opens them as they play. Loading sends a wave bank prepared notification. False (logged) for a bank the install
  // lacks.
  bool LoadWaveBank(uint32_t bank);
  void UnloadWaveBank(uint32_t bank);
  bool WaveBankLoaded(uint32_t bank) const;

  // Cues (IXACTSoundBank::Prepare, then IXACTCue).
  Result Prepare(CueRef cue, CueId& out);
  Result Play(CueId cue);
  // With `immediate` false the cue stops with release (its play release waves play out, release curves run).
  Result Stop(CueId cue, bool immediate);
  Result Pause(CueId cue, bool pause);
  void Destroy(CueId cue);
  uint32_t State(CueId cue) const;
  CueProperties Properties(CueId cue) const;
  std::optional<CueRef> RefOf(CueId cue) const;
  Result SetVariable(CueId cue, uint16_t variable, float value);
  float GetVariable(CueId cue, uint16_t variable) const;
  // Routes the cue's voices into these buses (IXACTCue::SetVoiceOutputs), channel to channel; empty plays it flat on
  // the master.
  Result SetOutputs(CueId cue, std::span<const platform::audio::BusId> buses);
  // IXACTCue::SetVoiceOutputs with channel maps: the cue's voices routed into each send's bus through its matrix, the
  // cue's channels (the send's inputs) to the bus's, replacing the routes it had; empty plays it flat on the master. A
  // wave with fewer channels than the cue takes the matrix's first rows; one with more repeats its last row.
  Result SetOutputSends(CueId cue, std::span<const platform::audio::Send> sends);
  // Every cue instance not destroyed.
  uint32_t InstanceCount() const;

  // Categories (IXACTEngine::SetVolume, Pause, Stop): the category and every category under it.
  Result SetCategoryVolume(uint16_t category, float volume);
  Result PauseCategory(uint16_t category, bool pause);
  Result StopCategory(uint16_t category, bool immediate);

  Result SetGlobalVariable(uint16_t variable, float value);
  float GetGlobalVariable(uint16_t variable) const;

  // Sound banks (IXACTSoundBank::Stop and Destroy): every instance of the bank's cues stopped (at once when immediate,
  // else with release), or stopped at once and destroyed with their destroyed notifications. The bank stays in the
  // project, its variation state kept, for the next one made of the same name.
  Result StopSoundBank(uint16_t soundBank, bool immediate);
  Result DestroySoundBank(uint16_t soundBank);

  // IXACTEngine::RegisterNotification and UnregisterNotification: a type delivered for every cue (and every wave bank)
  // from now on, or no longer; or for one cue only. A cue's own registrations go with it.
  Result RegisterNotification(NotificationType type);
  Result UnregisterNotification(NotificationType type);
  Result RegisterCueNotification(CueId cue, NotificationType type);
  Result UnregisterCueNotification(CueId cue, NotificationType type);

  // XACT's DoWork: variables, curves, volumes and pitches to the voices, loops and releases, ends of play, then the
  // notifications to the callback.
  void DoWork();
  void SetNotificationCallback(std::function<void(const Notification&)> callback);

  // Game time (a recorded or replayed run, docs/native_replay.md): from now on the engine's time is `clockMs` (the
  // cues already playing keep their times, moved onto the new clock) and its random numbers start again from `seed`,
  // so the variations, delays and pitches it picks, and so when its cues end, are the same on every run.
  void FollowGameTime(std::function<double()> clockMs, uint32_t seed);

  // The longest a cue can play (XACT's duration of its longest variation), from the installed waves' lengths; 0 and
  // `forever` for a cue that loops forever. Needs no bank loaded.
  uint32_t CueDurationMs(CueRef cue, bool& forever) const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace detip::native::cue
