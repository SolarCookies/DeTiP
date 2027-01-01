// platform_movie on Windows: the movie decoder on Media Foundation's source reader (platform_movie.h). It decodes what
// Windows has decoders for, which covers the installed mp4 (H.264, AAC) and the original ASF (WMV3, WMA 2, WMA Pro).
// Pictures come out as I420 (or NV12, split into the two chroma planes here), sound as 16 bit PCM at the movie's own
// rate and channel count.

#include <algorithm>
#include <cstring>
#include <format>
#include <mutex>
#include <optional>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <shlwapi.h>
#include <wrl/client.h>

#include "platform/platform_movie.h"
#include "platform/platform_log.h"

namespace detip::native::platform::movie {

namespace {

using Microsoft::WRL::ComPtr;

// COM in the multithreaded apartment on each thread that opens a decoder (let go as the thread ends), and Media
// Foundation started once for the process. A thread already in another apartment keeps it; the source reader works in
// either.
class ThreadCom {
 public:
  ThreadCom() : initialised_(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) {}
  ~ThreadCom() {
    if (initialised_) CoUninitialize();
  }

 private:
  bool initialised_;
};

bool StartMediaFoundation(std::string* why) {
  thread_local ThreadCom com;
  static const HRESULT started = MFStartup(MF_VERSION, MFSTARTUP_LITE);
  if (FAILED(started)) {
    *why = std::format("Media Foundation did not start (0x{:08X})", static_cast<uint32_t>(started));
    return false;
  }
  return true;
}

std::string HresultText(std::string_view what, HRESULT hr) {
  return std::format("{} failed (0x{:08X})", what, static_cast<uint32_t>(hr));
}

class MediaFoundationDecoder final : public MovieDecoder {
 public:
  // The reader over the file or the bytes; false, with *why, when it cannot decode them.
  bool Open(IMFSourceReader* reader, std::string* why) {
    reader_ = reader;
    for (DWORD stream = 0;; ++stream) {
      ComPtr<IMFMediaType> type;
      if (reader_->GetNativeMediaType(stream, 0, &type) == MF_E_INVALIDSTREAMNUMBER) break;
      GUID major{};
      if (!type || FAILED(type->GetMajorType(&major))) continue;
      bool take = false;
      if (major == MFMediaType_Video && !video_) {
        video_ = stream;
        take = true;
      } else if (major == MFMediaType_Audio && !audio_) {
        audio_ = stream;
        take = true;
      }
      reader_->SetStreamSelection(stream, take ? TRUE : FALSE);
    }
    if (!video_) {
      *why = "the movie has no video stream";
      return false;
    }
    if (!SetVideoOutput(why)) return false;
    if (audio_ && !SetAudioOutput(why)) return false;
    PROPVARIANT duration;
    PropVariantInit(&duration);
    if (SUCCEEDED(reader_->GetPresentationAttribute(MF_SOURCE_READER_MEDIASOURCE, MF_PD_DURATION, &duration)) && duration.vt == VT_UI8) {
      info_.seconds = static_cast<double>(duration.uhVal.QuadPart) / static_cast<double>(kTicksPerSecond);
    }
    PropVariantClear(&duration);
    return true;
  }

  // The bytes a memory decoder reads stay with it.
  void Keep(std::vector<uint8_t> bytes, ComPtr<IStream> stream) {
    bytes_ = std::move(bytes);
    stream_ = std::move(stream);
  }

  const MovieInfo& Info() const override { return info_; }

  Next Read(Picture* picture, SoundBlock* sound) override {
    for (;;) {
      if (videoDone_ && (audioDone_ || !audio_)) return Next::kEnd;
      DWORD stream = 0, flags = 0;
      LONGLONG time = 0;
      ComPtr<IMFSample> sample;
      const HRESULT hr = reader_->ReadSample(MF_SOURCE_READER_ANY_STREAM, 0, &stream, &flags, &time, &sample);
      if (FAILED(hr) || (flags & MF_SOURCE_READERF_ERROR) != 0) {
        LogWarn("movies: {}", HresultText("decoding", FAILED(hr) ? hr : E_FAIL));
        return Next::kError;
      }
      const bool isVideo = video_ && stream == *video_;
      if ((flags & MF_SOURCE_READERF_ENDOFSTREAM) != 0) {
        (isVideo ? videoDone_ : audioDone_) = true;
      }
      if ((flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) != 0 && isVideo) {
        std::string why;
        if (!ReadVideoLayout(&why)) {
          LogWarn("movies: {}", why);
          return Next::kError;
        }
      }
      if (!sample) continue;
      if (isVideo) {
        if (!CopyPicture(sample.Get(), time, picture)) return Next::kError;
        return Next::kPicture;
      }
      if (!CopySound(sample.Get(), time, sound)) return Next::kError;
      return Next::kSound;
    }
  }

 private:
  bool SetVideoOutput(std::string* why) {
    ComPtr<IMFMediaType> native;
    HRESULT hr = reader_->GetNativeMediaType(*video_, 0, &native);
    if (FAILED(hr)) {
      *why = HresultText("GetNativeMediaType (video)", hr);
      return false;
    }
    MFGetAttributeRatio(native.Get(), MF_MT_FRAME_RATE, &info_.frameRateNumerator, &info_.frameRateDenominator);
    for (const GUID& subtype : {MFVideoFormat_I420, MFVideoFormat_IYUV, MFVideoFormat_NV12}) {
      ComPtr<IMFMediaType> type;
      MFCreateMediaType(&type);
      type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
      type->SetGUID(MF_MT_SUBTYPE, subtype);
      if (SUCCEEDED(reader_->SetCurrentMediaType(*video_, nullptr, type.Get()))) {
        return ReadVideoLayout(why);
      }
    }
    *why = "the video decoder gives neither I420 nor NV12";
    return false;
  }

  // The output's subtype and size, as the decoder settled them.
  bool ReadVideoLayout(std::string* why) {
    ComPtr<IMFMediaType> current;
    const HRESULT hr = reader_->GetCurrentMediaType(*video_, &current);
    if (FAILED(hr)) {
      *why = HresultText("GetCurrentMediaType (video)", hr);
      return false;
    }
    GUID subtype{};
    current->GetGUID(MF_MT_SUBTYPE, &subtype);
    nv12_ = subtype == MFVideoFormat_NV12;
    MFGetAttributeSize(current.Get(), MF_MT_FRAME_SIZE, &info_.width, &info_.height);
    if (info_.width == 0 || info_.height == 0 || (info_.width & 1) != 0 || (info_.height & 1) != 0) {
      *why = std::format("the video's size, {} by {}, is not a size of whole chroma samples", info_.width, info_.height);
      return false;
    }
    return true;
  }

  bool SetAudioOutput(std::string* why) {
    ComPtr<IMFMediaType> native;
    HRESULT hr = reader_->GetNativeMediaType(*audio_, 0, &native);
    if (FAILED(hr)) {
      *why = HresultText("GetNativeMediaType (audio)", hr);
      return false;
    }
    info_.audioChannels = MFGetAttributeUINT32(native.Get(), MF_MT_AUDIO_NUM_CHANNELS, 0);
    info_.audioRate = MFGetAttributeUINT32(native.Get(), MF_MT_AUDIO_SAMPLES_PER_SECOND, 0);
    ComPtr<IMFMediaType> pcm;
    MFCreateMediaType(&pcm);
    pcm->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
    pcm->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
    pcm->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, info_.audioChannels);
    pcm->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, info_.audioRate);
    pcm->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
    pcm->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, info_.audioChannels * 2);
    pcm->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, info_.audioRate * info_.audioChannels * 2);
    hr = reader_->SetCurrentMediaType(*audio_, nullptr, pcm.Get());
    if (FAILED(hr)) {
      *why = HresultText(std::format("SetCurrentMediaType (PCM, {} channels at {} Hz)", info_.audioChannels, info_.audioRate), hr);
      return false;
    }
    return true;
  }

  // The sample's picture into the three planes. The buffer's rows may be wider than the picture (its pitch) and its
  // planes taller (a decoder that pads its height to whole macroblocks): the plane height is what its length holds.
  bool CopyPicture(IMFSample* sample, LONGLONG time, Picture* picture) {
    ComPtr<IMFMediaBuffer> buffer;
    if (FAILED(sample->ConvertToContiguousBuffer(&buffer))) return false;
    BYTE* data = nullptr;
    LONG pitch = static_cast<LONG>(info_.width);
    DWORD length = 0;
    ComPtr<IMF2DBuffer> twoD;
    bool locked2D = false;
    if (SUCCEEDED(buffer.As(&twoD)) && SUCCEEDED(twoD->Lock2D(&data, &pitch)) && pitch > 0) {
      locked2D = true;
      buffer->GetCurrentLength(&length);
    } else if (FAILED(buffer->Lock(&data, nullptr, &length))) {
      return false;
    }
    const uint32_t width = info_.width, height = info_.height;
    const size_t rowBytes = static_cast<size_t>(pitch);
    const size_t planeRows = std::max<size_t>(height, rowBytes != 0 ? length * 2 / 3 / rowBytes : 0);
    const bool fits = static_cast<size_t>(pitch) >= width && length >= rowBytes * planeRows * 3 / 2;
    if (fits) {
      picture->time = time;
      LONGLONG duration = 0;
      sample->GetSampleDuration(&duration);
      picture->duration = duration;
      picture->width = width;
      picture->height = height;
      const uint32_t halfWidth = width / 2, halfHeight = height / 2;
      picture->y.resize(static_cast<size_t>(width) * height);
      picture->cb.resize(static_cast<size_t>(halfWidth) * halfHeight);
      picture->cr.resize(static_cast<size_t>(halfWidth) * halfHeight);
      for (uint32_t row = 0; row < height; ++row) {
        std::memcpy(&picture->y[static_cast<size_t>(row) * width], data + row * rowBytes, width);
      }
      const BYTE* chroma = data + rowBytes * planeRows;
      if (nv12_) {
        for (uint32_t row = 0; row < halfHeight; ++row) {
          const BYTE* pairs = chroma + row * rowBytes;
          for (uint32_t column = 0; column < halfWidth; ++column) {
            picture->cb[static_cast<size_t>(row) * halfWidth + column] = pairs[column * 2];
            picture->cr[static_cast<size_t>(row) * halfWidth + column] = pairs[column * 2 + 1];
          }
        }
      } else {
        const size_t halfPitch = rowBytes / 2;
        const BYTE* cr = chroma + halfPitch * (planeRows / 2);
        for (uint32_t row = 0; row < halfHeight; ++row) {
          std::memcpy(&picture->cb[static_cast<size_t>(row) * halfWidth], chroma + row * halfPitch, halfWidth);
          std::memcpy(&picture->cr[static_cast<size_t>(row) * halfWidth], cr + row * halfPitch, halfWidth);
        }
      }
    }
    if (locked2D) {
      twoD->Unlock2D();
    } else {
      buffer->Unlock();
    }
    if (!fits) LogWarn("movies: a picture's buffer ({} bytes, pitch {}) does not hold a {} by {} picture", length, pitch, width, height);
    return fits;
  }

  bool CopySound(IMFSample* sample, LONGLONG time, SoundBlock* sound) {
    ComPtr<IMFMediaBuffer> buffer;
    if (FAILED(sample->ConvertToContiguousBuffer(&buffer))) return false;
    BYTE* data = nullptr;
    DWORD length = 0;
    if (FAILED(buffer->Lock(&data, nullptr, &length))) return false;
    sound->time = time;
    sound->samples.resize(length / sizeof(int16_t));
    std::memcpy(sound->samples.data(), data, sound->samples.size() * sizeof(int16_t));
    buffer->Unlock();
    return true;
  }

  ComPtr<IMFSourceReader> reader_;
  std::vector<uint8_t> bytes_;
  ComPtr<IStream> stream_;
  MovieInfo info_;
  std::optional<DWORD> video_;
  std::optional<DWORD> audio_;
  bool nv12_ = false;
  bool videoDone_ = false;
  bool audioDone_ = false;
};

ComPtr<IMFAttributes> ReaderAttributes() {
  ComPtr<IMFAttributes> attributes;
  MFCreateAttributes(&attributes, 1);
  attributes->SetUINT32(MF_SOURCE_READER_ENABLE_ADVANCED_VIDEO_PROCESSING, FALSE);
  return attributes;
}

}  // namespace

std::unique_ptr<MovieDecoder> OpenMovieFile(const std::filesystem::path& path, std::string* why) {
  if (!StartMediaFoundation(why)) return nullptr;
  ComPtr<IMFSourceReader> reader;
  const HRESULT hr = MFCreateSourceReaderFromURL(path.wstring().c_str(), ReaderAttributes().Get(), &reader);
  if (FAILED(hr)) {
    *why = HresultText("MFCreateSourceReaderFromURL", hr);
    return nullptr;
  }
  auto decoder = std::make_unique<MediaFoundationDecoder>();
  if (!decoder->Open(reader.Get(), why)) return nullptr;
  return decoder;
}

std::unique_ptr<MovieDecoder> OpenMovieBytes(std::vector<uint8_t> bytes, std::string* why) {
  if (!StartMediaFoundation(why)) return nullptr;
  ComPtr<IStream> stream;
  stream.Attach(SHCreateMemStream(bytes.data(), static_cast<UINT>(bytes.size())));
  if (!stream) {
    *why = "SHCreateMemStream failed";
    return nullptr;
  }
  ComPtr<IMFByteStream> byteStream;
  HRESULT hr = MFCreateMFByteStreamOnStream(stream.Get(), &byteStream);
  if (FAILED(hr)) {
    *why = HresultText("MFCreateMFByteStreamOnStream", hr);
    return nullptr;
  }
  ComPtr<IMFSourceReader> reader;
  hr = MFCreateSourceReaderFromByteStream(byteStream.Get(), ReaderAttributes().Get(), &reader);
  if (FAILED(hr)) {
    *why = HresultText("MFCreateSourceReaderFromByteStream", hr);
    return nullptr;
  }
  auto decoder = std::make_unique<MediaFoundationDecoder>();
  if (!decoder->Open(reader.Get(), why)) return nullptr;
  decoder->Keep({}, std::move(stream));  // SHCreateMemStream copied the bytes
  return decoder;
}

}  // namespace detip::native::platform::movie
