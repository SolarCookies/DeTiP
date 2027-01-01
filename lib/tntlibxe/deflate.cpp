// deflate, native: zlib 1.2.3's compressor: deflate itself (the stream header, the gzip header's states, the block
// compression and the trailer) and its match finders. Its flush_pending was compiled into the inflate object and is in
// inflate.cpp.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "lib/tntlibxe/zlib.h"
#include "lib/tntlibxe/zlib_bits.h"

namespace detip::native::zlib {

namespace {

constexpr uint8_t OS_CODE = 11;  // the gzip header's operating system byte
constexpr uint32_t PRESET_DICT = 0x20;

// configuration_table (0x820AD708): the tuning and compression function of each level.
constexpr config configuration_table[10] = {
    {0, 0, 0, 0, deflate_stored},
    {4, 4, 8, 4, deflate_fast},
    {4, 5, 16, 8, deflate_fast},
    {4, 6, 32, 32, deflate_fast},
    {4, 4, 16, 16, deflate_slow},
    {8, 16, 32, 32, deflate_slow},
    {8, 16, 128, 128, deflate_slow},
    {8, 32, 128, 256, deflate_slow},
    {32, 128, 258, 1024, deflate_slow},
    {32, 258, 258, 4096, deflate_slow},
};

// ERR_RETURN: the stream's message set for err (z_errmsg[2 - err]), and err returned.
int32_t ErrReturn(z_stream* strm, int32_t err) {
  strm->msg = zlibMessage(static_cast<zlibMessage_e>(2 - err));
  return err;
}

// putShortMSB: the high byte of b, then its low byte.
void putShortMSB(deflate_state* s, uint32_t b) {
  put_byte(s, (b >> 8) & 0xFF);
  put_byte(s, b & 0xFF);
}

// The gzip header's extra flags byte: 2 for the best compression, 4 for the fastest, else 0.
uint32_t GzipLevelByte(const deflate_state* s) {
  return s->level == 9 ? 2u : (s->strategy >= Z_HUFFMAN_ONLY || s->level < 2 ? 4u : 0u);
}

// The header crc kept up over the pending bytes from beg, when the gzip header asks for one.
void UpdateHeaderCrc(z_stream* strm, deflate_state* s, uint32_t beg) {
  if (s->gzhead->hcrc != 0 && s->pending > beg) {
    strm->adler = crc32(strm->adler, s->pending_buf + beg, s->pending - beg);
  }
}

// The NAME_STATE and COMMENT_STATE step: a zero terminated header string written out as room allows, the state moved
// on to next once all of it (its terminator too) is out. A null string moves on at once.
void WriteGzipString(z_stream* strm, deflate_state* s, const uint8_t* text, int32_t next) {
  if (text == nullptr) {
    s->status = next;
    return;
  }
  uint32_t beg = s->pending;
  uint32_t val;
  do {
    if (s->pending == s->pending_buf_size) {
      UpdateHeaderCrc(strm, s, beg);
      flush_pending(strm);
      beg = s->pending;
      if (s->pending == s->pending_buf_size) {
        val = 1;
        break;
      }
    }
    val = text[s->gzindex++];
    put_byte(s, val);
  } while (val != 0);
  UpdateHeaderCrc(strm, s, beg);
  if (val == 0) {
    s->gzindex = 0;
    s->status = next;
  }
}

// The stream's header: gzip's ten bytes (and the header's own fields after, through the states that follow), or
// zlib's two bytes (and a preset dictionary's checksum).
void WriteHeader(z_stream* strm, deflate_state* s) {
  if (s->wrap == 2) {
    strm->adler = crc32(0, nullptr, 0);
    put_byte(s, 31);
    put_byte(s, 139);
    put_byte(s, 8);
    if (s->gzhead == nullptr) {
      put_byte(s, 0);
      put_byte(s, 0);
      put_byte(s, 0);
      put_byte(s, 0);
      put_byte(s, 0);
      put_byte(s, GzipLevelByte(s));
      put_byte(s, OS_CODE);
      s->status = BUSY_STATE;
    } else {
      const gz_header* head = s->gzhead;
      put_byte(s, (head->text != 0 ? 1u : 0u) + (head->hcrc != 0 ? 2u : 0u) + (head->extra == nullptr ? 0u : 4u) + (head->name == nullptr ? 0u : 8u) + (head->comment == nullptr ? 0u : 16u));
      put_byte(s, head->time & 0xFF);
      put_byte(s, (head->time >> 8) & 0xFF);
      put_byte(s, (head->time >> 16) & 0xFF);
      put_byte(s, (head->time >> 24) & 0xFF);
      put_byte(s, GzipLevelByte(s));
      put_byte(s, static_cast<uint32_t>(head->os) & 0xFF);
      if (head->extra != nullptr) {
        put_byte(s, head->extra_len & 0xFF);
        put_byte(s, (head->extra_len >> 8) & 0xFF);
      }
      if (head->hcrc != 0) {
        strm->adler = crc32(strm->adler, s->pending_buf, s->pending);
      }
      s->gzindex = 0;
      s->status = EXTRA_STATE;
    }
    return;
  }
  uint32_t header = (Z_DEFLATED + ((s->w_bits - 8) << 4)) << 8;
  uint32_t level_flags;
  if (s->strategy >= Z_HUFFMAN_ONLY || s->level < 2) {
    level_flags = 0;
  } else if (s->level < 6) {
    level_flags = 1;
  } else if (s->level == 6) {
    level_flags = 2;
  } else {
    level_flags = 3;
  }
  header |= level_flags << 6;
  if (s->strstart != 0) {
    header |= PRESET_DICT;
  }
  header += 31 - (header % 31);
  s->status = BUSY_STATE;
  putShortMSB(s, header);
  if (s->strstart != 0) {
    putShortMSB(s, strm->adler >> 16);
    putShortMSB(s, strm->adler & 0xFFFF);
  }
  strm->adler = adler32(0, nullptr, 0);
}

// The EXTRA_STATE step: the gzip header's extra field written out as room allows.
void WriteGzipExtra(z_stream* strm, deflate_state* s) {
  const gz_header* head = s->gzhead;
  if (head->extra == nullptr) {
    s->status = NAME_STATE;
    return;
  }
  uint32_t beg = s->pending;
  while (s->gzindex < (head->extra_len & 0xFFFF)) {
    if (s->pending == s->pending_buf_size) {
      UpdateHeaderCrc(strm, s, beg);
      flush_pending(strm);
      beg = s->pending;
      if (s->pending == s->pending_buf_size) {
        break;
      }
    }
    put_byte(s, head->extra[s->gzindex]);
    ++s->gzindex;
  }
  UpdateHeaderCrc(strm, s, beg);
  if (s->gzindex == head->extra_len) {
    s->gzindex = 0;
    s->status = NAME_STATE;
  }
}

// The HCRC_STATE step: the header's crc, when asked for and there is room.
void WriteGzipHeaderCrc(z_stream* strm, deflate_state* s) {
  if (s->gzhead->hcrc == 0) {
    s->status = BUSY_STATE;
    return;
  }
  if (s->pending + 2 > s->pending_buf_size) {
    flush_pending(strm);
  }
  if (s->pending + 2 <= s->pending_buf_size) {
    put_byte(s, strm->adler & 0xFF);
    put_byte(s, (strm->adler >> 8) & 0xFF);
    strm->adler = crc32(0, nullptr, 0);
    s->status = BUSY_STATE;
  }
}

// The trailer: gzip's crc and input size, little endian, or zlib's Adler-32, big endian.
void WriteTrailer(z_stream* strm, deflate_state* s) {
  if (s->wrap == 2) {
    put_byte(s, strm->adler & 0xFF);
    put_byte(s, (strm->adler >> 8) & 0xFF);
    put_byte(s, (strm->adler >> 16) & 0xFF);
    put_byte(s, (strm->adler >> 24) & 0xFF);
    put_byte(s, strm->total_in & 0xFF);
    put_byte(s, (strm->total_in >> 8) & 0xFF);
    put_byte(s, (strm->total_in >> 16) & 0xFF);
    put_byte(s, (strm->total_in >> 24) & 0xFF);
  } else {
    putShortMSB(s, strm->adler >> 16);
    putShortMSB(s, strm->adler & 0xFFFF);
  }
}

// The match loop zlib unrolls eight times: scan and match each step on before their bytes are compared (the bytes at
// scan itself were already checked), the end tested only after each eight. Returns where scan stops: on the first byte
// that differs, or at strend.
const uint8_t* MatchRun(const uint8_t* scan, const uint8_t* match, const uint8_t* strend) {
  for (;;) {
    for (int i = 0; i < 8; ++i) {
      if (*++scan != *++match) {
        return scan;
      }
    }
    if (scan >= strend) {
      return scan;
    }
  }
}

}  // namespace

// deflate(strm, flush): as much input compressed and output flushed as the buffers allow: the header written first
// (zlib, or gzip with its optional header fields), then the level's compression function run, a partial, sync or full
// flush finishing its block, and on Z_FINISH the trailer. Z_OK while there is more to do, Z_STREAM_END once all is out,
// Z_STREAM_ERROR or Z_BUF_ERROR (with the stream's message) on misuse.
int32_t deflate(z_stream* strm, int32_t flush) {
  if (strm == nullptr || strm->state == nullptr || flush > Z_FINISH || flush < 0) {
    return Z_STREAM_ERROR;
  }
  deflate_state* const s = static_cast<deflate_state*>(strm->state.get());
  if (strm->next_out == nullptr || (strm->next_in == nullptr && strm->avail_in != 0) || (s->status == FINISH_STATE && flush != Z_FINISH)) {
    return ErrReturn(strm, Z_STREAM_ERROR);
  }
  if (strm->avail_out == 0) {
    return ErrReturn(strm, Z_BUF_ERROR);
  }
  s->strm = strm;
  const int32_t old_flush = s->last_flush;
  s->last_flush = flush;

  if (s->status == INIT_STATE) {
    WriteHeader(strm, s);
  }
  if (s->status == EXTRA_STATE) {
    WriteGzipExtra(strm, s);
  }
  if (s->status == NAME_STATE) {
    WriteGzipString(strm, s, s->gzhead->name, COMMENT_STATE);
  }
  if (s->status == COMMENT_STATE) {
    WriteGzipString(strm, s, s->gzhead->comment, HCRC_STATE);
  }
  if (s->status == HCRC_STATE) {
    WriteGzipHeaderCrc(strm, s);
  }

  // Flush as much pending output as possible.
  if (s->pending != 0) {
    flush_pending(strm);
    if (strm->avail_out == 0) {
      s->last_flush = -1;
      return Z_OK;
    }
  } else if (strm->avail_in == 0 && flush <= old_flush && flush != Z_FINISH) {
    return ErrReturn(strm, Z_BUF_ERROR);
  }
  // No more input after the first Z_FINISH.
  if (s->status == FINISH_STATE && strm->avail_in != 0) {
    return ErrReturn(strm, Z_BUF_ERROR);
  }

  // A new block started or the current one continued.
  if (strm->avail_in != 0 || s->lookahead != 0 || (flush != Z_NO_FLUSH && s->status != FINISH_STATE)) {
    const block_state bstate = configuration_table[s->level].func(s, flush);
    if (bstate == finish_started || bstate == finish_done) {
      s->status = FINISH_STATE;
    }
    if (bstate == need_more || bstate == finish_started) {
      if (strm->avail_out == 0) {
        s->last_flush = -1;
      }
      return Z_OK;
    }
    if (bstate == block_done) {
      if (flush == Z_PARTIAL_FLUSH) {
        _tr_align(s);
      } else {
        _tr_stored_block(s, nullptr, 0, 0);
        if (flush == Z_FULL_FLUSH) {
          // CLEAR_HASH: the hash heads forgotten.
          s->head[s->hash_size - 1] = 0;
          std::memset(s->head, 0, (s->hash_size - 1) * sizeof(uint16_t));
        }
      }
      flush_pending(strm);
      if (strm->avail_out == 0) {
        s->last_flush = -1;
        return Z_OK;
      }
    }
  }

  if (flush != Z_FINISH) {
    return Z_OK;
  }
  if (s->wrap <= 0) {
    return Z_STREAM_END;
  }
  WriteTrailer(strm, s);
  flush_pending(strm);
  // The trailer is written only once.
  if (s->wrap > 0) {
    s->wrap = -s->wrap;
  }
  return s->pending != 0 ? Z_OK : Z_STREAM_END;
}
DETIP_NATIVE(sub_82AD9790, deflate);

// longest_match(s, cur_match): the longest match for the string at strstart along the hash chain from cur_match, at
// most max_chain_length links (a quarter of them once prev_length reaches good_match), ending early at nice_match.
// match_start is set to the best; the length, at most lookahead.
uint32_t longest_match(deflate_state* s, uint32_t cur_match) {
  uint32_t chain_length = s->max_chain_length;
  const uint8_t* const scan = s->window + s->strstart;
  int32_t best_len = static_cast<int32_t>(s->prev_length);
  int32_t nice_match = s->nice_match;
  const uint32_t limit = s->strstart > MAX_DIST(s) ? s->strstart - MAX_DIST(s) : 0;
  const uint16_t* const prev = s->prev;
  const uint32_t wmask = s->w_mask;
  const uint8_t* const strend = s->window + s->strstart + MAX_MATCH;
  uint8_t scan_end1 = scan[best_len - 1];
  uint8_t scan_end = scan[best_len];
  if (s->prev_length >= s->good_match) {
    chain_length >>= 2;
  }
  if (static_cast<uint32_t>(nice_match) > s->lookahead) {
    nice_match = static_cast<int32_t>(s->lookahead);
  }
  do {
    const uint8_t* const match = s->window + cur_match;
    if (match[best_len] != scan_end || match[best_len - 1] != scan_end1 || match[0] != scan[0] || match[1] != scan[1]) {
      continue;
    }
    const uint8_t* const end = MatchRun(scan + 2, match + 2, strend);
    const int32_t len = static_cast<int32_t>(MAX_MATCH) - static_cast<int32_t>(strend - end);
    if (len > best_len) {
      s->match_start = cur_match;
      best_len = len;
      if (len >= nice_match) {
        break;
      }
      scan_end1 = scan[best_len - 1];
      scan_end = scan[best_len];
    }
  } while ((cur_match = prev[cur_match & wmask]) > limit && --chain_length != 0);
  if (static_cast<uint32_t>(best_len) <= s->lookahead) {
    return static_cast<uint32_t>(best_len);
  }
  return s->lookahead;
}
DETIP_NATIVE(sub_82ADA310, longest_match);

// longest_match_fast(s, cur_match): the match at cur_match alone, for the run length strategy: its length when it is
// at least 3 (match_start then set, the length at most lookahead), else 2.
uint32_t longest_match_fast(deflate_state* s, uint32_t cur_match) {
  const uint8_t* const scan = s->window + s->strstart;
  const uint8_t* const match = s->window + cur_match;
  const uint8_t* const strend = s->window + s->strstart + MAX_MATCH;
  if (match[0] != scan[0] || match[1] != scan[1]) {
    return MIN_MATCH - 1;
  }
  const uint8_t* const end = MatchRun(scan + 2, match + 2, strend);
  const int32_t len = static_cast<int32_t>(MAX_MATCH) - static_cast<int32_t>(strend - end);
  if (len < static_cast<int32_t>(MIN_MATCH)) {
    return MIN_MATCH - 1;
  }
  s->match_start = cur_match;
  return static_cast<uint32_t>(len) <= s->lookahead ? static_cast<uint32_t>(len) : s->lookahead;
}
DETIP_NATIVE(sub_82ADA508, longest_match_fast);

}  // namespace detip::native::zlib
