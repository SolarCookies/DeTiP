#pragma once

// zlib, native: the structures of TnTLibXe's zlib (version 1.2.3, stage 1 lib/tntlibxe) on host data: the stream every
// call takes, the gzip header, the inflate and deflate states and their tables' entries. The names and order are
// zlib's own (zlib.h, inflate.h, inftrees.h, deflate.h).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"

namespace detip::native::zlib {

// The return codes, flushes, strategies and data types (zlib.h).
inline constexpr int32_t Z_OK = 0;
inline constexpr int32_t Z_STREAM_END = 1;
inline constexpr int32_t Z_NEED_DICT = 2;
inline constexpr int32_t Z_ERRNO = -1;
inline constexpr int32_t Z_STREAM_ERROR = -2;
inline constexpr int32_t Z_DATA_ERROR = -3;
inline constexpr int32_t Z_MEM_ERROR = -4;
inline constexpr int32_t Z_BUF_ERROR = -5;
inline constexpr int32_t Z_VERSION_ERROR = -6;

inline constexpr int32_t Z_NO_FLUSH = 0;
inline constexpr int32_t Z_PARTIAL_FLUSH = 1;
inline constexpr int32_t Z_SYNC_FLUSH = 2;
inline constexpr int32_t Z_FULL_FLUSH = 3;
inline constexpr int32_t Z_FINISH = 4;
inline constexpr int32_t Z_BLOCK = 5;

inline constexpr int32_t Z_FILTERED = 1;
inline constexpr int32_t Z_HUFFMAN_ONLY = 2;
inline constexpr int32_t Z_RLE = 3;
inline constexpr int32_t Z_FIXED = 4;

inline constexpr int32_t Z_BINARY = 0;
inline constexpr int32_t Z_TEXT = 1;
inline constexpr int32_t Z_UNKNOWN = 2;

inline constexpr uint32_t Z_DEFLATED = 8;

// The version the stream functions check the first character of ("1.2.3", 0x8212393C).
inline constexpr const char* kZlibVersion = "1.2.3";

using alloc_func = void* (*)(void* opaque, uint32_t items, uint32_t size);
using free_func = void (*)(void* opaque, void* address);

// z_stream (56 bytes on the guest).
struct z_stream {
  Ptr<uint8_t> next_in;   // +0x00
  uint32_t avail_in;      // +0x04
  uint32_t total_in;      // +0x08
  Ptr<uint8_t> next_out;  // +0x0C
  uint32_t avail_out;     // +0x10
  uint32_t total_out;     // +0x14
  Ptr<const char> msg;    // +0x18 one of the library's texts (zlibMessage), or null
  Ptr<void> state;        // +0x1C inflate_state or deflate_state
  Fn<alloc_func> zalloc;  // +0x20
  Fn<free_func> zfree;    // +0x24
  Ptr<void> opaque;       // +0x28
  int32_t data_type;      // +0x2C
  uint32_t adler;         // +0x30
  uint32_t reserved;      // +0x34
};

// gz_header: what a gzip header holds (inflateGetHeader, deflateSetHeader).
struct gz_header {
  int32_t text;
  uint32_t time;
  int32_t xflags;
  int32_t os;
  Ptr<uint8_t> extra;
  uint32_t extra_len;
  uint32_t extra_max;
  Ptr<uint8_t> name;
  uint32_t name_max;
  Ptr<uint8_t> comment;
  uint32_t comm_max;
  int32_t hcrc;
  int32_t done;
};

// code (inftrees.h): an entry of a decoding table.
struct code {
  uint8_t op;    // 0 a literal, 16..31 a length or distance base (low bits the extra bits), 64 invalid, 96 the end, else a link
  uint8_t bits;  // the bits of this part of the code
  uint16_t val;  // the literal, base, or offset to the sub table
};

// inflate_mode (inflate.h).
enum inflate_mode : uint32_t {
  HEAD, FLAGS, TIME, OS, EXLEN, EXTRA, NAME, COMMENT, HCRC, DICTID, DICT, TYPE, TYPEDO, STORED, COPY, TABLE, LENLENS,
  CODELENS, LEN, LENEXT, DIST, DISTEXT, MATCH, LIT, CHECK, LENGTH, DONE, BAD, MEM, SYNC,
};

// codetype (inftrees.h).
enum codetype : uint32_t {
  CODES,
  LENS,
  DISTS,
};

// The table space inflate_state keeps for the dynamic codes (ENOUGH), and the most the length table takes (ENOUGH -
// MAXD).
inline constexpr uint32_t ENOUGH = 2048;
inline constexpr uint32_t MAXD = 592;

// inflate_state (inflate.h; 9520 bytes on the guest).
struct inflate_state {
  inflate_mode mode;           // +0x00
  int32_t last;                // +0x04
  int32_t wrap;                // +0x08 bit 0 zlib, bit 1 gzip
  int32_t havedict;            // +0x0C
  int32_t flags;               // +0x10 the gzip header's method and flags, 0 for zlib
  uint32_t dmax;               // +0x14
  uint32_t check;              // +0x18
  uint32_t total;              // +0x1C
  Ptr<gz_header> head;         // +0x20
  uint32_t wbits;              // +0x24
  uint32_t wsize;              // +0x28
  uint32_t whave;              // +0x2C
  uint32_t write;              // +0x30
  Ptr<uint8_t> window;         // +0x34
  uint32_t hold;               // +0x38
  uint32_t bits;               // +0x3C
  uint32_t length;             // +0x40
  uint32_t offset;             // +0x44
  uint32_t extra;              // +0x48
  Ptr<const code> lencode;     // +0x4C
  Ptr<const code> distcode;    // +0x50
  uint32_t lenbits;            // +0x54
  uint32_t distbits;           // +0x58
  uint32_t ncode;              // +0x5C
  uint32_t nlen;               // +0x60
  uint32_t ndist;              // +0x64
  uint32_t have;               // +0x68
  Ptr<code> next;              // +0x6C
  uint16_t lens[320];          // +0x70
  uint16_t work[288];          // +0x2F0
  code codes[ENOUGH];          // +0x530
};

// The deflate constants (deflate.h).
inline constexpr int32_t LENGTH_CODES = 29;
inline constexpr int32_t LITERALS = 256;
inline constexpr int32_t L_CODES = LITERALS + 1 + LENGTH_CODES;
inline constexpr int32_t D_CODES = 30;
inline constexpr int32_t BL_CODES = 19;
inline constexpr int32_t HEAP_SIZE = 2 * L_CODES + 1;
inline constexpr int32_t MAX_BITS = 15;
inline constexpr int32_t MAX_BL_BITS = 7;
inline constexpr int32_t END_BLOCK = 256;
inline constexpr int32_t REP_3_6 = 16;
inline constexpr int32_t REPZ_3_10 = 17;
inline constexpr int32_t REPZ_11_138 = 18;
inline constexpr uint32_t MIN_MATCH = 3;
inline constexpr uint32_t MAX_MATCH = 258;
inline constexpr uint32_t MIN_LOOKAHEAD = MAX_MATCH + MIN_MATCH + 1;
inline constexpr uint32_t TOO_FAR = 4096;
inline constexpr int32_t Buf_size = 16;

// deflate_state.status.
inline constexpr int32_t INIT_STATE = 42;
inline constexpr int32_t EXTRA_STATE = 69;
inline constexpr int32_t NAME_STATE = 73;
inline constexpr int32_t COMMENT_STATE = 91;
inline constexpr int32_t HCRC_STATE = 103;
inline constexpr int32_t BUSY_STATE = 113;
inline constexpr int32_t FINISH_STATE = 666;

// block_state: what a compression function returns.
enum block_state : int32_t {
  need_more,       // block not completed, need more input or more output
  block_done,      // block flush performed
  finish_started,  // finish started, need only more output at next deflate
  finish_done,     // finish done, accept no more input or output
};

// ct_data: a tree entry: its frequency (or code), then its father (or length). Freq and Code share the first half
// word, Dad and Len the second.
struct ct_data {
  uint16_t fc;  // Freq or Code
  uint16_t dl;  // Dad or Len
};

// static_tree_desc: a tree's constant description. Natively tree_desc names it by index (kStaticDescL...): the guest's
// pointer to constant data has no arena block behind it in the 32 bit check mode.
struct static_tree_desc {
  const ct_data* static_tree;  // the static tree, or null
  const int32_t* extra_bits;   // the extra bits of each code, or null
  int32_t extra_base;          // the first code with extra bits
  int32_t elems;               // the tree's elements
  int32_t max_length;          // the longest code
};

inline constexpr uint32_t kStaticDescL = 0;
inline constexpr uint32_t kStaticDescD = 1;
inline constexpr uint32_t kStaticDescBl = 2;

// tree_desc: a dynamic tree and its description.
struct tree_desc {
  Ptr<ct_data> dyn_tree;  // the dynamic tree
  int32_t max_code;       // the largest code with a non zero frequency
  uint32_t stat_desc;     // kStaticDesc...
};

// deflate_state (deflate.h; 5824 bytes on the guest).
struct deflate_state {
  Ptr<z_stream> strm;           // +0x000
  int32_t status;               // +0x004
  Ptr<uint8_t> pending_buf;     // +0x008
  uint32_t pending_buf_size;    // +0x00C
  Ptr<uint8_t> pending_out;     // +0x010
  uint32_t pending;             // +0x014
  int32_t wrap;                 // +0x018 bit 0 zlib, bit 1 gzip; negated once the trailer is out
  Ptr<gz_header> gzhead;        // +0x01C
  uint32_t gzindex;             // +0x020
  uint8_t method;               // +0x024
  int32_t last_flush;           // +0x028
  uint32_t w_size;              // +0x02C
  uint32_t w_bits;              // +0x030
  uint32_t w_mask;              // +0x034
  Ptr<uint8_t> window;          // +0x038
  uint32_t window_size;         // +0x03C
  Ptr<uint16_t> prev;           // +0x040
  Ptr<uint16_t> head;           // +0x044
  uint32_t ins_h;               // +0x048
  uint32_t hash_size;           // +0x04C
  uint32_t hash_bits;           // +0x050
  uint32_t hash_mask;           // +0x054
  uint32_t hash_shift;          // +0x058
  int32_t block_start;          // +0x05C
  uint32_t match_length;        // +0x060
  uint32_t prev_match;          // +0x064
  int32_t match_available;      // +0x068
  uint32_t strstart;            // +0x06C
  uint32_t match_start;         // +0x070
  uint32_t lookahead;           // +0x074
  uint32_t prev_length;         // +0x078
  uint32_t max_chain_length;    // +0x07C
  uint32_t max_lazy_match;      // +0x080 max_insert_length too
  int32_t level;                // +0x084
  int32_t strategy;             // +0x088
  uint32_t good_match;          // +0x08C
  int32_t nice_match;           // +0x090
  ct_data dyn_ltree[HEAP_SIZE];       // +0x094
  ct_data dyn_dtree[2 * D_CODES + 1];  // +0x988
  ct_data bl_tree[2 * BL_CODES + 1];   // +0xA7C
  tree_desc l_desc;             // +0xB18
  tree_desc d_desc;             // +0xB24
  tree_desc bl_desc;            // +0xB30
  uint16_t bl_count[MAX_BITS + 1];  // +0xB3C
  int32_t heap[2 * L_CODES + 1];    // +0xB5C
  int32_t heap_len;             // +0x1450
  int32_t heap_max;             // +0x1454
  uint8_t depth[2 * L_CODES + 1];  // +0x1458
  Ptr<uint8_t> l_buf;           // +0x1698
  uint32_t lit_bufsize;         // +0x169C
  uint32_t last_lit;            // +0x16A0
  Ptr<uint16_t> d_buf;          // +0x16A4
  uint32_t opt_len;             // +0x16A8
  uint32_t static_len;          // +0x16AC
  uint32_t matches;             // +0x16B0
  int32_t last_eob_len;         // +0x16B4
  uint16_t bi_buf;              // +0x16B8
  int32_t bi_valid;             // +0x16BC
};

// MAX_DIST(s): the farthest a match may reach back.
inline uint32_t MAX_DIST(const deflate_state* s) {
  return s->w_size - MIN_LOOKAHEAD;
}

// The compression function of a level (configuration_table, deflate.c).
using compress_func = block_state (*)(deflate_state* s, int32_t flush);

struct config {
  uint16_t good_length;  // reduce lazy search above this match length
  uint16_t max_lazy;     // do not perform lazy search above this match length
  uint16_t nice_length;  // quit search above this match length
  uint16_t max_chain;
  compress_func func;
};

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes and offsets (stage 1 lib/tntlibxe/zlib_types.h and zlib_bits.h).
static_assert(sizeof(z_stream) == 0x38 && sizeof(gz_header) == 52 && sizeof(inflate_state) == 9520 && offsetof(inflate_state, codes) == 1328);
static_assert(offsetof(deflate_state, dyn_ltree) == 148 && offsetof(deflate_state, bl_tree) == 2684 && offsetof(deflate_state, heap) == 2908 && offsetof(deflate_state, depth) == 5208);
static_assert(offsetof(deflate_state, l_buf) == 5784 && offsetof(deflate_state, bi_buf) == 5816 && offsetof(deflate_state, bi_valid) == 5820 && sizeof(deflate_state) == 5824);
#endif
static_assert(sizeof(code) == 4 && sizeof(ct_data) == 4);

}  // namespace detip::native::zlib
