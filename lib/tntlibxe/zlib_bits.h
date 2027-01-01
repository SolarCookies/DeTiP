#pragma once

// zlib, native: deflate's bit output (trees.c's macros, zlib 1.2.3) as the guest's build inlines it everywhere: bytes
// onto the pending buffer, and codes of up to 16 bits packed into bi_buf.

#include <cstdint>

#include "lib/tntlibxe/zlib_types.h"

namespace detip::native::zlib {

// put_byte: one byte onto the pending output.
inline void put_byte(deflate_state* s, uint32_t c) {
  s->pending_buf[s->pending++] = static_cast<uint8_t>(c);
}

// put_short: the low byte of w, then its high byte.
inline void put_short(deflate_state* s, uint32_t w) {
  put_byte(s, w & 0xFF);
  put_byte(s, (w & 0xFFFF) >> 8);
}

// send_bits(s, value, length): value's low length bits into the bit buffer, a short flushed when it fills.
inline void send_bits(deflate_state* s, uint32_t value, int32_t length) {
  if (s->bi_valid > Buf_size - length) {
    s->bi_buf = static_cast<uint16_t>(s->bi_buf | (value << s->bi_valid));
    put_short(s, s->bi_buf);
    s->bi_buf = static_cast<uint16_t>(static_cast<uint16_t>(value) >> (Buf_size - s->bi_valid));
    s->bi_valid += length - Buf_size;
  } else {
    s->bi_buf = static_cast<uint16_t>(s->bi_buf | (value << s->bi_valid));
    s->bi_valid += length;
  }
}

// send_code(s, c, tree): the code of c in tree.
inline void send_code(deflate_state* s, uint32_t c, const ct_data* tree) {
  send_bits(s, tree[c].fc, tree[c].dl);
}

// bi_flush: whole bytes of the bit buffer onto the pending output.
inline void bi_flush(deflate_state* s) {
  if (s->bi_valid == 16) {
    put_short(s, s->bi_buf);
    s->bi_buf = 0;
    s->bi_valid = 0;
  } else if (s->bi_valid >= 8) {
    put_byte(s, s->bi_buf & 0xFF);
    s->bi_buf = static_cast<uint16_t>(s->bi_buf >> 8);
    s->bi_valid -= 8;
  }
}

// bi_windup: the bit buffer flushed to a byte boundary and emptied.
inline void bi_windup(deflate_state* s) {
  if (s->bi_valid > 8) {
    put_short(s, s->bi_buf);
  } else if (s->bi_valid > 0) {
    put_byte(s, s->bi_buf & 0xFF);
  }
  s->bi_buf = 0;
  s->bi_valid = 0;
}

}  // namespace detip::native::zlib
