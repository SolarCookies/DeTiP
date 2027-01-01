/*
 * Bit reading, bit writing and VLC tables for the XMA decoder.
 * Copyright (c) 2004 Michael Niedermayer (FFmpeg's get_bits.h, put_bits.h and bitstream.c, whose behaviour this
 * follows: the checked reader that stops counting 8 bits past the end, and multi level VLC tables)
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

#include <algorithm>
#include <cstdint>
#include <vector>

namespace detip::xma {

// Reads a buffer most significant bit first. Bytes past the buffer read as zero, and the position stops 8 bits past
// the end, as FFmpeg's checked reader does, so a reader that ran over can be detected by Left() < 0.
class BitReader {
 public:
  BitReader() = default;
  BitReader(const uint8_t* buffer, int bit_size, int byte_limit) : buffer_(buffer), bytes_(std::max(byte_limit, 0)), size_bits_(std::max(bit_size, 0)), size_plus8_(std::max(bit_size, 0) + 8) {}

  // The next n bits (0 to 32) without moving.
  uint32_t Show(int n) const {
    if (n == 0) return 0;
    const int byte = index_ >> 3;
    uint64_t word = 0;
    if (byte >= 0 && byte + 8 <= bytes_) {
      for (int i = 0; i < 8; ++i) word = (word << 8) | buffer_[byte + i];
    } else {
      for (int i = 0; i < 8; ++i) {
        const int at = byte + i;
        word = (word << 8) | (at >= 0 && at < bytes_ ? buffer_[at] : 0u);
      }
    }
    word <<= index_ & 7;
    return uint32_t(word >> (64 - n));
  }
  uint32_t Get(int n) {
    const uint32_t value = Show(n);
    Skip(n);
    return value;
  }
  uint32_t Get1() { return Get(1); }
  // get_bitsz: 0 bits read as 0.
  uint32_t GetZ(int n) { return n ? Get(n) : 0; }
  // A signed field of n bits.
  int32_t GetSigned(int n) {
    const uint32_t value = Get(n);
    return int32_t(value << (32 - n)) >> (32 - n);
  }
  void Skip(int n) { index_ = std::clamp(index_ + n, 0, size_plus8_); }

  int Count() const { return index_; }
  int Left() const { return size_bits_ - index_; }
  const uint8_t* Buffer() const { return buffer_; }
  int Bytes() const { return bytes_; }
  int SizeBits() const { return size_bits_; }

 private:
  const uint8_t* buffer_ = nullptr;
  int bytes_ = 0;
  int size_bits_ = 0;
  int size_plus8_ = 8;
  int index_ = 0;
};

// Writes bits most significant first into a fixed buffer (the bit reservoir a frame is gathered in).
class BitWriter {
 public:
  void Reset(uint8_t* buffer, int capacity_bytes) {
    buffer_ = buffer;
    capacity_ = capacity_bytes;
    bytes_ = 0;
    accumulator_ = 0;
    pending_ = 0;
  }
  // n is 0 to 32.
  void Put(int n, uint32_t value) {
    if (n == 0) return;
    const uint64_t mask = n == 32 ? 0xFFFFFFFFull : ((1ull << n) - 1);
    accumulator_ = (accumulator_ << n) | (value & mask);
    pending_ += n;
    while (pending_ >= 8) {
      pending_ -= 8;
      if (bytes_ < capacity_) buffer_[bytes_] = uint8_t(accumulator_ >> pending_);
      ++bytes_;
    }
    accumulator_ &= (1ull << pending_) - 1;
  }
  // Copies n bits from where `from` stands, moving it on.
  void Copy(BitReader& from, int n) {
    while (n > 0) {
      const int chunk = std::min(n, 32);
      Put(chunk, from.Get(chunk));
      n -= chunk;
    }
  }
  // Writes the bits still pending into the buffer, padded with zeros, without counting them (flush_put_bits on a
  // copy), so a reader can see every bit written so far.
  void Sync() {
    if (pending_ && bytes_ < capacity_) buffer_[bytes_] = uint8_t(accumulator_ << (8 - pending_));
  }
  int Count() const { return bytes_ * 8 + pending_; }
  int Left() const { return capacity_ * 8 - Count(); }
  // The bytes a reader may read: every whole byte and the partial one.
  int ReadableBytes() const { return std::min(capacity_, bytes_ + (pending_ ? 1 : 0)); }

 private:
  uint8_t* buffer_ = nullptr;
  int capacity_ = 0;
  int bytes_ = 0;
  uint64_t accumulator_ = 0;
  int pending_ = 0;
};

// A Huffman code as a multi level lookup table: the first level is indexed by the next `bits` bits; a code longer
// than that leads to a sub table indexed by the bits after it. Symbols are the codes' indexes in the tables given.
class Vlc {
 public:
  Vlc() = default;
  // codes[i] is right aligned in lengths[i] bits; a length of 0 means no code.
  Vlc(int bits, int count, const uint32_t* codes, const uint8_t* lengths) : bits_(bits) {
    std::vector<Code> list;
    for (int i = 0; i < count; ++i) {
      if (lengths[i]) list.push_back({codes[i], lengths[i], int16_t(i)});
    }
    Build(list, bits);
  }

  // get_vlc2: the next symbol, or -1 (with no bits taken) for a code the table doesn't hold.
  int Read(BitReader& reader) const {
    int nb_bits = bits_;
    int base = 0;
    for (;;) {
      const Entry entry = table_[base + int(reader.Show(nb_bits))];
      if (entry.length >= 0) {
        reader.Skip(entry.length);
        return entry.symbol;
      }
      reader.Skip(nb_bits);
      nb_bits = -entry.length;
      base = entry.symbol;
    }
  }

 private:
  struct Code {
    uint32_t code;
    uint8_t length;
    int16_t symbol;
  };
  // length >= 0: a symbol taking `length` bits (0 with symbol -1 is an invalid code); < 0: a sub table at `symbol`
  // indexed by the next -length bits.
  struct Entry {
    int32_t symbol = -1;
    int8_t length = 0;
  };

  // Builds a table of `bits` index bits for `codes` (each with the bits already used by the levels above removed)
  // and returns where it starts.
  int Build(const std::vector<Code>& codes, int bits) {
    const int start = int(table_.size());
    table_.resize(table_.size() + (size_t(1) << bits));
    for (const Code& code : codes) {
      if (code.length > bits) continue;
      const int shift = bits - code.length;
      const uint32_t first = code.code << shift;
      for (uint32_t i = 0; i < (1u << shift); ++i) table_[start + first + i] = {code.symbol, int8_t(code.length)};
    }
    for (uint32_t prefix = 0; prefix < (1u << bits); ++prefix) {
      std::vector<Code> longer;
      int max_rest = 0;
      for (const Code& code : codes) {
        if (code.length <= bits || (code.code >> (code.length - bits)) != prefix) continue;
        const uint8_t rest = uint8_t(code.length - bits);
        longer.push_back({code.code & ((1u << rest) - 1), rest, code.symbol});
        max_rest = std::max(max_rest, int(rest));
      }
      if (longer.empty()) continue;
      const int sub_bits = std::min(max_rest, bits_);
      const int sub = Build(longer, sub_bits);
      table_[start + prefix] = {sub, int8_t(-sub_bits)};
    }
    return start;
  }

  int bits_ = 0;
  std::vector<Entry> table_;
};

}  // namespace detip::xma
