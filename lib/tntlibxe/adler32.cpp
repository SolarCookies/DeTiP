// adler32, native: the functions the guest's source map puts in zlib's adler32 object. Only the checksum itself is
// adler32.c's; crc32 and crc32_big are crc32.c's, and pqdownheap, scan_tree, gen_bitlen and send_tree are deflate's
// tree code (trees.c). They are kept together as stage 1 has them.

#include <cstddef>
#include <cstdint>

#include "core/native.h"
#include "lib/tntlibxe/zlib.h"
#include "lib/tntlibxe/zlib_bits.h"
#include "lib/tntlibxe/zlib_tables.h"

namespace detip::native::zlib {

namespace {

// adler32's modulus, and the most bytes summed before the sums must be reduced (NMAX).
constexpr uint32_t BASE = 65521;
constexpr uint32_t NMAX = 5552;

// A word of the buffer as the guest loads it: big endian.
uint32_t LoadBig(const uint8_t* p) {
  return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) | (static_cast<uint32_t>(p[2]) << 8) | p[3];
}

uint32_t REV(uint32_t w) {
  return (w >> 24) | ((w >> 8) & 0xFF00u) | ((w & 0xFF00u) << 8) | (w << 24);
}

// DOBIG4: four bytes of the buffer folded into c at once.
uint32_t DoBig4(uint32_t c, uint32_t word) {
  c ^= word;
  return crc_table[4][c & 0xFF] ^ crc_table[5][(c >> 8) & 0xFF] ^ crc_table[6][(c >> 16) & 0xFF] ^ crc_table[7][c >> 24];
}

// smaller(tree, n, m, depth): n's frequency is lower, or equal and its depth no greater.
bool smaller(const ct_data* tree, int32_t n, int32_t m, const uint8_t* depth) {
  return tree[n].fc < tree[m].fc || (tree[n].fc == tree[m].fc && depth[n] <= depth[m]);
}

}  // namespace

// adler32(adler, buf, len): the Adler-32 checksum continued over len bytes of buf; 1 for no buffer.
uint32_t adler32(uint32_t adler, const uint8_t* buf, uint32_t len) {
  uint32_t sum2 = (adler >> 16) & 0xFFFF;
  adler &= 0xFFFF;
  if (len == 1) {
    adler += buf[0];
    if (adler >= BASE) {
      adler -= BASE;
    }
    sum2 += adler;
    if (sum2 >= BASE) {
      sum2 -= BASE;
    }
    return adler | (sum2 << 16);
  }
  if (buf == nullptr) {
    return 1;
  }
  const auto step = [&] {
    adler += *buf++;
    sum2 += adler;
  };
  if (len < 16) {
    while (len-- != 0) {
      step();
    }
    if (adler >= BASE) {
      adler -= BASE;
    }
    sum2 %= BASE;
    return adler | (sum2 << 16);
  }
  while (len >= NMAX) {
    len -= NMAX;
    uint32_t n = NMAX / 16;
    do {
      for (int i = 0; i < 16; ++i) {
        step();
      }
    } while (--n != 0);
    adler %= BASE;
    sum2 %= BASE;
  }
  if (len != 0) {
    while (len >= 16) {
      len -= 16;
      for (int i = 0; i < 16; ++i) {
        step();
      }
    }
    while (len-- != 0) {
      step();
    }
    adler %= BASE;
    sum2 %= BASE;
  }
  return adler | (sum2 << 16);
}
DETIP_NATIVE(sub_82ADBD10, adler32);

// crc32_big(crc, buf, len): the CRC-32 continued over len bytes of buf with the big endian tables, as the guest (a big
// endian machine) runs it: bytes up to a word boundary, then 32 and 4 bytes at a time, then the rest.
uint32_t crc32_big(uint32_t crc, const uint8_t* buf, uint32_t len) {
  uint32_t c = ~REV(crc);
  while (len != 0 && (reinterpret_cast<uintptr_t>(buf) & 3) != 0) {
    c = crc_table[4][(c >> 24) ^ *buf++] ^ (c << 8);
    --len;
  }
  while (len >= 32) {
    for (int i = 0; i < 8; ++i) {
      c = DoBig4(c, LoadBig(buf));
      buf += 4;
    }
    len -= 32;
  }
  while (len >= 4) {
    c = DoBig4(c, LoadBig(buf));
    buf += 4;
    len -= 4;
  }
  while (len != 0) {
    c = crc_table[4][(c >> 24) ^ *buf++] ^ (c << 8);
    --len;
  }
  return REV(~c);
}
DETIP_NATIVE(sub_82ADBFE8, crc32_big);

// crc32(crc, buf, len): 0 for no buffer, else crc32_big (the guest's word order).
uint32_t crc32(uint32_t crc, const uint8_t* buf, uint32_t len) {
  if (buf == nullptr) {
    return 0;
  }
  return crc32_big(crc, buf, len);
}
DETIP_NATIVE(sub_82ADC378, crc32);

// pqdownheap(s, tree, k): the heap's element k sifted down to its place, comparing frequencies and then depths.
void pqdownheap(deflate_state* s, ct_data* tree, int32_t k) {
  const int32_t v = s->heap[k];
  int32_t j = k << 1;
  while (j <= s->heap_len) {
    if (j < s->heap_len && smaller(tree, s->heap[j + 1], s->heap[j], s->depth)) {
      ++j;
    }
    if (smaller(tree, v, s->heap[j], s->depth)) {
      break;
    }
    s->heap[k] = s->heap[j];
    k = j;
    j <<= 1;
  }
  s->heap[k] = v;
}
DETIP_NATIVE(sub_82ADC390, pqdownheap);

// scan_tree(s, tree, max_code): the code lengths of a literal or distance tree counted into bl_tree, runs of a length
// as repeat codes. The entry past max_code is set to 0xFFFF as a guard.
void scan_tree(deflate_state* s, ct_data* tree, int32_t max_code) {
  int32_t prevlen = -1;
  int32_t nextlen = tree[0].dl;
  int32_t count = 0;
  int32_t max_count = 7;
  int32_t min_count = 4;
  if (nextlen == 0) {
    max_count = 138;
    min_count = 3;
  }
  tree[max_code + 1].dl = 0xFFFF;
  for (int32_t n = 0; n <= max_code; ++n) {
    const int32_t curlen = nextlen;
    nextlen = tree[n + 1].dl;
    if (++count < max_count && curlen == nextlen) {
      continue;
    }
    if (count < min_count) {
      s->bl_tree[curlen].fc = static_cast<uint16_t>(s->bl_tree[curlen].fc + count);
    } else if (curlen != 0) {
      if (curlen != prevlen) {
        ++s->bl_tree[curlen].fc;
      }
      ++s->bl_tree[REP_3_6].fc;
    } else if (count <= 10) {
      ++s->bl_tree[REPZ_3_10].fc;
    } else {
      ++s->bl_tree[REPZ_11_138].fc;
    }
    count = 0;
    prevlen = curlen;
    if (nextlen == 0) {
      max_count = 138;
      min_count = 3;
    } else if (curlen == nextlen) {
      max_count = 6;
      min_count = 3;
    } else {
      max_count = 7;
      min_count = 4;
    }
  }
}
DETIP_NATIVE(sub_82ADC6C8, scan_tree);

// gen_bitlen(s, desc): the optimal bit lengths of desc's tree from the heap, limited to the tree's max_length (the
// overflow pushed down into shorter codes), and the block's optimal and static lengths summed.
void gen_bitlen(deflate_state* s, tree_desc* desc) {
  ct_data* const tree = desc->dyn_tree;
  const int32_t max_code = desc->max_code;
  const static_tree_desc& stat = static_descs[desc->stat_desc];
  const ct_data* const stree = stat.static_tree;
  const int32_t* const extra = stat.extra_bits;
  const int32_t base = stat.extra_base;
  const int32_t max_length = stat.max_length;
  int32_t overflow = 0;
  for (int32_t bits = 0; bits <= MAX_BITS; ++bits) {
    s->bl_count[bits] = 0;
  }
  tree[s->heap[s->heap_max]].dl = 0;
  int32_t h;
  for (h = s->heap_max + 1; h < HEAP_SIZE; ++h) {
    const int32_t n = s->heap[h];
    int32_t bits = tree[tree[n].dl].dl + 1;
    if (bits > max_length) {
      bits = max_length;
      ++overflow;
    }
    tree[n].dl = static_cast<uint16_t>(bits);
    if (n > max_code) {
      continue;
    }
    ++s->bl_count[bits];
    int32_t xbits = 0;
    if (n >= base) {
      xbits = extra[n - base];
    }
    const uint32_t f = tree[n].fc;
    s->opt_len += f * static_cast<uint32_t>(bits + xbits);
    if (stree != nullptr) {
      s->static_len += f * static_cast<uint32_t>(stree[n].dl + xbits);
    }
  }
  if (overflow == 0) {
    return;
  }
  do {
    int32_t bits = max_length - 1;
    while (s->bl_count[bits] == 0) {
      --bits;
    }
    --s->bl_count[bits];
    s->bl_count[bits + 1] = static_cast<uint16_t>(s->bl_count[bits + 1] + 2);
    --s->bl_count[max_length];
    overflow -= 2;
  } while (overflow > 0);
  for (int32_t bits = max_length; bits != 0; --bits) {
    int32_t n = s->bl_count[bits];
    while (n != 0) {
      const int32_t m = s->heap[--h];
      if (m > max_code) {
        continue;
      }
      if (static_cast<uint32_t>(tree[m].dl) != static_cast<uint32_t>(bits)) {
        s->opt_len += static_cast<uint32_t>((bits - static_cast<int32_t>(tree[m].dl)) * static_cast<int32_t>(tree[m].fc));
        tree[m].dl = static_cast<uint16_t>(bits);
      }
      --n;
    }
  }
}
DETIP_NATIVE(sub_82ADC480, gen_bitlen);

// send_tree(s, tree, max_code): a literal or distance tree's code lengths sent with the bit length codes, runs of a
// length as repeat codes (scan_tree set the guard).
void send_tree(deflate_state* s, ct_data* tree, int32_t max_code) {
  int32_t prevlen = -1;
  int32_t nextlen = tree[0].dl;
  int32_t count = 0;
  int32_t max_count = 7;
  int32_t min_count = 4;
  if (nextlen == 0) {
    max_count = 138;
    min_count = 3;
  }
  for (int32_t n = 0; n <= max_code; ++n) {
    const int32_t curlen = nextlen;
    nextlen = tree[n + 1].dl;
    if (++count < max_count && curlen == nextlen) {
      continue;
    }
    if (count < min_count) {
      do {
        send_code(s, static_cast<uint32_t>(curlen), s->bl_tree);
      } while (--count != 0);
    } else if (curlen != 0) {
      if (curlen != prevlen) {
        send_code(s, static_cast<uint32_t>(curlen), s->bl_tree);
        --count;
      }
      send_code(s, REP_3_6, s->bl_tree);
      send_bits(s, static_cast<uint32_t>(count - 3), 2);
    } else if (count <= 10) {
      send_code(s, REPZ_3_10, s->bl_tree);
      send_bits(s, static_cast<uint32_t>(count - 3), 3);
    } else {
      send_code(s, REPZ_11_138, s->bl_tree);
      send_bits(s, static_cast<uint32_t>(count - 11), 7);
    }
    count = 0;
    prevlen = curlen;
    if (nextlen == 0) {
      max_count = 138;
      min_count = 3;
    } else if (curlen == nextlen) {
      max_count = 6;
      min_count = 3;
    } else {
      max_count = 7;
      min_count = 4;
    }
  }
}
DETIP_NATIVE(sub_82ADC7F0, send_tree);

}  // namespace detip::native::zlib
