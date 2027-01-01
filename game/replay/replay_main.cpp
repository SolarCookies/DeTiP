// replay main, native only: recording a run and playing one back (replay.h, docs/native_replay.md).

#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <format>
#include <mutex>
#include <random>
#include <thread>
#include <utility>

#include "core/frame_stats.h"
#include "core/profile.h"
#include "core/quick_exit.h"
#include "game/debug/debug_options.h"
#include "game/debug/debug_spawn.h"
#include "game/fs/fs.h"
#include "game/render/render_device.h"
#include "game/render/render_screenshots.h"
#include "game/photos/photo_gallery.h"
#include "game/replay/replay.h"
#include "game/replay/replay_fingerprint.h"
#include "game/replay/replay_internal.h"
#include "game/replay/replay_lockstep.h"
#include "game/replay/replay_store.h"
#include "game/replay/replay_stream.h"
#include "game/replay/replay_writer.h"
#include "game/settings/settings.h"
#include "game/settings/settings_game_options.h"
#include "game/settings/settings_screen.h"
#include "game/thread/thread.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_loadingborder.h"
#include "lib/fwaudio/audiosystemwrapper.h"
#include "platform/platform.h"
#include "platform/platform_audio.h"
#include "platform/platform_save_file.h"
#include "platform/platform_win32.h"

namespace detip::native::replay {

namespace {

namespace input = platform::input;
using platform::Ticks;

// Whether a run records when --record says nothing (CMakeLists.txt): not in the builds made for players, whose disks and time
// it would take for nothing.
constexpr bool kRecordsByDefault = DETIP_RECORD_RUNS != 0;

// The records of a frames file (replay_stream.h). A frame is its kTagFrame record, then its events, then its
// fingerprint; the frame record is written as the frame starts, so a crash in the middle of a frame still keeps what
// the frame was given.
constexpr uint8_t kTagFrame = 1;      // flags, the length as a change of the last one's (microseconds), then the input, the window and the pointer's window when they changed
constexpr uint8_t kTagPrint = 2;      // the fingerprint folded to 16 bits
constexpr uint8_t kTagPrintFull = 3;  // the objects counted and every system's fingerprint
constexpr uint8_t kTagEvent = 4;      // an event of the frame: its kind and its text
constexpr uint8_t kTagEnd = 5;        // the program quit after the frame before
constexpr uint8_t kFrameInput = 1;
constexpr uint8_t kFrameWindow = 2;
// The size of the window the pointer is in (window coordinates), which can differ from the frame's pixels. Recordings
// made before 2026-12-19 never name it; their pointer is taken to be in the frame's pixels.
constexpr uint8_t kFramePointer = 4;

// An event's kind and its text: a checkpoint's name; a setting's "<name>=<value>"; a game option's "<label>=<value>"; a
// test option a route set, "<name>=<value>" (game/debug/debug_options.h). A test option comes straight after its frame's
// record, as the route set it before the frame's clock moved on; recordings made before 2026-12-20 have none. The PC
// settings screen opening or closing, "open" or "closed" (recordings with settingsScreenNoted). What the photo gallery's
// threads told the game, as bytes (recordings with photosNoted).
enum class EventKind : uint32_t { kCheckpoint = 1, kSetting = 2, kGameOption = 3, kTestOption = 4, kSettingsScreen = 5, kPhotos = 6 };

// A full fingerprint every second of frames, the folded one in between.
constexpr uint64_t kFullPrintEvery = 60;
// The records written out as a chunk every this many frames, and at every checkpoint.
constexpr uint64_t kChunkFrames = 600;
// The first frame's length: the boot before it is not part of the recording.
constexpr Ticks kFirstStep = platform::kTicksPerSecond / 60;
// A checkpoint's thumbnail, and how long after a garden arrives its first checkpoint is taken.
constexpr uint32_t kThumbnailWidth = 320;
constexpr uint32_t kThumbnailHeight = 180;
constexpr double kGardenCheckpointDelay = 5.0;
constexpr double kCheckpointRetry = 10.0;
// The exit code of a replay whose fingerprints differed from the recording's.
constexpr int32_t kDifferedExitCode = 6;

// ---------------------------------------------------------------------------------------------------------------------
// A frame's input as bytes, so a frame records only the bytes that changed (ByteDelta)
// ---------------------------------------------------------------------------------------------------------------------

constexpr size_t kPadBytes = 16;
constexpr size_t kInputBytes = input::kKeyCount / 8 + 1 + 6 * 4 + 2 + 2 * input::kPadCount * kPadBytes + 2;
using InputBytes = std::array<uint8_t, kInputBytes>;

class InputPacker {
 public:
  explicit InputPacker(uint8_t* at) : at_(at) {}
  template <typename T>
  void Put(const T& value) {
    std::memcpy(at_, &value, sizeof(value));
    at_ += sizeof(value);
  }
  template <typename T>
  void Get(T& value) {
    std::memcpy(&value, at_, sizeof(value));
    at_ += sizeof(value);
  }

 private:
  uint8_t* at_;
};

void PutPad(InputPacker& out, const input::PadState& pad) {
  out.Put(pad.packet);
  out.Put(pad.buttons);
  out.Put(pad.leftTrigger);
  out.Put(pad.rightTrigger);
  out.Put(pad.thumbLX);
  out.Put(pad.thumbLY);
  out.Put(pad.thumbRX);
  out.Put(pad.thumbRY);
}

void GetPad(InputPacker& in, input::PadState& pad) {
  in.Get(pad.packet);
  in.Get(pad.buttons);
  in.Get(pad.leftTrigger);
  in.Get(pad.rightTrigger);
  in.Get(pad.thumbLX);
  in.Get(pad.thumbLY);
  in.Get(pad.thumbRX);
  in.Get(pad.thumbRY);
}

InputBytes PackInput(const input::InputFrame& frame) {
  InputBytes bytes{};
  InputPacker out(bytes.data());
  for (size_t byte = 0; byte < input::kKeyCount / 8; ++byte) {
    uint8_t bits = 0;
    for (size_t bit = 0; bit < 8; ++bit) {
      if (frame.keys[byte * 8 + bit]) bits |= static_cast<uint8_t>(1u << bit);
    }
    out.Put(bits);
  }
  out.Put(frame.mouseButtons);
  out.Put(frame.mouse.x);
  out.Put(frame.mouse.y);
  out.Put(frame.mouse.deltaX);
  out.Put(frame.mouse.deltaY);
  out.Put(frame.mouse.wheelX);
  out.Put(frame.mouse.wheelY);
  out.Put(static_cast<uint8_t>(frame.mouse.relative));
  out.Put(static_cast<uint8_t>(frame.mouse.hasPosition));
  for (uint32_t user = 0; user < input::kPadCount; ++user) {
    PutPad(out, frame.pads[user]);
  }
  for (uint32_t user = 0; user < input::kPadCount; ++user) {
    PutPad(out, frame.menuPads[user]);
  }
  out.Put(frame.padsConnected);
  out.Put(static_cast<uint8_t>(frame.captured));
  return bytes;
}

input::InputFrame UnpackInput(InputBytes bytes) {
  input::InputFrame frame;
  InputPacker in(bytes.data());
  for (size_t byte = 0; byte < input::kKeyCount / 8; ++byte) {
    uint8_t bits = 0;
    in.Get(bits);
    for (size_t bit = 0; bit < 8; ++bit) {
      frame.keys[byte * 8 + bit] = (bits & (1u << bit)) != 0;
    }
  }
  in.Get(frame.mouseButtons);
  in.Get(frame.mouse.x);
  in.Get(frame.mouse.y);
  in.Get(frame.mouse.deltaX);
  in.Get(frame.mouse.deltaY);
  in.Get(frame.mouse.wheelX);
  in.Get(frame.mouse.wheelY);
  uint8_t flag = 0;
  in.Get(flag);
  frame.mouse.relative = flag != 0;
  in.Get(flag);
  frame.mouse.hasPosition = flag != 0;
  for (uint32_t user = 0; user < input::kPadCount; ++user) {
    GetPad(in, frame.pads[user]);
  }
  for (uint32_t user = 0; user < input::kPadCount; ++user) {
    GetPad(in, frame.menuPads[user]);
  }
  in.Get(frame.padsConnected);
  in.Get(flag);
  frame.captured = flag != 0;
  return frame;
}

// ---------------------------------------------------------------------------------------------------------------------
// The records of a recording, gone through without playing them (a crashed segment's end, a checkpoint's frame)
// ---------------------------------------------------------------------------------------------------------------------

struct RecordsSummary {
  uint64_t frames = 0;
  Ticks played = 0;
  bool ended = false;  // its end record was reached: the program quit
};

// One frame record's body read (after its tag): its flags, its length and what changed.
bool ReadFrameRecord(ByteReader& in, int64_t& lastStepMicros, InputBytes& input, replayWindowSize_s& window, replayWindowSize_s& pointer) {
  const uint8_t flags = in.U8();
  lastStepMicros += in.SignedVar();
  if ((flags & kFrameInput) != 0 && !ByteDeltaRead(in, input)) {
    return false;
  }
  if ((flags & kFrameWindow) != 0) {
    window.width = static_cast<uint32_t>(in.Var());
    window.height = static_cast<uint32_t>(in.Var());
  }
  if ((flags & kFramePointer) != 0) {
    pointer.width = static_cast<uint32_t>(in.Var());
    pointer.height = static_cast<uint32_t>(in.Var());
  }
  return !in.Failed();
}

// Any other record's body skipped. False for a tag that is not one.
bool SkipRecord(ByteReader& in, uint8_t tag) {
  switch (tag) {
    case kTagPrint: in.U16(); break;
    case kTagPrintFull: {
      in.Var();
      const uint64_t count = in.Var();
      for (uint64_t i = 0; i < count; ++i) in.U32();
      break;
    }
    case kTagEvent: in.Var(); in.Text(); break;
    case kTagEnd: break;
    default: return false;
  }
  return !in.Failed();
}

RecordsSummary SummariseRecords(std::span<const uint8_t> records) {
  RecordsSummary summary;
  ByteReader in(records);
  int64_t step = 0;
  InputBytes input{};
  replayWindowSize_s window;
  replayWindowSize_s pointer;
  while (!in.AtEnd()) {
    const uint8_t tag = in.U8();
    if (tag == kTagFrame) {
      if (!ReadFrameRecord(in, step, input, window, pointer)) break;
      ++summary.frames;
      summary.played += static_cast<Ticks>(std::max<int64_t>(step, 0)) * 1000;
    } else if (tag == kTagEnd) {
      summary.ended = true;
      break;
    } else if (!SkipRecord(in, tag)) {
      break;
    }
  }
  return summary;
}

// ---------------------------------------------------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------------------------------------------------

enum class Mode : uint8_t { kOff, kRecord, kPlay };

struct Recorder {
  replaySegmentInfo_s info;
  std::filesystem::path folder;
  platform::File frames;  // written by the writer's thread (and the crash flusher), under fileMutex
  std::mutex mutex;  // the pending records and the blocks not written yet, against the writer's and the crash flusher's threads
  std::mutex fileMutex;
  ByteWriter pending;
  // Blocks of records handed to the writer, oldest first; one stays here until its chunk is in the frames file, so the
  // crash flusher can still write it.
  std::deque<std::vector<uint8_t>> unwritten;
  std::atomic<bool> crashFlushed{false};  // the crash flusher wrote what was left; the writer writes no more
  uint64_t pendingFrames = 0;
  InputBytes input{};
  replayWindowSize_s window;
  replayWindowSize_s pointer;
  Ticks lastReal = 0;
  Ticks carry = 0;  // what the last lengths left below a microsecond
  int64_t lastStepMicros = 0;
  double nextCheckpoint = 0.0;  // play seconds
  double gardenArrived = -1.0;  // play seconds a garden came, until its checkpoint
  bool gardenPresent = false;
  std::vector<std::filesystem::path> thumbnailsWanted;  // the thumbnails of checkpoints taken under the loading border, asked for once it is gone
  // The test options a route set since the last frame's record, written after the next one (main thread only).
  std::vector<std::pair<std::string, std::string>> testOptions;
  // Last, so it is stopped (its jobs run) before the rest of the recorder goes.
  detail::RecordingWriter writer;
};

struct Player {
  replaySegmentInfo_s info;
  std::filesystem::path folder;
  FramesFile frames;
  ByteReader in;
  InputBytes input{};
  replayWindowSize_s window;
  replayWindowSize_s pointer;  // none named: the recording is older than kFramePointer
  int64_t lastStepMicros = 0;
  std::filesystem::path scratch;
  bool ended = false;         // no frames left
  bool endedByQuit = false;   // the recording's end was its program quitting, else a crash
  int64_t fromFrame = -1;     // the frame the replay is asked to start from (@): played fast up to it
  int64_t firstDifference = -1;
  bool systemsNamed = false;
  uint64_t differences = 0;
  uint64_t checked = 0;       // frames whose fingerprint was checked
  uint32_t checkpointsChecked = 0;
  uint32_t checkpointsDiffered = 0;
  platform::File trace;
};

struct State {
  Mode mode = Mode::kOff;
  replayOptions_s options;
  std::filesystem::path saveRoot;  // the real one, also while a replay plays on a copy
  std::atomic<bool> framesStarted = false;
  std::atomic<uint64_t> frame = 0;
  Ticks played = 0;  // the game clock since the first frame
  Recorder recorder;
  Player player;
  std::mutex randomMutex;
  uint64_t random = 0;
};

State& TheState() {
  static State* const state = new State();
  return *state;
}

double Seconds(Ticks ticks) {
  return platform::TicksToSeconds(ticks);
}

// SplitMix64: the game's random bytes from the recording's seed.
uint64_t NextRandom(uint64_t& state) {
  uint64_t z = (state += 0x9E3779B97F4A7C15ull);
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
  return z ^ (z >> 31);
}

// The asset cache's settings (docs/native_assets.md 4.4): the run's own, never the recording's, as the game never sees
// them, so any recording replays the same under each of their values.
bool AssetCacheSetting(std::string_view name) {
  return name.starts_with(settings::kAssetsSection) && name.size() > settings::kAssetsSection.size() && name[settings::kAssetsSection.size()] == '.';
}

// The graphics options (settings.h): the run's own, as nothing the game sees depends on them.
bool GraphicsSetting(std::string_view name) {
  return name.starts_with(settings::kGraphicsSection) && name.size() > settings::kGraphicsSection.size() && name[settings::kGraphicsSection.size()] == '.';
}

// The settings a replay takes from its recording: all but how the window is shown, which the replay's own command line
// says (the frame's size is the recording's whatever the window), the asset cache's and the graphics options.
bool ReplayTakesSetting(std::string_view name) {
  return name != settings::kFullscreen && name != settings::kVsync && name != settings::kFrameLimit && name != settings::kShowFps && name != settings::kLauncher && name != settings::kWindowSize && !AssetCacheSetting(name) && !GraphicsSetting(name);
}

// The workers' first wake when they go in step: the file thread's event and the imap and vision threads' mailboxes.
void WakeFileThread() {
  platform::EventSet(fs::fsThreadAsyncGetWorkspace()->event);
}

void WakeImapThread() {
  constexpr uint32_t kImapThread = 5;
  platform::EventSet(thread::threadMsgGetWorkspace()->mailboxes[kImapThread].event);
}

void WakeVisionThread() {
  constexpr uint32_t kVisionThread = 3;
  platform::EventSet(thread::threadMsgGetWorkspace()->mailboxes[kVisionThread].event);
}

// DETIP_SLOW_FRAME_MS=<n>: a recorded or replayed run sleeps n milliseconds at every frame's start, after the clock moved
// on, so a test can show that how long a frame takes on the wall clock never reaches what the game sees.
void SlowFrameForTest() {
  static const int32_t milliseconds = [] {
    const char* const value = std::getenv("DETIP_SLOW_FRAME_MS");
    return value != nullptr ? std::max(0, std::atoi(value)) : 0;
  }();
  if (milliseconds > 0) std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
}

// The recording's random seed (the segment's), whichever way this run goes.
uint64_t RecordingSeed(const State& state) {
  return state.mode == Mode::kRecord ? state.recorder.info.randomSeed : state.player.info.randomSeed;
}

// The frames start: the input's history from nothing, the workers in step, and the sound on the game's clock.
void StartFrames(State& state) {
  input::ResetInputHistory();
  const replayLockstepWake wakes[] = {WakeFileThread, WakeImapThread, WakeVisionThread};
  replayLockstepStart(wakes);
  const uint64_t seed = RecordingSeed(state);
  audio::audioFollowGameTime(static_cast<uint32_t>(seed ^ (seed >> 32)));
  state.framesStarted.store(true, std::memory_order_release);
  platform::LogInfo("replay: the {} starts with the main loop's first frame", state.mode == Mode::kRecord ? "recording" : "replay");
}

// ---------------------------------------------------------------------------------------------------------------------
// Recording
// ---------------------------------------------------------------------------------------------------------------------

// The oldest block of records not written yet, deflated and written to the frames file as a chunk, on the writer's thread.
// The block stays in the recorder until its chunk is written, so a crash before then still gets it out.
void WriteOldestBlock(Recorder& recorder) {
  const std::vector<uint8_t>* block = nullptr;
  {
    std::lock_guard lock(recorder.mutex);
    if (recorder.unwritten.empty()) {
      return;
    }
    block = &recorder.unwritten.front();  // a deque's elements stay where they are while others are added
  }
  const std::vector<uint8_t> stored = Deflate(*block);
  std::vector<uint8_t> chunk;
  AppendChunk(chunk, kChunkDeflate, stored, static_cast<uint32_t>(block->size()));
  std::lock_guard file(recorder.fileMutex);
  if (recorder.crashFlushed.load()) {
    return;
  }
  recorder.frames.Write(chunk.data(), chunk.size());
  recorder.frames.Flush();
  std::lock_guard lock(recorder.mutex);
  recorder.unwritten.pop_front();
}

// The pending records handed to the writer as a block, to be written as a chunk (the recorder's lock held).
void WriteChunk(Recorder& recorder) {
  if (recorder.pending.Size() == 0 || !recorder.frames.IsOpen()) {
    return;
  }
  recorder.unwritten.push_back(std::move(recorder.pending.Bytes()));
  recorder.pending.Clear();
  recorder.pendingFrames = 0;
  recorder.writer.Post([&recorder] { WriteOldestBlock(recorder); });
}

// A block of records written as it is, in a raw chunk.
void WriteRawChunk(platform::File& file, const std::vector<uint8_t>& records) {
  uint8_t header[kChunkHeaderBytes];
  header[0] = kChunkRaw;
  const uint32_t size = static_cast<uint32_t>(records.size());
  std::memcpy(header + 1, &size, sizeof(size));
  std::memcpy(header + 5, &size, sizeof(size));
  file.Write(header, sizeof(header));
  file.Write(records.data(), size);
}

// The crash handler's flush (platform_crash.h): the records not written yet (the blocks the writer has not finished and
// the pending ones) go out as they are, in raw chunks. Nothing is allocated; each lock is waited for a moment only, as
// the crashed thread may be the one holding it (or the writer may be stopped in the middle of a write).
void FlushOnCrash(void* user) {
  Recorder& recorder = *static_cast<Recorder*>(user);
  const auto tryLock = [](std::mutex& mutex) {
    bool locked = false;
    for (int attempt = 0; attempt < 200 && !(locked = mutex.try_lock()); ++attempt) {
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return locked;
  };
  const bool fileLocked = tryLock(recorder.fileMutex);
  const bool locked = tryLock(recorder.mutex);
  recorder.crashFlushed.store(true);
  if (recorder.frames.IsOpen()) {
    for (const std::vector<uint8_t>& block : recorder.unwritten) {
      WriteRawChunk(recorder.frames, block);
    }
    if (recorder.pending.Size() != 0) {
      WriteRawChunk(recorder.frames, recorder.pending.Bytes());
      recorder.pending.Bytes().resize(0);
    }
    recorder.frames.Flush();
  }
  if (locked) {
    recorder.mutex.unlock();
  }
  if (fileLocked) {
    recorder.fileMutex.unlock();
  }
}

void FlushTraceOnCrash(void* user) {
  static_cast<platform::File*>(user)->Flush();
}

// A segment left running by a run that never closed it: it crashed (or was killed). Its frames are counted from what
// its file holds, and the crash report beside its log is kept with it.
void CloseCrashedSegment(replaySegmentInfo_s& segment) {
  const std::filesystem::path folder = replayStoreSegmentFolder(segment.playthrough, segment.name);
  std::vector<uint8_t> bytes;
  FramesFile frames;
  if (platform::ReadWholeFile(folder / "frames.rec", bytes) && ReadFramesFile(bytes, frames)) {
    const RecordsSummary summary = SummariseRecords(frames.records);
    segment.frames = summary.frames;
    segment.seconds = Seconds(summary.played);
    segment.crashFrame = summary.frames == 0 ? 0 : static_cast<int64_t>(summary.frames - 1);
  }
  segment.status = "crashed";
  if (!segment.log.empty()) {
    std::filesystem::path report = segment.log;
    report.replace_extension(".crash.txt");
    std::vector<uint8_t> text;
    if (platform::ReadWholeFile(report, text) && platform::WriteWholeFile(folder / "crash.txt", text)) {
      segment.crashReport = "crash.txt";
    }
  }
  replayStoreWriteSegment(folder, segment);
  platform::LogWarn("replay: the last run ({} of {}) did not end: it crashed at frame {}{}", segment.name, segment.playthrough, segment.crashFrame, segment.crashReport.empty() ? "" : ", its crash report kept with it");
}

// The continuation an earlier run asked for (--replay-continue <playthrough>/<segment>/<checkpoint>), its saves already
// put in place.
struct Continuation {
  std::string playthrough;
  std::string segment;
  std::string checkpoint;
};

bool ParseContinuation(std::string_view text, Continuation& out) {
  const size_t first = text.find('/');
  const size_t second = first == std::string_view::npos ? first : text.find('/', first + 1);
  if (second == std::string_view::npos) {
    return false;
  }
  out = {std::string(text.substr(0, first)), std::string(text.substr(first + 1, second - first - 1)), std::string(text.substr(second + 1))};
  return true;
}

// The garden of the checkpoint a run goes on from is opened by itself (--load-garden, game/debug/debug_load_garden.h),
// asked for as if it had been given on the command line, so the recording keeps it and a replay does the same.
void AskForGarden(State& state, const Continuation& continuation) {
  constexpr std::string_view kOption = "--load-garden";
  const std::string garden = detail::CheckpointGardenContent(replayStoreSegmentFolder(continuation.playthrough, continuation.segment) / continuation.checkpoint);
  if (garden.empty()) {
    platform::LogWarn("replay: {} does not say which garden it is of; it is not opened by itself", continuation.checkpoint);
    return;
  }
  debug::debugOptionApply(kOption, garden);
  std::erase_if(state.options.gameOptions, [&](const auto& option) { return option.first == kOption; });
  state.options.gameOptions.emplace_back(kOption, garden);
}

void StartRecording(State& state, const Continuation* continuation) {
  Recorder& recorder = state.recorder;
  replaySegmentInfo_s& info = recorder.info;
  platform::CreateDirectories(replayStoreRoot());
  const std::vector<uint8_t> pack = replayPackFolder(state.saveRoot, detail::kPackSkip);
  const uint32_t saves = replayPackCount(pack);
  const platform::WallClock wall = platform::HostWallClock();

  std::string playthrough = continuation != nullptr ? continuation->playthrough : replayStoreCurrentPlaythrough();
  std::vector<replaySegmentInfo_s> segments;
  if (!playthrough.empty()) {
    segments = replayStoreSegments(playthrough);
  }
  // A segment still marked running was left by a run that crashed.
  replaySegmentInfo_s* crashed = nullptr;
  for (replaySegmentInfo_s& segment : segments) {
    if (segment.status == "running") {
      CloseCrashedSegment(segment);
      crashed = &segment;
    }
  }
  if (continuation != nullptr) {
    AskForGarden(state, *continuation);
    info.parent = continuation->segment;
    info.continuedCheckpoint = continuation->checkpoint;
    for (const replaySegmentInfo_s& segment : segments) {
      for (const replayCheckpointInfo_s& checkpoint : segment.checkpoints) {
        if (segment.name == continuation->segment && checkpoint.name == continuation->checkpoint) {
          info.playthroughSecondsAtStart = checkpoint.playthroughSeconds;
        }
      }
    }
  } else if (saves == 0 || playthrough.empty()) {
    // An empty saves folder is a new game: a new playthrough.
    playthrough = replayStoreNewPlaythrough(wall);
    segments.clear();
    crashed = nullptr;
  } else if (!segments.empty()) {
    const replaySegmentInfo_s& last = segments.back();
    info.parent = last.name;
    info.playthroughSecondsAtStart = last.playthroughSecondsAtStart + last.seconds;
  }
  info.playthrough = playthrough;
  info.number = segments.empty() ? 1 : segments.back().number + 1;
  info.name = replayStoreSegmentName(info.number);
  info.status = "running";
  info.wall = wall;
  info.started = replayStoreWallText(wall);
  info.randomSeed = (static_cast<uint64_t>(std::random_device{}()) << 32) ^ std::random_device{}();
  for (const settings::Setting& setting : settings::settingsAll()) {
    info.settings[setting.name] = setting.Value();
  }
  for (const auto& [name, value] : state.options.gameOptions) {
    info.options[name] = value;
  }
  info.optionsComplete = true;
  info.settingsScreenNoted = true;
  info.photosNoted = true;
  info.log = platform::LogFilePath().string();
  recorder.folder = replayStoreSegmentFolder(playthrough, info.name);
  platform::CreateDirectories(recorder.folder);
  platform::WriteWholeFile(recorder.folder / "saves.pack", pack);
  const std::filesystem::path framesPath = recorder.folder / "frames.rec";
  platform::WriteWholeFile(framesPath, FramesHeader(std::format("{{\"playthrough\":\"{}\",\"segment\":\"{}\"}}", playthrough, info.name)));
  recorder.frames = platform::File::Open(framesPath, platform::FileMode::kAppend);
  replayStoreWriteSegment(recorder.folder, info);
  replayStoreSetCurrentPlaythrough(playthrough);
  replayStoreWriteIndex(playthrough);
  recorder.nextCheckpoint = state.options.checkpointMinutes * 60.0;

  state.random = info.randomSeed;
  platform::GameClockMakeVirtual();
  platform::GameClockSetWall(wall);
  // An option whose seconds count from when it was set counts from the game clock now virtual.
  for (const auto& [name, value] : state.options.gameOptions) {
    if (debug::debugOptionRestartsWithClock(name)) {
      debug::debugOptionApply(name, value);
    }
  }
  platform::CrashHandlerAddFlusher(FlushOnCrash, &recorder);
  state.mode = Mode::kRecord;
  platform::LogInfo("replay: recording {}/{} ({} files of saves at its start{}) into {}", playthrough, info.name, saves, info.parent.empty() ? ", a new playthrough" : std::format(", after {}", info.parent), recorder.folder.string());
  if (crashed != nullptr && continuation == nullptr && !crashed->checkpoints.empty()) {
    detail::ScreenOffer(*crashed);
  }
}

// A checkpoint of the recording at the end of this frame: the game's saves, a thumbnail (ThumbnailsIfDue), and its event
// among the frame's records (so a replay takes the same saves at the same frame).
void TakeCheckpoint(State& state, std::string_view reason) {
  Recorder& recorder = state.recorder;
  detail::CheckpointSaves saves;
  if (!detail::CheckpointTake(saves)) {
    recorder.nextCheckpoint = Seconds(state.played) + kCheckpointRetry;
    return;
  }
  replayCheckpointInfo_s checkpoint;
  checkpoint.name = replayStoreCheckpointName(static_cast<uint32_t>(recorder.info.checkpoints.size()) + 1);
  checkpoint.frame = state.frame.load();
  checkpoint.seconds = Seconds(state.played);
  checkpoint.playthroughSeconds = recorder.info.playthroughSecondsAtStart + checkpoint.seconds;
  checkpoint.reason = std::string(reason);
  checkpoint.thumbnail = true;
  const std::filesystem::path folder = recorder.folder / checkpoint.name;
  const size_t gardenBytes = saves.garden.size();
  const size_t profileBytes = saves.profile.size();
  // The folder made now, as the thumbnail is written into it by the screenshot writer; the files on the writer's thread.
  platform::CreateDirectories(folder);
  recorder.writer.Post([folder, saves = std::move(saves), checkpoint]() mutable { detail::CheckpointWrite(folder, std::move(saves), checkpoint); });
  recorder.thumbnailsWanted.push_back(folder / "thumb.png");
  {
    std::lock_guard lock(recorder.mutex);
    recorder.pending.U8(kTagEvent);
    recorder.pending.Var(static_cast<uint64_t>(EventKind::kCheckpoint));
    recorder.pending.Text(checkpoint.name);
  }
  recorder.info.checkpoints.push_back(checkpoint);
  recorder.info.frames = checkpoint.frame + 1;
  recorder.info.seconds = checkpoint.seconds;
  recorder.writer.Post([folder = recorder.folder, info = recorder.info] {
    replayStoreWriteSegment(folder, info);
    replayStoreWriteIndex(info.playthrough);
  });
  recorder.nextCheckpoint = checkpoint.seconds + state.options.checkpointMinutes * 60.0;
  platform::LogInfo("replay: checkpoint {} at frame {} ({:.1f} s, {}): garden {} bytes, profile {} bytes", checkpoint.name, checkpoint.frame, checkpoint.seconds, reason, gardenBytes, profileBytes);
}

// Whether a checkpoint is due at the end of this frame: every few minutes of play, and once a few seconds after a garden
// arrives. A garden arrives once however often saving is held back while it is played (dialogs, alerts, the story
// intro); a checkpoint that is due waits for the first frame the game could save the garden.
void CheckpointIfDue(State& state) {
  Recorder& recorder = state.recorder;
  const double now = Seconds(state.played);
  const bool played = detail::CheckpointGardenPlayed();
  if (played && !recorder.gardenPresent) {
    recorder.gardenArrived = now;
  }
  recorder.gardenPresent = played;
  if (!played || !detail::CheckpointCanSave()) {
    return;
  }
  if (recorder.gardenArrived >= 0.0 && now - recorder.gardenArrived >= kGardenCheckpointDelay) {
    recorder.gardenArrived = -1.0;
    TakeCheckpoint(state, "garden");
  } else if (now >= recorder.nextCheckpoint) {
    TakeCheckpoint(state, "timer");
  }
}

// The thumbnails wanted, asked for of the next frame, but not while the loading border covers the garden: the first
// checkpoint after a garden arrives is often taken under it. Only the picture waits, nothing of the recording does.
void ThumbnailsIfDue(Recorder& recorder) {
  if (ui::LoadingBorderActive() != nullptr) {
    return;
  }
  for (const std::filesystem::path& file : recorder.thumbnailsWanted) {
    render::renderScreenshotsRequestThumbnail(file, kThumbnailWidth, kThumbnailHeight);
  }
  recorder.thumbnailsWanted.clear();
}

void RecordFramePump(State& state, replayWindowSize_s& size) {
  Recorder& recorder = state.recorder;
  const Ticks real = platform::Now();
  const bool first = recorder.lastReal == 0;
  const Ticks step = (first ? kFirstStep : real - recorder.lastReal) + recorder.carry;
  recorder.lastReal = real;
  const int64_t micros = static_cast<int64_t>(step / 1000);
  recorder.carry = step % 1000;
  input::InputFrame frame;
  input::CaptureInputFrame(frame);
  const InputBytes bytes = PackInput(frame);
  const replayWindowSize_s pointer{static_cast<uint32_t>(frame.mouse.spaceWidth), static_cast<uint32_t>(frame.mouse.spaceHeight)};
  uint8_t flags = 0;
  if (first || bytes != recorder.input) flags |= kFrameInput;
  if (first || size.width != recorder.window.width || size.height != recorder.window.height) flags |= kFrameWindow;
  if (first || pointer.width != recorder.pointer.width || pointer.height != recorder.pointer.height) flags |= kFramePointer;
  {
    std::lock_guard lock(recorder.mutex);
    ByteWriter& out = recorder.pending;
    out.U8(kTagFrame);
    out.U8(flags);
    out.SignedVar(micros - recorder.lastStepMicros);
    if ((flags & kFrameInput) != 0) ByteDeltaWrite(out, recorder.input, bytes);
    if ((flags & kFrameWindow) != 0) {
      out.Var(size.width);
      out.Var(size.height);
    }
    if ((flags & kFramePointer) != 0) {
      out.Var(pointer.width);
      out.Var(pointer.height);
    }
    for (const auto& [name, value] : recorder.testOptions) {
      out.U8(kTagEvent);
      out.Var(static_cast<uint64_t>(EventKind::kTestOption));
      out.Text(std::format("{}={}", name, value));
    }
  }
  recorder.testOptions.clear();
  recorder.lastStepMicros = micros;
  recorder.input = bytes;
  recorder.window = size;
  recorder.pointer = pointer;
  const Ticks advance = static_cast<Ticks>(micros) * 1000;
  platform::GameClockAdvance(advance);
  platform::audio::AdvanceGameTime(advance);
  state.played += advance;
  SlowFrameForTest();
}

void RecordFrameEnd(State& state) {
  Recorder& recorder = state.recorder;
  CheckpointIfDue(state);
  ThumbnailsIfDue(recorder);
  const Fingerprint print = FingerprintTake();
  const uint64_t frame = state.frame.load();
  std::lock_guard lock(recorder.mutex);
  ByteWriter& out = recorder.pending;
  if (frame % kFullPrintEvery == 0) {
    out.U8(kTagPrintFull);
    out.Var(print.objects);
    out.Var(kFingerprintSystems);
    for (const uint32_t system : print.systems) out.U32(system);
  } else {
    out.U8(kTagPrint);
    out.U16(print.Combined());
  }
  const bool checkpointed = !recorder.info.checkpoints.empty() && recorder.info.checkpoints.back().frame == frame;
  if (++recorder.pendingFrames >= kChunkFrames || checkpointed) {
    WriteChunk(recorder);
  }
}

void CloseRecording(State& state) {
  Recorder& recorder = state.recorder;
  {
    std::lock_guard lock(recorder.mutex);
    recorder.pending.U8(kTagEnd);
    WriteChunk(recorder);
  }
  recorder.writer.Stop();
  {
    std::lock_guard file(recorder.fileMutex);
    recorder.frames.Close();
  }
  replaySegmentInfo_s& info = recorder.info;
  info.status = "ended";
  info.frames = state.framesStarted.load() ? state.frame.load() + 1 : 0;
  info.seconds = Seconds(state.played);
  replayStoreWriteSegment(recorder.folder, info);
  replayStoreWriteIndex(info.playthrough);
  platform::LogInfo("replay: recording {}/{} closed: {} frames, {:.1f} s played, {} checkpoints", info.playthrough, info.name, info.frames, info.seconds, info.checkpoints.size());
}

// ---------------------------------------------------------------------------------------------------------------------
// Replaying
// ---------------------------------------------------------------------------------------------------------------------

// "<playthrough>[/<segment>][@<checkpoint or frame>]".
struct Target {
  std::string playthrough;
  std::string segment;
  std::string at;
};

Target ParseTarget(std::string_view text) {
  Target target;
  if (const size_t at = text.find('@'); at != std::string_view::npos) {
    target.at = std::string(text.substr(at + 1));
    text = text.substr(0, at);
  }
  const size_t slash = text.find_first_of("/\\");
  target.playthrough = std::string(text.substr(0, slash));
  if (slash != std::string_view::npos) {
    target.segment = std::string(text.substr(slash + 1));
  }
  return target;
}

// The frame a "@" names: a checkpoint of the segment or a frame number. -1 for none.
int64_t FrameOf(const replaySegmentInfo_s& segment, std::string_view at) {
  if (at.empty()) {
    return -1;
  }
  for (const replayCheckpointInfo_s& checkpoint : segment.checkpoints) {
    if (checkpoint.name == at) {
      return static_cast<int64_t>(checkpoint.frame);
    }
  }
  int64_t frame = -1;
  const std::from_chars_result read = std::from_chars(at.data(), at.data() + at.size(), frame);
  return read.ec == std::errc() && read.ptr == at.data() + at.size() ? frame : -1;
}

// The test options a replay plays with (game/debug/debug_options.h). A recording that kept them all gets its own, and a
// test option on this command line is left out with a warning, as the run it replays never had it; an older recording,
// which kept only --spawn-pinata, gets that and this command line's others, as its replays always did.
void SetRecordedOptions(const State& state, const replaySegmentInfo_s& info) {
  if (info.optionsComplete) {
    for (const auto& [name, value] : state.options.gameOptions) {
      const auto recorded = info.options.find(name);
      if (recorded == info.options.end()) {
        platform::LogWarn("replay: {} {} is not used: the recording was made without it", name, value);
      } else if (recorded->second != value) {
        platform::LogWarn("replay: {} {} is not used: the recording's is {}", name, value, recorded->second);
      }
    }
    for (const auto& [name, value] : info.options) {
      if (!debug::debugOptionChangesGame(name)) {
        platform::LogWarn("replay: the recording was made with {} {}, which this program does not have", name, value);
      } else if (debug::debugOptionApply(name, value)) {
        platform::LogInfo("replay: {} {}, as the recording was made", name, value);
      }
    }
    return;
  }
  for (const auto& [name, value] : state.options.gameOptions) {
    if (name != "--spawn-pinata") {
      debug::debugOptionApply(name, value);
    }
  }
  // The recording's test visitors, whatever this command line asks for.
  const auto spawn = info.options.find("spawnPinata");
  debug::debugSpawnConfigure(spawn != info.options.end() ? spawn->second : std::string());
}

// A test option a route set in the recorded run, "<name>=<value>", set again.
void PlayTestOption(const State& state, const std::string& text) {
  const size_t equals = text.find('=');
  if (equals == std::string::npos || !debug::debugOptionApply(std::string_view(text).substr(0, equals), std::string_view(text).substr(equals + 1))) {
    platform::LogWarn("replay: frame {}: the route's test option \"{}\" could not be set again", state.frame.load(), text);
  }
}

int32_t StartReplay(State& state) {
  Player& player = state.player;
  const Target target = ParseTarget(state.options.replay);
  std::vector<replaySegmentInfo_s> segments = replayStoreSegments(target.playthrough);
  if (segments.empty()) {
    platform::LogError("replay: no recording {} under {}", target.playthrough, replayStoreRoot().string());
    return 2;
  }
  if (target.segment.empty() && segments.size() > 1) {
    std::vector<std::string> names;
    for (const replaySegmentInfo_s& segment : segments) {
      names.push_back(segment.name);
    }
    return detail::RunChain(state.options, target.playthrough, names);
  }
  const std::string name = target.segment.empty() ? segments.front().name : target.segment;
  const auto found = std::find_if(segments.begin(), segments.end(), [&](const replaySegmentInfo_s& segment) { return segment.name == name; });
  if (found == segments.end()) {
    platform::LogError("replay: {} has no segment {}", target.playthrough, name);
    return 2;
  }
  player.info = *found;
  player.folder = replayStoreSegmentFolder(target.playthrough, name);
  std::vector<uint8_t> bytes;
  if (!platform::ReadWholeFile(player.folder / "frames.rec", bytes) || !ReadFramesFile(bytes, player.frames)) {
    platform::LogError("replay: {} has no frames file that reads", player.folder.string());
    return 2;
  }
  player.in = ByteReader(player.frames.records);
  player.fromFrame = FrameOf(player.info, target.at);
  if (!target.at.empty() && player.fromFrame < 0) {
    platform::LogWarn("replay: \"@{}\" is neither a checkpoint of {} nor a frame; it plays from its start", target.at, name);
  }

  // The game plays on a copy of the saves the segment started with, in a folder of its own.
  std::vector<uint8_t> pack;
  player.scratch = replayStoreRoot() / "scratch" / std::format("{}_{}_{}", target.playthrough, name, platform::Now());
  if (!platform::ReadWholeFile(player.folder / "saves.pack", pack) || !replayUnpackFolder(pack, player.scratch)) {
    platform::CreateDirectories(player.scratch);
    platform::LogWarn("replay: {} has no saves pack that reads; it plays from an empty saves folder", name);
  }
  platform::FileRootOptions roots;
  roots.contentRoot = platform::ContentRoot();
  roots.saveRoot = player.scratch;
  platform::FilesSetRoots(roots);

  // A setting the recording does not name came after it was made, so the recorded run played as its default does; the
  // replay takes the default rather than this program's settings file (a cheat switched on there would change the run).
  for (const settings::Setting& setting : settings::settingsAll()) {
    if (!ReplayTakesSetting(setting.name)) {
      continue;
    }
    const auto recorded = player.info.settings.find(setting.name);
    settings::settingsOverride(setting.name, recorded != player.info.settings.end() ? recorded->second : setting.defaultText);
  }
  state.random = player.info.randomSeed;
  platform::GameClockMakeVirtual();
  platform::GameClockSetWall(player.info.wall);
  SetRecordedOptions(state, player.info);
  input::SetInputPlayback(true);
  if (!state.options.trace.empty()) {
    player.trace = platform::File::Open(state.options.trace, platform::FileMode::kWrite);
    platform::CrashHandlerAddFlusher(FlushTraceOnCrash, &player.trace);
  }
  state.mode = Mode::kPlay;
  const RecordsSummary summary = SummariseRecords(player.frames.records);
  platform::LogInfo("replay: playing {}/{}: {} frames ({:.1f} s), {} ({}){}", target.playthrough, name, summary.frames, Seconds(summary.played), summary.ended ? "ended by quitting" : "ended by a crash", player.info.status, player.fromFrame >= 0 ? std::format(", fast up to frame {}", player.fromFrame) : "");
  return -1;
}

// The replay's end: no frames left.
void EndPlayback(Player& player, bool byQuit) {
  player.ended = true;
  player.endedByQuit = byQuit;
  platform::RequestQuit();
}

void PlayFramePump(State& state, replayWindowSize_s& size) {
  Player& player = state.player;
  if (player.ended) {
    platform::RequestQuit();
    return;
  }
  // Up to the frame asked for, the frames go as fast as they can (v-sync and the frame limit off, a hidden window unpaced).
  if (state.frame.load() == 0 && player.fromFrame > 0) {
    render::renderDeviceSetVsync(false);
    render::renderDeviceSetFrameLimit(0);
  }
  ByteReader& in = player.in;
  for (;;) {
    if (in.AtEnd()) {
      platform::LogInfo("replay: the recording's frames end after frame {}, where its run {}", state.frame.load() - 1, player.info.status == "crashed" ? "crashed" : "stopped");
      EndPlayback(player, false);
      return;
    }
    const uint8_t tag = in.U8();
    if (tag == kTagFrame) {
      break;
    }
    if (tag == kTagEnd) {
      platform::LogInfo("replay: the recording ends after frame {}, where its program quit", state.frame.load() - 1);
      EndPlayback(player, true);
      return;
    }
    if (!SkipRecord(in, tag)) {
      platform::LogError("replay: the frames file is broken before frame {}", state.frame.load());
      EndPlayback(player, false);
      return;
    }
  }
  if (!ReadFrameRecord(in, player.lastStepMicros, player.input, player.window, player.pointer)) {
    platform::LogError("replay: frame {} does not read", state.frame.load());
    EndPlayback(player, false);
    return;
  }
  // The test options a route set before this frame's clock moved on, set again at the same point.
  for (;;) {
    ByteReader probe = in;
    if (probe.AtEnd() || probe.U8() != kTagEvent || probe.Var() != static_cast<uint64_t>(EventKind::kTestOption)) {
      break;
    }
    const std::string text = probe.Text();
    in = probe;
    PlayTestOption(state, text);
  }
  // The pointer is where it was in the recorded window, so it is mapped against that window, never the replay's own.
  input::InputFrame frame = UnpackInput(player.input);
  const replayWindowSize_s& pointer = player.pointer.width != 0 ? player.pointer : player.window;
  frame.mouse.spaceWidth = static_cast<float>(pointer.width);
  frame.mouse.spaceHeight = static_cast<float>(pointer.height);
  input::ApplyInputFrame(frame);
  size = player.window;
  const Ticks advance = static_cast<Ticks>(std::max<int64_t>(player.lastStepMicros, 0)) * 1000;
  platform::GameClockAdvance(advance);
  platform::audio::AdvanceGameTime(advance);
  state.played += advance;
  SlowFrameForTest();
  if (player.fromFrame >= 0 && static_cast<int64_t>(state.frame.load()) == player.fromFrame) {
    platform::LogInfo("replay: frame {} reached", player.fromFrame);
    render::renderDeviceSetVsync(settings::settingsBool(settings::kVsync));
    render::renderDeviceSetFrameLimit(settings::settingsFrameLimit());
  }
}

// The names of the systems that differ.
std::string DifferingSystems(const Fingerprint& print, const std::vector<uint32_t>& recorded) {
  std::string names;
  for (size_t i = 0; i < kFingerprintSystems && i < recorded.size(); ++i) {
    if (print.systems[i] != recorded[i]) {
      names += names.empty() ? "" : ", ";
      names += FingerprintSystemName(static_cast<FingerprintSystem>(i));
    }
  }
  return names;
}

void PlayCheckpoint(State& state, const std::string& name) {
  Player& player = state.player;
  detail::CheckpointSaves saves;
  if (!detail::CheckpointTake(saves)) {
    platform::LogWarn("replay: frame {}: the checkpoint {} the recording took here could not be taken", state.frame.load(), name);
    ++player.checkpointsDiffered;
    return;
  }
  ++player.checkpointsChecked;
  detail::CheckpointSaves recorded;
  if (!detail::CheckpointRead(player.folder / name, recorded)) {
    return;
  }
  const bool same = recorded.garden == saves.garden && recorded.profile == saves.profile;
  if (same) {
    platform::LogInfo("replay: frame {}: checkpoint {} taken again; its saves match the recording's byte for byte", state.frame.load(), name);
    return;
  }
  ++player.checkpointsDiffered;
  // Where each differs first, and this replay's saves beside its log to compare with the recording's.
  const auto first = [](const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
    const auto mismatch = std::mismatch(a.begin(), a.end(), b.begin(), b.end());
    if (mismatch.first == a.end() && mismatch.second == b.end()) {
      return std::string("the same");
    }
    size_t count = a.size() > b.size() ? a.size() - b.size() : b.size() - a.size();
    for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) {
      count += a[i] != b[i] ? 1 : 0;
    }
    return std::format("{} bytes, the first at {:#x} of {} (recorded {})", count, mismatch.first - a.begin(), b.size(), a.size());
  };
  platform::LogWarn("replay: frame {}: checkpoint {} taken again; its saves differ from the recording's: the garden's {}, the profile's {}", state.frame.load(), name, first(recorded.garden, saves.garden), first(recorded.profile, saves.profile));
  const std::filesystem::path log = platform::LogFilePath();
  platform::WriteWholeFile(log.parent_path() / std::format("{}_garden.sav", name), saves.garden);
  platform::WriteWholeFile(log.parent_path() / std::format("{}_profile.sav", name), saves.profile);
}

// A game option of the PC settings screen set as the recording's screen set it, found by its label.
void SetGameOption(std::string_view label, double value) {
  for (std::vector<settings::GameOption> options : {settings::settingsGameVideoOptions(), settings::settingsGameAudioOptions(), settings::settingsGameControlOptions(), settings::settingsGameBudgetOptions()}) {
    for (settings::GameOption& option : options) {
      if (option.label == label && option.set) {
        option.set(value);
        return;
      }
    }
  }
  platform::LogWarn("replay: the recording set the game option \"{}\", which this program does not have", label);
}

void PlayEvent(State& state, EventKind kind, const std::string& text) {
  const size_t equals = text.find('=');
  switch (kind) {
    case EventKind::kCheckpoint:
      PlayCheckpoint(state, text);
      break;
    case EventKind::kSetting:
      // A change of the asset cache's settings is the recording's own run's, passed over like its value (ReplayTakesSetting).
      if (equals != std::string::npos && !AssetCacheSetting(std::string_view(text).substr(0, equals))) {
        settings::settingsSet(std::string_view(text).substr(0, equals), std::string_view(text).substr(equals + 1));
      }
      break;
    case EventKind::kGameOption:
      if (equals != std::string::npos) {
        SetGameOption(std::string_view(text).substr(0, equals), std::strtod(text.c_str() + equals + 1, nullptr));
      }
      break;
    case EventKind::kTestOption:
      PlayTestOption(state, text);
      break;
    case EventKind::kSettingsScreen:
      // Opened as the recording's was, when the game did not open it already (F11); closed as the recording's was, so
      // its opener's closed callback runs at the same frame.
      if (text == "open") {
        settings::settingsScreenOpen();
      } else if (text == "closed") {
        settings::settingsScreenCloseForReplay();
      }
      break;
    case EventKind::kPhotos:
      photos::photoGalleryPlay(text);
      break;
  }
}

// Every object's state at the end of the frame, written beside the trace (or the log) as <name>.frame<frame>.txt, to be
// compared line by line with another run's dump of the same frame.
void WriteDump(const State& state, uint64_t frame) {
  const std::string dump = FingerprintDump();
  std::filesystem::path file = state.options.trace.empty() ? platform::LogFilePath() : std::filesystem::path(state.options.trace);
  file.replace_extension(std::format(".frame{}.txt", frame));
  platform::WriteWholeFile(file, std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(dump.data()), dump.size()));
  platform::LogInfo("replay: the objects of frame {} dumped to {}", frame, file.string());
}

void PlayFrameEnd(State& state) {
  Player& player = state.player;
  if (player.ended) {
    return;
  }
  const uint64_t frame = state.frame.load();
  ByteReader& in = player.in;
  Fingerprint print;
  bool printed = false;
  while (!in.AtEnd()) {
    const uint8_t tag = in.U8();
    if (tag == kTagEvent) {
      const uint64_t kind = in.Var();
      const std::string text = in.Text();
      PlayEvent(state, static_cast<EventKind>(kind), text);
      continue;
    }
    if (tag != kTagPrint && tag != kTagPrintFull) {
      platform::LogError("replay: frame {} has no fingerprint where it should", frame);
      EndPlayback(player, false);
      return;
    }
    print = FingerprintTake();
    printed = true;
    bool differs = false;
    std::string systems;
    if (tag == kTagPrint) {
      differs = in.U16() != print.Combined();
    } else {
      const uint64_t objects = in.Var();
      std::vector<uint32_t> recorded(static_cast<size_t>(in.Var()));
      for (uint32_t& system : recorded) system = in.U32();
      systems = DifferingSystems(print, recorded);
      differs = !systems.empty();
      if (differs && !player.systemsNamed) {
        player.systemsNamed = true;
        platform::LogWarn("replay: frame {}: the systems that differ: {} ({} objects, the recording had {})", frame, systems, print.objects, objects);
      }
    }
    ++player.checked;
    if (differs) {
      ++player.differences;
      if (player.firstDifference < 0) {
        player.firstDifference = static_cast<int64_t>(frame);
        platform::LogWarn("replay: frame {} differs from the recording first{}", frame, systems.empty() ? " (the next full fingerprint names the systems)" : std::format(": {}", systems));
        WriteDump(state, frame);
      }
    }
    break;
  }
  if (!printed) {
    print = FingerprintTake();
  }
  if (player.trace.IsOpen()) {
    ByteWriter out;
    out.U64(frame);
    out.U32(print.objects);
    out.U32(static_cast<uint32_t>(kFingerprintSystems));
    for (const uint32_t system : print.systems) out.U32(system);
    player.trace.Write(out.Bytes().data(), out.Size());
    if (frame % kFullPrintEvery == 0) player.trace.Flush();
  }
  if (state.options.dumpFrame >= 0 && static_cast<int64_t>(frame) == state.options.dumpFrame) {
    WriteDump(state, frame);
  }
  if (state.options.stopFrame >= 0 && static_cast<int64_t>(frame) >= state.options.stopFrame) {
    platform::LogInfo("replay: stopped at frame {} as asked", frame);
    EndPlayback(player, true);
  }
}

// How the mods of a run differ from the ones a recording was made with, one mod after the other.
std::string ModsDifference(const replaySegmentInfo_s& recorded, const replayMods_s& now) {
  std::string text;
  const auto named = [](const auto& mod) { return mod.version.empty() ? mod.folder : mod.folder + " " + mod.version; };
  const auto say = [&text](const std::string& what) { text += (text.empty() ? "" : "; ") + what; };
  for (const replayModInfo_s& mod : recorded.mods) {
    const auto found = std::ranges::find(now.mods, mod.folder, &replayMods_s::Mod::folder);
    if (found == now.mods.end()) {
      say(named(mod) + " is missing");
    } else if (found->version != mod.version) {
      say(std::format("{} is version {} and was {}", mod.folder, found->version, mod.version));
    } else if (found->hash != mod.hash) {
      say(std::format("{} has changed since, or its settings have", mod.folder));
    }
  }
  for (const replayMods_s::Mod& mod : now.mods) {
    if (std::ranges::find(recorded.mods, mod.folder, &replayModInfo_s::folder) == recorded.mods.end()) {
      say(named(mod) + " was not there");
    }
  }
  if (text.empty()) {
    say("they load in another order");
  }
  return recorded.modSet.empty() ? text + " (it was made without mods: play it with --mods off)" : text;
}

int32_t ClosePlayback(State& state) {
  Player& player = state.player;
  player.trace.Close();
  if (player.firstDifference < 0) {
    platform::LogInfo("replay: {} frames played, their fingerprints matched the recording's on every one{}", player.checked, player.checkpointsChecked != 0 ? std::format("; {} checkpoints taken again, {} differed", player.checkpointsChecked, player.checkpointsDiffered) : "");
  } else {
    platform::LogWarn("replay: {} frames played, {} differed from the recording, the first at frame {}", player.checked, player.differences, player.firstDifference);
  }
  platform::SaveFilesWaitAll();
  std::error_code error;
  std::filesystem::remove_all(player.scratch, error);
  return player.firstDifference < 0 ? 0 : kDifferedExitCode;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// The interface
// ---------------------------------------------------------------------------------------------------------------------

int32_t replayStart(const replayOptions_s& options) {
  State& state = TheState();
  state.options = options;
  state.saveRoot = platform::SaveRoot();
  replayStoreSetSaveRoot(state.saveRoot);
  if (!options.compare.empty()) {
    return detail::RunCompare(options);
  }
  if (!options.replay.empty()) {
    return StartReplay(state);
  }
  Continuation continuation;
  const bool continuing = !options.continuation.empty() && ParseContinuation(options.continuation, continuation);
  const bool record = options.record == replayOptions_s::Record::kOn || (options.record == replayOptions_s::Record::kDefault && kRecordsByDefault && !options.scripted) || continuing;
  if (record) {
    StartRecording(state, continuing ? &continuation : nullptr);
  } else {
    platform::LogInfo("replay: this run is not recorded ({})", options.record == replayOptions_s::Record::kOff ? "--record off" : kRecordsByDefault ? "an input script drives it; --record on records it" : "this build records none; --record on records it");
  }
  return -1;
}

void replaySetMods(const replayMods_s& mods) {
  State& state = TheState();
  if (state.mode == Mode::kRecord && !mods.identity.empty()) {
    replaySegmentInfo_s& info = state.recorder.info;
    info.modSet = mods.identity;
    for (const replayMods_s::Mod& mod : mods.mods) {
      info.mods.push_back({mod.folder, mod.version, mod.hash});
    }
    replayStoreWriteSegment(state.recorder.folder, info);
  }
  if (state.mode != Mode::kPlay || state.player.info.modSet == mods.identity) {
    return;
  }
  const replaySegmentInfo_s& info = state.player.info;
  platform::LogError("replay: {}/{} cannot be played with these mods: {}", info.playthrough, info.name, ModsDifference(info, mods));
  std::error_code error;
  std::filesystem::remove_all(state.player.scratch, error);
  platform::LogCloseFile();
  std::fflush(stdout);
  std::fflush(stderr);
  QuickExit(kExitOtherMods);
}

int32_t replayShutdown() {
  State& state = TheState();
  if (state.mode == Mode::kRecord) {
    CloseRecording(state);
  } else if (state.mode == Mode::kPlay) {
    return ClosePlayback(state);
  }
  return 0;
}

bool replayRecording() {
  return TheState().mode == Mode::kRecord;
}

bool replayPlaying() {
  return TheState().mode == Mode::kPlay;
}

bool replayFramesStarted() {
  return TheState().framesStarted.load(std::memory_order_acquire);
}

uint64_t replayFrame() {
  return TheState().frame.load(std::memory_order_acquire);
}

void replayFramePump(replayWindowSize_s& size) {
  State& state = TheState();
  if (state.mode == Mode::kOff) {
    return;
  }
  if (!state.framesStarted.load()) {
    StartFrames(state);
  } else {
    state.frame.fetch_add(1);
  }
  if (state.mode == Mode::kRecord) {
    RecordFramePump(state, size);
  } else {
    PlayFramePump(state, size);
  }
  replayLockstepRun(LockstepWorker::kImap);
  replayLockstepRun(LockstepWorker::kVision);
}

void replayFrameEnd() {
  DETIP_ZONE("replayFrameEnd");
  const profile::FrameStatScope stat(profile::FrameStat::kFrameEnd);
  State& state = TheState();
  if (state.mode == Mode::kOff || !state.framesStarted.load()) {
    return;
  }
  if (state.mode == Mode::kRecord) {
    RecordFrameEnd(state);
  } else {
    PlayFrameEnd(state);
  }
}

namespace {

// An event of the frame kept among its records (a recording only).
void NoteEvent(EventKind kind, std::string_view text) {
  State& state = TheState();
  if (state.mode != Mode::kRecord) {
    return;
  }
  std::lock_guard lock(state.recorder.mutex);
  state.recorder.pending.U8(kTagEvent);
  state.recorder.pending.Var(static_cast<uint64_t>(kind));
  state.recorder.pending.Text(text);
}

}  // namespace

void replayNoteSetting(std::string_view name, std::string_view value) {
  NoteEvent(EventKind::kSetting, std::format("{}={}", name, value));
}

void replayNoteSettingsScreen(bool open) {
  NoteEvent(EventKind::kSettingsScreen, open ? "open" : "closed");
}

bool replaySettingsScreenNoted() {
  return TheState().player.info.settingsScreenNoted;
}

void replayNotePhotos(std::string_view event) {
  NoteEvent(EventKind::kPhotos, event);
}

bool replayPhotosNoted() {
  return TheState().player.info.photosNoted;
}

void replayNoteGameOption(std::string_view label, double value) {
  NoteEvent(EventKind::kGameOption, std::format("{}={:.17g}", label, value));
}

void replayNoteTestOption(std::string_view name, std::string_view value) {
  State& state = TheState();
  if (state.mode == Mode::kRecord) {
    state.recorder.testOptions.emplace_back(std::string(name), std::string(value));
  }
}

bool replayRandomBytes(uint8_t* buffer, uint32_t size) {
  State& state = TheState();
  if (state.mode == Mode::kOff) {
    return false;
  }
  std::lock_guard lock(state.randomMutex);
  for (uint32_t i = 0; i < size; i += 8) {
    const uint64_t value = NextRandom(state.random);
    std::memcpy(buffer + i, &value, std::min<uint32_t>(8, size - i));
  }
  return true;
}

namespace detail {

void Abandon() {
  State& state = TheState();
  if (state.mode != Mode::kRecord) {
    return;
  }
  Recorder& recorder = state.recorder;
  recorder.writer.Stop();
  {
    std::lock_guard file(recorder.fileMutex);
    std::lock_guard lock(recorder.mutex);
    recorder.frames.Close();
    recorder.pending.Clear();
    recorder.unwritten.clear();
  }
  state.mode = Mode::kOff;
  std::error_code error;
  std::filesystem::remove_all(recorder.folder, error);
  replayStoreWriteIndex(recorder.info.playthrough);
  platform::LogInfo("replay: this run's segment {} is dropped: the continuation from a checkpoint takes its place", recorder.info.name);
}

const replaySegmentInfo_s* RecordingSegment() {
  State& state = TheState();
  return state.mode == Mode::kRecord ? &state.recorder.info : nullptr;
}

const replayOptions_s& Options() {
  return TheState().options;
}

const std::filesystem::path& RealSaveRoot() {
  return TheState().saveRoot;
}

}  // namespace detail

}  // namespace detip::native::replay
