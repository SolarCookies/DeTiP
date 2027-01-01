// render screenshots, native only (render_screenshots.h).

#include "game/render/render_screenshots.h"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <format>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <miniz.h>

#include "game/replay/replay.h"
#include "platform/platform_input_script.h"
#include "platform/platform_log.h"
#include "platform/platform_thread.h"
#include "render/renderer.h"

namespace detip::native::render {

namespace {

// One picture to take: at `second`, or the `frame`th of a burst of frames in a row from it.
struct Shot {
  uint32_t second = 0;
  uint32_t frame = 0;
  bool burst = false;
  bool operator<(const Shot& other) const { return second != other.second ? second < other.second : frame < other.frame; }
};

struct Thumbnail {
  std::filesystem::path file;
  uint32_t width = 0;
  uint32_t height = 0;
};

struct Screenshots {
  std::filesystem::path folder;
  std::vector<Shot> shots;          // still to take, in order
  std::vector<uint64_t> frameShots;  // the recording's frames still to take, in order
  std::vector<std::string> named;    // a route's shot steps, for the next frames
  std::chrono::steady_clock::time_point start;
  std::vector<Thumbnail> thumbnails;  // asked for the next frame
};

Screenshots& Wanted() {
  static Screenshots wanted;
  return wanted;
}

// A picture read back, to be written.
struct WriteJob {
  std::filesystem::path file;
  uint32_t width = 0;
  uint32_t height = 0;
  rhi::ReadImage image;
};

// The writers: the pictures read back wait here until a writer thread has written them, so none is lost however slow
// the PC is. The render thread waits to hand one over while kMostQueuedBytes are waiting (it never changes the game's
// simulation, only how fast frames come), and the program's end waits until all are written (renderScreenshotsFinish).
constexpr size_t kMostQueuedBytes = size_t(512) << 20;
constexpr size_t kWriterThreads = 2;

struct Writers {
  std::mutex mutex;
  std::condition_variable changed;
  std::deque<WriteJob> jobs;
  size_t queuedBytes = 0;
  std::vector<std::thread> threads;
  bool stopping = false;
  uint32_t asked = 0;    // read backs asked of the renderer
  uint32_t written = 0;  // pictures written, and those that could not be
  uint32_t failed = 0;
};

Writers& TheWriters() {
  static Writers writers;
  return writers;
}

// The front image (RGBA, one byte each) as an opaque PNG.
bool WritePng(const std::filesystem::path& file, rhi::ReadImage& image) {
  for (size_t alpha = 3; alpha < image.pixels.size(); alpha += 4) {
    image.pixels[alpha] = 0xFF;  // the game leaves what its blends made of it
  }
  size_t size = 0;
  void* png = tdefl_write_image_to_png_file_in_memory_ex(image.pixels.data(), int(image.width), int(image.height), 4, &size, 6, MZ_FALSE);
  if (png == nullptr) {
    return false;
  }
  std::ofstream out(file, std::ios::binary);
  out.write(static_cast<const char*>(png), std::streamsize(size));
  mz_free(png);
  return bool(out);
}

// The image box filtered down to width by height, opaque.
rhi::ReadImage Scaled(const rhi::ReadImage& image, uint32_t width, uint32_t height) {
  rhi::ReadImage out;
  out.width = width;
  out.height = height;
  out.format = image.format;
  out.row_bytes = width * 4;
  out.pixels.assign(static_cast<size_t>(out.row_bytes) * height, 0xFF);
  if (image.width == 0 || image.height == 0) {
    return out;
  }
  for (uint32_t y = 0; y < height; ++y) {
    const uint32_t y0 = y * image.height / height;
    const uint32_t y1 = std::max(y0 + 1, (y + 1) * image.height / height);
    for (uint32_t x = 0; x < width; ++x) {
      const uint32_t x0 = x * image.width / width;
      const uint32_t x1 = std::max(x0 + 1, (x + 1) * image.width / width);
      uint32_t sum[3] = {};
      for (uint32_t sy = y0; sy < y1; ++sy) {
        const uint8_t* row = image.pixels.data() + static_cast<size_t>(sy) * image.row_bytes;
        for (uint32_t sx = x0; sx < x1; ++sx) {
          for (uint32_t c = 0; c < 3; ++c) {
            sum[c] += row[sx * 4 + c];
          }
        }
      }
      const uint32_t count = (y1 - y0) * (x1 - x0);
      uint8_t* to = out.pixels.data() + static_cast<size_t>(y) * out.row_bytes + x * 4;
      for (uint32_t c = 0; c < 3; ++c) {
        to[c] = static_cast<uint8_t>(sum[c] / count);
      }
    }
  }
  return out;
}

// A picture written (scaled first when a size is given) under a name of its own, then renamed to its file, so a file
// that is there is whole.
void Write(WriteJob& job) {
  rhi::ReadImage shown = job.width != 0 ? Scaled(job.image, job.width, job.height) : std::move(job.image);
  std::filesystem::path partial = job.file;
  partial += ".part";
  std::error_code error;
  const bool written = WritePng(partial, shown);
  if (written) {
    std::filesystem::rename(partial, job.file, error);
  }
  Writers& writers = TheWriters();
  const std::lock_guard lock(writers.mutex);
  if (written && !error) {
    ++writers.written;
    platform::LogInfo("render: screenshot {} saved ({} by {})", job.file.string(), shown.width, shown.height);
  } else {
    ++writers.failed;
    std::filesystem::remove(partial, error);
    platform::LogWarn("render: the screenshot {} could not be written", job.file.string());
  }
}

void WriterThread() {
  platform::SetCurrentThreadName("screenshot");
  Writers& writers = TheWriters();
  while (true) {
    WriteJob job;
    {
      std::unique_lock lock(writers.mutex);
      writers.changed.wait(lock, [&writers] { return writers.stopping || !writers.jobs.empty(); });
      if (writers.jobs.empty()) {
        return;
      }
      job = std::move(writers.jobs.front());
      writers.jobs.pop_front();
      writers.queuedBytes -= job.image.pixels.size();
    }
    writers.changed.notify_all();
    Write(job);
  }
}

// A picture read back handed to the writers (on the render thread), waiting while too many bytes wait already.
void Queue(WriteJob job) {
  Writers& writers = TheWriters();
  {
    std::unique_lock lock(writers.mutex);
    writers.changed.wait(lock, [&writers] { return writers.queuedBytes < kMostQueuedBytes || writers.stopping; });
    if (writers.threads.empty() && !writers.stopping) {
      for (size_t thread = 0; thread < kWriterThreads; ++thread) {
        writers.threads.emplace_back(WriterThread);
      }
    }
    writers.queuedBytes += job.image.pixels.size();
    writers.jobs.push_back(std::move(job));
  }
  writers.changed.notify_all();
}

// The front image asked for, then handed to the writers, so the render thread goes on to the next frame at once and a
// burst's frames are the game's frames in a row.
void ReadInto(Renderer& renderer, const std::filesystem::path& file, uint32_t width, uint32_t height) {
  {
    Writers& writers = TheWriters();
    const std::lock_guard lock(writers.mutex);
    ++writers.asked;
  }
  renderer.ReadFront([file, width, height](std::optional<rhi::ReadImage> image) {
    if (!image) {
      Writers& writers = TheWriters();
      {
        const std::lock_guard lock(writers.mutex);
        ++writers.failed;
      }
      platform::LogWarn("render: the screenshot {} could not be taken", file.string());
      return;
    }
    Queue({file, width, height, std::move(*image)});
  });
}

// A route's shot step (platform_input_script.h): <name>.png of the next frame.
void TakeNamed(std::string_view name) {
  Wanted().named.emplace_back(name);
}

}  // namespace

bool renderScreenshotsConfigure(std::string_view spec) {
  Screenshots& wanted = Wanted();
  wanted = {};
  wanted.start = std::chrono::steady_clock::now();
  const size_t colon = spec.rfind(':');
  if (colon == std::string_view::npos || colon == 0) {
    return false;
  }
  // No seconds after the colon: only the route's shot steps and the thumbnails are taken.
  const bool noSeconds = colon + 1 == spec.size();
  for (size_t at = colon + 1; !noSeconds && at <= spec.size();) {
    const size_t end = std::min(spec.find(',', at), spec.size());
    if (at < end && spec[at] == 'f') {
      uint64_t frame = 0;
      const std::from_chars_result read = std::from_chars(spec.data() + at + 1, spec.data() + end, frame);
      if (read.ec != std::errc() || read.ptr != spec.data() + end) {
        wanted.shots.clear();
        wanted.frameShots.clear();
        return false;
      }
      wanted.frameShots.push_back(frame);
      at = end + 1;
      continue;
    }
    uint32_t second = 0;
    uint32_t count = 1;
    std::from_chars_result read = std::from_chars(spec.data() + at, spec.data() + end, second);
    const bool burst = read.ec == std::errc() && read.ptr != spec.data() + end && *read.ptr == 'x';
    if (burst) {
      read = std::from_chars(read.ptr + 1, spec.data() + end, count);
    }
    if (read.ec != std::errc() || read.ptr != spec.data() + end || count == 0) {
      wanted.shots.clear();
      return false;
    }
    for (uint32_t frame = 0; frame < count; ++frame) {
      wanted.shots.push_back({second, frame, burst});
    }
    at = end + 1;
  }
  std::sort(wanted.shots.begin(), wanted.shots.end());
  std::sort(wanted.frameShots.begin(), wanted.frameShots.end());
  wanted.folder = std::filesystem::path(spec.substr(0, colon));
  std::error_code error;
  std::filesystem::create_directories(wanted.folder, error);
  if (!error) {
    platform::input::InputScriptSetShotHook(TakeNamed);
  }
  return !error;
}

void renderScreenshotsRequestThumbnail(const std::filesystem::path& file, uint32_t width, uint32_t height) {
  Wanted().thumbnails.push_back({file, width, height});
}

void renderScreenshotsTick(Renderer& renderer) {
  Screenshots& wanted = Wanted();
  // One picture a frame: the renderer reads back one front image for the frame handed over next. A recording's frame
  // comes first, as it cannot wait; a thumbnail or a picture by the second can wait for the next frame.
  if (!wanted.frameShots.empty() && replay::replayFramesStarted()) {
    const uint64_t frame = replay::replayFrame();
    while (!wanted.frameShots.empty() && wanted.frameShots.front() < frame) {
      platform::LogWarn("render: the screenshot of frame {} was asked for after it", wanted.frameShots.front());
      wanted.frameShots.erase(wanted.frameShots.begin());
    }
    if (!wanted.frameShots.empty() && wanted.frameShots.front() == frame) {
      wanted.frameShots.erase(wanted.frameShots.begin());
      ReadInto(renderer, wanted.folder / std::format("f{}.png", frame), 0, 0);
      return;
    }
  }
  if (!wanted.named.empty()) {
    const std::filesystem::path file = wanted.folder / (wanted.named.front() + ".png");
    wanted.named.erase(wanted.named.begin());
    ReadInto(renderer, file, 0, 0);
    return;
  }
  if (!wanted.thumbnails.empty()) {
    const Thumbnail thumbnail = wanted.thumbnails.front();
    wanted.thumbnails.erase(wanted.thumbnails.begin());
    ReadInto(renderer, thumbnail.file, thumbnail.width, thumbnail.height);
    return;
  }
  if (wanted.shots.empty() || std::chrono::steady_clock::now() - wanted.start < std::chrono::seconds(wanted.shots.front().second)) {
    return;
  }
  const Shot& shot = wanted.shots.front();
  const std::filesystem::path file = wanted.folder / (shot.burst ? std::format("{}_{:02}.png", shot.second, shot.frame) : std::format("{}.png", shot.second));
  wanted.shots.erase(wanted.shots.begin());
  ReadInto(renderer, file, 0, 0);
}

void renderScreenshotsFinish() {
  Writers& writers = TheWriters();
  std::vector<std::thread> threads;
  {
    const std::lock_guard lock(writers.mutex);
    writers.stopping = true;
    threads = std::move(writers.threads);
  }
  writers.changed.notify_all();
  for (std::thread& thread : threads) {
    thread.join();
  }
  const Screenshots& wanted = Wanted();
  const size_t notCome = wanted.shots.size() + wanted.frameShots.size() + wanted.named.size();
  if (writers.asked == 0 && notCome == 0) {
    return;
  }
  const uint32_t unanswered = writers.asked - writers.written - writers.failed;
  platform::LogInfo("render: {} screenshots written, {} could not be, {} asked for after the last frame drawn, {} whose time had not come", writers.written, writers.failed, unanswered, notCome);
}

}  // namespace detip::native::render
