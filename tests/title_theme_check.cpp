// title_theme_check: the title theme played the way the game plays it, through every layer the game's call goes down,
// to the output device (docs/native_progress_title_audio.md).
//
// The title screen's ambient tune controller pushes its tune on the scene's stream stack (sceneStreamStackPushTune):
// sceneStream_meStartStream prepares the cue in 2D (audioPrepare2d), sets its volume (audioCueSetVolume) and plays it
// (audioCuePlayPrepared), and the stream stack ticks it each frame, setting its volume again, while
// audioCueGetPlayingStatus says it plays. This program does exactly those calls on fwaudio's C interface, after starting
// fwaudio as audioMainInit does (the same audioInitData, the same distance scale, wave bank time out and cue limits)
// and loading both sound projects the way the game opens them: the xcuelist loader's records handed to audioLoad. The
// cue engine (cue) and the mixer (platform::audio) underneath are the program's own, as in the game.
//
// What it reports, and fails without:
//
//   * started: the cue prepared and played (a sound handle, then audioCueGetPlayingStatus non zero, and the engine's
//     cue playing);
//   * streamed: the music bank (streamingdefault) is a streaming bank, so the theme's wav is read from disk as it
//     plays; the mixer's count of frames its stream voices read must grow with the seconds played;
//   * reached the mixer: the frames the mixer put out and the peak level of each output channel, which must be above
//     silence on the front pair (the theme is stereo).
//
// Usage: title_theme_check [<install content folder>] [--seconds <n>] [--volume <0..1>] [--offline]
//
// It plays through the default output device for the seconds asked (default 5) at the volume asked (default 0.3), and
// renders without a device when there is none or --offline is given (ctest runs it that way, so the check does not
// depend on the machine having speakers). Exits 0 when the theme started, streamed and was heard by the mixer, 1 when
// any of them failed, 77 (skipped, for ctest) when the folder holds no installed audio.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <new>
#include <string>
#include <thread>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "core/native_alloc.h"
#include "cue/cue_engine.h"
#include "lib/fwaudio/audiosystem_types.h"
#include "lib/fwaudio/audiosystemwrapper.h"
#include "lib/fwaudio/bank_types.h"
#include "lib/fwaudio/fwaudio_init_types.h"
#include "platform/platform.h"
#include "platform/platform_audio.h"
#include "platform/platform_files.h"

// The install ctest points the check at (tests/CMakeLists.txt); none when the file is compiled on its own.
#ifndef DETIP_TITLE_THEME_INSTALL
#define DETIP_TITLE_THEME_INSTALL ""
#endif

namespace detip::native::assets {
extern const Loader kLoaderXcuelist;
}

namespace detip::native::fwaudio {
audioInitData_s* audioInitData__audioInitData(audioInitData_s* self);
}  // namespace detip::native::fwaudio

// The maths library's title server enumerator (lib/maths/rand.cpp) asks the online layer for one; the platform's
// online layer has none yet (the game links a stub), so the test answers as the console offline would: no enumerator.
namespace detip::native::platform::online {
uint32_t CreateTitleServerEnumerator(const char*, uint32_t, uint32_t* handle) {
  *handle = 0xFFFFFFFFu;
  return 1167;  // ERROR_NOT_CONNECTED
}
}  // namespace detip::native::platform::online

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace audio = detip::native::audio;
namespace fwaudio = detip::native::fwaudio;
namespace mixer = detip::native::platform::audio;
namespace platform = detip::native::platform;

constexpr int kSkipped = 77;

// The title theme: the ambient tune controller's frontend cue lists (aid_misc_pinata_audio_cuelist_ambienttune_tune_
// frontendday and ..._frontendnight) hold this one cue, MUSstartscreen_startscreen (docs/re/audio.md 6.2).
constexpr uint32_t kTitleThemeToken = 0xF2AAD636u;  // 4071282230, the CRC32 of MUSSTARTSCREEN_STARTSCREEN
constexpr const char* kTitleThemeName = "MUSstartscreen_startscreen";

// The two sound projects audioMainInit and meAudioMainLoadSpeechCueList load, in that order.
constexpr const char* kProjects[] = {"aid_xcuelist_pinata_default", "aid_xcuelist_pinata_loc_speech"};

// What audioMainInit sets (game/audio/audio_main.cpp).
constexpr float kDistanceScale = 1.0f;
constexpr float kWavebankTimeOut = 15.0f;
constexpr float kMaxCueDeferTime = 0.25f;
constexpr uint32_t kMaxCuesPerFrame = 20;
constexpr uint16_t kDvdPacket = 64;
constexpr uint32_t kWavebankMemoryLimit = 0x1800000;
constexpr uint32_t kConnectionModel = 2;

constexpr double kFrameSeconds = 1.0 / 60.0;
constexpr float kSilence = 1.0f / 32768.0f;
constexpr uint32_t kRenderChunk = 800;  // 1/60 s at 48 kHz

// The game's side of fwaudio's callbacks, as plain as the test needs: memory from the heap, the frame count as the
// game time (the game gives appGetGameTicks, the audio time scale and a rate of 1), loudness as a float.
uint32_t g_frame = 0;

void* Alloc(uint32_t size) { return std::calloc(1, size); }
void Free(void* block) { std::free(block); }
constexpr std::align_val_t kStreamAlignment{2048};
void* AllocAligned(uint32_t size) { return ::operator new(size, kStreamAlignment); }
void FreeAligned(void* block) { ::operator delete(block, kStreamAlignment); }
float Loudness(int32_t loudness) { return static_cast<float>(loudness); }

void GameTime(fwaudio::audioGameTime_s* time) {
  time->frame = g_frame;
  time->seconds = 1.0f;
  time->rate = 1.0f;
}

// fwaudio's messages (its info, warnings and errors, each formatted already and handed on as "%s"), printed. The game
// gives fwaudio no message callback; the test sets one on the system after audioInit so a failure says why.
void PrintMessage(const char* format, ...) {
  va_list args;
  va_start(args, format);
  std::vprintf(format, args);
  va_end(args);
}

void NoGameObject(void*, uint32_t, detip::native::ml::mlVec*, detip::native::ml::mlVec*, detip::native::ml::mlVec*, detip::native::ml::mlVec*) {}

// audioMainInit's init data, with the test's callbacks in place of the game's (the file callbacks are left out: the
// cue engine reads the installed waves itself, and fwaudio only warns).
void StartAudio() {
  fwaudio::audioInitData_s data;
  fwaudio::audioInitData__audioInitData(&data);
  data.alloc = Alloc;
  data.free = Free;
  data.allocAligned = AllocAligned;
  data.freeAligned = FreeAligned;
  data.distanceScale = kDistanceScale;
  data.wavebankTimeOut = kWavebankTimeOut;
  data.maxCueDeferTime = kMaxCueDeferTime;
  data.wavebankMemoryLimit = kWavebankMemoryLimit;
  data.dvdPacketSizeSectors = kDvdPacket;
  data.gameObjectCallback = NoGameObject;
  data.flagDC = 1;
  data.useDistanceSlider = 1;
  data.submixVoice3DConnectionModel = kConnectionModel;
  data.cullByDistance = 1;
  data.flag9C = 0;
  data.useDoppler = 1;
  data.useReverb = 1;
  data.gameTimeCallback = GameTime;
  data.loudnessThreshold = -1;
  data.loudnessCallback = Loudness;
  data.loadWavebanksOnRequest = 1;
  data.maxCuesToPreparePerFrame = kMaxCuesPerFrame;
  audio::audioInit(&data);
  fwaudio::AudioSystem_c* system = fwaudio::AudioSystemGlobal();
  system->messageCallback = PrintMessage;
  system->systemErrorCallback = PrintMessage;
}

// Both sound projects loaded as the game loads them: the xcuelist loader's records handed to audioLoad. The loaded
// blocks are kept for the program's life, as the game keeps them while fwaudio runs.
bool LoadProjects(const fs::path& content, std::vector<native::assets::Loaded>& loaded) {
  native::assets::Index index;
  std::string why;
  if (!index.Load(content, &why)) {
    std::printf("  the install's index cannot be read: %s\n", why.c_str());
    return false;
  }
  for (const char* name : kProjects) {
    const int32_t at = index.FindName(name);
    if (at < 0 || index.Row(static_cast<uint32_t>(at)).file.empty()) {
      std::printf("  %s is not installed\n", name);
      return false;
    }
    const native::assets::IndexRow& row = index.Row(static_cast<uint32_t>(at));
    const fs::path file = content / fs::path(std::u8string(row.file.begin(), row.file.end()));
    native::assets::Loaded project;
    std::string problem;
    if (!native::assets::kLoaderXcuelist.load(native::assets::LoadRequest{row, file, index}, project, &problem)) {
      std::printf("  the xcuelist loader refused %s: %s\n", name, problem.c_str());
      return false;
    }
    const auto* records = static_cast<const fwaudio::audioDatabaseProject_s*>(project.data);
    audio::audioLoad(records, nullptr, row.aid);
    std::printf("  %s: %u wave banks, %u sound banks handed to audioLoad\n", name, records->numWavebanks, records->numSoundbanks);
    loaded.push_back(project);
  }
  return true;
}

struct Options {
  fs::path content;
  double seconds = 5.0;
  float volume = 0.3f;
  bool offline = false;
};

bool ParseOptions(int argc, char** argv, Options& options) {
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "--seconds" && i + 1 < argc) options.seconds = std::atof(argv[++i]);
    else if (arg == "--volume" && i + 1 < argc) options.volume = static_cast<float>(std::atof(argv[++i]));
    else if (arg == "--offline") options.offline = true;
    else if (!arg.starts_with("--") && options.content.empty()) options.content = arg;
    else return false;
  }
  return true;
}

float Decibels(float level) { return level > 0.0f ? 20.0f * std::log10(level) : -999.0f; }

}  // namespace

int main(int argc, char** argv) {
  Options options;
  if (!ParseOptions(argc, argv, options)) {
    std::printf("usage: title_theme_check [<install content folder>] [--seconds <n>] [--volume <0..1>] [--offline]\n");
    return 1;
  }
  if (options.content.empty()) options.content = DETIP_TITLE_THEME_INSTALL;
  if (!fs::exists(options.content / "audio" / "project.json") || !fs::exists(options.content / "index.csv")) {
    std::printf("title_theme_check: skipped (no installed audio in %s)\n", options.content.string().c_str());
    return kSkipped;
  }

  // The platform as the game starts it, the content root the install; the device, or rendering without one.
  platform::PlatformOptions platformOptions;
  platformOptions.files.contentRoot = options.content;
  platformOptions.openAudio = false;
  platformOptions.logFile.clear();
  if (!platform::Init(platformOptions)) return 1;
  bool device = !options.offline && mixer::Init();
  if (!device) mixer::InitOffline();
  mixer::SetMasterVolume(options.volume);
  std::printf("title_theme_check: %s, the install %s\n", device ? "through the output device" : "rendered without a device", options.content.string().c_str());

  StartAudio();
  std::vector<native::assets::Loaded> projects;
  if (!LoadProjects(options.content, projects)) return 1;

  // sceneStream_meStartStream's calls.
  const uint32_t cue = audio::audioPrepare2d(kTitleThemeToken, 0);
  std::printf("  audioPrepare2d(%s): handle %u\n", kTitleThemeName, cue);
  if (cue == 0) {
    std::printf("title_theme_check: FAILED, the cue was not prepared\n");
    return 1;
  }
  audio::audioCueSetVolume(cue, 1.0f);
  const uint32_t playing = audio::audioCuePlayPrepared(cue);
  std::printf("  audioCuePlayPrepared: handle %u\n", playing);

  // The frames: the stream stack's tick (its status and volume), then audioMainTick's audioTick.
  mixer::TakeOutputLevels();
  const uint32_t frames = static_cast<uint32_t>(options.seconds / kFrameSeconds);
  mixer::OutputLevels total;
  int32_t lastStatus = -1;
  uint32_t playingFrames = 0;
  std::vector<float> block(static_cast<size_t>(kRenderChunk) * mixer::kOutputChannels);
  const auto start = std::chrono::steady_clock::now();
  for (uint32_t frame = 0; frame < frames; ++frame) {
    ++g_frame;
    const int32_t status = audio::audioCueGetPlayingStatus(playing);
    if (status != lastStatus) {
      std::printf("  frame %u: audioCueGetPlayingStatus %d\n", frame, status);
      lastStatus = status;
    }
    if (status != 0) {
      ++playingFrames;
      audio::audioCueSetVolume(playing, 1.0f);
    }
    audio::audioTick(static_cast<float>(kFrameSeconds));
    mixer::Update();
    if (device) {
      std::this_thread::sleep_until(start + std::chrono::duration<double>((frame + 1) * kFrameSeconds));
    } else {
      mixer::Render(block.data(), kRenderChunk);
    }
    const mixer::OutputLevels levels = mixer::TakeOutputLevels();
    total.frames += levels.frames;
    total.streamedFrames += levels.streamedFrames;
    for (uint32_t c = 0; c < mixer::kOutputChannels; ++c) total.peak[c] = std::max(total.peak[c], levels.peak[c]);
    if ((frame + 1) % 60 == 0) {
      std::printf("  %4.1f s: mixed %llu frames, streamed %llu, peak front left %.1f dB, front right %.1f dB\n", (frame + 1) * kFrameSeconds, static_cast<unsigned long long>(levels.frames), static_cast<unsigned long long>(levels.streamedFrames), Decibels(levels.peak[mixer::kFrontLeft]), Decibels(levels.peak[mixer::kFrontRight]));
    }
  }

  // The route: the cue's voice plays into fwaudio's submix voices (the mixer's buses), not straight to the master.
  mixer::VoiceCounters counters;
  mixer::QueryVoiceCounters(&counters);
  std::printf("  the mixer now: %d source voices, %d submix voices (buses)\n", counters.source, counters.submix);

  const double seconds = frames * kFrameSeconds;
  const bool started = playingFrames > 0;
  // A stream voice reads the theme at its own 44.1 kHz; over the seconds played it must have read most of that.
  const bool streamed = total.streamedFrames >= static_cast<uint64_t>(seconds * 44100.0 * 0.5);
  const bool heard = total.peak[mixer::kFrontLeft] > kSilence && total.peak[mixer::kFrontRight] > kSilence && counters.submix > 0;
  std::printf("title theme: played %u of %u frames; the mixer put out %llu frames, its streams read %llu frames (%.1f s of the 44.1 kHz theme); peaks", playingFrames, frames, static_cast<unsigned long long>(total.frames), static_cast<unsigned long long>(total.streamedFrames), total.streamedFrames / 44100.0);
  for (uint32_t c = 0; c < mixer::kOutputChannels; ++c) std::printf(" %.1f", Decibels(total.peak[c]));
  std::printf(" dB\n");

  audio::audioCueStop(playing, 0);
  for (uint32_t frame = 0; frame < 10; ++frame) audio::audioTick(static_cast<float>(kFrameSeconds));
  platform::Shutdown();

  std::printf("title_theme_check: started %s, streamed %s, reached the mixer %s\n", started ? "yes" : "NO", streamed ? "yes" : "NO", heard ? "yes" : "NO");
  return started && streamed && heard ? 0 : 1;
}
