#pragma once

// zlib, native: TnTLibXe's zlib 1.2.3 (stage 1 lib/tntlibxe), by the stage 1 file each function is decompiled in (the
// guest's source map puts several of them in the wrong object; the files keep its grouping). Each is marked with its
// guest symbol where it is defined.
//
// zlib functions the retail build has but stage 1 never decompiled (deflateInit2_, deflateReset, deflateEnd,
// _tr_init, inflateGetHeader and the rest) have no native version: nothing native calls them.

#include <cstdint>

#include "lib/tntlibxe/zlib_types.h"

namespace detip::native::zlib {

// adler32.cpp (adler32's object, with crc32.c's and trees.c's functions the source map put there)
uint32_t adler32(uint32_t adler, const uint8_t* buf, uint32_t len);
uint32_t crc32_big(uint32_t crc, const uint8_t* buf, uint32_t len);
uint32_t crc32(uint32_t crc, const uint8_t* buf, uint32_t len);
void pqdownheap(deflate_state* s, ct_data* tree, int32_t k);
void scan_tree(deflate_state* s, ct_data* tree, int32_t max_code);
void gen_bitlen(deflate_state* s, tree_desc* desc);
void send_tree(deflate_state* s, ct_data* tree, int32_t max_code);

// deflate.cpp
int32_t deflate(z_stream* strm, int32_t flush);
uint32_t longest_match(deflate_state* s, uint32_t cur_match);
uint32_t longest_match_fast(deflate_state* s, uint32_t cur_match);

// inflate.cpp (with deflate's flush_pending)
int32_t inflateReset(z_stream* strm);
int32_t inflateInit2_(z_stream* strm, int32_t windowBits, const char* version, int32_t stream_size);
int32_t inflateInit_(z_stream* strm, const char* version, int32_t stream_size);
int32_t updatewindow(z_stream* strm, uint32_t out);
int32_t inflate(z_stream* strm, int32_t flush);
int32_t inflateEnd(z_stream* strm);
void flush_pending(z_stream* strm);

// trees.cpp
void copy_block(deflate_state* s, const uint8_t* buf, uint32_t len, int32_t header);
void _tr_stored_block(deflate_state* s, const uint8_t* buf, uint32_t stored_len, int32_t eof);
void send_all_trees(deflate_state* s, int32_t lcodes, int32_t dcodes, int32_t blcodes);
void compress_block(deflate_state* s, const ct_data* ltree, const ct_data* dtree);
void build_tree(deflate_state* s, tree_desc* desc);
void _tr_align(deflate_state* s);
void _tr_flush_block(deflate_state* s, const uint8_t* buf, uint32_t stored_len, int32_t eof);

// zutil.cpp (zutil's allocators, with deflate.c's compressors and inffast.c's and inftrees.c's functions)
void* zcalloc(void* opaque, uint32_t items, uint32_t size);
void zcfree(void* opaque, void* address);
void fill_window(deflate_state* s);
block_state deflate_stored(deflate_state* s, int32_t flush);
block_state deflate_fast(deflate_state* s, int32_t flush);
block_state deflate_slow(deflate_state* s, int32_t flush);
void inflate_fast(z_stream* strm, uint32_t start);
int32_t inflate_table(codetype type, const uint16_t* lens, uint32_t codes, Ptr<code>* table, uint32_t* bits, uint16_t* work);

// The library's texts strm->msg points to (native only): the z_errmsg entries and the decoder's messages, kept in the
// native arena so a stream's Ptr can hold them in either pointer mode.
enum zlibMessage_e : uint32_t {
  kMsgNeedDictionary,
  kMsgStreamEnd,
  kMsgNone,
  kMsgFileError,
  kMsgStreamError,
  kMsgDataError,
  kMsgInsufficientMemory,
  kMsgBufferError,
  kMsgIncompatibleVersion,
  kMsgUnknownMethod,
  kMsgInvalidWindow,
  kMsgIncorrectHeader,
  kMsgIncorrectData,
  kMsgBadRepeat,
  kMsgTooManySymbols,
  kMsgBadStored,
  kMsgBadBlockType,
  kMsgBadLiteral,
  kMsgBadDistance,
  kMsgUnknownFlags,
  kMsgHeaderCrc,
  kMsgBadCodeLengths,
  kMsgBadLiteralSet,
  kMsgBadDistanceSet,
  kMsgTooFarBack,
  kMsgIncorrectLength,
  kMsgCount,
};
const char* zlibMessage(zlibMessage_e message);

// The fixed literal and distance decoding tables (inffixed.h; the guest's 0x820ACD30 and 0x820AD530), built once by
// inflate_table into the native arena (native only).
const code* zlibFixedLengthCodes();
const code* zlibFixedDistanceCodes();

}  // namespace detip::native::zlib
