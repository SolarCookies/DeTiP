// trees, native: deflate's Huffman trees and block output (zlib 1.2.3's trees.c): building the trees for a block,
// sending them, and sending a block stored, with the static trees or with its own.

#include <cstdint>

#include "core/native.h"
#include "lib/tntlibxe/zlib.h"
#include "lib/tntlibxe/zlib_bits.h"
#include "lib/tntlibxe/zlib_tables.h"

namespace detip::native::zlib {

namespace {

constexpr int32_t SMALLEST = 1;
constexpr uint32_t STORED_BLOCK = 0;
constexpr uint32_t STATIC_TREES = 1;
constexpr uint32_t DYN_TREES = 2;

// set_data_type: the stream marked as text when the block uses no literal below 9, nor from 14 to 31.
void set_data_type(deflate_state* s) {
  int32_t n = 0;
  for (n = 0; n < 9; ++n) {
    if (s->dyn_ltree[n].fc != 0) {
      break;
    }
  }
  if (n == 9) {
    for (n = 14; n < 32; ++n) {
      if (s->dyn_ltree[n].fc != 0) {
        break;
      }
    }
  }
  s->strm->data_type = n == 32 ? Z_TEXT : Z_BINARY;
}

// init_block: the block's frequencies cleared (END_BLOCK counted once) and its counts reset.
void init_block(deflate_state* s) {
  for (int32_t n = 0; n < L_CODES; ++n) {
    s->dyn_ltree[n].fc = 0;
  }
  for (int32_t n = 0; n < D_CODES; ++n) {
    s->dyn_dtree[n].fc = 0;
  }
  for (int32_t n = 0; n < BL_CODES; ++n) {
    s->bl_tree[n].fc = 0;
  }
  s->dyn_ltree[END_BLOCK].fc = 1;
  s->opt_len = 0;
  s->static_len = 0;
  s->last_lit = 0;
  s->matches = 0;
}

// gen_codes(tree, max_code, bl_count): the first code of each bit length, then each used code's bits reversed.
void gen_codes(ct_data* tree, int32_t max_code, const uint16_t* bl_count) {
  uint16_t next_code[MAX_BITS + 1];
  uint16_t code = 0;
  for (int32_t bits = 1; bits <= MAX_BITS; ++bits) {
    code = static_cast<uint16_t>((code + bl_count[bits - 1]) << 1);
    next_code[bits] = code;
  }
  for (int32_t n = 0; n <= max_code; ++n) {
    const int32_t len = tree[n].dl;
    if (len == 0) {
      continue;
    }
    tree[n].fc = static_cast<uint16_t>(bi_reverse(next_code[len]++, len));
  }
}

// build_bl_tree: the code lengths of both trees counted, their tree built, and the last bit length code in use found
// (at least 3); opt_len gains the bit length tree's header.
int32_t build_bl_tree(deflate_state* s) {
  scan_tree(s, s->dyn_ltree, s->l_desc.max_code);
  scan_tree(s, s->dyn_dtree, s->d_desc.max_code);
  build_tree(s, &s->bl_desc);
  int32_t max_blindex;
  for (max_blindex = BL_CODES - 1; max_blindex >= 3; --max_blindex) {
    if (s->bl_tree[bl_order[max_blindex]].dl != 0) {
      break;
    }
  }
  s->opt_len += 3 * static_cast<uint32_t>(max_blindex + 1) + 5 + 5 + 4;
  return max_blindex;
}

}  // namespace

// copy_block(s, buf, len, header): the bit buffer flushed to a byte boundary, then, with a header, len and its
// complement as two little endian shorts, then len bytes of buf onto the pending output.
void copy_block(deflate_state* s, const uint8_t* buf, uint32_t len, int32_t header) {
  bi_windup(s);
  s->last_eob_len = 8;
  if (header != 0) {
    put_short(s, len & 0xFFFF);
    put_short(s, ~len & 0xFFFF);
  }
  while (len-- != 0) {
    put_byte(s, *buf++);
  }
}
DETIP_NATIVE(sub_82ADD438, copy_block);

// _tr_stored_block(s, buf, stored_len, eof): a stored block's 3 bit header, then its bytes with their length header.
void _tr_stored_block(deflate_state* s, const uint8_t* buf, uint32_t stored_len, int32_t eof) {
  send_bits(s, (STORED_BLOCK << 1) + static_cast<uint32_t>(eof), 3);
  copy_block(s, buf, stored_len, 1);
}
DETIP_NATIVE(sub_82ADD828, _tr_stored_block);

// send_all_trees(s, lcodes, dcodes, blcodes): a dynamic block's header: the three code counts, the bit length code
// lengths in bl_order, then the literal and distance trees.
void send_all_trees(deflate_state* s, int32_t lcodes, int32_t dcodes, int32_t blcodes) {
  send_bits(s, static_cast<uint32_t>(lcodes - 257), 5);
  send_bits(s, static_cast<uint32_t>(dcodes - 1), 5);
  send_bits(s, static_cast<uint32_t>(blcodes - 4), 4);
  for (int32_t rank = 0; rank < blcodes; ++rank) {
    send_bits(s, s->bl_tree[bl_order[rank]].dl, 3);
  }
  send_tree(s, s->dyn_ltree, lcodes - 1);
  send_tree(s, s->dyn_dtree, dcodes - 1);
}
DETIP_NATIVE(sub_82ADCD48, send_all_trees);

// compress_block(s, ltree, dtree): the block's literals and matches sent with the given trees: a literal as its code,
// a match as its length code and extra bits, then its distance code and extra bits; then the end of block code.
void compress_block(deflate_state* s, const ct_data* ltree, const ct_data* dtree) {
  uint32_t lx = 0;
  if (s->last_lit != 0) {
    do {
      uint32_t dist = s->d_buf[lx];
      int32_t lc = s->l_buf[lx++];
      if (dist == 0) {
        send_code(s, static_cast<uint32_t>(lc), ltree);
      } else {
        uint32_t code = zlib_trees.length_code[lc];
        send_code(s, code + LITERALS + 1, ltree);
        int32_t extra = extra_lbits[code];
        if (extra != 0) {
          lc -= zlib_trees.base_length[code];
          send_bits(s, static_cast<uint32_t>(lc), extra);
        }
        --dist;
        code = d_code(dist);
        send_code(s, code, dtree);
        extra = extra_dbits[code];
        if (extra != 0) {
          dist -= static_cast<uint32_t>(zlib_trees.base_dist[code]);
          send_bits(s, dist, extra);
        }
      }
    } while (lx < s->last_lit);
  }
  send_code(s, END_BLOCK, ltree);
  s->last_eob_len = ltree[END_BLOCK].dl;
}
DETIP_NATIVE(sub_82ADCFE8, compress_block);

// build_tree(s, desc): the Huffman tree of desc's frequencies built on the heap (at least two codes, forced in), its
// bit lengths limited (gen_bitlen) and its codes assigned (gen_codes); desc's max_code set.
void build_tree(deflate_state* s, tree_desc* desc) {
  ct_data* const tree = desc->dyn_tree;
  const static_tree_desc& stat = static_descs[desc->stat_desc];
  const ct_data* const stree = stat.static_tree;
  const int32_t elems = stat.elems;
  int32_t max_code = -1;
  s->heap_len = 0;
  s->heap_max = HEAP_SIZE;
  for (int32_t n = 0; n < elems; ++n) {
    if (tree[n].fc != 0) {
      s->heap[++s->heap_len] = max_code = n;
      s->depth[n] = 0;
    } else {
      tree[n].dl = 0;
    }
  }
  while (s->heap_len < 2) {
    const int32_t node = s->heap[++s->heap_len] = max_code < 2 ? ++max_code : 0;
    tree[node].fc = 1;
    s->depth[node] = 0;
    --s->opt_len;
    if (stree != nullptr) {
      s->static_len -= stree[node].dl;
    }
  }
  desc->max_code = max_code;
  for (int32_t n = s->heap_len / 2; n >= 1; --n) {
    pqdownheap(s, tree, n);
  }
  int32_t node = elems;
  do {
    // pqremove: the smallest taken off the heap, the last moved to the top and sifted down.
    const int32_t n = s->heap[SMALLEST];
    s->heap[SMALLEST] = s->heap[s->heap_len--];
    pqdownheap(s, tree, SMALLEST);
    const int32_t m = s->heap[SMALLEST];
    s->heap[--s->heap_max] = n;
    s->heap[--s->heap_max] = m;
    tree[node].fc = static_cast<uint16_t>(tree[n].fc + tree[m].fc);
    s->depth[node] = static_cast<uint8_t>((s->depth[n] >= s->depth[m] ? s->depth[n] : s->depth[m]) + 1);
    tree[n].dl = tree[m].dl = static_cast<uint16_t>(node);
    s->heap[SMALLEST] = node++;
    pqdownheap(s, tree, SMALLEST);
  } while (s->heap_len >= 2);
  s->heap[--s->heap_max] = s->heap[SMALLEST];
  gen_bitlen(s, desc);
  gen_codes(tree, max_code, s->bl_count);
}
DETIP_NATIVE(sub_82ADD550, build_tree);

// _tr_align(s): an empty static block (its END_BLOCK code) to give inflate enough lookahead, sent twice when the last
// block's end code was too short for that.
void _tr_align(deflate_state* s) {
  send_bits(s, STATIC_TREES << 1, 3);
  send_code(s, END_BLOCK, zlib_trees.static_ltree);
  bi_flush(s);
  if (1 + s->last_eob_len + 10 - s->bi_valid < 9) {
    send_bits(s, STATIC_TREES << 1, 3);
    send_code(s, END_BLOCK, zlib_trees.static_ltree);
    bi_flush(s);
  }
  s->last_eob_len = 7;
}
DETIP_NATIVE(sub_82ADD8B8, _tr_align);

// _tr_flush_block(s, buf, stored_len, eof): the block from buf sent the cheapest way: stored, with the static trees,
// or with trees built for it; then the block state reset and, at the end of the stream, the bits flushed.
void _tr_flush_block(deflate_state* s, const uint8_t* buf, uint32_t stored_len, int32_t eof) {
  uint32_t opt_lenb;
  uint32_t static_lenb;
  int32_t max_blindex = 0;
  if (s->level > 0) {
    if (stored_len > 0 && s->strm->data_type == Z_UNKNOWN) {
      set_data_type(s);
    }
    build_tree(s, &s->l_desc);
    build_tree(s, &s->d_desc);
    max_blindex = build_bl_tree(s);
    opt_lenb = (s->opt_len + 3 + 7) >> 3;
    static_lenb = (s->static_len + 3 + 7) >> 3;
    if (static_lenb <= opt_lenb) {
      opt_lenb = static_lenb;
    }
  } else {
    opt_lenb = static_lenb = stored_len + 5;
  }
  if (stored_len + 4 <= opt_lenb && buf != nullptr) {
    _tr_stored_block(s, buf, stored_len, eof);
  } else if (s->strategy == Z_FIXED || static_lenb == opt_lenb) {
    send_bits(s, (STATIC_TREES << 1) + static_cast<uint32_t>(eof), 3);
    compress_block(s, zlib_trees.static_ltree, zlib_trees.static_dtree);
  } else {
    send_bits(s, (DYN_TREES << 1) + static_cast<uint32_t>(eof), 3);
    send_all_trees(s, s->l_desc.max_code + 1, s->d_desc.max_code + 1, max_blindex + 1);
    compress_block(s, s->dyn_ltree, s->dyn_dtree);
  }
  init_block(s);
  if (eof != 0) {
    bi_windup(s);
  }
}
DETIP_NATIVE(sub_82ADDBF0, _tr_flush_block);

}  // namespace detip::native::zlib
