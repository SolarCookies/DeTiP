/*
 * The half inverse MDCT and the sine windows of the XMA decoder.
 * Copyright (c) 2002 Fabrice Bellard (FFmpeg's mdct_template.c and sinewin_tablegen.h, which this follows)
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

#include "xma_imdct.h"

#include <cmath>
#include <numbers>

namespace detip::xma {

namespace {

// FFmpeg's CMUL: (are + i aim) times (bre + i bim).
inline void ComplexMultiply(float& dre, float& dim, float are, float aim, float bre, float bim) {
  dre = are * bre - aim * bim;
  dim = are * bim + aim * bre;
}

}  // namespace

Imdct::Imdct(int bits, double scale) : n_(1 << bits) {
  const int n4 = n_ >> 2;
  // ff_mdct_init: the rotation factors carry the square root of the scale each, so the pair carries the scale.
  const double theta = 1.0 / 8.0 + (scale < 0 ? n4 : 0);
  const double root = std::sqrt(std::fabs(scale));
  tcos_.resize(n4);
  tsin_.resize(n4);
  for (int i = 0; i < n4; ++i) {
    const double alpha = 2.0 * std::numbers::pi * (i + theta) / n_;
    tcos_[i] = float(-std::cos(alpha) * root);
    tsin_[i] = float(-std::sin(alpha) * root);
  }
  int fft_bits = bits - 2;
  bit_reverse_.resize(n4);
  for (int i = 0; i < n4; ++i) {
    int reversed = 0;
    for (int b = 0; b < fft_bits; ++b) reversed |= ((i >> b) & 1) << (fft_bits - 1 - b);
    bit_reverse_[i] = uint16_t(reversed);
  }
  twiddles_.resize(n4 / 2 > 0 ? n4 / 2 : 1);
  for (int k = 0; k < n4 / 2; ++k) {
    const double angle = 2.0 * std::numbers::pi * k / n4;
    twiddles_[k] = {float(std::cos(angle)), float(std::sin(angle))};
  }
}

void Imdct::Fft(std::complex<float>* z) const {
  const int n = n_ >> 2;
  for (int i = 0; i < n; ++i) {
    const int j = bit_reverse_[i];
    if (i < j) std::swap(z[i], z[j]);
  }
  for (int size = 2; size <= n; size <<= 1) {
    const int half = size >> 1;
    const int step = n / size;
    for (int start = 0; start < n; start += size) {
      for (int k = 0; k < half; ++k) {
        const std::complex<float> w = twiddles_[k * step];
        const std::complex<float> a = z[start + k];
        const std::complex<float> b = z[start + k + half];
        const std::complex<float> t(b.real() * w.real() - b.imag() * w.imag(), b.real() * w.imag() + b.imag() * w.real());
        z[start + k] = a + t;
        z[start + k + half] = a - t;
      }
    }
  }
}

void Imdct::Half(float* output, const float* input) const {
  const int n2 = n_ >> 1;
  const int n4 = n_ >> 2;
  const int n8 = n_ >> 3;
  auto* z = reinterpret_cast<std::complex<float>*>(output);

  // Pre rotation, into natural order.
  const float* in1 = input;
  const float* in2 = input + n2 - 1;
  for (int k = 0; k < n4; ++k) {
    float re;
    float im;
    ComplexMultiply(re, im, *in2, *in1, tcos_[k], tsin_[k]);
    z[k] = {re, im};
    in1 += 2;
    in2 -= 2;
  }
  Fft(z);

  // Post rotation and reordering.
  for (int k = 0; k < n8; ++k) {
    float r0;
    float i0;
    float r1;
    float i1;
    ComplexMultiply(r0, i1, z[n8 - k - 1].imag(), z[n8 - k - 1].real(), tsin_[n8 - k - 1], tcos_[n8 - k - 1]);
    ComplexMultiply(r1, i0, z[n8 + k].imag(), z[n8 + k].real(), tsin_[n8 + k], tcos_[n8 + k]);
    z[n8 - k - 1] = {r0, i0};
    z[n8 + k] = {r1, i1};
  }
}

std::vector<float> SineWindow(int n) {
  std::vector<float> window(n);
  for (int i = 0; i < n; ++i) window[i] = std::sin(float((i + 0.5) * (std::numbers::pi / (2.0 * n))));
  return window;
}

}  // namespace detip::xma
