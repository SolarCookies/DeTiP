// zutil, native: zlib 1.2.3's default allocators and, as the guest's source map has them here, deflate's window filling
// and block compressors (deflate.c's fill_window, deflate_stored, deflate_fast, deflate_slow), inflate's fast decoder
// (inffast.c) and table builder (inftrees.c). Also the library's message texts and fixed decoding tables.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "lib/tntlibxe/zlib.h"
#include "lib/tntlibxe/zlib_tables.h"

namespace detip::native::zlib {

namespace {

constexpr uint32_t MAXBITS = 15;

// inftrees.c's base and extra bit tables of the length and distance codes.
constexpr uint16_t lbase[31] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258, 0, 0};
constexpr uint16_t lext[31] = {16, 16, 16, 16, 16, 16, 16, 16, 17, 17, 17, 17, 18, 18, 18, 18, 19, 19, 19, 19, 20, 20, 20, 20, 21, 21, 21, 21, 16, 201, 196};
constexpr uint16_t dbase[32] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577, 0, 0};
constexpr uint16_t dext[32] = {16, 16, 16, 16, 17, 17, 18, 18, 19, 19, 20, 20, 21, 21, 22, 22, 23, 23, 24, 24, 25, 25, 26, 26, 27, 27, 28, 28, 29, 29, 64, 64};

// The library's texts, in zlibMessage_e's order (z_errmsg first, ERR_MSG(err) being entry 2 - err).
constexpr const char* kMessages[kMsgCount] = {
    "need dictionary",
    "stream end",
    "",
    "file error",
    "stream error",
    "data error",
    "insufficient memory",
    "buffer error",
    "incompatible version",
    "unknown compression method",
    "invalid window size",
    "incorrect header check",
    "incorrect data check",
    "invalid bit length repeat",
    "too many length or distance symbols",
    "invalid stored block lengths",
    "invalid block type",
    "invalid literal/length code",
    "invalid distance code",
    "unknown header flags set",
    "header crc mismatch",
    "invalid code lengths set",
    "invalid literal/lengths set",
    "invalid distances set",
    "invalid distance too far back",
    "incorrect length check",
};

// UPDATE_HASH and INSERT_STRING: the hash of the string at str updated with its third byte, str put at the head of its
// chain, and the chain's previous head returned.
void UpdateHash(const deflate_state* s, uint32_t& h, uint32_t c) {
  h = ((h << s->hash_shift) ^ c) & s->hash_mask;
}

uint32_t InsertString(deflate_state* s, uint32_t str) {
  UpdateHash(s, s->ins_h, s->window[str + (MIN_MATCH - 1)]);
  const uint32_t match_head = s->prev[str & s->w_mask] = s->head[s->ins_h];
  s->head[s->ins_h] = static_cast<uint16_t>(str);
  return match_head;
}

// _tr_tally_lit and _tr_tally_dist as the guest inlines them: the literal or match recorded and counted. Whether the
// literal buffer is full and the block must be flushed.
bool TallyLit(deflate_state* s, uint8_t c) {
  s->d_buf[s->last_lit] = 0;
  s->l_buf[s->last_lit++] = c;
  ++s->dyn_ltree[c].fc;
  return s->last_lit == s->lit_bufsize - 1;
}

bool TallyDist(deflate_state* s, uint32_t distance, uint32_t length) {
  const uint8_t len = static_cast<uint8_t>(length);
  uint16_t dist = static_cast<uint16_t>(distance);
  s->d_buf[s->last_lit] = dist;
  s->l_buf[s->last_lit++] = len;
  --dist;
  ++s->dyn_ltree[zlib_trees.length_code[len] + LITERALS + 1].fc;
  ++s->dyn_dtree[d_code(dist)].fc;
  return s->last_lit == s->lit_bufsize - 1;
}

// FLUSH_BLOCK_ONLY: the block from block_start to strstart handed to _tr_flush_block (no buffer when block_start is
// negative), block_start moved on, and the pending output flushed.
void FlushBlockOnly(deflate_state* s, int32_t eof) {
  _tr_flush_block(s, s->block_start >= 0 ? &s->window[static_cast<uint32_t>(s->block_start)] : nullptr, static_cast<uint32_t>(static_cast<int32_t>(s->strstart) - s->block_start), eof);
  s->block_start = static_cast<int32_t>(s->strstart);
  flush_pending(s->strm);
}

// read_buf: up to size bytes of input copied to buf, the checksum of the wrap kept up.
uint32_t read_buf(z_stream* strm, uint8_t* buf, uint32_t size) {
  uint32_t len = strm->avail_in;
  if (len > size) {
    len = size;
  }
  if (len == 0) {
    return 0;
  }
  strm->avail_in -= len;
  const deflate_state* const s = static_cast<const deflate_state*>(strm->state.get());
  if (s->wrap == 1) {
    strm->adler = adler32(strm->adler, strm->next_in, len);
  } else if (s->wrap == 2) {
    strm->adler = crc32(strm->adler, strm->next_in, len);
  }
  std::memcpy(buf, strm->next_in, len);
  strm->next_in += len;
  strm->total_in += len;
  return len;
}

}  // namespace

// FLUSH_BLOCK: FLUSH_BLOCK_ONLY, then out of the compressor when the output is full (finish_started at the end of the
// stream, else need_more).
#define DETIP_ZLIB_FLUSH_BLOCK(s, eof)                    \
  do {                                                    \
    FlushBlockOnly(s, eof);                               \
    if ((s)->strm->avail_out == 0) {                      \
      return (eof) != 0 ? finish_started : need_more;     \
    }                                                     \
  } while (false)

const char* zlibMessage(zlibMessage_e message) {
  static const char* const* const texts = [] {
    size_t bytes = 0;
    for (const char* text : kMessages) {
      bytes += std::strlen(text) + 1;
    }
    const char** table = static_cast<const char**>(Allocate(sizeof(const char*) * kMsgCount));
    char* block = static_cast<char*>(Allocate(bytes));
    for (uint32_t i = 0; i < kMsgCount; ++i) {
      const size_t size = std::strlen(kMessages[i]) + 1;
      std::memcpy(block, kMessages[i], size);
      table[i] = block;
      block += size;
    }
    return table;
  }();
  return texts[message];
}

namespace {

// fixedtables: the fixed literal and distance tables built into one arena block, as zlib builds them with BUILDFIXED.
const code* FixedTables() {
  static const code* const fixed = [] {
    code* const table = static_cast<code*>(Allocate(sizeof(code) * 544));
    uint16_t lens[320];
    uint16_t work[288];
    uint32_t sym = 0;
    while (sym < 144) {
      lens[sym++] = 8;
    }
    while (sym < 256) {
      lens[sym++] = 9;
    }
    while (sym < 280) {
      lens[sym++] = 7;
    }
    while (sym < 288) {
      lens[sym++] = 8;
    }
    Ptr<code> next = table;
    uint32_t bits = 9;
    inflate_table(LENS, lens, 288, &next, &bits, work);
    sym = 0;
    while (sym < 32) {
      lens[sym++] = 5;
    }
    bits = 5;
    inflate_table(DISTS, lens, 32, &next, &bits, work);
    return table;
  }();
  return fixed;
}

}  // namespace

const code* zlibFixedLengthCodes() {
  return FixedTables();
}

const code* zlibFixedDistanceCodes() {
  return FixedTables() + 512;
}

// zcalloc(opaque, items, size): malloc of items * size bytes (the native allocator's, not cleared).
void* zcalloc([[maybe_unused]] void* opaque, uint32_t items, uint32_t size) {
  return Allocate(static_cast<size_t>(items) * static_cast<size_t>(size));
}
DETIP_NATIVE(sub_82ADB3E0, zcalloc);

// zcfree(opaque, address): free.
void zcfree([[maybe_unused]] void* opaque, void* address) {
  Free(address);
}
DETIP_NATIVE(sub_82ADB3E8, zcfree);

// fill_window(s): the window refilled from the input while the lookahead is short: when strstart is far enough in,
// the upper half of the window is moved down and the hash chains moved with it.
void fill_window(deflate_state* s) {
  const uint32_t wsize = s->w_size;
  do {
    uint32_t more = s->window_size - s->lookahead - s->strstart;
    if (s->strstart >= wsize + MAX_DIST(s)) {
      std::memcpy(s->window, s->window + wsize, wsize);
      s->match_start -= wsize;
      s->strstart -= wsize;
      s->block_start -= static_cast<int32_t>(wsize);
      uint32_t n = s->hash_size;
      uint16_t* p = &s->head[n];
      do {
        const uint32_t m = *--p;
        *p = static_cast<uint16_t>(m >= wsize ? m - wsize : 0);
      } while (--n != 0);
      n = wsize;
      p = &s->prev[n];
      do {
        const uint32_t m = *--p;
        *p = static_cast<uint16_t>(m >= wsize ? m - wsize : 0);
      } while (--n != 0);
      more += wsize;
    }
    if (s->strm->avail_in == 0) {
      return;
    }
    const uint32_t n = read_buf(s->strm, s->window + s->strstart + s->lookahead, more);
    s->lookahead += n;
    if (s->lookahead >= MIN_MATCH) {
      s->ins_h = s->window[s->strstart];
      UpdateHash(s, s->ins_h, s->window[s->strstart + 1]);
    }
  } while (s->lookahead < MIN_LOOKAHEAD && s->strm->avail_in != 0);
}
DETIP_NATIVE(sub_82ADA640, fill_window);

// deflate_stored(s, flush): the input copied out as stored blocks of at most 0xFFFF bytes (less when the pending
// buffer is smaller), a block also flushed when it would reach past the window.
block_state deflate_stored(deflate_state* s, int32_t flush) {
  uint32_t max_block_size = 0xFFFF;
  if (max_block_size > s->pending_buf_size - 5) {
    max_block_size = s->pending_buf_size - 5;
  }
  for (;;) {
    if (s->lookahead <= 1) {
      fill_window(s);
      if (s->lookahead == 0 && flush == Z_NO_FLUSH) {
        return need_more;
      }
      if (s->lookahead == 0) {
        break;
      }
    }
    s->strstart += s->lookahead;
    s->lookahead = 0;
    const uint32_t max_start = static_cast<uint32_t>(s->block_start) + max_block_size;
    if (s->strstart == 0 || s->strstart >= max_start) {
      s->lookahead = s->strstart - max_start;
      s->strstart = max_start;
      DETIP_ZLIB_FLUSH_BLOCK(s, 0);
    }
    if (s->strstart - static_cast<uint32_t>(s->block_start) >= MAX_DIST(s)) {
      DETIP_ZLIB_FLUSH_BLOCK(s, 0);
    }
  }
  DETIP_ZLIB_FLUSH_BLOCK(s, flush == Z_FINISH ? 1 : 0);
  return flush == Z_FINISH ? finish_done : block_done;
}
DETIP_NATIVE(sub_82ADA840, deflate_stored);

// deflate_fast(s, flush): the input compressed without lazy matching: each match found is taken at once and its
// strings inserted into the hash when it is short enough.
block_state deflate_fast(deflate_state* s, int32_t flush) {
  uint32_t hash_head = 0;
  for (;;) {
    if (s->lookahead < MIN_LOOKAHEAD) {
      fill_window(s);
      if (s->lookahead < MIN_LOOKAHEAD && flush == Z_NO_FLUSH) {
        return need_more;
      }
      if (s->lookahead == 0) {
        break;
      }
    }
    if (s->lookahead >= MIN_MATCH) {
      hash_head = InsertString(s, s->strstart);
    }
    if (hash_head != 0 && s->strstart - hash_head <= MAX_DIST(s)) {
      if (s->strategy != Z_HUFFMAN_ONLY && s->strategy != Z_RLE) {
        s->match_length = longest_match(s, hash_head);
      } else if (s->strategy == Z_RLE && s->strstart - hash_head == 1) {
        s->match_length = longest_match_fast(s, hash_head);
      }
    }
    bool bflush;
    if (s->match_length >= MIN_MATCH) {
      bflush = TallyDist(s, s->strstart - s->match_start, s->match_length - MIN_MATCH);
      s->lookahead -= s->match_length;
      if (s->match_length <= s->max_lazy_match && s->lookahead >= MIN_MATCH) {
        --s->match_length;
        do {
          ++s->strstart;
          hash_head = InsertString(s, s->strstart);
        } while (--s->match_length != 0);
        ++s->strstart;
      } else {
        s->strstart += s->match_length;
        s->match_length = 0;
        s->ins_h = s->window[s->strstart];
        UpdateHash(s, s->ins_h, s->window[s->strstart + 1]);
      }
    } else {
      bflush = TallyLit(s, s->window[s->strstart]);
      --s->lookahead;
      ++s->strstart;
    }
    if (bflush) {
      DETIP_ZLIB_FLUSH_BLOCK(s, 0);
    }
  }
  DETIP_ZLIB_FLUSH_BLOCK(s, flush == Z_FINISH ? 1 : 0);
  return flush == Z_FINISH ? finish_done : block_done;
}
DETIP_NATIVE(sub_82ADAA08, deflate_fast);

// deflate_slow(s, flush): the input compressed with lazy matching: a match is only taken when the match found at the
// next position is no longer; a short match far back (or any short one with the filtered strategy) is dropped.
block_state deflate_slow(deflate_state* s, int32_t flush) {
  uint32_t hash_head = 0;
  for (;;) {
    if (s->lookahead < MIN_LOOKAHEAD) {
      fill_window(s);
      if (s->lookahead < MIN_LOOKAHEAD && flush == Z_NO_FLUSH) {
        return need_more;
      }
      if (s->lookahead == 0) {
        break;
      }
    }
    if (s->lookahead >= MIN_MATCH) {
      hash_head = InsertString(s, s->strstart);
    }
    s->prev_length = s->match_length;
    s->prev_match = s->match_start;
    s->match_length = MIN_MATCH - 1;
    if (hash_head != 0 && s->prev_length < s->max_lazy_match && s->strstart - hash_head <= MAX_DIST(s)) {
      if (s->strategy != Z_HUFFMAN_ONLY && s->strategy != Z_RLE) {
        s->match_length = longest_match(s, hash_head);
      } else if (s->strategy == Z_RLE && s->strstart - hash_head == 1) {
        s->match_length = longest_match_fast(s, hash_head);
      }
      if (s->match_length <= 5 && (s->strategy == Z_FILTERED || (s->match_length == MIN_MATCH && s->strstart - s->match_start > TOO_FAR))) {
        s->match_length = MIN_MATCH - 1;
      }
    }
    if (s->prev_length >= MIN_MATCH && s->match_length <= s->prev_length) {
      const uint32_t max_insert = s->strstart + s->lookahead - MIN_MATCH;
      const bool bflush = TallyDist(s, s->strstart - 1 - s->prev_match, s->prev_length - MIN_MATCH);
      s->lookahead -= s->prev_length - 1;
      s->prev_length -= 2;
      do {
        if (++s->strstart <= max_insert) {
          hash_head = InsertString(s, s->strstart);
        }
      } while (--s->prev_length != 0);
      s->match_available = 0;
      s->match_length = MIN_MATCH - 1;
      ++s->strstart;
      if (bflush) {
        DETIP_ZLIB_FLUSH_BLOCK(s, 0);
      }
    } else if (s->match_available != 0) {
      if (TallyLit(s, s->window[s->strstart - 1])) {
        FlushBlockOnly(s, 0);
      }
      ++s->strstart;
      --s->lookahead;
      if (s->strm->avail_out == 0) {
        return need_more;
      }
    } else {
      s->match_available = 1;
      ++s->strstart;
      --s->lookahead;
    }
  }
  if (s->match_available != 0) {
    TallyLit(s, s->window[s->strstart - 1]);
    s->match_available = 0;
  }
  DETIP_ZLIB_FLUSH_BLOCK(s, flush == Z_FINISH ? 1 : 0);
  return flush == Z_FINISH ? finish_done : block_done;
}
DETIP_NATIVE(sub_82ADAE68, deflate_slow);

#undef DETIP_ZLIB_FLUSH_BLOCK

// inflate_fast(strm, start): literals and matches decoded straight from the input to the output while at least 6
// input bytes and 258 output bytes are left (inffast.c); stops at the end of a block or on bad data (mode BAD with a
// message). start is avail_out when inflate was entered.
void inflate_fast(z_stream* strm, uint32_t start) {
  inflate_state* const state = static_cast<inflate_state*>(strm->state.get());
  const uint8_t* in = strm->next_in;
  const uint8_t* const last = in + (strm->avail_in - 5);
  uint8_t* out = strm->next_out;
  const uint8_t* const beg = out - (start - strm->avail_out);
  const uint8_t* const end = out + (strm->avail_out - 257);
  const uint32_t wsize = state->wsize;
  const uint32_t whave = state->whave;
  const uint32_t write = state->write;
  const uint8_t* const window = state->window;
  uint32_t hold = state->hold;
  uint32_t bits = state->bits;
  const code* const lcode = state->lencode;
  const code* const dcode = state->distcode;
  const uint32_t lmask = (1u << state->lenbits) - 1;
  const uint32_t dmask = (1u << state->distbits) - 1;

  const auto pull_byte = [&] {
    hold += static_cast<uint32_t>(*in++) << bits;
    bits += 8;
  };
  do {
    if (bits < 15) {
      pull_byte();
      pull_byte();
    }
    code here = lcode[hold & lmask];
    bool stop = false;
    for (;;) {  // dolen
      uint32_t op = here.bits;
      hold >>= op;
      bits -= op;
      op = here.op;
      if (op == 0) {
        *out++ = static_cast<uint8_t>(here.val);
        break;
      }
      if ((op & 16) != 0) {
        uint32_t len = here.val;
        op &= 15;
        if (op != 0) {
          if (bits < op) {
            pull_byte();
          }
          len += hold & ((1u << op) - 1);
          hold >>= op;
          bits -= op;
        }
        if (bits < 15) {
          pull_byte();
          pull_byte();
        }
        here = dcode[hold & dmask];
        for (;;) {  // dodist
          op = here.bits;
          hold >>= op;
          bits -= op;
          op = here.op;
          if ((op & 16) != 0) {
            uint32_t dist = here.val;
            op &= 15;
            if (bits < op) {
              pull_byte();
              if (bits < op) {
                pull_byte();
              }
            }
            dist += hold & ((1u << op) - 1);
            hold >>= op;
            bits -= op;
            op = static_cast<uint32_t>(out - beg);
            const uint8_t* from;
            if (dist > op) {
              // A copy reaching back into the window.
              op = dist - op;
              if (op > whave) {
                strm->msg = zlibMessage(kMsgTooFarBack);
                state->mode = BAD;
                stop = true;
                break;
              }
              from = window;
              if (write == 0) {
                from += wsize - op;
                if (op < len) {
                  len -= op;
                  do {
                    *out++ = *from++;
                  } while (--op != 0);
                  from = out - dist;
                }
              } else if (write < op) {
                from += wsize + write - op;
                op -= write;
                if (op < len) {
                  len -= op;
                  do {
                    *out++ = *from++;
                  } while (--op != 0);
                  from = window;
                  if (write < len) {
                    op = write;
                    len -= op;
                    do {
                      *out++ = *from++;
                    } while (--op != 0);
                    from = out - dist;
                  }
                }
              } else {
                from += write - op;
                if (op < len) {
                  len -= op;
                  do {
                    *out++ = *from++;
                  } while (--op != 0);
                  from = out - dist;
                }
              }
              while (len > 2) {
                *out++ = *from++;
                *out++ = *from++;
                *out++ = *from++;
                len -= 3;
              }
              if (len != 0) {
                *out++ = *from++;
                if (len > 1) {
                  *out++ = *from++;
                }
              }
            } else {
              // A copy from the output itself.
              from = out - dist;
              do {
                *out++ = *from++;
                *out++ = *from++;
                *out++ = *from++;
                len -= 3;
              } while (len > 2);
              if (len != 0) {
                *out++ = *from++;
                if (len > 1) {
                  *out++ = *from++;
                }
              }
            }
            break;
          }
          if ((op & 64) == 0) {
            here = dcode[here.val + (hold & ((1u << op) - 1))];
            continue;
          }
          strm->msg = zlibMessage(kMsgBadDistance);
          state->mode = BAD;
          stop = true;
          break;
        }
        break;
      }
      if ((op & 64) == 0) {
        here = lcode[here.val + (hold & ((1u << op) - 1))];
        continue;
      }
      if ((op & 32) != 0) {
        state->mode = TYPE;
      } else {
        strm->msg = zlibMessage(kMsgBadLiteral);
        state->mode = BAD;
      }
      stop = true;
      break;
    }
    if (stop) {
      break;
    }
  } while (in < last && out < end);

  // The unused bytes handed back (on entry bits < 8, so in won't go too far back).
  const uint32_t len = bits >> 3;
  in -= len;
  bits -= len << 3;
  hold &= (1u << bits) - 1;
  strm->next_in = const_cast<uint8_t*>(in);
  strm->next_out = out;
  strm->avail_in = static_cast<uint32_t>(in < last ? 5 + (last - in) : 5 - (in - last));
  strm->avail_out = static_cast<uint32_t>(out < end ? 257 + (end - out) : 257 - (out - end));
  state->hold = hold;
  state->bits = bits;
}
DETIP_NATIVE(sub_82ADB3F0, inflate_fast);

// inflate_table(type, lens, codes, table, bits, work): the decoding table for codes code lengths (CODES the code length
// codes, LENS the literal and length codes, DISTS the distance codes) built at *table, which moves past it, with the
// root table's bits in *bits (inftrees.c). 0, or -1 for an over subscribed or incomplete set, 1 when the length table
// would not fit.
int32_t inflate_table(codetype type, const uint16_t* lens, uint32_t codes, Ptr<code>* table, uint32_t* bits, uint16_t* work) {
  uint16_t count[MAXBITS + 1];
  uint16_t offs[MAXBITS + 1];
  for (uint32_t len = 0; len <= MAXBITS; ++len) {
    count[len] = 0;
  }
  for (uint32_t sym = 0; sym < codes; ++sym) {
    ++count[lens[sym]];
  }
  uint32_t root = *bits;
  uint32_t max;
  for (max = MAXBITS; max >= 1; --max) {
    if (count[max] != 0) {
      break;
    }
  }
  if (root > max) {
    root = max;
  }
  code here;
  if (max == 0) {
    // No symbols at all: a table that makes decoding report an error.
    here.op = 64;
    here.bits = 1;
    here.val = 0;
    *(*table)++ = here;
    *(*table)++ = here;
    *bits = 1;
    return 0;
  }
  uint32_t min;
  for (min = 1; min <= MAXBITS; ++min) {
    if (count[min] != 0) {
      break;
    }
  }
  if (root < min) {
    root = min;
  }
  int32_t left = 1;
  for (uint32_t len = 1; len <= MAXBITS; ++len) {
    left <<= 1;
    left -= count[len];
    if (left < 0) {
      return -1;  // over subscribed
    }
  }
  if (left > 0 && (type == CODES || max != 1)) {
    return -1;  // incomplete
  }
  offs[1] = 0;
  for (uint32_t len = 1; len < MAXBITS; ++len) {
    offs[len + 1] = static_cast<uint16_t>(offs[len] + count[len]);
  }
  for (uint32_t sym = 0; sym < codes; ++sym) {
    if (lens[sym] != 0) {
      work[offs[lens[sym]]++] = static_cast<uint16_t>(sym);
    }
  }

  // The symbol's base and extra bits: a work entry below end is a literal, above it an index into base and extra from
  // their first entry at baseIndex.
  const uint16_t* base;
  const uint16_t* extra;
  int32_t end;
  int32_t baseIndex = 0;
  switch (type) {
    case CODES:
      base = extra = work;
      end = 19;
      break;
    case LENS:
      base = lbase;
      extra = lext;
      baseIndex = 257;
      end = 256;
      break;
    default:
      base = dbase;
      extra = dext;
      end = -1;
      break;
  }

  uint32_t huff = 0;
  uint32_t sym = 0;
  uint32_t len = min;
  code* next = *table;
  uint32_t curr = root;
  uint32_t drop = 0;
  uint32_t low = 0xFFFFFFFFu;
  uint32_t used = 1u << root;
  const uint32_t mask = used - 1;
  if (type == LENS && used >= ENOUGH - MAXD) {
    return 1;
  }
  for (;;) {
    here.bits = static_cast<uint8_t>(len - drop);
    if (static_cast<int32_t>(work[sym]) < end) {
      here.op = 0;
      here.val = work[sym];
    } else if (static_cast<int32_t>(work[sym]) > end) {
      here.op = static_cast<uint8_t>(extra[work[sym] - baseIndex]);
      here.val = base[work[sym] - baseIndex];
    } else {
      here.op = 32 + 64;  // end of block
      here.val = 0;
    }
    const uint32_t incr = 1u << (len - drop);
    uint32_t fill = 1u << curr;
    const uint32_t min_size = fill;
    do {
      fill -= incr;
      next[(huff >> drop) + fill] = here;
    } while (fill != 0);
    uint32_t step = 1u << (len - 1);
    while ((huff & step) != 0) {
      step >>= 1;
    }
    if (step != 0) {
      huff &= step - 1;
      huff += step;
    } else {
      huff = 0;
    }
    ++sym;
    if (--count[len] == 0) {
      if (len == max) {
        break;
      }
      len = lens[work[sym]];
    }
    if (len > root && (huff & mask) != low) {
      if (drop == 0) {
        drop = root;
      }
      next += min_size;
      curr = len - drop;
      int32_t room = 1 << curr;
      while (curr + drop < max) {
        room -= count[curr + drop];
        if (room <= 0) {
          break;
        }
        ++curr;
        room <<= 1;
      }
      used += 1u << curr;
      if (type == LENS && used >= ENOUGH - MAXD) {
        return 1;
      }
      low = huff & mask;
      code* const rootTable = *table;
      rootTable[low].op = static_cast<uint8_t>(curr);
      rootTable[low].bits = static_cast<uint8_t>(root);
      rootTable[low].val = static_cast<uint16_t>(next - rootTable);
    }
  }
  // The rest of the table filled with invalid codes, back in the root table once a sub table is left.
  here.op = 64;
  here.bits = static_cast<uint8_t>(len - drop);
  here.val = 0;
  while (huff != 0) {
    if (drop != 0 && (huff & mask) != low) {
      drop = 0;
      len = root;
      next = *table;
      here.bits = static_cast<uint8_t>(len);
    }
    next[huff >> drop] = here;
    uint32_t step = 1u << (len - 1);
    while ((huff & step) != 0) {
      step >>= 1;
    }
    if (step != 0) {
      huff &= step - 1;
      huff += step;
    } else {
      huff = 0;
    }
  }
  *table += static_cast<std::ptrdiff_t>(used);
  *bits = root;
  return 0;
}
DETIP_NATIVE(sub_82ADB850, inflate_table);

}  // namespace detip::native::zlib
