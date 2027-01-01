// inflate, native: zlib 1.2.3's decompressor (with the gzip wrapper): starting and ending a stream, keeping its sliding
// window, and the decoder itself. deflate's flush_pending was compiled into this object too and is here.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "lib/tntlibxe/zlib.h"
#include "lib/tntlibxe/zlib_tables.h"

namespace detip::native::zlib {

namespace {

constexpr int32_t DEF_WBITS = 15;
constexpr uint32_t kDictionaryMax = 32768;

void* Alloc(const z_stream* strm, uint32_t items, uint32_t size) {
  return strm->zalloc(strm->opaque, items, size);
}

void Free(const z_stream* strm, void* address) {
  strm->zfree(strm->opaque, address);
}

uint32_t REVERSE(uint32_t q) {
  return ((q >> 24) & 0xFF) + ((q >> 8) & 0xFF00) + ((q & 0xFF00) << 8) + ((q & 0xFF) << 24);
}

// What inflate keeps in registers (LOAD and RESTORE in inflate.c): the input and output positions and counts, and the
// bit buffer, with zlib's macros on it. Shifts of the buffer by 32 or more give 0, as the guest's slw and srw do.
struct Bits {
  const uint8_t* next;  // the next input byte
  uint32_t have;        // input bytes left
  uint8_t* put;         // the next output byte
  uint32_t left;        // output room left
  uint32_t hold;        // the bit buffer
  uint32_t bits;        // bits in it

  void Load(const z_stream* strm, const inflate_state* state) {
    put = strm->next_out;
    left = strm->avail_out;
    next = strm->next_in;
    have = strm->avail_in;
    hold = state->hold;
    bits = state->bits;
  }

  void Restore(z_stream* strm, inflate_state* state) const {
    strm->next_out = put;
    strm->avail_out = left;
    strm->next_in = const_cast<uint8_t*>(next);
    strm->avail_in = have;
    state->hold = hold;
    state->bits = bits;
  }

  // PULLBYTE: one more input byte into the buffer, false when there is none.
  bool Pull() {
    if (have == 0) {
      return false;
    }
    --have;
    hold += bits < 32 ? static_cast<uint32_t>(*next) << bits : 0u;
    ++next;
    bits += 8;
    return true;
  }

  // NEEDBITS: at least n bits in the buffer, false when the input runs out first.
  bool Need(uint32_t n) {
    while (bits < n) {
      if (!Pull()) {
        return false;
      }
    }
    return true;
  }

  // BITS: the low n bits.
  uint32_t Peek(uint32_t n) const {
    return (n < 32 ? (1u << n) - 1 : 0xFFFFFFFFu) & hold;
  }

  // DROPBITS: n bits gone.
  void Drop(uint32_t n) {
    hold = n < 32 ? hold >> n : 0u;
    bits -= n;
  }

  // BYTEBITS: the bits to a byte boundary gone.
  void DropToByte() {
    Drop(bits & 7);
  }

  // INITBITS.
  void Clear() {
    hold = 0;
    bits = 0;
  }
};

// UPDATE: the check continued over the output, crc32 for gzip, else adler32.
uint32_t UpdateCheck(const inflate_state* state, uint32_t check, const uint8_t* buf, uint32_t len) {
  return state->flags != 0 ? crc32(check, buf, len) : adler32(check, buf, len);
}

// CRC2 and CRC4: the header crc continued over the low two or four bytes of word, low byte first.
void HeaderCrc(inflate_state* state, uint32_t word, uint32_t bytes) {
  uint8_t hbuf[4];
  for (uint32_t i = 0; i < bytes; ++i) {
    hbuf[i] = static_cast<uint8_t>(word >> (8 * i));
  }
  state->check = crc32(state->check, hbuf, bytes);
}

// The NAME and COMMENT steps: a zero terminated header string read (into field, up to max, when the caller asked for
// it). Returns whether it ended; false leaves inflate for more input.
bool HeaderString(inflate_state* state, Bits& in, uint8_t* field, uint32_t max) {
  if (in.have == 0) {
    return false;
  }
  uint32_t copy = 0;
  uint32_t len;
  do {
    len = in.next[copy++];
    if (field != nullptr && state->length < max) {
      field[state->length++] = static_cast<uint8_t>(len);
    }
  } while (len != 0 && copy < in.have);
  if ((state->flags & 0x0200) != 0) {
    state->check = crc32(state->check, in.next, copy);
  }
  in.have -= copy;
  in.next += copy;
  return len == 0;
}

// fixedtables: the fixed literal and distance codes for a block of type 1.
void fixedtables(inflate_state* state) {
  state->lencode = zlibFixedLengthCodes();
  state->lenbits = 9;
  state->distcode = zlibFixedDistanceCodes();
  state->distbits = 5;
}

}  // namespace

// inflateReset(strm): the stream and its state back to the start of a new zlib stream. Z_STREAM_ERROR without a state.
int32_t inflateReset(z_stream* strm) {
  if (strm == nullptr || strm->state == nullptr) {
    return Z_STREAM_ERROR;
  }
  inflate_state* const state = static_cast<inflate_state*>(strm->state.get());
  strm->total_in = strm->total_out = state->total = 0;
  strm->msg = nullptr;
  strm->adler = 1;
  state->mode = HEAD;
  state->last = 0;
  state->havedict = 0;
  state->dmax = kDictionaryMax;
  state->head = nullptr;
  state->wsize = 0;
  state->whave = 0;
  state->write = 0;
  state->hold = 0;
  state->bits = 0;
  state->lencode = state->distcode = state->next = state->codes;
  return Z_OK;
}
DETIP_NATIVE(sub_82AD7D20, inflateReset);

// inflateInit2_(strm, windowBits, version, stream_size): the state allocated (zcalloc and zcfree when the stream names no
// allocators) for a window of windowBits (negative for raw deflate, plus 16 or more for the gzip wrap), then reset.
// stream_size is checked against the native z_stream's size.
int32_t inflateInit2_(z_stream* strm, int32_t windowBits, const char* version, int32_t stream_size) {
  if (version == nullptr || version[0] != kZlibVersion[0] || stream_size != static_cast<int32_t>(sizeof(z_stream))) {
    return Z_VERSION_ERROR;
  }
  if (strm == nullptr) {
    return Z_STREAM_ERROR;
  }
  strm->msg = nullptr;
  if (strm->zalloc == nullptr) {
    strm->zalloc = zcalloc;
    strm->opaque = nullptr;
  }
  if (strm->zfree == nullptr) {
    strm->zfree = zcfree;
  }
  inflate_state* const state = static_cast<inflate_state*>(Alloc(strm, 1, static_cast<uint32_t>(sizeof(inflate_state))));
  if (state == nullptr) {
    return Z_MEM_ERROR;
  }
  strm->state = state;
  if (windowBits < 0) {
    state->wrap = 0;
    windowBits = -windowBits;
  } else {
    state->wrap = (windowBits >> 4) + 1;
    if (windowBits < 48) {
      windowBits &= 15;
    }
  }
  if (windowBits < 8 || windowBits > 15) {
    Free(strm, state);
    strm->state = nullptr;
    return Z_STREAM_ERROR;
  }
  state->wbits = static_cast<uint32_t>(windowBits);
  state->window = nullptr;
  return inflateReset(strm);
}
DETIP_NATIVE(sub_82AD7DA8, inflateInit2_);

// inflateInit_(strm, version, stream_size): inflateInit2_ with the default window of 15 bits.
int32_t inflateInit_(z_stream* strm, const char* version, int32_t stream_size) {
  return inflateInit2_(strm, DEF_WBITS, version, stream_size);
}
DETIP_NATIVE(sub_82AD7EC8, inflateInit_);

// updatewindow(strm, out): the output written since out bytes were free copied into the sliding window (allocated on
// first use), keeping its last wsize bytes. 1 when the window could not be allocated, else 0.
int32_t updatewindow(z_stream* strm, uint32_t out) {
  inflate_state* const state = static_cast<inflate_state*>(strm->state.get());
  if (state->window == nullptr) {
    state->window = static_cast<uint8_t*>(Alloc(strm, 1u << state->wbits, 1));
    if (state->window == nullptr) {
      return 1;
    }
  }
  if (state->wsize == 0) {
    state->wsize = 1u << state->wbits;
    state->write = 0;
    state->whave = 0;
  }
  uint32_t copy = out - strm->avail_out;
  if (copy >= state->wsize) {
    std::memcpy(state->window, strm->next_out - state->wsize, state->wsize);
    state->write = 0;
    state->whave = state->wsize;
  } else {
    uint32_t dist = state->wsize - state->write;
    if (dist > copy) {
      dist = copy;
    }
    std::memcpy(state->window + state->write, strm->next_out - copy, dist);
    copy -= dist;
    if (copy != 0) {
      std::memcpy(state->window, strm->next_out - copy, copy);
      state->write = copy;
      state->whave = state->wsize;
    } else {
      state->write += dist;
      if (state->write == state->wsize) {
        state->write = 0;
      }
      if (state->whave < state->wsize) {
        state->whave += dist;
      }
    }
  }
  return 0;
}
DETIP_NATIVE(sub_82AD7ED8, updatewindow);

// inflate(strm, flush): zlib 1.2.3's decoder: as much of the stream as the input and output allow, one mode of its state
// machine after another (the gzip and zlib headers, stored, fixed and dynamic blocks, the trailer's checks). Returns
// Z_OK, Z_STREAM_END, Z_NEED_DICT, or an error (Z_DATA_ERROR with the stream's message, Z_MEM_ERROR, Z_BUF_ERROR).
int32_t inflate(z_stream* strm, int32_t flush) {
  if (strm == nullptr || strm->state == nullptr || strm->next_out == nullptr || (strm->next_in == nullptr && strm->avail_in != 0)) {
    return Z_STREAM_ERROR;
  }
  inflate_state* const state = static_cast<inflate_state*>(strm->state.get());
  if (state->mode == TYPE) {
    state->mode = TYPEDO;
  }
  Bits in;
  in.Load(strm, state);
  uint32_t have = in.have;  // inflate.c's in: the input there was
  uint32_t out = in.left;   // the output room there was (since the last check)
  int32_t ret = Z_OK;
  uint32_t copy;
  uint32_t len;
  code here{};
  code last{};
  for (;;) {
    switch (state->mode) {
      case HEAD:
        if (state->wrap == 0) {
          state->mode = TYPEDO;
          break;
        }
        if (!in.Need(16)) {
          goto leave;
        }
        if ((state->wrap & 2) != 0 && in.hold == 0x8B1F) {
          // A gzip header.
          state->check = crc32(0, nullptr, 0);
          HeaderCrc(state, in.hold, 2);
          in.Clear();
          state->mode = FLAGS;
          break;
        }
        state->flags = 0;
        if (state->head != nullptr) {
          state->head->done = -1;
        }
        if ((state->wrap & 1) == 0 || ((in.Peek(8) << 8) + (in.hold >> 8)) % 31 != 0) {
          strm->msg = zlibMessage(kMsgIncorrectHeader);
          state->mode = BAD;
          break;
        }
        if (in.Peek(4) != Z_DEFLATED) {
          strm->msg = zlibMessage(kMsgUnknownMethod);
          state->mode = BAD;
          break;
        }
        in.Drop(4);
        len = in.Peek(4) + 8;
        if (len > state->wbits) {
          strm->msg = zlibMessage(kMsgInvalidWindow);
          state->mode = BAD;
          break;
        }
        state->dmax = 1u << len;
        strm->adler = state->check = adler32(0, nullptr, 0);
        state->mode = (in.hold & 0x200) != 0 ? DICTID : TYPE;
        in.Clear();
        break;
      case FLAGS:
        if (!in.Need(16)) {
          goto leave;
        }
        state->flags = static_cast<int32_t>(in.hold);
        if ((state->flags & 0xFF) != static_cast<int32_t>(Z_DEFLATED)) {
          strm->msg = zlibMessage(kMsgUnknownMethod);
          state->mode = BAD;
          break;
        }
        if ((state->flags & 0xE000) != 0) {
          strm->msg = zlibMessage(kMsgUnknownFlags);
          state->mode = BAD;
          break;
        }
        if (state->head != nullptr) {
          state->head->text = static_cast<int32_t>((in.hold >> 8) & 1);
        }
        if ((state->flags & 0x0200) != 0) {
          HeaderCrc(state, in.hold, 2);
        }
        in.Clear();
        state->mode = TIME;
        [[fallthrough]];
      case TIME:
        if (!in.Need(32)) {
          goto leave;
        }
        if (state->head != nullptr) {
          state->head->time = in.hold;
        }
        if ((state->flags & 0x0200) != 0) {
          HeaderCrc(state, in.hold, 4);
        }
        in.Clear();
        state->mode = OS;
        [[fallthrough]];
      case OS:
        if (!in.Need(16)) {
          goto leave;
        }
        if (state->head != nullptr) {
          state->head->xflags = static_cast<int32_t>(in.hold & 0xFF);
          state->head->os = static_cast<int32_t>(in.hold >> 8);
        }
        if ((state->flags & 0x0200) != 0) {
          HeaderCrc(state, in.hold, 2);
        }
        in.Clear();
        state->mode = EXLEN;
        [[fallthrough]];
      case EXLEN:
        if ((state->flags & 0x0400) != 0) {
          if (!in.Need(16)) {
            goto leave;
          }
          state->length = in.hold;
          if (state->head != nullptr) {
            state->head->extra_len = in.hold;
          }
          if ((state->flags & 0x0200) != 0) {
            HeaderCrc(state, in.hold, 2);
          }
          in.Clear();
        } else if (state->head != nullptr) {
          state->head->extra = nullptr;
        }
        state->mode = EXTRA;
        [[fallthrough]];
      case EXTRA:
        if ((state->flags & 0x0400) != 0) {
          copy = state->length;
          if (copy > in.have) {
            copy = in.have;
          }
          if (copy != 0) {
            if (state->head != nullptr && state->head->extra != nullptr) {
              len = state->head->extra_len - state->length;
              std::memcpy(state->head->extra + len, in.next, len + copy > state->head->extra_max ? state->head->extra_max - len : copy);
            }
            if ((state->flags & 0x0200) != 0) {
              state->check = crc32(state->check, in.next, copy);
            }
            in.have -= copy;
            in.next += copy;
            state->length -= copy;
          }
          if (state->length != 0) {
            goto leave;
          }
        }
        state->length = 0;
        state->mode = NAME;
        [[fallthrough]];
      case NAME:
        if ((state->flags & 0x0800) != 0) {
          uint8_t* const field = state->head != nullptr ? state->head->name.get() : nullptr;
          if (!HeaderString(state, in, field, state->head != nullptr ? state->head->name_max : 0)) {
            goto leave;
          }
        } else if (state->head != nullptr) {
          state->head->name = nullptr;
        }
        state->length = 0;
        state->mode = COMMENT;
        [[fallthrough]];
      case COMMENT:
        if ((state->flags & 0x1000) != 0) {
          uint8_t* const field = state->head != nullptr ? state->head->comment.get() : nullptr;
          if (!HeaderString(state, in, field, state->head != nullptr ? state->head->comm_max : 0)) {
            goto leave;
          }
        } else if (state->head != nullptr) {
          state->head->comment = nullptr;
        }
        state->mode = HCRC;
        [[fallthrough]];
      case HCRC:
        if ((state->flags & 0x0200) != 0) {
          if (!in.Need(16)) {
            goto leave;
          }
          if (in.hold != (state->check & 0xFFFF)) {
            strm->msg = zlibMessage(kMsgHeaderCrc);
            state->mode = BAD;
            break;
          }
          in.Clear();
        }
        if (state->head != nullptr) {
          state->head->hcrc = (state->flags >> 9) & 1;
          state->head->done = 1;
        }
        strm->adler = state->check = crc32(0, nullptr, 0);
        state->mode = TYPE;
        break;
      case DICTID:
        if (!in.Need(32)) {
          goto leave;
        }
        strm->adler = state->check = REVERSE(in.hold);
        in.Clear();
        state->mode = DICT;
        [[fallthrough]];
      case DICT:
        if (state->havedict == 0) {
          in.Restore(strm, state);
          return Z_NEED_DICT;
        }
        strm->adler = state->check = adler32(0, nullptr, 0);
        state->mode = TYPE;
        [[fallthrough]];
      case TYPE:
        if (flush == Z_BLOCK) {
          goto leave;
        }
        [[fallthrough]];
      case TYPEDO:
        if (state->last != 0) {
          in.DropToByte();
          state->mode = CHECK;
          break;
        }
        if (!in.Need(3)) {
          goto leave;
        }
        state->last = static_cast<int32_t>(in.Peek(1));
        in.Drop(1);
        switch (in.Peek(2)) {
          case 0:
            state->mode = STORED;
            break;
          case 1:
            fixedtables(state);
            state->mode = LEN;
            break;
          case 2:
            state->mode = TABLE;
            break;
          default:
            strm->msg = zlibMessage(kMsgBadBlockType);
            state->mode = BAD;
            break;
        }
        in.Drop(2);
        break;
      case STORED:
        in.DropToByte();
        if (!in.Need(32)) {
          goto leave;
        }
        if ((in.hold & 0xFFFF) != ((in.hold >> 16) ^ 0xFFFF)) {
          strm->msg = zlibMessage(kMsgBadStored);
          state->mode = BAD;
          break;
        }
        state->length = in.hold & 0xFFFF;
        in.Clear();
        state->mode = COPY;
        [[fallthrough]];
      case COPY:
        copy = state->length;
        if (copy != 0) {
          if (copy > in.have) {
            copy = in.have;
          }
          if (copy > in.left) {
            copy = in.left;
          }
          if (copy == 0) {
            goto leave;
          }
          std::memcpy(in.put, in.next, copy);
          in.have -= copy;
          in.next += copy;
          in.left -= copy;
          in.put += copy;
          state->length -= copy;
          break;
        }
        state->mode = TYPE;
        break;
      case TABLE:
        if (!in.Need(14)) {
          goto leave;
        }
        state->nlen = in.Peek(5) + 257;
        in.Drop(5);
        state->ndist = in.Peek(5) + 1;
        in.Drop(5);
        state->ncode = in.Peek(4) + 4;
        in.Drop(4);
        if (state->nlen > 286 || state->ndist > 30) {
          strm->msg = zlibMessage(kMsgTooManySymbols);
          state->mode = BAD;
          break;
        }
        state->have = 0;
        state->mode = LENLENS;
        [[fallthrough]];
      case LENLENS:
        while (state->have < state->ncode) {
          if (!in.Need(3)) {
            goto leave;
          }
          state->lens[inflate_order[state->have++]] = static_cast<uint16_t>(in.Peek(3));
          in.Drop(3);
        }
        while (state->have < 19) {
          state->lens[inflate_order[state->have++]] = 0;
        }
        state->next = state->codes;
        state->lencode = state->next.get();
        state->lenbits = 7;
        ret = inflate_table(CODES, state->lens, 19, &state->next, &state->lenbits, state->work);
        if (ret != 0) {
          strm->msg = zlibMessage(kMsgBadCodeLengths);
          state->mode = BAD;
          break;
        }
        state->have = 0;
        state->mode = CODELENS;
        [[fallthrough]];
      case CODELENS:
        while (state->have < state->nlen + state->ndist) {
          for (;;) {
            here = state->lencode[in.Peek(state->lenbits)];
            if (here.bits <= in.bits) {
              break;
            }
            if (!in.Pull()) {
              goto leave;
            }
          }
          if (here.val < 16) {
            if (!in.Need(here.bits)) {
              goto leave;
            }
            in.Drop(here.bits);
            state->lens[state->have++] = here.val;
          } else {
            if (here.val == 16) {
              if (!in.Need(here.bits + 2u)) {
                goto leave;
              }
              in.Drop(here.bits);
              if (state->have == 0) {
                strm->msg = zlibMessage(kMsgBadRepeat);
                state->mode = BAD;
                break;
              }
              len = state->lens[state->have - 1];
              copy = 3 + in.Peek(2);
              in.Drop(2);
            } else if (here.val == 17) {
              if (!in.Need(here.bits + 3u)) {
                goto leave;
              }
              in.Drop(here.bits);
              len = 0;
              copy = 3 + in.Peek(3);
              in.Drop(3);
            } else {
              if (!in.Need(here.bits + 7u)) {
                goto leave;
              }
              in.Drop(here.bits);
              len = 0;
              copy = 11 + in.Peek(7);
              in.Drop(7);
            }
            if (state->have + copy > state->nlen + state->ndist) {
              strm->msg = zlibMessage(kMsgBadRepeat);
              state->mode = BAD;
              break;
            }
            while (copy-- != 0) {
              state->lens[state->have++] = static_cast<uint16_t>(len);
            }
          }
        }
        // An error inside the loop above.
        if (state->mode == BAD) {
          break;
        }
        state->next = state->codes;
        state->lencode = state->next.get();
        state->lenbits = 9;
        ret = inflate_table(LENS, state->lens, state->nlen, &state->next, &state->lenbits, state->work);
        if (ret != 0) {
          strm->msg = zlibMessage(kMsgBadLiteralSet);
          state->mode = BAD;
          break;
        }
        state->distcode = state->next.get();
        state->distbits = 6;
        ret = inflate_table(DISTS, state->lens + state->nlen, state->ndist, &state->next, &state->distbits, state->work);
        if (ret != 0) {
          strm->msg = zlibMessage(kMsgBadDistanceSet);
          state->mode = BAD;
          break;
        }
        state->mode = LEN;
        [[fallthrough]];
      case LEN:
        if (in.have >= 6 && in.left >= 258) {
          in.Restore(strm, state);
          inflate_fast(strm, out);
          in.Load(strm, state);
          break;
        }
        for (;;) {
          here = state->lencode[in.Peek(state->lenbits)];
          if (here.bits <= in.bits) {
            break;
          }
          if (!in.Pull()) {
            goto leave;
          }
        }
        if (here.op != 0 && (here.op & 0xF0) == 0) {
          last = here;
          for (;;) {
            here = state->lencode[last.val + (in.Peek(static_cast<uint32_t>(last.bits) + last.op) >> last.bits)];
            if (static_cast<uint32_t>(last.bits) + here.bits <= in.bits) {
              break;
            }
            if (!in.Pull()) {
              goto leave;
            }
          }
          in.Drop(last.bits);
        }
        in.Drop(here.bits);
        state->length = here.val;
        if (here.op == 0) {
          state->mode = LIT;
          break;
        }
        if ((here.op & 32) != 0) {
          state->mode = TYPE;
          break;
        }
        if ((here.op & 64) != 0) {
          strm->msg = zlibMessage(kMsgBadLiteral);
          state->mode = BAD;
          break;
        }
        state->extra = here.op & 15u;
        state->mode = LENEXT;
        [[fallthrough]];
      case LENEXT:
        if (state->extra != 0) {
          if (!in.Need(state->extra)) {
            goto leave;
          }
          state->length += in.Peek(state->extra);
          in.Drop(state->extra);
        }
        state->mode = DIST;
        [[fallthrough]];
      case DIST:
        for (;;) {
          here = state->distcode[in.Peek(state->distbits)];
          if (here.bits <= in.bits) {
            break;
          }
          if (!in.Pull()) {
            goto leave;
          }
        }
        if ((here.op & 0xF0) == 0) {
          last = here;
          for (;;) {
            here = state->distcode[last.val + (in.Peek(static_cast<uint32_t>(last.bits) + last.op) >> last.bits)];
            if (static_cast<uint32_t>(last.bits) + here.bits <= in.bits) {
              break;
            }
            if (!in.Pull()) {
              goto leave;
            }
          }
          in.Drop(last.bits);
        }
        in.Drop(here.bits);
        if ((here.op & 64) != 0) {
          strm->msg = zlibMessage(kMsgBadDistance);
          state->mode = BAD;
          break;
        }
        state->offset = here.val;
        state->extra = here.op & 15u;
        state->mode = DISTEXT;
        [[fallthrough]];
      case DISTEXT:
        if (state->extra != 0) {
          if (!in.Need(state->extra)) {
            goto leave;
          }
          state->offset += in.Peek(state->extra);
          in.Drop(state->extra);
        }
        if (state->offset > state->whave + out - in.left) {
          strm->msg = zlibMessage(kMsgTooFarBack);
          state->mode = BAD;
          break;
        }
        state->mode = MATCH;
        [[fallthrough]];
      case MATCH: {
        if (in.left == 0) {
          goto leave;
        }
        copy = out - in.left;
        const uint8_t* from;
        if (state->offset > copy) {
          // A copy from the window.
          copy = state->offset - copy;
          if (copy > state->write) {
            copy -= state->write;
            from = state->window + (state->wsize - copy);
          } else {
            from = state->window + (state->write - copy);
          }
          if (copy > state->length) {
            copy = state->length;
          }
        } else {
          // A copy from the output.
          from = in.put - state->offset;
          copy = state->length;
        }
        if (copy > in.left) {
          copy = in.left;
        }
        in.left -= copy;
        state->length -= copy;
        do {
          *in.put++ = *from++;
        } while (--copy != 0);
        if (state->length == 0) {
          state->mode = LEN;
        }
        break;
      }
      case LIT:
        if (in.left == 0) {
          goto leave;
        }
        *in.put++ = static_cast<uint8_t>(state->length);
        --in.left;
        state->mode = LEN;
        break;
      case CHECK:
        if (state->wrap != 0) {
          if (!in.Need(32)) {
            goto leave;
          }
          out -= in.left;
          strm->total_out += out;
          state->total += out;
          if (out != 0) {
            strm->adler = state->check = UpdateCheck(state, state->check, in.put - out, out);
          }
          out = in.left;
          if ((state->flags != 0 ? in.hold : REVERSE(in.hold)) != state->check) {
            strm->msg = zlibMessage(kMsgIncorrectData);
            state->mode = BAD;
            break;
          }
          in.Clear();
        }
        state->mode = LENGTH;
        [[fallthrough]];
      case LENGTH:
        if (state->wrap != 0 && state->flags != 0) {
          if (!in.Need(32)) {
            goto leave;
          }
          if (in.hold != state->total) {
            strm->msg = zlibMessage(kMsgIncorrectLength);
            state->mode = BAD;
            break;
          }
          in.Clear();
        }
        state->mode = DONE;
        [[fallthrough]];
      case DONE:
        ret = Z_STREAM_END;
        goto leave;
      case BAD:
        ret = Z_DATA_ERROR;
        goto leave;
      case MEM:
        return Z_MEM_ERROR;
      default:
        return Z_STREAM_ERROR;
    }
  }

leave:
  // inf_leave: the registers back in the stream, the window updated, the counts and the check moved on.
  in.Restore(strm, state);
  if (state->wsize != 0 || (state->mode < CHECK && out != strm->avail_out)) {
    if (updatewindow(strm, out) != 0) {
      state->mode = MEM;
      return Z_MEM_ERROR;
    }
  }
  have -= strm->avail_in;
  out -= strm->avail_out;
  strm->total_in += have;
  strm->total_out += out;
  state->total += out;
  if (state->wrap != 0 && out != 0) {
    strm->adler = state->check = UpdateCheck(state, state->check, strm->next_out - out, out);
  }
  strm->data_type = static_cast<int32_t>(state->bits + (state->last != 0 ? 64u : 0u) + (state->mode == TYPE ? 128u : 0u));
  if (((have == 0 && out == 0) || flush == Z_FINISH) && ret == Z_OK) {
    ret = Z_BUF_ERROR;
  }
  return ret;
}
DETIP_NATIVE(sub_82AD8010, inflate);

// inflateEnd(strm): the window and the state freed. Z_STREAM_ERROR without a state or a zfree.
int32_t inflateEnd(z_stream* strm) {
  if (strm == nullptr || strm->state == nullptr || strm->zfree == nullptr) {
    return Z_STREAM_ERROR;
  }
  inflate_state* const state = static_cast<inflate_state*>(strm->state.get());
  if (state->window != nullptr) {
    Free(strm, state->window);
  }
  Free(strm, strm->state);
  strm->state = nullptr;
  return Z_OK;
}
DETIP_NATIVE(sub_82AD9648, inflateEnd);

// flush_pending(strm), deflate's: as much of the pending output as fits copied to next_out, the stream's counts moved
// on, and the pending output rewound to the buffer's start once it is all out.
void flush_pending(z_stream* strm) {
  deflate_state* const s = static_cast<deflate_state*>(strm->state.get());
  uint32_t len = s->pending;
  if (len > strm->avail_out) {
    len = strm->avail_out;
  }
  if (len == 0) {
    return;
  }
  std::memcpy(strm->next_out, s->pending_out, len);
  strm->next_out += len;
  s->pending_out += len;
  strm->total_out += len;
  strm->avail_out -= len;
  s->pending -= len;
  if (s->pending == 0) {
    s->pending_out = s->pending_buf;
  }
}
DETIP_NATIVE(sub_82AD96D0, flush_pending);

}  // namespace detip::native::zlib
