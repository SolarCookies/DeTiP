// net_deadreckoning, native: a remote object's position guessed between updates, moving from where it was thought to
// be to where it is heading; and the movie player the linker placed among the dead reckoning code (its source is
// game/movie).

#include "game/net/net_deadreckoning.h"

#include <bit>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/ml/ml_rest.h"
#include "game/net/net_pending.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_b3.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::net {

namespace {

constexpr float kNearTolerance = std::bit_cast<float>(0x3DCCCCCDu);  // 0x8215C720: 0.1
constexpr float kStillTolerance = 0.5f;                              // 0x820CC70C

constexpr ml::mlVec kOrigin = {0.0f, 0.0f, 0.0f};  // mlVecConstOrigin

}  // namespace

// netDeadReckoningInit(deadReckoning, currentPos, interval): both positions at currentPos (the origin without one), the
// interval set and the timer cleared.
void netDeadReckoningInit(netDeadReckoningInst_s* deadReckoning, const ml::mlVec* currentPos, float interval) {
  deadReckoning->interval = interval;
  deadReckoning->timer = 0.0f;
  if (currentPos == nullptr) {
    deadReckoning->oldPos = {0.0f, 0.0f, 0.0f};
    deadReckoning->newPos = {0.0f, 0.0f, 0.0f};
    return;
  }
  deadReckoning->oldPos = *currentPos;
  deadReckoning->newPos = *currentPos;
}
DETIP_NATIVE(sub_8224CFD8, netDeadReckoningInit);

// netDeadReckoningGenerateNewPos(deadReckoning, currentPos, newPosition): newPosition is the guess for now: currentPos
// before the move starts, oldPos blended toward newPos while timer * interval runs up to 1 (a NaN blends), newPos
// after. 1 when the guess is off currentPos by more than 0.1 across the ground (x and z).
int32_t netDeadReckoningGenerateNewPos(const netDeadReckoningInst_s* deadReckoning, const ml::mlVec* currentPos, ml::mlVec* newPosition) {
  const float t = deadReckoning->timer * deadReckoning->interval;
  if (t == 0.0f) {
    *newPosition = *currentPos;
  } else if (!(t > 1.0f)) {
    *newPosition = deadReckoning->oldPos * (1.0f - t) + deadReckoning->newPos * t;
  } else {
    *newPosition = deadReckoning->newPos;
  }
  // newPosition may be currentPos: both are read back after the stores.
  const ml::mlVec offset = {currentPos->x - newPosition->x, 0.0f, currentPos->z - newPosition->z};
  return ml::mlVecIsNearlyEqual(&offset, &kOrigin, kNearTolerance) ? 0 : 1;
}
DETIP_NATIVE(sub_8224D040, netDeadReckoningGenerateNewPos);

// netDeadReckoningUpdate(deadReckoning, actualPos, whereWeThinkWeAre, velocity): a new update. Without a velocity the
// move runs from whereWeThinkWeAre to actualPos; a velocity within 0.5 of nothing only moves the target to actualPos;
// any other starts a new move from whereWeThinkWeAre to actualPos + velocity, the timer cleared.
void netDeadReckoningUpdate(netDeadReckoningInst_s* deadReckoning, const ml::mlVec* actualPos, const ml::mlVec* whereWeThinkWeAre, const ml::mlVec* velocity) {
  if (velocity == nullptr) {
    deadReckoning->oldPos = *whereWeThinkWeAre;
    deadReckoning->newPos = *actualPos;
    return;
  }
  if (ml::mlVecIsNearlyEqual(velocity, &kOrigin, kStillTolerance)) {
    deadReckoning->newPos = *actualPos;
    return;
  }
  deadReckoning->oldPos = *whereWeThinkWeAre;
  deadReckoning->newPos = *actualPos + *velocity;
  deadReckoning->timer = 0.0f;
}
DETIP_NATIVE(sub_8224D138, netDeadReckoningUpdate);

}  // namespace detip::native::net

namespace detip::native::movie {

namespace {

constexpr float kFourByThreeHeight = 0.75f;  // 0x8212BF74
constexpr float kScreenHeight = 720.0f;      // 0x821614C0
constexpr float kFullVolume = 1.0f;          // 0x8215C734

constexpr uint32_t kSourceFile = 1;
constexpr uint32_t kSourceMemory = 3;
constexpr uint32_t kCallbackStarted = 1;
constexpr uint32_t kCallbackStatus = 2;

constexpr uint32_t kAidSize = 8;

// SUCCEEDED(hr) as 0 or 1.
int32_t Succeeded(uint32_t hr) {
  return (hr & 0x80000000u) == 0 ? 1 : 0;
}

// The movie's volume for a file: 1 unless the per movie table has the tag's stats aid (the table is read while its flag
// is set, up to its first unused entry).
float FileVolume(const char* tag) {
  float volume = kFullVolume;
  if (!moviePlayerWmvMovieTableReady()) {
    return volume;
  }
  uint8_t aid[kAidSize] = {};
  asset::statsCommonGetStatsAidFromTag(tag, aid);
  const moviePlayerWmvMovie_s* entries = moviePlayerWmvGetMovieTable();
  for (uint32_t i = 0; i < kMovieCount; ++i) {
    if (entries[i].flag == 0) {
      break;
    }
    if (std::memcmp(entries[i].aid, aid, kAidSize) == 0) {
      volume = entries[i].value;
      break;
    }
  }
  return volume;
}

// The player made from the movie's source (a file or memory), given the movie's rectangle and its two callbacks, its
// sound at the movie volume (times the file's own volume for a file) and the game's sound muted; the player, or null
// when it could not be made.
platform::XmvPlayer_s* CreatePlayer(moviePlayerWmv_s* movie, uint32_t kind, const void* source, uint32_t size, const char* tag) {
  const platform::XmvCreateParams_s parameters = {kind, source, kind == kSourceMemory ? size : 0u};
  platform::XmvPlayer_s* player = nullptr;
  if (platform::XmvPlayerCreate(&parameters, &player) < 0) {
    return nullptr;
  }
  movie->player = player;
  platform::XmvPlayerSetRectangle(player, &movie->rectangle.left);
  movie->started = 1;
  if (movie->player != nullptr) {
    platform::XmvPlayerSetCallback(movie->player, kCallbackStarted, movie->startCallback, movie->startCallbackContext);
  }
  if (movie->player != nullptr) {
    platform::XmvPlayerSetCallback(movie->player, kCallbackStatus, movie->statusCallback, movie->statusCallbackContext);
  }
  const float settingsVolume = audio::audioSettingsGetMovieVolume();
  if (kind == kSourceMemory) {
    movie->volume = settingsVolume;
  } else {
    movie->volume = FileVolume(tag) * settingsVolume;
  }
  platform::XmvPlayerSetVolume(movie->player, movie->volume);
  audio::audioVolumeSetMute(1u);
  return movie->player;
}

}  // namespace

// moviePlayerWmvRelease(movie): the movie stopped and its player released; 0 when it had none.
int32_t moviePlayerWmvRelease(moviePlayerWmv_s* movie) {
  platform::XmvPlayer_s* player = movie->player;
  movie->started = 0;
  movie->unknown_04 = 0;
  if (player == nullptr) {
    return 0;
  }
  moviePlayerWmvStop(movie);
  platform::XmvPlayerRelease(movie->player);
  movie->player = nullptr;
  return 1;
}
DETIP_NATIVE(sub_8224CCE0, moviePlayerWmvRelease);

// moviePlayerWmvSetStatusCallback(movie, callback, context): the status callback kept and given to the player when
// there is one; always 1.
int32_t moviePlayerWmvSetStatusCallback(moviePlayerWmv_s* movie, moviePlayerWmvCallback callback, void* context) {
  platform::XmvPlayer_s* player = movie->player;
  movie->statusCallback = callback;
  movie->statusCallbackContext = context;
  if (player != nullptr) {
    platform::XmvPlayerSetCallback(player, kCallbackStatus, callback, context);
  }
  return 1;
}
DETIP_NATIVE(sub_8224CD48, moviePlayerWmvSetStatusCallback);

// moviePlayerWmvRenderFrame(movie): the next frame rendered into the movie's rectangle unless it is paused; whether
// that succeeded.
//
// Natively the back buffer follows the window (game/render/render_size.h), while the console's was fixed at the boot.
// The rectangle's one writer is moviePlayerWmvSetFullscreen, which makes it the whole back buffer, so a rectangle that
// was made full screen is worked out again here from the back buffer as it is now: a window resized during a movie
// keeps the movie filling it. A player never made full screen keeps its empty rectangle.
int32_t moviePlayerWmvRenderFrame(moviePlayerWmv_s* movie) {
  if (movie->paused != 0) {
    return 0;
  }
  platform::XmvPlayer_s* player = movie->player;
  if (player == nullptr) {
    return 0;
  }
  if (movie->rectangle.right > movie->rectangle.left) {
    moviePlayerWmvSetFullscreen(movie);
  }
  platform::XmvPlayerSetRectangle(player, &movie->rectangle.left);
  return Succeeded(platform::XmvPlayerRenderNextFrame(movie->player));
}
DETIP_NATIVE(sub_8224CD90, moviePlayerWmvRenderFrame);

// moviePlayerWmvStop(movie): the sound unmuted and the player stopped; whether that succeeded (0 without a player).
int32_t moviePlayerWmvStop(moviePlayerWmv_s* movie) {
  audio::audioVolumeSetMute(0u);
  platform::XmvPlayer_s* player = movie->player;
  if (player == nullptr) {
    return 0;
  }
  return Succeeded(platform::XmvPlayerStop(player, 0u));
}
DETIP_NATIVE(sub_8224CE10, moviePlayerWmvStop);

// moviePlayerWmvPlayMemory(movie, data, size): a player made for the movie in memory, at the movie volume. The player,
// or null.
platform::XmvPlayer_s* moviePlayerWmvPlayMemory(moviePlayerWmv_s* movie, const void* data, uint32_t size) {
  return CreatePlayer(movie, kSourceMemory, data, size, nullptr);
}
DETIP_NATIVE(sub_8224CBA8, moviePlayerWmvPlayMemory);

// moviePlayerWmvPlayFile(movie, tag): a player made for the tag's movie file, at the movie volume times the tag's entry
// in the per movie volume table (1 when it has none). The player, or null.
platform::XmvPlayer_s* moviePlayerWmvPlayFile(moviePlayerWmv_s* movie, const char* tag) {
  const char* name = meGetFileNameForMovie(tag);
  return CreatePlayer(movie, kSourceFile, name, 0u, tag);
}
DETIP_NATIVE(sub_8224C9F8, moviePlayerWmvPlayFile);

// moviePlayerWmvSetFullscreen(movie): the movie's rectangle set to the whole screen on a widescreen output, else to a
// 4:3 band of the width (three quarters of the height, centred on 720 lines), and given to the player.
void moviePlayerWmvSetFullscreen(moviePlayerWmv_s* movie) {
  platform::XmvPlayer_s* player = movie->player;
  moviePlayerWmvRect_s& rect = movie->rectangle;
  if (video::videoSettingsGetWidescreen() == 0) {
    const float width = static_cast<float>(video::videoSettingsGetWidth());
    const float height = static_cast<float>(video::videoSettingsGetHeight());
    rect.left = 0;
    rect.right = ml::fpu::ConvertToInt32TowardZero(width);
    const float bandHeight = height * kFourByThreeHeight;
    const float top = (kScreenHeight - bandHeight) * 0.5f;
    const int32_t bandLines = ml::fpu::ConvertToInt32TowardZero(bandHeight);
    const int32_t topLine = ml::fpu::ConvertToInt32TowardZero(top);
    rect.bottom = static_cast<int32_t>(static_cast<uint32_t>(bandLines) + static_cast<uint32_t>(topLine));
    rect.top = topLine;
  } else {
    rect.top = 0;
    rect.left = 0;
    rect.bottom = video::videoSettingsGetHeight();
    rect.right = video::videoSettingsGetWidth();
  }
  if (player != nullptr) {
    platform::XmvPlayerSetRectangle(player, &rect.left);
  }
}
DETIP_NATIVE(sub_8224CE80, moviePlayerWmvSetFullscreen);

// meGetFileNameForMovieCopy(unused, movie, out): the movie's file name copied into out (260 bytes, strncpy_s: cut to
// fit and always terminated); 0, as strncpy_s gives on success, or its error.
int32_t meGetFileNameForMovieCopy([[maybe_unused]] moviePlayerWmv_s* unused, const char* movie, char* out) {
  constexpr uint32_t kOutSize = 260;
  const char* name = meGetFileNameForMovie(movie);
  const size_t length = std::strlen(name);
  if (length >= kOutSize) {
    out[0] = 0;
    return 34;  // ERANGE: strncpy_s clears the destination when the source does not fit
  }
  std::memcpy(out, name, length + 1);
  return 0;
}
DETIP_NATIVE(sub_8224CF78, meGetFileNameForMovieCopy);

// moviePlayerWmvGetSize(): the bytes a movie player takes, for the callers that allocate one themselves (52 on the
// guest).
uint32_t moviePlayerWmvGetSize() {
  return static_cast<uint32_t>(sizeof(moviePlayerWmv_s));
}

// moviePlayerWmvSetWindowed(player, windowed): the windowed flag, the player's word at +8 (the same word the release
// and pause code call paused).
void moviePlayerWmvSetWindowed(moviePlayerWmv_s* player, uint32_t windowed) {
  player->paused = windowed;
}

xmvPlayer_s* moviePlayerWmvGetXmv(const moviePlayerWmv_s* player) {
  return player->player;
}

xmvPlayer_s* moviePlayerWmvGetXmvPlayer(const moviePlayerWmv_s* player) {
  return player->player;
}

void moviePlayerWmvSetFrameCallback(moviePlayerWmv_s* player, moviePlayerWmvCallback callback, void* context) {
  player->startCallback = callback;
  player->startCallbackContext = context;
}

float* moviePlayerWmvVolume(moviePlayerWmv_s* player) {
  return &player->volume;
}

int32_t* moviePlayerWmvUnknown08(moviePlayerWmv_s* player) {
  return reinterpret_cast<int32_t*>(&player->paused);
}

uint32_t* moviePlayerWmvGetTimerWanted(moviePlayerWmv_s* player) {
  return &player->started;
}

uint32_t* moviePlayerWmvGetPlaying(moviePlayerWmv_s* player) {
  return &player->unknown_04;
}

void xmvPlayerGetStatus(xmvPlayer_s* xmv, int32_t* status) {
  platform::XmvPlayerGetStatus(xmv, status);
}

void xmvPlayerSetCallback(xmvPlayer_s* xmv, uint32_t kind, moviePlayerWmvCallback callback, void* context) {
  platform::XmvPlayerSetCallback(xmv, kind, callback, context);
}

void xmvPlayerSetVolume(xmvPlayer_s* xmv, float volume) {
  platform::XmvPlayerSetVolume(xmv, volume);
}

}  // namespace detip::native::movie
