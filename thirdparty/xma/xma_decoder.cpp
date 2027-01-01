/*
 * XMA decoder: FFmpeg's Wmapro compatible decoder, cut down to its XMA path.
 * Copyright (c) 2007 Baptiste Coudurier, Benjamin Larsson, Ulion
 * Copyright (c) 2008 - 2011 Sascha Sommer, Benjamin Larsson
 *
 * This file is part of DeTiP's XMA decoder, a port of FFmpeg's libavcodec/wmaprodec.c (FFmpeg 4.4, the copy in the
 * rexglue SDK) and the parts of libavcodec/wma.c it calls (ff_wma_get_large_val, ff_wma_run_level_decode).
 *
 * It is free software; you can redistribute it and/or modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either version 2.1 of the License, or (at your option) any
 * later version (COPYING.LGPLv2.1 here).
 *
 * It is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty
 * of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Lesser General Public License for more details.
 *
 * What changed against FFmpeg: only the XMA2 path is kept (no WMA Pro packets, no XMA1 or raw frame decoders, no
 * lossless, no avcodec glue); every stream has at most two channels; the IMDCT is our own FFT based one
 * (xma_imdct.h) with exact cosines; the bit reader, bit writer and VLC tables are our own with FFmpeg's behaviour
 * (xma_bits.h); FFmpeg's decode loop (a packet fed again from where the decoder stopped until it is used up, then one
 * empty packet to drain) is the Decode function here. Logging is gone; every error path is kept.
 *
 * The bitstream, briefly: an XMA packet of 2048 bytes starts with a 32 bit header (6 bits frame count, 15 bits of the
 * frame that started in an earlier packet, 3 bits metadata, 8 bits how many packets of other streams follow). Frames
 * are bit aligned, prefixed with their length, and cross packets; each frame codes 512 samples per channel in up to
 * four subframes of 512, 256 or 128 samples, as WMA Pro does.
 */

#include "xma_decoder.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <numbers>
#include <vector>

#include "xma_bits.h"
#include "xma_imdct.h"
#include "xma_tables.h"

namespace detip::xma {

namespace {

constexpr int kMaxGroupChannels = 8;         // WMAPRO_MAX_CHANNELS, the decorrelation matrix size
constexpr int kMaxSubframes = 32;            // MAX_SUBFRAMES
constexpr int kMaxBands = 29;                // MAX_BANDS
constexpr int kMaxFrameSize = 32768;         // MAX_FRAMESIZE: the bit reservoir's bytes
constexpr int kFramePadding = 64;            // AV_INPUT_BUFFER_PADDING_SIZE
constexpr int kMaxStreams = 8;               // XMA_MAX_STREAMS
constexpr int kStreamChannels = 2;           // XMA_MAX_CHANNELS_STREAM
constexpr int kBlockMinBits = 6;             // WMAPRO_BLOCK_MIN_BITS
constexpr int kBlockMaxBits = 13;            // WMAPRO_BLOCK_MAX_BITS
constexpr int kBlockMaxSize = 1 << kBlockMaxBits;
constexpr int kBlockSizes = kBlockMaxBits - kBlockMinBits + 1;
constexpr int kPacketBytes = 2048;           // block_align of every XMA stream
constexpr int kSamplesPerFrame = 512;
constexpr int kMaxBufferedFrames = 64;       // XMADecodeCtx::samples holds 64 frames a channel
constexpr uint32_t kDecodeFlags = 0x10D6;    // what FFmpeg sets for every XMA stream
constexpr int kBitsPerSample = 16;

constexpr int kVlcBits = 9;                  // VLCBITS
constexpr int kScaleVlcBits = 8;             // SCALEVLCBITS

// ---------------------------------------------------------------------------------------------------------------------
// The tables every decoder reads: VLCs, IMDCTs, windows and the decorrelation sines, built once.

template <typename Code>
Vlc MakeVlc(int bits, int count, const Code* codes, const uint8_t* lengths) {
  std::vector<uint32_t> wide(codes, codes + count);
  return Vlc(bits, count, wide.data(), lengths);
}

struct SharedTables {
  Vlc sf_vlc = MakeVlc(kScaleVlcBits, HUFF_SCALE_SIZE, scale_huffcodes, scale_huffbits);
  Vlc sf_rl_vlc = MakeVlc(kVlcBits, HUFF_SCALE_RL_SIZE, scale_rl_huffcodes, scale_rl_huffbits);
  Vlc coef_vlc[2] = {MakeVlc(kVlcBits, HUFF_COEF0_SIZE, coef0_huffcodes, coef0_huffbits), MakeVlc(kVlcBits, HUFF_COEF1_SIZE, coef1_huffcodes, coef1_huffbits)};
  Vlc vec4_vlc = MakeVlc(kVlcBits, HUFF_VEC4_SIZE, vec4_huffcodes, vec4_huffbits);
  Vlc vec2_vlc = MakeVlc(kVlcBits, HUFF_VEC2_SIZE, vec2_huffcodes, vec2_huffbits);
  Vlc vec1_vlc = MakeVlc(kVlcBits, HUFF_VEC1_SIZE, vec1_huffcodes, vec1_huffbits);
  float sin64[33] = {};
  // By block size index (log2 of the subframe length minus kBlockMinBits): the IMDCT of twice that length and the
  // sine window of that length.
  std::vector<Imdct> imdct;
  std::vector<std::vector<float>> windows;

  SharedTables() {
    for (int i = 0; i < 33; ++i) sin64[i] = float(std::sin(i * std::numbers::pi / 64.0));
    for (int i = 0; i < kBlockSizes; ++i) {
      const double scale = 1.0 / double(1 << (kBlockMinBits + i - 1)) / double(1ll << (kBitsPerSample - 1));
      imdct.emplace_back(kBlockMinBits + 1 + i, scale);
      windows.push_back(SineWindow(1 << (kBlockMinBits + i)));
    }
  }
};

const SharedTables& Tables() {
  static const SharedTables tables;
  return tables;
}

int Log2(uint32_t v) { return v ? 31 - __builtin_clz(v) : 0; }

uint32_t FloatBits(float f) {
  uint32_t u;
  std::memcpy(&u, &f, 4);
  return u;
}
float BitsFloat(uint32_t u) {
  float f;
  std::memcpy(&f, &u, 4);
  return f;
}

// ff_wma_get_large_val.
uint32_t GetLargeVal(BitReader& gb) {
  int n_bits = 8;
  if (gb.Get1()) {
    n_bits += 8;
    if (gb.Get1()) {
      n_bits += 8;
      if (gb.Get1()) n_bits += 7;
    }
  }
  return gb.Get(n_bits);
}

// ff_wma_run_level_decode for WMA Pro (version 1). 0, or -1 for a broken escape or an overflow.
int RunLevelDecode(BitReader& gb, const Vlc& vlc, const float* level_table, const uint16_t* run_table, float* ptr, int offset, int num_coefs, int block_len, int frame_len_bits) {
  const uint32_t coef_mask = uint32_t(block_len - 1);
  for (; offset < num_coefs; offset++) {
    const int code = vlc.Read(gb);
    if (code > 1) {
      offset += run_table[code];
      const uint32_t sign = gb.Get1() - 1;
      ptr[offset & coef_mask] = BitsFloat(FloatBits(level_table[code]) ^ (sign & 0x80000000u));
    } else if (code == 1) {
      break;  // end of block
    } else {
      const int level = int(GetLargeVal(gb));
      if (gb.Get1()) {
        if (gb.Get1()) {
          if (gb.Get1()) return -1;  // broken escape sequence
          offset += int(gb.Get(frame_len_bits)) + 4;
        } else {
          offset += int(gb.Get(2)) + 1;
        }
      }
      const int sign = int(gb.Get1()) - 1;
      ptr[offset & coef_mask] = float((level ^ sign) - sign);
    }
  }
  // The end of block code may be left out.
  if (offset > num_coefs) return -1;
  return 0;
}

// avpriv_float_dsp's vector_fmul_window.
void VectorFmulWindow(float* dst, const float* src0, const float* src1, const float* win, int len) {
  dst += len;
  win += len;
  src0 += len;
  for (int i = -len, j = len - 1; i < 0; i++, j--) {
    const float s0 = src0[i];
    const float s1 = src1[j];
    const float wi = win[i];
    const float wj = win[j];
    dst[i] = s0 * wj - s1 * wi;
    dst[j] = s0 * wi + s1 * wj;
  }
}

void VectorFmulScalar(float* dst, const float* src, float mul, int len) {
  for (int i = 0; i < len; ++i) dst[i] = src[i] * mul;
}

// ff_exp10.
float Exp10(double x) { return float(std::exp2(3.32192809488736234787 * x)); }

// ---------------------------------------------------------------------------------------------------------------------
// One XMA stream (one or two channels): WMAProDecodeCtx.

struct ChannelContext {
  int16_t prev_block_len = 0;
  uint8_t transmit_coefs = 0;
  uint8_t num_subframes = 0;
  uint16_t subframe_len[kMaxSubframes] = {};
  uint16_t subframe_offset[kMaxSubframes] = {};
  uint8_t cur_subframe = 0;
  uint16_t decoded_samples = 0;
  uint8_t grouped = 0;
  int quant_step = 0;
  int8_t reuse_sf = 0;
  int8_t scale_factor_step = 0;
  int max_scale_factor = 0;
  int saved_scale_factors[2][kMaxBands] = {};
  int8_t scale_factor_idx = 0;
  int* scale_factors = nullptr;
  uint8_t table_idx = 0;
  float* coeffs = nullptr;
  uint16_t num_vec_coeffs = 0;
  alignas(32) float out[kBlockMaxSize + kBlockMaxSize / 2] = {};
};

struct ChannelGroup {
  uint8_t num_channels = 0;
  int8_t transform = 0;
  int8_t transform_band[kMaxBands] = {};
  float decorrelation_matrix[kMaxGroupChannels * kMaxGroupChannels] = {};
  float* channel_data[kMaxGroupChannels] = {};
};

class StreamDecoder {
 public:
  // decode_init for one stream of an XMA2 file of `channels` channels (XMA2WAVEFORMATEX: streams of two channels, the
  // last of one when the count is odd).
  bool Init(int stream, int channels, int sample_rate);

  // decode_packet. `data` and `size` are what is left of the packet (FFmpeg's avpkt), size 0 to drain. Returns the
  // bytes used, or a negative error; `frame` gets 512 samples a channel when *got_frame is set.
  int DecodePacket(const uint8_t* data, int size, float (*frame)[kSamplesPerFrame], bool* got_frame);

  int NumChannels() const { return nb_channels; }
  bool PacketDone() const { return packet_done; }
  bool PacketLoss() const { return packet_loss; }
  int SkipPackets() const { return skip_packets; }
  void SetSkipPackets(int value) { skip_packets = uint8_t(value); }

 private:
  int DecodeSubframeLength(int offset);
  int DecodeTileHeader();
  void DecodeDecorrelationMatrix(ChannelGroup* chgroup);
  int DecodeChannelTransform();
  int DecodeCoeffs(int c);
  int DecodeScaleFactors();
  void InverseChannelTransform();
  void Window();
  int DecodeSubframe();
  int DecodeFrame(float (*frame)[kSamplesPerFrame], bool* got_frame);
  int RemainingBits(const BitReader& reader) const { return buf_bit_size - reader.Count(); }
  void SaveBits(BitReader& reader, int len, bool append);

  // Frame size dependent information, set by Init.
  uint8_t len_prefix = 0;
  uint8_t dynamic_range_compression = 0;
  uint16_t samples_per_frame = 0;
  uint16_t log2_frame_size = 0;
  int8_t lfe_channel = -1;
  uint8_t max_num_subframes = 0;
  uint8_t subframe_len_bits = 0;
  uint8_t max_subframe_len_bit = 0;
  uint16_t min_samples_per_subframe = 0;
  int8_t num_sfb[kBlockSizes] = {};
  int16_t sfb_offsets[kBlockSizes][kMaxBands] = {};
  int8_t sf_offsets[kBlockSizes][kBlockSizes][kMaxBands] = {};
  int16_t subwoofer_cutoffs[kBlockSizes] = {};

  // Packet decode state.
  BitReader pgb;
  int next_packet_start = 0;
  uint8_t packet_offset = 0;
  int num_saved_bits = 0;
  int frame_offset = 0;
  int subframe_offset = 0;
  bool packet_loss = false;
  bool packet_done = false;
  bool eof_done = false;

  // Frame decode state.
  BitWriter pb;
  BitReader gb;
  int buf_bit_size = 0;
  uint8_t drc_gain = 0;
  int8_t skip_frame = 0;
  int8_t parsed_all_subframes = 0;
  uint8_t skip_packets = 0;

  // Subframe decode state.
  int16_t subframe_len = 0;
  int8_t nb_channels = 0;
  int8_t channels_for_cur_subframe = 0;
  int8_t channel_indexes_for_cur_subframe[kStreamChannels] = {};
  int8_t num_bands = 0;
  int8_t transmit_num_vec_coeffs = 0;
  const int16_t* cur_sfb_offsets = nullptr;
  uint8_t table_idx = 0;
  int8_t esc_len = 0;

  uint8_t num_chgroups = 0;
  ChannelGroup chgroup[kStreamChannels];
  ChannelContext channel[kStreamChannels];

  alignas(32) float tmp[kBlockMaxSize] = {};
  uint8_t frame_data[kMaxFrameSize + kFramePadding] = {};
};

// get_rate: the rate the scale factor bands are laid out for.
int BandRate(int sample_rate) {
  if (sample_rate > 44100) return 48000;
  if (sample_rate > 32000) return 44100;
  if (sample_rate > 24000) return 32000;
  return 24000;
}

bool StreamDecoder::Init(int stream, int channels, int sample_rate) {
  pb.Reset(frame_data, kMaxFrameSize);

  nb_channels = int8_t((stream + 1) * kStreamChannels > channels ? 1 : 2);

  log2_frame_size = uint16_t(Log2(kPacketBytes) + 4);
  skip_frame = 0;
  packet_loss = true;
  len_prefix = uint8_t(kDecodeFlags & 0x40);
  samples_per_frame = kSamplesPerFrame;

  const int log2_max_num_subframes = int((kDecodeFlags & 0x38) >> 3);
  max_num_subframes = uint8_t(1 << log2_max_num_subframes);
  if (max_num_subframes == 16 || max_num_subframes == 4) max_subframe_len_bit = 1;
  subframe_len_bits = uint8_t(Log2(uint32_t(log2_max_num_subframes)) + 1);

  const int num_possible_block_sizes = log2_max_num_subframes + 1;
  min_samples_per_subframe = uint16_t(samples_per_frame / max_num_subframes);
  dynamic_range_compression = uint8_t(kDecodeFlags & 0x80);

  if (max_num_subframes > kMaxSubframes || min_samples_per_subframe < (1 << kBlockMinBits) || sample_rate <= 0) return false;
  if (nb_channels <= 0 || nb_channels > kStreamChannels || nb_channels > channels) return false;

  for (int i = 0; i < nb_channels; i++) channel[i].prev_block_len = int16_t(samples_per_frame);

  // No channel mask for XMA, so no LFE channel.
  lfe_channel = -1;

  // The number of scale factor bands and their offsets for every possible block size.
  const int rate = BandRate(sample_rate);
  for (int i = 0; i < num_possible_block_sizes; i++) {
    const int block_len = samples_per_frame >> i;
    int band = 1;
    sfb_offsets[i][0] = 0;
    for (int x = 0; x < kMaxBands - 1 && sfb_offsets[i][band - 1] < block_len; x++) {
      int offset = (block_len * 2 * critical_freq[x]) / rate + 2;
      offset &= ~3;
      if (offset > sfb_offsets[i][band - 1]) sfb_offsets[i][band++] = int16_t(offset);
      if (offset >= block_len) break;
    }
    sfb_offsets[i][band - 1] = int16_t(block_len);
    num_sfb[i] = int8_t(band - 1);
    if (num_sfb[i] <= 0) return false;
  }

  // Scale factors can be shared between blocks of different size, each with its own band layout; sf_offsets finds the
  // band of one layout that covers a band of another.
  for (int i = 0; i < num_possible_block_sizes; i++) {
    for (int b = 0; b < num_sfb[i]; b++) {
      const int offset = ((sfb_offsets[i][b] + sfb_offsets[i][b + 1] - 1) << i) >> 1;
      for (int x = 0; x < num_possible_block_sizes; x++) {
        int v = 0;
        while ((sfb_offsets[x][v + 1] << x) < offset) {
          v++;
          if (v >= kMaxBands) return false;
        }
        sf_offsets[i][x][b] = int8_t(v);
      }
    }
  }

  for (int i = 0; i < num_possible_block_sizes; i++) {
    const int block_size = samples_per_frame >> i;
    const int cutoff = int((440ll * block_size + 3ll * (sample_rate >> 1) - 1) / sample_rate);
    subwoofer_cutoffs[i] = int16_t(std::clamp(cutoff, 4, block_size));
  }
  return true;
}

int StreamDecoder::DecodeSubframeLength(int offset) {
  int frame_len_shift = 0;

  // No need to read when only one length is possible.
  if (offset == samples_per_frame - min_samples_per_subframe) return min_samples_per_subframe;
  if (gb.Left() < 1) return -1;

  // 1 bit says whether the subframe is of maximum length.
  if (max_subframe_len_bit) {
    if (gb.Get1()) frame_len_shift = 1 + int(gb.Get(subframe_len_bits - 1));
  } else {
    frame_len_shift = int(gb.Get(subframe_len_bits));
  }

  const int len = samples_per_frame >> frame_len_shift;
  if (len < min_samples_per_subframe || len > samples_per_frame) return -1;
  return len;
}

int StreamDecoder::DecodeTileHeader() {
  uint16_t num_samples[kStreamChannels] = {};
  uint8_t contains_subframe[kStreamChannels] = {};
  int channels_for_subframe = nb_channels;
  int fixed_channel_layout = 0;
  int min_channel_len = 0;

  for (int c = 0; c < nb_channels; c++) channel[c].num_subframes = 0;

  if (max_num_subframes == 1 || gb.Get1()) fixed_channel_layout = 1;

  // Loop until the frame is split between the subframes.
  do {
    for (int c = 0; c < nb_channels; c++) {
      if (num_samples[c] == min_channel_len) {
        if (fixed_channel_layout || channels_for_subframe == 1 || (min_channel_len == samples_per_frame - min_samples_per_subframe)) contains_subframe[c] = 1;
        else contains_subframe[c] = uint8_t(gb.Get1());
      } else {
        contains_subframe[c] = 0;
      }
    }

    const int len = DecodeSubframeLength(min_channel_len);
    if (len <= 0) return -1;

    min_channel_len += len;
    for (int c = 0; c < nb_channels; c++) {
      ChannelContext* chan = &channel[c];
      if (contains_subframe[c]) {
        if (chan->num_subframes >= kMaxSubframes) return -1;
        chan->subframe_len[chan->num_subframes] = uint16_t(len);
        num_samples[c] = uint16_t(num_samples[c] + len);
        ++chan->num_subframes;
        if (num_samples[c] > samples_per_frame) return -1;
      } else if (num_samples[c] <= min_channel_len) {
        if (num_samples[c] < min_channel_len) {
          channels_for_subframe = 0;
          min_channel_len = num_samples[c];
        }
        ++channels_for_subframe;
      }
    }
  } while (min_channel_len < samples_per_frame);

  for (int c = 0; c < nb_channels; c++) {
    int offset = 0;
    for (int i = 0; i < channel[c].num_subframes; i++) {
      channel[c].subframe_offset[i] = uint16_t(offset);
      offset += channel[c].subframe_len[i];
    }
  }
  return 0;
}

void StreamDecoder::DecodeDecorrelationMatrix(ChannelGroup* group) {
  const float* sin64 = Tables().sin64;
  int offset = 0;
  int8_t rotation_offset[kMaxGroupChannels * kMaxGroupChannels];
  std::memset(group->decorrelation_matrix, 0, sizeof(float) * nb_channels * nb_channels);

  for (int i = 0; i < (group->num_channels * (group->num_channels - 1)) >> 1; i++) rotation_offset[i] = int8_t(gb.Get(6));

  for (int i = 0; i < group->num_channels; i++) group->decorrelation_matrix[group->num_channels * i + i] = gb.Get1() ? 1.0f : -1.0f;

  for (int i = 1; i < group->num_channels; i++) {
    for (int x = 0; x < i; x++) {
      for (int y = 0; y < i + 1; y++) {
        const float v1 = group->decorrelation_matrix[x * group->num_channels + y];
        const float v2 = group->decorrelation_matrix[i * group->num_channels + y];
        const int n = rotation_offset[offset + x];
        float sinv;
        float cosv;
        if (n < 32) {
          sinv = sin64[n];
          cosv = sin64[32 - n];
        } else {
          sinv = sin64[64 - n];
          cosv = -sin64[n - 32];
        }
        group->decorrelation_matrix[y + x * group->num_channels] = (v1 * sinv) - (v2 * cosv);
        group->decorrelation_matrix[y + i * group->num_channels] = (v1 * cosv) + (v2 * sinv);
      }
    }
    offset += i;
  }
}

int StreamDecoder::DecodeChannelTransform() {
  // In the one channel case channel transforms are pointless.
  num_chgroups = 0;
  if (nb_channels > 1) {
    int remaining_channels = channels_for_cur_subframe;

    if (gb.Get1()) return -1;  // "Channel transform bit", not supported by FFmpeg either

    for (num_chgroups = 0; remaining_channels && num_chgroups < channels_for_cur_subframe; num_chgroups++) {
      ChannelGroup* group = &chgroup[num_chgroups];
      float** channel_data = group->channel_data;
      group->num_channels = 0;
      group->transform = 0;

      // The channel mask.
      if (remaining_channels > 2) {
        for (int i = 0; i < channels_for_cur_subframe; i++) {
          const int channel_idx = channel_indexes_for_cur_subframe[i];
          if (!channel[channel_idx].grouped && gb.Get1()) {
            ++group->num_channels;
            channel[channel_idx].grouped = 1;
            *channel_data++ = channel[channel_idx].coeffs;
          }
        }
      } else {
        group->num_channels = uint8_t(remaining_channels);
        for (int i = 0; i < channels_for_cur_subframe; i++) {
          const int channel_idx = channel_indexes_for_cur_subframe[i];
          if (!channel[channel_idx].grouped) *channel_data++ = channel[channel_idx].coeffs;
          channel[channel_idx].grouped = 1;
        }
      }

      // The transform type.
      if (group->num_channels == 2) {
        if (gb.Get1()) {
          if (gb.Get1()) return -1;  // unknown channel transform type
        } else {
          group->transform = 1;
          if (nb_channels == 2) {
            group->decorrelation_matrix[0] = 1.0f;
            group->decorrelation_matrix[1] = -1.0f;
            group->decorrelation_matrix[2] = 1.0f;
            group->decorrelation_matrix[3] = 1.0f;
          } else {
            // cos(pi/4)
            group->decorrelation_matrix[0] = 0.70703125f;
            group->decorrelation_matrix[1] = -0.70703125f;
            group->decorrelation_matrix[2] = 0.70703125f;
            group->decorrelation_matrix[3] = 0.70703125f;
          }
        }
      } else if (group->num_channels > 2) {
        if (gb.Get1()) {
          group->transform = 1;
          if (gb.Get1()) {
            DecodeDecorrelationMatrix(group);
          } else if (group->num_channels <= 6) {
            std::memcpy(group->decorrelation_matrix, default_decorrelation[group->num_channels], group->num_channels * group->num_channels * sizeof(float));
          }
        }
      }

      // Transform on or off, for every band or band by band.
      if (group->transform) {
        if (!gb.Get1()) {
          for (int i = 0; i < num_bands; i++) group->transform_band[i] = int8_t(gb.Get1());
        } else {
          std::memset(group->transform_band, 1, size_t(num_bands));
        }
      }
      remaining_channels -= group->num_channels;
    }
  }
  return 0;
}

int StreamDecoder::DecodeCoeffs(int c) {
  // Integers 0 to 15 as single precision floats, so a sign can be flipped in the bits.
  static constexpr uint32_t kFloatValues[16] = {
      0x00000000, 0x3f800000, 0x40000000, 0x40400000, 0x40800000, 0x40a00000, 0x40c00000, 0x40e00000,
      0x41000000, 0x41100000, 0x41200000, 0x41300000, 0x41400000, 0x41500000, 0x41600000, 0x41700000,
  };
  const SharedTables& tables = Tables();
  ChannelContext* ci = &channel[c];
  int rl_mode = 0;
  int cur_coeff = 0;
  int num_zeros = 0;

  const int vlctable = int(gb.Get1());
  const Vlc& vlc = tables.coef_vlc[vlctable];
  const uint16_t* run = vlctable ? coef1_run : coef0_run;
  const float* level = vlctable ? coef1_level : coef0_level;

  // Vector coded coefficients.
  while ((transmit_num_vec_coeffs || !rl_mode) && (cur_coeff + 3 < ci->num_vec_coeffs)) {
    uint32_t vals[4];
    // A code the tables don't hold ends the channel's coefficients (FFmpeg would index its tables with it).
    int idx = tables.vec4_vlc.Read(gb);
    if (idx < 0) return -1;

    if (idx == HUFF_VEC4_SIZE - 1) {
      for (int i = 0; i < 4; i += 2) {
        idx = tables.vec2_vlc.Read(gb);
        if (idx < 0) return -1;
        if (idx == HUFF_VEC2_SIZE - 1) {
          const int c0 = tables.vec1_vlc.Read(gb);
          if (c0 < 0) return -1;
          uint32_t v0 = uint32_t(c0);
          if (v0 == HUFF_VEC1_SIZE - 1) v0 += GetLargeVal(gb);
          const int c1 = tables.vec1_vlc.Read(gb);
          if (c1 < 0) return -1;
          uint32_t v1 = uint32_t(c1);
          if (v1 == HUFF_VEC1_SIZE - 1) v1 += GetLargeVal(gb);
          vals[i] = FloatBits(float(v0));
          vals[i + 1] = FloatBits(float(v1));
        } else {
          vals[i] = kFloatValues[symbol_to_vec2[idx] >> 4];
          vals[i + 1] = kFloatValues[symbol_to_vec2[idx] & 0xF];
        }
      }
    } else {
      vals[0] = kFloatValues[symbol_to_vec4[idx] >> 12];
      vals[1] = kFloatValues[(symbol_to_vec4[idx] >> 8) & 0xF];
      vals[2] = kFloatValues[(symbol_to_vec4[idx] >> 4) & 0xF];
      vals[3] = kFloatValues[symbol_to_vec4[idx] & 0xF];
    }

    // The signs.
    for (int i = 0; i < 4; i++) {
      if (vals[i]) {
        const uint32_t sign = gb.Get1() - 1;
        ci->coeffs[cur_coeff] = BitsFloat(vals[i] ^ (sign << 31));
        num_zeros = 0;
      } else {
        ci->coeffs[cur_coeff] = 0;
        // Switch to run level mode after subframe_len / 256 zeros in a row.
        rl_mode |= (++num_zeros > (subframe_len >> 8));
      }
      ++cur_coeff;
    }
  }

  // Run level coded coefficients.
  if (cur_coeff < subframe_len) {
    std::memset(&ci->coeffs[cur_coeff], 0, sizeof(float) * size_t(subframe_len - cur_coeff));
    if (RunLevelDecode(gb, vlc, level, run, ci->coeffs, cur_coeff, subframe_len, subframe_len, esc_len)) return -1;
  }
  return 0;
}

int StreamDecoder::DecodeScaleFactors() {
  const SharedTables& tables = Tables();
  for (int i = 0; i < channels_for_cur_subframe; i++) {
    const int c = channel_indexes_for_cur_subframe[i];
    ChannelContext& ch = channel[c];
    ch.scale_factors = ch.saved_scale_factors[!ch.scale_factor_idx];
    int* sf_end = ch.scale_factors + num_bands;

    // Resample the scale factors for the new block size; the last transmitted ones are kept in saved_scale_factors,
    // as they may be resampled several times before new ones come.
    if (ch.reuse_sf) {
      const int8_t* offsets = sf_offsets[table_idx][ch.table_idx];
      for (int b = 0; b < num_bands; b++) ch.scale_factors[b] = ch.saved_scale_factors[ch.scale_factor_idx][*offsets++];
    }

    if (!ch.cur_subframe || gb.Get1()) {
      if (!ch.reuse_sf) {
        // DPCM coded scale factors.
        ch.scale_factor_step = int8_t(gb.Get(2) + 1);
        int val = 45 / ch.scale_factor_step;
        for (int* sf = ch.scale_factors; sf < sf_end; sf++) {
          val += tables.sf_vlc.Read(gb) - 60;
          *sf = val;
        }
      } else {
        // Run level coded differences to the resampled factors.
        for (int b = 0; b < num_bands; b++) {
          int skip;
          int val;
          int sign;
          const int idx = tables.sf_rl_vlc.Read(gb);
          if (idx < 0) return -1;
          if (!idx) {
            const uint32_t code = gb.Get(14);
            val = int(code >> 6);
            sign = int(code & 1) - 1;
            skip = int((code & 0x3f) >> 1);
          } else if (idx == 1) {
            break;
          } else {
            skip = scale_rl_run[idx];
            val = scale_rl_level[idx];
            sign = int(gb.Get1()) - 1;
          }
          b += skip;
          if (b >= num_bands) return -1;  // invalid scale factor coding
          ch.scale_factors[b] += (val ^ sign) - sign;
        }
      }
      // Swap the buffers.
      ch.scale_factor_idx = int8_t(!ch.scale_factor_idx);
      ch.table_idx = table_idx;
      ch.reuse_sf = 1;
    }

    // The new maximum.
    ch.max_scale_factor = ch.scale_factors[0];
    for (int* sf = ch.scale_factors + 1; sf < sf_end; sf++) ch.max_scale_factor = std::max(ch.max_scale_factor, *sf);
  }
  return 0;
}

void StreamDecoder::InverseChannelTransform() {
  for (int i = 0; i < num_chgroups; i++) {
    if (!chgroup[i].transform) continue;
    float data[kMaxGroupChannels];
    const int num_channels = chgroup[i].num_channels;
    float** ch_data = chgroup[i].channel_data;
    float** ch_end = ch_data + num_channels;
    const int8_t* tb = chgroup[i].transform_band;

    // Multichannel decorrelation.
    for (const int16_t* sfb = cur_sfb_offsets; sfb < cur_sfb_offsets + num_bands; sfb++) {
      if (*tb++ == 1) {
        // Multiply the values with the decorrelation matrix.
        for (int y = sfb[0]; y < std::min<int>(sfb[1], subframe_len); y++) {
          const float* mat = chgroup[i].decorrelation_matrix;
          const float* data_end = data + num_channels;
          float* data_ptr = data;
          for (float** ch = ch_data; ch < ch_end; ch++) *data_ptr++ = (*ch)[y];
          for (float** ch = ch_data; ch < ch_end; ch++) {
            float sum = 0;
            data_ptr = data;
            while (data_ptr < data_end) sum += *data_ptr++ * *mat++;
            (*ch)[y] = sum;
          }
        }
      } else if (nb_channels == 2) {
        const int len = std::min<int>(sfb[1], subframe_len) - sfb[0];
        VectorFmulScalar(ch_data[0] + sfb[0], ch_data[0] + sfb[0], float(181.0 / 128), len);
        VectorFmulScalar(ch_data[1] + sfb[0], ch_data[1] + sfb[0], float(181.0 / 128), len);
      }
    }
  }
}

void StreamDecoder::Window() {
  const SharedTables& tables = Tables();
  for (int i = 0; i < channels_for_cur_subframe; i++) {
    const int c = channel_indexes_for_cur_subframe[i];
    int winlen = channel[c].prev_block_len;
    float* start = channel[c].coeffs - (winlen >> 1);

    if (subframe_len < winlen) {
      start += (winlen - subframe_len) >> 1;
      winlen = subframe_len;
    }

    const float* window = tables.windows[Log2(uint32_t(winlen)) - kBlockMinBits].data();
    winlen >>= 1;
    VectorFmulWindow(start, start, start + winlen, window, winlen);
    channel[c].prev_block_len = subframe_len;
  }
}

int StreamDecoder::DecodeSubframe() {
  int offset = samples_per_frame;
  int len = samples_per_frame;
  int total_samples = samples_per_frame * nb_channels;
  int transmit_coeffs = 0;

  subframe_offset = gb.Count();

  // Reset the channels and find the next block: the next one of the channel with the fewest decoded samples.
  for (int i = 0; i < nb_channels; i++) {
    channel[i].grouped = 0;
    if (offset > channel[i].decoded_samples) {
      offset = channel[i].decoded_samples;
      len = channel[i].subframe_len[channel[i].cur_subframe];
    }
  }

  // Every channel that holds that block.
  channels_for_cur_subframe = 0;
  for (int i = 0; i < nb_channels; i++) {
    const int cur_subframe = channel[i].cur_subframe;
    total_samples -= channel[i].decoded_samples;
    if (offset == channel[i].decoded_samples && len == channel[i].subframe_len[cur_subframe]) {
      total_samples -= channel[i].subframe_len[cur_subframe];
      channel[i].decoded_samples = uint16_t(channel[i].decoded_samples + channel[i].subframe_len[cur_subframe]);
      channel_indexes_for_cur_subframe[channels_for_cur_subframe] = int8_t(i);
      ++channels_for_cur_subframe;
    }
  }

  // Whether the frame is complete after this block.
  if (!total_samples) parsed_all_subframes = 1;

  // The scale factor bands of this block size.
  table_idx = uint8_t(Log2(uint32_t(samples_per_frame / len)));
  num_bands = num_sfb[table_idx];
  cur_sfb_offsets = sfb_offsets[table_idx];
  const int cur_subwoofer_cutoff = subwoofer_cutoffs[table_idx];

  offset += samples_per_frame >> 1;
  for (int i = 0; i < channels_for_cur_subframe; i++) {
    const int c = channel_indexes_for_cur_subframe[i];
    channel[c].coeffs = &channel[c].out[offset];
  }

  subframe_len = int16_t(len);
  esc_len = int8_t(Log2(uint32_t(subframe_len - 1)) + 1);

  // Skip the extended header, if any.
  if (gb.Get1()) {
    int num_fill_bits = int(gb.Get(2));
    if (!num_fill_bits) {
      const int bits = int(gb.Get(4));
      num_fill_bits = int(gb.GetZ(bits)) + 1;
    }
    if (num_fill_bits >= 0) {
      if (gb.Count() + num_fill_bits > num_saved_bits) return -1;  // invalid number of fill bits
      gb.Skip(num_fill_bits);
    }
  }

  // A reserved bit.
  if (gb.Get1()) return -1;

  if (DecodeChannelTransform() < 0) return -1;

  for (int i = 0; i < channels_for_cur_subframe; i++) {
    const int c = channel_indexes_for_cur_subframe[i];
    if ((channel[c].transmit_coefs = uint8_t(gb.Get1()))) transmit_coeffs = 1;
  }

  if (subframe_len > kBlockMaxSize) return -1;
  if (transmit_coeffs) {
    int quant_step = 90 * kBitsPerSample >> 4;

    // The number of vector coded coefficients.
    if ((transmit_num_vec_coeffs = int8_t(gb.Get1()))) {
      const int num_bits = Log2(uint32_t((subframe_len + 3) / 4)) + 1;
      for (int i = 0; i < channels_for_cur_subframe; i++) {
        const int c = channel_indexes_for_cur_subframe[i];
        const int num_vec_coeffs = int(gb.Get(num_bits)) << 2;
        if (num_vec_coeffs > subframe_len) return -1;
        if (num_vec_coeffs + offset > int(std::size(channel[c].out))) return -1;
        channel[c].num_vec_coeffs = uint16_t(num_vec_coeffs);
      }
    } else {
      for (int i = 0; i < channels_for_cur_subframe; i++) channel[channel_indexes_for_cur_subframe[i]].num_vec_coeffs = uint16_t(subframe_len);
    }

    // The quantization step.
    int step = gb.GetSigned(6);
    quant_step += step;
    if (step == -32 || step == 31) {
      const int sign = (step == 31) - 1;
      int quant = 0;
      while (gb.Count() + 5 < num_saved_bits && (step = int(gb.Get(5))) == 31) quant += 31;
      quant_step += ((quant + step) ^ sign) - sign;
    }

    // The step's modifiers for every channel.
    if (channels_for_cur_subframe == 1) {
      channel[channel_indexes_for_cur_subframe[0]].quant_step = quant_step;
    } else {
      const int modifier_len = int(gb.Get(3));
      for (int i = 0; i < channels_for_cur_subframe; i++) {
        const int c = channel_indexes_for_cur_subframe[i];
        channel[c].quant_step = quant_step;
        if (gb.Get1()) {
          if (modifier_len) channel[c].quant_step += int(gb.Get(modifier_len)) + 1;
          else ++channel[c].quant_step;
        }
      }
    }

    if (DecodeScaleFactors() < 0) return -1;
  }

  // The coefficients.
  for (int i = 0; i < channels_for_cur_subframe; i++) {
    const int c = channel_indexes_for_cur_subframe[i];
    if (channel[c].transmit_coefs && gb.Count() < num_saved_bits) DecodeCoeffs(c);
    else std::memset(channel[c].coeffs, 0, sizeof(float) * size_t(len));
  }

  if (transmit_coeffs) {
    const Imdct& imdct = Tables().imdct[Log2(uint32_t(len)) - kBlockMinBits];
    // Rebuild the channels.
    InverseChannelTransform();
    for (int i = 0; i < channels_for_cur_subframe; i++) {
      const int c = channel_indexes_for_cur_subframe[i];
      const int* sf = channel[c].scale_factors;

      if (c == lfe_channel) std::memset(&tmp[cur_subwoofer_cutoff], 0, sizeof(float) * size_t(len - cur_subwoofer_cutoff));

      // Inverse quantization and rescaling.
      for (int b = 0; b < num_bands; b++) {
        const int end = std::min<int>(cur_sfb_offsets[b + 1], subframe_len);
        const int exp = channel[c].quant_step - (channel[c].max_scale_factor - *sf++) * channel[c].scale_factor_step;
        const float quant = Exp10(exp / 20.0);
        const int start = cur_sfb_offsets[b];
        VectorFmulScalar(tmp + start, channel[c].coeffs + start, quant, end - start);
      }

      // The IMDCT (imdct_half, a DCT IV with reversal).
      imdct.Half(channel[c].coeffs, tmp);
    }
  }

  // Window and overlap add.
  Window();

  for (int i = 0; i < channels_for_cur_subframe; i++) {
    const int c = channel_indexes_for_cur_subframe[i];
    if (channel[c].cur_subframe >= channel[c].num_subframes) return -1;  // broken subframe
    ++channel[c].cur_subframe;
  }
  return 0;
}

// decode_frame: 0 when the trailer bit says this was the packet's last frame, 1 when more follow.
int StreamDecoder::DecodeFrame(float (*frame)[kSamplesPerFrame], bool* got_frame) {
  int len = 0;

  if (len_prefix) len = int(gb.Get(log2_frame_size));

  if (DecodeTileHeader()) {
    packet_loss = true;
    return 0;
  }

  // The post processing transform.
  if (nb_channels > 1 && gb.Get1()) {
    if (gb.Get1()) {
      for (int i = 0; i < nb_channels * nb_channels; i++) gb.Skip(4);
    }
  }

  // Dynamic range compression.
  if (dynamic_range_compression) drc_gain = uint8_t(gb.Get(8));

  // Samples to skip at the start (usually set on the first frame) and at the end (sometimes on the last); FFmpeg reads
  // and ignores them, and so does this port, so its output matches FFmpeg's.
  if (gb.Get1()) {
    if (gb.Get1()) gb.Skip(Log2(uint32_t(samples_per_frame * 2)));
    if (gb.Get1()) gb.Skip(Log2(uint32_t(samples_per_frame * 2)));
  }

  // Reset the subframe states.
  parsed_all_subframes = 0;
  for (int i = 0; i < nb_channels; i++) {
    channel[i].decoded_samples = 0;
    channel[i].cur_subframe = 0;
    channel[i].reuse_sf = 0;
  }

  // Every subframe.
  while (!parsed_all_subframes) {
    if (DecodeSubframe() < 0) {
      packet_loss = true;
      return 0;
    }
  }

  // The output, then the second half of the IMDCT output kept for the next frame.
  for (int i = 0; i < nb_channels; i++) std::memcpy(frame[i], channel[i].out, sizeof(float) * samples_per_frame);
  for (int i = 0; i < nb_channels; i++) std::memcpy(&channel[i].out[0], &channel[i].out[samples_per_frame], sizeof(float) * samples_per_frame >> 1);

  if (skip_frame) {
    skip_frame = 0;
    *got_frame = false;
  } else {
    *got_frame = true;
  }

  if (len_prefix) {
    if (len != (gb.Count() - frame_offset) + 2) {
      packet_loss = true;
      return 0;
    }
    // Skip the rest of the frame.
    gb.Skip(len - (gb.Count() - frame_offset) - 1);
  } else {
    while (gb.Count() < num_saved_bits && gb.Get1() == 0) {
    }
  }

  // The trailer bit.
  return int(gb.Get1());
}

// save_bits: a (partial) frame into the bit reservoir. Not appending starts the reservoir again at the byte the frame
// starts in, so the frame's first bits keep their place in the byte; appending adds to it.
void StreamDecoder::SaveBits(BitReader& reader, int len, bool append) {
  int buflen;
  if (!append) {
    frame_offset = reader.Count() & 7;
    num_saved_bits = frame_offset;
    pb.Reset(frame_data, kMaxFrameSize);
    buflen = (num_saved_bits + len + 7) >> 3;
  } else {
    buflen = (pb.Count() + len + 7) >> 3;
  }

  if (len <= 0 || buflen > kMaxFrameSize) {
    packet_loss = true;  // "Too small input buffer"
    return;
  }
  if (len > pb.Left()) {
    packet_loss = true;
    return;
  }

  num_saved_bits += len;
  if (!append) {
    // ff_copy_bits from the byte the frame starts in, then the reader skips the frame.
    BitReader from(reader.Buffer(), reader.SizeBits(), reader.Bytes());
    from.Skip(reader.Count() & ~7);
    pb.Copy(from, num_saved_bits);
  } else {
    const int align = std::min(8 - (reader.Count() & 7), len);
    pb.Put(align, reader.Get(align));
    len -= align;
    BitReader from = reader;
    pb.Copy(from, len);
  }
  reader.Skip(len);

  pb.Sync();
  gb = BitReader(frame_data, num_saved_bits, pb.ReadableBytes());
  gb.Skip(frame_offset);
}

int StreamDecoder::DecodePacket(const uint8_t* buf, int buf_size, float (*frame)[kSamplesPerFrame], bool* got_frame) {
  *got_frame = false;

  if (!buf_size) {
    // After the stream's end, the last IMDCT half is still owed.
    packet_done = false;
    if (eof_done) return 0;
    for (int i = 0; i < nb_channels; i++) {
      std::memset(frame[i], 0, sizeof(float) * samples_per_frame);
      std::memcpy(frame[i], channel[i].out, sizeof(float) * samples_per_frame >> 1);
    }
    eof_done = true;
    packet_done = true;
    *got_frame = true;
    return 0;
  }

  if (packet_done || packet_loss) {
    packet_done = false;

    next_packet_start = buf_size - std::min(buf_size, kPacketBytes);
    buf_size = std::min(buf_size, kPacketBytes);
    buf_bit_size = buf_size << 3;

    // The packet header: the frame count, the bits of the frame begun in an earlier packet, the metadata and how many
    // packets of other streams follow.
    pgb = BitReader(buf, buf_bit_size, buf_size);
    pgb.Skip(6);
    int num_bits_prev_frame = int(pgb.Get(log2_frame_size));
    pgb.Skip(3);
    skip_packets = uint8_t(pgb.Get(8));

    if (num_bits_prev_frame > 0) {
      const int remaining_packet_bits = buf_bit_size - pgb.Count();
      if (num_bits_prev_frame >= remaining_packet_bits) {
        num_bits_prev_frame = remaining_packet_bits;
        packet_done = true;
      }
      // Complete the frame begun in the earlier packet, and decode it if it is whole.
      SaveBits(pgb, num_bits_prev_frame, true);
      if (!packet_loss) DecodeFrame(frame, got_frame);
    }

    if (packet_loss) {
      // Forget the saved bits, so no incomplete frame is decoded.
      num_saved_bits = 0;
      packet_loss = false;
    }
  } else {
    if (buf_size < next_packet_start) {
      packet_loss = true;
      return -1;
    }
    buf_bit_size = (buf_size - next_packet_start) << 3;
    pgb = BitReader(buf, buf_bit_size, buf_size);
    pgb.Skip(packet_offset);
    int frame_size;
    if (len_prefix && RemainingBits(pgb) > log2_frame_size && (frame_size = int(pgb.Show(log2_frame_size))) && frame_size <= RemainingBits(pgb)) {
      SaveBits(pgb, frame_size, false);
      if (!packet_loss) packet_done = !DecodeFrame(frame, got_frame);
    } else if (!len_prefix && num_saved_bits > gb.Count()) {
      packet_done = !DecodeFrame(frame, got_frame);
    } else {
      packet_done = true;
    }
  }

  if (RemainingBits(pgb) < 0) packet_loss = true;  // overread

  // Keep the rest of the packet for the frame it begins.
  if (packet_done && !packet_loss && RemainingBits(pgb) > 0) SaveBits(pgb, RemainingBits(pgb), false);

  packet_offset = uint8_t(pgb.Count() & 7);
  if (packet_loss) return -1;
  return pgb.Count() >> 3;
}

// ---------------------------------------------------------------------------------------------------------------------
// The streams of one wave together: XMADecodeCtx.

class XmaDecoder {
 public:
  bool Init(int channels, int sample_rate) {
    num_streams_ = (channels + 1) / 2;
    if (num_streams_ <= 0 || num_streams_ > kMaxStreams) return false;
    int start_channels = 0;
    for (int i = 0; i < num_streams_; i++) {
      streams_[i] = std::make_unique<StreamDecoder>();
      if (!streams_[i]->Init(i, channels, sample_rate)) return false;
      start_channel_[i] = start_channels;
      start_channels += streams_[i]->NumChannels();
    }
    if (start_channels != channels) return false;
    samples_.assign(size_t(channels), std::vector<float>(size_t(kSamplesPerFrame) * kMaxBufferedFrames));
    return true;
  }

  // xma_decode_packet. Returns the bytes used or a negative error; whole frames of every channel go to `output`.
  int DecodePacket(const uint8_t* data, int size, std::vector<std::vector<float>>& output) {
    bool got_stream_frame = false;
    int offset = INT32_MAX;

    // At the start of a packet, find the stream it belongs to: each stream's next packet follows after its packet
    // skip count of other streams' packets.
    StreamDecoder* current = streams_[current_stream_].get();
    if (current->PacketDone() || current->PacketLoss()) {
      if (current->SkipPackets() != 0) {
        int min_skip = streams_[0]->SkipPackets();
        int min_stream = 0;
        for (int i = 1; i < num_streams_; i++) {
          if (streams_[i]->SkipPackets() < min_skip) {
            min_skip = streams_[i]->SkipPackets();
            min_stream = i;
          }
        }
        current_stream_ = min_stream;
      }
      const bool skip_this = streams_[current_stream_]->SkipPackets() != 0;
      for (int i = 0; i < num_streams_; i++) streams_[i]->SetSkipPackets(std::max(0, streams_[i]->SkipPackets() - 1));
      // A packet of a stream we do not decode.
      if (skip_this) return kPacketBytes;
    }
    current = streams_[current_stream_].get();

    int ret = current->DecodePacket(data, size, frame_, &got_stream_frame);

    if (got_stream_frame && offset_[current_stream_] >= kMaxBufferedFrames) {
      got_stream_frame = false;
      ret = -1;
    }

    // The stream's frame (one or two channels) into the wave's buffer.
    if (got_stream_frame) {
      const int start_ch = start_channel_[current_stream_];
      for (int ch = 0; ch < current->NumChannels(); ++ch) std::memcpy(&samples_[start_ch + ch][size_t(offset_[current_stream_]) * kSamplesPerFrame], frame_[ch], sizeof(float) * kSamplesPerFrame);
      offset_[current_stream_]++;
    } else if (ret < 0) {
      std::memset(offset_, 0, sizeof(offset_));
      current_stream_ = 0;
      return ret;
    }

    if (current->PacketDone() || current->PacketLoss()) {
      // Every frame all streams have decoded goes out.
      for (int i = 0; i < num_streams_; i++) offset = std::min(offset, offset_[i]);
      if (offset > 0) {
        const size_t count = size_t(kSamplesPerFrame) * size_t(offset);
        for (int i = 0; i < num_streams_; i++) {
          const int start_ch = start_channel_[i];
          for (int ch = 0; ch < streams_[i]->NumChannels(); ++ch) {
            std::vector<float>& from = samples_[start_ch + ch];
            output[start_ch + ch].insert(output[start_ch + ch].end(), from.begin(), from.begin() + ptrdiff_t(count));
            const size_t left = size_t(offset_[i] - offset) * kSamplesPerFrame;
            if (left) std::memmove(from.data(), from.data() + count, sizeof(float) * left);
          }
          offset_[i] -= offset;
        }
      }
    }
    return ret;
  }

 private:
  int num_streams_ = 0;
  int current_stream_ = 0;
  std::unique_ptr<StreamDecoder> streams_[kMaxStreams];
  float frame_[kStreamChannels][kSamplesPerFrame] = {};
  std::vector<std::vector<float>> samples_;
  int offset_[kMaxStreams] = {};
  int start_channel_[kMaxStreams] = {};
};

// FFmpeg's decode loop over a whole wave: each packet fed again from where the decoder stopped until it is used up
// (an error drops the rest of the packet), then empty packets until no more frames come.
int DecodeWave(const uint8_t* data, size_t size, int channels, int sample_rate, std::vector<std::vector<float>>& output) {
  auto decoder = std::make_unique<XmaDecoder>();
  if (!decoder->Init(channels, sample_rate)) return DETIP_XMA_ERROR_ARGUMENTS;
  output.assign(size_t(channels), {});

  for (size_t at = 0; at < size; at += kPacketBytes) {
    const uint8_t* packet = data + at;
    int left = int(std::min<size_t>(kPacketBytes, size - at));
    // A packet holds at most 64 frames; the cap only guards against a decoder that stops moving.
    for (int calls = 0; left > 0 && calls < 4 * kMaxBufferedFrames; ++calls) {
      const int used = decoder->DecodePacket(packet, left, output);
      if (used < 0) break;
      packet += std::min(used, left);
      left -= std::min(used, left);
    }
  }
  // Drain: an empty packet makes the current stream give its last IMDCT half.
  for (int i = 0; i < 2 * kMaxStreams; ++i) {
    const size_t before = output[0].size();
    if (decoder->DecodePacket(nullptr, 0, output) < 0 || output[0].size() == before) break;
  }
  return output[0].empty() ? DETIP_XMA_ERROR_NO_AUDIO : 0;
}

}  // namespace

}  // namespace detip::xma

extern "C" int detip_xma_decode(const uint8_t* data, size_t size, int channels, int sample_rate, int16_t** pcm, size_t* frames) {
  if (!data || !size || !pcm || !frames || channels < 1 || channels > 8 || sample_rate <= 0) return DETIP_XMA_ERROR_ARGUMENTS;
  *pcm = nullptr;
  *frames = 0;
  std::vector<std::vector<float>> planes;
  const int result = detip::xma::DecodeWave(data, size, channels, sample_rate, planes);
  if (result < 0) return result;

  // Every channel has the same length; FFmpeg's float to 16 bit conversion (times 32768, rounded, clipped).
  size_t count = planes[0].size();
  for (const auto& plane : planes) count = std::min(count, plane.size());
  auto* out = static_cast<int16_t*>(std::malloc(sizeof(int16_t) * count * size_t(channels)));
  if (!out) return DETIP_XMA_ERROR_OUT_OF_MEMORY;
  for (size_t i = 0; i < count; ++i) {
    for (int ch = 0; ch < channels; ++ch) {
      const long value = std::lrintf(planes[ch][i] * 32768.0f);
      out[i * size_t(channels) + size_t(ch)] = int16_t(std::clamp<long>(value, -32768, 32767));
    }
  }
  *pcm = out;
  *frames = count;
  return 0;
}

extern "C" void detip_xma_free(int16_t* pcm) { std::free(pcm); }
