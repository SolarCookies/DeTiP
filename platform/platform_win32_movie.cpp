// platform_win32: the console's movie player (XMediaCreateXmvPlayer and IXMediaXmvPlayer, platform_win32.h) on the
// movie decoder (platform_movie.h).
//
// A player opens its movie on a thread of its own as soon as it is made, and decodes ahead of what is shown: up to
// kPicturesAhead pictures, and the sound into a mixer Feed. The game drives it as it drove the console's: each
// RenderNextFrame shows the picture that is due on the movie's clock (handing it to the MovieScreen, which draws it into
// the player's rectangle of the frame being built) and tells the callbacks what happened.
//
// The clock starts at the first RenderNextFrame that has a picture to show, and the sound starts with it, so the two
// begin together; from then the clock is the wall clock. A frame the game was too slow to show is skipped, but still
// counted for the frame callback, whose count the subtitles go by.
//
// A recorded or replayed run (platform_time.h, the game clock virtual) plays a movie that starts once the frames run on
// the game clock instead: the clock starts at the first RenderNextFrame (once the decoder has opened the movie), the
// frame callback is told the frames the movie's frame rate makes due, and the movie stops when the game clock passes its
// length. When it ends, and so when the game goes on, is then the same on every run, whatever the decoder and the sound
// device did; only which picture is shown (and the sound, still played on the device's clock) can differ. A movie the
// boot plays keeps the wall clock, as the game clock stands still through the boot.
//
// States, as the game reads them (sharedVideoStatusCallback, movieBootStatusCallback, the intro video): 1 not started,
// 3 playing, 7 stopped. The status callback (kind 2) is told of each change from inside RenderNextFrame: playing at the
// first call, stopped at the call after the last picture's time has passed and the sound has played out (which answers
// S_FALSE, nothing more to show). Stop makes the player stopped at once; the next RenderNextFrame tells the callback. A
// status callback told of the end may release the player, so the player is never touched after that call. The frame
// callback (kind 1) is told once for every frame of the movie that comes due.
//
// A movie that cannot be opened (not installed, or no decoder) plays as a movie without frames: playing, then stopped,
// so the game goes on as it would after the movie.

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <deque>
#include <format>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <thread>
#include <vector>

#include "platform/platform_audio.h"
#include "platform/platform_log.h"
#include "platform/platform_movie.h"
#include "platform/platform_thread.h"
#include "platform/platform_time.h"
#include "platform/platform_win32_internal.h"

namespace detip::native::platform {

namespace {

using Clock = std::chrono::steady_clock;

constexpr int32_t kStatusNotStarted = 1;
constexpr int32_t kStatusPlaying = 3;
constexpr int32_t kStatusStopped = 7;
constexpr uint32_t kCallbackFrame = 1;
constexpr uint32_t kCallbackStatus = 2;
constexpr uint32_t kHresultOk = 0;
constexpr uint32_t kHresultFalse = 1;
constexpr int32_t kHresultInvalidArgument = static_cast<int32_t>(0x80070057u);
constexpr uint32_t kSourceFile = 1;
constexpr uint32_t kSourceMemory = 3;

constexpr size_t kPicturesAhead = 8;           // about a quarter second at 30 frames a second
constexpr double kSoundAheadSeconds = 2.0;     // what the feed holds that has not been played
constexpr auto kFeedWait = std::chrono::milliseconds(5);
constexpr int64_t kEndGrace = 2 * movie::kTicksPerSecond;  // a movie whose sound never ends is over this long after its last picture
constexpr uint32_t kMasterChannels = audio::kOutputChannels;

movie::MovieScreen*& Screen() {
  static movie::MovieScreen* screen = nullptr;
  return screen;
}

}  // namespace

namespace movie {

void SetMovieScreen(MovieScreen* screen) {
  Screen() = screen;
}

MovieScreen* GetMovieScreen() {
  return Screen();
}

}  // namespace movie

struct XmvPlayer_s {
  struct Callback {
    void (*function)(void* context) = nullptr;
    void* context = nullptr;
  };

  // What the game sets and reads; the game's threads only.
  std::string name;  // for the log
  std::array<int32_t, 4> rectangle = {};
  Callback frame;
  Callback status;
  float volume = 1.0f;
  int32_t state = kStatusNotStarted;
  bool endTold = false;  // the status callback has been told the movie stopped

  // The presentation; the game's threads only.
  bool clockRunning = false;
  bool followsGame = false;  // the clock is the game clock (a recorded or replayed run's frames), else the wall clock
  Clock::time_point clockStart;
  Ticks gameStart = 0;       // the game clock at the clock's start, when it follows the game
  int64_t clockBase = 0;     // the movie time the clock started at: the first picture's (0 on the game clock)
  uint32_t framesTold = 0;   // frames the frame callback was told of, on the game clock
  std::optional<movie::Picture> shown;
  audio::VoiceId voice;

  // Shared with the decode thread, under the lock.
  std::mutex mutex;
  std::condition_variable changed;
  std::deque<movie::Picture> pictures;
  audio::FeedRef feed;
  movie::MovieInfo info;  // once opened; empty when the movie could not be opened
  bool opened = false;    // the decoder is open (or failed to open)
  bool decoded = false;   // the decoder gave its last picture and sound, or failed
  bool stopping = false;  // the decode thread is to end
  std::thread thread;
};

namespace {

// Where a player reads its movie from.
struct MovieSource {
  std::filesystem::path file;
  std::vector<uint8_t> bytes;
  bool inMemory = false;
};

// Writes a block of sound into the feed, waiting while it is full; false when the player is stopping.
bool FeedSound(XmvPlayer_s* player, const audio::FeedRef& feed, std::span<const int16_t> samples) {
  const uint32_t channels = feed->Channels();
  while (!samples.empty()) {
    const uint32_t frames = feed->Write(samples);
    samples = samples.subspan(static_cast<size_t>(frames) * channels);
    if (samples.empty()) {
      break;
    }
    std::unique_lock lock(player->mutex);
    if (player->changed.wait_for(lock, kFeedWait, [&] { return player->stopping; })) {
      return false;
    }
  }
  return true;
}

// The decode thread: the movie opened, then decoded ahead of the clock until its end or until the player stops.
void DecodeMovie(XmvPlayer_s* player, MovieSource source) {
  SetCurrentThreadName("movie decode");
  std::string why;
  std::unique_ptr<movie::MovieDecoder> decoder = source.inMemory ? movie::OpenMovieBytes(std::move(source.bytes), &why) : movie::OpenMovieFile(source.file, &why);
  {
    std::lock_guard lock(player->mutex);
    player->opened = true;
    if (!decoder) {
      player->decoded = true;
      LogWarn("movies: {} is not played: {}", player->name, why);
    } else {
      const movie::MovieInfo& info = decoder->Info();
      player->info = info;
      if (info.audioChannels != 0) {
        player->feed = audio::Feed::Create(info.audioChannels, info.audioRate, kSoundAheadSeconds);
      }
      LogInfo("movies: {} plays, {} by {} at {}/{} frames a second, {:.1f} s, sound {} channels at {} Hz", player->name, info.width, info.height, info.frameRateNumerator, info.frameRateDenominator, info.seconds, info.audioChannels, info.audioRate);
    }
  }
  player->changed.notify_all();
  if (!decoder) {
    return;
  }
  const audio::FeedRef feed = player->feed;
  movie::Picture picture;
  movie::SoundBlock sound;
  bool running = true;
  while (running) {
    switch (decoder->Read(&picture, &sound)) {
      case movie::MovieDecoder::Next::kPicture: {
        std::unique_lock lock(player->mutex);
        player->changed.wait(lock, [&] { return player->stopping || player->pictures.size() < kPicturesAhead; });
        running = !player->stopping;
        if (running) {
          player->pictures.push_back(std::move(picture));
          picture = {};
        }
        break;
      }
      case movie::MovieDecoder::Next::kSound:
        running = feed == nullptr || FeedSound(player, feed, sound.samples);
        break;
      case movie::MovieDecoder::Next::kEnd:
      case movie::MovieDecoder::Next::kError:
        running = false;
        break;
    }
  }
  if (feed) {
    feed->Finish();
  }
  {
    std::lock_guard lock(player->mutex);
    player->decoded = true;
  }
  player->changed.notify_all();
}

void Tell(const XmvPlayer_s::Callback& callback) {
  if (callback.function != nullptr) {
    callback.function(callback.context);
  }
}

// The sound's voice: to the master as it is for more than two channels (the 5.1 order is the master's), else panned.
audio::VoiceId PlaySound(const audio::FeedRef& feed, float volume) {
  audio::PlayDesc desc;
  desc.volume = volume;
  if (feed->Channels() > 2) {
    desc.sends.push_back(audio::Send::Identity(audio::MasterBus(), feed->Channels(), kMasterChannels));
  }
  return audio::Play(feed, desc);
}

void StopPlayback(XmvPlayer_s* player) {
  {
    std::lock_guard lock(player->mutex);
    player->stopping = true;
  }
  player->changed.notify_all();
  if (player->voice) {
    audio::Stop(player->voice);
    player->voice = {};
  }
}

// The movie time now on the player's clock.
int64_t MovieTime(const XmvPlayer_s* player) {
  if (player->followsGame) {
    return player->clockBase + static_cast<int64_t>((GameNow() - player->gameStart) / 100);
  }
  const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - player->clockStart).count();
  return player->clockBase + elapsed / 100;
}

// Whether a movie starting now plays on the game clock: a recorded or replayed run's frames are running (the virtual
// clock has moved on from its start, which it holds through the boot).
bool PlaysOnGameClock() {
  return GameClockIsVirtual() && GameNow() > kGameClockStart;
}

// How many of the movie's frames are due at movie time `now` by its frame rate, at most all of its length. Frame 0 is
// due at once.
uint32_t FramesDueBy(const movie::MovieInfo& info, int64_t now) {
  if (info.frameRateNumerator == 0 || info.frameRateDenominator == 0 || now < 0) {
    return 0;
  }
  const double rate = static_cast<double>(info.frameRateNumerator) / static_cast<double>(info.frameRateDenominator);
  const double total = std::ceil(info.seconds * rate);
  const double due = std::floor(static_cast<double>(now) / static_cast<double>(movie::kTicksPerSecond) * rate) + 1.0;
  return static_cast<uint32_t>(std::min(due, total));
}

}  // namespace

int32_t XmvPlayerCreate(const XmvCreateParams_s* params, XmvPlayer_s** player) {
  if (params == nullptr || player == nullptr) {
    return kHresultInvalidArgument;
  }
  MovieSource source;
  auto made = std::make_unique<XmvPlayer_s>();
  if (params->kind == kSourceFile && params->source != nullptr) {
    made->name = static_cast<const char*>(params->source);
    if (const std::optional<detail::HostPath> host = detail::MapGamePath(made->name.c_str())) {
      source.file = host->path;
    }
  } else if (params->kind == kSourceMemory && params->source != nullptr) {
    made->name = std::format("a movie of {} bytes in memory", params->size);
    const auto* const bytes = static_cast<const uint8_t*>(params->source);
    source.bytes.assign(bytes, bytes + params->size);
    source.inMemory = true;
  } else {
    made->name = "a movie of no source";
  }
  XmvPlayer_s* const raw = made.get();
  made->thread = std::thread(DecodeMovie, raw, std::move(source));
  *player = made.release();
  return 0;
}

void XmvPlayerSetRectangle(XmvPlayer_s* player, const int32_t* rectangle) {
  if (player != nullptr && rectangle != nullptr) {
    std::copy_n(rectangle, player->rectangle.size(), player->rectangle.begin());
  }
}

void XmvPlayerSetCallback(XmvPlayer_s* player, uint32_t kind, void (*callback)(void* context), void* context) {
  if (player == nullptr) {
    return;
  }
  if (kind == kCallbackFrame) {
    player->frame = {callback, context};
  } else if (kind == kCallbackStatus) {
    player->status = {callback, context};
  }
}

uint32_t XmvPlayerRenderNextFrame(XmvPlayer_s* player) {
  if (player == nullptr) {
    return static_cast<uint32_t>(kHresultInvalidArgument);
  }
  if (player->state == kStatusStopped) {
    if (!player->endTold) {
      player->endTold = true;
      Tell(player->status);  // last: it may release the player
    }
    return kHresultFalse;
  }
  if (player->state == kStatusNotStarted) {
    player->state = kStatusPlaying;
    Tell(player->status);
  }

  // The pictures due on the clock, which starts with the first one there is.
  uint32_t framesDue = 0;
  bool framesPopped = false;
  bool over = false;
  audio::FeedRef feed;
  {
    std::unique_lock lock(player->mutex);
    feed = player->feed;
    if (!player->clockRunning && PlaysOnGameClock()) {
      player->changed.wait(lock, [&] { return player->opened; });
      feed = player->feed;
      player->clockRunning = true;
      player->followsGame = true;
      player->gameStart = GameNow();
      player->clockBase = 0;
    }
    if (!player->clockRunning && !player->pictures.empty()) {
      player->clockRunning = true;
      player->clockStart = Clock::now();
      player->clockBase = player->pictures.front().time;
    }
    if (player->followsGame) {
      const int64_t now = MovieTime(player);
      while (!player->pictures.empty() && player->pictures.front().time <= now) {
        player->shown = std::move(player->pictures.front());
        player->pictures.pop_front();
        framesPopped = true;
      }
      const uint32_t due = FramesDueBy(player->info, now);
      framesDue = due - std::min(due, player->framesTold);
      player->framesTold = std::max(due, player->framesTold);
      over = now >= static_cast<int64_t>(player->info.seconds * static_cast<double>(movie::kTicksPerSecond));
    } else if (player->clockRunning) {
      const int64_t now = MovieTime(player);
      while (!player->pictures.empty() && player->pictures.front().time <= now) {
        player->shown = std::move(player->pictures.front());
        player->pictures.pop_front();
        ++framesDue;
        framesPopped = true;
      }
      const int64_t lastEnd = player->shown ? player->shown->time + player->shown->duration : player->clockBase;
      over = player->decoded && player->pictures.empty() && now >= lastEnd;
      if (over && feed && now < lastEnd + kEndGrace) {
        over = feed->FramesPlayed() > 0 && !audio::IsPlaying(player->voice);
      }
    } else {
      over = player->decoded && player->pictures.empty();  // a movie with no pictures, or one that could not be opened
    }
  }
  if (framesPopped) {
    player->changed.notify_all();
  }
  if (feed && player->clockRunning && !player->voice) {
    player->voice = PlaySound(feed, player->volume);
  }
  if (movie::MovieScreen* screen = movie::GetMovieScreen()) {
    screen->Draw(player, player->shown ? &*player->shown : nullptr, framesPopped, player->rectangle.data());
  }
  for (uint32_t i = 0; i < framesDue; ++i) {
    Tell(player->frame);
  }
  if (!over) {
    return kHresultOk;
  }
  player->state = kStatusStopped;
  player->endTold = true;
  StopPlayback(player);
  Tell(player->status);  // last: it may release the player
  return kHresultFalse;
}

uint32_t XmvPlayerStop(XmvPlayer_s* player, [[maybe_unused]] uint32_t flags) {
  if (player == nullptr) {
    return static_cast<uint32_t>(kHresultInvalidArgument);
  }
  player->state = kStatusStopped;
  StopPlayback(player);
  return kHresultOk;
}

void XmvPlayerRelease(XmvPlayer_s* player) {
  if (player == nullptr) {
    return;
  }
  StopPlayback(player);
  if (player->thread.joinable()) {
    player->thread.join();
  }
  if (movie::MovieScreen* screen = movie::GetMovieScreen()) {
    screen->Forget(player);
  }
  delete player;
}

void XmvPlayerSetVolume(XmvPlayer_s* player, float volume) {
  if (player == nullptr) {
    return;
  }
  player->volume = volume;
  if (player->voice) {
    audio::SetVolume(player->voice, volume);
  }
}

int32_t XmvPlayerGetStatus(XmvPlayer_s* player, int32_t* status) {
  if (player == nullptr || status == nullptr) {
    return kHresultInvalidArgument;
  }
  *status = player->state;
  return 0;
}

}  // namespace detip::native::platform
