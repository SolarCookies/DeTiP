#pragma once

// zlib, native: the constant tables of zlib 1.2.3 that the guest keeps in its data (crc32.c's crc_table at 0x820AD8E0,
// trees.c's tables from 0x820AF8E0, inflate's code length order at 0x820AD5B0), made at compile time the way zlib's own
// generators make them (make_crc_table, tr_static_init).

#include <array>
#include <cstdint>

#include "lib/tntlibxe/zlib_types.h"

namespace detip::native::zlib {

// crc_table[8][256]: tables 0 to 3 for little endian words, 4 to 7 (byte reversed) for big endian ones.
inline constexpr std::array<std::array<uint32_t, 256>, 8> crc_table = [] {
  std::array<std::array<uint32_t, 256>, 8> table{};
  constexpr uint32_t poly = 0xEDB88320u;
  const auto rev = [](uint32_t w) {
    return (w >> 24) | ((w >> 8) & 0xFF00u) | ((w & 0xFF00u) << 8) | (w << 24);
  };
  for (uint32_t n = 0; n < 256; ++n) {
    uint32_t c = n;
    for (int k = 0; k < 8; ++k) {
      c = (c & 1) != 0 ? poly ^ (c >> 1) : c >> 1;
    }
    table[0][n] = c;
  }
  for (uint32_t n = 0; n < 256; ++n) {
    uint32_t c = table[0][n];
    table[4][n] = rev(c);
    for (int k = 1; k < 4; ++k) {
      c = table[0][c & 0xFF] ^ (c >> 8);
      table[k][n] = c;
      table[k + 4][n] = rev(c);
    }
  }
  return table;
}();

// The extra bits of each length, distance and bit length code, and the order the bit length codes are sent in.
inline constexpr int32_t extra_lbits[LENGTH_CODES] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
inline constexpr int32_t extra_dbits[D_CODES] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
inline constexpr int32_t extra_blbits[BL_CODES] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 3, 7};
inline constexpr uint8_t bl_order[BL_CODES] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};

// The order inflate reads the code length code lengths in (inflate.c's order[19]).
inline constexpr uint16_t inflate_order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};

// bi_reverse(code, len): the first len bits of code reversed.
constexpr uint32_t bi_reverse(uint32_t code, int32_t len) {
  uint32_t res = 0;
  do {
    res |= code & 1;
    code >>= 1;
    res <<= 1;
  } while (--len > 0);
  return res >> 1;
}

// trees.c's tables as tr_static_init makes them.
struct zlibTrees_s {
  ct_data static_ltree[L_CODES + 2];
  ct_data static_dtree[D_CODES];
  uint8_t dist_code[512];
  uint8_t length_code[MAX_MATCH - MIN_MATCH + 1];
  int32_t base_length[LENGTH_CODES];
  int32_t base_dist[D_CODES];
};

inline constexpr zlibTrees_s zlib_trees = [] {
  zlibTrees_s t{};
  int32_t length = 0;
  int32_t code = 0;
  for (code = 0; code < LENGTH_CODES - 1; ++code) {
    t.base_length[code] = length;
    for (int32_t n = 0; n < (1 << extra_lbits[code]); ++n) {
      t.length_code[length++] = static_cast<uint8_t>(code);
    }
  }
  t.length_code[length - 1] = static_cast<uint8_t>(code);
  int32_t dist = 0;
  for (code = 0; code < 16; ++code) {
    t.base_dist[code] = dist;
    for (int32_t n = 0; n < (1 << extra_dbits[code]); ++n) {
      t.dist_code[dist++] = static_cast<uint8_t>(code);
    }
  }
  dist >>= 7;
  for (; code < D_CODES; ++code) {
    t.base_dist[code] = dist << 7;
    for (int32_t n = 0; n < (1 << (extra_dbits[code] - 7)); ++n) {
      t.dist_code[256 + dist++] = static_cast<uint8_t>(code);
    }
  }
  uint16_t bl_count[MAX_BITS + 1] = {};
  int32_t n = 0;
  while (n <= 143) {
    t.static_ltree[n++].dl = 8;
    ++bl_count[8];
  }
  while (n <= 255) {
    t.static_ltree[n++].dl = 9;
    ++bl_count[9];
  }
  while (n <= 279) {
    t.static_ltree[n++].dl = 7;
    ++bl_count[7];
  }
  while (n <= 287) {
    t.static_ltree[n++].dl = 8;
    ++bl_count[8];
  }
  // gen_codes over the static literal tree.
  uint16_t next_code[MAX_BITS + 1] = {};
  uint16_t next = 0;
  for (int32_t bits = 1; bits <= MAX_BITS; ++bits) {
    next = static_cast<uint16_t>((next + bl_count[bits - 1]) << 1);
    next_code[bits] = next;
  }
  for (n = 0; n <= L_CODES + 1; ++n) {
    const int32_t len = t.static_ltree[n].dl;
    if (len == 0) {
      continue;
    }
    t.static_ltree[n].fc = static_cast<uint16_t>(bi_reverse(next_code[len]++, len));
  }
  for (n = 0; n < D_CODES; ++n) {
    t.static_dtree[n].dl = 5;
    t.static_dtree[n].fc = static_cast<uint16_t>(bi_reverse(static_cast<uint32_t>(n), 5));
  }
  return t;
}();

// d_code(dist): the distance code of a distance less one.
inline uint32_t d_code(uint32_t dist) {
  return dist < 256 ? zlib_trees.dist_code[dist] : zlib_trees.dist_code[256 + (dist >> 7)];
}

// The static tree descriptions, by tree_desc.stat_desc.
inline constexpr static_tree_desc static_descs[3] = {
    {zlib_trees.static_ltree, extra_lbits, LITERALS + 1, L_CODES, MAX_BITS},
    {zlib_trees.static_dtree, extra_dbits, 0, D_CODES, MAX_BITS},
    {nullptr, extra_blbits, 0, BL_CODES, MAX_BL_BITS},
};

}  // namespace detip::native::zlib
