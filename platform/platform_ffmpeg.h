#pragma once

// FFmpeg's libraries as the movie decoder uses them (platform_movie_ffmpeg.cpp): its objects with owners, its errors as text, a
// file in memory, and a movie's streams read and decoded in the file's order.

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libswresample/swresample.h>
}

namespace detip::native::platform::ffmpeg {

// FFmpeg's objects are let go through a pointer to the pointer.
template <auto Free>
struct Release {
  template <typename T>
  void operator()(T* object) const {
    Free(&object);
  }
};
using Codec = std::unique_ptr<AVCodecContext, Release<avcodec_free_context>>;
using Input = std::unique_ptr<AVFormatContext, Release<avformat_close_input>>;
using Frame = std::unique_ptr<AVFrame, Release<av_frame_free>>;
using Packet = std::unique_ptr<AVPacket, Release<av_packet_free>>;
using Resampler = std::unique_ptr<SwrContext, Release<swr_free>>;

inline std::string ErrorText(std::string_view what, int error) {
  char text[AV_ERROR_MAX_STRING_SIZE] = {};
  av_strerror(error, text, sizeof(text));
  return std::format("{} failed ({})", what, static_cast<const char*>(text));
}

// A file's bytes in memory, read as a file.
class MemoryFile {
 public:
  explicit MemoryFile(std::vector<uint8_t> bytes) : bytes_(std::move(bytes)) {
    context_ = avio_alloc_context(static_cast<uint8_t*>(av_malloc(kReadBytes)), kReadBytes, 0, this, Read, nullptr, Seek);
  }
  ~MemoryFile() {
    if (context_) av_freep(&context_->buffer);
    avio_context_free(&context_);
  }
  MemoryFile(const MemoryFile&) = delete;
  MemoryFile& operator=(const MemoryFile&) = delete;

  AVIOContext* Context() const { return context_; }

 private:
  static constexpr int kReadBytes = 64 * 1024;  // what FFmpeg asks for at a time

  static int Read(void* user, uint8_t* out, int size) {
    MemoryFile& file = *static_cast<MemoryFile*>(user);
    const size_t count = std::min(static_cast<size_t>(size), file.bytes_.size() - file.position_);
    if (count == 0) return AVERROR_EOF;
    std::memcpy(out, file.bytes_.data() + file.position_, count);
    file.position_ += count;
    return static_cast<int>(count);
  }

  static int64_t Seek(void* user, int64_t offset, int whence) {
    MemoryFile& file = *static_cast<MemoryFile*>(user);
    const int64_t size = static_cast<int64_t>(file.bytes_.size());
    if ((whence & AVSEEK_SIZE) != 0) return size;
    const int64_t from = whence == SEEK_CUR ? static_cast<int64_t>(file.position_) : whence == SEEK_END ? size : 0;
    file.position_ = static_cast<size_t>(std::clamp<int64_t>(from + offset, 0, size));
    return static_cast<int64_t>(file.position_);
  }

  std::vector<uint8_t> bytes_;
  size_t position_ = 0;
  AVIOContext* context_ = nullptr;
};

// A stream of an opened file with its decoder; no codec when the file has no such stream.
struct DecodedStream {
  int index = -1;
  Codec codec;
  AVRational tick{};  // its unit of time
  bool done = false;
};

// The best stream of a kind and its decoder. True without one: the caller knows whether it needs it.
inline bool OpenDecoder(AVFormatContext* input, AVMediaType type, DecodedStream& stream, std::string* why) {
  const AVCodec* decoder = nullptr;
  const int index = av_find_best_stream(input, type, -1, -1, &decoder, 0);
  if (index == AVERROR_STREAM_NOT_FOUND) return true;
  if (index < 0) {
    *why = ErrorText(std::format("finding a decoder for the movie's {}", av_get_media_type_string(type)), index);
    return false;
  }
  const AVStream& source = *input->streams[index];
  stream.index = index;
  stream.tick = source.time_base;
  stream.codec.reset(avcodec_alloc_context3(decoder));
  stream.codec->thread_count = 0;  // as many as the processor has
  int error = avcodec_parameters_to_context(stream.codec.get(), source.codecpar);
  stream.codec->pkt_timebase = source.time_base;
  if (error >= 0) error = avcodec_open2(stream.codec.get(), decoder, nullptr);
  if (error < 0) *why = ErrorText(std::format("opening the {} decoder", decoder->name), error);
  // Some sound gives how many channels it has and not which: the usual ones for their number.
  AVChannelLayout& layout = stream.codec->ch_layout;
  if (type == AVMEDIA_TYPE_AUDIO && layout.order == AV_CHANNEL_ORDER_UNSPEC) av_channel_layout_default(&layout, layout.nb_channels);
  return error >= 0;
}

// Opens a movie, a file at the path or one in memory (which must outlive it), with its picture and sound decoders.
inline bool OpenMovie(const char* path, MemoryFile* memory, Input& input, DecodedStream& video, DecodedStream& audio, std::string* why) {
  av_log_set_level(AV_LOG_ERROR);
  AVFormatContext* opened = avformat_alloc_context();
  if (memory) opened->pb = memory->Context();
  int error = avformat_open_input(&opened, path, nullptr, nullptr);  // lets the context go when it fails
  if (error < 0) {
    *why = ErrorText("opening the movie", error);
    return false;
  }
  input.reset(opened);
  error = avformat_find_stream_info(opened, nullptr);
  if (error < 0) {
    *why = ErrorText("reading the movie's streams", error);
    return false;
  }
  if (!OpenDecoder(opened, AVMEDIA_TYPE_VIDEO, video, why) || !OpenDecoder(opened, AVMEDIA_TYPE_AUDIO, audio, why)) return false;
  if (!video.codec) *why = "the movie has no video stream";
  return video.codec != nullptr;
}

// The next decoded frame of either stream, in the file's order: which stream it is of, or null with *error 0 at the movie's end
// and FFmpeg's error when it cannot go on.
inline DecodedStream* NextFrame(AVFormatContext* input, DecodedStream& video, DecodedStream& audio, AVPacket* packet, AVFrame* frame, int* error) {
  *error = 0;
  for (;;) {
    // What the decoders still hold comes before more of the file.
    for (DecodedStream* const stream : {&video, &audio}) {
      if (!stream->codec || stream->done) continue;
      const int received = avcodec_receive_frame(stream->codec.get(), frame);
      if (received >= 0) return stream;
      if (received == AVERROR_EOF) {
        stream->done = true;
      } else if (received != AVERROR(EAGAIN)) {
        *error = received;
        return nullptr;
      }
    }
    if (video.done && (!audio.codec || audio.done)) return nullptr;
    // The file's next packet to the decoder it is for; at the file's end, the word to both to give out what they hold.
    const int read = av_read_frame(input, packet);
    if (read < 0 && read != AVERROR_EOF) {
      *error = read;
      return nullptr;
    }
    for (DecodedStream* const stream : {&video, &audio}) {
      if (!stream->codec || (read != AVERROR_EOF && packet->stream_index != stream->index)) continue;
      const int sent = avcodec_send_packet(stream->codec.get(), read == AVERROR_EOF ? nullptr : packet);
      if (sent < 0 && sent != AVERROR_EOF) *error = sent;
    }
    av_packet_unref(packet);
    if (*error < 0) return nullptr;
  }
}

}  // namespace detip::native::platform::ffmpeg
