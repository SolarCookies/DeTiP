// platform_movie on Linux and on a Mac: the movie decoder on FFmpeg's libraries (platform_movie.h), which read the original ASF
// (WMV3, WMA 2, WMA Pro) and the mp4 of an install made on Windows (H.264, AAC) alike. Pictures come out as I420, sound as 16 bit
// PCM at the movie's own rate and channel count. The libraries are the game's own (scripts/ffmpeg.sh, cmake/ffmpeg.cmake).

#include <algorithm>
#include <cstring>
#include <format>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "platform/platform_ffmpeg.h"
#include "platform/platform_log.h"
#include "platform/platform_movie.h"

namespace detip::native::platform::movie {

namespace {

constexpr AVRational kTicks = {1, static_cast<int>(kTicksPerSecond)};

class FfmpegDecoder final : public MovieDecoder {
 public:
  // Opens the file at the path, or the one in memory; false, with *why, when it cannot be decoded.
  bool Open(const char* path, std::unique_ptr<ffmpeg::MemoryFile> memory, std::string* why) {
    memory_ = std::move(memory);
    return ffmpeg::OpenMovie(path, memory_.get(), input_, video_, audio_, why) && ReadInfo(why);
  }

  const MovieInfo& Info() const override { return info_; }

  Next Read(Picture* picture, SoundBlock* sound) override {
    int error = 0;
    const ffmpeg::DecodedStream* const stream = ffmpeg::NextFrame(input_.get(), video_, audio_, packet_.get(), frame_.get(), &error);
    if (error < 0) LogWarn("movies: {}", ffmpeg::ErrorText("decoding", error));
    if (!stream) return error < 0 ? Next::kError : Next::kEnd;
    if (stream == &video_) return CopyPicture(picture) ? Next::kPicture : Next::kError;
    return CopySound(sound) ? Next::kSound : Next::kError;
  }

 private:
  bool ReadInfo(std::string* why) {
    const AVCodecContext& video = *video_.codec;
    info_.width = static_cast<uint32_t>(video.width);
    info_.height = static_cast<uint32_t>(video.height);
    if (info_.width == 0 || info_.height == 0 || (info_.width & 1) != 0 || (info_.height & 1) != 0) {
      *why = std::format("the video's size, {} by {}, is not a size of whole chroma samples", info_.width, info_.height);
      return false;
    }
    const AVRational rate = av_guess_frame_rate(input_.get(), input_->streams[video_.index], nullptr);
    info_.frameRateNumerator = static_cast<uint32_t>(rate.num);
    info_.frameRateDenominator = static_cast<uint32_t>(std::max(rate.den, 1));
    if (input_->duration != AV_NOPTS_VALUE) info_.seconds = static_cast<double>(input_->duration) / AV_TIME_BASE;
    if (input_->start_time != AV_NOPTS_VALUE) start_ = av_rescale_q(input_->start_time, AV_TIME_BASE_Q, kTicks);
    if (!audio_.codec) return true;
    const AVCodecContext& audio = *audio_.codec;
    info_.audioChannels = static_cast<uint32_t>(audio.ch_layout.nb_channels);
    info_.audioRate = static_cast<uint32_t>(audio.sample_rate);
    SwrContext* resampler = nullptr;
    int error = swr_alloc_set_opts2(&resampler, &audio.ch_layout, AV_SAMPLE_FMT_S16, audio.sample_rate, &audio.ch_layout, audio.sample_fmt, audio.sample_rate, 0, nullptr);
    resampler_.reset(resampler);
    if (error >= 0) error = swr_init(resampler);
    if (error < 0) *why = ffmpeg::ErrorText("setting up the movie's sound", error);
    return error >= 0;
  }

  // The frame's time from the movie's start; for one that has none, where the one before it ended.
  int64_t TimeOf(const ffmpeg::DecodedStream& stream, int64_t end) const {
    const int64_t time = frame_->best_effort_timestamp;
    return time == AV_NOPTS_VALUE ? end : av_rescale_q(time, stream.tick, kTicks) - start_;
  }

  bool CopyPicture(Picture* picture) {
    const AVFrame& frame = *frame_;
    const bool planes = frame.format == AV_PIX_FMT_YUV420P || frame.format == AV_PIX_FMT_YUVJ420P;
    if (!planes || static_cast<uint32_t>(frame.width) != info_.width || static_cast<uint32_t>(frame.height) != info_.height) {
      LogWarn("movies: a picture of {} by {} in format {} is not the {} by {} I420 the movie began with", frame.width, frame.height, frame.format, info_.width, info_.height);
      return false;
    }
    picture->time = TimeOf(video_, pictureEnd_);
    picture->duration = av_rescale_q(frame.duration, video_.tick, kTicks);
    pictureEnd_ = picture->time + picture->duration;
    picture->width = info_.width;
    picture->height = info_.height;
    CopyPlane(0, info_.width, info_.height, picture->y);
    CopyPlane(1, info_.width / 2, info_.height / 2, picture->cb);
    CopyPlane(2, info_.width / 2, info_.height / 2, picture->cr);
    return true;
  }

  void CopyPlane(int plane, uint32_t width, uint32_t height, std::vector<uint8_t>& out) const {
    out.resize(static_cast<size_t>(width) * height);
    for (uint32_t row = 0; row < height; ++row) {
      std::memcpy(&out[static_cast<size_t>(row) * width], frame_->data[plane] + static_cast<ptrdiff_t>(row) * frame_->linesize[plane], width);
    }
  }

  bool CopySound(SoundBlock* sound) {
    const AVFrame& frame = *frame_;
    sound->time = TimeOf(audio_, soundEnd_);
    soundEnd_ = sound->time + frame.nb_samples * kTicksPerSecond / info_.audioRate;
    sound->samples.resize(static_cast<size_t>(frame.nb_samples) * info_.audioChannels);
    uint8_t* out = reinterpret_cast<uint8_t*>(sound->samples.data());
    const int written = swr_convert(resampler_.get(), &out, frame.nb_samples, const_cast<const uint8_t**>(frame.extended_data), frame.nb_samples);
    if (written < 0) LogWarn("movies: {}", ffmpeg::ErrorText("converting the movie's sound", written));
    sound->samples.resize(static_cast<size_t>(std::max(written, 0)) * info_.audioChannels);
    return written >= 0;
  }

  std::unique_ptr<ffmpeg::MemoryFile> memory_;  // before the input, which reads it until it is closed
  ffmpeg::Input input_;
  ffmpeg::DecodedStream video_, audio_;
  ffmpeg::Resampler resampler_;
  ffmpeg::Frame frame_{av_frame_alloc()};
  ffmpeg::Packet packet_{av_packet_alloc()};
  MovieInfo info_;
  int64_t start_ = 0;  // the file's first time
  int64_t pictureEnd_ = 0;
  int64_t soundEnd_ = 0;
};

std::unique_ptr<MovieDecoder> Open(const char* path, std::unique_ptr<ffmpeg::MemoryFile> memory, std::string* why) {
  auto decoder = std::make_unique<FfmpegDecoder>();
  if (!decoder->Open(path, std::move(memory), why)) return nullptr;
  return decoder;
}

}  // namespace

std::unique_ptr<MovieDecoder> OpenMovieFile(const std::filesystem::path& path, std::string* why) {
  return Open(path.c_str(), nullptr, why);
}

std::unique_ptr<MovieDecoder> OpenMovieBytes(std::vector<uint8_t> bytes, std::string* why) {
  return Open(nullptr, std::make_unique<ffmpeg::MemoryFile>(std::move(bytes)), why);
}

}  // namespace detip::native::platform::movie
