// title_tune_check: the title theme started the way the title screen starts it, from the ambient tune controller's
// creation and tick down to the output device, with the game's own code at every step
// (docs/native_progress_title_audio.md, The check from the controller).
//
// title_theme_check plays the cue straight through fwaudio's C interface. This check goes the whole way the game goes:
// it links the game library with the link stubs, as the native program does, and runs
//
//   1. the boot's pieces the sound and the controller need, as main_ReleaseNotOptBuild does them: the main thread's
//      slot, the thread messages and the heaps, the asset database and manager over the install, the asset reference
//      table (appMainInit's gameAssetRefRegisterNewAssetRef), the class name table (debugHookProjectInit's
//      objDefInitGameExtensions) and the class getters the controller needs (scene controller and ambient tune);
//   2. audioMainInit, the game's own: the settings asset, both sound projects;
//   3. the title scene as far as the controller reads it: a garden slot (app scene unit of type 1) holding a scene whose
//      pinata workspace has a garden with its clock, the front end's frozen count raised as the frontend controller
//      raises it;
//   4. the controller made from its parameters asset (sceneControlInsertController, as the scene's controller list
//      makes it), inserted and begun (sceneMainPostTickScenePart1);
//   5. each frame: the controllers ticked (sceneMainPinataTickPlay's loop), the scene's streams ticked (sceneStreamTick,
//      from sceneMainPostTickScene), audioMainTick and assetManTick (appMainTickPreDraw and appMainDraw), the mixer.
//
// The scene is made by hand, not by sceneCreate and the front end's script: those are the game's stops before the
// title scene (docs/native_progress_title_audio.md 6a), and the controller only reads the fields set here.
//
// What it reports, and fails without:
//
//   * created: the controller made (class entitySceneControlPinataAmbientTune) and registered as the music player;
//   * picked: its tune list is the frontend list (the frozen count up) holding the title theme;
//   * started: its main stream pushed on the scene's tune stack, the stream's cue the title theme, playing;
//   * heard: the mixer's streams read the theme's frames and the front pair's peak is above silence;
//   * native: no link stub ran from audioMainInit on (the stubs log "not native yet: <name>" once each; the check reads
//     its own log back). Stubs the boot pieces hit are listed but do not fail it: the game's own boot is not this
//     check's subject.
//
// It also says whether the default sound project's asset was let go during the frames: audioMainInit closes it once
// audioLoad has it, as the original does, and the asset manager's tick releases it two ticks later. fwaudio copies what
// it keeps (names into its own strings, the XSB bytes, the settings), so the theme must play on after the release.
//
// Usage: title_tune_check [<install content folder>] [--seconds <n>] [--volume <0..1>] [--hour <0..24>] [--offline]
//
// Plays through the default output device for the seconds asked (default 5) at the volume asked (default 0.3), or
// renders without a device (--offline, as ctest runs it). --hour is the garden clock's time of day (default 12).
// Exits 0 when every check passed, 1 when any failed, 77 (skipped, for ctest) when the folder holds no install.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "assets/assets.h"
#include "core/native_alloc.h"
#include "game/app/app_scene.h"
#include "game/app/app_scene_types.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ambienttune.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_types.h"
#include "game/game/game.h"
#include "game/garden/garden_types.h"
#include "game/gl/gl.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_main.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/thread/thread.h"
#include "game/ui/ui_game.h"
#include "platform/platform.h"
#include "platform/platform_audio.h"
#include "platform/platform_log.h"
#include "platform/platform_thread.h"

// The install ctest points the check at (tests/CMakeLists.txt); none when the file is compiled on its own.
#ifndef DETIP_TITLE_TUNE_INSTALL
#define DETIP_TITLE_TUNE_INSTALL ""
#endif

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace app = detip::native::app;
namespace asset = detip::native::asset;
namespace audio = detip::native::audio;
namespace mixer = detip::native::platform::audio;
namespace platform = detip::native::platform;
namespace scene = detip::native::scene;
namespace tune = detip::native::entity::scenecontrol;

constexpr int kSkipped = 77;

// The title theme, MUSstartscreen_startscreen: the one cue of the frontend tune lists (docs/re/audio.md 6.2).
constexpr uint32_t kTitleThemeToken = 0xF2AAD636u;  // 4071282230
constexpr double kThemeRate = 44100.0;

// The names the game opens these by.
constexpr const char* kParamsAid = "aid_objparams_pinata_scenecontrol_ambienttune";
constexpr const char* kDefaultAssetRef = "aid_misc_common_gameassetref_default";  // appMainInit's table (0x82119AA0)
constexpr const char* kDefaultProject = "aid_xcuelist_pinata_default";

// The installed content database as main_ReleaseNotOptBuild registers it ("packed\", index 2, flags 0x6000FF, read
// from the index).
constexpr const char* kDebugPackedFolder = "packed\\";
constexpr uint32_t kDebugDbIndex = 2;
constexpr uint32_t kDebugDbFlags = 0x6000FF;

// The garden slot: app scene unit 0, of type 1 (the main garden), as the title screen loads.
constexpr uint32_t kGardenUnit = 0;
constexpr int32_t kAppSceneGarden = 1;

// The garden clock as gardenMain's MakeTime starts it: a hundredth of a second behind, 120 clock seconds per second,
// enabled.
constexpr float kClockLastBehind = 0.01f;
constexpr float kClockTimeScale = 120.0f;
constexpr float kSecondsPerHour = 3600.0f;

constexpr double kFrameSeconds = 1.0 / 60.0;
constexpr float kSilence = 1.0f / 32768.0f;
constexpr uint32_t kRenderChunk = 800;  // 1/60 s at 48 kHz

// The log line a link stub writes, and the phase marks the check writes between its steps.
constexpr std::string_view kStubMark = "not native yet: ";
constexpr std::string_view kPhaseMark = "title_tune_check phase: ";

struct Options {
  fs::path content;
  double seconds = 5.0;
  float volume = 0.3f;
  float hour = 12.0f;
  bool offline = false;
};

bool ParseOptions(int argc, char** argv, Options& options) {
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "--seconds" && i + 1 < argc) options.seconds = std::atof(argv[++i]);
    else if (arg == "--volume" && i + 1 < argc) options.volume = static_cast<float>(std::atof(argv[++i]));
    else if (arg == "--hour" && i + 1 < argc) options.hour = static_cast<float>(std::atof(argv[++i]));
    else if (arg == "--offline") options.offline = true;
    else if (!arg.starts_with("--") && options.content.empty()) options.content = arg;
    else return false;
  }
  return true;
}

float Decibels(float level) { return level > 0.0f ? 20.0f * std::log10(level) : -999.0f; }

void Phase(const char* name) {
  platform::LogInfo("{}{}", kPhaseMark, name);
}

// The packed debug database names each asset by its aid, as main's DebugAidAsFileName does.
const char* DebugAidAsFileName(uint32_t dbId, const uint8_t* aid) {
  return reinterpret_cast<const char*>(asset::meDebugGetAid(dbId, aid));
}

// The boot's pieces the sound and the controller stand on, in main_ReleaseNotOptBuild's order.
void Boot() {
  platform::SetCurrentThreadSlot(0);
  native::thread::threadMsgInit();
  native::gl::glMemInit();
  asset::assetDbGetAssetMemory();
  asset::assetManWorkspace_s* manager = asset::assetManGetWorkspace();
  manager->isPurging = 0;
  manager->openCallback = nullptr;
  manager->tick = 1;
  asset::assetSectionInit();
  asset::assetDbDebugAdd(kDebugPackedFolder, 0, DebugAidAsFileName, 0, kDebugDbIndex, kDebugDbFlags, 1);
  native::game::gameAssetRefRegisterNewAssetRef(kDefaultAssetRef);
  native::obj::objDefInitGameExtensions();
  // The getters the guest's class table has from the start: the scene controller (the ambient tune's parent) and the
  // ambient tune, with their serialisers.
  scene::sceneControlObjClassFuncGetInstall();
  scene::sceneControlSerialiseInstall();
  tune::entitySceneControlPinataAmbientTuneInstall();
}

// The title scene as far as the controller reads it, in the garden slot: its timer running at scale 1, its streams
// reset, its pinata workspace's garden with a clock at the hour asked.
app::appScene_s* MakeTitleScene(float hour) {
  auto* titleScene = static_cast<app::appScene_s*>(native::gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(app::appScene_s))));
  titleScene->timer.scene = titleScene;
  titleScene->timer.scale = 1.0f;
  scene::sceneStreamReset(&titleScene->stream);
  auto* pinata = static_cast<scene::scenePinata_s*>(native::gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(scene::scenePinata_s))));
  pinata->scene = titleScene;
  titleScene->game = pinata;
  auto* garden = static_cast<native::garden::gardenMain_s*>(native::gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(native::garden::gardenMain_s))));
  garden->scene = titleScene;
  pinata->garden = garden;
  auto* clock = static_cast<native::pinata::pinataClockState_s*>(native::gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(native::pinata::pinataClockState_s))));
  clock->garden = garden;
  clock->time = hour * kSecondsPerHour;
  clock->lastTime = clock->time - kClockLastBehind;
  clock->timeScale = kClockTimeScale;
  clock->enableTime = 1;
  garden->time = clock;
  app::appSceneUnit_s& unit = app::appSceneGetWorkspace()->scenes[kGardenUnit];
  unit.scene = titleScene;
  unit.id = kAppSceneGarden;
  return titleScene;
}

// The controller's class table, as the scene's ticks call its slots.
const scene::sceneControlObjFunc_s* ClassOf(const scene::sceneControlObjInst_s* controller) {
  return reinterpret_cast<const scene::sceneControlObjFunc_s*>(controller->objInstance.func.get());
}

// One frame of the title scene as the game runs it: the controllers' tick and post tick (sceneMainPinataTickPlay's
// loops), the scene's streams (sceneMainPostTickScene), the sound (appMainTickPreDraw's audioMainTick) and the asset
// manager's tick (appMainDraw).
void TickFrame(app::appScene_s* titleScene) {
  native::gl::glTickerWorkspace_s* ticker = native::gl::glTickerGetWorkspace();
  ticker->secsPrev = ticker->secs;
  ticker->secs = static_cast<float>(kFrameSeconds);
  for (detip::native::ds::dsLinkedListNode_s* link = titleScene->control.sentinel.nextPtr; link != nullptr;) {
    auto* controller = reinterpret_cast<scene::sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(link) - offsetof(scene::sceneControlObjInst_s, listNode));
    link = link->nextPtr;
    ClassOf(controller)->tick(controller);
  }
  for (detip::native::ds::dsLinkedListNode_s* link = titleScene->control.sentinel.nextPtr; link != nullptr;) {
    auto* controller = reinterpret_cast<scene::sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(link) - offsetof(scene::sceneControlObjInst_s, listNode));
    link = link->nextPtr;
    ClassOf(controller)->postSceneObjTick(controller);
  }
  scene::sceneStreamTick(&titleScene->stream);
  audio::audioMainTick();
  asset::assetManTick();
}

// The link stubs that ran, from the check's log: each with the phase it ran in.
struct StubHit {
  std::string phase;
  std::string name;
};

std::vector<StubHit> ReadStubHits(const fs::path& log) {
  std::vector<StubHit> hits;
  std::ifstream in(log);
  std::string line;
  std::string phase = "start";
  while (std::getline(in, line)) {
    if (const size_t at = line.find(kPhaseMark); at != std::string::npos) {
      phase = line.substr(at + kPhaseMark.size());
    } else if (const size_t stub = line.find(kStubMark); stub != std::string::npos) {
      hits.push_back({phase, line.substr(stub + kStubMark.size())});
    }
  }
  return hits;
}

}  // namespace

int main(int argc, char** argv) {
  Options options;
  if (!ParseOptions(argc, argv, options)) {
    std::printf("usage: title_tune_check [<install content folder>] [--seconds <n>] [--volume <0..1>] [--hour <0..24>] [--offline]\n");
    return 1;
  }
  if (options.content.empty()) options.content = DETIP_TITLE_TUNE_INSTALL;
  if (!fs::exists(options.content / "audio" / "project.json") || !fs::exists(options.content / "index.csv")) {
    std::printf("title_tune_check: skipped (no install in %s)\n", options.content.string().c_str());
    return kSkipped;
  }

  // The platform and the asset service as main starts them; the log beside the program, read back for the stubs.
  const fs::path logFile = fs::absolute(argv[0]).parent_path() / "title_tune_check.log";
  platform::PlatformOptions platformOptions;
  platformOptions.files.contentRoot = options.content;
  platformOptions.openAudio = false;
  platformOptions.logFile = logFile;
  if (!platform::Init(platformOptions)) return 1;
  const bool device = !options.offline && mixer::Init();
  if (!device) mixer::InitOffline();
  mixer::SetMasterVolume(options.volume);
  native::assets::ServiceOptions assetOptions;
  assetOptions.content = platform::ContentRoot();
  assetOptions.missing = native::assets::MissingAssets::kReport;
  native::assets::ServiceInit(assetOptions);
  std::printf("title_tune_check: %s, the install %s\n", device ? "through the output device" : "rendered without a device", options.content.string().c_str());

  Phase("boot");
  Boot();

  Phase("sound");
  audio::audioMainInit();
  // What audioMainInit closed again: the default project. Its data found the same way (opened and closed once more,
  // leaving it as audioMainInit left it) to see later whether the asset manager let it go.
  void* project = asset::assetManOpen(kDefaultProject);
  if (project != nullptr) asset::assetManCloseData(project);

  Phase("controller");
  ++*native::ui::uiGameGetFrontendCount();  // the frontend controller's hold on the happy meter, as it raises it
  app::appScene_s* titleScene = MakeTitleScene(options.hour);
  uint8_t paramsAid[asset::kAidSize];
  asset::statsCommonGetStatsAidFromTag(kParamsAid, paramsAid);
  scene::sceneControlObjInst_s* controller = scene::sceneControlInsertController(paramsAid, titleScene, nullptr, 0);
  scene::sceneMainPostTickScenePart1(titleScene);
  auto* inst = reinterpret_cast<tune::entitySceneControlPinataAmbientTuneInst_s*>(controller);
  const bool created = inst != nullptr && static_cast<int32_t>(inst->base.objInstance.defId) == tune::kDefIdPinataAmbientTune && tune::entitySceneControlPinataAmbientTuneGetMusicPlayer().base.get() == inst;
  std::printf("  controller: %s (mode %d, frozen count %d)\n", created ? "made and registered as the music player" : "NOT made", inst != nullptr ? inst->mode : -1, *native::ui::uiGameGetFrontendCount());
  bool picked = false;
  if (inst != nullptr) {
    const uint32_t first = inst->dayTunes.count > 0 ? *inst->tuneCue : 0;
    picked = inst->dayTunes.count == 1 && inst->nightTunes.count == 1 && first == kTitleThemeToken;
    std::printf("  tune lists: day %d cues, night %d, the first %u; ambience day %d, night %d\n", inst->dayTunes.count, inst->nightTunes.count, first, inst->dayAmbience.count, inst->nightAmbience.count);
  }

  Phase("frames");
  mixer::TakeOutputLevels();
  const uint32_t frames = static_cast<uint32_t>(options.seconds / kFrameSeconds);
  mixer::OutputLevels total;
  std::vector<float> block(static_cast<size_t>(kRenderChunk) * mixer::kOutputChannels);
  uint32_t startedFrame = 0;
  bool started = false;
  const auto start = std::chrono::steady_clock::now();
  for (uint32_t frame = 0; frame < frames && inst != nullptr; ++frame) {
    TickFrame(titleScene);
    if (!started && inst->mainStream != -1) {
      const scene::sceneStream_s& stream = titleScene->stream.streams[inst->mainStream];
      started = stream.playing != 0 && stream.cueId == kTitleThemeToken;
      startedFrame = frame;
      std::printf("  frame %u: main stream %d, cue %u, playing %u, engine handle %u\n", frame, inst->mainStream, stream.cueId, stream.playing, stream.cue);
    }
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
  const bool projectKept = project != nullptr && asset::meFindUnitByData(project) != nullptr;
  Phase("end");

  const double playedSeconds = (frames - startedFrame) * kFrameSeconds;
  const bool heard = started && total.streamedFrames >= static_cast<uint64_t>(playedSeconds * kThemeRate * 0.5) && total.peak[mixer::kFrontLeft] > kSilence && total.peak[mixer::kFrontRight] > kSilence;
  std::printf("title theme from the controller: started at frame %u; the mixer put out %llu frames, its streams read %llu (%.1f s at 44.1 kHz); peaks", startedFrame, static_cast<unsigned long long>(total.frames), static_cast<unsigned long long>(total.streamedFrames), total.streamedFrames / kThemeRate);
  for (uint32_t c = 0; c < mixer::kOutputChannels; ++c) std::printf(" %.1f", Decibels(total.peak[c]));
  std::printf(" dB\n");
  std::printf("  the default sound project's asset after the frames: %s\n", projectKept ? "still loaded" : "released by the asset manager's tick, the theme playing on from fwaudio's own copies");

  native::assets::ServiceShutdown();  // its asset workers would hold up the exit
  platform::LogCloseFile();
  bool allNative = true;
  for (const StubHit& hit : ReadStubHits(logFile)) {
    const bool counts = hit.phase != "boot" && hit.phase != "start";
    allNative = allNative && !counts;
    std::printf("  link stub ran (%s): %s%s\n", hit.phase.c_str(), hit.name.c_str(), counts ? "" : " (boot piece, not counted)");
  }
  platform::Shutdown();

  std::printf("title_tune_check: created %s, picked %s, started %s, heard %s, native %s\n", created ? "yes" : "NO", picked ? "yes" : "NO", started ? "yes" : "NO", heard ? "yes" : "NO", allNative ? "yes" : "NO");
  return created && picked && started && heard && allNative ? 0 : 1;
}
