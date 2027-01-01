// app_boot_xenon, native: the console boot (stage 1 game/app/app_boot/app_boot_xenon.cpp): the build stamp and the
// boot movies (the ratings screen and the publisher and developer logos), cached in memory and played on the movie
// thread while the game loads.

#include "core/native.h"
#include "core/profile.h"
#include "game/anim/anim_table_ida.h"
#include "game/app/app.h"
#include "game/app/app_pending.h"
#include "game/asset/asset.h"
#include "game/fs/fs.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/loc/loc.h"
#include "game/net/net_deadreckoning.h"
#include "game/pad/pad.h"
#include "game/pad/pad_types.h"
#include "game/render/render_device.h"
#include "game/thread/thread.h"
#include "platform/platform_thread.h"
#include "platform/platform_win32.h"

namespace detip::native::app {

namespace {

// The thread slot the movie thread takes (the guest's TLS thread id, Me_138.hThreadIdValue).
constexpr uint32_t kMovieThreadId = 7;

constexpr const char* kEsrbMovieFormat = "aid_movie_pinata_esrb_%s";              // 0x82113078
constexpr const char* kMgsMovie = "aid_movie_pinata_intro_mgs";                   // 0x82112F78
constexpr const char* kRareMovie = "aid_movie_pinata_intro_rare_logohedgehog";    // 0x82112FF8

// The bytes of a movie's file name and of an aid's text.
constexpr uint32_t kFileNameSize = 260;
constexpr uint32_t kAidSize = 128;

// The XMV player's states that end a boot movie.
constexpr int32_t kXmvStatusFinished = 1;
constexpr int32_t kXmvStatusError = 7;

// mePlayVideo's frame: the post colour target cleared to black, all of it (ClearF's flags 0x3F), at depth 1; then the
// wait between frames, as the original slept.
constexpr uint32_t kClearAll = 0x3F;
constexpr float kBlack[4] = {0.0f, 0.0f, 0.0f, 0.0f};
constexpr float kClearDepth = 1.0f;
constexpr uint32_t kFrameSleepMilliseconds = 30;

// The buttons whose release skips a movie the pad may skip: START and A (XINPUT_GAMEPAD_START, _A).
constexpr uint32_t kSkipButtons = 0x1010;
constexpr uint32_t kXmvCallbackStatus = 2;

// The status callback as the movie player calls it, with the boot movie as its context.
void BootStatusCallback(void* context) {
  movieBootStatusCallback(static_cast<appBootXenonMovie_s*>(context));
}

// Whether the pad's buttons released this frame (its history's current page) include START or A.
bool SkipPressed(const void* pad) {
  const auto* const info = static_cast<const pad::padInfo_s*>(pad);
  const pad::padHistory_s& history = info->history;
  return (history.history[history.currentPage].released & kSkipButtons) != 0;
}

// A movie read into memory whole: its file name from the aid, then the file loaded.
struct CachedMovie {
  void* data = nullptr;
  uint32_t size = 0;
};

void CacheMovie(const appBootXenonMovie_s* movie, const char* aid, CachedMovie* cached) {
  DETIP_ZONE("cache boot movie");
  char fileName[kFileNameSize];
  movie::meGetFileNameForMovieCopy(movie->moviePlayer, aid, fileName);
  fs::fsLoadFile(fileName, &cached->data, &cached->size);
}

// A cached movie played (the pad may skip it) and its memory freed.
void PlayCachedMovie(appBootXenonMovie_s* movie, const CachedMovie& cached, void* pad) {
  mePlayVideo(movie, cached.data, cached.size, pad);
  gl::glMemFree(cached.data);
}

}  // namespace

// build_2678_jameslaw(): stamps the build (main_ReleaseNotOptBuild). Returns 0.
int32_t build_2678_jameslaw() {
  main_ReleaseNotOptBuild();
  return 0;
}
DETIP_NATIVE(sub_821C4778, build_2678_jameslaw);

// mePlayVideos(movie): the movie thread: every boot movie loaded into memory first, then played in turn; only the last
// one (the developer logo) can be skipped with the pad. The ratings screen (in the language's version) comes first when
// main's flag at 0x82C33D48 asks for it. Returns 0.
uint32_t mePlayVideos(appBootXenonMovie_s* movie) {
  thread::threadMainSetCurrentSlot(kMovieThreadId);
  CachedMovie first;
  CachedMovie second;
  CachedMovie last;
  if (appMainGetDemoMode() != 0) {
    char esrbAid[kAidSize];
    asset::assetIdPrintf(esrbAid, kEsrbMovieFormat, loc::locMainGetWorkspace().languagePrefix);
    CacheMovie(movie, esrbAid, &first);
    CacheMovie(movie, kMgsMovie, &second);
    CacheMovie(movie, kRareMovie, &last);
    appMainGetStatics()->finishedCachingMovies = 1;
    PlayCachedMovie(movie, first, nullptr);
    PlayCachedMovie(movie, second, nullptr);
  } else {
    CacheMovie(movie, kMgsMovie, &first);
    CacheMovie(movie, kRareMovie, &last);
    appMainGetStatics()->finishedCachingMovies = 1;
    PlayCachedMovie(movie, first, nullptr);
  }
  PlayCachedMovie(movie, last, movie->pad);
  return 0;
}
DETIP_NATIVE(sub_821C47A0, mePlayVideos);

// mePlayVideo(movie, data, size, pad): one boot movie in memory played on the movie thread, which takes the render
// device for it: its status callback set to movieBootStatusCallback, the player made, then each frame the pads read,
// the post colour target cleared, the movie's next frame rendered and presented, until the callback says it finished;
// once the front end has loaded (appBootGetMovieSkipAllowed) the pad, when given, skips it with START or A. The
// callback cleared and the player released at the end, the device let go. The original also cleared and set again a
// field of the device's (+0x2E4C, its top bits) around the loop, which only the console's GPU read.
void mePlayVideo(appBootXenonMovie_s* movie, void* data, uint32_t size, void* pad) {
  gpu::D3DDevice* const device = render::renderGetDevice();
  if (device != nullptr) {
    *gpu::D3DDeviceGetOwnerThread(device) = platform::CurrentThreadId();
  }
  movie::moviePlayerWmv_s* const player = movie->moviePlayer;
  player->statusCallbackContext = movie;
  player->statusCallback = BootStatusCallback;
  if (player->player != nullptr) {
    platform::XmvPlayerSetCallback(player->player, kXmvCallbackStatus, BootStatusCallback, movie);
  }
  movie::moviePlayerWmvPlayMemory(player, data, size);
  movie->finished = 0;
  do {
    pad::padHardwareTick(0);
    pad::padManagerTick();
    if (*appBootGetMovieSkipAllowed() != 0 && pad != nullptr && SkipPressed(pad)) {
      movie->finished = 1;
      continue;
    }
    render::SetPostColourRenderTarget();
    render::ClearTarget(kClearAll, kBlack, kClearDepth, 0);
    movie::moviePlayerWmvRenderFrame(player);
    if (movie->finished == 0) {
      video::videoMainAfterRender(0, 0);
      platform::SleepMilliseconds(kFrameSleepMilliseconds);
    }
  } while (movie->finished == 0);
  if (device != nullptr) {
    *gpu::D3DDeviceGetOwnerThread(device) = 0;
  }
  movie::moviePlayerWmvSetStatusCallback(player, nullptr, nullptr);
  movie::moviePlayerWmvRelease(player);
}
DETIP_NATIVE(sub_821C49B0, mePlayVideo);

// movieBootStatusCallback(movie) (beta: meMovieStatusCallback): the movie player's status callback: the movie counts as
// finished, and a frame is presented, once the player is gone, finished or failed.
void movieBootStatusCallback(appBootXenonMovie_s* movie) {
  platform::XmvPlayer_s* player = movie::moviePlayerWmvGetXmvPlayer(movie->moviePlayer);
  if (player != nullptr) {
    int32_t status = 0;
    platform::XmvPlayerGetStatus(player, &status);
    if (status != kXmvStatusFinished && status != kXmvStatusError) {
      return;
    }
  }
  movie->finished = 1;
  video::videoMainAfterRender(1, 0);
}
DETIP_NATIVE(sub_821C4BD0, movieBootStatusCallback);

}  // namespace detip::native::app
