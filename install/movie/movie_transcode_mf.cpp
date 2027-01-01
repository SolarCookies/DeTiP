// The movie transcode (movie_transcode.h) on Windows: Media Foundation's source reader decodes the original, its sink writer encodes
// and writes the mp4, samples passed from one to the other in file order with their own time stamps.

#include "install/movie/movie_transcode.h"

#include <algorithm>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <optional>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <strmif.h>
#include <codecapi.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <shlwapi.h>
#include <wrl/client.h>

namespace detip::install::movie {

const std::string_view kInstalledEnding = ".mp4";

namespace {

using Microsoft::WRL::ComPtr;

constexpr uint32_t kAacRates[] = {48000, 44100};  // what the AAC encoder takes, the first preferred
constexpr uint32_t kResampleRate = 48000;
constexpr uint32_t kAacBytesPerChannel = 12000;  // 96 kbit/s
constexpr uint32_t kAacLevelStereo = 0x29;        // AAC profile L2
constexpr uint32_t kAacLevelMultichannel = 0x2A;  // AAC profile L4, for 5.1
constexpr uint32_t kFallbackVideoBitrate = 8'000'000;
constexpr double kTicksPerSecond = 10'000'000.0;  // Media Foundation's 100 ns units

// Media Foundation started on this thread for the life of the object (COM in the multithreaded apartment first).
class MediaFoundation {
 public:
  MediaFoundation() {
    com_ = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    started_ = SUCCEEDED(MFStartup(MF_VERSION, MFSTARTUP_LITE));
  }
  ~MediaFoundation() {
    if (started_) MFShutdown();
    if (com_) CoUninitialize();
  }
  MediaFoundation(const MediaFoundation&) = delete;
  MediaFoundation& operator=(const MediaFoundation&) = delete;

  bool started() const { return started_; }

 private:
  bool com_ = false;
  bool started_ = false;
};

// A failed call as text: what was being done and its HRESULT.
bool Fail(std::string* why, std::string_view what, HRESULT hr) {
  *why = std::format("{} failed (0x{:08X})", what, static_cast<uint32_t>(hr));
  return false;
}

std::string AudioCodecName(const GUID& subtype) {
  if (subtype == MFAudioFormat_WMAudioV8) return "wma2";
  if (subtype == MFAudioFormat_WMAudioV9) return "wmapro";
  if (subtype == MFAudioFormat_WMAudio_Lossless) return "wmalossless";
  if (subtype == MFAudioFormat_AAC) return "aac";
  if (subtype == MFAudioFormat_PCM) return "pcm";
  return "other";
}

// A 16 bit PCM type of the channels and rate.
ComPtr<IMFMediaType> PcmType(uint32_t channels, uint32_t rate) {
  ComPtr<IMFMediaType> type;
  if (FAILED(MFCreateMediaType(&type))) return nullptr;
  type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
  type->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
  type->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, channels);
  type->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, rate);
  type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
  type->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, channels * 2);
  type->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, rate * channels * 2);
  type->SetUINT32(MF_MT_ALL_SAMPLES_INDEPENDENT, TRUE);
  return type;
}

// The AAC type asked of Windows's own AAC encoder: raw AAC (payload 0, what an mp4 holds), low complexity, at 96 kbit/s a
// channel, one of the rates it offers for 1, 2 and 6 channels (192 kbit/s stereo, 576 kbit/s 5.1).
ComPtr<IMFMediaType> AacType(uint32_t channels, uint32_t rate) {
  ComPtr<IMFMediaType> type;
  if (FAILED(MFCreateMediaType(&type))) return nullptr;
  type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
  type->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_AAC);
  type->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, channels);
  type->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, rate);
  type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
  type->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, kAacBytesPerChannel * channels);
  type->SetUINT32(MF_MT_AAC_PAYLOAD_TYPE, 0);
  type->SetUINT32(MF_MT_AAC_AUDIO_PROFILE_LEVEL_INDICATION, channels > 2 ? kAacLevelMultichannel : kAacLevelStereo);
  return type;
}

// The H.264 encoder told to code no B frames. With them it hands its frames out with the times shifted by one along the
// reordering, which the mp4 keeps: a movie whose first frame stands longer than the rest (the attract movies' first
// lasts half a second) would lose that pause. Without them every frame keeps its own time.
HRESULT NoBFrames(IMFSinkWriter* writer, DWORD stream) {
  ComPtr<ICodecAPI> codec;
  HRESULT hr = writer->GetServiceForStream(stream, GUID_NULL, IID_PPV_ARGS(&codec));
  if (FAILED(hr)) return hr;
  VARIANT count;
  VariantInit(&count);
  count.vt = VT_UI4;
  count.ulVal = 0;
  return codec->SetValue(&CODECAPI_AVEncMPVDefaultBPictureCount, &count);
}

// The first stream of a major type the reader offers, selected; every other stream of that type left off.
std::optional<DWORD> SelectFirst(IMFSourceReader* reader, const GUID& major) {
  std::optional<DWORD> found;
  for (DWORD stream = 0;; ++stream) {
    ComPtr<IMFMediaType> type;
    if (reader->GetNativeMediaType(stream, 0, &type) == MF_E_INVALIDSTREAMNUMBER) break;
    GUID kind{};
    if (!type || FAILED(type->GetMajorType(&kind)) || kind != major) continue;
    const bool take = !found;
    reader->SetStreamSelection(stream, take ? TRUE : FALSE);
    if (take) found = stream;
  }
  return found;
}

// A file of the system's temporary folder, named for this thread and moment, removed when the object goes. The mp4
// sink writes there: it needs a byte stream it can seek and read back, which a stream in memory does not give it.
class ScratchFile {
 public:
  ScratchFile() {
    std::error_code error;
    path_ = std::filesystem::temp_directory_path(error) / std::format("detip_movie_{}_{}.mp4", GetCurrentThreadId(), GetTickCount64());
  }
  ~ScratchFile() {
    std::error_code error;
    std::filesystem::remove(path_, error);
  }
  ScratchFile(const ScratchFile&) = delete;
  ScratchFile& operator=(const ScratchFile&) = delete;

  const std::filesystem::path& path() const { return path_; }

  bool Read(std::vector<uint8_t>* bytes) const {
    std::ifstream stream(path_, std::ios::binary);
    bytes->assign(std::istreambuf_iterator<char>(stream), {});
    return stream.good() || stream.eof();
  }

 private:
  std::filesystem::path path_;
};

// One sample's end in 100 ns units.
LONGLONG SampleEnd(IMFSample* sample, LONGLONG time) {
  LONGLONG duration = 0;
  sample->GetSampleDuration(&duration);
  return time + duration;
}

}  // namespace

bool TranscodeMovie(std::span<const uint8_t> original, std::vector<uint8_t>* mp4, MovieFacts* facts, std::string* why) {
  const MediaFoundation mf;
  if (!mf.started()) return Fail(why, "MFStartup", E_FAIL);
  *facts = {};

  // The reader over the original in memory.
  ComPtr<IStream> input(SHCreateMemStream(original.data(), static_cast<UINT>(original.size())));
  if (!input) return Fail(why, "SHCreateMemStream", E_OUTOFMEMORY);
  ComPtr<IMFByteStream> input_bytes;
  HRESULT hr = MFCreateMFByteStreamOnStream(input.Get(), &input_bytes);
  if (FAILED(hr)) return Fail(why, "MFCreateMFByteStreamOnStream (original)", hr);
  ComPtr<IMFAttributes> reader_attributes;
  MFCreateAttributes(&reader_attributes, 1);
  reader_attributes->SetUINT32(MF_SOURCE_READER_ENABLE_ADVANCED_VIDEO_PROCESSING, FALSE);
  ComPtr<IMFSourceReader> reader;
  hr = MFCreateSourceReaderFromByteStream(input_bytes.Get(), reader_attributes.Get(), &reader);
  if (FAILED(hr)) return Fail(why, "MFCreateSourceReaderFromByteStream", hr);
  const std::optional<DWORD> video = SelectFirst(reader.Get(), MFMediaType_Video);
  const std::optional<DWORD> audio = SelectFirst(reader.Get(), MFMediaType_Audio);
  if (!video) {
    *why = "the movie has no video stream";
    return false;
  }

  // The video: decoded to NV12, which the H.264 encoder takes.
  ComPtr<IMFMediaType> native_video;
  hr = reader->GetNativeMediaType(*video, 0, &native_video);
  if (FAILED(hr)) return Fail(why, "GetNativeMediaType (video)", hr);
  UINT32 width = 0, height = 0, rate_numerator = 0, rate_denominator = 0;
  MFGetAttributeSize(native_video.Get(), MF_MT_FRAME_SIZE, &width, &height);
  MFGetAttributeRatio(native_video.Get(), MF_MT_FRAME_RATE, &rate_numerator, &rate_denominator);
  if (width == 0 || height == 0 || rate_numerator == 0 || rate_denominator == 0) {
    *why = "the video stream gives no size or frame rate";
    return false;
  }
  facts->width = width;
  facts->height = height;
  facts->frame_rate_numerator = rate_numerator;
  facts->frame_rate_denominator = rate_denominator;
  facts->video_bitrate = MFGetAttributeUINT32(native_video.Get(), MF_MT_AVG_BITRATE, kFallbackVideoBitrate);
  if (facts->video_bitrate == 0) facts->video_bitrate = kFallbackVideoBitrate;

  ComPtr<IMFMediaType> nv12;
  MFCreateMediaType(&nv12);
  nv12->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
  nv12->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12);
  MFSetAttributeSize(nv12.Get(), MF_MT_FRAME_SIZE, width, height);
  MFSetAttributeRatio(nv12.Get(), MF_MT_FRAME_RATE, rate_numerator, rate_denominator);
  MFSetAttributeRatio(nv12.Get(), MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
  nv12->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
  hr = reader->SetCurrentMediaType(*video, nullptr, nv12.Get());
  if (FAILED(hr)) return Fail(why, "SetCurrentMediaType (NV12)", hr);

  // The sound: decoded to 16 bit PCM at a rate AAC takes, its channels kept.
  ComPtr<IMFMediaType> pcm;
  ComPtr<IMFMediaType> aac;
  if (audio) {
    ComPtr<IMFMediaType> native_audio;
    hr = reader->GetNativeMediaType(*audio, 0, &native_audio);
    if (FAILED(hr)) return Fail(why, "GetNativeMediaType (audio)", hr);
    GUID subtype{};
    native_audio->GetGUID(MF_MT_SUBTYPE, &subtype);
    facts->source_audio = AudioCodecName(subtype);
    facts->source_audio_rate = MFGetAttributeUINT32(native_audio.Get(), MF_MT_AUDIO_SAMPLES_PER_SECOND, 0);
    facts->audio_channels = MFGetAttributeUINT32(native_audio.Get(), MF_MT_AUDIO_NUM_CHANNELS, 0);
    facts->audio_rate = std::ranges::find(kAacRates, facts->source_audio_rate) != std::end(kAacRates) ? facts->source_audio_rate : kResampleRate;
    aac = AacType(facts->audio_channels, facts->audio_rate);
    facts->audio_bitrate = MFGetAttributeUINT32(aac.Get(), MF_MT_AUDIO_AVG_BYTES_PER_SECOND, 0) * 8;
    pcm = PcmType(facts->audio_channels, facts->audio_rate);
    hr = reader->SetCurrentMediaType(*audio, nullptr, pcm.Get());
    if (FAILED(hr)) return Fail(why, std::format("SetCurrentMediaType (PCM, {} channels at {} Hz)", facts->audio_channels, facts->audio_rate), hr);
  } else {
    facts->source_audio = "none";
  }

  // The writer into a scratch mp4, read back at the end.
  const ScratchFile scratch;
  ComPtr<IMFByteStream> output_bytes;
  hr = MFCreateFile(MF_ACCESSMODE_READWRITE, MF_OPENMODE_DELETE_IF_EXIST, MF_FILEFLAGS_NONE, scratch.path().c_str(), &output_bytes);
  if (FAILED(hr)) return Fail(why, "MFCreateFile (the scratch mp4)", hr);
  ComPtr<IMFAttributes> writer_attributes;
  MFCreateAttributes(&writer_attributes, 3);
  writer_attributes->SetGUID(MF_TRANSCODE_CONTAINERTYPE, MFTranscodeContainerType_MPEG4);
  writer_attributes->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, FALSE);  // the same file on every machine
  writer_attributes->SetUINT32(MF_SINK_WRITER_DISABLE_THROTTLING, TRUE);
  ComPtr<IMFSinkWriter> writer;
  hr = MFCreateSinkWriterFromURL(nullptr, output_bytes.Get(), writer_attributes.Get(), &writer);
  if (FAILED(hr)) return Fail(why, "MFCreateSinkWriterFromURL", hr);

  ComPtr<IMFMediaType> h264;
  MFCreateMediaType(&h264);
  h264->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
  h264->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_H264);
  h264->SetUINT32(MF_MT_AVG_BITRATE, facts->video_bitrate);
  h264->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
  h264->SetUINT32(MF_MT_MPEG2_PROFILE, eAVEncH264VProfile_High);
  MFSetAttributeSize(h264.Get(), MF_MT_FRAME_SIZE, width, height);
  MFSetAttributeRatio(h264.Get(), MF_MT_FRAME_RATE, rate_numerator, rate_denominator);
  MFSetAttributeRatio(h264.Get(), MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
  DWORD video_out = 0;
  hr = writer->AddStream(h264.Get(), &video_out);
  if (FAILED(hr)) return Fail(why, "AddStream (H.264)", hr);
  hr = writer->SetInputMediaType(video_out, nv12.Get(), nullptr);
  if (FAILED(hr)) return Fail(why, "SetInputMediaType (NV12 to H.264)", hr);
  hr = NoBFrames(writer.Get(), video_out);
  if (FAILED(hr)) return Fail(why, "turning the H.264 encoder's B frames off", hr);
  DWORD audio_out = 0;
  if (audio) {
    hr = writer->AddStream(aac.Get(), &audio_out);
    if (FAILED(hr)) return Fail(why, "AddStream (AAC)", hr);
    hr = writer->SetInputMediaType(audio_out, pcm.Get(), nullptr);
    if (FAILED(hr)) return Fail(why, "SetInputMediaType (PCM to AAC)", hr);
  }
  hr = writer->BeginWriting();
  if (FAILED(hr)) return Fail(why, "BeginWriting", hr);

  // Every sample in file order, its time stamp kept.
  bool video_done = false;
  bool audio_done = !audio;
  LONGLONG end = 0;
  const uint32_t block_align = facts->audio_channels * 2;
  while (!video_done || !audio_done) {
    DWORD stream = 0, flags = 0;
    LONGLONG time = 0;
    ComPtr<IMFSample> sample;
    hr = reader->ReadSample(MF_SOURCE_READER_ANY_STREAM, 0, &stream, &flags, &time, &sample);
    if (FAILED(hr)) return Fail(why, "ReadSample", hr);
    if ((flags & MF_SOURCE_READERF_ERROR) != 0) return Fail(why, "ReadSample (stream error)", E_FAIL);
    if ((flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) != 0) {
      *why = "the decoder changed its output type partway";
      return false;
    }
    const bool is_video = stream == *video;
    const DWORD to = is_video ? video_out : audio_out;
    if ((flags & MF_SOURCE_READERF_STREAMTICK) != 0) writer->SendStreamTick(to, time);
    if (sample) {
      hr = writer->WriteSample(to, sample.Get());
      if (FAILED(hr)) return Fail(why, is_video ? "WriteSample (video)" : "WriteSample (audio)", hr);
      end = std::max(end, SampleEnd(sample.Get(), time));
      if (is_video) {
        ++facts->frames;
      } else {
        DWORD bytes = 0;
        sample->GetTotalLength(&bytes);
        facts->audio_frames += block_align ? bytes / block_align : 0;
      }
    }
    if ((flags & MF_SOURCE_READERF_ENDOFSTREAM) != 0) {
      (is_video ? video_done : audio_done) = true;
    }
  }
  hr = writer->Finalize();
  if (FAILED(hr)) return Fail(why, "Finalize", hr);
  facts->seconds = static_cast<double>(end) / kTicksPerSecond;
  writer.Reset();
  output_bytes->Close();
  output_bytes.Reset();
  if (!scratch.Read(mp4) || mp4->empty()) return Fail(why, "reading the scratch mp4 back", E_FAIL);
  return true;
}

}  // namespace detip::install::movie
