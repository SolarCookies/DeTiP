/*
 * The half inverse MDCT and the sine windows of the XMA decoder.
 * Copyright (c) 2002 Fabrice Bellard (FFmpeg's mdct_template.c, whose imdct_half this computes: the same pre
 * rotation, a complex FFT of a quarter of the size, the same post rotation)
 *
 * This file is part of DeTiP's XMA decoder, a port of FFmpeg's XMA decoding.
 *
 * It is free software; you can redistribute it and/or modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either version 2.1 of the License, or (at your option) any
 * later version (COPYING.LGPLv2.1 here).
 *
 * It is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty
 * of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Lesser General Public License for more details.
 */

#pragma once

#include <complex>
#include <cstdint>
#include <vector>

namespace detip::xma {

// FFmpeg's imdct_half for an MDCT of 2^bits points: n/2 coefficients in, the middle n/2 samples of the inverse
// transform out, everything times `scale`. The FFT is our own iterative radix 2 transform with the positive exponent
// (FFmpeg's inverse FFT), its input in natural order instead of FFmpeg's bit reversed one.
class Imdct {
 public:
  Imdct(int bits, double scale);

  // output and input must not overlap; output gets n/2 floats.
  void Half(float* output, const float* input) const;

 private:
  void Fft(std::complex<float>* z) const;

  int n_ = 0;
  std::vector<float> tcos_;
  std::vector<float> tsin_;
  std::vector<uint16_t> bit_reverse_;
  std::vector<std::complex<float>> twiddles_;
};

// The sine window of n points: sin((i + 0.5) * pi / (2n)).
std::vector<float> SineWindow(int n);

}  // namespace detip::xma
